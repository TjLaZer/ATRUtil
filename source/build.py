"""Patches Ken Siders' AtrUtil.exe 1.13 -> 1.14.x with SpartaDOS support.
usage: build.py AtrUtil.exe out.exe      (needs i686-w64-mingw32-gcc and pefile)"""
import sys,struct,subprocess,hashlib,os,tempfile,pefile
src,out=sys.argv[1:3]; here=os.path.dirname(os.path.abspath(__file__))
raw=bytearray(open(src,'rb').read())
assert hashlib.sha1(raw).hexdigest()=='ecea044afc46295d3c9bf2c7c7d38132b0e72733','not the original AtrUtil 1.13'
B=0x400000; tmp=os.path.join(tempfile.gettempdir(),'sparta_blob.exe')
subprocess.check_call(['i686-w64-mingw32-gcc','-m32','-march=pentium','-Os','-Wall','-Wno-misleading-indentation','-Wno-address-of-packed-member','-ffreestanding','-fno-builtin','-fno-tree-loop-distribute-patterns',
  '-mno-stack-arg-probe','-fno-asynchronous-unwind-tables','-fno-ident','-mpreferred-stack-boundary=2','-nostdlib',here+'/sparta.c','-o',tmp,
  '-Wl,--image-base,0x400000,-Ttext,0x425000,-e,_DllMain@12,--disable-dynamicbase,--disable-nxcompat,--disable-reloc-section','-lkernel32','-luser32','-lshell32','-lole32'])
blob=pefile.PE(tmp)
sym={}
for l in subprocess.check_output(['i686-w64-mingw32-nm',tmp],text=True).split('\n'):
    p=l.split()
    if len(p)==3: sym[p[2].lstrip('_').split('@')[0]]=int(p[0],16)
pe=pefile.PE(data=bytes(raw)); secs=pe.sections
def off(va): return pe.get_offset_from_rva(va-B)
def rel(site,target,op=0xe8,pad=0):
    o=off(site); raw[o:o+5+pad]=bytes([op])+struct.pack('<i',target-site-5)+b'\x90'*pad
def isn(site): return struct.unpack_from('<i',raw,off(site)+1)[0]+site+5
# --- redirect calls: site -> (original target, new target)
def redirect(sites,orig,new):
    for s in sites:
        assert raw[off(s)]==0xe8 and isn(s)==orig,hex(s); rel(s,sym[new])
redirect([0x401233,0x403401,0x40371a,0x4075cf,0x40e823,0x40fd33,0x4108df,0x410a20,0x410b61,0x410ca2,0x410d1f,0x410dbe,0x4113d2,0x41179d],0x4069e3,'hook_open')
redirect([0x40eea5],0x407bfe,'hook_entry')
redirect([0x40de35],0x40ab7b,'hook_insert')
redirect([0x40d39f,0x40e308],0x409516,'hook_extract')
redirect([0x40eb8c],0x40a1c6,'hook_delete')
redirect([0x411a12],0x40a4f0,'hook_lock')
redirect([0x411d90],0x40a646,'hook_unlock')
redirect([0x4111e8],0x40b573,'hook_rename')
redirect([0x40f553],0x40948c,'hook_size')
redirect([0x401285,0x40129f,0x4062b6,0x4062d0],0x40b058,'hook_format')
redirect([0x401311],0x40b058,'stub_fmtdlg')
redirect([0x40cadf,0x411464],0x40caee,'hook_doextract')
redirect([0x40cb98,0x40cbb2,0x40e02f,0x40e049,0x40f299,0x40f2b3],0x409788,'hook_guard_ro')
redirect([0x40db3b,0x40db55,0x40e9da,0x40e9f4,0x410fbc,0x410fd6,0x411860,0x41187a,0x411bde,0x411bf8],0x409788,'hook_guard_rw')
redirect([0x40ed2a],0x401640,'hook_title')
redirect([0x401d59,0x401d84],0x4022d0,'hook_props')
sel=[a for a in range(0x401000,0x413cc0) if raw[off(a)]==0xe8 and isn(a)==0x40d808]; assert len(sel)>=8
redirect(sel,0x40d808,'hook_selchange')
assert raw[off(0x40628b):off(0x40628b)+10]==bytes.fromhex('c785b0ecffff00000000')
rel(0x40628b,sym['stub_create'],pad=5)
redirect([0x40da6e,0x40e961],0x409788,'hook_guard_ed')
redirect([0x40f9e8],0x40309a,'hook_xfdin')
redirect([0x40c34f,0x40c7d8],0x40f7e2,'hook_openpath'); redirect([0x40f8f8,0x40fa24,0x40fc79],0x4123a0,'hook_isext'); redirect([0x40fd5f],0x413e92,'hook_openfmt')
redirect([0x410aac],0x4033c0,'hook_xfdout')
redirect([0x410bed],0x4036d9,'hook_xfdshort')
redirect([0x41054e],0x413efe,'hook_savedlg')
redirect([0x411715],0x407642,'hook_sort')
redirect([0x40f12e],0x409db1,'hook_used')
assert raw[off(0x40622c):off(0x40622c)+9]==bytes.fromhex('66c785bcecffff0100')
rel(0x40622c,sym['stub_clear']); rel(0x406231,0x40627e,op=0xe9)      # call stub_clear ; jmp past the old loop
VER='1.14.8'; OLDV='Ver 1.13'.encode('utf-16le'); NEWV=('Ver '+VER).encode('utf-16le')
assert len(VER)%2==0        # keeps the main dialog's controls on 4 byte boundaries
# --- file counts: find the FormatMessage call after each text
def fmtsite(lo,hi,text,new):
    t=pe.get_memory_mapped_image().find(text)+B; p=[a for a in range(lo,hi) if raw[off(a)]==0x68 and struct.unpack_from('<I',raw,off(a)+1)[0]==t]
    assert len(p)==1,(text,p); c=p[0]+5
    while raw[off(c)]!=0xe8: c+=1
    assert c-p[0]<20; th=isn(c); assert raw[off(th):off(th)+2]==b'\xff\x25'; rel(c,sym[new]); return th
fm=fmtsite(0x40ece3,0x40f0a6,b'%1!u! File(s), %2!u! Free Secs','stub_nlist')
assert fm==fmtsite(0x40caee,0x40d680,b'%1!u! File(s) Extracted Succesfully!','stub_nextract')
# --- blob sections
bs=[]
for s in blob.sections:
    n=s.Name.rstrip(b'\0').decode(); d=bytearray(s.get_data() if s.SizeOfRawData else b'')
    bs.append([n,s.VirtualAddress,max(s.Misc_VirtualSize,1),d,s.Characteristics])
def poke(va,data):
    for s in bs:
        o=va-B-s[1]
        if 0<=o<len(s[3]): assert o+len(data)<=len(s[3]); s[3][o:o+len(data)]=data; return
    raise SystemExit('poke')
poke(sym['fmtmsg'],struct.pack('<I',fm))
# imports: the original five DLLs plus the block's own
idir=pe.OPTIONAL_HEADER.DATA_DIRECTORY[1]; o=pe.get_offset_from_rva(idir.VirtualAddress)
imp=bytes(raw[o:o+20*5]); assert struct.unpack_from('<5I',raw,o+100)==(0,)*5
bi=blob.OPTIONAL_HEADER.DATA_DIRECTORY[1]; bd=blob.get_data(bi.VirtualAddress,200); n=0
while struct.unpack_from('<I',bd,n*20+12)[0]: n+=1
new=imp+bd[:n*20]+b'\0'*20; assert len(new)<=200; poke(sym['bld_import'],new)
# main window message map: View and list handlers, plus double click
m=bytes(raw[off(0x4157e0):off(0x4157e0)+24*40]); ents=[]
for i in range(40):
    e=list(struct.unpack_from('<6I',m,i*24))
    if e[4]==0 and e[0]==0: break
    if e[0]==0x111 and e[2]==3: assert e[5]==0x40dfab; e[5]=sym['hook_view']
    if e[0]==0x111 and e[2]==1000: assert e[5]==0x40d808; e[5]=sym['hook_selchange']
    ents.append(e)
assert len(ents)==25
for k,(o,n) in {6:(0x40df8b,'hook_insbin'),21:(0x411433,'hook_instxt'),7:(0x40e8c5,'hook_del'),11:(0x410edb,'hook_ren'),19:(0x4117c1,'hook_lck'),17:(0x411b3f,'hook_unl'),8:(0x40c86b,'hook_close'),9:(0x40f663,'hook_save'),15:(0x4101e4,'hook_saveas')}.items():
    m2=[e for e in ents if e[0]==0x111 and e[2]==k]; assert len(m2)==1 and m2[0][5]==o,k; m2[0][5]=sym[n]
ents.append([0x111,0,23,23,12,sym['hook_newdir']]); ents.append([0x111,0,20,20,12,sym['hook_viewas']]); ents.append([0x111,0,27,27,12,sym['hook_convert']]); ents.append([0x111,0,28,28,12,sym['hook_addmenu']]); ents.append([0x111,0,29,29,12,sym['hook_writedos']])
ents.append([0x111,2,1000,1000,12,sym['hook_dblclk']]); ents.append([0]*6)
poke(sym['bld_msgmap'],b''.join(struct.pack('<6I',*e) for e in ents))
struct.pack_into('<I',raw,off(0x4157dc),sym['bld_msgmap'])
assert struct.unpack_from('<I',raw,off(0x415be8))[0]==0x40c173; struct.pack_into('<I',raw,off(0x415be8),sym['hook_init'])
# Create dialog message map: two more size buttons
m=bytes(raw[off(0x415488):off(0x415488)+24*8]); ents=[list(struct.unpack_from('<6I',m,i*24)) for i in range(8)]
assert ents[7]==[0]*6 and ents[0][2]==1014 and struct.unpack_from('<I',raw,off(0x415484))[0]==0x415488
ents[7:7]=[[0x111,0,1028,1028,12,sym['hook_360']],[0x111,0,1029,1029,12,sym['hook_720']]]
poke(sym['bld_msgmap2'],b''.join(struct.pack('<6I',*e) for e in ents)); struct.pack_into('<I',raw,off(0x415484),sym['bld_msgmap2'])
# --- dialogs
def rd(r,p):
    v=struct.unpack_from('<H',r,p)[0]
    if v==0xffff: return r[p:p+4],p+4
    q=p
    while struct.unpack_from('<H',r,q)[0]: q+=2
    return r[p:q+2],q+2
def dlg(r):
    h=list(struct.unpack_from('<IIHhhhh',r,0)); p=18; a=p
    for _ in range(3): _,p=rd(r,p)
    if h[0]&0x40: _,p=rd(r,p+2)
    mid=r[a:p]; it=[]
    for i in range(h[2]):
        p=(p+3)&~3; f=list(struct.unpack_from('<IIhhhhH',r,p)); q=p+18
        c,q2=rd(r,q); t,q3=rd(r,q2); ex=struct.unpack_from('<H',r,q3)[0]; q4=q3+2+ex
        it.append([f,c,t,r[q3:q4]]); p=q4
    return h,mid,it
def mk(h,mid,it):
    h[2]=len(it); o=struct.pack('<IIHhhhh',*h)+mid
    for f,c,t,x in it:
        o+=b'\0'*(-len(o)%4)+struct.pack('<IIhhhhH',*f)+c+t+x
    return o
def exlabel(r,names):       # DIALOGEX: set captions of the given control ids, and make the three button columns wider
    n=struct.unpack_from('<H',r,16)[0]; p=26
    for _ in range(3): _,p=rd(r,p)
    _,p=rd(r,p+6); o=bytearray(r[:p]); struct.pack_into('<H',o,22,struct.unpack_from('<H',o,22)[0]+22)
    for _ in range(n):
        p=(p+3)&~3; o+=b'\0'*(-len(o)%4); h=bytearray(r[p:p+24]); c,q=rd(r,p+24); t,q=rd(r,q); k=struct.unpack_from('<H',r,q)[0]
        i=struct.unpack_from('<I',h,20)[0]; x,y,w=struct.unpack_from('<hhh',h,12)
        if w==35: x,w={203:203,239:248,240:248,276:293,277:293}[x],43
        elif w in(121,301): w+=22     # the group boxes and the file name
        struct.pack_into('<hhh',h,12,x,y,w)
        if i in names: assert t==b'\0\0'; t=(names.pop(i)+'\0').encode('utf-16le')
        o+=h+c+t+r[q:q+2+k]; p=q+2+k
    assert not names; return bytes(o)
U=lambda s:(s+'\0').encode('utf-16le'); BTN=b'\xff\xff\x80\0'; STA=b'\xff\xff\x82\0'
pe2=pefile.PE(data=bytes(raw)); pos=0
for x in [e for e in pe2.DIRECTORY_ENTRY_RESOURCE.entries if e.id==5][0].directory.entries:
    de=x.directory.entries[0].data.struct
    if x.id==102:           # main window: version in the title, two blank buttons get names
        d=exlabel(bytes(pe2.get_data(de.OffsetToData,de.Size)),{23:'New Dir',27:'Convert',28:'Add Menu',29:'Write DOS'})
        assert d.count(OLDV)==1; d=d.replace(OLDV,NEWV)
        poke(sym['bld_res']+pos,d); struct.pack_into('<II',raw,de.get_file_offset(),sym['bld_res']+pos-B,len(d)); pos=(pos+len(d)+7)&~7
    if x.id not in (100,132,135): continue
    h,mid,it=dlg(bytes(pe2.get_data(de.OffsetToData,de.Size)))
    assert mk(list(h),mid,it)==bytes(pe2.get_data(de.OffsetToData,de.Size)),x.id
    if x.id==132:
        for q in it:
            if q[0][3]>=60: q[0][3]+=32
        k=[i for i,q in enumerate(it) if q[0][6]==1014][0]
        it[k+1:k+1]=[[[0x50000009,0,14,60,158,10,1028],BTN,U('DSDD 1440 sectors 256 bytes/sec ~ &360K'),b'\0\0'],
                     [[0x50000009,0,14,76,158,10,1029],BTN,U('DSQD 2880 sectors 256 bytes/sec ~ &720K'),b'\0\0']]
        h[6]+=43; it.append([[0x50000009,0,54,151,60,10,1026],BTN,U('S&partaDOS'),b'\0\0'])
    if x.id==135:
        h[5]+=18; k=[i for i,q in enumerate(it) if q[0][6]==1023][0]
        it.insert(k+1,[[0x50000009,0,204,36,54,10,1026],BTN,U('S&partaDOS'),b'\0\0'])
    if x.id==100:
        assert sum(OLDV in q[2] for q in it)==1
        for q in it:
            if OLDV in q[2]: q[2]=q[2].replace(OLDV,NEWV); q[0][4]=150     # wider, or the number wraps
        u=[q for q in it if 'Last Update'.encode('utf-16le') in q[2]]; assert len(u)==1; u=u[0]
        import datetime,zoneinfo     # the date of this build, in the author's time zone
        t=datetime.datetime.now(zoneinfo.ZoneInfo('America/Los_Angeles'))
        y=u[0][3]; u[0][3]=56; u[0][4]=150; u[2]=U('Last Update: '+t.strftime('%B ')+f'{t.day}, {t.year}')
        h[6]+=11; it.append([[0x50020000,0,41,y,150,8,1039],STA,U('SpartaDOS support and fixes by TjLaZer'),b'\0\0'])
    d=mk(h,mid,it); assert pos+len(d)<=8192
    poke(sym['bld_res']+pos,d); struct.pack_into('<II',raw,de.get_file_offset(),sym['bld_res']+pos-B,len(d)); pos=(pos+len(d)+7)&~7
# the New Directory and Add Menu questions
def ask(title,text,w,radios=()):
    R=[]; H=0; W=186
    if radios:
        rows=(len(radios)+1)//2; y=40; W=420
        group=lambda t,h:R.append(((0x50000007,0,12,y,160,h,65535),BTN,t))
        def pick(first,names,y):
            for i,(k,t) in enumerate(names): R.append(((0x50000009|(0x30000 if i==0 else 0),0,20+76*(i%2),y+10+11*(i//2),70,10,first+k),BTN,t))
        group('Theme',11*rows+12); pick(1031,radios,y); y+=11*rows+15
        group('Title size',24); pick(1051,((0,'S&mall'),(1,'&Large')),y); y+=27
        group('Item size',35); pick(1055,((0,'Small'),(1,'&Tall'),(2,'Wi&de'),(3,'Large')),y); y+=38
        R.append(((0x50030003,0,14,y,150,10,1061),BTN,'Center s&hort lists'))
        R.append(((0x50020000,0,184,10,120,8,1062),STA,'Preview'))
        R.append(((0x5000000d,0,184,21,224,133,1060),STA,''))
        H=y+16-45
    o=struct.pack('<IIHhhhh',0x80c800c0,0,4+len(R),60,40 if radios else 60,W,66+H)+b'\0\0'*2+U(title)+struct.pack('<H',8)+U('MS Sans Serif')
    for f,c,t in (((0x50020000,0,12,10,160,8,65535),STA,text),((0x50810080|(8 if w<100 else 0),0,12,21,w,14,1030),b'\xff\xff\x81\0',''),
              *R,((0x50030001,0,27,45+H,50,14,1),BTN,'OK'),((0x50010000,0,105,45+H,50,14,2),BTN,'Cancel')):
        o+=b'\0'*(-len(o)%4)+struct.pack('<IIhhhhH',*f)+c+U(t)+b'\0\0'
    assert len(o)<=(2048 if radios else 1024),len(o); return o
poke(sym['bld_newdir'],ask('New Directory','Name (up to 8 characters, or 8.3):',98))
poke(sym['bld_title'],ask('Add Menu','Title at the top of the menu:',160,((0,'&Blue'),(1,'&Green screen'),(4,'Black and &white'),(11,'S&ilver'),(2,'&Sunset'),(3,'&Rainbow'),(5,'&Amber'),(6,'&Paper'),(7,'&C64'),(8,'&Ocean'),(9,'&Fire'),(10,'&Neon'))))
# --- append sections
raw=raw[:max(s.PointerToRawData+s.SizeOfRawData for s in secs)]
raw+=b'\0'*(-len(raw)%0x200)
sh=secs[-1].get_file_offset()+40; ho=pe.OPTIONAL_HEADER.SizeOfHeaders; exp=0x25000
names={'.text':b'.sparta','.data':b'.spdata','.rdata':b'.sprdata','.bss':b'.spbss','.idata':b'.spidata'}
for n,va,vs,d,ch in bs:
    assert va==exp,(n,hex(va),hex(exp)); exp=va+((vs+0xfff)&~0xfff)
    d=bytes(d)+b'\0'*(-len(d)%0x200)
    assert sh+40<=ho
    struct.pack_into('<8sIIIIIIHHI',raw,sh,names[n],vs,va,len(d),len(raw) if d else 0,0,0,0,0,ch&0xe00000e0); sh+=40
    raw+=d
fh=pe.FILE_HEADER.get_file_offset(); oh=pe.OPTIONAL_HEADER.get_file_offset()
struct.pack_into('<H',raw,fh+2,len(secs)+len(bs))
struct.pack_into('<H',raw,fh+18,pe.FILE_HEADER.Characteristics|1)         # no relocations: always loads at 0x400000
struct.pack_into('<I',raw,oh+56,exp)
struct.pack_into('<II',raw,oh+96+8,sym['bld_import']-B,len(new))
struct.pack_into('<II',raw,oh+96+40,0,0); struct.pack_into('<II',raw,oh+96+88,0,0)
struct.pack_into('<I',raw,oh+64,0)
ck=pefile.PE(data=bytes(raw)).generate_checksum(); struct.pack_into('<I',raw,oh+64,ck)
open(out,'wb').write(raw); print('built',out,len(raw),{k:hex(v) for k,v in sym.items() if 'hook' in k or 'stub' in k})
