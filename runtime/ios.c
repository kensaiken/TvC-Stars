#include <windows.h>
/* IOS HLE at the IPC request level. Disc = virtual partition built from extracted DATA/{sys,files}. */
#include "ppc.h"
#include <stdio.h>
#include <stdlib.h>
static char g_root[1024];
extern const char*g_nand;
/* ---------- virtual disc ---------- */
typedef struct{uint64_t off;uint32_t size;char path[512];uint8_t*mem;}VFile;   /* mem: served from memory (patched copies) */
static VFile*vf;static int nvf;
static void vf_add(uint64_t off,uint32_t size,const char*p){vf=realloc(vf,(nvf+1)*sizeof(VFile));vf[nvf].off=off;vf[nvf].size=size;vf[nvf].mem=0;snprintf(vf[nvf].path,512,"%s",p);nvf++;}
static uint8_t*rd(const char*p,long*n){FILE*f=fopen(p,"rb");if(!f)return 0;fseek(f,0,SEEK_END);*n=ftell(f);fseek(f,0,SEEK_SET);uint8_t*b=malloc(*n);fread(b,1,*n,f);fclose(f);return b;}
static uint32_t be32(const uint8_t*p){return (uint32_t)p[0]<<24|p[1]<<16|p[2]<<8|p[3];}
static void fst_walk(const uint8_t*f,const char*st,uint32_t*i,uint32_t end,const char*dir){
 while(*i<end){const uint8_t*e=f+*i*12;const char*nm=st+(be32(e)&0xFFFFFF);char p[512];snprintf(p,512,"%s/%s",dir,nm);
  if(e[0]){uint32_t nx=be32(e+8);(*i)++;fst_walk(f,st,i,nx,p);}else{vf_add((uint64_t)be32(e+4)<<2,be32(e+8),p);(*i)++;}}}
/* Japanese soundtrack (bso=1 in tvc.ini): bso_jp\ next to the exe holds the Japanese disc's snd/stream/bgm.srt and
   s_bgm_NN.ssd. Stage k (1-13, the stages both versions share) plays stage_k.ssd here and s_bgm_k.ssd in the Japanese
   game (same stage->BGM function, tables 0x80353150 / JP 0x802DAB48). Both are DSP-ADPCM stereo 44.1 kHz; the decoder
   parameters live in bgm.srt's DSP section (EU entry = file index - 18, JP entry = file index). So: point the FST entries
   of stage_k.ssd at new virtual disc ranges served from the Japanese files (with their own size) and copy the Japanese
   DSP entries into the European bgm.srt, served from memory. Applies at boot. */
static void wb32(uint8_t*p,uint32_t v){p[0]=v>>24;p[1]=v>>16;p[2]=v>>8;p[3]=v;}
static int vf_find(const char*tail){size_t t=strlen(tail);for(int i=0;i<nvf;i++){size_t l=strlen(vf[i].path);if(l>=t&&!_stricmp(vf[i].path+l-t,tail))return i;}return -1;}
int g_bso_on;
static void bso_apply(void){extern int cfg_bso,g_net;if(!cfg_bso)return;
 if(g_net){fprintf(stderr,"[bso] online: European soundtrack (the file table must be the same on both sides)\n");return;}
 char ex[MAX_PATH],p[MAX_PATH+64];GetModuleFileNameA(0,ex,MAX_PATH);{char*s=strrchr(ex,'\\');if(s)s[1]=0;}
 long jn=0,en=0;snprintf(p,sizeof p,"%sbso_jp/bgm.srt",ex);uint8_t*js=rd(p,&jn);
 int si=vf_find("snd/stream/us/bgm.srt"),fi=vf_find("sys/fst.bin");
 if(!js||si<0||fi<0){fprintf(stderr,"[bso] Japanese soundtrack not installed (bso_jp/bgm.srt): European soundtrack\n");free(js);return;}
 uint8_t*es=rd(vf[si].path,&en);if(!es){free(js);return;}
 uint32_t fa=ld32(0x80000038u),fsz=ld32(0x8000003Cu);uint8_t*F=MP(fa);uint32_t cnt=be32(F+8);const char*st=(const char*)F+cnt*12;
 uint32_t eo=be32(es+12),jo=be32(js+12),een=be32(es+eo+4),jen=be32(js+jo+4);uint64_t nxt=0x180000000ull;int n=0;
 for(int k=1;k<=13;k++){char nm[32];snprintf(nm,32,"stage_%02d.ssd",k);snprintf(p,sizeof p,"%sbso_jp/s_bgm_%02d.ssd",ex,k);
  FILE*f=fopen(p,"rb");if(!f)continue;_fseeki64(f,0,SEEK_END);uint32_t sz=(uint32_t)_ftelli64(f);fclose(f);
  uint32_t ei=29+k;if(ei>=een||(uint32_t)k>=jen)continue;uint32_t eoff=be32(es+eo+0x10+ei*4),joff=be32(js+jo+0x10+k*4);
  if(!eoff||!joff||eo+eoff+144>(uint32_t)en||jo+joff+144>(uint32_t)jn)continue;
  uint32_t i;for(i=1;i<cnt;i++){const uint8_t*e=F+i*12;if(!e[0]&&!_stricmp(st+(be32(e)&0xFFFFFF),nm))break;}if(i>=cnt)continue;
  wb32(F+i*12+4,(uint32_t)(nxt>>2));wb32(F+i*12+8,sz);vf_add(nxt,sz,p);nxt+=((uint64_t)sz+0x7FFF)&~0x7FFFull;
  memcpy(es+eo+eoff,js+jo+joff,144);n++;}
 free(js);if(!n){free(es);fprintf(stderr,"[bso] no Japanese tracks found in bso_jp/\n");return;}
 vf[si].mem=es;{uint8_t*fc=malloc(fsz);memcpy(fc,F,fsz);vf[fi].mem=fc;}g_bso_on=1;
 fprintf(stderr,"[bso] Japanese soundtrack: %d stage tracks\n",n);}
/* mods/<disc path> (e.g. mods/fpack/chr/ts2/0000.fpk) replaces that disc file, any size: the FST entry is pointed past the disc */
static void mods_walk(uint8_t*F,const char*st,uint32_t*i,uint32_t end,char*path,size_t pl,const char*mdir,uint64_t*nxt,int*n){
 while(*i<end){uint8_t*e=F+*i*12;const char*nm=st+(be32(e)&0xFFFFFF);size_t l=strlen(nm);if(pl+l+2>=MAX_PATH){(*i)++;continue;}
  memcpy(path+pl,nm,l);path[pl+l]=0;
  if(e[0]){path[pl+l]='/';path[pl+l+1]=0;uint32_t nx=be32(e+8);(*i)++;mods_walk(F,st,i,nx,path,pl+l+1,mdir,nxt,n);continue;}
  char mp[MAX_PATH*2];snprintf(mp,sizeof mp,"%s%s",mdir,path);FILE*f=fopen(mp,"rb");
  if(f){_fseeki64(f,0,SEEK_END);uint32_t sz=(uint32_t)_ftelli64(f);fclose(f);wb32(e+4,(uint32_t)(*nxt>>2));wb32(e+8,sz);vf_add(*nxt,sz,mp);
   *nxt+=((uint64_t)sz+0x7FFF)&~0x7FFFull;(*n)++;fprintf(stderr,"[mods] %s (%u bytes)\n",path,sz);}
  (*i)++;}}
/* mods/chr_alias.txt: lines "from to [name]" make character id <from> take id <to>'s case in the
   per-character model code (face/mesh setup, id checks), and use <name> (max 3 letters) as its
   internal name when face/eye/mouth animation and material names are built ("%s_mouth", "f_%s_eye1").
   e.g. "1 9 hak" for a Hakushon mod in Ken's slot. File paths keep the slot's own name. */
int g_newchar9;   /* a mod fills id 9 (JP Hakushon's id, EU unused 'ts2'): show it on the select ring */
int rt_ring_skip9(void){return g_newchar9?-100:8;}
static uint8_t g_chr_alias[64];static char g_chr_aname[64][4];
static void alog(const char*k,unsigned id){extern uint32_t g_frames;static uint32_t seen[256];static int ns;if(!getenv("TVC_ALOG"))return;{extern Ctx*g_curc;uint32_t key=(g_curc?g_curc->lr:0)^id<<28;for(int i=0;i<ns;i++)if(seen[i]==key)return;if(ns<256)seen[ns++]=key;}{extern Ctx*g_curc;fprintf(stderr,"[alog] %s id=%u fn=%08X lr=%08X f=%u\n",k,id,g_lastfn,g_curc?g_curc->lr:0,g_frames);}}
/* character comes from a mod (also when it keeps its own id, alias 9 -> 9) */
int rt_chr_modded(unsigned id){return id<64&&g_chr_alias[id]!=0;}
unsigned rt_chr_alias(unsigned id){alog("alias",id);return (id<64&&g_chr_alias[id])?g_chr_alias[id]:id;}
#define CHR_NAME_TBL 0x80369510u   /* EU table of char name pointers, indexed by id */
unsigned rt_chr_namep(unsigned id,unsigned p){alog("name",id);
 if(id>=64||!g_chr_alias[id]||!g_chr_aname[id][0])return p;
 uint32_t q=ld32(CHR_NAME_TBL+4u*31);   /* name buffer: string of id 31 'tst' (unused test char); slot names stay intact for file paths */
 memcpy(MP(q),g_chr_aname[id],4);
 return q;}
static void chr_alias_load(const char*md){char p[MAX_PATH+32];snprintf(p,sizeof p,"%schr_alias.txt",md);FILE*f=fopen(p,"r");if(!f)return;
 char ln[128];while(fgets(ln,sizeof ln,f)){unsigned a,b;char nm[8]="";int n=sscanf(ln,"%u %u %3s",&a,&b,nm);
  if(n>=2&&a<64&&b<64&&b){g_chr_alias[a]=(uint8_t)b;if(n==3)memcpy(g_chr_aname[a],nm,4);fprintf(stderr,"[mods] chr alias %u -> %u %s\n",a,b,nm);if(a==9)g_newchar9=1;}}
 fclose(f);
 {extern int cfg_unlock_all;void rt_unlock_all(int);if(g_newchar9)rt_unlock_all(cfg_unlock_all);}
 if(g_newchar9&&getenv("TVC_RING9FIRST")){   /* tests: id 9 moved to Tatsunoko ring slot 0 (Ken's), or slot 1 if =2 */
  uint32_t L0=0x8036EB78u,L1=0x8036EBF0u;int P=atoi(getenv("TVC_RING9FIRST"))==2?1:0;for(int i=0;i<15;i++)if(ld32(L1+4*i)==9){st32(L1+4*i,ld32(L1+4*P));st32(L1+4*P,9);st32(L0+4*i,ld32(L0+4*P));st32(L0+4*P,8);break;}}}
/* New files (not on the disc) in mods/: add them to the in-memory FST, inside a directory that already exists.
   A node goes in at the end of its directory; later node indices (dir 'next', 'parent', root count) shift by one. */
#define FST_LIMIT 0x817FE000u   /* bi2.bin follows the FST */
static int fst_child(const uint8_t*F,const char*st,uint32_t dir,const char*nm,size_t l){
 uint32_t end=be32(F+dir*12+8),i=dir+1;
 while(i<end){const uint8_t*e=F+i*12;const char*q=st+(be32(e)&0xFFFFFF);if(strlen(q)==l&&!_strnicmp(q,nm,l))return (int)i;i=e[0]?be32(e+8):i+1;}
 return -1;}
static int mods_add_file(const char*rel,const char*full,uint64_t*nxt){
 uint32_t fa=ld32(0x80000038u),fsz=ld32(0x8000003Cu);uint8_t*F=MP(fa);uint32_t cnt=be32(F+8);char*st=(char*)F+cnt*12;
 uint32_t dir=0;const char*p=rel;
 for(;;){const char*sl=strchr(p,'/');if(!sl)break;int c=fst_child(F,st,dir,p,(size_t)(sl-p));if(c<0||!F[c*12])return 0;dir=(uint32_t)c;p=sl+1;}
 if(fst_child(F,st,dir,p,strlen(p))>=0)return 0;   /* already on the disc: mods_walk replaced it */
 size_t nl=strlen(p)+1;uint32_t stsz=fsz-cnt*12;if(fa+fsz+12+nl>FST_LIMIT){fprintf(stderr,"[mods] no FST room for %s\n",rel);return 0;}
 FILE*f=fopen(full,"rb");if(!f)return 0;_fseeki64(f,0,SEEK_END);uint32_t sz=(uint32_t)_ftelli64(f);fclose(f);
 uint32_t pos=be32(F+dir*12+8);
 memmove(F+cnt*12+12,F+cnt*12,stsz);st+=12;memcpy(st+stsz,p,nl);   /* string table moves up, new name at its end */
 memmove(F+(pos+1)*12,F+pos*12,(cnt-pos)*12);cnt++;
 for(uint32_t i=0;i<cnt;i++){uint8_t*e=F+i*12;if(i==pos||!e[0])continue;
  if(i&&be32(e+4)>=pos)wb32(e+4,be32(e+4)+1);if(be32(e+8)>=pos)wb32(e+8,be32(e+8)+1);}
 uint8_t*e=F+pos*12;wb32(e,stsz);wb32(e+4,(uint32_t)(*nxt>>2));wb32(e+8,sz);
 vf_add(*nxt,sz,full);*nxt+=((uint64_t)sz+0x7FFF)&~0x7FFFull;
 st32(0x8000003Cu,fsz+12+(uint32_t)nl);fprintf(stderr,"[mods] new %s (%u bytes)\n",rel,sz);return 1;}
static void mods_scan(const char*md,char*rel,size_t rl,uint64_t*nxt,int*n){
 char q[MAX_PATH*2];snprintf(q,sizeof q,"%s%s*",md,rel);WIN32_FIND_DATAA d;HANDLE h=FindFirstFileA(q,&d);if(h==INVALID_HANDLE_VALUE)return;
 do{if(d.cFileName[0]=='.')continue;size_t l=strlen(d.cFileName);if(rl+l+2>=MAX_PATH)continue;memcpy(rel+rl,d.cFileName,l+1);
  if(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY){rel[rl+l]='/';rel[rl+l+1]=0;mods_scan(md,rel,rl+l+1,nxt,n);}
  else if(rl){char full[MAX_PATH*2];snprintf(full,sizeof full,"%s%s",md,rel);*n+=mods_add_file(rel,full,nxt);}
  rel[rl]=0;}while(FindNextFileA(h,&d));
 FindClose(h);}
static int mods_dir(char*md,size_t n){char ex[MAX_PATH];GetModuleFileNameA(0,ex,MAX_PATH);{char*s=strrchr(ex,'\\');if(s)s[1]=0;}
 snprintf(md,n,"%smods/",ex);{const char*em=getenv("TVC_MODS");if(em)snprintf(md,n,"%s/",em);}DWORD at=GetFileAttributesA(md);return at!=INVALID_FILE_ATTRIBUTES&&(at&FILE_ATTRIBUTE_DIRECTORY);}
int g_nomods;   /* online: the other player does not have the same mods */
static void mods_apply(void){char md[MAX_PATH+8];if(g_nomods){fprintf(stderr,"[mods] off: the other player does not have the same files\n");return;}
 if(!mods_dir(md,sizeof md))return;
 chr_alias_load(md);
 int fi=vf_find("sys/fst.bin");if(fi<0)return;
 uint32_t fa=ld32(0x80000038u),fsz=ld32(0x8000003Cu);uint8_t*F=MP(fa);uint32_t cnt=be32(F+8),i=1;const char*st=(const char*)F+cnt*12;
 char path[MAX_PATH];path[0]=0;uint64_t nxt=0x200000000ull;int n=0;mods_walk(F,st,&i,cnt,path,0,md,&nxt,&n);
 {char rel[MAX_PATH];rel[0]=0;mods_scan(md,rel,0,&nxt,&n);fsz=ld32(0x8000003Cu);}
 if(n){free(vf[fi].mem);uint8_t*fc=malloc(fsz);memcpy(fc,F,fsz);vf[fi].mem=fc;fprintf(stderr,"[mods] %d files replaced\n",n);}}
const char*rt_files_dir(void){static char d[1100];snprintf(d,sizeof d,"%s/files",g_root);return d;}
void ios_init(const char*root){snprintf(g_root,sizeof g_root,"%s",root);char p[1024],fd[1024];long n;
 snprintf(p,1024,"%s/sys/boot.bin",root);uint8_t*b=rd(p,&n);vf_add(0,0x440,p);
 uint32_t dol=be32(b+0x420),fst=be32(b+0x424)<<2,fsz=be32(b+0x428)<<2;free(b);
 snprintf(p,1024,"%s/sys/bi2.bin",root);vf_add(0x440,0x2000,p);
 snprintf(p,1024,"%s/sys/apploader.img",root);rd(p,&n);vf_add(0x2440,(uint32_t)n,p);
 snprintf(p,1024,"%s/sys/main.dol",root);rd(p,&n);vf_add((uint64_t)dol<<2,(uint32_t)n,p);
 snprintf(p,1024,"%s/sys/fst.bin",root);uint8_t*f=rd(p,&n);vf_add(fst,fsz,p);
 uint32_t cnt=be32(f+8),i=1;snprintf(fd,1024,"%s/files",root);fst_walk(f,(const char*)f+cnt*12,&i,cnt,fd);free(f);
 fprintf(stderr,"[ios] virtual disc: %d files\n",nvf);bso_apply();mods_apply();
 {const char*dirs[]={"/title/00010000/53544b50/data","/title/00000001/00000002/data","/tmp","/shared2/sys"};
  for(int i=0;i<4;i++){char hp[1024];snprintf(hp,1024,"%s/../%s%s",root,g_nand,dirs[i]);for(char*q=hp+3;;q++){if(*q=='/'||*q=='\\'||!*q){char c=*q;*q=0;CreateDirectoryA(hp,0);*q=c;if(!c)break;}}}}
 {void cfg_write_sysconf(const char*);char sp[1024];snprintf(sp,1024,"%s/../%s/shared2/sys/SYSCONF",root,g_nand);cfg_write_sysconf(sp);}}
static FILE*cf;static int cfi=-1;
uint64_t g_di_tb;uint64_t rt_tb(void);static void disc_read_(uint64_t off,uint32_t len,uint32_t dst);static void disc_read(uint64_t off,uint32_t len,uint32_t dst){uint64_t t0=rt_tb();disc_read_(off,len,dst);g_di_tb+=rt_tb()-t0;}static void disc_read_(uint64_t off,uint32_t len,uint32_t dst){memset(MP(dst),0,len);
 for(int i=0;i<nvf;i++){uint64_t a=vf[i].off,b=a+vf[i].size;if(b<=off||a>=off+len)continue;
  uint64_t s=off>a?off:a,e=(off+len)<b?(off+len):b;if(vf[i].mem){void st_touch(uint32_t,uint32_t);st_touch(dst+(uint32_t)(s-off),(uint32_t)(e-s));memcpy(MP(dst+(uint32_t)(s-off)),vf[i].mem+(s-a),(size_t)(e-s));continue;}if(cfi!=i){{static int dl=-1;if(dl<0)dl=getenv("TVC_DILOG")!=0;if(dl)fprintf(stderr,"[di] file %s\n",vf[i].path);}if(cf)fclose(cf);cf=fopen(vf[i].path,"rb");cfi=i;if(getenv("TVC_FILES"))fprintf(stderr,"[file] %s\n",vf[i].path+strlen(vf[i].path)-40>vf[i].path?vf[i].path+strlen(vf[i].path)-40:vf[i].path);}
  {void vid_read(const char*,uint64_t);vid_read(vf[i].path,s-a);}if(!cf){fprintf(stderr,"[di] missing %s\n",vf[i].path);continue;}_fseeki64(cf,(int64_t)(s-a),SEEK_SET);{void st_touch(uint32_t,uint32_t);st_touch(dst+(uint32_t)(s-off),(uint32_t)(e-s));}fread(MP(dst+(uint32_t)(s-off)),1,(size_t)(e-s),cf);}}
/* ---------- devices ---------- */
enum{D_NONE,D_ES,D_FS,D_STM_IMM,D_STM_EV,D_DI,D_FILE,D_OTHER};
typedef struct{int type;char name[64];FILE*f;}Fd;static Fd fds[32];
static int open_fd(int t,const char*n){for(int i=0;i<32;i++)if(!fds[i].type){fds[i].type=t;snprintf(fds[i].name,64,"%s",n);return i;}return -22;}
#define V(p) ((p)|0x80000000u)
static int dev_open(const char*path,uint32_t mode){
 static const struct{const char*n;int t;}k[]={{"/dev/es",D_ES},{"/dev/fs",D_FS},{"/dev/stm/immediate",D_STM_IMM},{"/dev/stm/eventhook",D_STM_EV},{"/dev/di",D_DI}};
 for(unsigned i=0;i<sizeof k/sizeof k[0];i++)if(!strcmp(path,k[i].n))return open_fd(k[i].t,path);
 if(!strncmp(path,"/dev/",5)){fprintf(stderr,"[ios] open unknown device %s -> -6\n",path);return -6;}
 char hp[1024];snprintf(hp,1024,"%s/../%s%s",g_root,g_nand,path);FILE*f=fopen(hp,(mode&2)?"r+b":"rb");
 if(!f){fprintf(stderr,"[ios] nand open %s (mode %u) -> ENOENT\n",path,mode);return -106;}
 int fd=open_fd(D_FILE,path);if(fd>=0)fds[fd].f=f;return fd;}
static int di_ioctl(uint32_t req,uint32_t cmd,uint32_t in,uint32_t inl,uint32_t out,uint32_t outl){(void)inl;(void)outl;if(getenv("TVC_DILOG"))fprintf(stderr,"[di] %02X in=%08X out=%08X len=%X off=%X\n",cmd,in,out,in?ld32(V(in)+4):0,in?ld32(V(in)+8):0);
 switch(cmd){
 case 0x70:disc_read(0,0x20,V(out));return 1;                                   /* ReadDiskID */
 case 0x71:disc_read((uint64_t)ld32(V(in)+8)<<2,ld32(V(in)+4),V(out));return 1;   /* Read */
 case 0x8D:disc_read((uint64_t)ld32(V(in)+8)<<2,ld32(V(in)+4),V(out));return 1;   /* UnencryptedRead */
 case 0x88:if(out)st32(V(out),0);return 1;                                       /* GetCoverStatus */
 case 0x7A:if(out)st32(V(out),0);return 1;                                       /* GetCoverRegister */
 case 0x86:case 0x8A:case 0x12:case 0xE3:case 0x95:return 1;
 case 0xE0:if(out)st32(V(out),0);return 1;                                       /* RequestError */
 }
 fprintf(stderr,"[di] ioctl %02X in=%08X/%X out=%08X/%X\n",cmd,in,inl,out,outl);(void)req;return 1;}
static int es_ioctlv(uint32_t cmd,uint32_t nin,uint32_t nio,uint32_t vec){(void)nin;
 uint32_t o=nio?V(ld32(vec+8*nin)):0;
 switch(cmd){
 case 0x20:if(o){st32(o,0x00010000);st32(o+4,0x53544B50);}return 0;             /* GetTitleID */
 case 0x1D:if(o)strcpy((char*)MP(o),"/title/00010000/53544b50/data");return 0;  /* GetDataDir */
 }
 fprintf(stderr,"[es] ioctlv %02X in=%u io=%u\n",cmd,nin,nio);return 0;}
#include <windows.h>
static void hpath(char*o,const char*p){snprintf(o,1024,"%s/../%s%s",g_root,g_nand,p);}
static int fs_ioctl(uint32_t cmd,uint32_t in,uint32_t out){char hp[1024];
 switch(cmd){
 case 0x02:if(out){static const uint32_t st[7]={0x4000,0x5DEC,0x1DD4,0x10,0x2F0,0x146B,0x394};for(int i=0;i<7;i++)st32(V(out)+4*i,st[i]);}return 0;                                    /* GetStats */
 case 0x03:case 0x09:{const char*p=(const char*)MP(V(in)+6);hpath(hp,p);fprintf(stderr,"[fs] create %s\n",p);
  if(GetFileAttributesA(hp)!=INVALID_FILE_ATTRIBUTES)return -105;
  if(cmd==0x03)return CreateDirectoryA(hp,0)?0:-106;FILE*f=fopen(hp,"wb");if(!f)return -106;fclose(f);return 0;}
 case 0x05:return 0;                                                                       /* SetAttr */
 case 0x06:{const char*p=(const char*)MP(V(in));hpath(hp,p);DWORD a=GetFileAttributesA(hp);if(a==INVALID_FILE_ATTRIBUTES)return -106;
  if(out){uint8_t*o=MP(V(out));memset(o,0,0x4C);o[2]=0x10;o[3]=0x00;memcpy(o+6,p,strlen(p)<63?strlen(p):63);o[0x46]=3;o[0x47]=3;o[0x48]=1;}return 0;}
 case 0x07:{hpath(hp,(const char*)MP(V(in)));fprintf(stderr,"[fs] delete %s\n",(const char*)MP(V(in)));if(RemoveDirectoryA(hp)||DeleteFileA(hp))return 0;return -106;}
 case 0x08:{char h2[1024];hpath(hp,(const char*)MP(V(in)));hpath(h2,(const char*)MP(V(in)+64));DeleteFileA(h2);return MoveFileA(hp,h2)?0:-106;}
 }
 fprintf(stderr,"[fs] ioctl %X\n",cmd);return 0;}
static int fs_ioctlv(uint32_t cmd,uint32_t nin,uint32_t nio,uint32_t vec){char hp[1024];
 uint32_t v0=V(ld32(vec));
 if(cmd==0x04){hpath(hp,(const char*)MP(v0));
  {DWORD a=GetFileAttributesA(hp);if(a!=INVALID_FILE_ATTRIBUTES&&!(a&FILE_ATTRIBUTE_DIRECTORY))return -101;}   /* a file: "invalid", not "missing": NANDGetType tells files from folders by it (with -106 the game never saw its own save and asked to create it) */
  strcat(hp,"/*");WIN32_FIND_DATAA fd;HANDLE h=FindFirstFileA(hp,&fd);uint32_t n=0,max=nin>1?ld32(V(ld32(vec+8))):0;
  uint32_t names=nin>1?V(ld32(vec+8*nin)):0,cnt=V(ld32(vec+8*(nin+nio-1)));char*o=names?(char*)MP(names):0;
  if(h==INVALID_HANDLE_VALUE)return -106;
  do{if(!strcmp(fd.cFileName,".")||!strcmp(fd.cFileName,".."))continue;if(o&&n<max){size_t l=strlen(fd.cFileName);memcpy(o,fd.cFileName,l+1);o+=l+1;}n++;}while(FindNextFileA(h,&fd));
  FindClose(h);st32(cnt,o?(n<max?n:max):n);return 0;}
 if(getenv("TVC_FSLOG"))fprintf(stderr,"[fs] ioctlv %X\n",cmd);
 if(cmd==0x0C){if(nio>=2){st32(V(ld32(vec+8*nin)),16);st32(V(ld32(vec+8*nin+8)),4);}return 0;}
 fprintf(stderr,"[fs] ioctlv %X\n",cmd);return 0;}
int ios_request(uint32_t r){
 uint32_t cmd=ld32(r),fd=ld32(r+8),a0=ld32(r+12),a1=ld32(r+16),a2=ld32(r+20),a3=ld32(r+24),a4=ld32(r+28);int res=0;
 Fd*F=(fd<32)?&fds[fd]:0;
 switch(cmd){
 case 1:res=dev_open((const char*)MP(V(a0)),a1);fprintf(stderr,"[ios] open %s -> %d\n",(const char*)MP(V(a0)),res);{extern volatile int g_save_seen;if(strstr((const char*)MP(V(a0)),"backup.bin"))g_save_seen=1;}break;
 case 2:if(F){if(F->f)fclose(F->f);memset(F,0,sizeof*F);}break;
 case 3:if(F&&F->f){void st_touch(uint32_t,uint32_t);st_touch(V(a0),a1);res=(int)fread(MP(V(a0)),1,a1,F->f);}else res=-4;break;
 case 4:if(F&&F->f)res=(int)fwrite(MP(V(a0)),1,a1,F->f);else res=-4;break;
 case 5:if(F&&F->f){fseek(F->f,(int32_t)a0,a1);res=(int)ftell(F->f);}else res=-4;break;
 case 6:
  if(F&&F->type==D_DI){di_ioctl(r,a0,a1,a2,a3,a4);res=1;break;}
  if(F&&F->type==D_FS){res=fs_ioctl(a0,a1,a3);if(res||getenv("TVC_FSLOG"))fprintf(stderr,"[fs] %X -> %d\n",a0,res);break;}
  if(F&&F->type==D_STM_EV)return 0; /* event hook: reply only on power/reset events */
  fprintf(stderr,"[ios] ioctl %s %X in=%X/%X out=%X/%X\n",F?F->name:"?",a0,a1,a2,a3,a4);break;
 case 7:
  if(F&&F->type==D_ES){res=es_ioctlv(a0,a1,a2,V(a3));break;}
  if(F&&F->type==D_DI&&a0==0x8B){res=1;break;}
  if(F&&F->type==D_FS){res=fs_ioctlv(a0,a1,a2,V(a3));break;}                                   /* OpenPartition */
  fprintf(stderr,"[ios] ioctlv %s %X in=%u io=%u\n",F?F->name:"?",a0,a1,a2);break;
 default:fprintf(stderr,"[ios] cmd %u\n",cmd);res=-4;
 }
 st32(r+4,(uint32_t)res);st32(r+8,cmd);st32(r,8);return 1;}
/* save-flag getters (gen f_80060CE4 = set 0 at state+684, f_80060DDC = set 1 at state+716; see tools/postpatch.py):
   flags listed here read as set without touching the save. TVC_FLAGA / TVC_FLAGB = "25-29,100" (tests) */
static uint8_t g_flagforce[2][512/8];static int g_flaginit;
static void flag_parse(int set,const char*e){while(e&&*e){int a=atoi(e),b=a;while(*e>='0'&&*e<='9')e++;if(*e=='-'){e++;b=atoi(e);while(*e>='0'&&*e<='9')e++;}
 for(int i=a;i<=b&&i<512;i++)if(i>=0)g_flagforce[set][i>>3]|=1u<<(i&7);if(*e)e++;}}
void rt_flag_force(int set,const char*list){flag_parse(set,list);}
void rt_unlock_all(int on){memset(g_flagforce,0,sizeof g_flagforce);flag_parse(0,getenv("TVC_FLAGA"));flag_parse(1,getenv("TVC_FLAGB"));g_flaginit=1;
 /* A: 0-29 = character available (id-1; 25-29 = Tekkaman Blade, Joe, Yatterman-2, Zero, Frank), 31-85 = gallery (chars, stages, movies, illustrations), 86-141 = shop, 142-172 = ending illustrations (id-1); B: other unlocks */
 if(on){flag_parse(0,"0-7,9-29,31-172");flag_parse(1,"0-127");}
 {extern int g_newchar9;if(g_newchar9)flag_parse(0,"8,42,150");   /* the EU shop does not sell him: his gallery pages are always open */}}
unsigned rt_flag_get(unsigned set,unsigned n,unsigned v){if(!g_flaginit){extern int cfg_unlock_all;rt_unlock_all(cfg_unlock_all);}
 {static int lg=-1;static uint8_t seen[2][64];if(lg<0)lg=getenv("TVC_FLAGLOG")?atoi(getenv("TVC_FLAGLOG"))+1:0;{extern uint32_t g_frames;static int rs;if(lg&&!rs&&g_frames>=(uint32_t)(lg-1)){rs=1;memset(seen,0,sizeof seen);}}if(lg&&set<2&&n<512&&!(seen[set][n>>3]>>(n&7)&1)){extern uint32_t g_frames;seen[set][n>>3]|=1u<<(n&7);fprintf(stderr,"[flag] f=%u set%u %u =%u\n",g_frames,set,n,v);}}
 if(set<2&&n<512&&(g_flagforce[set][n>>3]>>(n&7)&1))return 1;return v;}
