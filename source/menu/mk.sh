set -e; cd "$(dirname "$0")"
for s in 0 1; do for b in 128 256; do for f in boot menu; do
 ca65 -D SPARTA=$s -D BPS=$b $f.s -o /tmp/x.o && ld65 -C raw.cfg /tmp/x.o -o ${f}_$s$b.bin || exit 1; done; done; done
wc -c *.bin
python3 - <<'P'
o='/* made by menu/mk.sh from boot.s and menu.s */\n'
for f in('boot','menu'):
    L=[]
    for k,t in enumerate(('0128','0256','1128','1256')):
        d=open(f'{f}_{t}.bin','rb').read();L.append(len(d));o+=f'static const u8 m{f}_{k}[]={{'+','.join(map(str,d))+'};\n'
    o+=f'static const u8*const m{f}[]={{m{f}_0,m{f}_1,m{f}_2,m{f}_3}};\nstatic const u16 m{f}len[]={{{",".join(map(str,L))}}};\n'
open('../menu_bin.h','w').write(o)
P
