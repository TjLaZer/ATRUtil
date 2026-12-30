; AtrUtil menu - boot sectors.  Finds MENU.SYS in the main directory, loads it
; at $1800 and starts it.  Assemble with -D SPARTA=0/1 -D BPS=128/256
        .setcpu "6502"
SIOV=$E459
secn=$CB
ptr=$CD
buf=$400
left=$CF
        .code
.if SPARTA
        .org $3080
map=$4000                       ; copy of the sector map
dir=$4100
start:  lda $3009               ; main directory
        ldx $300A
        ldy #>dir
        jsr lmap
        lda #<(dir+23)
        sta ptr
        lda #>(dir+23)
        sta ptr+1
find:   ldy #0
        lda (ptr),y
        beq fail
        and #$38
        cmp #$08
        bne next
        ldy #16
@c:     lda (ptr),y
        cmp name-6,y
        bne next
        dey
        cpy #5
        bne @c
        ldy #2
        lda (ptr),y
        tax
        dey
        lda (ptr),y
        ldy #$18
        jsr lmap
        jmp $1800
next:   clc
        lda ptr
        adc #23
        sta ptr
        bcc @n
        inc ptr+1
@n:     lda ptr+1
        cmp #$9C
        bcc find
fail:   sec
        rts
; load what the map sector A/X lists, to page Y
lmap:   sty left                ; keep the page
        pha
        lda #0
        sta $304
        ldy #>map
        sty $305
        pla
        jsr read
        lda #0
        sta $304
        sta left+1
        lda left
        sta $305
        ldy #4
@l:     ldx map+1,y
        lda map,y
        bne @r
        cpx #0
        beq @x
@r:     sty $D0
        jsr read
        clc
        lda $304
        adc #<BPS
        sta $304
        lda $305
        adc #>BPS
        sta $305
        cmp #$9C
        bcs @x
        ldy $D0
        iny
        iny
        cpy #<BPS
        bne @l
        ldy #0                  ; zero the end mark for the search
@x:     lda $304
        sta ptr
        lda $305
        sta ptr+1
        ldy #0
        tya
        sta (ptr),y
        rts
.else
        .org $700
        .byte 0,3
        .word $700,$E4C0
start:  lda #<361
        sta secn
        lda #>361
        sta secn+1
        lda #0
        sta $304
        lda #>buf
        sta $305
dsec:   lda secn
        ldx secn+1
        jsr read
        ldy #0
dent:   lda buf,y
        beq fail
        bmi @no
        and #$10
        bne @no
        tya
        pha
        ldx #0
@c:     lda buf+5,y
        cmp name,x
        bne @p
        iny
        inx
        cpx #11
        bne @c
        pla
        tay
        jmp load
@p:     pla
        tay
@no:    tya
        clc
        adc #16
        tay
        bpl dent
        inc secn
        lda secn
        cmp #<369
        bne dsec
fail:   sec
        rts
load:   lda buf,y
        and #4
        beq @m
        lda #$FF
@m:     ora #3
        sta mask+1
        lda #0
        sta ptr
        lda #$18
        sta ptr+1
        lda buf+3,y
        ldx buf+4,y
lnext:  jsr read
        ldy #0
@b:     lda buf,y
        sta (ptr),y
        iny
        cpy buf+BPS-1
        bne @b
        tya
        clc
        adc ptr
        sta ptr
        bcc @h
        inc ptr+1
@h:     lda buf+BPS-3
mask:   and #3
        tax
        ora buf+BPS-2
        beq @go
        lda buf+BPS-2
        jmp lnext
@go:    jmp $1800
.endif
; read sector A/X to where $304 points
read:   sta $30A
        stx $30B
        lda #$31
        sta $300
        lda #1
        sta $301
        lda #$52
        sta $302
        lda #$40
        sta $303
        lda #15
        sta $306
        lda #<BPS
        sta $308
        lda #>BPS
        sta $309
        jsr SIOV
        bmi @e
        rts
@e:     pla
        pla
        sec
        rts
name:   .byte "MENU    SYS"
