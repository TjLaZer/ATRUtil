/* SpartaDOS file system support for Ken Siders' AtrUtil 1.13 (-> 1.14)
 * Added 2026 for TjLaZer.  This file is compiled to a flat block that is
 * placed in a new section (.sparta) of AtrUtil.exe; build.py redirects the
 * original program's calls to the hook_* functions below.  Every hook hands
 * the call to Ken's original routine unless the open image is SpartaDOS.
 *
 * Handles file system $20 (SpartaDOS 2.x/3.x, BW-DOS, SDX 4.2x) and $21
 * (SDX 4.4x) with 128, 256 and 512 byte sectors, plus $11 (SpartaDOS 1.x)
 * read-only.
 */
#define COBJMACROS
#define CINTERFACE
#include <windows.h>
#include <shellapi.h>
#include <ole2.h>
#include <shlobj.h>

typedef unsigned char u8; typedef unsigned short u16; typedef unsigned int u32;
typedef void FILE_;
#define M_HWND 0x20      /* CWnd::m_hWnd in MFC40 */
#undef THIS
#define THIS __attribute__((thiscall))
#define SEC_ __attribute__((used))

/* ---- C runtime functions the EXE already imports (its own IAT slots) ---- */
#define IAT(a,ret,args) (*(ret (__cdecl **)args)(a))
#define c_fopen  IAT(0x41c754,FILE_*,(const char*,const char*))
#define c_fread  IAT(0x41c758,u32,(void*,u32,u32,FILE_*))
#define c_fwrite IAT(0x41c69c,u32,(const void*,u32,u32,FILE_*))
#define c_fseek  IAT(0x41c6a4,int,(FILE_*,long,int))
#define c_fflush IAT(0x41c6c4,int,(FILE_*))
#define c_fclose IAT(0x41c760,int,(FILE_*))
#define c_malloc IAT(0x41c6b4,void*,(u32))
#define c_free   IAT(0x41c6b0,void,(void*))
#define c_unlink IAT(0x41c6bc,int,(const char*))
#define c_chdir  IAT(0x41c6b8,int,(const char*))

void *memset(void *d,int c,size_t n){u8*p=d;while(n--)*p++=c;return d;}
void *memcpy(void *d,const void *s,size_t n){u8*p=d;const u8*q=s;while(n--)*p++=*q++;return d;}
static int  mcmp(const void*a,const void*b,u32 n){const u8*p=a,*q=b;while(n--){if(*p!=*q)return 1;p++;q++;}return 0;}
static u32  slen(const char*s){u32 n=0;while(s[n])n++;return n;}
static char*scpy(char*d,const char*s){while((*d=*s)){d++;s++;}return d;}  /* returns end */
static char*unum(char*d,u32 v){char t[12];int n=0;do{t[n++]='0'+v%10;v/=10;}while(v);while(n)*d++=t[--n];*d=0;return d;}

/* ---- the original program's disk image object ---- */
#define F16(o,x) (*(u16*)((u8*)(o)+(x)))
#define F32(o,x) (*(u32*)((u8*)(o)+(x)))
#define F8(o,x)  (*(u8 *)((u8*)(o)+(x)))
#define I_FREE   0x1104
#define I_TOTAL  0x1106
#define I_FILE   0x1108
#define I_SIZE   0x1114
#define I_BPS    0x1118
#define I_FLAGS2 0x111c
#define I_SECS   0x1120
#define I_ATRFLG 0x1122
#define I_WPROT  0x1123
#define I_COPYP  0x1124
#define I_TYPE   0x1128
#define I_1129   0x1129
#define I_DIRCNT 0x132c
#define I_CURDIR 0x1330
#define T_SPARTA1 3
#define T_SPARTA2 6

typedef struct { u8 *img; u32 bps,total; u8 sb[512]; u16 root; int err; } Vol;

static u32 ssize(u8*img,u32 n){u32 b=F16(img,I_BPS);return (n<4&&b==256)?128:b;}
static int rsec(u8*img,u32 n,u8*buf){
    FILE_*f=*(FILE_**)(img+I_FILE);u32 b=F16(img,I_BPS),l=ssize(img,n);
    if(!f||!n||n>F16(img,I_SECS))return 1;
    memset(buf,0,b);
    if(c_fseek(f,16+(n-1)*b,0))return 1;
    return c_fread(buf,1,l,f)!=l;
}
static int wsec(u8*img,u32 n,const u8*buf){
    FILE_*f=*(FILE_**)(img+I_FILE);u32 b=F16(img,I_BPS),l=ssize(img,n);
    if(!f||!n||n>F16(img,I_SECS))return 1;
    if(c_fseek(f,16+(n-1)*b,0))return 1;
    return c_fwrite(buf,1,l,f)!=l;
}
static int is_sparta(u8*img){u8 t=F8(img,I_TYPE);return t==T_SPARTA1||t==T_SPARTA2;}
static u32 w16(const u8*p){return p[0]|p[1]<<8;}
static void p16(u8*p,u32 v){p[0]=v;p[1]=v>>8;}
static u32 w24(const u8*p){return p[0]|p[1]<<8|p[2]<<16;}
static void p24(u8*p,u32 v){p[0]=v;p[1]=v>>8;p[2]=v>>16;}

/* Is sector 1 a SpartaDOS superblock?  0 = no, else the program's type code */
static int detect(u8*img){
    u8 s[512];u32 b=F16(img,I_BPS),tot,sb;
    if(b!=128&&b!=256&&b!=512)return 0;
    if(rsec(img,1,s))return 0;
    if(s[7]!=0x80||(s[32]!=0x11&&s[32]!=0x20&&s[32]!=0x21))return 0;
    sb=s[31]==0x80?128:s[31]==0?256:s[31]==1?512:0;
    if(sb!=b)return 0;
    tot=w16(s+11);
    if(tot<6||w16(s+9)<2||w16(s+9)>tot||!s[15]||w16(s+16)<2||w16(s+16)+s[15]-1>tot)return 0;
    if(w16(s+9)>F16(img,I_SECS)||s[15]*b*8<tot)return 0;
    return s[32]==0x11?T_SPARTA1:T_SPARTA2;
}
static int vopen(Vol*v,u8*img){
    v->img=img;v->bps=F16(img,I_BPS);v->err=0;
    if(rsec(img,1,v->sb))return 1;
    v->total=w16(v->sb+11);v->root=w16(v->sb+9);
    if(v->total>F16(img,I_SECS))v->total=F16(img,I_SECS);
    return 0;
}

/* ---- sector lists ----
 * A file or directory is a chain of map sectors: next, previous, then data
 * sector numbers (0 = hole).  Chains are walked with a limit, so a damaged
 * image cannot loop forever. */
typedef struct { u16*map; u32 nmap; u16*dat; u32 ndat; } Chain;
static void chfree(Chain*c){if(c->map)c_free(c->map);if(c->dat)c_free(c->dat);c->map=c->dat=0;}
static int chload(Vol*v,u32 first,u32 want,Chain*c){      /* want = data sectors needed */
    u8 s[512];u32 per=(v->bps-4)/2,maxm=want/per+1,i;
    c->nmap=c->ndat=0;c->map=0;c->dat=0;
    if(maxm>v->total)return 1;
    c->map=c_malloc((maxm+1)*2);c->dat=c_malloc((maxm*per+1)*2);
    if(!c->map||!c->dat){chfree(c);return 1;}
    while(first&&c->nmap<maxm){
        if(first>v->total||rsec(v->img,first,s)){chfree(c);return 1;}
        for(i=0;i<c->nmap;i++)if(c->map[i]==first){chfree(c);return 1;}
        c->map[c->nmap++]=first;
        for(i=0;i<per;i++){
            u32 d=w16(s+4+i*2);
            if(d>v->total){if(c->ndat<want){chfree(c);return 1;}d=0;}
            c->dat[c->ndat++]=d;
        }
        first=w16(s);
    }
    if(c->ndat<want){chfree(c);return 1;}
    return 0;
}

/* ---- directories, held in memory while in use ---- */
typedef struct { u8*b; u32 len; u32 first; Chain c; } Dir;   /* len is a multiple of 23 */
#define DIRMAX 65527                                          /* 2849 entries */
static void*xalloc(u32 n){void*p=c_malloc(n);if(p)memset(p,0,n);return p;}
static void dfree(Dir*d){if(d->b)c_free(d->b);d->b=0;chfree(&d->c);}
static int dload(Vol*v,u32 first,Dir*d){
    u8 s[512];u32 len,i,ns;
    memset(d,0,sizeof*d);d->first=first;
    if(chload(v,first,1,&d->c))return 1;
    if(!d->c.dat[0]||rsec(v->img,d->c.dat[0],s)){dfree(d);return 1;}
    len=w24(s+3);chfree(&d->c);
    if(len<23||len>DIRMAX)return 1;
    ns=(len+v->bps-1)/v->bps;
    if(chload(v,first,ns,&d->c))return 1;
    d->b=c_malloc(DIRMAX+1024);if(!d->b){dfree(d);return 1;}
    memset(d->b,0,DIRMAX+1024);
    for(i=0;i<ns;i++)if(!d->c.dat[i]||rsec(v->img,d->c.dat[i],d->b+i*v->bps)){dfree(d);return 1;}
    memset(d->b+len,0,DIRMAX+1024-len);
    d->len=len/23*23;
    return 0;
}
static u8*dent(Dir*d,u32 i){return (i+1)*23<d->len?d->b+(i+1)*23:0;}
static int live(const u8*e){return (e[0]&8)&&!(e[0]&0x10);}

static int okch(u8 c){return c>32&&c<127;}
static void ename(const u8*n11,char*nm,char*ex){              /* blank padded 8+3 -> strings */
    int i;for(i=0;i<8&&n11[i]!=32&&n11[i];i++)nm[i]=okch(n11[i])?n11[i]:'_';nm[i]=0;
    for(i=0;i<3&&n11[8+i]!=32&&n11[8+i];i++)ex[i]=okch(n11[8+i])?n11[8+i]:'_';ex[i]=0;
}
static void efull(const u8*n11,char*o){char e[4];char*p;ename(n11,o,e);p=o+slen(o);if(e[0]){*p++='.';scpy(p,e);}}
static char up(char c){return c>='a'&&c<='z'?c-32:c;}
/* "NAME.EXT" typed by the user / taken from Windows -> legal 11 byte name */
static int mkname(const char*s,u8*n11){
    int i=0;const char*dot=0,*p;memset(n11,32,11);
    for(p=s;*p;p++)if(*p=='.')dot=p;
    for(p=s;*p&&p!=dot&&i<8;p++){char c=up(*p);if(c==' '||c=='.')continue;
        n11[i++]=(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='@'?c:'_';}
    if(!i)return 1;
    if(dot)for(i=8,p=dot+1;*p&&i<11;p++){char c=up(*p);if(c==' ')continue;
        n11[i++]=(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='@'?c:'_';}
    return 0;
}
/* find an entry by the text shown in the list; returns entry pointer or 0 */
static u8*dfind(Dir*d,const char*name){
    char w[16],t[16];u32 i,n=slen(name);u8*e;
    if(n>12&&!(n==13&&name[12]=='.'))return 0;
    scpy(w,name);if(n&&w[n-1]=='.')w[n-1]=0;
    for(i=0;(e=dent(d,i));i++){
        if(!e[0])break;
        if(!live(e))continue;
        efull(e+6,t);if(!lstrcmpA(t,w))return e;
    }
    return 0;
}
static u8*dfind11(Dir*d,const u8*n11){u32 i;u8*e;
    for(i=0;(e=dent(d,i))&&e[0];i++)if(live(e)&&!mcmp(e+6,n11,11))return e;return 0;}

/* ---- allocation, done on a memory copy of the bitmap ---- */
typedef struct { Vol*v; u8*bm; u32 n,first,free0,freed,low; } Bits;
static int bload(Vol*v,Bits*b){u32 i;b->v=v;b->n=v->sb[15];b->first=w16(v->sb+16);b->low=0xffff;b->freed=0;
    b->bm=c_malloc(b->n*v->bps);if(!b->bm)return 1;
    for(i=0;i<b->n;i++)if(rsec(v->img,b->first+i,b->bm+i*v->bps)){c_free(b->bm);return 1;}
    return 0;}
static int bget(Bits*b,u32 s){return b->bm[s>>3]&(0x80>>(s&7));}
static void bfree(Bits*b,u32 s){if(s>=b->first+b->n&&s<=b->v->total){b->bm[s>>3]|=0x80>>(s&7);if(s<b->low)b->low=s;}}
static u32 bcount(Bits*b){u32 i,n=0;for(i=1;i<=b->v->total;i++)if(bget(b,i))n++;return n;}
static u32 balloc(Bits*b,u32*hint){u32 i,s=*hint;
    if(!s||s>b->v->total)s=1;
    for(i=0;i<b->v->total;i++){if(bget(b,s)){b->bm[s>>3]&=~(0x80>>(s&7));*hint=s+1;return s;}if(++s>b->v->total)s=1;}
    return 0;}
/* write bitmap + superblock, refresh the program's free count */
static int bcommit(Bits*b){u32 i,f=bcount(b);Vol*v=b->v;int r=0;
    for(i=0;i<b->n;i++)r|=wsec(v->img,b->first+i,b->bm+i*v->bps);
    p16(v->sb+13,f);v->sb[38]++;
    if(b->low<w16(v->sb+18))p16(v->sb+18,b->low);
    r|=wsec(v->img,1,v->sb);F16(v->img,I_FREE)=f;
    c_fflush(*(FILE_**)(v->img+I_FILE));return r;}
static int freechain(Vol*v,Bits*b,u32 first,u32 len){
    Chain c;u32 i;if(!first)return 0;
    if(chload(v,first,(len+v->bps-1)/v->bps,&c))return 1;
    for(i=0;i<c.nmap;i++)bfree(b,c.map[i]);
    for(i=0;i<c.ndat;i++)bfree(b,c.dat[i]);
    /* a chain may own map sectors beyond the file length: follow them too */
    { u8 s[512];u32 nx,k=0;if(!rsec(v->img,c.map[c.nmap-1],s))for(nx=w16(s);nx&&nx<=v->total&&k<v->total;k++){
        if(rsec(v->img,nx,s))break;bfree(b,nx);
        for(i=0;i<(v->bps-4)/2;i++)bfree(b,w16(s+4+i*2));nx=w16(s);} }
    chfree(&c);return 0;}
/* write a map chain for ndat sectors; maps[] already allocated */
static int wmaps(Vol*v,u16*maps,u32 nm,u16*dat,u32 nd){
    u8 s[512];u32 per=(v->bps-4)/2,i,j;int r=0;
    for(i=0;i<nm;i++){memset(s,0,v->bps);
        if(i+1<nm)p16(s,maps[i+1]);
        if(i)p16(s+2,maps[i-1]);
        for(j=0;j<per&&i*per+j<nd;j++)p16(s+4+j*2,dat[i*per+j]);
        r|=wsec(v->img,maps[i],s);}
    return r;}
static u32 mapsfor(Vol*v,u32 nd){u32 per=(v->bps-4)/2;return nd?(nd+per-1)/per:1;}

/* save a directory; d->len may have grown.  dneed() says how many new sectors that takes */
static u32 dneed(Vol*v,Dir*d,u32 newlen){
    u32 ns=(newlen+v->bps-1)/v->bps,have=0,nm=mapsfor(v,ns);
    while(have<d->c.ndat&&d->c.dat[have])have++;
    return (ns>have?ns-have:0)+(nm>d->c.nmap?nm-d->c.nmap:0);}
static int dsave(Vol*v,Dir*d,Bits*b){
    u32 ns=(d->len+v->bps-1)/v->bps,nm=mapsfor(v,ns),i,h=w16(v->sb+20),have=0;int r=0;
    u16*dat,*map;
    p24(d->b+3,d->len);
    while(have<d->c.ndat&&d->c.dat[have])have++;
    if(ns>have||nm>d->c.nmap){
        dat=c_malloc((ns+have+1)*2);map=c_malloc((nm+d->c.nmap+1)*2);
        if(!dat||!map)return 1;
        for(i=0;i<ns||i<have;i++){dat[i]=i<have?d->c.dat[i]:balloc(b,&h);if(!dat[i])r=1;}
        for(i=0;i<nm;i++){map[i]=i<d->c.nmap?d->c.map[i]:balloc(b,&h);if(!map[i])r=1;}
        if(!r)r|=wmaps(v,map,nm,dat,ns>have?ns:have);
        c_free(d->c.dat);c_free(d->c.map);
        d->c.dat=dat;d->c.map=map;d->c.ndat=ns>have?ns:have;d->c.nmap=nm;
        if(r)return r;
    }
    for(i=0;i<ns;i++)r|=wsec(v->img,d->c.dat[i],d->b+i*v->bps);
    return r;}

/* ---- dates: SpartaDOS stores DD MM YY HH MM SS ---- */
static void stamp(u8*p,const SYSTEMTIME*t){p[0]=t->wDay;p[1]=t->wMonth;p[2]=t->wYear%100;p[3]=t->wHour;p[4]=t->wMinute;p[5]=t->wSecond;}
static void stampnow(u8*p){SYSTEMTIME t;GetLocalTime(&t);stamp(p,&t);}
static void stampfile(u8*p,const char*path){
    HANDLE h=CreateFileA(path,GENERIC_READ,FILE_SHARE_READ,0,OPEN_EXISTING,0,0);FILETIME w,l;SYSTEMTIME t;
    stampnow(p);if(h==INVALID_HANDLE_VALUE)return;
    if(GetFileTime(h,0,0,&w)&&FileTimeToLocalFileTime(&w,&l)&&FileTimeToSystemTime(&l,&t))stamp(p,&t);
    CloseHandle(h);}
static void setstamp(const char*path,const u8*p){
    SYSTEMTIME t;FILETIME l,w;HANDLE h;
    memset(&t,0,sizeof t);t.wDay=p[0];t.wMonth=p[1];t.wYear=p[2]<78?2000+p[2]:1900+p[2];t.wHour=p[3];t.wMinute=p[4];t.wSecond=p[5];
    if(p[2]>99||!SystemTimeToFileTime(&t,&l)||!LocalFileTimeToFileTime(&l,&w))return;
    h=CreateFileA(path,GENERIC_WRITE,0,0,OPEN_EXISTING,0,0);if(h==INVALID_HANDLE_VALUE)return;
    SetFileTime(h,0,0,&w);CloseHandle(h);}

static u8*g_img; static Dir g_dir; static int g_text;
static int g_files;                                   /* files written by the current extract call */
int g_extra SEC_;                                     /* files beyond one per selected line */

/* ======================= DOS 2.5 enhanced density and MyDOS =======================
 * Used for what the original could not do: DOS 2.5 ED insert/delete, everything
 * inside MyDOS subdirectories, MyDOS directory entries, and MyDOS images of more
 * than 32767 sectors.  Ordinary DOS 2 / MyDOS root work stays with the original. */
#define T_DOS2 1
#define T_MYDOS 2
#define DROOT 361
typedef struct { u8*img; u32 bps,secs,base; int ed; u8 dir[1024]; u8 bm[8448]; u32 nv; } Dos;
static int is_ed(u8*img){return F8(img,I_TYPE)==T_DOS2&&F16(img,I_SECS)==1040;}
static int is_big(u8*img){return F8(img,I_TYPE)==T_MYDOS&&F16(img,I_SECS)>32767;}
/* can this disk hold MyDOS directories?  MyDOS writes 720 sector disks with the same
 * code as Atari DOS, so those count too */
static int dosok(u8*img){int t=F8(img,I_TYPE);return t==T_MYDOS||(t==T_DOS2&&F16(img,I_SECS)<1010);}
static int dosdir(Dos*d,u8*img,u32 base){u8 s[512];u32 i;
    d->img=img;d->bps=F16(img,I_BPS);d->secs=F16(img,I_SECS);d->base=base;d->ed=is_ed(img);
    if(d->bps>256||base<4||base+7>d->secs)return 1;
    for(i=0;i<8;i++){if(rsec(img,base+i,s))return 1;memcpy(d->dir+i*128,s,128);}
    return 0;}
static int dosdirsave(Dos*d){u8 s[512];u32 i;int r=0;
    for(i=0;i<8;i++){if(rsec(d->img,d->base+i,s))return 1;
        if(mcmp(s,d->dir+i*128,128)){memcpy(s,d->dir+i*128,128);r|=wsec(d->img,d->base+i,s);}}
    return r;}
static int dlive(const u8*e){return e[0]&&!(e[0]&0x80);}
static u8*dosfind(Dos*d,const char*name){
    char w[16],t[16];u32 i,n=slen(name);
    if(n>13)return 0;
    scpy(w,name);if(n&&w[n-1]=='.')w[n-1]=0;
    if(slen(w)>12)return 0;
    for(i=0;i<64;i++){u8*e=d->dir+i*16;if(!e[0])break;
        if(dlive(e)){efull(e+5,t);if(!lstrcmpA(t,w))return e;}}
    return 0;}
static u8*dread(Dos*d,const u8*e,u32*plen);
/* does this name have to go through the code here?  Besides subdirectories that is
 * files the original cannot handle: damaged chains (it follows a loop forever) and,
 * on larger MyDOS disks, files with 10 bit links (it always reads 16 bits) */
static int dosmine(u8*img,const char*name){
    Dos*d;u8*e;int r=0;
    if(!dosok(img))return 0;
    if(F16(img,I_CURDIR)!=DROOT||is_big(img))return 1;
    if(!(d=xalloc(sizeof*d)))return 0;
    if(!dosdir(d,img,DROOT)&&(e=dosfind(d,name))){u32 len;u8*b;
        if((e[0]&0x10)||(F8(img,I_TYPE)==T_MYDOS&&!(e[0]&4)))r=1;
        else if((b=dread(d,e,&len)))c_free(b);else r=1;}
    c_free(d);return r;}
static Dos*dosopen(u8*img){Dos*d=xalloc(sizeof*d);
    if(d&&dosdir(d,img,F16(img,I_CURDIR))){c_free(d);d=0;}return d;}

/* sector bitmap: bit 7 of byte 0 is sector 0, 1 = free */
static int dbits(Dos*d,int save){
    u8 s[512];u32 k=0,i,p,n,f=0;
    #define DB(n) (d->bm[(n)>>3]&(0x80>>((n)&7)))
    if(d->ed){          /* 360 holds sectors 0-719, 1024 holds 48-1023; 720 is never used */
        if(rsec(d->img,360,s))return 1;
        if(!save){memset(d->bm,0,sizeof d->bm);memcpy(d->bm,s+10,90);}
        else{memcpy(s+10,d->bm,90);for(n=1;n<720;n++)if(DB(n))f++;p16(s+3,f);k=f;if(wsec(d->img,360,s))return 1;}
        if(rsec(d->img,1024,s))return 1;
        if(!save){memcpy(d->bm+90,s+84,38);d->bm[90]&=0x7f;}
        else{memcpy(s,d->bm+6,122);for(f=0,n=721;n<1024;n++)if(DB(n))f++;p16(s+122,f);if(wsec(d->img,1024,s))return 1;f+=k;}
    }else{
        if(rsec(d->img,360,s))return 1;
        d->nv=s[0]<3?1:d->bps==128?s[0]*2-4:s[0]-2;
        if(d->nv>80)return 1;
        if(save)for(n=1;n<=d->secs;n++)if(DB(n))f++;
        for(k=0,i=0;i<d->nv;i++){
            if(rsec(d->img,360-i,s))return 1;
            for(p=i?0:10;p<d->bps&&k<sizeof d->bm;p++,k++){if(save)s[p]=d->bm[k];else d->bm[k]=s[p];}
            if(save){if(!i)p16(s+3,f);if(wsec(d->img,360-i,s))return 1;}
        }
    }
    if(save){
        c_fflush(*(FILE_**)(d->img+I_FILE));
        /* keep the original code's own copy in step */
        if(!is_big(d->img))((int(THIS*)(void*))0x4097cb)(d->img);
        F16(d->img,I_FREE)=f;
    }
    return 0;}
static int dsys(Dos*d,u32 n){return !n||n>d->secs||(n>=361&&n<=368)||(n<=360&&n>360-(d->ed?1:d->nv))||(d->ed&&(n==720||n>=1024));}
static void dset(Dos*d,u32 n,int fr){if(dsys(d,n))return;if(fr)d->bm[n>>3]|=0x80>>(n&7);else d->bm[n>>3]&=~(0x80>>(n&7));}
static int dget(Dos*d,u32 n){return n>=1&&!dsys(d,n)&&DB(n);}
static u32 dcount(Dos*d){u32 n,f=0;for(n=1;n<=d->secs;n++)if(dget(d,n))f++;return f;}

/* next sector of a file; 0 = end, 0xffffffff = damaged.  Entries with bit 2 set
 * use 16 bit links, the others 10 bits plus the file number. */
static u32 dnext(Dos*d,const u8*e,const u8*s){
    u32 l=d->bps-3,slot=(e-d->dir)/16;
    if(e[0]&4)return s[l]<<8|s[l+1];
    if((s[l]>>2)!=slot)return 0xffffffff;
    return (s[l]&3)<<8|s[l+1];}
static u8*dread(Dos*d,const u8*e,u32*plen){                 /* whole file -> memory */
    u8 s[512],*b=0;u32 n=w16(e+3),len=0,k=0,cap=0,c;
    while(n){
        if(n>d->secs||++k>d->secs||rsec(d->img,n,s))goto bad;
        c=s[d->bps-1];if(d->bps==128)c&=0x7f;if(c>d->bps-3)c=d->bps-3;
        if(len+c+1>cap){u32 nc=cap?cap*2:32768;u8*q=c_malloc(nc);if(!q)goto bad;if(b){memcpy(q,b,len);c_free(b);}b=q;cap=nc;}
        memcpy(b+len,s,c);len+=c;
        n=dnext(d,e,s);if(n==0xffffffff)goto bad;}
    if(!b)b=c_malloc(1);
    *plen=len;return b;
bad:if(b)c_free(b);return 0;}
static int demptydir(u8*img,u32 base){Dos*q=xalloc(sizeof*q);int i,r=1;if(!q)return 0;
    if(dosdir(q,img,base))r=0;else for(i=0;i<64;i++)if(dlive(q->dir+i*16))r=0;
    c_free(q);return r;}
static int dunlink(Dos*d,u8*e){                              /* frees in memory only */
    u8 s[512];u32 n=w16(e+3),k=0,i;
    if(e[0]&0x10){if(!demptydir(d->img,n))return 1;for(i=0;i<8;i++)dset(d,n+i,1);}
    else while(n&&n<=d->secs&&k++<d->secs){if(rsec(d->img,n,s))break;dset(d,n,1);n=dnext(d,e,s);}
    e[0]=0x80;return 0;}

static int dosput(u8*img,const u8*n11,const u8*buf,u32 len){ /* buf==0: make a directory */
    Dos*d=dosopen(img);u8*e=0,s[512];u32 i,n,cap,ns,cur,nx,l,hi=0;int r=0,slot,l16;char nm[16];
    if(!d)return 0;
    if(dbits(d,0))goto out;
    efull(n11,nm);
    if((e=dosfind(d,nm))){if(!buf||(e[0]&0x10)||dunlink(d,e))goto out;}
    else{for(slot=0;slot<64&&dlive(d->dir+slot*16);slot++);if(slot==64)goto out;e=d->dir+slot*16;}
    slot=(e-d->dir)/16;
    if(!buf){                                                 /* 8 sectors in a row */
        if(!dosok(img))goto out;
        for(n=4;n+7<=d->secs;n++){for(i=0;i<8&&dget(d,n+i);i++);if(i==8)break;n+=i;}
        if(n+7>d->secs)goto out;
        memset(s,0,512);for(i=0;i<8;i++){if(wsec(img,n+i,s))goto out;dset(d,n+i,0);}
        memset(e,32,16);e[0]=0x10;p16(e+1,8);p16(e+3,n);memcpy(e+5,n11,11);
    }else{
        cap=d->bps-3;ns=len?(len+cap-1)/cap:1;
        if(ns>dcount(d))goto out;
        for(cur=4;!dget(d,cur);cur++);
        memset(e,32,16);l16=F8(img,I_TYPE)==T_MYDOS;e[0]=l16?0x46:0x42;p16(e+1,ns);p16(e+3,cur);memcpy(e+5,n11,11);
        for(i=0;i<ns;i++){
            l=len-i*cap;if(l>cap)l=cap;
            dset(d,cur,0);if(cur>hi)hi=cur;nx=0;
            if(i+1<ns)for(nx=cur+1;!dget(d,nx);nx++);
            memset(s,0,512);memcpy(s,buf+i*cap,l);
            s[cap]=l16?nx>>8:slot<<2|nx>>8;s[cap+1]=nx;s[cap+2]=l;
            if(wsec(img,cur,s))goto out;
            cur=nx;}
        if(d->ed&&hi>719)e[0]=0x03;                           /* DOS 2.5: hidden from DOS 2.0 */
    }
    r=!dosdirsave(d)&&!dbits(d,1);
out:c_free(d);return r;}
static int dosdel(u8*img,const char*name){Dos*d=dosopen(img);u8*e;int r=0;
    if(!d)return 0;
    if(!dbits(d,0)&&(e=dosfind(d,name))&&!dunlink(d,e))r=!dosdirsave(d)&&!dbits(d,1);
    c_free(d);return r;}
static int dosattr(u8*img,const char*name,int on){Dos*d=dosopen(img);u8*e;int r=0;
    if(!d)return 0;
    if((e=dosfind(d,name))){if(on)e[0]|=0x20;else e[0]&=~0x20;r=!dosdirsave(d);c_fflush(*(FILE_**)(img+I_FILE));}
    c_free(d);return r;}
static int dosren(u8*img,const char*from,const char*to){Dos*d=dosopen(img);u8*e,n[11];char t[16];int r=1;
    if(!d)return 1;
    if(!mkname(to,n)){efull(n,t);
        if((e=dosfind(d,from))&&!dosfind(d,t)){memcpy(e+5,n,11);r=dosdirsave(d);c_fflush(*(FILE_**)(img+I_FILE));}}
    c_free(d);return r;}
static int dossize(u8*img,const char*name){Dos*d=dosopen(img);u8*e,*b;u32 len;int r=-1;
    if(!d)return -1;
    if((e=dosfind(d,name))){if(e[0]&0x10)r=8*128;else if((b=dread(d,e,&len))){r=len;c_free(b);}}
    c_free(d);return r;}
static void hostname(const u8*n11,char*o);
static u16 g_anc[16];                                 /* directories above, so a looped tree ends */
static int looped(u32 at,int depth){int i;if(depth>12)return 1;for(i=0;i<depth;i++)if(g_anc[i]==at)return 1;g_anc[depth]=at;return 0;}
static int dtree(u8*img,Dos*d,const u8*e,char*path,int depth){
    char*end=path+slen(path);int r=0,i;
    if(end-path>MAX_PATH-20)return 1;
    hostname(e+5,end);
    if(!(e[0]&0x10)){u32 len;u8*b=dread(d,e,&len);FILE_*o;
        if(!b)r=1;
        else{o=c_fopen(path,"wb");if(!o)r=1;else{if(c_fwrite(b,1,len,o)!=len)r=1;if(c_fclose(o))r=1;if(r)c_unlink(path);else g_files++;}c_free(b);}
    }else{Dos*q=xalloc(sizeof*q);
        if(!q||looped(w16(e+3),depth)||dosdir(q,img,w16(e+3))){if(q)c_free(q);*end=0;return 1;}
        if(!CreateDirectoryA(path,0)&&GetLastError()!=ERROR_ALREADY_EXISTS)r=1;
        else{lstrcatA(path,"\\");for(i=0;i<64&&q->dir[i*16];i++)if(dlive(q->dir+i*16)&&dtree(img,q,q->dir+i*16,path,depth+1))r=1;}
        c_free(q);}
    *end=0;return r;}

/* Sort: the original rebuilt the directory from its files only, which dropped
 * every subdirectory, and it always cleared the main directory. */
THIS int hook_sort(u8*img){
    Dos*d=dosopen(img);u8 o[1024],s[512];u8 from[64];u32 i,j,n=0,k,x;int r=0;
    if(!d)return 1;
    memset(o,0,1024);
    for(i=0;i<64&&d->dir[i*16];i++)if(dlive(d->dir+i*16)){
        for(j=n;j>0;j--){u8*a=o+(j-1)*16,*b=d->dir+i*16;for(k=5;k<15&&a[k]==b[k];k++);if(a[k]<=b[k])break;
            memcpy(a+16,a,16);from[j]=from[j-1];}
        memcpy(o+j*16,d->dir+i*16,16);from[j]=i;n++;}
    /* files with 10 bit links carry their directory position in every sector.
       First check them all, so a damaged file stops the sort before any change */
    for(x=0;x<2&&!r;x++)for(i=0;i<n&&!r;i++)if(!(o[i*16]&0x14)&&from[i]!=i){u32 c=0;
        for(j=w16(o+i*16+3);j&&!r;){
            if(j>d->secs||++c>d->secs||rsec(img,j,s)||(s[d->bps-3]>>2)!=from[i]){r=1;break;}
            k=(s[d->bps-3]&3)<<8|s[d->bps-2];
            if(x){s[d->bps-3]=i<<2|(s[d->bps-3]&3);r|=wsec(img,j,s);}
            j=k;}}
    if(!r){memcpy(d->dir,o,1024);r=dosdirsave(d);c_fflush(*(FILE_**)(img+I_FILE));}
    if(r)MessageBoxA(0,"A file on this disk is damaged, so the directory was not sorted","Sort",MB_ICONEXCLAMATION|MB_TASKMODAL);
    c_free(d);return r;}

/* where we are: MyDOS directories do not record their parent, so remember the way */
typedef struct { u16 at[16]; char nm[16][16]; int n; } Way;
static Way g_way;
static void wayfix(u8*img){u32 c=F16(img,I_CURDIR);
    if(c==DROOT){g_way.n=0;return;}
    while(g_way.n&&g_way.at[g_way.n-1]!=c)g_way.n--;
    if(!g_way.n)F16(img,I_CURDIR)=DROOT;}
static int insub(u8*img){Vol v;                              /* list starts with ".."? */
    if(!F32(img,I_FILE))return 0;
    if(is_sparta(img))return !vopen(&v,img)&&F16(img,I_CURDIR)!=v.root;
    return dosok(img)&&F16(img,I_CURDIR)!=DROOT;}

/* ======================= hooks called by the program ======================= */
typedef int (THIS*open_t)(void*,const char*);
static int open1(u8*img,const char*path);static int g_openrc;
THIS int hook_open(u8*img,const char*path){return g_openrc=open1(img,path);}
static int open1(u8*img,const char*path){
    u8 h[16];FILE_*f;int r,t;
    /* The original reads 512 byte sectors into 256 byte buffers, and overruns its
       bitmap on MyDOS disks beyond 34815 sectors, so open those here */
    F16(img,I_CURDIR)=0;
    if(!F32(img,I_FILE)&&(f=c_fopen(path,"rb"))){
        int n=c_fread(h,1,16,f);c_fclose(f);
        u32 bp=w16(h+4),size=(w16(h+2)|h[6]<<16)*16,ns=bp?size/bp:0;
        if(ns>65535)ns=65535;
        if(n==16&&w16(h)==0x296&&(bp==512||((bp==128||bp==256)&&ns>32767))){
            u8 s[512];
            F8(img,I_WPROT)=0;F8(img,I_TYPE)=0;F16(img,0)=1;F16(img,2)=0;
            f=c_fopen(path,"rb+");if(!f){f=c_fopen(path,"rb");F8(img,I_WPROT)=2;}
            if(!f)return 2;
            *(FILE_**)(img+I_FILE)=f;
            F32(img,I_SIZE)=size;F16(img,I_BPS)=bp;F32(img,I_FLAGS2)=0;F16(img,I_SECS)=ns;
            F8(img,I_ATRFLG)=h[15];F8(img,I_COPYP)=0;F8(img,I_1129)=0;F32(img,I_DIRCNT)=0;F16(img,I_CURDIR)=0;F16(img,I_FREE)=0;
            if(bp<512&&!rsec(img,360,s)&&s[0]>2&&s[0]<=35&&(u32)(w16(s+1)+400)>ns-3){  /* MyDOS */
                F8(img,I_TYPE)=T_MYDOS;F16(img,2)=bp==128?s[0]*2-4:s[0]-2;
                F16(img,I_TOTAL)=w16(s+1);F16(img,I_FREE)=w16(s+3);F32(img,I_DIRCNT)=64;F16(img,I_CURDIR)=DROOT;}
            r=0;goto chk;
        }
    }
    r=((open_t)0x4069e3)(img,path);
    if((r==0||r==3)&&F32(img,I_FILE)&&F8(img,I_TYPE)!=5){
chk:    t=detect(img);
        if(t){Vol v;if(!vopen(&v,img)){
            F8(img,I_TYPE)=t;F16(img,I_CURDIR)=v.root;F16(img,I_TOTAL)=v.total;
            F16(img,I_FREE)=w16(v.sb+13);F32(img,I_DIRCNT)=1;r=0;}}
        else if(is_sparta(img)){F8(img,I_TYPE)=0;}
    }
    return r;
}

/* Directory listing: entry i -> name, extension, flags, size in sectors */
typedef int (THIS*ent_t)(void*,int,char*,char*,u32*,u16*,u16*);
THIS int hook_entry(u8*img,int i,char*nm,char*ex,u32*fl,u16*secs,u16*start){
    Vol v;u8*e;int sub;
    g_img=img;
    if(!is_sparta(img)){Dos*d;u8*q;
        if(!dosok(img)||(F16(img,I_CURDIR)==DROOT&&!is_big(img)))return ((ent_t)0x407bfe)(img,i,nm,ex,fl,secs,start);
        sub=insub(img);F32(img,I_DIRCNT)=64+sub;
        nm[0]=ex[0]=0;*fl=0;*secs=*start=0;
        if(sub&&!i){scpy(nm,"..");*fl=0x10;return 0;}
        if(i-sub>63)return 1234;
        if(!(d=dosopen(img)))return 1;
        q=d->dir+(i-sub)*16;*fl=q[0];*secs=w16(q+1);*start=w16(q+3);
        if(!q[0]){c_free(d);return 1234;}
        if(dlive(q))ename(q+5,nm,ex);
        c_free(d);return 0;}
    if(vopen(&v,img))return 1;
    sub=F16(img,I_CURDIR)!=v.root;
    if(!i){dfree(&g_dir);
        if(dload(&v,F16(img,I_CURDIR),&g_dir))return 1;
        F32(img,I_DIRCNT)=g_dir.len/23-1+sub;if(!F32(img,I_DIRCNT))F32(img,I_DIRCNT)=1;}
    nm[0]=ex[0]=0;*fl=0;*secs=*start=0;
    if(!g_dir.b)return 1;
    if(sub&&!i){scpy(nm,"..");*fl=0x10;return 0;}
    e=dent(&g_dir,i-sub);
    if(!e||!e[0])return 1234;                       /* end of directory */
    if(!live(e))return 0;                           /* deleted: flags 0 = skipped */
    ename(e+6,nm,ex);*fl=0x42;if(e[0]&1)*fl|=0x20;if(e[0]&0x20)*fl|=0x10;
    {u32 n=(w24(e+3)+v.bps-1)/v.bps;
     if(e[0]&0x20){Dir d;if(!dload(&v,w16(e+1),&d)){n=(d.len+v.bps-1)/v.bps;dfree(&d);}else n=1;}
     *secs=n>65535?65535:n;}
    *start=w16(e+1);
    return 0;
}

static int begin(u8*img,Vol*v,Dir*d){return vopen(v,img)||dload(v,F16(img,I_CURDIR),d);}

typedef int (THIS*size_t_)(void*,void*,const char*);
THIS int hook_size(void*f,u8*img,const char*name){
    Vol v;Dir d;u8*e;int n=-1;
    if(is_ed(img)||dosmine(img,name))return dossize(img,name);
    if(!is_sparta(img))return ((size_t_)0x40948c)(f,img,name);
    if(begin(img,&v,&d))return -1;
    if((e=dfind(&d,name)))n=w24(e+3);
    dfree(&d);return n;}

static int xfile(Vol*v,const u8*e,const char*out){
    u8 s[512];u32 len=w24(e+3),ns=(len+v->bps-1)/v->bps,i,n;Chain c;FILE_*o;int r=0;
    if(chload(v,w16(e+1),ns,&c))return 1;
    o=c_fopen(out,"wb");if(!o){chfree(&c);return 1;}
    for(i=0;i<ns&&!r;i++){
        n=len>v->bps?v->bps:len;
        if(!c.dat[i])memset(s,0,n);else if(rsec(v->img,c.dat[i],s))r=1;
        if(!r&&c_fwrite(s,1,n,o)!=n)r=1;
        len-=n;}
    if(c_fclose(o))r=1;
    chfree(&c);if(r)c_unlink(out);else{setstamp(out,e+17);g_files++;}
    return r;}
static void hostname(const u8*n11,char*o){efull(n11,o);for(;*o;o++)if(*o=='\\'||*o=='/'||*o==':'||*o=='*'||*o=='?'||*o=='"'||*o=='<'||*o=='>'||*o=='|')*o='_';}
static int xtree(Vol*v,const u8*e,char*path,int depth){     /* path = existing folder ending in \ */
    char*end=path+slen(path);int r=0;
    if(end-path>MAX_PATH-20)return 1;
    hostname(e+6,end);
    if(!(e[0]&0x20))r=xfile(v,e,path);
    else{Dir d;u32 i;u8*q;
        if(looped(w16(e+1),depth)||dload(v,w16(e+1),&d)){*end=0;return 1;}
        if(!CreateDirectoryA(path,0)&&GetLastError()!=ERROR_ALREADY_EXISTS)r=1;
        else{lstrcatA(path,"\\");for(i=0;(q=dent(&d,i))&&q[0];i++)if(live(q)&&xtree(v,q,path,depth+1))r=1;}
        dfree(&d);}
    *end=0;return r;}

typedef int (THIS*ext_t)(void*,void*,const char*,char*);
THIS int hook_extract(void*f,u8*img,const char*name,char*dest){
    char p[MAX_PATH*2];Vol v;Dir d;u8*e;int r=0;u32 n=0;
    int own=is_ed(img)||dosmine(img,name);
    if(!is_sparta(img)&&!own)return ((ext_t)0x409516)(f,img,name,dest);
    if(dest){if(slen(dest)>MAX_PATH-20)return 0;scpy(p,dest);n=slen(p);while(n&&p[n-1]=='\\')n--;p[n++]='\\';}
    p[n]=0;g_files=0;
    if(own){Dos*q=dosopen(img);if(!q)return 0;
        e=dosfind(q,name);if(e&&!(g_text&&(e[0]&0x10)))r=!dtree(img,q,e,p,0);
        c_free(q);if(r)g_extra+=g_files-1;return r;}
    if(begin(img,&v,&d))return 0;
    e=dfind(&d,name);
    if(e&&!(g_text&&(e[0]&0x20)))r=!xtree(&v,e,p,0);
    if(r)g_extra+=g_files-1;
    dfree(&d);return r;}

typedef short (THIS*del_t)(void*,void*,const char*);
static int isempty(Vol*v,u32 first){Dir d;u32 i;u8*e;int r=1;if(dload(v,first,&d))return 0;
    for(i=0;(e=dent(&d,i))&&e[0];i++)if(live(e))r=0;dfree(&d);return r;}
static int unlinkent(Vol*v,Bits*b,u8*e){
    u32 len=w24(e+3),map=w16(e+1);
    if(e[0]&0x20){Dir d;if(!isempty(v,map)||dload(v,map,&d))return 1;len=d.len;dfree(&d);}
    if(freechain(v,b,map,len))return 1;
    if(w16(v->sb+40)==map)p16(v->sb+40,0);
    e[0]=0x10;return 0;}
THIS int hook_delete(void*f,u8*img,const char*name){
    Vol v;Dir d;Bits b;u8*e;int r=0;
    if(is_ed(img)||dosmine(img,name))return dosdel(img,name);
    if(!is_sparta(img))return ((del_t)0x40a1c6)(f,img,name);
    if(begin(img,&v,&d))return 0;
    if((e=dfind(&d,name))&&!bload(&v,&b)){
        if(!unlinkent(&v,&b,e))r=!dsave(&v,&d,&b)&&!bcommit(&b);
        c_free(b.bm);}
    dfree(&d);return r;}

static int attr(u8*img,const char*name,int on){
    Vol v;Dir d;u8*e;int r=0;
    if(begin(img,&v,&d))return 0;
    if((e=dfind(&d,name))){if(on)e[0]|=1;else e[0]&=~1;r=!dsave(&v,&d,0);c_fflush(*(FILE_**)(img+I_FILE));}
    dfree(&d);return r;}
THIS int hook_lock(void*f,u8*img,const char*name){
    if(is_ed(img)||dosmine(img,name))return dosattr(img,name,1);
    if(!is_sparta(img))return ((del_t)0x40a4f0)(f,img,name);return attr(img,name,1);}
THIS int hook_unlock(void*f,u8*img,const char*name){
    if(is_ed(img)||dosmine(img,name))return dosattr(img,name,0);
    if(!is_sparta(img))return ((del_t)0x40a646)(f,img,name);return attr(img,name,0);}

typedef int (THIS*ren_t)(void*,void*,const char*,const char*);
THIS int hook_rename(void*f,u8*img,const char*from,const char*to){
    Vol v;Dir d;u8*e,n[11];int r=1;
    if(is_ed(img)||dosmine(img,from))return dosren(img,from,to);
    if(!is_sparta(img))return ((ren_t)0x40b573)(f,img,from,to);
    if(mkname(to,n)||begin(img,&v,&d))return 1;
    if((e=dfind(&d,from))&&!dfind11(&d,n)){
        memcpy(e+6,n,11);r=dsave(&v,&d,0);
        if(e[0]&0x20&&!r){Dir s;if(!dload(&v,w16(e+1),&s)){memcpy(s.b+6,n,11);r=dsave(&v,&s,0);dfree(&s);}}
        c_fflush(*(FILE_**)(img+I_FILE));}
    dfree(&d);return r;}

/* store a file (buf) or make a directory (buf==0) under an exact 11 byte name in
 * the image's current directory.  Nothing is written unless it all fits. */
static int spput(u8*img,const u8*n11,const u8*buf,u32 len,const u8*tm,u8 attr,u16*newmap){
    Vol v;Dir d;Bits b;u8*e,s[512];int r=0,isdir=!buf;
    u32 i,j,nd,nm,h,slot,oldmap=0,boot;u16*dat=0,*map=0;
    if(begin(img,&v,&d))return 0;
    if(bload(&v,&b)){dfree(&d);return 0;}
    boot=w16(v.sb+40);
    if((e=dfind11(&d,n11))){oldmap=w16(e+1);if(isdir||(e[0]&0x20)||unlinkent(&v,&b,e))goto out;}
    else{for(slot=0;(e=dent(&d,slot))&&live(e);slot++);
        if(!e){if(d.len+23>DIRMAX)goto out;e=d.b+d.len;}
        else if(!e[0])d.len=e-d.b+23;}                     /* status 0 ends a directory */
    if(isdir)len=23;
    nd=(len+v.bps-1)/v.bps;nm=mapsfor(&v,nd);
    {u32 nl=d.len;if((u32)(e-d.b)+23>nl)nl=e-d.b+23;
     if(nd+nm+dneed(&v,&d,nl)>bcount(&b))goto out;d.len=nl;}
    dat=c_malloc(nd*2+2);map=c_malloc(nm*2+2);if(!dat||!map)goto out;
    h=w16(v.sb+(isdir?20:18));
    /* map sector first, then its data, the order SpartaDOS writes them */
    {u32 per=(v.bps-4)/2;for(i=0;i<nm;i++){map[i]=balloc(&b,&h);
        for(j=i*per;j<nd&&j<(i+1)*per;j++)dat[j]=balloc(&b,&h);}}
    for(i=0;i<nd;i++){u32 k=len-i*v.bps;if(k>v.bps)k=v.bps;memset(s,0,v.bps);
        if(isdir){s[0]=0x28;p16(s+1,d.first);p24(s+3,23);memcpy(s+6,n11,11);memcpy(s+17,tm,6);}
        else memcpy(s,buf+i*v.bps,k);
        if(wsec(img,dat[i],s))goto out;}
    if(wmaps(&v,map,nm,dat,nd))goto out;
    memset(e,0,23);e[0]=(isdir?0x28:8)|(attr&7);p16(e+1,map[0]);p24(e+3,len);memcpy(e+6,n11,11);memcpy(e+17,tm,6);
    if(oldmap&&boot==oldmap)p16(v.sb+40,map[0]);
    if(newmap)*newmap=map[0];
    r=!dsave(&v,&d,&b)&&!bcommit(&b);
out:if(dat)c_free(dat);if(map)c_free(map);c_free(b.bm);dfree(&d);return r;}

/* a PC file read into memory, converted to ATASCII when text is set */
static u8*readpc(const char*path,u32 cap,int text,u32*plen){
    u8*buf;FILE_*in=c_fopen(path,"rb");u32 len=0,got,i,j;
    if(!in)return 0;
    buf=c_malloc(cap);
    if(buf)while(len<cap&&(got=c_fread(buf+len,1,cap-len,in)))len+=got;
    c_fclose(in);
    if(!buf||len==cap){if(buf)c_free(buf);return 0;}       /* cannot fit */
    if(text){for(i=j=0;i<len;i++){u8 c=buf[i];
        if(c==13){c=155;if(i+1<len&&buf[i+1]==10)i++;}else if(c==10)c=155;else if(c==9)c=127;
        buf[j++]=c;}len=j;}
    *plen=len;return buf;}

typedef int (THIS*ins_t)(void*,void*,const char*,const char*,int);
THIS int hook_insert(void*f,u8*img,const char*path,const char*name,int text){
    u8 n11[11],tm[6],*buf;u32 cap,len;int r=0;
    if(!is_sparta(img)&&!dosmine(img,name)&&!is_ed(img)){
        /* the original leaves an empty file's sector marked free, and the next file then shares it */
        FILE_*z=c_fopen(path,"rb");u8 c;int empty=z&&!c_fread(&c,1,1,z);if(z)c_fclose(z);
        if(!empty||!dosok(img))return ((ins_t)0x40ab7b)(f,img,path,name,text);}
    if(mkname(name,n11))return 0;
    cap=(u32)F16(img,I_SECS)*F16(img,I_BPS)+1;if(cap>0xffffff)cap=0xffffff;
    if(!(buf=readpc(path,cap,text,&len)))return 0;
    if(is_sparta(img)){stampfile(tm,path);r=spput(img,n11,buf,len,tm,0,0);}
    else r=dosput(img,n11,buf,len);
    c_free(buf);return r;}

/* ---- formatting ---- */
/* 6502 code at $3080 (or $302C): prints a line and stops.  Not a DOS loader. */
static const u8 bootmsg[]={
    0xa2,0x00,0xa9,0x09,0x9d,0x42,0x03,0xa9,0,0x9d,0x44,0x03,0xa9,0,0x9d,0x45,0x03,
    0xa9,0,0x9d,0x48,0x03,0xa9,0x00,0x9d,0x49,0x03,0x20,0x56,0xe4,0x18,0x90,0xfe};
static const char bootstr[]="NO DOS ON THIS SPARTADOS DISK\x9b";
static int spformat(u8*img){
    Vol v;Bits b;u8 s[512],*p;u32 tot=F16(img,I_SECS),bps=F16(img,I_BPS),nb,boot=bps==512?1:3,i,rm,rd,code,org;
    int r=0;
    if((bps!=128&&bps!=256&&bps!=512)||tot<16)return 1;
    nb=(tot/8+1+bps-1)/bps;if(nb>255)return 1;
    memset(s,0,512);for(i=1;i<=tot;i++)if(wsec(img,i,s))return 2;
    rm=boot+nb+1;rd=rm+1;
    memset(&v,0,sizeof v);v.img=img;v.bps=bps;v.total=tot;v.root=rm;p=v.sb;
    p[1]=boot;p16(p+2,0x3000);p16(p+4,0x07e0);
    /* byte 7 has to be $80, it marks the disk as SpartaDOS; with a one sector
       boot block $3080 is inside sector 1 */
    code=0x80;org=0x3080;
    p[6]=0x4c;p16(p+7,org);
    p16(p+9,rm);p16(p+11,tot);p[15]=nb;p16(p+16,boot+1);
    {u32 res=tot>=720?rd+1+(tot/90>32?32:tot/90):rd+1;p16(p+18,res);}
    p16(p+20,rd+1);
    memcpy(p+22,"ATRUTIL ",8);
    p[30]=tot==720||tot==1040?40:tot==1440&&bps!=512?0x80|40:tot==2880&&bps==256?0x80|80:1;
    p[31]=bps==128?0x80:bps==256?0:1;
    p[32]=bps==512?0x21:0x20;
    if(bps==512){p16(p+33,512);p16(p+35,254);p[37]=1;}
    p[39]=(u8)(GetTickCount()>>4);
    {u8*c=bps==512?p+code:s;memcpy(c,bootmsg,sizeof bootmsg);
     c[8]=(u8)(org+sizeof bootmsg);c[13]=(org+sizeof bootmsg)>>8;c[18]=sizeof bootstr-1;
     memcpy(c+sizeof bootmsg,bootstr,sizeof bootstr-1);}
    if(bps!=512)r|=wsec(img,2,s);
    b.v=&v;b.n=nb;b.first=boot+1;b.low=0xffff;b.bm=c_malloc(nb*bps);if(!b.bm)return 3;
    memset(b.bm,0,nb*bps);for(i=rd+1;i<=tot;i++)b.bm[i>>3]|=0x80>>(i&7);
    {u16 m=rm,dd=rd;r|=wmaps(&v,&m,1,&dd,1);}
    memset(s,0,512);s[0]=0x28;p24(s+3,23);memcpy(s+6,"MAIN       ",11);stampnow(s+17);
    r|=wsec(img,rd,s);r|=bcommit(&b);c_free(b.bm);
    F8(img,I_TYPE)=T_SPARTA2;F16(img,I_CURDIR)=rm;
    return r;}

/* MyDOS disks of 32768-65535 sectors, laid out by the original's own formula */
static int bigmydos(u8*img,int clear){
    u8 s[512];u32 i,tot=F16(img,I_SECS),bps=F16(img,I_BPS),v4=(tot+8)/8+10,nv;Dos*d;int r=0;
    if(bps>256)return 1;
    if(bps==128){nv=(v4+127)/128;if(nv&1)nv++;}else nv=(v4+255)/256;
    memset(s,0,512);if(clear)for(i=1;i<=tot;i++)if(wsec(img,i,s))return 1;
    s[0]=bps==128?(nv+4)/2:nv+2;p16(s+1,tot-3-nv-8);p16(s+3,tot-3-nv-8);
    if(wsec(img,360,s))return 1;
    F8(img,I_TYPE)=T_MYDOS;F16(img,2)=nv;F16(img,I_CURDIR)=DROOT;F32(img,I_DIRCNT)=64;
    if(!(d=dosopen(img)))return 1;
    if(dbits(d,0))r=1;
    else{memset(d->bm,0,sizeof d->bm);for(i=4;i<=tot;i++)dset(d,i,1);r=dbits(d,1);}
    c_free(d);return r;}

/* Create dialog: the original counted sectors in 16 bits up to and including the
 * last one, so 65535 never ended.  Clears the new image instead of that loop. */
__cdecl int create_clear(u8*img,u32 want) SEC_;
__cdecl int create_clear(u8*img,u32 want){u8 z[512];u32 i;int r=0;
    if(want>65535)return 1;
    memset(z,0,512);for(i=1;i<=F16(img,I_SECS)&&!r;i++)r|=wsec(img,i,z);
    return r;}
/* used-sector count for Image Properties, same endless loop at 65535 */
THIS int hook_used(u8*img){
    if(F16(img,I_SECS)>32767||is_sparta(img))return F16(img,I_SECS)-F16(img,I_FREE);
    return (u16)((int(THIS*)(void*))0x409db1)(img);}

typedef int (THIS*fmt_t)(void*,int,int);
/* Format Image dialog: "None" branch, choice 3 is the new SpartaDOS button */
THIS int fmt_choice(u8*img,int type,int clear,int choice) SEC_;
THIS int fmt_choice(u8*img,int type,int clear,int choice){
    if(choice==3)return spformat(img);
    if(F16(img,I_BPS)==512){u8 z[512];u32 i;if(type)return 1;memset(z,0,512);
        for(i=1;i<=F16(img,I_SECS);i++)if(wsec(img,i,z))return 1;return 0;}
    if(F16(img,I_SECS)>32767&&type)return type==2?bigmydos(img,clear):1;
    if(F16(img,I_SECS)>32767){                                /* the original compares this as a signed number */
        u8 z[512];u32 i;memset(z,0,512);for(i=1;i<=F16(img,I_SECS);i++)if(wsec(img,i,z))return 1;return 0;}
    {int r=((fmt_t)0x40b058)(img,type,clear);Dos*d;
     if(!r&&is_ed(img)&&(d=dosopen(img))){                    /* the original left DOS 2.5's two free counts and sector 359 wrong */
        if(!dbits(d,0)){dset(d,359,1);r=dbits(d,1);}
        c_free(d);}
     /* double density MyDOS: MyDOS 4.53 uses 2 + one per 256 map bytes; the original reserved
        a sector too many on some sizes, 360K among them */
     if(!r&&type==2&&F16(img,I_BPS)==256){u8 s[512];u32 nv=((F16(img,I_SECS)+8)/8+10+255)/256,was,i;
        if(rsec(img,360,s))return 1;
        was=s[0]-2;
        if(s[0]>2&&was>nv){
            s[0]=nv+2;p16(s+1,w16(s+1)+was-nv);if(wsec(img,360,s))return 1;
            F16(img,2)=nv;F16(img,I_TOTAL)=w16(s+1);
            if((d=dosopen(img))){if(dbits(d,0))r=1;else{for(i=nv;i<was;i++)dset(d,360-i,1);r=dbits(d,1);}c_free(d);}}}
     return r;}}
THIS int hook_format(u8*img,int type,int clear){return fmt_choice(img,type,clear,0);}
__cdecl int create_choice(u8*img,int choice) SEC_;
__cdecl int create_choice(u8*img,int choice){return choice==4?spformat(img):0;}

/* ---- user interface ---- */
#define HW(w) (*(HWND*)((u8*)(w)+M_HWND))
THIS int hook_guard_ro(u8*img){int t=F8(img,I_TYPE);return is_sparta(img)?-1:t;}       /* always allowed */
THIS int hook_guard_rw(u8*img){int t=F8(img,I_TYPE);return t==T_SPARTA2?-1:t;}         /* 1.x stays refused */
THIS int hook_guard_ed(u8*img){int t=F8(img,I_TYPE);return t==T_DOS2?-1:t;}            /* DOS 2.5 ED now allowed */

typedef void (THIS*dlg_t)(void*); typedef void (THIS*dlg2_t)(void*,int);
#define LIST(dlg) HW((u8*)(dlg)+0x1b2c)
THIS void hook_doextract(void*dlg,int text){g_text=text;g_extra=0;((dlg2_t)0x40caee)(dlg,text);g_text=0;}

THIS void hook_selchange(u8*dlg);
static void refresh(u8*dlg){((dlg_t)0x40ece3)(dlg);hook_selchange(dlg);}
/* name in list line sel, "NAME.EXT"; returns the line's first character or 0 */
static char nameat(u8*dlg,int sel,char*nm){
    int n;char t[300],*q;HWND l=LIST(dlg);
    if(sel<0||SendMessageA(l,LB_GETTEXTLEN,sel,0)>250)return 0;
    if(SendMessageA(l,LB_GETTEXT,sel,(LPARAM)t)==LB_ERR||!t[0]||!t[1])return 0;
    for(n=0;n<8&&t[2+n]!=' '&&t[2+n]&&t[2+n]!='\t';n++)nm[n]=t[2+n];nm[n]=0;
    q=t+2+n;while(*q==' ')q++;if(*q=='\t')q++;
    if(okch(*q)){int k;nm[n++]='.';for(k=0;k<3&&okch(q[k]);k++)nm[n++]=q[k];nm[n]=0;}
    return t[0];}
static char selname(u8*dlg,int dbl,char*nm){               /* the double clicked, or the only selected line */
    int sel=-1;HWND l=LIST(dlg);
    if(dbl)sel=SendMessageA(l,LB_GETCARETINDEX,0,0);
    else{if(SendMessageA(l,LB_GETSELCOUNT,0,0)!=1)return 0;SendMessageA(l,LB_GETSELITEMS,1,(LPARAM)&sel);}
    return nameat(dlg,sel,nm);}
static int enterdir(u8*dlg,int dbl){               /* directory selected / double clicked? go there */
    u8*img=dlg+0x274;char nm[16];u32 to=0;
    if(!F32(img,I_FILE)||(!is_sparta(img)&&!dosok(img)))return 0;
    if(selname(dlg,dbl,nm)!='+')return 0;
    if(is_sparta(img)){Vol v;Dir d;u8*e;
        if(begin(img,&v,&d))return 0;
        if(nm[0]=='.'&&nm[1]=='.')to=w16(d.b+1)?w16(d.b+1):v.root;
        else if((e=dfind(&d,nm))&&(e[0]&0x20))to=w16(e+1);
        dfree(&d);
        if(to&&!dload(&v,to,&d))dfree(&d);else to=0;
    }else{Dos*d;u8*e;
        wayfix(img);
        if(nm[0]=='.'&&nm[1]=='.'){if(g_way.n)g_way.n--;to=g_way.n?g_way.at[g_way.n-1]:DROOT;}
        else if(g_way.n<16&&(d=dosopen(img))){
            if((e=dosfind(d,nm))&&(e[0]&0x10))to=w16(e+3);
            if(to&&dosdir(d,img,to))to=0;
            c_free(d);
            if(to){g_way.at[g_way.n]=to;scpy(g_way.nm[g_way.n++],nm);}}
        if(to)F32(img,I_DIRCNT)=64+(to!=DROOT);
    }
    if(!to){MessageBoxA(HW(dlg),"This directory cannot be read","Error",MB_ICONEXCLAMATION);return 1;}
    F16(img,I_CURDIR)=to;refresh(dlg);
    return 1;}

/* ---- New Directory ---- */
static char g_input[32]; extern const u8 bld_newdir[];
static INT_PTR CALLBACK askproc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_INITDIALOG){SendDlgItemMessageA(h,1030,EM_LIMITTEXT,12,0);return TRUE;}
    if(m==WM_COMMAND&&LOWORD(w)==IDOK){GetDlgItemTextA(h,1030,g_input,30);EndDialog(h,1);return TRUE;}
    if(m==WM_COMMAND&&LOWORD(w)==IDCANCEL){EndDialog(h,0);return TRUE;}
    return FALSE;}
static int legal(const char*p){int a=0,b=0,dot=0;           /* 8.3, letters digits underscore */
    for(;*p;p++){char c=up(*p);if(c=='.'){if(dot++||!a)return 0;continue;}
        if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'))return 0;
        if(dot)b++;else a++;}
    return a&&a<9&&b<4;}
static int offer(u8*dlg);
__cdecl int makedir(u8*img,const char*name) SEC_;
__cdecl int makedir(u8*img,const char*name){u8 n[11],tm[6];
    if(mkname(name,n))return 0;
    stampnow(tm);return is_sparta(img)?spput(img,n,0,0,tm,0,0):dosput(img,n,0,0);}
THIS void hook_newdir(u8*dlg){
    u8*img=dlg+0x274,n[11];char t[16];int r,dup=0;HWND h=HW(dlg);
    if(!F32(img,I_FILE)||offer(dlg))return;
    if(!dosok(img)&&!is_sparta(img)){MessageBoxA(h,"Only SpartaDOS and MyDOS disks can have directories","New Directory",MB_ICONINFORMATION);return;}
    if(F8(img,I_TYPE)==T_DOS2&&MessageBoxA(h,"Directories only work in MyDOS. This disk could be Atari DOS or MyDOS, they look the same.\n\nGo on?","New Directory",MB_ICONQUESTION|MB_YESNO)!=IDYES)return;
    if(DialogBoxIndirectParamA(GetModuleHandleA(0),(LPCDLGTEMPLATEA)bld_newdir,h,askproc,0)!=1)return;
    if(!legal(g_input)){MessageBoxA(h,"Bad name - Must be 8.3 Alpha-Numeric or Underscore","New Directory",MB_ICONEXCLAMATION);return;}
    mkname(g_input,n);efull(n,t);
    if(is_sparta(img)){Vol v;Dir d;if(!begin(img,&v,&d)){dup=dfind(&d,t)!=0;dfree(&d);}}
    else{Dos*d=dosopen(img);if(d){dup=dosfind(d,t)!=0;c_free(d);}}
    if(dup){MessageBoxA(h,"That name is already used in this directory","New Directory",MB_ICONEXCLAMATION);return;}
    r=makedir(img,g_input);
    if(r)F32(dlg,0x15a8)=1;
    else MessageBoxA(h,"The directory could not be made. The disk or this directory may be full","New Directory",MB_ICONEXCLAMATION);
    refresh(dlg);}

/* ---- SpartaDOS 1.x -> 2.x ----
 * Builds a new 2.x image of the same size, copies everything, reads it back to
 * compare, and only then swaps it in as the work copy under a new name. */
static u8 g_new[0x1400];
static u8*spread(Vol*v,const u8*e){
    u32 len=w24(e+3),ns=(len+v->bps-1)/v->bps,i;Chain c;u8*b=c_malloc((ns+1)*v->bps);
    if(!b)return 0;
    if(chload(v,w16(e+1),ns,&c)){c_free(b);return 0;}
    for(i=0;i<ns;i++){if(!c.dat[i])memset(b+i*v->bps,0,v->bps);else if(rsec(v->img,c.dat[i],b+i*v->bps)){chfree(&c);c_free(b);return 0;}}
    chfree(&c);return b;}
static int cptree(Vol*v,u32 from,u32 to,int depth,int verify){  /* 0 ok, 1 read error, 2 no room, 3 differs */
    Dir d;u32 i;u8*e,*b;int r=0;u16 m;
    if(looped(from,depth)||dload(v,from,&d))return 1;
    for(i=0;!r&&(e=dent(&d,i))&&e[0];i++){
        if(!live(e))continue;
        if(verify){Vol n;Dir q;u8*f,*a;
            if(vopen(&n,g_new)||dload(&n,to,&q)){r=3;break;}
            f=dfind11(&q,e+6);
            if(!f||f[0]!=((e[0]&0x27)|8)||mcmp(f+17,e+17,6))r=3;
            else if(e[0]&0x20)r=cptree(v,w16(e+1),w16(f+1),depth+1,1);
            else if(w24(f+3)!=w24(e+3))r=3;
            else{b=spread(v,e);a=spread(&n,f);if(!a||!b||mcmp(a,b,w24(e+3)))r=3;if(a)c_free(a);if(b)c_free(b);}
            dfree(&q);continue;}
        F16(g_new,I_CURDIR)=to;
        if(e[0]&0x20){if(!spput(g_new,e+6,0,0,e+17,e[0],&m))r=2;else r=cptree(v,w16(e+1),m,depth+1,0);}
        else{b=spread(v,e);if(!b)r=1;else{if(!spput(g_new,e+6,b,w24(e+3),e+17,e[0],0))r=2;c_free(b);}}}
    dfree(&d);return r;}
__cdecl int convert(u8*img,const char*out) SEC_;
__cdecl int convert(u8*img,const char*out){
    u8 h[16];FILE_*f;Vol v,n;u32 size=(u32)F16(img,I_SECS)*F16(img,I_BPS);int r;
    if(vopen(&v,img))return 1;
    memset(h,0,16);p16(h,0x296);p16(h+2,size>>4);p16(h+4,F16(img,I_BPS));h[6]=size>>20;
    if(!(f=c_fopen(out,"wb")))return 4;
    r=c_fwrite(h,1,16,f)!=16||c_fseek(f,size-1,1)||c_fwrite("",1,1,f)!=1;if(c_fclose(f)||r)return 4;
    memset(g_new,0,sizeof g_new);
    if(hook_open(g_new,out)>1||!F32(g_new,I_FILE))return 4;
    r=spformat(g_new)?4:0;
    if(!r&&!(r=vopen(&n,g_new)?4:0)){
        memcpy(n.sb+22,v.sb+22,8);if(wsec(g_new,1,n.sb))r=4;
        if(!r)r=cptree(&v,v.root,n.root,0,0);
        if(!r)r=cptree(&v,v.root,n.root,0,1);}
    ((int(THIS*)(void*))0x4070c9)(g_new);
    return r;}
THIS void hook_convert(u8*dlg){
    static const char*const why[]={"","Part of the SpartaDOS 1.x disk could not be read.","The files do not fit on the new disk.","The copied files did not match the originals.","The new image could not be written."};
    u8*img=dlg+0x274;char dir[MAX_PATH],tmp[MAX_PATH],nm[700],msg[1000],*p,*q;int r;HWND h=HW(dlg);
    if(!F32(img,I_FILE)||F8(img,I_TYPE)!=T_SPARTA1){MessageBoxA(h,"Convert is for SpartaDOS 1.x disks","Convert",MB_ICONINFORMATION);return;}
    if(!GetTempPathA(MAX_PATH,dir)||!GetTempFileNameA(dir,"atr",0,tmp)){MessageBoxA(h,why[4],"Convert",MB_ICONEXCLAMATION);return;}
    r=convert(img,tmp);
    if(!r){
        ((int(THIS*)(void*))0x4070c9)(img);
        if(!CopyFileA(tmp,*(char**)(dlg+0x26c),FALSE))r=4;
        hook_open(img,*(char**)(dlg+0x26c));}
    DeleteFileA(tmp);
    if(r){p=scpy(msg,"Not converted. ");p=scpy(p,why[r]);scpy(p,"\n\nNothing was changed.");MessageBoxA(h,msg,"Convert",MB_ICONEXCLAMATION);refresh(dlg);return;}
    q=*(char**)(dlg+0x270);                                  /* new name, so Save cannot hit the original */
    if(slen(q)<600){char*dot=0;p=scpy(nm,q);for(q=nm;*q;q++){if(*q=='\\')dot=0;if(*q=='.')dot=q;}
        scpy(dot?dot:p,"_SD2.atr");((void*(THIS*)(void*,const char*))0x413fb8)(dlg+0x270,nm);}
    F32(dlg,0x260)=1;F32(dlg,0x15a8)=1;
    refresh(dlg);
    p=scpy(msg,"This is now a SpartaDOS 2.x copy, so you can delete, insert and rename.\n\nThe 1.x disk file has not been changed. Press Save to keep this copy as:\n");
    scpy(p,*(char**)(dlg+0x270));
    MessageBoxA(h,msg,"Converted to SpartaDOS 2.x",MB_ICONINFORMATION);}
/* ---- menu loader and DOS on the boot sectors ----
 * The menu (menu/boot.s, menu/menu.s) is stored as MENU.SYS in the main directory
 * and found by name, so moving it around the disk does no harm. */
#include "menu_bin.h"
extern const u8 bld_title[];
#define NTHEME 12
static char g_bootmsg[1200];
static int toroot(u8*img){Vol v;                             /* main directory; 1 = unusable disk */
    if(is_sparta(img)){if(vopen(&v,img))return 1;F16(img,I_CURDIR)=v.root;}else F16(img,I_CURDIR)=DROOT;
    return 0;}
static int menuable(u8*img){int t=F32(img,I_FILE)?F8(img,I_TYPE):0;
    return (t==T_DOS2||t==T_MYDOS||t==T_SPARTA2)&&F16(img,I_BPS)<512;}
static int rboot(u8*img,u8*b){u8 s[512];int i;for(i=0;i<3;i++){if(rsec(img,i+1,s))return 1;memcpy(b+i*128,s,128);}return 0;}
static int wboot(u8*img,const u8*b){u8 s[512];int i,r=0;memset(s,0,512);
    for(i=0;i<3;i++){memcpy(s,b+i*128,128);r|=wsec(img,i+1,s);}
    c_fflush(*(FILE_**)(img+I_FILE));return r;}
#define MIDX(img) ((is_sparta(img)?2:0)+(F16(img,I_BPS)==256))
/* what is on the boot sectors: 0 nothing that starts, 1 our menu, 2 something else */
static int bootkind(u8*img){u8 b[384];u32 i;
    if(rboot(img,b))return 2;
    for(i=15;i+11<=384;i++)if(!mcmp(b+i,"MENU    SYS",11))return 1;    /* the boot code of any version has this name in it */
    if(is_sparta(img)){
        return w16(b+40)||mcmp(b+128+sizeof bootmsg,bootstr,sizeof bootstr-1)?2:0;}
    for(i=0;i<384;i++)if(b[i])return b[1]&&w16(b+15)?2:0;      /* DOS 2 leaves the DOS.SYS sector 0 when there is none */
    return 0;}
static u8*rootfile(u8*img,const char*name,u32*len){          /* from the current directory */
    u8*b=0,*e;
    if(is_sparta(img)){Vol v;Dir d;if(begin(img,&v,&d))return 0;
        if((e=dfind(&d,name))&&!(e[0]&0x20)){*len=w24(e+3);b=spread(&v,e);}dfree(&d);}
    else{Dos*d=dosopen(img);if(!d)return 0;if((e=dosfind(d,name))&&!(e[0]&0x10))b=dread(d,e,len);c_free(d);}
    return b;}
/* The loader sits at $0700 and moves to $0400 when a program needs that memory (menu.s, "where").
 * 1 = this program loads into both places and will not work from the menu */
static int clashes(u8*b,u32 n,int sp){u32 p=0,a,z;int lowt=0,moved=0,lo,hi;
    if(n<6||w16(b)!=0xffff)return 0;
    while(p+4<=n){a=w16(b+p);if(a==0xffff){p+=2;continue;}z=w16(b+p+2);if(z<a)return 0;
        lo=(a<0x600&&z>=0x3c0)||(sp&&a<0x180&&z>=0x100);hi=a<(sp?0xb00u:0xa00u)&&z>=0x700;
        if(lo&&moved)return 1;
        if(lo)lowt=1;
        if(hi&&!moved){if(lowt)return 1;moved=1;}
        p+=4+z-a+1;}
    return 0;}
static char*clashlist(u8*img,char*p){int i,k=0,sp=is_sparta(img);char nm[16];u32 n;u8*b;
    Vol v;Dir d;Dos*q=0;
    if(sp){if(begin(img,&v,&d))return p;}else if(!(q=dosopen(img)))return p;
    for(i=0;sp?i<1500:i<64;i++){u8*e;b=0;
        if(sp){e=dent(&d,i);if(!e||!e[0])break;if(!live(e)||(e[0]&0x20))continue;n=w24(e+3);if(n<65536*4)b=spread(&v,e);efull(e+6,nm);}
        else{e=q->dir+i*16;if(!e[0])break;if(!dlive(e)||(e[0]&0x10))continue;b=dread(q,e,&n);efull(e+5,nm);}
        if(b){int l=slen(nm);if(!(l>4&&!mcmp(nm+l-4,".SYS",4))&&clashes(b,n,sp)&&k++<12){p=scpy(p,k>1?", ":"\n\nThese use the memory the menu needs while loading and will need a DOS: ");p=scpy(p,nm);}c_free(b);}}
    if(k>12)p=scpy(p," and more");
    if(sp)dfree(&d);else c_free(q);
    return p;}
/* 0 done, 1 no room, 2 write error, 3 wrong kind of disk */
__cdecl int addmenu(u8*img,const char*title,int theme,int big,int items) SEC_;
__cdecl int addmenu(u8*img,const char*title,int theme,int big,int items){
    u8 b[384],tm[6],*m;u32 cur=F16(img,I_CURDIR),len,i;int k=MIDX(img),r;
    if(!menuable(img)||toroot(img))return 3;
    len=mmenulen[k];if(!(m=c_malloc(len)))return 1;
    memcpy(m,mmenu[k],len);
    for(i=0;title[i]&&i<30;i++)m[4+i]=(title[i]>=32&&title[i]<96)||(title[i]>='a'&&title[i]<='z')?title[i]:' ';
    m[3]=i;m[34]=theme>=0&&theme<NTHEME?theme:0;m[35]=big==1;m[36]=items&7;
    stampnow(tm);
    r=is_sparta(img)?spput(img,(const u8*)"MENU    SYS",m,len,tm,0,0):dosput(img,(const u8*)"MENU    SYS",m,len);
    c_free(m);F16(img,I_CURDIR)=cur;
    if(!r)return 1;
    if(is_sparta(img)){if(rboot(img,b))return 2;
        b[0]=0;b[1]=3;p16(b+2,0x3000);p16(b+4,0x07e0);b[6]=0x4c;p16(b+7,0x3080);p16(b+40,0);
        memset(b+128,0,256);memcpy(b+128,mboot[k],mbootlen[k]);}
    else{memset(b,0,384);memcpy(b,mboot[k],mbootlen[k]);}
    return wboot(img,b)?2:0;}
static char*leafname(const char*p,char*o){const char*q=p;char*e=0,*s=o;int n=0;
    for(;*p;p++)if(*p=='\\'||*p=='/'||*p==':')q=p+1;
    for(;*q&&n<30;n++){if(*q=='.')e=o;*o++=*q=='_'?' ':*q;q++;}
    if(e&&!*q)o=e;*o=0;return s;}
static char g_preset[40];static int g_items=4,g_big,g_theme;                /* the last theme chosen stays the default */
/* ---- the preview: the first page of the menu, drawn the way menu.s does it ---- */
#include "preview_data.h"
#define PW 336
#define PH 216
static u32 pv_px[PW*PH];
static char pv_name[36][16];static int pv_n,pv_phase;         /* first files of the disk, and how many there are */
static void pvlist(u8*img){int i,sp=is_sparta(img);char nm[16];Vol v;Dir d;Dos*q=0;
    pv_n=0;
    if(sp){if(begin(img,&v,&d))return;}else if(!(q=dosopen(img)))return;
    for(i=0;sp?i<1500:i<64;i++){u8*e,*x;int dir;
        if(sp){e=dent(&d,i);if(!e||!e[0])break;if(!live(e))continue;x=e+6;dir=e[0]&0x20;}
        else{e=q->dir+i*16;if(!e[0])break;if(!dlive(e))continue;x=e+5;dir=e[0]&0x10;}
        if(!dir&&(!mcmp(x+8,"SYS",3)||(sp&&!mcmp(x+8,"DOS",3))))continue;
        if(pv_n<36){efull(x,nm);if(dir)scpy(nm+slen(nm),">");memcpy(pv_name[pv_n],nm,16);}
        pv_n++;}
    if(sp)dfree(&d);else c_free(q);}
static void pvchar(int x,int y,int c,int wx,int hx,int col){
    const u8*g;int i,j;u32 rgb=pv_pal[(col&255)>>1];
    if(c<32||c>122)return;
    g=pv_font[c-32];
    for(j=0;j<8*hx;j++)for(i=0;i<8*wx;i++)if(g[j/hx]&(0x80>>(i/wx)))
        if(y+j>=0&&y+j<PH&&x+i<PW)pv_px[(y+j)*PW+x+i]=rgb;}
static void pvbox(int x,int y,int w,int h,int col){int i,j;for(j=y;j<y+h&&j<PH;j++)for(i=x;i<x+w&&i<PW;i++)pv_px[j*PW+i]=pv_pal[(col&255)>>1];}
static void pvtext(int row,const char*s,int col){int x=8+(40-slen(s))/2*8;while(*s){pvchar(x,16+row*8,*s++,1,1,col);x+=8;}}
static void preview(const char*title,int theme,int big,int items){
    const u8*m=mmenu[0],*t=m+w16(m+37)-0x1800+theme;          /* tables of menu.s: tlum tlumb tmove tbord tacc tlo thi ttlo tthi */
    const u8*bgs=m+(t[60]|t[72]<<8)-0x1800,*fade=m+(t[84]|t[96]<<8)-0x1800;
    int ph=t[24]?pv_phase:0,isz=items&3,r,i,j,k,bord=t[36],len=slen(title),row,col,voff=0,hcol=isz<2?3:2;
    static const u8 rows_[4]={18,9,18,9},page[4]={36,18,18,9};int rows=rows_[isz],n=pv_n<page[isz]?pv_n:page[isz];
    u8 bg[24],tx[24];
    for(r=0;r<24;r++){
        k=r;if((isz&1)&&r>=2&&r<20)k=(r>>1)^1;
        i=t[(k&1)?12:0];bg[r]=bgs[r]+ph;tx[r]=i?((bgs[r]&0xf0)|i)+ph:ph;}
    pvbox(0,0,PW,PH,bord?bord:bg[0]);
    for(r=0;r<24;r++){
        int y=16+r*8,b=(bord&&(r==0||isz<2))?bord:bg[r];
        pvbox(0,y,PW,r==23?16:8,b);if(r||!big)pvbox(8,y,320,8,bg[r]);}
    if(!big){                                                /* title */
        pvbox(8,16,320,8,tx[0]);
        for(i=0;i<len;i++)pvchar(8+((40-len)/2+i)*8,16,title[i],1,1,bg[0]);
    }else{int a=len,s=len,two=len>20,l;char ch;
        if(two){for(a=20;a>9&&title[a]!=' ';a--);if(a>9)s=a+1;else a=s=20;}
        for(l=0;l<=two;l++){int f=l?s:0,c=l?len-s:a,x;if(c>20)c=20;x=8+(20-c)/2*16;
            for(i=0;i<c;i++){const u8*g;ch=title[f+i];if(ch>='a'&&ch<='z')ch-=32;if(ch<32||ch>95)ch=32;g=pv_font[ch-32];
                for(j=0;j<(two?8:16);j++)for(k=0;k<16;k++)if(g[two?j:j/2]&(0x80>>(k/2)))
                    pv_px[(8+l*8+j)*PW+x+i*16+k]=pv_pal[((fade[l*8+j]+ph)&255)>>1];}}}
    if((items&4)&&pv_n<=rows){voff=(rows-pv_n)/2;if(isz<2)hcol=12;}
    for(i=0;i<n;i++){char s[20];int f,x,y,wx=isz>=2?2:1,hx=(isz&1)+1;
        k=i;col=hcol;if(k>=rows){k-=rows;col=21;}
        row=2+(k+voff)*hx;y=16+row*8;x=8+col*8*wx;
        s[0]=' ';s[1]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789"[i];s[2]=' ';scpy(s+3,pv_name[i]);
        for(j=0;j<hx;j++){                                   /* row by row, the background can change halfway */
            f=tx[row+j];
            if(!i){if(isz<2)pvbox(x,y+j*8,128,8,f);else if(!j)pvbox(0,y,PW,8*hx,tx[row]);f=bg[row+(isz<2?j:0)];}
            else if(isz>=2)f=tx[row];
            for(k=0;s[k];k++){int cc=(isz>=2&&k==1&&i)?t[48]:f,q;const u8*g=pv_font[(s[k]&127)-32];
                for(q=0;q<8;q++){int gy=hx==2?j*4+q/2:q,z;for(z=0;z<8*wx;z++)if(g[gy]&(0x80>>(z/wx)))pv_px[(y+j*8+q)*PW+x+k*8*wx+z]=pv_pal[(cc&255)>>1];}}}}
    if(!pv_n)pvtext(21,"Nothing here. ESC goes back",tx[21]);
    pvtext(22,"Letter, or arrows/joystick + RETURN/fire",tx[22]);
    if(pv_n>page[isz])pvtext(23,"SPACE for more",tx[23]);
}
static int g_two=1;                                          /* size of the preview, 1 or 2 */
static void pvread(HWND h,int*theme,int*big,int*items){int i;
    *big=SendDlgItemMessageA(h,1052,BM_GETCHECK,0,0)==1;
    for(i=NTHEME-1;i&&!SendDlgItemMessageA(h,1031+i,BM_GETCHECK,0,0);i--);
    *theme=i;
    for(i=3;i&&!SendDlgItemMessageA(h,1055+i,BM_GETCHECK,0,0);i--);
    *items=i|(SendDlgItemMessageA(h,1061,BM_GETCHECK,0,0)==1?4:0);}
static void pvpaint(HWND h,DRAWITEMSTRUCT*d){
    typedef int (WINAPI*sdb)(HDC,int,int,int,int,int,int,int,int,const void*,const BITMAPINFO*,UINT,DWORD);
    static sdb f;BITMAPINFO b;char s[40];int th,bg,it;
    if(!f&&!(f=(sdb)GetProcAddress(LoadLibraryA("gdi32.dll"),"StretchDIBits")))return;
    GetDlgItemTextA(h,1030,s,31);pvread(h,&th,&bg,&it);
    preview(s,th,bg,it);
    memset(&b,0,sizeof b);b.bmiHeader.biSize=40;b.bmiHeader.biWidth=PW;b.bmiHeader.biHeight=-PH;b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32;
    f(d->hDC,0,0,d->rcItem.right,d->rcItem.bottom,0,0,PW,PH,pv_px,&b,0,0x00CC0020);}
static void pvlayout(HWND h){                                /* the preview in whole pixels, the window around it */
    RECT w,c,o;int sw=GetSystemMetrics(SM_CXSCREEN),sh=GetSystemMetrics(SM_CYSCREEN),W,H,x,y;HWND p=GetDlgItem(h,1060);
    GetWindowRect(h,&w);GetClientRect(h,&c);GetWindowRect(GetDlgItem(h,1062),&o);
    x=o.left;y=o.bottom;{POINT q={x,y};ScreenToClient(h,&q);x=q.x;y=q.y+4;}
    g_two=(sw>=x+2*PW+60&&sh>=y+2*PH+100)?2:1;
    SetWindowPos(p,0,x,y,PW*g_two,PH*g_two,SWP_NOZORDER);
    W=x+PW*g_two+14;H=y+PH*g_two+14;if(H<c.bottom)H=c.bottom;
    W+=(w.right-w.left)-c.right;H+=(w.bottom-w.top)-c.bottom;
    x=(sw-W)/2;y=(sh-H)/2;if(x<0)x=0;if(y<0)y=0;
    SetWindowPos(h,0,x,y,W,H,SWP_NOZORDER);}
static INT_PTR CALLBACK titleproc(HWND h,UINT m,WPARAM w,LPARAM l){
    if(m==WM_INITDIALOG){SendDlgItemMessageA(h,1030,EM_LIMITTEXT,30,0);SetDlgItemTextA(h,1030,g_preset);
        SendDlgItemMessageA(h,1031+g_theme,BM_SETCHECK,1,0);SendDlgItemMessageA(h,1051+g_big,BM_SETCHECK,1,0);
        SendDlgItemMessageA(h,1055+(g_items&3),BM_SETCHECK,1,0);SendDlgItemMessageA(h,1061,BM_SETCHECK,g_items>>2,0);
        pvlayout(h);SetTimer(h,1,133,0);
        SendDlgItemMessageA(h,1030,EM_SETSEL,0,-1);return TRUE;}
    if(m==WM_DRAWITEM&&w==1060){pvpaint(h,(DRAWITEMSTRUCT*)l);return TRUE;}
    if(m==WM_TIMER){int a,b,i;pv_phase=(pv_phase+16)&0xf0;pvread(h,&a,&b,&i);if(a==3)InvalidateRect(GetDlgItem(h,1060),0,FALSE);return TRUE;}
    if(m==WM_COMMAND&&LOWORD(w)==IDOK){GetDlgItemTextA(h,1030,g_preset,31);pvread(h,&g_theme,&g_big,&g_items);EndDialog(h,1);return TRUE;}
    if(m==WM_COMMAND&&LOWORD(w)==IDCANCEL){EndDialog(h,0);return TRUE;}
    if(m==WM_COMMAND&&LOWORD(w)>=1030&&LOWORD(w)<=1061)InvalidateRect(GetDlgItem(h,1060),0,FALSE);
    return FALSE;}
THIS void hook_addmenu(u8*dlg){
    u8*img=dlg+0x274,*b;HWND h=HW(dlg);int k,r;u32 cur,n;char*p;
    if(!F32(img,I_FILE)||offer(dlg))return;
    if(!menuable(img)){MessageBoxA(h,"The menu needs a DOS 2, MyDOS or SpartaDOS disk with 128 or 256 byte sectors","Add Menu",MB_ICONINFORMATION);return;}
    k=bootkind(img);
    if(k==2&&MessageBoxA(h,"This disk already has something on its boot sectors, probably a DOS. With the menu it will start the menu instead.\n\nGo on?","Add Menu",MB_ICONQUESTION|MB_YESNO)!=IDYES)return;
    leafname(*(char**)(dlg+0x270),g_preset);
    cur=F16(img,I_CURDIR);
    if(k==1&&!toroot(img)){b=rootfile(img,"MENU.SYS",&n);if(b){if(n>40&&b[3]<=30){memcpy(g_preset,b+4,b[3]);g_preset[b[3]]=0;g_theme=b[34]<NTHEME?b[34]:0;g_big=b[35]==1;g_items=b[35]<2&&b[36]<8?b[36]:0;    /* before 1.14.7 that byte is $20 */}c_free(b);}}
    if(!toroot(img))pvlist(img);
    F16(img,I_CURDIR)=cur;
    if(DialogBoxIndirectParamA(GetModuleHandleA(0),(LPCDLGTEMPLATEA)bld_title,h,titleproc,0)!=1)return;
    r=addmenu(img,g_preset,g_theme,g_big,g_items);
    if(r!=1)F32(dlg,0x15a8)=1;
    if(r)MessageBoxA(h,r==1?"There is no room for MENU.SYS on this disk (about 5K, and one entry in the main directory)":"The boot sectors could not be written","Add Menu",MB_ICONEXCLAMATION);
    else{
        p=scpy(g_bootmsg,"This disk now starts with a menu of its programs. No DOS is needed.\n\nYou can go on adding and deleting files, the menu always shows what is there. Leave MENU.SYS on the disk.\n\nSELECT on the Atari shows the other themes.");
        toroot(img);clashlist(img,p);F16(img,I_CURDIR)=cur;
        MessageBoxA(h,g_bootmsg,"Add Menu",MB_ICONINFORMATION);}
    refresh(dlg);}

/* ---- Write DOS: boot sectors and DOS files copied from a boot disk of the user's ---- */
static int hasmydos(const u8*b,u32 n){u32 i,j;               /* "MYDOS" in any case, normal or inverse */
    for(i=0;i+5<=n;i++){for(j=0;j<5&&up(b[i+j]&0x7f)=="MYDOS"[j];j++);if(j==5)return 1;}return 0;}
static const char*const dwhy[]={"","The boot disk could not be opened. It has to be an ATR disk image.",
    "That disk has no DOS on it that could be copied.",
    "That boot disk is of the other kind. SpartaDOS and BW-DOS go on SpartaDOS disks; Atari DOS, MyDOS and the like go on DOS 2 and MyDOS disks.",
    "There is not enough room for the DOS files. They have to be near the start of the disk, so do this before adding files.",
    "Writing to the disk image failed.","The DOS files on that boot disk could not be read.",
    "This is a SpartaDOS 1.x boot disk. Use one with version 2 or 3."};
/* ask=0: only do it; returns index into dwhy, -1 = looks unsuitable and force is 0 */
static int wdos(u8*img,u8*src,int force){
    u8 sb[384],tb[384],n11[11],*b=0,*c=0,*e;u32 len,len2=0,i,lim,need,fr;int r=0,sp=is_sparta(img);char nm[16];
    if(is_sparta(src)!=sp)return F8(src,I_TYPE)?3:2;
    if(sp&&F8(src,I_TYPE)==T_SPARTA1)return 7;
    if(!menuable(src))return 2;
    if(toroot(src)||toroot(img)||rboot(src,sb)||rboot(img,tb))return 1;
    if(sp){Vol v;Dir d;u32 at=w16(sb+40);u8 a=0;u16 m;
        if(!at||begin(src,&v,&d))return 2;
        for(i=0;(e=dent(&d,i))&&e[0];i++)if(live(e)&&!(e[0]&0x20)&&w16(e+1)==at){memcpy(n11,e+6,11);len=w24(e+3);b=spread(&v,e);a=1;break;}
        if(!b){dfree(&d);return a?6:2;}
        r=spput(img,n11,b,len,e+17,0,&m)?0:4;
        dfree(&d);c_free(b);if(r)return r;
        if(rboot(img,tb))return 5;
        memcpy(tb,sb,9);memcpy(tb+43,sb+43,85);memcpy(tb+128,sb+128,256);p16(tb+40,m);
        return wboot(img,tb)?5:0;}
    {Dos*d=dosopen(src),*t;u32 at=w16(sb+15);
     if(!d)return 6;
     if(!sb[1]||!sb[14]||!at){c_free(d);return 2;}
     for(i=0;i<64;i++){e=d->dir+i*16;if(!e[0])break;if(dlive(e)&&!(e[0]&0x10)&&w16(e+3)==at){memcpy(n11,e+5,11);b=dread(d,e,&len);if(!b)r=6;break;}}
     if(!b&&!r)r=2;
     if(!r&&(e=dosfind(d,"DUP.SYS"))&&!(c=dread(d,e,&len2)))r=6;
     c_free(d);
     if(!r&&!force){int my=hasmydos(b,len)||(c&&hasmydos(c,len2));
        if(!my&&(F16(img,I_SECS)>1040||(is_ed(img)?!is_ed(src):F16(img,I_BPS)!=F16(src,I_BPS))))r=-1;
        if(my&&is_ed(img))r=-1;}
     if(!r){                                                  /* the boot code follows 10 bit links */
        if(!(t=dosopen(img))||dbits(t,0))r=5;
        else{efull(n11,nm);if((e=dosfind(t,nm)))dunlink(t,e);
            if((e=dosfind(t,"DUP.SYS"))&&c)dunlink(t,e);
            lim=F16(img,I_SECS)<719?F16(img,I_SECS):719;need=(len+F16(img,I_BPS)-4)/(F16(img,I_BPS)-3);
            for(fr=0,i=4;i<=lim;i++)fr+=dget(t,i)!=0;
            if(fr<need||dcount(t)<need+(len2+F16(img,I_BPS)-4)/(F16(img,I_BPS)-3))r=4;}
        if(t)c_free(t);}
     if(!r){                                                  /* old copies out first, so the new ones get the low sectors */
        efull(n11,nm);dosdel(img,nm);if(c)dosdel(img,"DUP.SYS");
        if(!dosput(img,n11,b,len)||(c&&!dosput(img,(const u8*)"DUP     SYS",c,len2)))r=4;}
     if(!r){
        if(!(t=dosopen(img))||!(e=dosfind(t,nm)))r=5;
        else{memcpy(tb,sb,384);p16(tb+15,w16(e+3));
            tb[14]=F16(img,I_BPS)==256?2:1;tb[17]=F16(img,I_BPS)-3;
            r=wboot(img,tb)?5:0;}
        if(t)c_free(t);}
     if(b)c_free(b);if(c)c_free(c);}
    return r;}
/* saved double density ATRs keep the three boot sectors at 128 bytes; the code here wants every
 * sector 256 bytes apart, as in the program's own work copies */
static int spreadatr(const char*in,const char*out){
    u8*b,h[16+768],z[128];u32 n,i,skip;FILE_*f,*o;int r=1;
    if(!(f=c_fopen(in,"rb")))return 1;
    memset(h,0,sizeof h);memset(z,0,128);
    if(!(b=c_malloc(65536))){c_fclose(f);return 1;}
    if(c_fread(h,1,16+768,f)<400||w16(h)!=0x296)goto out;
    c_fseek(f,0,2);n=0;c_fseek(f,16,0);while((i=c_fread(b,1,65536,f)))n+=i;
    if(!(o=c_fopen(out,"wb")))goto out;
    skip=0;
    if(w16(h+4)==256){
        if(n%256==128)skip=384;
        else{for(i=384;i<768&&!h[16+i];i++);
            if(i==768){for(i=128;i<256&&!h[16+i];i++);if(i<256)skip=768;}}}
    r=c_fwrite(h,1,16,o)!=16;
    if(skip)for(i=0;i<3;i++)r|=c_fwrite(h+16+i*128,1,128,o)!=128||c_fwrite(z,1,128,o)!=128;
    c_fseek(f,16+skip,0);
    while((i=c_fread(b,1,65536,f)))r|=c_fwrite(b,1,i,o)!=i;
    r|=c_fclose(o);
out:c_free(b);c_fclose(f);return r;}
__cdecl int writedos(u8*img,const char*path,int force) SEC_;
__cdecl int writedos(u8*img,const char*path,int force){
    char dir[MAX_PATH],tmp[MAX_PATH];u32 cur=F16(img,I_CURDIR);int r;
    if(!GetTempPathA(MAX_PATH,dir)||!GetTempFileNameA(dir,"atr",0,tmp))return 1;
    if(spreadatr(path,tmp)){DeleteFileA(tmp);return 1;}
    memset(g_new,0,sizeof g_new);
    if(hook_open(g_new,tmp)>1||!F32(g_new,I_FILE)){DeleteFileA(tmp);return 1;}
    r=wdos(img,g_new,force);
    ((int(THIS*)(void*))0x4070c9)(g_new);DeleteFileA(tmp);
    F16(img,I_CURDIR)=cur;return r;}
THIS void hook_writedos(u8*dlg){
    typedef BOOL (WINAPI*gofn)(OPENFILENAMEA*);
    static char path[MAX_PATH];u8*img=dlg+0x274;HWND h=HW(dlg);OPENFILENAMEA o;gofn f;int r;
    if(!F32(img,I_FILE)||offer(dlg))return;
    if(!menuable(img)){MessageBoxA(h,"DOS can go on DOS 2, MyDOS and SpartaDOS disks with 128 or 256 byte sectors","Write DOS",MB_ICONINFORMATION);return;}
    if(bootkind(img)&&MessageBoxA(h,"This disk already starts something. Replace that with the DOS?","Write DOS",MB_ICONQUESTION|MB_YESNO)!=IDYES)return;
    f=(gofn)GetProcAddress(LoadLibraryA("comdlg32.dll"),"GetOpenFileNameA");
    memset(&o,0,sizeof o);o.lStructSize=76;o.hwndOwner=h;o.lpstrFilter="Atari disk images (*.atr)\0*.atr\0All files\0*.*\0";
    o.lpstrFile=path;o.nMaxFile=MAX_PATH;o.lpstrTitle="Pick a boot disk to copy the DOS from";o.Flags=OFN_FILEMUSTEXIST|OFN_HIDEREADONLY|OFN_NOCHANGEDIR;
    path[0]=0;if(!f||!f(&o))return;
    r=writedos(img,path,0);
    if(r==-1){if(MessageBoxA(h,"The DOS on that boot disk was probably not made for a disk of this size. Atari DOS 2.0 needs 90K disks and DOS 2.5 needs 90K or 130K; use MyDOS for the rest.\n\nCopy it anyway?","Write DOS",MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES)return;
        r=writedos(img,path,1);}
    if(!r||r==5||r==4)F32(dlg,0x15a8)=1;
    MessageBoxA(h,r?dwhy[r]:"The DOS from that disk is on this one now, and it should start by itself.","Write DOS",r?MB_ICONEXCLAMATION:MB_ICONINFORMATION);
    refresh(dlg);}

static int offer(u8*dlg){                                    /* 1 = this is a 1.x disk, handled here */
    u8*img=dlg+0x274;
    if(!F32(img,I_FILE)||F8(img,I_TYPE)!=T_SPARTA1)return 0;
    if(MessageBoxA(HW(dlg),"This is a SpartaDOS 1.x disk. You can view and extract its files, but it is read-only here, because changing it could make it unreadable in SpartaDOS 1.x.\n\nMake a SpartaDOS 2.x copy that you can change? The original disk file is not touched.",
        "SpartaDOS 1.x disk",MB_ICONQUESTION|MB_YESNO)==IDYES)hook_convert(dlg);
    return 1;}
#define GUARDED(name,orig) THIS void name(u8*dlg){if(!offer(dlg))((dlg_t)orig)(dlg);}
GUARDED(hook_insbin,0x40df8b) GUARDED(hook_instxt,0x411433) GUARDED(hook_del,0x40e8c5)
GUARDED(hook_ren,0x410edb) GUARDED(hook_lck,0x4117c1) GUARDED(hook_unl,0x411b3f)
static void buttons(u8*dlg){                                 /* the two new buttons */
    u8*img=dlg+0x274;int t=F32(img,I_FILE)?F8(img,I_TYPE):0;HWND h=HW(dlg);
    EnableWindow(GetDlgItem(h,23),t==T_SPARTA2||(t&&dosok(img)));
    EnableWindow(GetDlgItem(h,27),t==T_SPARTA1);
    EnableWindow(GetDlgItem(h,28),menuable(img)||t==T_SPARTA1);EnableWindow(GetDlgItem(h,29),menuable(img)||t==T_SPARTA1);}
static void viewbtn(u8*dlg){HWND h=HW(dlg);EnableWindow(GetDlgItem(h,20),F32(dlg,0x274+I_FILE)&&IsWindowEnabled(GetDlgItem(h,3)));}
/* saving closes and reopens the work copy, which would leave the directory shown */
static void saved(u8*dlg,int orig){
    u8*img=dlg+0x274;u32 cur=F16(img,I_CURDIR),t=F8(img,I_TYPE),sub=insub(img);
    ((dlg_t)orig)(dlg);
    if(sub&&F32(img,I_FILE)&&F8(img,I_TYPE)==t){F16(img,I_CURDIR)=cur;refresh(dlg);}}
THIS void hook_save(u8*dlg){saved(dlg,0x40f663);}
THIS void hook_saveas(u8*dlg){saved(dlg,0x4101e4);}
/* ---- View As ---- */
static FILE_*g_out; static u8 g_ob[4096]; static int g_on;
static void oflush(void){if(g_on)c_fwrite(g_ob,1,g_on,g_out);g_on=0;}
static void ou(u32 u){g_ob[g_on++]=u;g_ob[g_on++]=u>>8;if(g_on>4090)oflush();}     /* UTF-16 */
static void os(const char*p){while(*p)ou((u8)*p++);}
static void onl(void){ou(13);ou(10);}
static void on(u32 v){char t[12];unum(t,v);os(t);}
static void ohex(u32 v,int d){while(d--)ou("0123456789ABCDEF"[v>>(d*4)&15]);}
/* ATASCII to Unicode; inverse video is shown as the plain character */
static const u16 gfx[32]={0x2665,0x251c,0x2595,0x2518,0x2524,0x2510,0x2571,0x2572,0x25e2,0x2597,0x25e3,0x259d,0x2598,0x2594,0x2582,0x2596,
    0x2663,0x250c,0x2500,0x253c,0x25cf,0x2584,0x258e,0x252c,0x2534,0x258c,0x2514,0x241b,0x2191,0x2193,0x2190,0x2192};
static void oat(u8 c){
    if(c==155){ou(0x21b5);return;}
    c&=0x7f;
    ou(c<32?gfx[c]:c==0x60?0x2666:c==0x7b?0x2660:c==0x7d?0x21b0:c==0x7e?0x25c0:c==0x7f?0x25b6:c);}
static void vhex(const u8*b,u32 n){u32 i,j;
    for(i=0;i<n;i+=16){ohex(i,6);os("  ");
        for(j=0;j<16;j++){if(i+j<n)ohex(b[i+j],2);else os("  ");os(j==7?"  ":" ");}
        ou(' ');for(j=0;j<16&&i+j<n;j++){u8 c=b[i+j]&0x7f;ou(c<32||c==0x7f?'.':c);}
        onl();}}
static void vtext(const u8*b,u32 n){u32 i;int pc=1;
    for(i=0;i<n;i++)if(b[i]==155){pc=0;break;}                 /* no Atari line ends: maybe a PC text */
    for(i=0;i<n;i++){u8 c=b[i];
        if(c==155)onl();
        else if(pc&&(c==13||c==10)){onl();if(c==13&&i+1<n&&b[i+1]==10)i++;}
        else if(c==127)ou(9);
        else oat(c);}}
/* 6 byte BCD number the way Atari BASIC prints it */
static void vnum(const u8*p){
    char d[11];int i,e=(p[0]&0x7f)-64,n=10,k,pt;
    for(i=0;i<5;i++){d[i*2]='0'+(p[i+1]>>4)%10;d[i*2+1]='0'+(p[i+1]&15)%10;}
    if(!(p[0]&0x7f)||!p[1]){ou('0');return;}
    if(p[0]&0x80)ou('-');
    while(n>1&&d[n-1]=='0')n--;
    if(e>=-1&&e<=4){
        pt=2*(e+1);k=0;while(k<pt-1&&d[k]=='0')k++;
        if(!pt)ou('0');
        for(;k<pt;k++)ou(d[k]);
        if(n>pt){ou('.');for(k=pt;k<n;k++)ou(d[k]);}
    }else{
        k=d[0]=='0';ou(d[k]);if(n>k+1){ou('.');for(i=k+1;i<n;i++)ou(d[i]);}
        e=2*e+1-k;ou('E');ou(e<0?'-':'+');if(e<0)e=-e;ou('0'+e/10%10);ou('0'+e%10);}}
static u32 bcdint(const u8*p){int e=(p[0]&0x7f)-64,i;u32 v=0;for(i=0;i<=e&&i<5;i++)v=v*100+(p[i+1]>>4)*10+(p[i+1]&15);return v;}
/* SAVEd Atari BASIC or Turbo BASIC XL program, using the original's own word
 * tables: statements at 418498, operators from 4185f8, functions from 4185fc */
#define BWORD(a,i) (*(const char**)((a)+(i)*4))
static int isbasic(const u8*b,u32 n){u32 v=w16(b+2),st;
    if(n<18||w16(b))return 0;
    st=w16(b+8);
    return v<=w16(b+4)&&w16(b+4)<=w16(b+6)&&w16(b+6)<=st&&st<=w16(b+10)&&w16(b+10)<=w16(b+12)&&st-v+14<n;}
static void vvar(const u8*b,u32 n,u32 want){                 /* print variable name number want */
    u32 v=w16(b+2),p=14,e=14+w16(b+4)-v,i=0,q,vt=14+w16(b+6)-v+want*8,ok;
    if(e>n)e=n;
    for(;p<e&&i<want;p++){if(!b[p])break;if(b[p]&0x80)i++;}
    ok=i==want&&p<e&&(b[p]&0x7f)>='A'&&(b[p]&0x7f)<='Z';
    for(q=p;ok&&q<e;q++){u8 c=b[q]&0x7f;
        if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='$'||c=='(')||q-p>120)ok=0;
        if(b[q]&0x80)break;}
    if(ok&&q<e){for(;p<=q;p++)ou(b[p]&0x7f);return;}
    ou('V');on(want);                                         /* names removed or scrambled: number them */
    if(vt<n){if(b[vt]&0x80)ou('$');else if(b[vt]&0x40)ou('(');}}
static void vbasic(const u8*b,u32 n){
    u32 l=14+w16(b+8)-w16(b+2),s,e,x,ln;u8 t;const char*w;
    while(l+4<=n){
        ln=w16(b+l);if(ln>=0x8000)break;                      /* the direct command line ends it */
        if(b[l+2]<5){os("(program is damaged or protected here)");onl();break;}
        e=l+b[l+2];if(e>n)e=n;
        on(ln);ou(' ');s=l+3;
        while(s+1<e){
            x=l+b[s];if(x<=s+1||x>e)x=e;                      /* end of this statement */
            t=b[s+1];s+=2;
            if(t<=100){w=BWORD(0x418498,t);if(w[0]){os(w);if(w[slen(w)-1]!=' ')ou(' ');}}else{os("?");on(t);ou(' ');}
            if(t==0||t==1||t==55){while(s<e&&b[s]!=155)oat(b[s++]);break;}
            while(s<x){t=b[s++];
                if(t==14){if(s+6>x)break;vnum(b+s);s+=6;}
                else if(t==13){u32 v;if(s+6>x)break;v=bcdint(b+s);ou('$');ohex(v,v>255?4:2);s+=6;}   /* Turbo BASIC $xx */
                else if(t==15){u32 k=b[s++];ou('"');while(k--&&s<x)oat(b[s++]);ou('"');}
                else if(t>=16&&t<=60)os(BWORD(0x4185f8,t));
                else if(t>=61&&t<=109)os(BWORD(0x4185fc,t));
                else if(t&0x80)vvar(b,n,t&0x7f);
                else{os("?");on(t);ou('?');}}
            s=x;}
        onl();l+=b[l+2];}
    if(l+3>n){os("(the file ends here, before the end of the program)");onl();}}

static char g_vdir[MAX_PATH];                                /* our own temp folder, removed on exit */
static int vdir(void){char*p;
    if(g_vdir[0])return 1;
    if(!GetTempPathA(MAX_PATH-40,g_vdir)){g_vdir[0]=0;return 0;}
    p=g_vdir+slen(g_vdir);if(p[-1]!='\\')*p++='\\';p=scpy(p,"AtrUtil");p=unum(p,GetCurrentProcessId());scpy(p,"\\");
    if(!CreateDirectoryA(g_vdir,0)&&GetLastError()!=ERROR_ALREADY_EXISTS){g_vdir[0]=0;return 0;}
    return 1;}
static void delin(char*p,int depth){                          /* empty the folder p (ends in \) */
    WIN32_FIND_DATAA*fd=c_malloc(sizeof*fd);HANDLE h;char*e=p+slen(p);
    if(!fd)return;
    scpy(e,"*");h=FindFirstFileA(p,fd);
    if(h!=INVALID_HANDLE_VALUE){do{const char*f=fd->cFileName;
            if((f[0]=='.'&&(!f[1]||(f[1]=='.'&&!f[2])))||(e-p)+slen(f)>MAX_PATH)continue;
            scpy(e,f);
            if(!(fd->dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)){SetFileAttributesA(p,FILE_ATTRIBUTE_NORMAL);DeleteFileA(p);}
            else if(!(fd->dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&depth<16){
                char*q=e+slen(e);*q++='\\';*q=0;delin(p,depth+1);q[-1]=0;RemoveDirectoryA(p);}
        }while(FindNextFileA(h,fd));FindClose(h);}
    *e=0;c_free(fd);}
static void vclean(void){char p[MAX_PATH*2];
    if(!g_vdir[0])return;
    scpy(p,g_vdir);delin(p,0);p[slen(p)-1]=0;RemoveDirectoryA(p);g_vdir[0]=0;}
/* extract one file or directory of the list into folder dir; out = its PC path */
static int xone(u8*dlg,char*nm,char*dir,char*out){
    static u8 fil[0x400];u8*img=dlg+0x274,n11[11];char*p=scpy(out,dir);int i=0,k=0,own;
    if(F8(img,I_TYPE)==5){scpy(p,"KBOOT.EXE");return !((int(__cdecl*)(const char*,const char*))0x4055e4)(*(char**)(dlg+0x26c),out);}
    own=is_sparta(img)||is_ed(img)||dosmine(img,nm);
    ((void*(THIS*)(void*))0x40970a)(fil);
    if(hook_extract(fil,img,nm,dir)!=1)return 0;
    if(!own){scpy(p,nm);return 1;}
    memset(n11,32,11);
    for(;nm[i]&&nm[i]!='.';i++)if(i<8)n11[i]=nm[i];
    if(nm[i])for(i++;nm[i]&&k<3;)n11[8+k++]=nm[i++];
    hostname(n11,p);return 1;}
THIS void hook_viewas(u8*dlg){
    static const char*const tag[]={""," (hex).txt"," (text).txt"," (BASIC).txt"};
    u8*img=dlg+0x274,*b=0;char nm[16],in[MAX_PATH*2],out[MAX_PATH*2],cmd[MAX_PATH*2+20],*p;u32 n=0;int how,ok;
    HWND h=HW(dlg),bt=GetDlgItem(h,20);HMENU m;RECT r;
    if(!F32(img,I_FILE)||enterdir(dlg,0)||!selname(dlg,0,nm))return;
    m=CreatePopupMenu();
    AppendMenuA(m,MF_STRING,1,"&Hex");AppendMenuA(m,MF_STRING,2,"&ATASCII text");AppendMenuA(m,MF_STRING,3,"&BASIC listing");
    GetWindowRect(bt,&r);
    how=TrackPopupMenu(m,TPM_RETURNCMD|TPM_NONOTIFY|TPM_LEFTALIGN,r.left,r.bottom,0,h,0);DestroyMenu(m);
    if(how<1||how>3)return;
    if(!vdir()){MessageBoxA(h,"No temporary folder","View As",MB_ICONEXCLAMATION);return;}
    ok=xone(dlg,nm,g_vdir,in);                                /* the program's own extract, for every disk type */
    if(ok)b=readpc(in,0x1000000,0,&n);
    c_unlink(in);
    if(!b){MessageBoxA(h,"This file could not be read from the disk","View As",MB_ICONEXCLAMATION);return;}
    if(how==3&&!isbasic(b,n)){c_free(b);
        MessageBoxA(h,"This is not a SAVEd Atari BASIC or Turbo BASIC program.\n\nIf it was LISTed or ENTERed, it is plain text: use ATASCII text.","View As",MB_ICONINFORMATION);return;}
    p=scpy(out,in);scpy(p,tag[how]);
    g_out=c_fopen(out,"wb");
    if(!g_out){c_free(b);MessageBoxA(h,"The text for Notepad could not be written","View As",MB_ICONEXCLAMATION);return;}
    g_on=0;ou(0xfeff);
    if(how==1)vhex(b,n);else if(how==2)vtext(b,n);else vbasic(b,n);
    oflush();c_fclose(g_out);c_free(b);
    p=scpy(cmd,"notepad \"");p=scpy(p,out);scpy(p,"\"");
    if(WinExec(cmd,SW_SHOWDEFAULT)<32)MessageBoxA(h,"Error Launching Viewer","Error",MB_ICONEXCLAMATION);}

/* ---- dragging out of the list ----
 * The dragged lines are extracted to our temp folder first, then offered as
 * ordinary files (CF_HDROP), which Explorer, mail programs, emulators and a
 * second AtrUtil window all accept.  Copy only. */
typedef struct { const IDataObjectVtbl*v; LONG ref; HGLOBAL h; } DObj;
typedef struct { const IEnumFORMATETCVtbl*v; LONG ref; ULONG pos; } DEnum;
typedef struct { const IDropSourceVtbl*v; } DSrc;
static int isid(REFIID a,const IID*b){return !mcmp(a,b,16);}
static const IID iUnk={0,0,0,{0xc0,0,0,0,0,0,0,0x46}},iData={0x10e,0,0,{0xc0,0,0,0,0,0,0,0x46}},
    iEnum={0x103,0,0,{0xc0,0,0,0,0,0,0,0x46}},iSrc={0x121,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static const FORMATETC dfmt={CF_HDROP,0,DVASPECT_CONTENT,-1,TYMED_HGLOBAL};

static ULONG WINAPI en_add(IEnumFORMATETC*t){return ++((DEnum*)t)->ref;}
static ULONG WINAPI en_rel(IEnumFORMATETC*t){LONG r=--((DEnum*)t)->ref;if(!r)c_free(t);return r;}
static HRESULT WINAPI en_qi(IEnumFORMATETC*t,REFIID i,void**o){if(isid(i,&iUnk)||isid(i,&iEnum)){*o=t;en_add(t);return S_OK;}*o=0;return E_NOINTERFACE;}
static HRESULT WINAPI en_next(IEnumFORMATETC*t,ULONG n,FORMATETC*f,ULONG*got){DEnum*e=(DEnum*)t;ULONG k=0;
    if(n&&!e->pos){memcpy(f,&dfmt,sizeof*f);e->pos=1;k=1;}
    if(got)*got=k;return k==n?S_OK:S_FALSE;}
static HRESULT WINAPI en_skip(IEnumFORMATETC*t,ULONG n){DEnum*e=(DEnum*)t;ULONG p=e->pos;e->pos=1;return p+n<=1?S_OK:S_FALSE;}
static HRESULT WINAPI en_reset(IEnumFORMATETC*t){((DEnum*)t)->pos=0;return S_OK;}
static HRESULT mkenum(ULONG pos,IEnumFORMATETC**o);
static HRESULT WINAPI en_clone(IEnumFORMATETC*t,IEnumFORMATETC**o){return mkenum(((DEnum*)t)->pos,o);}
static const IEnumFORMATETCVtbl envt={en_qi,en_add,en_rel,en_next,en_skip,en_reset,en_clone};
static HRESULT mkenum(ULONG pos,IEnumFORMATETC**o){DEnum*e=c_malloc(sizeof*e);*o=(IEnumFORMATETC*)e;if(!e)return E_OUTOFMEMORY;e->v=&envt;e->ref=1;e->pos=pos;return S_OK;}

static ULONG WINAPI do_add(IDataObject*t){return ++((DObj*)t)->ref;}
static ULONG WINAPI do_rel(IDataObject*t){DObj*d=(DObj*)t;LONG r=--d->ref;if(!r){GlobalFree(d->h);c_free(d);}return r;}
static HRESULT WINAPI do_qi(IDataObject*t,REFIID i,void**o){if(isid(i,&iUnk)||isid(i,&iData)){*o=t;do_add(t);return S_OK;}*o=0;return E_NOINTERFACE;}
static HRESULT WINAPI do_query(IDataObject*t,FORMATETC*f){return f->cfFormat==CF_HDROP&&(f->tymed&TYMED_HGLOBAL)&&f->dwAspect==DVASPECT_CONTENT?S_OK:DV_E_FORMATETC;}
static HRESULT WINAPI do_get(IDataObject*t,FORMATETC*f,STGMEDIUM*m){DObj*d=(DObj*)t;SIZE_T n;void*a,*b;
    if(do_query(t,f)!=S_OK)return DV_E_FORMATETC;
    n=GlobalSize(d->h);m->tymed=TYMED_HGLOBAL;m->pUnkForRelease=0;m->hGlobal=GlobalAlloc(GHND,n);if(!m->hGlobal)return E_OUTOFMEMORY;
    a=GlobalLock(m->hGlobal);b=GlobalLock(d->h);memcpy(a,b,n);GlobalUnlock(d->h);GlobalUnlock(m->hGlobal);return S_OK;}
static HRESULT WINAPI do_here(IDataObject*t,FORMATETC*f,STGMEDIUM*m){return DATA_E_FORMATETC;}
static HRESULT WINAPI do_canon(IDataObject*t,FORMATETC*f,FORMATETC*o){o->ptd=0;return E_NOTIMPL;}
static HRESULT WINAPI do_set(IDataObject*t,FORMATETC*f,STGMEDIUM*m,BOOL r){return E_NOTIMPL;}
static HRESULT WINAPI do_enum(IDataObject*t,DWORD dir,IEnumFORMATETC**o){*o=0;return dir==DATADIR_GET?mkenum(0,o):E_NOTIMPL;}
static HRESULT WINAPI do_adv(IDataObject*t,FORMATETC*f,DWORD a,IAdviseSink*s,DWORD*c){return OLE_E_ADVISENOTSUPPORTED;}
static HRESULT WINAPI do_unadv(IDataObject*t,DWORD c){return OLE_E_ADVISENOTSUPPORTED;}
static HRESULT WINAPI do_enadv(IDataObject*t,IEnumSTATDATA**o){*o=0;return OLE_E_ADVISENOTSUPPORTED;}
static const IDataObjectVtbl dovt={do_qi,do_add,do_rel,do_get,do_here,do_query,do_canon,do_set,do_enum,do_adv,do_unadv,do_enadv};

static HRESULT WINAPI ds_qi(IDropSource*t,REFIID i,void**o){if(isid(i,&iUnk)||isid(i,&iSrc)){*o=t;return S_OK;}*o=0;return E_NOINTERFACE;}
static ULONG WINAPI ds_ref(IDropSource*t){return 1;}
static HRESULT WINAPI ds_cont(IDropSource*t,BOOL esc,DWORD keys){return esc||(keys&MK_RBUTTON)?DRAGDROP_S_CANCEL:keys&MK_LBUTTON?S_OK:DRAGDROP_S_DROP;}
static HRESULT WINAPI ds_feed(IDropSource*t,DWORD e){return DRAGDROP_S_USEDEFAULTCURSORS;}
static const IDropSourceVtbl dsvt={ds_qi,ds_ref,ds_ref,ds_cont,ds_feed};
static DSrc dsrc={&dsvt};
static int g_dragging;

static int candrag(u8*dlg,int sel){char nm[16],c;u8*img=dlg+0x274;int t;
    if(!F32(img,I_FILE))return 0;
    t=F8(img,I_TYPE);if(!is_sparta(img)&&t!=T_DOS2&&t!=T_MYDOS&&t!=5)return 0;
    c=nameat(dlg,sel,nm);return c&&!(c=='+'&&nm[0]=='.');}
static void dragout(u8*dlg){
    static int serial;
    HWND l=LIST(dlg),h=HW(dlg);int n=SendMessageA(l,LB_GETSELCOUNT,0,0),i,ok=0,bad=0,*sel;u32 used=sizeof(DROPFILES),cap;
    char dir[MAX_PATH*2],path[MAX_PATH*2],nm[16],*p;HGLOBAL g=0;DROPFILES*df;DObj*d;DWORD eff;HCURSOR old;
    if(n<1||!vdir())return;
    p=scpy(dir,g_vdir);p=scpy(p,"drag");p=unum(p,++serial);scpy(p,"\\");
    if(!CreateDirectoryA(dir,0))return;
    sel=c_malloc(n*sizeof*sel);cap=sizeof(DROPFILES)+n*(slen(dir)+16)+2;
    g=GlobalAlloc(GHND,cap);d=xalloc(sizeof*d);
    if(!sel||!g||!d){if(sel)c_free(sel);if(g)GlobalFree(g);if(d)c_free(d);return;}
    old=SetCursor(LoadCursorA(0,(LPCSTR)IDC_WAIT));
    n=SendMessageA(l,LB_GETSELITEMS,n,(LPARAM)sel);
    df=GlobalLock(g);df->pFiles=sizeof(DROPFILES);
    g_text=0;
    for(i=0;i<n;i++){
        if(!candrag(dlg,sel[i]))continue;
        nameat(dlg,sel[i],nm);
        if(!xone(dlg,nm,dir,path)){bad++;continue;}
        ok++;scpy((char*)df+used,path);used+=slen(path)+1;}
    GlobalUnlock(g);SetCursor(old);c_free(sel);
    d->v=&dovt;d->ref=1;d->h=g;
    if(ok){g_dragging=1;DoDragDrop((IDataObject*)d,(IDropSource*)&dsrc,DROPEFFECT_COPY,&eff);g_dragging=0;}
    do_rel((IDataObject*)d);
    /* the files stay until AtrUtil closes: the receiver may still be copying them */
    if(bad)MessageBoxA(h,"Some of the files could not be read from the disk","Drag",MB_ICONEXCLAMATION);}
static WNDPROC g_oldlist; static u8*g_dlg;
static LRESULT CALLBACK listproc(HWND h,UINT m,WPARAM w,LPARAM l){
    WNDPROC o=g_oldlist;
    if(m==WM_LBUTTONDOWN){
        /* a press on a line is a click (select) or the start of a drag */
        LRESULT it=SendMessageA(h,LB_ITEMFROMPOINT,0,l);int i=LOWORD(it);RECT r;POINT pt;
        pt.x=(short)LOWORD(l);pt.y=(short)HIWORD(l);
        if(!HIWORD(it)&&SendMessageA(h,LB_GETITEMRECT,i,(LPARAM)&r)!=LB_ERR&&PtInRect(&r,pt)&&candrag(g_dlg,i)){
            POINT sp=pt;ClientToScreen(h,&sp);SetFocus(h);
            if(DragDetect(h,sp)){
                if(SendMessageA(h,LB_GETSEL,i,0)<=0){          /* a line that was not selected goes alone */
                    SendMessageA(h,LB_SETSEL,0,-1);SendMessageA(h,LB_SETSEL,1,i);hook_selchange(g_dlg);}
                dragout(g_dlg);return 0;}
            CallWindowProcA(o,h,m,w,l);                        /* DragDetect took the button-up */
            return CallWindowProcA(o,h,WM_LBUTTONUP,w&~MK_LBUTTON,l);}}
    if(m==WM_NCDESTROY)SetWindowLongA(h,GWL_WNDPROC,(LONG)o);
    return CallWindowProcA(o,h,m,w,l);}

/* ---- drag and drop from Windows ----
 * One disk image: open it.  Anything else: insert into the directory shown,
 * folders included.  Shift held while dropping = Insert Txt. */
typedef struct { u8*dlg,*img; HWND h; int text,done,dirs,bad,nodir,stop,okdos; char first[MAX_PATH]; } Drop;
static const char*leaf(const char*p){const char*q=p;for(;*p;p++)if(*p=='\\'||*p==':'||*p=='/')q=p+1;return q;}
static int isimage(const char*p){const char*e=0;for(p=leaf(p);*p;p++)if(*p=='.')e=p;
    return e&&(!lstrcmpiA(e,".atr")||!lstrcmpiA(e,".xfd")||!lstrcmpiA(e,".dcm"));}
/* name in the current directory? 0 no, 1 file, 2 directory (*at = where it is) */
static int has(u8*img,const u8*n11,u32*at){
    int r=0;u8*e;
    if(is_sparta(img)){Vol v;Dir d;if(begin(img,&v,&d))return 0;
        if((e=dfind11(&d,n11))){r=e[0]&0x20?2:1;*at=w16(e+1);}dfree(&d);
    }else{Dos*d=dosopen(img);char t[16];if(!d)return 0;efull(n11,t);
        if((e=dosfind(d,t))){r=e[0]&0x10?2:1;*at=w16(e+3);}c_free(d);}
    return r;}
static void dropbad(Drop*d,const char*path){if(!d->bad++)lstrcpynA(d->first,leaf(path),MAX_PATH);}
static void dropone(Drop*d,char*path,int depth){              /* path has room for MAX_PATH+ */
    u8*img=d->img,n[11];char t[16],msg[400],*p;u32 at=0,cur;int k;DWORD a=GetFileAttributesA(path);
    static u8 fil[0x400];
    if(d->stop)return;
    if(a==INVALID_FILE_ATTRIBUTES||mkname(leaf(path),n)){dropbad(d,path);return;}
    efull(n,t);k=has(img,n,&at);
    if(!(a&FILE_ATTRIBUTE_DIRECTORY)){
        if(k==2){dropbad(d,path);return;}
        if(k==1){
            p=scpy(msg,t);p=scpy(p," is already in this directory.\n\nReplace it with ");lstrcpynA(p,leaf(path),200);scpy(p+slen(p),"?");
            k=MessageBoxA(d->h,msg,"Insert",MB_ICONQUESTION|MB_YESNOCANCEL);
            if(k==IDCANCEL)d->stop=1;
            if(k!=IDYES)return;}
        ((void*(THIS*)(void*))0x40970a)(fil);
        if(hook_insert(fil,img,path,t,d->text)==1)d->done++;else dropbad(d,path);
        return;}
    /* a folder */
    if(a&FILE_ATTRIBUTE_REPARSE_POINT||depth>12||k==1||slen(path)>MAX_PATH-6){dropbad(d,path);return;}
    if(!is_sparta(img)&&!dosok(img)){if(!d->nodir++)dropbad(d,path);return;}
    if(!k){
        if(F8(img,I_TYPE)==T_DOS2&&!d->okdos){
            if(MessageBoxA(d->h,"Directories only work in MyDOS. This disk could be Atari DOS or MyDOS, they look the same.\n\nMake a directory for the folder?","Insert",MB_ICONQUESTION|MB_YESNO)!=IDYES){d->stop=1;return;}
            d->okdos=1;}
        if(!makedir(img,t)||has(img,n,&at)!=2){dropbad(d,path);return;}
        d->dirs++;}
    cur=F16(img,I_CURDIR);F16(img,I_CURDIR)=at;
    {WIN32_FIND_DATAA*fd=c_malloc(sizeof*fd);HANDLE h;char*end=path+slen(path);
     if(fd){scpy(end,"\\*");h=FindFirstFileA(path,fd);
        if(h!=INVALID_HANDLE_VALUE){do{const char*f=fd->cFileName;
                if(f[0]=='.'&&(!f[1]||(f[1]=='.'&&!f[2])))continue;
                if((end-path)+1+slen(f)>=MAX_PATH){dropbad(d,f);continue;}
                end[0]='\\';scpy(end+1,f);dropone(d,path,depth+1);
            }while(!d->stop&&FindNextFileA(h,fd));FindClose(h);}
        *end=0;c_free(fd);}}
    F16(img,I_CURDIR)=cur;}
/* ---- what is this file really?  The original goes by the extension alone ---- */
enum{K_ANY,K_ATR,K_XFD,K_BAD};
static int g_kind;
static char*putn(char*p,u32 n){char b[12];int i=0;do b[i++]='0'+n%10;while(n/=10);while(i)*p++=b[--i];*p=0;return p;}
static u32 rawdd(u32 n){return n==183936||n==184320||n==1440*256||n==1440*256-384||n==2880*256||n==2880*256-384;}
static int sniff(HWND w,const char*path){
    static const struct{u8 n,b[4];const char*t;}sig[]={
        {4,"PK\3\4","This is a zip file with another name. Unzip it and open the disk image inside."},
        {3,"\x1f\x8b\x08","This file is compressed (gzip). Unpack it and open the disk image inside."},
        {4,"7z\xbc\xaf","This is a 7-Zip file with another name. Unpack it and open the disk image inside."},
        {4,"Rar!","This is a RAR file with another name. Unpack it and open the disk image inside."},
        {4,"AT8X","This is an ATX image, a copy of a protected disk. AtrUtil cannot open those."},
        {4,"CART","This is a cartridge image, not a disk."}};
    u8 h[16];FILE_*f;u32 size,i,n;const char*e=0,*p,*t=0;char m[400],*q;int atr,xfd;
    WIN32_FIND_DATAA fd;HANDLE fh=FindFirstFileA(path,&fd);
    if(fh==INVALID_HANDLE_VALUE)return K_ANY;
    FindClose(fh);size=fd.nFileSizeHigh?0xffffffff:fd.nFileSizeLow;
    for(p=leaf(path);*p;p++)if(*p=='.')e=p;
    atr=e&&!lstrcmpiA(e,".atr");xfd=e&&!lstrcmpiA(e,".xfd");
    if(!atr&&!xfd)return K_ANY;
    if(!(f=c_fopen(path,"rb"))){t="This file cannot be read. Another program may be using it.";goto bad;}
    memset(h,0,16);n=c_fread(h,1,16,f);c_fclose(f);
    if(!size){t="This file is empty.";goto bad;}
    if(n==16&&w16(h)==0x296){u32 bp=w16(h+4),want=(w16(h+2)|h[6]<<16)*16;
        if((bp!=128&&bp!=256&&bp!=512)||!want){t="The header of this ATR is damaged.";goto bad;}
        if(size-16+1024<want){q=scpy(m,"This ATR is cut short. It should have ");q=putn(q,want+16);q=scpy(q," bytes and has ");q=putn(q,size);
            scpy(q,".\n\nIt will be opened, but files on it may be damaged.");MessageBoxA(w,m,"Open",MB_ICONEXCLAMATION);}
        return K_ATR;}
    for(i=0;i<sizeof sig/sizeof*sig;i++)if(!mcmp(h,sig[i].b,sig[i].n)){t=sig[i].t;goto bad;}
    if(size==92160||size==133120||rawdd(size))return K_XFD;
    if(xfd)return K_ANY;
    if(w16(h)==0xffff){t="This is an Atari program (XEX), not a disk. Open or create a disk, then insert the program there.";goto bad;}
    q=scpy(m,"This is not an ATR. The header is missing, and its size, ");q=putn(q,size);scpy(q," bytes, is not that of a disk without one.");t=m;
bad:MessageBoxA(w,t,"Open",MB_ICONEXCLAMATION);return K_BAD;}
__stdcall int hook_isext(void*s,const char*ext){
    if(g_kind==K_ATR)return ext[1]=='A';
    if(g_kind==K_XFD)return ext[1]=='X';
    return ((int(__stdcall*)(void*,const char*))0x4123a0)(s,ext);}
__cdecl void hook_openfmt(void*s,const char*f,int code){
    (void)f;(void)code;((void(__cdecl*)(void*,const char*,...))0x413e92)(s,"This disk image could not be read (Code %d)",g_openrc);}
THIS void hook_close(u8*dlg);
THIS void hook_openpath(u8*dlg,char*slot){                   /* slot is a CString that the original frees */
    const char*p,*e=0;int k=sniff(HW(dlg),slot),atr;
    for(p=leaf(slot);*p;p++)if(*p=='.')e=p;
    atr=e&&!lstrcmpiA(e,".atr");
    if(k==K_BAD)((void*(THIS*)(void*,const char*))0x413fb8)(&slot,"");
    g_kind=k;((void(THIS*)(void*,char*))0x40f7e2)(dlg,slot);g_kind=K_ANY;
    if(k==K_BAD&&LIST(dlg)){F32(dlg,0x15a8)=0;hook_close(dlg);}     /* the disk that was open before is closed by now */
    if(k==K_XFD&&atr&&F32(dlg+0x274,I_FILE))                 /* named .atr: Save makes it one */
        F32(dlg,0x260)=F16(dlg+0x274,I_BPS)==256?1:2;}
static void dropopen(u8*dlg,const char*path){                 /* same steps as the Open button */
    char*slot;
    if(F32(dlg,0x15a8)&&MessageBoxA(HW(dlg),"Changes have not been saved, Close current image anyways?","Close?",MB_ICONQUESTION|MB_OKCANCEL)!=IDOK)return;
    ((void*(THIS*)(void*,const char*))0x413fb8)(dlg+0x270,path);
    ((int(THIS*)(void*))0x4070c9)(dlg+0x274);
    SetFileAttributesA(*(char**)(dlg+0x26c),FILE_ATTRIBUTE_NORMAL);
    ((void*(THIS*)(void*,void*))0x413fd6)(&slot,dlg+0x270);   /* CString passed by value, freed by the callee */
    hook_openpath(dlg,slot);
    ((dlg_t)0x40e6cb)(dlg);}
static void dropped(u8*dlg,HDROP hd,int text){
    u8*img=dlg+0x274;u32 n=DragQueryFileA(hd,0xffffffff,0,0),i;char*path=c_malloc(MAX_PATH*2+8);Drop*d=xalloc(sizeof*d);
    HWND h=HW(dlg);char msg[700],*p;
    if(!path||!d||!n||!DragQueryFileA(hd,0,path,MAX_PATH))goto out;
    {u32 k=slen(g_vdir);char c=path[k];path[k]=0;              /* our own files dropped back on us */
     if(k&&slen(path)==k&&!lstrcmpiA(path,g_vdir))goto out;
     path[k]=c;}
    SetForegroundWindow(h);
    if(n==1&&isimage(path)){dropopen(dlg,path);goto out;}
    if(!F32(img,I_FILE)){MessageBoxA(h,"Open or create a disk image first, then drop the files on it","Insert",MB_ICONINFORMATION);goto out;}
    if(offer(dlg)&&F8(img,I_TYPE)!=T_SPARTA2)goto out;         /* 1.x: go on only if it was converted */
    {int t=F8(img,I_TYPE);if(!is_sparta(img)&&t!=T_DOS2&&t!=T_MYDOS){MessageBoxA(h,"Files cannot be inserted into this kind of disk","Insert",MB_ICONEXCLAMATION);goto out;}}
    d->dlg=dlg;d->img=img;d->h=h;d->text=text;
    SetCursor(LoadCursorA(0,(LPCSTR)IDC_WAIT));
    for(i=0;i<n&&!d->stop;i++)if(DragQueryFileA(hd,i,path,MAX_PATH))dropone(d,path,0);
    if(d->done||d->dirs)F32(dlg,0x15a8)=1;
    refresh(dlg);
    if(d->bad){
        p=scpy(msg,"Files inserted: ");p=unum(p,d->done);p=scpy(p,"\nNot inserted: ");p=unum(p,d->bad);p=scpy(p,"\nFirst one: ");p=scpy(p,d->first);
        scpy(p,d->nodir?"\n\nThis disk format has no directories, so folders cannot be inserted.":"\n\nThe disk or directory may be full, or the name is used by a directory.");
        MessageBoxA(h,msg,"Insert",MB_ICONEXCLAMATION);}
out:if(path)c_free(path);if(d)c_free(d);DragFinish(hd);}
/* OLE drop target.  The drop is only noted here and handled from the message
 * queue, so the program the files come from is not held up by our questions.
 * Always reports "copy": reporting a move would make Explorer delete the files. */
#define WM_DROPPED (WM_APP+0x164)
typedef struct { const IDropTargetVtbl*v; int ok; } DTgt;
static const IID iTgt={0x122,0,0,{0xc0,0,0,0,0,0,0,0x46}};
static HRESULT WINAPI dt_qi(IDropTarget*t,REFIID i,void**o){if(isid(i,&iUnk)||isid(i,&iTgt)){*o=t;return S_OK;}*o=0;return E_NOINTERFACE;}
static ULONG WINAPI dt_ref(IDropTarget*t){return 1;}
static HRESULT WINAPI dt_over(IDropTarget*t,DWORD k,POINTL p,DWORD*e){*e=((DTgt*)t)->ok?*e&DROPEFFECT_COPY:DROPEFFECT_NONE;return S_OK;}
static HRESULT WINAPI dt_enter(IDropTarget*t,IDataObject*d,DWORD k,POINTL p,DWORD*e){FORMATETC f=dfmt;
    ((DTgt*)t)->ok=!g_dragging&&IsWindowEnabled(HW(g_dlg))&&IDataObject_QueryGetData(d,&f)==S_OK;return dt_over(t,k,p,e);}
static HRESULT WINAPI dt_leave(IDropTarget*t){((DTgt*)t)->ok=0;return S_OK;}
static HRESULT WINAPI dt_drop(IDropTarget*t,IDataObject*d,DWORD k,POINTL p,DWORD*e){FORMATETC f=dfmt;STGMEDIUM m;
    int ok=((DTgt*)t)->ok&&IsWindowEnabled(HW(g_dlg));((DTgt*)t)->ok=0;
    if(ok&&(*e&DROPEFFECT_COPY)&&IDataObject_GetData(d,&f,&m)==S_OK){
        SIZE_T n=GlobalSize(m.hGlobal);HGLOBAL g=GlobalAlloc(GHND,n);
        if(g){void*a=GlobalLock(g),*b=GlobalLock(m.hGlobal);memcpy(a,b,n);GlobalUnlock(m.hGlobal);GlobalUnlock(g);
            if(!PostMessageA(HW(g_dlg),WM_DROPPED,(WPARAM)g,(k&MK_SHIFT)!=0)){GlobalFree(g);g=0;}}
        ReleaseStgMedium(&m);*e=g?DROPEFFECT_COPY:DROPEFFECT_NONE;return S_OK;}
    *e=DROPEFFECT_NONE;return S_OK;}
static const IDropTargetVtbl dtvt={dt_qi,dt_ref,dt_ref,dt_enter,dt_over,dt_leave,dt_drop};
static DTgt dtgt={&dtvt};
static WNDPROC g_oldproc;
static LRESULT CALLBACK mainproc(HWND h,UINT m,WPARAM w,LPARAM l){
    WNDPROC o=g_oldproc;
    if(m==WM_DROPPED||m==WM_DROPFILES){                       /* WM_DROPFILES: only if OLE is not available */
        if(IsWindowEnabled(h))dropped(g_dlg,(HDROP)w,m==WM_DROPPED?l!=0:GetAsyncKeyState(VK_SHIFT)<0);else DragFinish((HDROP)w);return 0;}
    if(m==WM_DESTROY)RevokeDragDrop(h);
    if(m==WM_NCDESTROY){SetWindowLongA(h,GWL_WNDPROC,(LONG)o);vclean();OleUninitialize();}
    return CallWindowProcA(o,h,m,w,l);}
/* Save dialog.  The original preselects its internal format number as the file type,
 * but the list has fewer lines for 128 byte disks, so an opened single density ATR
 * came up as "Standard XFD" and was saved without its ATR header.  Translate the
 * number to the right line, and let a typed .atr/.xfd/.dcm decide the format. */

/* ---- 360K and 720K ----
 * Create dialog: the 180K button's code, then the sector count of the new button */
static void bigsize(u8*dlg,u32 n){
    ((dlg_t)0x405fd2)(dlg);F32(dlg,0x12c)=n;
    ((int(THIS*)(void*,int))0x413e26)(dlg,0);((dlg_t)0x4065d3)(dlg);}
THIS void hook_360(u8*dlg){bigsize(dlg,1440);}
THIS void hook_720(u8*dlg){bigsize(dlg,2880);}
/* XFD files of these sizes, in the original's two layouts: every sector 256 bytes,
 * or the three boot sectors 128 bytes each */
static int g_xshort;
static int isbig2(u32 b,u32 n){return b==256&&(n==1440||n==2880);}
typedef int (__cdecl*conv_t)(const char*,const char*);
__cdecl int hook_xfdin(const char*in,const char*out){
    u8 s[256],h[16];FILE_*f,*o;u32 n,i,size,l;int r=0;
    WIN32_FIND_DATAA fd;HANDLE fh=FindFirstFileA(in,&fd);
    g_xshort=0;
    if(fh==INVALID_HANDLE_VALUE)return ((conv_t)0x40309a)(in,out);
    FindClose(fh);size=fd.nFileSizeHigh?0:fd.nFileSizeLow;
    n=size==1440*256||size==1440*256-384?1440:size==2880*256||size==2880*256-384?2880:0;
    if(!n)return ((conv_t)0x40309a)(in,out);
    g_xshort=size!=n*256;
    if(!(f=c_fopen(in,"rb")))return 1;
    if(!(o=c_fopen(out,"wb"))){c_fclose(f);return 2;}
    memset(h,0,16);p16(h,0x296);p16(h+2,n*16);p16(h+4,256);h[6]=n*16>>16;
    if(c_fwrite(h,1,16,o)!=16)r=5;
    for(i=1;i<=n&&!r;i++){l=i<4&&g_xshort?128:256;memset(s,0,256);
        if(c_fread(s,1,l,f)!=l)r=4;
        if(i<4)memset(s+128,0,128);
        if(!r&&c_fwrite(s,1,256,o)!=256)r=5;}
    c_fclose(f);if(c_fclose(o)&&!r)r=5;return r;}
static int xfdout(const char*in,const char*out,int shrt,conv_t old){
    u8 s[256];FILE_*f=c_fopen(in,"rb"),*o;u32 n,i,l;int r=0;
    if(!f)return 1;
    if(c_fread(s,1,16,f)!=16)n=0;else n=(w16(s+2)|s[6]<<16)/16;
    if(!isbig2(w16(s+4),n)){c_fclose(f);return old(in,out);}
    if(!(o=c_fopen(out,"wb"))){c_fclose(f);return 4;}
    for(i=1;i<=n&&!r;i++){l=i<4&&shrt?128:256;
        if(c_fread(s,1,256,f)!=256||c_fwrite(s,1,l,o)!=l)r=5;}
    c_fclose(f);if(c_fclose(o)&&!r)r=5;return r;}
__cdecl int hook_xfdout(const char*in,const char*out){return xfdout(in,out,0,(conv_t)0x4033c0);}
__cdecl int hook_xfdshort(const char*in,const char*out){return xfdout(in,out,1,(conv_t)0x4036d9);}
THIS int hook_savedlg(u8*fd){
    u8*img=g_dlg+0x274;DWORD*idx=(DWORD*)(fd+0x78);char*name=*(char**)(fd+0x7c);const char*e=0,*p;
    u32 b=F16(img,I_BPS),n=F16(img,I_SECS),k=F32(g_dlg,0x260);int r;
    int dd=b==256,old=(b==256&&n==720)||(b==128&&(n==720||n==1040));       /* sizes with XFD and DCM */
    int big=isbig2(b,n);u32 xfd=!old&&!big?0:dd?3:2,dcm=!old?0:dd?5:3;
    if(big){                                                 /* the original's list has only ATR here */
        *(const char**)(fd+0x6c)="Standard ATR(*.atr)\0*.atr\0NonStd ATR(256 bytes 1st 3 secs)(*.atr)\0*.atr\0Standard XFD(*.xfd)\0*.xfd\0NonStd XFD(128 bytes 1st 3 secs)(*.xfd)\0*.xfd\0";
        if(k==3&&g_xshort)k=4;}
    *idx=dd?(k==2?2:1):1;
    if((old||big)&&(k==3||k==4))*idx=dd?k:xfd;
    if(old&&k==5)*idx=dcm;
    r=((int(THIS*)(void*))0x413efe)(fd);
    if(r!=1)return r;
    for(p=leaf(name);*p;p++)if(*p=='.')e=p;
    if(e){
        if(!lstrcmpiA(e,".atr")&&*idx>(dd?2u:1u))*idx=1;
        if(xfd&&!lstrcmpiA(e,".xfd")&&!(*idx==xfd||(dd&&*idx==4)))*idx=xfd;
        if(dcm&&!lstrcmpiA(e,".dcm"))*idx=dcm;}
    return r;}
THIS int hook_init(u8*dlg){                                  /* CDialog::OnInitDialog of the main window */
    int r=((int(THIS*)(void*))0x40c173)(dlg);HWND h=HW(dlg);
    g_dlg=dlg;g_oldproc=(WNDPROC)SetWindowLongA(h,GWL_WNDPROC,(LONG)mainproc);
    OleInitialize(0);
    if(RegisterDragDrop(h,(IDropTarget*)&dtgt)!=S_OK)DragAcceptFiles(h,TRUE);
    g_oldlist=(WNDPROC)SetWindowLongA(LIST(dlg),GWL_WNDPROC,(LONG)listproc);return r;}
THIS void hook_close(u8*dlg){((dlg_t)0x40c86b)(dlg);buttons(dlg);viewbtn(dlg);}

THIS void hook_dblclk(void*dlg){enterdir(dlg,1);}
THIS void hook_view(void*dlg){if(!enterdir(dlg,0))((dlg_t)0x40dfab)(dlg);}

/* "Select All" must not pick up the ".." line */
THIS void hook_selchange(u8*dlg){
    HWND l=LIST(dlg);u8*img=dlg+0x274;char t[300];
    if(insub(img)&&SendMessageA(l,LB_GETSELCOUNT,0,0)>1&&SendMessageA(l,LB_GETSEL,0,0)>0
       &&SendMessageA(l,LB_GETTEXTLEN,0,0)<250){SendMessageA(l,LB_GETTEXT,0,(LPARAM)t);
        if(t[0]=='+'&&t[2]=='.'&&t[3]=='.')SendMessageA(l,LB_SETSEL,0,0);}
    ((dlg_t)0x40d808)(dlg);viewbtn(dlg);}

/* image name line above the list: add the current directory */
static char g_title[700];
THIS char*hook_title(char**cs){
    u8*img=(u8*)cs+4;char*p=*cs;Vol v;Dir d;u16 at;char nm[10][16];int n=0;
    buttons((u8*)cs-0x270);                                  /* runs on every list refresh */
    if(F32(img,I_FILE)&&dosok(img)&&slen(p)<400){
        wayfix(img);if(!g_way.n)return p;
        p=scpy(g_title,p);p=scpy(p,"  ");for(n=0;n<g_way.n;n++){*p++='>';p=scpy(p,g_way.nm[n]);}
        return g_title;}
    if(!F32(img,I_FILE)||!is_sparta(img)||slen(p)>400||vopen(&v,img)||(at=F16(img,I_CURDIR))==v.root)return p;
    while(at&&at!=v.root&&n<10){if(dload(&v,at,&d))break;efull(d.b+6,nm[n++]);at=w16(d.b+1);dfree(&d);}
    p=scpy(g_title,p);p=scpy(p,"  ");
    while(n){*p++='>';p=scpy(p,nm[--n]);}
    return g_title;}

/* Image Properties: more lines for SpartaDOS disks */
typedef int (THIS*add_t)(void*,const char*);
THIS int hook_props(void*lb,const char*line){
    add_t add=(add_t)0x4022d0;Vol v;char t[80],*p;u8*s=v.sb;int r=add(lb,line),i;
    if(!g_img||!is_sparta(g_img)||vopen(&v,g_img))return r;
    p=scpy(t,"File System Version: ");*p++='0'+(s[32]>>4);*p++='.';*p++='0'+(s[32]&15);*p=0;add(lb,t);
    p=scpy(t,"Volume Name: ");for(i=0;i<8;i++)*p++=okch(s[22+i]&127)?s[22+i]&127:' ';*p=0;add(lb,t);
    p=scpy(t,"Bit Map Sectors: ");unum(p,s[15]);add(lb,t);
    p=scpy(t,"Main Directory Map: Sector ");unum(p,v.root);add(lb,t);
    p=scpy(t,"Used Sectors: ");unum(p,v.total-w16(s+13));add(lb,t);
    p=scpy(t,"Free Sectors: ");unum(p,w16(s+13));add(lb,t);
    p=scpy(t,"Boot File: ");if(w16(s+40)){p=scpy(p,"Yes, map at sector ");unum(p,w16(s+40));}else scpy(p,"None");add(lb,t);
    return r;}

/* small register-level glue: the two dialogs keep the chosen format in their
 * own stack frame, so these read it through the caller's ebp */
__asm__(
".text\n.globl _stub_fmtdlg\n_stub_fmtdlg:\n"
"  movl -0x1350(%ebp),%eax\n  pushl 0xe0(%eax)\n"
"  pushl 12(%esp)\n  pushl 12(%esp)\n  call _fmt_choice\n  ret $8\n"
".globl _stub_clear\n_stub_clear:\n"
"  movl -0x1560(%ebp),%eax\n  pushl 0x12c(%eax)\n"
"  leal -0x1340(%ebp),%eax\n  pushl %eax\n  call _create_clear\n"
"  addl $8,%esp\n  orl %eax,-0x1348(%ebp)\n  ret\n"
".globl _stub_create\n_stub_create:\n"
"  movl -0x1560(%ebp),%eax\n  pushl 0x130(%eax)\n"
"  leal -0x1340(%ebp),%eax\n  pushl %eax\n  call _create_choice\n"
"  addl $8,%esp\n  movl %eax,-0x1350(%ebp)\n  ret\n"
/* the two "n File(s)" messages: correct the count argument, then go on to
 * the original CString::FormatMessage thunk */
".globl _stub_nlist\n_stub_nlist:\n  call _updir\n  subl %eax,12(%esp)\n  movl _fmtmsg,%eax\n  jmp *%eax\n"
".globl _stub_nextract\n_stub_nextract:\n  movl _g_extra,%eax\n  addl %eax,12(%esp)\n  movl _fmtmsg,%eax\n  jmp *%eax\n");
u32 fmtmsg SEC_ =1;                                   /* set by build.py */
int updir(void) SEC_;
int updir(void){return g_img&&insub(g_img);}         /* 1 when the list starts with ".." */

/* room that build.py fills in: import table, message map, dialog templates */
u8 bld_import[200]={1}; u8 bld_msgmap[24*36]={1}; const u8 bld_res[8192]={1}; u8 bld_msgmap2[24*12]={1};
const u8 bld_newdir[1024] __attribute__((aligned(4)))={1}; const u8 bld_title[2048] __attribute__((aligned(4)))={1};
int WINAPI DllMain(HINSTANCE h,DWORD r,LPVOID p){return 1;}
