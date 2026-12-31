/* Translation of the game's own texts (the PAL disc only has English), following the language of the F1 menu.
   en.txt only has the few messages that talk about the Wii (also used in Japanese). Every message of the game takes its text in f_8013809C; rt_text swaps it for the translated one, found by the hash of the original
   letters in idiomas/<code>.txt next to tvc.exe (dist/idiomas; hash TAB text, nothing of the original text is stored). The disc files are never touched.
   Accented letters are drawn over the 36 unused cells ('@') of the game's font when it is loaded, from its own plain letters. */
#include "ppc.h"
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int rt_lang(void);
static void sys_load(const char*key,const char*t);static void sys_font(int on);
/* cell of the font sheet <- accented letter, plain letter, mark: 1 acute 2 grave 3 circumflex 4 diaeresis 5 tilde 6 cedilla 7 upside down 8 sharp s */
static const struct{unsigned short u,base;unsigned char cell,mark;}AC[36]={
{0xE1,'a',2,1},{0xE9,'e',3,1},{0xED,'i',4,1},{0xF3,'o',5,1},{0xFA,'u',6,1},{0xF1,'n',7,5},{0xFC,'u',8,4},{0xBF,'?',9,7},{0xA1,'!',10,7},
{0xC1,'A',11,1},{0xC9,'E',12,1},{0xCD,'I',13,1},{0xD3,'O',14,1},{0xDA,'U',15,1},{0xD1,'N',16,5},{0xE0,'a',17,2},{0xE8,'e',18,2},{0xEC,'i',19,2},{0xF2,'o',20,2},
{0xF9,'u',21,2},{0xE2,'a',22,3},{0xEA,'e',23,3},{0xEE,'i',24,3},{0xF4,'o',32,3},{0xFB,'u',33,3},{0xEB,'e',34,4},{0xEF,'i',35,4},{0xE7,'c',36,6},{0xE4,'a',37,4},
{0xF6,'o',38,4},{0xDF,'B',39,8},{0xC4,'A',40,4},{0xD6,'O',41,4},{0xDC,'U',42,4},{0xC0,'A',43,2},{0xC8,'E',44,2}};
static int plain(unsigned c){
 static const unsigned short lo[26]={0x7a,0x7b,0x7c,0x7d,0x4f4,0x4f6,0x606,0x601,0x4f3,0x605,0x600,0x4ef,0x603,0x604,0x4ed,0x609,0x6e4,0x4f0,0x4ce,0x4ee,0x4f7,0x4f1,0x4f5,0x61d,0x4f2,0x607};
 if(c>='0'&&c<='9')return 0x56+c-'0';if(c>='A'&&c<='Z')return 0x60+c-'A';if(c>='a'&&c<='z')return lo[c-'a'];
 switch(c){case' ':return 0;case'?':return 0x39;case'!':return 0x3a;case',':return 0x35;case'.':return 0x36;case':':return 0x38;case'~':return 0x3f;case'(':return 0x42;case')':return 0x43;case'+':return 0x4c;case'-':return 0x4d;
  case'<':return 0x4e;case'>':return 0x4f;case'%':return 0x50;case'&':return 0x51;case'\'':case 0x2019:return 0x6e5;case';':return 0x6e6;case'#':return 0x6e7;case'/':return 30;case'=':return 0x5c2;case'"':return 0x2d;case 0xB7:return 0x37;
  case 0x2026:return 0x40;case 0x201C:return 0x389;case 0x201D:return 0x41;case 0xC7:return 0x62;case 0xCA:return 0x64;case 0x266A:return 0x383;case 0x2665:return 0x597;}
 return -1;}
static int code_of(unsigned c){for(int i=0;i<36;i++)if(AC[i].u==c)return AC[i].cell;return plain(c);}

/* ---- texts ---- */
typedef struct{uint64_t h;uint32_t at;unsigned short n;uint32_t src;}Ent;   /* at: guest address of its block; src: glyphs in pool */
#define GBASE 0x93600000u   /* top of MEM2: IOS's own memory on the console, free here */
#define GEND  0x93F00000u
static Ent*ent;static int nent;static unsigned short*pool;static int cur=-2;
static int by_h(const void*a,const void*b){uint64_t x=((const Ent*)a)->h,y=((const Ent*)b)->h;return x<y?-1:x>y;}
static uint64_t hash(uint32_t g,int n){uint64_t h=1469598103934665603ull;for(int i=0;i<2*n;i++){h^=ld8(g+i);h*=1099511628211ull;}return h;}
static void load(int lang){static const char*nm[]={"es","es","en","fr","it","de","en","ca","gl"};free(ent);free(pool);ent=0;pool=0;nent=0;sys_load(0,0);if(lang<0||lang>8||!nm[lang][0])return;
 char p[MAX_PATH+32];GetModuleFileNameA(0,p,MAX_PATH);char*s=strrchr(p,'\\');if(!s)return;sprintf(s+1,"idiomas\\%s.txt",nm[lang]);FILE*f=fopen(p,"rb");if(!f)return;
 fseek(f,0,SEEK_END);long L=ftell(f);fseek(f,0,SEEK_SET);char*b=malloc(L+1);L=(long)fread(b,1,L,f);b[L]=0;fclose(f);int lines=1;for(long i=0;i<L;i++)lines+=b[i]=='\n';
 ent=calloc(lines,sizeof*ent);pool=malloc(2*(L+8));uint32_t at=GBASE+256,q=0;
 for(char*l=b;l&&*l;){char*e=strchr(l,'\n');if(e)*e=0;char*t=strchr(l,'\t');if(t&&t-l==16&&*l=='S')sys_load(l,t+1);else if(t&&t-l==16){Ent*x=&ent[nent];x->h=strtoull(l,0,16);x->src=q;const unsigned char*u=(const unsigned char*)t+1;
   while(*u&&*u!='\r'){unsigned c=*u++;if(c=='{'){char*z;unsigned v=strtoul((const char*)u,&z,16);if(*z=='}'){pool[q++]=(unsigned short)v;u=(const unsigned char*)z+1;continue;}}
    if(c=='\\'&&*u=='n'){u++;pool[q++]=0x4100;continue;}
    if(c>=0xE0){c=(c&15)<<12|(u[0]&63)<<6|(u[1]&63);u+=2;}else if(c>=0xC0){c=(c&31)<<6|(*u++&63);}
    int g=code_of(c);pool[q++]=(unsigned short)(g<0?0:g);}
   x->n=(unsigned short)(q-x->src);x->at=at;at=(at+0x38+2*x->n+2+31)&~31u;if(at<GEND&&x->n)nent++;}
  l=e?e+1:0;}
 free(b);qsort(ent,nent,sizeof*ent,by_h);fprintf(stderr,"[text] %s: %d translated texts\n",nm[lang],nent);}
static void lang_check(void){extern int g_net;int lg=g_net?2:rt_lang();   /* online: English, the letters are drawn in game memory and both PCs must hold the same */
 if(lg!=cur){cur=lg;load(lg);sys_font(1);}}
uint32_t rt_text(uint32_t t){extern int g_net;if(g_net||t<0x80000000u||t>=0x94000000u)return t;   /* online: original texts, both PCs must run the same script timing */
 lang_check();
 int n=(ld8(t+0x28)|ld8(t+0x29)<<8)/2;if(!nent||n<1||n>2000||ld32(t+0x20)!=0x06110620u)return t;
 Ent k={hash(t+0x38,n)};Ent*x=bsearch(&k,ent,nent,sizeof*ent,by_h);static int lgm=-1;if(lgm<0)lgm=getenv("TVC_TXLOG")!=0;if(lgm)fprintf(stderr,"[tx] %016llx n=%d %s\n",(unsigned long long)k.h,n,x?"ok":"-");if(!x)return t;
 /* written again when needed: an online rollback can undo it */
 uint32_t a=x->at,by=2u*x->n;uint8_t h[0x38];for(int i=0;i<0x38;i++)h[i]=ld8(t+i);h[0x26]=(uint8_t)(0x38+by);h[0x27]=(uint8_t)((0x38+by)>>8);h[0x28]=(uint8_t)by;h[0x29]=(uint8_t)(by>>8);
 int same=!memcmp(MP(a),h,0x38);for(int i=0;same&&i<x->n;i++)same=ld8(a+0x38+2*i)==(pool[x->src+i]&255)&&ld8(a+0x39+2*i)==pool[x->src+i]>>8;
 if(!same){for(int i=0;i<0x38;i++)st8(a+i,h[i]);for(int i=0;i<x->n;i++){st8(a+0x38+2*i,pool[x->src+i]&255);st8(a+0x39+2*i,pool[x->src+i]>>8);}st16(a+0x38+by,0);}
 return a;}
/* ---- widths: an accented letter is as wide as its plain one (table of the font: 20 bytes a letter, kerning class at +4, width at +8) ---- */
void rt_glyph(uint32_t f,uint32_t i){if(i<2||i>44||(i>24&&i<32)||ld32(f+0x10)<0x620)return;uint32_t t=ld32(f+0x3c);if(ld32(t)!=ld32(t+20))return;
 for(int k=0;k<36;k++)if(AC[k].cell==i){uint32_t b=t+20u*(uint32_t)plain(AC[k].base),a=t+20u*i;if(ld32(a+8)!=ld32(b+8)||ld32(a+4)!=ld32(b+4)){st32(a+4,ld32(b+4));st32(a+8,ld32(b+8));st32(a+16,ld32(b+16));}return;}}
/* ---- letters: 504x504 4-bit sheets of 24x24 cells, values 0-7 = opacity in eighths, 8 and up opaque ---- */
static const uint32_t SO[5]={256,127328,254400,381472,635552};
static uint32_t px_at(uint32_t d,int g,int x,int y,int*hi){int X=g%441%21*24+x,Y=g%441/21*24+y,q=(Y%8)*8+X%8;*hi=!(q&1);return d+SO[g/441]+(Y/8)*63*32+(X/8)*32+q/2;}
static int cpx(uint32_t d,int g,int x,int y){int hi;if(g/441==3){int X=g%441%21*24+x,Y=g%441/21*24+y;return ld8(d+SO[3]+(Y/4)*63*32+(X/8)*32+(Y%4)*8+X%8)|0x100;}uint32_t a=px_at(d,g,x,y,&hi);int v=ld8(a);v=hi?v>>4:v&15;return v>8?8:v;}
static float seg(float x,float y,float ax,float ay,float bx,float by){float dx=bx-ax,dy=by-ay,t=((x-ax)*dx+(y-ay)*dy)/(dx*dx+dy*dy);t=t<0?0:t>1?1:t;dx=x-ax-t*dx;dy=y-ay-t*dy;return sqrtf(dx*dx+dy*dy);}
static void letter(uint32_t d,int k,const unsigned char*pa){float a[24][24],o[24][24];int g=plain(AC[k].base),m=AC[k].mark,top=24,bot=0,l=24,r=0;
 for(int y=0;y<24;y++)for(int x=0;x<24;x++){int v=cpx(d,g,x,y);a[y][x]=v&0x100?pa[v&255]/8.f:v/8.f;}
 if(AC[k].base=='i'){int y=0;while(y<24){int s=0;for(int x=0;x<24;x++)s|=a[y][x]>.3f;if(s)break;y++;}while(y<20){int s=0;for(int x=0;x<24;x++)s|=a[y][x]>.3f;if(!s)break;for(int x=0;x<24;x++)a[y][x]=0;y++;}}
 for(int y=0;y<24;y++)for(int x=0;x<24;x++)if(a[y][x]>.4f){if(y<top)top=y;if(y>=bot)bot=y+1;if(x<l)l=x;if(x>=r)r=x+1;}
 int up=AC[k].base>='A'&&AC[k].base<='Z'&&m!=8;float nt=up&&top<7?7.f:(float)top,sc=(bot-top)/(bot-nt);   /* capitals are made a little shorter to leave room */
 float cx=(l+r)/2.f,t=nt-1.6f;
 for(int y=0;y<24;y++)for(int x=0;x<24;x++){float v;
  if(m==7){int X=l+r-1-x,Y=top+bot-1-y;v=X>=0&&X<24&&Y>=0&&Y<24?a[Y][X]:0;}
  else if(up){float sy=bot-(bot-(y+.5f))*sc-.5f;int iy=(int)floorf(sy);float fy=sy-iy;v=(iy>=0&&iy<24?a[iy][x]*(1-fy):0)+(iy+1>=0&&iy+1<24?a[iy+1][x]*fy:0);}
  else v=a[y][x];
  float X=x+.5f,Y=y+.5f,q=99,w=1.05f;
  if(m==1)q=seg(X,Y,cx-.8f,t,cx+1.5f,t-2.8f);if(m==2)q=seg(X,Y,cx+.8f,t,cx-1.5f,t-2.8f);
  if(m==3){float p=seg(X,Y,cx-2.4f,t,cx,t-2.4f);q=seg(X,Y,cx,t-2.4f,cx+2.4f,t);if(p<q)q=p;}
  if(m==4){float p=seg(X,Y,cx-2.4f,t-1.2f,cx-2.3f,t-1.2f);q=seg(X,Y,cx+2.4f,t-1.2f,cx+2.3f,t-1.2f);if(p<q)q=p;w=1.35f;}
  if(m==5){float p=seg(X,Y,cx-3.4f,t-.4f,cx-1.3f,t-2.f),z=seg(X,Y,cx-1.3f,t-2.f,cx+1.3f,t-.6f);q=seg(X,Y,cx+1.3f,t-.6f,cx+3.4f,t-2.2f);if(p<q)q=p;if(z<q)q=z;w=.95f;}
  if(m==6){float p=seg(X,Y,cx+.2f,(float)bot,cx+1.4f,bot+1.7f);q=seg(X,Y,cx+1.4f,bot+1.7f,cx-1.2f,bot+2.6f);if(p<q)q=p;w=.8f;}
  float z=w+.5f-q;if(z>1)z=1;if(z>v)v=z;o[y][x]=v<0?0:v>1?1:v;}
 for(int y=0;y<24;y++)for(int x=0;x<24;x++){int hi;uint32_t p=px_at(d,AC[k].cell,x,y,&hi);int v=(int)(o[y][x]*8+.5f),b=ld8(p);st8(p,(uint8_t)(hi?(b&15)|v<<4:(b&0xF0)|v));}}
void rt_unpacked(uint32_t name,uint32_t d){char n[40];int i=0;if(name<0x80000000u||name>=0x94000000u)return;for(;i<39;i++)if(!(n[i]=(char)ld8(name+i)))break;n[i]=0;
 if(strncmp(n,"font/000",8)||strcmp(n+9,".brtex")||ld32(d)!=0x62726573u||ld32(d+8)!=762752u)return;
 /* sheet 4 has 8-bit indices into its own palette; only 'n' comes from it and these are the entries it uses */
 static unsigned char pa[256];memset(pa,8,sizeof pa);pa[1]=0;pa[5]=1;pa[12]=2;pa[19]=3;pa[27]=5;pa[28]=6;pa[39]=7;
 for(i=0;i<36;i++)letter(d,i,pa);fprintf(stderr,"[text] accents added to %s\n",n);}
/* ---- plain system letters (options, pause, training, PRESS START): one line = one call of f_801A211C, r3 text, cursor and scale beside.
   tools/trad/sistema.py makes the S lines; the 16x16 8-bit sheet is inside the program, accents go over Japanese and unused signs ---- */
#define SY_CUR 0x8048C778u
#define SY_FONT 0x80357060u
static struct{uint64_t h;char t[60];}sy[160];static int nsy;static unsigned short sac[9];static int nsac;static const char SCELL[]="$defhi&\"#";
static int sys_ac(unsigned u){for(int i=0;i<nsac;i++)if(sac[i]==u)return SCELL[i];if(nsac<9){sac[nsac]=(unsigned short)u;return SCELL[nsac++];}return '?';}
static void sys_load(const char*key,const char*t){if(!key){nsy=nsac=0;return;}if(nsy>=160)return;char k[16];memcpy(k,key+1,15);k[15]=0;sy[nsy].h=strtoull(k,0,16);int n=0;
 for(const unsigned char*u=(const unsigned char*)t;*u&&*u!='\r'&&n<59;){unsigned c=*u++;if(c>=0xC0&&*u)c=(c&31)<<6|(*u++&63);sy[nsy].t[n++]=(char)(c>126?sys_ac(c):(int)c);}sy[nsy].t[n]=0;if(n)nsy++;}
static uint32_t sys_px(int c,int x,int y){int g=c<0x41?c-0x20:c-0x21;x+=g%16*16;y+=g/16*16;return SY_FONT+(uint32_t)((y/4*32+x/8)*32+y%4*8+x%8);}
static void sys_font(int on){static uint8_t old[9][256];static int have;(void)on;if(!have){have=1;for(int i=0;i<9;i++)for(int k=0;k<256;k++)old[i][k]=(uint8_t)ld8(sys_px(SCELL[i],k%16,k/16));}
 for(int i=0;i<9;i++){int b=0,m=0;if(i<nsac)for(int k=0;k<36;k++)if(AC[k].u==sac[i]){b=AC[k].base;m=AC[k].mark;}
  if(i<nsac&&!b){static const struct{unsigned short u;char b,m;}X[]={{0xC8,'E',2},{0xCC,'I',2},{0xD2,'O',2},{0xD9,'U',2},{0xCA,'E',3},{0xD4,'O',3},{0xCE,'I',3},{0xC2,'A',3},{0xDB,'U',3},{0xC7,'C',6}};for(int k=0;k<10;k++)if(X[k].u==sac[i]){b=X[k].b;m=X[k].m;}}
  if(!b){for(int k=0;k<256;k++)st8(sys_px(SCELL[i],k%16,k/16),old[i][k]);continue;}
  float a[16][16],o;int top=16,bot=0,l=16,r=0;for(int y=0;y<16;y++)for(int x=0;x<16;x++){a[y][x]=(ld8(sys_px(b,x,y))>>4)/15.f;if(a[y][x]>.4f){if(y<top)top=y;if(y>=bot)bot=y+1;if(x<l)l=x;if(x>=r)r=x+1;}}
  float nt=m<6?4.f:(float)top,nb=m==6?bot-2.f:(float)bot,sc=(bot-top)/(nb-nt),cx=(l+r)/2.f;
  for(int y=0;y<16;y++)for(int x=0;x<16;x++){float X=x+.5f,Y=y+.5f,q=99,w=.75f;
   if(m==7){int xx=l+r-1-x,yy=top+bot-1-y;o=xx>=0&&xx<16&&yy>=0&&yy<16?a[yy][xx]:0;}
   else{float s=bot-(nb-Y)*sc-.5f;int k=(int)floorf(s);float f=s-k;o=(k>=0&&k<16?a[k][x]*(1-f):0)+(k+1>=0&&k+1<16?a[k+1][x]*f:0);}
   if(m==1)q=seg(X,Y,cx-.8f,2.5f,cx+1.8f,0.6f);if(m==2)q=seg(X,Y,cx+.8f,2.5f,cx-1.8f,0.6f);
   if(m==3)q=fminf(seg(X,Y,cx-2.6f,2.5f,cx,0.6f),seg(X,Y,cx,0.6f,cx+2.6f,2.5f));
   if(m==4){q=fminf(seg(X,Y,cx-2.8f,1.6f,cx-2.2f,1.6f),seg(X,Y,cx+2.2f,1.6f,cx+2.8f,1.6f));w=1.1f;}
   if(m==5)q=fminf(fminf(seg(X,Y,cx-3.6f,2.3f,cx-1.6f,0.8f),seg(X,Y,cx-1.6f,0.8f,cx+1.4f,2.1f)),seg(X,Y,cx+1.4f,2.1f,cx+3.6f,0.6f));
   if(m==6)q=fminf(seg(X,Y,cx+.2f,13.2f,cx+1.4f,14.4f),seg(X,Y,cx+1.4f,14.4f,cx-1.2f,15.f));
   float z=w+.5f-q;if(z>1)z=1;if(z>o)o=z;o=o<0?0:o>1?1:o;st8(sys_px(SCELL[i],x,y),(uint8_t)((int)(o*15+.5f)<<4|15));}}}
void f_801A211C_body(Ctx*);
void rt_sys(Ctx*c){extern int g_net;uint32_t p=c->r[3];lang_check();char b[128],d[16];int n=0,nd=0;for(;n<127;n++)if(!(b[n]=(char)ld8(p+n)))break;b[n]=0;
 if(getenv("TVC_SYLOG")){static uint64_t seen[4096];int x=(int16_t)ld16(SY_CUR+8),y=(int16_t)ld16(SY_CUR+10);uint64_t h=(1469598103934665603ull^(uint64_t)x)*31+(uint64_t)y;for(int k=0;b[k];k++)h=(h^(uint8_t)b[k])*1099511628211ull;if(seen[h%4096]!=h){seen[h%4096]=h;fprintf(stderr,"[sy] %d %d %d %d s=%.2f |%s|\n",x,y,(int16_t)ld16(SY_CUR+4),(int16_t)ld16(SY_CUR+6),c->f[1].ps0,b);}}
 int a=0,e=n;while(a<e&&b[a]==' ')a++;while(e>a&&(b[e-1]==' '||b[e-1]=='\n'))e--;
 if(!nsy||g_net||e<=a){f_801A211C_body(c);return;}
 uint64_t h=1469598103934665603ull;for(int i=a;i<e;i++){int k=(uint8_t)b[i];if(k>='0'&&k<='9'){if(nd<15)d[nd++]=(char)k;k='0';}h=(h^(uint64_t)k)*1099511628211ull;}h&=(1ull<<60)-1;
 const char*t=0;for(int i=0;i<nsy&&!t;i++)if(sy[i].h==h)t=sy[i].t;if(!t){f_801A211C_body(c);return;}
 int al=b[e-1]==':'||(a&&e==n)?1:!a&&e<n?-1:0;if(*t=='<'||*t=='>'||*t=='=')al=*t=='<'?-1:*t=='>',t++;
 int m=(int)strlen(t),k=0;for(int i=0;i<=m;i++)st8(GBASE+i,(uint8_t)(t[i]=='0'&&k<nd?d[k++]:t[i]));
 /* the line keeps its left edge, its right edge or its centre */
 float cells=(float)(al<0?a:al>0?e-m:(a+e-m)/2.f);uint32_t ox=ld16(SY_CUR+8),ocx=ld16(SY_CUR+4);
 if((int16_t)ox!=-1)st16(SY_CUR+8,(uint32_t)((int16_t)ox+(int)floorf(cells*16*(float)c->f[1].ps0+.5f))&0xffff);else st16(SY_CUR+4,(uint32_t)((int16_t)ocx+(int)floorf(cells+.5f))&0xffff);
 c->r[3]=GBASE;f_801A211C_body(c);st16(SY_CUR+8,ox);st16(SY_CUR+4,ocx);}
