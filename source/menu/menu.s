; AtrUtil menu - MENU.SYS.  Lists the files, loads the chosen XEX.
        .setcpu "6502"
SIOV=$E459
CIOV=$E456
COLD=$E477
RUNAD=$2E0
INITAD=$2E2
CH=$2FC
list=$4000
LMAX=512
CHTOP=$0C00                     ; halves of the tall letters
CHBOT=$1000
; zero page while the menu is shown
p=$CB
scr=$CD
n=$CF                           ; number of entries (2)
top=$D1                         ; first entry on this page (2)
cur=$80                         ; highlighted line 0-35
cnt=$81                         ; lines on this page
t=$82
t2=$84
row=$86
ent=$87                         ; (2)
oldst=$89
lvl=$8A
        .code
        .org $1800
        jmp start
title:  .res 31,0               ; filled in by AtrUtil: length, text
theme:  .byte 0                 ; the colours, 0-11
big:    .byte 0                 ; 1 = title in big letters
iopt:   .byte 0                 ; items: 0 small, 1 tall, 2 wide, 3 large; +4 = short lists centred
        .word tdata             ; AtrUtil draws its preview with the tables there

; ------------------------------------------------ stays in memory while a program loads
; There are two copies.  "hi" at $0700-$09FF ($0AFF for SpartaDOS), where DOS would be, does the work.
; When a program wants that memory "lo" takes over: $0400-$05FF, $03C0-$03E7 and on
; SpartaDOS disks $0100-$017F.  Only programs that load into both need a DOS.
loimg:  .reloc
.scope lo
buf=$400
mapb=$100
        .org $500
seg:    jsr getw                ; next segment
        sta beg
        stx beg+1
        and beg+1
        cmp #$FF
        beq seg
        jsr getw
        sta fin
        stx fin+1
body:
        lda #<rtsop
        sta INITAD
        lda #>rtsop
        sta INITAD+1
        lda beg
        sta @st+1
        lda beg+1
        sta @st+2
@cp:    jsr get
@st:    sta $FFFF
        lda @st+1
        cmp fin
        bne @in
        lda @st+2
        cmp fin+1
        beq @se
@in:    inc @st+1
        bne @cp
        inc @st+2
        bne @cp
@se:    jsr @ini
        jmp seg
@ini:   jmp (INITAD)
run:    ldx #$FF
        txs
        jsr @ru
        jmp COLD
@ru:    jmp (RUNAD)
getw:   jsr get                 ; word: A low, X high
        pha
        jsr get
        tax
        pla
        rts
get:    lda eof
        bne run
        ldx pos
        lda buf,x
        inc pos
        ldx pos
        cpx end
        bne rtsop
        pha
        jsr refill
        pla
rtsop:  rts
.if ::SPARTA
refill: lda rem
        ora rem+1
        bne @more
        inc eof
        rts
@more:  ldx mi
        cpx #$40
        bcc @have
        jsr win
        bne @have
        lda mapb
        sta nxt
        lda mapb+1
        sta nxt+1
        ldx #4
@have:  lda mapb,x
        ldy mapb+1,x
        inx
        inx
        stx mi
        sty pos
        ldx pos
        jsr rdsec
        lda rem
        bne @n
        dec rem+1
@n:     dec rem
        ldx #<BPS
        lda rem
        ora rem+1
        bne @set
        ldx last
@set:   stx end
        lda #0
        sta pos
        rts
.else
refill: ldx nxt+1
        lda nxt
        bne @m
        cpx #0
        bne @m
        inc eof
        rts
@m:     jsr rdsec
        lda buf+BPS-3
lmask:  and #3
        sta nxt+1
        lda buf+BPS-2
        sta nxt
        lda buf+BPS-1
.if ::BPS=128
        and #$7F
.endif
        beq refill
        sta end
        lda #0
        sta pos
        rts
.endif
rdsec:  sta $30A
        stx $30B
        ldx #9
@d:     lda dcb,x
        sta $300,x
        dex
        bpl @d
        jsr SIOV
.if ::SPARTA
        bmi @e
        rts
@e:     jmp errv
.else
        bmi errv
        rts
.endif
.if !::SPARTA
errv:   jmp deaderr
deaderr:lda #$24                ; red screen: the disk could not be read
        sta $2C6
        sta $2C8
        bne deaderr
.endif
.assert *<=$600,error,"low loader too long"
        .res $600-*
        .org $3C0
dcb:    .byte $31,1,$52,$40
        .word buf,15,BPS
pos:    .byte 0
end:    .byte 0
eof:    .byte 0
nxt:    .word 0
beg:    .word 0
fin:    .word 0
.if ::SPARTA
rem:    .word 0                 ; data sectors to go
last:   .byte 0                 ; bytes in the last one
mi:     .byte 0
half:   .byte 0
mapsec: .word 0
.endif
vend:
.if ::SPARTA
errv:   jmp deaderr
deaderr:lda #$24                ; red screen: the disk could not be read
        sta $2C6
        sta $2C8
        bne deaderr
.endif
.assert *<=$3E8,error,"low variables too long"
        .res $3E8-*
.if ::SPARTA
        .org $140
win:    lda half                ; next 64 bytes of the sector map
        clc
        adc #$40
        cmp #<BPS
        bne @same
        lda nxt
        ldx nxt+1
        sta mapsec
        stx mapsec+1
        lda #0
@same:  sta half
        lda mapsec
        ldx mapsec+1
        jsr rdsec
        ldx half
        ldy #0
@c:     lda buf,x
        sta mapb,y
        inx
        iny
        cpy #$40
        bne @c
        ldx #0
        lda half
        rts
.assert *<=$180,error,"stack part too long"
        .res $180-*
.endif
.endscope
        .reloc
hiimg:
.scope hi
.if ::SPARTA
buf=$A00
mapb=$9C0
HEND=$B
.else
buf=$900
HEND=$A
.endif
        .org $700
go:
seg:    jsr getw                ; next segment
        sta beg
        stx beg+1
        and beg+1
        cmp #$FF
        beq seg
        jsr getw
        sta fin
        stx fin+1
        jsr where
body:
        lda #<rtsop
        sta INITAD
        lda #>rtsop
        sta INITAD+1
        lda beg
        sta @st+1
        lda beg+1
        sta @st+2
@cp:    jsr get
@st:    sta $FFFF
        lda @st+1
        cmp fin
        bne @in
        lda @st+2
        cmp fin+1
        beq @se
@in:    inc @st+1
        bne @cp
        inc @st+2
        bne @cp
@se:    jsr @ini
        jmp seg
@ini:   jmp (INITAD)
run:    ldx #$FF
        txs
        jsr @ru
        jmp COLD
@ru:    jmp (RUNAD)
getw:   jsr get                 ; word: A low, X high
        pha
        jsr get
        tax
        pla
        rts
get:    lda eof
        bne run
        ldx pos
        lda buf,x
        inc pos
        ldx pos
        cpx end
        bne rtsop
        pha
        jsr refill
        pla
rtsop:  rts
.if ::SPARTA
refill: lda rem
        ora rem+1
        bne @more
        inc eof
        rts
@more:  ldx mi
        cpx #$40
        bcc @have
        jsr win
        bne @have
        lda mapb
        sta nxt
        lda mapb+1
        sta nxt+1
        ldx #4
@have:  lda mapb,x
        ldy mapb+1,x
        inx
        inx
        stx mi
        sty pos
        ldx pos
        jsr rdsec
        lda rem
        bne @n
        dec rem+1
@n:     dec rem
        ldx #<BPS
        lda rem
        ora rem+1
        bne @set
        ldx last
@set:   stx end
        lda #0
        sta pos
        rts
.else
refill: ldx nxt+1
        lda nxt
        bne @m
        cpx #0
        bne @m
        inc eof
        rts
@m:     jsr rdsec
        lda buf+BPS-3
lmask:  and #3
        sta nxt+1
        lda buf+BPS-2
        sta nxt
        lda buf+BPS-1
.if ::BPS=128
        and #$7F
.endif
        beq refill
        sta end
        lda #0
        sta pos
        rts
.endif
rdsec:  sta $30A
        stx $30B
        ldx #9
@d:     lda dcb,x
        sta $300,x
        dex
        bpl @d
        jsr SIOV
.if ::SPARTA
        bmi @e
        rts
@e:     jmp errv
.else
        bmi errv
        rts
.endif
errv:   jmp deaderr
deaderr:lda #$24                ; red screen: the disk could not be read
        sta $2C6
        sta $2C8
        bne deaderr
.if ::SPARTA
win:    lda half                ; next 64 bytes of the sector map
        clc
        adc #$40
        cmp #<BPS
        bne @same
        lda nxt
        ldx nxt+1
        sta mapsec
        stx mapsec+1
        lda #0
@same:  sta half
        lda mapsec
        ldx mapsec+1
        jsr rdsec
        ldx half
        ldy #0
@c:     lda buf,x
        sta mapb,y
        inx
        iny
        cpy #$40
        bne @c
        ldx #0
        lda half
        rts
.endif
dcb:    .byte $31,1,$52,$40
        .word buf,15,BPS
pos:    .byte 0
end:    .byte 0
eof:    .byte 0
nxt:    .word 0
beg:    .word 0
fin:    .word 0
.if ::SPARTA
rem:    .word 0                 ; data sectors to go
last:   .byte 0                 ; bytes in the last one
mi:     .byte 0
half:   .byte 0
mapsec: .word 0
.endif
vend:
lowt:   .byte 0                 ; the low place has been loaded over
; look where the segment beg-fin goes; move out of its way if need be
where:  lda beg+1
        cmp #6
        bcs @hi
        lda fin
        cmp #$C0
        lda fin+1
        sbc #3
        bcs @low
.if ::SPARTA
        lda beg
        cmp #$80
        lda beg+1
        sbc #1
        bcs @hi
        lda fin+1
        beq @hi
.else
        bcc @hi
.endif
@low:   lda #1
        sta lowt
@hi:    lda beg+1
        cmp #HEND
        bcs @ok
        lda fin+1
        cmp #7
        bcs @move
@ok:    rts
@move:  lda lowt
        bne nogo
        ldx #vend-pos-1         ; hand over to the low copy
@v:     lda pos,x
        sta lo::pos,x
        dex
        bpl @v
        ldx #0
@b:     lda buf,x
        sta lo::buf,x
        inx
.if ::BPS=128
        bpl @b
.else
        bne @b
.endif
.if ::SPARTA
        ldx #$3F
@m:     lda mapb,x
        sta lo::mapb,x
        dex
        bpl @m
.else
        lda lmask+1
        sta lo::lmask+1
.endif
        lda #7
        sta $2E8
        pla
        pla
        jmp lo::body
nogo:   ldx #0                  ; both places taken
        lda #$0C
        sta $342
        jsr CIOV
        ldx #0
        lda #3
        sta $342
        lda #<e
        sta $344
        lda #>e
        sta $345
        lda #$0C
        sta $34A
        jsr CIOV
        ldx #0
        lda #11
        sta $342
        lda #<msg
        sta $344
        lda #>msg
        sta $345
        lda #mend-msg
        sta $348
        lda #0
        sta $349
        jsr CIOV
@x:     jmp @x
e:      .byte "E:",$9B
msg:    .byte "This program needs a DOS.",$9B,"Press RESET.",$9B
mend:
        .out .sprintf("high loader ends at %x",*)
.if ::SPARTA
.assert *<=mapb,error,"high loader too long"
        .res mapb-*
.else
.assert *<=buf,error,"high loader too long"
        .res buf-*
.endif
.endscope
        .reloc
buf=hi::buf
eof=hi::eof
nxt=hi::nxt
refill=hi::refill
get=hi::get
rdsec=hi::rdsec
errv=hi::errv
deaderr=hi::deaderr
go=hi::go
.if ::SPARTA
rem=hi::rem
last=hi::last
mi=hi::mi
half=hi::half
.else
lmask=hi::lmask
.endif
start:  ldx #$FF
        txs
        cld
        inx
@c:     lda loimg,x             ; both loaders to their places
        sta $500,x
        lda hiimg,x
        sta $700,x
        lda hiimg+$100,x
        sta $800,x
.if ::SPARTA
        lda hiimg+$200,x
        sta $900,x
.endif
        inx
        bne @c
        ldx #39
@c2:    lda loimg+$100,x
        sta $3C0,x
        dex
        bpl @c2
.if ::SPARTA
        ldx #$3F
@c3:    lda loimg+$128,x
        sta $140,x
        dex
        bpl @c3
.endif
        lda iopt
        and #3
        sta isz
        tax
        lda trows,x
        sta rows
        lda tpgsz,x
        sta pgsz
        cpx #1
        bne @nt
        jsr mktall
@nt:    lda $200
        sta olddli
        lda $201
        sta olddli+1
        lda #1
        sta $9                  ; disk boot done
        sta $244                ; RESET starts the disk again
        lda #<COLD
        sta $A
        lda #>COLD
        sta $B
        lda #$C0                ; an RTS in the ROM
        sta $C
        lda #$E4
        sta $D
        lda #0
        sta $2E7
        sta lvl
        lda #hi::HEND
        sta $2E8
        lda $FCD8               ; 400/800?
        cmp #$A2
        beq oldos
        lda $D301               ; XL/XE: BASIC off
        ora #2
        sta $D301
        lda #1
        sta $3F8
oldos:  lda $A000               ; RAM up there?
        eor #$FF
        sta $A000
        cmp $A000
        bne @no
        eor #$FF
        sta $A000
        lda #$C0
        sta $6A
@no:
.if ::SPARTA
        lda $3009               ; still there from the boot sectors
        ldx $300A
.else
        lda #<361
        ldx #>361
.endif
        sta dirsec
        stx dirsec+1
        jsr edit
newdir: lda #$40
        sta $D40E
        jsr rddir
        lda #0
        sta top
        sta top+1
newpg:  lda #0
        sta cur
redraw: jsr draw
        lda #$FF
        sta CH
wait0:  lda $284                ; let go of the button first
        beq wait0
loop:   lda #0
        sta $4D
        jsr anim
        lda CH
        cmp #$FF
        beq joy
        ldx #$FF
        stx CH
        and #$3F
        ldx #35
@k:     cmp keys,x
        beq pick
        dex
        bpl @k
        ldx #nact-1
@a:     cmp akey,x
        beq act
        dex
        bpl @a
        bmi loop
pick:   cpx cnt
        bcs loop
        txa
        pha
        jsr unhi
        pla
        sta cur
        jsr hi
        jmp choose
act:    lda ahi,x
        pha
        lda alo,x
        pha
        rts
joy:    lda $D01F
        and #2                  ; SELECT: next colours
        bne @j
        ldx theme
        lda tnext,x
        sta theme
        jsr colors
        jsr hi
@rs:    jsr anim
        lda $D01F
        and #2
        beq @rs
        lda $14                 ; let the contact settle
        adc #3
@rs2:   cmp $14
        bne @rs2
@j:     lda $D01F
        and #1
        beq gochoose
        lda $284
        beq gochoose
        lda $278
        cmp oldst
        bne @new
        cmp #15
        beq jlp
        lda $14                 ; held: repeat every 8/60 s
        cmp t2
        bne jlp
        lda #8
        bne @rep
@new:   sta oldst
        lda #22
@rep:   clc
        adc $14
        sta t2
        lda oldst
        ldx #3
@d:     cmp sticks,x
        beq jact
        dex
        bpl @d
        jmp loop
jact:   jmp act
gochoose:
        lda $D01F
        and #1
        beq gochoose
        jmp choose
jlp:    jmp loop
sticks: .byte 14,13,11,7
akey:   .byte $0E,$0F,$06,$07,$0C,$1C,$34,$21,$37,$36
nact=*-akey
alo:    .lobytes up-1,down-1,left-1,right-1,choose-1,parent-1,parent-1,pgdn-1,pgdn-1,pgup-1
ahi:    .hibytes up-1,down-1,left-1,right-1,choose-1,parent-1,parent-1,pgdn-1,pgdn-1,pgup-1

up:     lda cur
        beq pgupe
        jsr unhi
        dec cur
        jsr hi
        jmp loop
pgupe:  jsr prev
        bcc jl1
        ldx cnt
        dex
        stx cur
        jmp redraw
pgup:   jsr prev
        bcc jl1
        jmp newpg
jl1:    jmp loop
down:   ldx cur
        inx
        cpx cnt
        bcs pgdn
        jsr unhi
        inc cur
        jsr hi
jloop:  jmp loop
pgdn:   clc
        lda top
        adc pgsz
        tax
        lda top+1
        adc #0
        cmp n+1
        bcc @ok
        bne jloop
        cpx n
        bcs jloop
@ok:    stx top
        sta top+1
        jmp newpg
left:   lda cur
        sec
        sbc rows
        bcc pgupl
mv:     pha
        jsr unhi
        pla
        sta cur
        jsr hi
        jmp loop
pgupl:  jmp pgup
right:  lda cur
        cmp rows
        bcs pgdn
        adc rows
        cmp cnt
        bcc mv
        lda rows                ; short second column: its last line
        cmp cnt
        bcs pgdn
        lda cnt
        sec
        sbc #1
        bne mv
prev:   lda top
        ora top+1
        beq @no
        sec
        lda top
        sbc pgsz
        sta top
        lda top+1
        sbc #0
        sta top+1
        lda pgsz
        sta cnt
        sec
        rts
@no:    clc
        rts

parent: 
.if ::SPARTA
        lda pardir
        ora pardir+1
        beq jl2
        lda pardir
        ldx pardir+1
.else
        ldx lvl
        beq jl2
        dec lvl
        lda stkhi-1,x
        pha
        lda stklo-1,x
        tay
        pla
        tax
        tya
.endif
setdir: sta dirsec
        stx dirsec+1
        jmp newdir

jl2:    jmp loop
choose: lda cnt
        beq jl2
        lda cur
        jsr entry
        ldy #4
        lda (ent),y
        bpl file
        ldy #1                  ; a directory
        lda (ent),y
        tax
        dey
        lda (ent),y
.if !::SPARTA
        ldy lvl
        cpy #16
        bcs jl2
        pha
        lda dirsec
        sta stklo,y
        lda dirsec+1
        sta stkhi,y
        inc lvl
        pla
.endif
        jmp setdir
file:   lda #$40                ; no colour changes while the disk is read
        sta $D40E
        jsr open
        bne bad
        lda eof
        bne bad
        lda buf
        and buf+1
        cmp #$FF
        beq good
bad:    jsr colors
        jsr hi
        ldx #<msgbad
        ldy #>msgbad
        jsr status
        jmp loop
good:   lda buf+2               ; no run address given: start of the first segment
        ldx buf+3
        cpx #2
        bne @g
        lda #<COLD
        ldx #>COLD
@g:     sta RUNAD
        stx RUNAD+1
        jsr edit                ; plain screen, normal colours
        lda #1
        sta row
        ldx #<msgload
        ldy #>msgload
        lda #2
        jsr puts
        ldy #5                  ; its name below
        ldx #0
@n:     lda (ent),y
        cmp #' '
        beq @sp
        cpy #13
        bcc @w
        bne @w
        pha
        lda #'.'
        sta nmbuf,x
        inx
        pla
@w:     sta nmbuf,x
        inx
@sp:    iny
        cpy #16
        bne @n
        lda #0
        sta nmbuf,x
        ldx #<nmbuf
        ldy #>nmbuf
        lda #4
        jsr puts
@rel:   lda $284
        beq @rel
        lda #$FF
        sta CH
        ldx #$FF
        txs
        jmp go

; open the entry at ent; Z clear = read error
open:   ldy #0
        lda (ent),y
        sta nxt
        iny
        lda (ent),y
        sta nxt+1
        iny
.if ::SPARTA
        ldx #0
@ln:    lda (ent),y
        sta len3,x
        iny
        inx
        cpx #3
        bne @ln
        jsr size
.else
        lda (ent),y
        sta lmask+1
.endif
openi:  lda #0
        sta eof
        sta RUNAD
        sta RUNAD+1
.if ::SPARTA
        lda #$40
        sta mi
        lda #<(BPS-$40)
        sta half
.endif
        ldx #<uierr             ; errors come back here for now
        ldy #>uierr
        stx errv+1
        sty errv+2
        tsx
        stx savs
        jsr refill
        ldx #<deaderr
        ldy #>deaderr
        stx errv+1
        sty errv+2
        lda #0
        rts
uierr:  ldx savs
        txs
        lda #1
        rts

.if ::SPARTA
size:   lda len3+1              ; length to sectors and rest
        ldx len3+2
        ldy len3
.if ::BPS=128
        pha
        txa
        tay
        pla
        asl len3
        rol
        pha
        tya
        rol
        tax
        pla
        lsr len3
        ldy len3
.endif
        sta rem
        stx rem+1
        tya
        beq @x
        inc rem
        bne @y
        inc rem+1
@y:     sta last
        rts
@x:     lda #<BPS
        sta last
        rts
.endif
; ------------------------------------------------ directory
rddir:  lda #0
        sta n
        sta n+1
.if ::SPARTA
        sta hdr
.endif
        lda #<list
        sta p
        lda #>list
        sta p+1
.if ::SPARTA
        lda dirsec
        ldx dirsec+1
        jsr safesec
        bne derr0
        lda buf+4
        ldx buf+5
        jsr safesec
        beq rdok
derr0:  ldx #<msgerr
        ldy #>msgerr
        stx emsg
        sty emsg+1
        rts
rdok:   lda buf+1
        sta pardir
        lda buf+2
        sta pardir+1
        ldx #2
@l:     lda buf+3,x
        sta len3,x
        dex
        bpl @l
        jsr size
        lda dirsec
        sta nxt
        lda dirsec+1
        sta nxt+1
        jsr openi
        bne derr0
@e:     lda eof
        bne @done
        ldx #0
@g:     stx t
        jsr get
        ldx t
        sta entb,x
        inx
        cpx #23
        beq @have
        lda eof
        beq @g
@done:  rts
@have:  lda hdr                 ; the first one is the header
        bne @real
        inc hdr
        bne @e
@real:  lda entb
        beq @done
        and #$18
        cmp #8
        bne @e
        ldy #0
        lda entb+1
        sta (p),y
        iny
        lda entb+2
        sta (p),y
        iny
        lda entb+3
        sta (p),y
        iny
        lda entb+4
        sta (p),y
        iny
        lda entb
        and #$20
        beq @f
        lda #$80
@f:     ora entb+5
        sta (p),y
        ldx #0
        iny
@nm:    lda entb+6,x
        sta (p),y
        iny
        inx
        cpx #11
        bne @nm
        jsr addent
        jmp @e
.else
        lda dirsec
        sta t2
        lda dirsec+1
        sta t2+1
        lda #8
        sta row
@s:     lda t2
        ldx t2+1
        jsr safesec
        bne derr
        ldx #0
@e:     stx t
        lda buf,x
        beq @done
        bmi @next
        ldy #0
        lda buf+3,x
        sta (p),y
        iny
        lda buf+4,x
        sta (p),y
        iny
        lda buf,x
        and #4
        beq @m
        lda #$FF
@m:     ora #3
        sta (p),y
        iny
        iny
        lda buf,x
        and #$10
        beq @f
        lda #$80
@f:     sta (p),y
        iny
@nm:    lda buf+5,x
        sta (p),y
        iny
        inx
        cpy #16
        bne @nm
        jsr addent
@next:  lda t
        clc
        adc #16
        tax
        bpl @e
        inc t2
        bne @i
        inc t2+1
@i:     dec row
        bne @s
@done:  rts
derr:   ldx #<msgerr
        ldy #>msgerr
        stx emsg
        sty emsg+1
        rts
.endif

safesec:                        ; read sector A/X, Z clear = error
        sta t
        lda #<uierr
        sta errv+1
        lda #>uierr
        sta errv+2
        lda t
        pha
        txa
        tsx
        inx
        stx savs
        tax
        pla
        jsr rdsec
        lda #0
        rts

addent: ldy #4                  ; keep it unless it is a system file
        lda (p),y
        bmi @ok
        ldx #2
@s:     ldy extofs,x
        lda (p),y
        cmp extsys,x
        bne @ns
        dex
        bpl @s
@skip:  rts
@ns:
.if ::SPARTA
        ldx #2
@s2:    ldy extofs,x
        lda (p),y
        cmp extdos,x
        bne @ok
        dex
        bpl @s2
        rts
.endif
@ok:    lda n+1
        cmp #>LMAX
        bcs @full
        lda p
        adc #16
        sta p
        bcc @c
        inc p+1
@c:     inc n
        bne @full
        inc n+1
@full:  rts
extofs: .byte 13,14,15
extsys: .byte "SYS"
extdos: .byte "DOS"

; ------------------------------------------------ screen
edit:   lda #$40                ; colour changes off
        sta $D40E
        ldx #0                  ; close and open E: with RAMTOP where it is now
        lda #$0C
        sta $342
        jsr CIOV
        lda olddli
        sta $200
        lda olddli+1
        sta $201
        ldx #0
        lda #3
        sta $342
        lda #<ename
        sta $344
        lda #>ename
        sta $345
        lda #$0C
        sta $34A
        lda #0
        sta $34B
        jsr CIOV
        lda #$CA
        sta $2C5
        lda #$94
        sta $2C6
        lda #0
        sta $2C8
        lda #$28
        sta $2C4
        lda #$46
        sta $2C7
        lda #1                  ; no cursor
        sta $2F0
        ldy #0
        lda ($5E),y
        and #$7F
        sta ($5E),y
        rts
ename:  .byte "E:",$9B

; ------------------------------------------------ colours
; The screen is 24 rows of 40 bytes.  colors makes a display list for it and a table
; of colours for each line, which the display list interrupt puts in place.
dl=$600
lbg=$680                        ; background of each line of the display list
ltx=$698                        ; letters
lbk=$6B0                        ; border
lch=$6C8                        ; character set
colors: lda #$40
        sta $D40E
        ldx theme
        lda tmove,x
        sta move
        lda #0
        sta phase
        sta kk
        lda #$FF
        sta hik
        lda tlo,x
        sta p
        sta d0+1
        lda thi,x
        sta p+1
        sta d0+2
        lda ttlo,x
        sta ttab+1
        lda tthi,x
        sta ttab+2
        jsr ttab8               ; without the interrupt: one colour of the fade
        sta $2C4
        lda tacc,x
        sta $2C7
        lda tlum,x
        sta $2C5
        sta lums
        lda tlumb,x
        sta lums+1
        lda tbord,x
        sta bord
        ldx #0                  ; X: place in the display list
        lda #$70
        jsr dlx
        lda big
        bne @b0
        lda #$70
        jsr dlx
@b0:    lda #$F0
        jsr dlx
        lda $58
        sta scr
        lda $59
        sta scr+1
        lda #0
        sta row
@row:   lda #2                  ; what kind of line is this?
        ldy row
        bne @r1
        ldy big
        beq @mode
        lda #7                  ; the title
        ldy two
        beq @mode
        lda #$46
        jsr dladr
        lda #6
        jsr dlx
        jmp @tab
@r1:    ldy isz
        cpy #2
        bcc @mode
        ldy row
        cpy #2
        bcc @mode
        cpy #20
        bcs @mode
        lda isz                 ; items in wide letters
        adc #4
@mode:  ora #$40
        ldy row
        bne @dli
        ldy big
        bne @nod                ; the title interrupt does the next line as well
@dli:   cpy #23
        beq @nod
        ora #$80
@nod:   jsr dladr
@tab:   stx t2
        jsr tabs
        inc kk
        jsr rowh                ; next row
        tay
@adv:   clc
        lda scr
        adc #40
        sta scr
        bcc @a1
        inc scr+1
@a1:    inc row
        dey
        bne @adv
        ldx t2
        lda row
        cmp #24
        bcc @row
        lda #$41
        jsr dlx
        lda #<dl
        sta $230
        jsr dlx
        lda #>dl
        sta $231
        jsr dlx
        lda #<dli
        sta $200
        lda #>dli
        sta $201
        lda #$C0
        sta $D40E
anim:   lda move
        beq @s
        lda $14
        and #$F8
        asl
        sta phase
@s:
d0:     lda $FFFF
        clc
        adc phase
        sta $2C6
        ldy bord
        beq @f
        tya
@f:     sta $2C8
        rts
dladr:  jsr dlx                 ; mode A with its address
        lda scr
        jsr dlx
        lda scr+1
dlx:    sta dl,x
        inx
        rts
ttab8:  lda ttab+1
        sta t2
        lda ttab+2
        sta t2+1
        ldy #8
        lda (t2),y
        rts
; A = rows that the line at row takes: 2 for large items
rowh:   lda isz
        cmp #3
        bne @1
        lda row
        cmp #2
        bcc @1
        cmp #20
        bcs @1
        lda #2
        rts
@1:     lda #1
        rts
; colours of line kk at row
tabs:   ldx kk
        ldy row
        lda (p),y
        sta lbg,x
        sta lbk,x
        lda bord
        beq @nb
        cpy #0
        beq @sb
        lda isz                 ; behind wide letters the border is the background
        cmp #2
        bcs @nb
        lda bord
@sb:    sta lbk,x
@nb:    lda isz                 ; Silver: every other item is darker
        lsr
        tya
        bcc @p1
        cpy #2
        bcc @p1
        cpy #20
        bcs @p1
        lsr
        eor #1
@p1:    and #1
        tay
        lda lums,y
        beq @bl
        sta t+1
        lda lbg,x
        and #$F0
        ora t+1
@bl:    sta ltx,x
        lda #$E0
        ldy isz
        dey
        bne @ch
        ldy row
        cpy #2
        bcc @ch
        cpy #20
        bcs @ch
        lda #>CHTOP
        pha
        tya
        lsr
        pla
        bcc @ch
        lda #>CHBOT
@ch:    sta lch,x
        rts
; the first interrupt, in the blank lines at the top: wait for the top, then do the title
dli:    pha
        lda $D40B
        cmp #16
        bcs dlinx
        txa
        pha
        tya
        pha
        lda #<dliln
        sta $200
        lda #>dliln
        sta $201
        ldx #0
        jsr prep
        lda big
        beq dlin2
        lda pbk+1               ; the title: 16 lines, a colour for each
        sta $D01A
        ldy #0
ttab:   lda $FFFF,y
        clc
        adc phase
        sta $D40A
        sta $D016
        iny
        cpy #16
        bne ttab
        ldx #1
        jsr prep
dlin2:  jsr dlset
        jmp dlnext
dlinx:  pla
        rti
; the others.  No time to lose before the end of the line, so the values are ready
dliln:  pha
        jsr dlset
        txa
        pha
        tya
        pha
dlnext: ldx dk
        inx
        jsr prep
        cpx kk
        bcc @x
        lda #<dli               ; that was the last one
        sta $200
        lda #>dli
        sta $201
@x:     pla
        tay
        pla
        tax
        pla
        rti
dlset:
pch:    lda #0
        sta $D40A
        sta $D409
pbk:    lda #0
        sta $D01A
pbg:    lda #0
        sta $D018
ptx:    lda #0
        sta $D017
        sta $D016
        rts
prep:   stx dk                  ; have the values for line X ready
        lda lbg,x
        clc
        adc phase
        sta pbg+1
        lda lbk,x
        clc
        adc phase
        sta pbk+1
        lda ltx,x
        clc
        adc phase
        sta ptx+1
        lda lch,x
        sta pch+1
        rts
; the tall letters: every line of the ROM letters twice, in two character sets
mktall: lda #0
        sta p
        sta scr
        sta t
        sta t2+1
        lda #$E0
        sta p+1
        lda #>CHTOP
        sta scr+1
        lda #>CHBOT
        sta t+1
@ch:    ldy #0
@l:     lda (p),y
        pha
        tya
        and #3
        asl
        sta t2
        cpy #4
        ldy t2
        pla
        bcs @bot
        sta (scr),y
        iny
        sta (scr),y
        bcc @n
@bot:   sta (t),y
        iny
        sta (t),y
@n:     inc t2+1                ; next line of the letter
        lda t2+1
        and #7
        tay
        bne @l
        clc
        lda p
        adc #8
        sta p
        sta scr
        sta t
        bcc @ch
        inc p+1
        inc scr+1
        inc t+1
        lda p+1
        cmp #$E4
        bne @ch
        rts
dk:     .byte 0
kk:     .byte 0
hik:    .byte $FF               ; line with swapped colours
isz:    .byte 0
rows:   .byte 0
pgsz:   .byte 0
voff:   .byte 0
hcol:   .byte 0
trows:  .byte 18,9,18,9
tpgsz:  .byte 36,18,18,9
bord:   .byte 0
two:    .byte 0
lums:   .byte 0,0               ; letters on even and odd lines
move:   .byte 0
olddli: .word 0
phase:  .byte 0
tnext:  .byte 1,4,3,5,11,6,7,8,9,10,0,2
tdata:
tlum:   .byte $0A,$0A,$0E,$0C,$0E,$0A,$00,$0A,$0E,$0E,$0E,$0E
tlumb:  .byte $0A,$0A,$0E,$0C,$0E,$0A,$00,$0A,$0E,$0E,$0E,$0A
tmove:  .byte 0,0,0,1,0,0,0,0,0,0,0,0
tbord:  .byte 0,0,0,0,0,0,0,$8A,0,0,0,0
tacc:   .byte $1A,$1A,$1E,$0E,$08,$1E,$44,$0E,$1E,$1C,$8C,$08
tlo:    .lobytes tblue,tgreen,tsun,train,tblack,tamber,tpaper,tc64,tocean,tfire,tneon,tblack
thi:    .hibytes tblue,tgreen,tsun,train,tblack,tamber,tpaper,tc64,tocean,tfire,tneon,tblack
ttlo:   .lobytes hblue,hgreen,hsun,hrain,hblack,hamber,hpaper,hc64,hocean,hfire,hneon,hsilver
tthi:   .hibytes hblue,hgreen,hsun,hrain,hblack,hamber,hpaper,hc64,hocean,hfire,hneon,hsilver
tamber: .res 24,$20
tpaper: .res 24,$0C
tc64:   .res 24,$82
tocean: .byte $A6,$A6,$A4,$A4,$A4,$A2,$A2,$A2,$A2,$94,$94,$94,$94,$92,$92,$92,$92,$92,$90,$90,$90,$90,$90,$90
tfire:  .byte $00,$00,$00,$00,$00,$00,$00,$40,$40,$40,$40,$42,$42,$42,$42,$32,$32,$32,$34,$34,$34,$36,$36,$36
tneon:  .byte $60,$60,$60,$60,$62,$62,$62,$52,$52,$52,$52,$54,$54,$54,$54,$44,$44,$44,$44,$44,$42,$42,$40,$40
hblue:  .byte $9E,$9E,$9E,$9C,$9C,$9C,$9A,$9A,$9A,$98,$98,$98,$96,$96,$96,$96
hgreen: .byte $CE,$CE,$CE,$CE,$CC,$CC,$CC,$CC,$CA,$CA,$CA,$CA,$C8,$C8,$C8,$C8
hblack: .byte $0E,$0E,$0E,$0C,$0C,$0A,$0A,$08,$08,$0A,$0A,$0C,$0C,$0E,$0E,$0E
hsun:   .byte $1E,$1E,$1E,$1E,$1C,$1C,$2C,$2C,$2A,$2A,$3A,$3A,$3C,$3C,$4C,$4C
hrain:  .byte $1C,$2C,$3C,$3C,$4C,$4C,$5C,$6C,$6C,$7C,$8C,$8C,$9C,$AC,$BC,$CC
hamber: .byte $2E,$2E,$2C,$2C,$2C,$2A,$2A,$2A,$28,$28,$28,$28,$26,$26,$26,$26
hpaper: .byte $44,$44,$44,$44,$42,$42,$42,$42,$52,$52,$62,$62,$72,$72,$72,$72
hc64:   .res 16,$82
hocean: .byte $0E,$0E,$0E,$0E,$BE,$BE,$BC,$BC,$AC,$AC,$AC,$AA,$AA,$9C,$9C,$9C
hfire:  .byte $1E,$1E,$1E,$1E,$1C,$1C,$2C,$2C,$3C,$3C,$3A,$3A,$4A,$4A,$48,$48
hsilver:.byte $0E,$0E,$0E,$0C,$0A,$08,$06,$06,$08,$0A,$0C,$0E,$0E,$0C,$0A,$08
hneon:  .byte $7A,$7A,$7C,$8C,$8E,$0E,$0E,$0E,$56,$58,$5A,$5A,$5C,$5C,$5E,$5E
tblue:  .res 24,$90
tgreen: .res 24,$C0
tblack: .res 24,$00
tsun:   .byte $50,$50,$50,$52,$52,$52,$42,$42,$42,$44,$44,$44,$34,$34,$34,$34,$24,$24,$24,$26,$26,$26,$28,$28
train:  .byte $12,$22,$32,$42,$52,$62,$72,$82,$92,$A2,$B2,$C2,$D2,$E2,$F2,$02,$12,$22,$32,$42,$52,$62,$72,$82

; the title in the first screen line, centred: 20 letters, or 2 x 20 when it is longer
bigt:   lda #0
        sta two
        ldx title
        cpx #21
        bcc @one
        inc two
        ldx #20                 ; break at the last space that fits
@s:     lda title+1,x
        cmp #' '
        beq @brk
        dex
        cpx #9
        bne @s
        ldx #20
        stx t
        ldy #20
        bne @second
@brk:   stx t
        inx
        txa
        tay
@second:sty t2                  ; second line starts here
        ldx t2
        lda title
        sec
        sbc t2
        ldy #20
        jsr @put
        ldx t
@one:   txa
        ldx #0
        ldy #0
@put:   sta t2+1                ; A letters from title+1+X, to the line at Y
        sty row
        lda #20
        sec
        sbc t2+1
        bcs @p0
        lda #20
        sta t2+1
        lda #0
@p0:    lsr
        clc
        adc row
        tay
@p:     lda t2+1
        beq @x
        dec t2+1
        lda title+1,x
        cmp #'a'
        bcc @u
        and #$DF
@u:     sec
        sbc #$20
        and #$3F
        sta ($58),y
        iny
        inx
        bne @p
@x:     rts
draw:   lda $58                 ; clear 960 bytes
        sta scr
        lda $59
        sta scr+1
        ldx #3
        ldy #0
        tya
@c:     sta (scr),y
        iny
        bne @c
        inc scr+1
        dex
        bne @c
@c4:    sta (scr),y
        iny
        cpy #192
        bne @c4
        ldx big
        bne @big
        ldx #0                  ; small title: a bar across the top
        jsr rowadr
        ldy #39
        lda #$80
@b:     sta (scr),y
        dey
        bpl @b
        lda #40
        sec
        sbc title
        lsr
        tay
        ldx #0
@t:     cpx title
        beq @col
        lda title+1,x
        jsr ascr
        ora #$80
        sta (scr),y
        iny
        inx
        bne @t
@big:   jsr bigt
@col:   jsr colors
@td:    sec                     ; lines on this page
        lda n
        sbc top
        tax
        lda n+1
        sbc top+1
        bne @36
        cpx pgsz
        bcc @ok
@36:    ldx pgsz
@ok:    stx cnt
        lda #0                  ; where they start
        sta voff
        lda isz
        and #2
        eor #2
        lsr
        adc #2                  ; column 3, or 2 of the 20 wide ones
        sta hcol
        lda iopt
        and #4
        beq @nc
        lda n+1
        bne @nc
        lda rows                ; a short list goes in the middle
        sec
        sbc n
        bcc @nc
        lsr
        sta voff
        lda isz
        cmp #2
        bcs @nc
        lda #12
        sta hcol
@nc:
        lda #0
        sta row
@l:     lda row
        cmp cnt
        beq @ld
        jsr line
        inc row
        bne @l
@ld:    ldx #<msghelp
        ldy #>msghelp
        lda #22
        jsr puts
        lda n+1                 ; more than one page?
        bne @pg
        lda pgsz
        cmp n
        bcs @np
@pg:    ldx #<msgpage
        ldy #>msgpage
        lda #23
        jsr puts
@np:    lda emsg+1
        beq @ne
        tay
        ldx emsg
        lda #0
        sta emsg+1
        jsr status
        jmp hi
@ne:    lda cnt
        beq @no
        jmp hi
@no:
        ldx #<msgnone
        ldy #>msgnone
        jsr status
        rts
; the highlighted line: inverse, or for wide letters a bar in other colours
hi:     lda #$80
        .byte $2C
unhi:   lda #0
        sta t
        lda cnt
        beq @x
        lda isz
        cmp #2
        bcs @bar
        lda cur
        jsr cell
        ldy #15
@l:     lda (scr),y
        and #$7F
        ora t
        sta (scr),y
        dey
        bpl @l
        jmp dup
@bar:   ldx hik
        lda t
        beq @off
        cpx #$FF
        bne @x
        lda cur
        clc
        adc voff
        adc #2                  ; line in the display list
        tax
        stx hik
        jsr @swap
        lda #0
        beq @lab
@off:   cpx #$FF
        beq @x
        jsr @swap
        lda #$FF
        sta hik
        lda #$C0
@lab:   sta t                   ; its letter: like the name, or in the other colour
        lda cur
        jsr cell
        ldy #1
        lda (scr),y
        and #$3F
        ora t
        sta (scr),y
@x:     rts
@swap:  lda lbg,x
        ldy ltx,x
        sta ltx,x
        tya
        sta lbg,x
        sta lbk,x
        rts
; tall letters: the second half of the line is the same text
dup:    lda isz
        cmp #1
        bne @x
        ldx #16
        ldy #0
@l:     lda (scr),y
        pha
        tya
        clc
        adc #40
        tay
        pla
        sta (scr),y
        tya
        sec
        sbc #39
        tay
        dex
        bne @l
@x:     rts

; scr = where line A goes
cell:   ldy hcol
        cmp rows
        bcc @c1
        sbc rows
        ldy #21
@c1:    sty t+1
        clc
        adc voff
        tax
        lda isz                 ; tall and large: two rows each
        lsr
        txa
        bcc @c2
        asl
        clc
@c2:    adc #2
        tax
        jsr rowadr
        clc
        lda scr
        adc t+1
        sta scr
        bcc @x
        inc scr+1
@x:     rts
rowadr: lda $58                 ; scr = start of screen line X
        sta scr
        lda $59
        sta scr+1
@l:     dex
        bmi @x
        clc
        lda scr
        adc #40
        sta scr
        bcc @l
        inc scr+1
        bne @l
@x:     rts
; ent = entry for line A
entry:  clc
        adc top
        sta ent
        lda top+1
        adc #0
        ldx #4
@s:     asl ent
        rol
        dex
        bne @s
        adc #>list
        sta ent+1
        rts
; draw line A:  " X  NAME.EXT  "
line:   pha
        jsr cell
        pla
        pha
        tax
        lda labels,x
        jsr ascr
        ldy #1
        sta (scr),y
        pla
        jsr entry
        lda #3
        sta t+1                 ; column
        ldx #5
@n:     cpx #13
        bne @nd
        txa                     ; extension there?
        tay
        lda (ent),y
        cmp #' '
        beq @end
        lda #14
        ldy t+1
        sta (scr),y
        inc t+1
@nd:    txa
        tay
        lda (ent),y
        cmp #' '
        beq @sp
        jsr ascr
        ldy t+1
        sta (scr),y
        inc t+1
@sp:    inx
        cpx #16
        bne @n
@end:   ldy #4
        lda (ent),y
        bpl @x
        ldy t+1
        lda #30                 ; > marks a directory
        cpy #15
        bcc @pd
        ldy #15
@pd:    sta (scr),y
@x:     lda isz
        cmp #2
        bcs @wd
        jmp dup
@wd:
        ldy #15                 ; wide letters: 64 characters, and the letter in its own colour
@w:     lda (scr),y
        and #$3F
        sta (scr),y
        dey
        bpl @w
        ldy #1
        lda (scr),y
        ora #$C0
        sta (scr),y
        rts
; text at X/Y (zero ended) on screen line A, centred
status: lda #21
puts:   stx p
        sty p+1
        tax
        jsr rowadr
        ldy #39
        lda #0
@c:     sta (scr),y
        dey
        bpl @c
        ldy #0
@len:   lda (p),y
        beq @l
        iny
        bne @len
@l:     sty t
        lda #40
        sec
        sbc t
        lsr
        clc
        adc scr
        sta scr
        bcc @h
        inc scr+1
@h:     ldy #0
@p:     lda (p),y
        beq @x
        jsr ascr
        sta (scr),y
        iny
        bne @p
@x:     rts
ascr:   and #$7F                ; ATASCII to screen code
        cmp #$20
        bcs @a
        ora #$40
        rts
@a:     cmp #$60
        bcs @x
        sbc #$1F
@x:     rts
msghelp:.byte "Letter, or arrows/joystick + RETURN/fire",0
msgpage:.byte "SPACE for more",0
msgbad: .byte "That is not an XEX program",0
msgerr: .byte "Disk read error",0
msgnone:.byte "Nothing here. ESC goes back",0
msgload:.byte "Loading",0
labels: .byte "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"
keys:   .byte $3F,$15,$12,$3A,$2A,$38,$3D,$39,$0D,$01,$05,$00,$25,$23,$08,$0A,$2F
        .byte $28,$3E,$2D,$0B,$10,$2E,$16,$2B,$17,$32,$1F,$1E,$1A,$18,$1D,$1B,$33,$35,$30
emsg:   .word 0
savs:   .byte 0
nmbuf:  .res 13
dirsec: .word 0
.if ::SPARTA
pardir: .word 0
len3:   .res 3
hdr:    .byte 0
entb:   .res 23
.else
stklo:  .res 16
stkhi:  .res 16
.endif

