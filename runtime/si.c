#include <math.h>
void rt_wake(void);
/* Serial Interface: GC controllers: port 0 = XInput pad 0 + keyboard, port 1 = XInput pad 1 + numpad (cfg p2). */
#include "ppc.h"
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <stdlib.h>
extern volatile int g_irq;
volatile uint32_t g_gframe;static uint32_t out[4],inh[4],inl[4],poll_,csr,sr,buf[32];
typedef struct{WORD b;BYTE lt,rt;SHORT lx,ly,rx,ry;}XG;typedef struct{DWORD pkt;XG g;}XS;
static DWORD(WINAPI*xget)(DWORD,XS*);
extern int cfg_p2;static int connected(int ch){return ch==0||(ch==1&&cfg_p2);}
/* radial dead zone (XInput's recommended 7849): worn or off-centre sticks (DualSense through adapters...) otherwise walk slowly on their own */
static void dz(SHORT*x,SHORT*y){float fx=*x,fy=*y,m=sqrtf(fx*fx+fy*fy);const float d=7849.f;if(m<=d){*x=*y=0;return;}float k=(m-d)/(32767.f-d)/m*32767.f;if(m>32767.f)k=32767.f/m;fx*=k;fy*=k;*x=(SHORT)(fx>32767?32767:fx<-32767?-32767:fx);*y=(SHORT)(fy>32767?32767:fy<-32767?-32767:fy);}
static uint8_t s8(int v){v=128+v/256;return (uint8_t)(v<0?0:v>255?255:v);}
/* bindings: GC bit index 0..12 (left,right,down,up,z,r,l,-,a,b,x,y,start) -> key VK / XInput button mask */
static const char*gcn[13]={"left","right","down","up","z","r","l","","a","b","x","y","start"};
static int kb[2][13]={{VK_LEFT,VK_RIGHT,VK_DOWN,VK_UP,'Q','E','W',0,'A','S','D','F',VK_RETURN},
 {VK_NUMPAD4,VK_NUMPAD6,VK_NUMPAD5,VK_NUMPAD8,VK_DECIMAL,VK_NUMPAD9,VK_NUMPAD7,0,VK_NUMPAD1,VK_NUMPAD2,VK_NUMPAD3,VK_NUMPAD0,VK_ADD}};
#define XLT 0x10000
#define XRT 0x20000
/* default pad layout = Wii Classic/Pro style by position: left=GC Y, top=GC X, right=GC A, bottom=GC B; RB/RT=R, LT=L, LB=Z */
static int pb[2][13]={{4,8,2,1,0x100,0x200|XRT,XLT,0,0x2000,0x1000,0x8000,0x4000,0x10},{4,8,2,1,0x100,0x200|XRT,XLT,0,0x2000,0x1000,0x8000,0x4000,0x10}};
static int padix[2]={0,1};
/* DirectInput/generic pads via winmm: pN.joy = index (-1 off), pN.joy.<button> = B1..B32 / POVUP POVDOWN POVLEFT POVRIGHT. Default layout = PS4 pad (1 Square 2 Cross 3 Circle 4 Triangle 5 L1 6 R1 7 L2 8 R2 10 Options) */
static int joyix[2]={-1,-1};
static uint64_t jb[2][13];static int jbinit;
static void jb_def(void){if(jbinit)return;jbinit=1;for(int p=0;p<2;p++){uint64_t P=1ull<<32;jb[p][0]=P*4;jb[p][1]=P*8;jb[p][2]=P*2;jb[p][3]=P*1;jb[p][4]=1u<<4;jb[p][5]=(1u<<5)|(1u<<7);jb[p][6]=1u<<6;
 jb[p][8]=1u<<2;jb[p][9]=1u<<1;jb[p][10]=1u<<3;jb[p][11]=1u<<0;jb[p][12]=1u<<9;}}
static int64_t joyname(const char*v){if((v[0]=='B'||v[0]=='b')&&v[1]>='0'&&v[1]<='9'){int n=atoi(v+1);if(n>=1&&n<=32)return (int64_t)(1u<<(n-1));}
 if(v[0]&&(v[1]=='-'||v[1]=='+')&&!v[2]){const char*a=strchr("XYZRUV",v[0]&~32);if(a&&*a)return 1ll<<(36+2*(int)(a-"XYZRUV")+(v[1]=='+'));}
 if(!_stricmp(v,"POVUP"))return 1ll<<32;if(!_stricmp(v,"POVDOWN"))return 2ll<<32;if(!_stricmp(v,"POVLEFT"))return 4ll<<32;if(!_stricmp(v,"POVRIGHT"))return 8ll<<32;if(!_stricmp(v,"NONE"))return 0;return -1;}
/* ---------- any other controller: F1 > Juego > "Configurar mando" asks for every button and stores it as pN.map.<button>.
   State bits: 0-31 buttons, 32-35 POV, 36-47 axes X Y Z R U V (- then +). pN.map = vendor:product:winmm index */
static const char*jbit_ax="XYZRUV";static int mapon[2],mapid[2],mapix[2],mapstick[2]={1,1};static uint64_t jm[2][13];
#ifdef TVC_TESTJOY   /* tests only: device 3 is read from fakejoy.txt "buttons pov x y" (hex) */
static int fake_rd(JOYINFOEX*j){unsigned b,p,x,y;FILE*f=fopen("fakejoy.txt","r");if(!f)return 1;int n=fscanf(f,"%x %x %x %x",&b,&p,&x,&y);fclose(f);if(n!=4)return 1;j->dwButtons=b;j->dwPOV=p;j->dwXpos=x;j->dwYpos=y;j->dwZpos=0;j->dwRpos=j->dwUpos=j->dwVpos=32767;return 0;}
static MMRESULT joy_pos(UINT i,JOYINFOEX*j){return i==3?(MMRESULT)fake_rd(j):JOYERR_UNPLUGGED;}
static int joy_id(UINT i){JOYINFOEX j;return i==3&&!fake_rd(&j)?0x0079<<16|0x0006:-1;}
#else
static MMRESULT joy_pos(UINT i,JOYINFOEX*j){return joyGetPosEx(i,j);}
static int joy_id(UINT i){JOYCAPSA c;JOYINFO ji;if(joyGetDevCapsA(i,&c,sizeof c)||joyGetPos(i,&ji))return -1;return (int)(((uint32_t)c.wMid<<16|c.wPid)&0x7FFFFFFF);}
#endif
static int joy_bits(int i,uint64_t*st,JOYINFOEX*j){memset(j,0,sizeof*j);j->dwSize=sizeof*j;j->dwFlags=JOY_RETURNALL;if(joy_pos((UINT)i,j)!=JOYERR_NOERROR)return 0;
 uint64_t v=j->dwButtons;if(j->dwPOV!=0xFFFF){unsigned a=j->dwPOV;if(a>=31500||a<=4500)v|=1ull<<32;if(a>=13500&&a<=22500)v|=2ull<<32;if(a>=22500&&a<=31500)v|=4ull<<32;if(a>=4500&&a<=13500)v|=8ull<<32;}
 DWORD ax[6]={j->dwXpos,j->dwYpos,j->dwZpos,j->dwRpos,j->dwUpos,j->dwVpos};for(int k=0;k<6;k++){if(ax[k]<14000)v|=1ull<<(36+2*k);if(ax[k]>51500)v|=2ull<<(36+2*k);}*st=v;return 1;}
static void jbit_name(uint64_t b,char*o){static const char*pv[4]={"POVUP","POVDOWN","POVLEFT","POVRIGHT"};int n=0;if(!b){strcpy(o,"NONE");return;}while(!((b>>n)&1))n++;
 if(n<32)sprintf(o,"B%d",n+1);else if(n<36)strcpy(o,pv[n-32]);else sprintf(o,"%c%c",jbit_ax[(n-36)/2],(n&1)?'+':'-');}
static int keyname(const char*v){static const struct{const char*n;int vk;}t[]={{"UP",VK_UP},{"DOWN",VK_DOWN},{"LEFT",VK_LEFT},{"RIGHT",VK_RIGHT},{"ENTER",VK_RETURN},{"SPACE",VK_SPACE},
 {"TAB",VK_TAB},{"SHIFT",VK_SHIFT},{"LSHIFT",VK_LSHIFT},{"RSHIFT",VK_RSHIFT},{"CTRL",VK_CONTROL},{"LCTRL",VK_LCONTROL},{"RCTRL",VK_RCONTROL},{"ALT",VK_MENU},{"BACKSPACE",VK_BACK},
 {"NUMADD",VK_ADD},{"NUMSUB",VK_SUBTRACT},{"NUMMUL",VK_MULTIPLY},{"NUMDIV",VK_DIVIDE},{"NUMDEC",VK_DECIMAL},{"NONE",0},{0,0}};
 for(int i=0;t[i].n;i++)if(!_stricmp(v,t[i].n))return t[i].vk;
 if(!_strnicmp(v,"NUM",3)&&v[3]>='0'&&v[3]<='9'&&!v[4])return VK_NUMPAD0+v[3]-'0';
 if((v[0]=='F'||v[0]=='f')&&v[1]>='1'&&v[1]<='9'){int n=atoi(v+1);if(n>=1&&n<=12)return VK_F1+n-1;}
 if(!v[1]&&((v[0]>='A'&&v[0]<='Z')||(v[0]>='0'&&v[0]<='9')))return v[0];if(!v[1]&&v[0]>='a'&&v[0]<='z')return v[0]-32;
 if(v[0]=='0'&&(v[1]=='x'||v[1]=='X'))return (int)strtol(v,0,16);return -1;}
static int padname(const char*v){static const struct{const char*n;int m;}t[]={{"A",0x1000},{"B",0x2000},{"X",0x4000},{"Y",0x8000},{"LB",0x100},{"RB",0x200},{"LT",XLT},{"RT",XRT},
 {"START",0x10},{"BACK",0x20},{"LS",0x40},{"RS",0x80},{"UP",1},{"DOWN",2},{"LEFT",4},{"RIGHT",8},{"NONE",0},{0,0}};for(int i=0;t[i].n;i++)if(!_stricmp(v,t[i].n))return t[i].m;return -1;}
/* called by config loader for keys like p1.key.a / p2.pad.start / p1.pad */
int si_cfg(const char*k,const char*v){if((k[0]!='p'&&k[0]!='P')||(k[1]!='1'&&k[1]!='2')||k[2]!='.')return 0;int p=k[1]-'1';const char*r=k+3;
 if(!_stricmp(r,"pad")){padix[p]=atoi(v);return 1;}if(!_stricmp(r,"joy")){joyix[p]=atoi(v);return 1;}jb_def();
 if(!_strnicmp(r,"joy.",4)){r+=4;for(int i=0;i<13;i++)if(gcn[i][0]&&!_stricmp(r,gcn[i])){int64_t x=joyname(v);if(x<0)fprintf(stderr,"[cfg] bad value %s=%s\n",k,v);else jb[p][i]=(uint64_t)x;return 1;}return 0;}
 if(!_stricmp(r,"map")){unsigned a,b,c;if(sscanf(v,"%x:%x:%u",&a,&b,&c)==3){mapon[p]=1;mapid[p]=(int)((a<<16|b)&0x7FFFFFFF);mapix[p]=(int)c;}else mapon[p]=0;return 1;}
 if(!_stricmp(r,"map.stick")){mapstick[p]=atoi(v);return 1;}
 if(!_strnicmp(r,"map.",4)){r+=4;for(int i=0;i<13;i++)if(gcn[i][0]&&!_stricmp(r,gcn[i])){int64_t x=joyname(v);if(x<0)fprintf(stderr,"[cfg] bad value %s=%s\n",k,v);else jm[p][i]=(uint64_t)x;return 1;}return 0;}
 int isk=!_strnicmp(r,"key.",4),isp=!_strnicmp(r,"pad.",4);if(!isk&&!isp)return 0;r+=4;
 for(int i=0;i<13;i++)if(gcn[i][0]&&!_stricmp(r,gcn[i])){int x=isk?keyname(v):padname(v);if(x<0){fprintf(stderr,"[cfg] bad value %s=%s\n",k,v);return 1;}if(isk)kb[p][i]=x;else pb[p][i]=x;return 1;}
 return 0;}
/* PlayStation / Nintendo pads without XInput (no Steam/DS4Windows): player N uses the N-th such pad found through winmm */
static volatile int ajx[2]={-1,-1},ajv[2],ajm[2]={-1,-1};   /* ajm: winmm index of the pad set up with the F1 assistant, -1 not connected */
/* winmm enumeration can stall every input read for ~80 ms with some pads: scan only after the HID device list changes */
static uint64_t hid_hash(void){UINT n=0;if(GetRawInputDeviceList(0,&n,sizeof(RAWINPUTDEVICELIST))||!n)return 1;n+=8;RAWINPUTDEVICELIST*l=malloc(n*sizeof*l);if(!l)return 1;uint64_t h=1;
 UINT r=GetRawInputDeviceList(l,&n,sizeof*l);if(r!=(UINT)-1)for(UINT i=0;i<r;i++)if(l[i].dwType==RIM_TYPEHID)h+=((uint64_t)(uintptr_t)l[i].hDevice+1)*0x9E3779B97F4A7C15ull;free(l);return h;}
static DWORD WINAPI joy_scan(LPVOID p){uint64_t hl=0;int again=0;(void)p;SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_LOWEST);for(;;){uint64_t hh=hid_hash();if(hh!=hl){hl=hh;again=2;}else if(again>0)again--;else{Sleep(2000);continue;}int n=0,x[2]={-1,-1},v[2]={0,0};UINT nd=joyGetNumDevs();
 {int id[16],u=-1;if(mapon[0]||mapon[1]){for(int i=0;i<16;i++)id[i]=joy_id((UINT)i);for(int k=0;k<2;k++){int f=-1;if(mapon[k]){int w=mapix[k];if(w>=0&&w<16&&id[w]==mapid[k]&&w!=u)f=w;for(int i=0;i<16&&f<0;i++)if(id[i]==mapid[k]&&i!=u)f=i;}
   if(f!=ajm[k])fprintf(stderr,"[pad] P%d configured pad: %d\n",k+1,f);ajm[k]=f;if(f>=0)u=f;}}}
 for(UINT i=0;i<nd&&i<16&&n<2;i++){JOYCAPSA c;JOYINFO ji;if(joyGetDevCapsA(i,&c,sizeof c)||joyGetPos(i,&ji))continue;if((c.wMid!=0x054C&&c.wMid!=0x057E)||(int)i==ajm[0]||(int)i==ajm[1])continue;x[n]=(int)i;v[n]=c.wMid;n++;}
 for(int k=0;k<2;k++){ajv[k]=v[k];ajx[k]=x[k];}Sleep(2000);}}
static int auto_joy(int ch){static int st;if(!st){st=1;CreateThread(0,0,joy_scan,0,0,0);}return ajx[ch];}
static const uint64_t*joy_map(int ch,int mj,uint64_t*nb){if(mj>=0)return jm[ch];if(joyix[ch]>=0||ajv[ch]!=0x057E)return jb[ch];
 memcpy(nb,jb[ch],13*sizeof*nb);nb[8]=1u<<1;nb[9]=1u<<0;nb[10]=1u<<3;nb[11]=1u<<2;return nb;}
/* pads that are not XInput (PlayStation, Switch, set up with the assistant or by hand in tvc.ini) as XInput button bits, for the F1 menu and the online
   screen. Same choice of pads as pad_state. Button 9 (Share, -, Select) opens the menu unless it was given another use. */
unsigned si_menu_bits(int xinput,int*seen){static const unsigned short xb[13]={4,8,2,1,0x100,0x200,0,0,0x2000,0x1000,0x8000,0x4000,0x10};unsigned r=0;jb_def();
 for(int p=0;p<2;p++){int mj=-1,d;if(mapon[p]){auto_joy(p);mj=ajm[p];}d=mj>=0?mj:joyix[p];if(d<0&&!xinput)d=auto_joy(p);if(d<0)continue;
  JOYINFOEX j;uint64_t st,nb[13],used=0;if(!joy_bits(d,&st,&j))continue;*seen=1;const uint64_t*mb=joy_map(p,mj,nb);
  for(int i=0;i<13;i++){used|=mb[i];if(mb[i]&&(st&mb[i]))r|=xb[i];}
  if(st&~used&(1u<<8))r|=0x20;
  if(mj<0||mapstick[p]){if(j.dwYpos<12768)r|=1;if(j.dwYpos>52768)r|=2;if(j.dwXpos<12768)r|=4;if(j.dwXpos>52768)r|=8;}}
 return r;}
static void pad_state(int ch,uint32_t*h,uint32_t*l){XS s;memset(&s,0,sizeof s);int px=ch<2?padix[ch]:-1;int xok=0,mj=-1;if(ch<2&&mapon[ch]){auto_joy(ch);mj=ajm[ch];if(mj>=0)px=-1;}   /* a pad set up by hand is not read twice */
 /* XInput: a missing pad costs ~0.2 ms per query, so retry disconnected slots once a second */
 {static int miss[4];if(xget&&px>=0&&px<4){if(miss[px]>0)miss[px]--;else{if(xget((DWORD)px,&s)==0)xok=1;else{memset(&s,0,sizeof s);miss[px]=60;}}}}
 XG g=s.g;uint32_t k=0;dz(&g.lx,&g.ly);dz(&g.rx,&g.ry);
 if(ch<2){uint32_t xb=g.b|(g.lt>30?XLT:0)|(g.rt>30?XRT:0);for(int i=0;i<13;i++)if(pb[ch][i]&&(xb&(uint32_t)pb[ch][i]))k|=1u<<i;
  int r_focused(void);if(r_focused())for(int i=0;i<13;i++)if(kb[ch][i]&&(GetAsyncKeyState(kb[ch][i])&0x8000))k|=1u<<i;
  jb_def();int jx_=mj>=0?mj:joyix[ch];if(jx_<0&&!xok)jx_=auto_joy(ch);if(jx_>=0){JOYINFOEX j;uint64_t st;if(joy_bits(jx_,&st,&j)){
   {uint64_t nb[13];const uint64_t*mb=joy_map(ch,mj,nb);for(int i=0;i<13;i++)if(mb[i]&&(st&mb[i]))k|=1u<<i;}
   if(mj<0||mapstick[ch]){int jx=(int)j.dwXpos-32768,jy=32767-(int)j.dwYpos;{SHORT ax=(SHORT)(jx>32767?32767:jx<-32767?-32767:jx),ay=(SHORT)(jy>32767?32767:jy<-32767?-32767:jy);dz(&ax,&ay);if(ax||ay){g.lx=ax;g.ly=ay;}}}}}
  if(k&1)g.lx=-32000;if(k&2)g.lx=32000;if(k&8)g.ly=32000;if(k&4)g.ly=-32000;
  if((k&0x40)&&g.lt<200)g.lt=255;if((k&0x20)&&g.rt<200)g.rt=255;}
 if(ch==0){static int sl=-1;static uint32_t ls=~0u;if(sl<0)sl=getenv("TVC_SCENELOG")!=0;  /* tests: scene id at 0x80478598 */
  uint32_t sc=ld32(0x80478594u)*100+ld32(0x80478598u);if(sl&&sc!=ls){extern uint32_t g_frames;fprintf(stderr,"[scene] f=%u %u\n",g_frames,sc);ls=sc;}
  }
 {static int np=-1;if(np<0)np=getenv("TVC_NOPADS")!=0;if(np){memset(&g,0,sizeof g);k=0;}}  /* tests: ignore real pads and keyboard */
 {
 {static int fc;const char*ap=getenv("TVC_AUTOPRESS");{static int aps=-2;extern uint32_t g_frames;if(aps==-2){const char*e=getenv("TVC_APSTOP");aps=e?atoi(e):-1;}if(aps>=0&&(int)g_frames>=aps)ap=0;}if(ap&&ch==0){fc++;if((fc/20)%4==0)k|=(ap[0]!='2'&&(fc/80)%8==7)?0x1000:0x0100;}}
 {static const char*ips[2];static int lefts[2],curs[2],inits[2],phs[2];if(ch>1)goto noscr;if(!inits[ch]){inits[ch]=1;ips[ch]=getenv(ch?"TVC_INPUT2":"TVC_INPUT");}const char*ip=ips[ch];int left=lefts[ch],cur=curs[ch];  /* "polls:keys,..." keys: LRDUABXYSZ */
  while(ip&&*ip&&left<=0){left=atoi(ip);while(*ip&&*ip!=':')ip++;if(*ip)ip++;cur=0;while(*ip&&*ip!=','){if(*ip=='M'){static int dn;char fn[32];snprintf(fn,32,"memdump_%d.bin",dn++);FILE*df=fopen(fn,"wb");if(df){fwrite(MP(0x80000000u),1,24u<<20,df);if(getenv("TVC_DUMPM2"))fwrite(MP(0x90000000u),1,64u<<20,df);fclose(df);}fprintf(stderr,"[dump] %s cur=%u\n",fn,ld32(0x80428F18u));}const char*m="LRDUZ..*ABXYS",*f=strchr(m,*ip);if(f&&*f!='.')cur|=1<<(f-m);ip++;}if(*ip)ip++;if(getenv("TVC_INLOG")){extern uint32_t g_frames;fprintf(stderr,"[in] f=%u k=%X n=%d\n",g_frames,cur,left);}}
  if(left>0){left--;{uint32_t c2=cur&~0x80u;int ph=++phs[ch];if(!(cur&0x80)||ph%20<5)k|=c2;}if((k&1))g.lx=-32000;if((k&2))g.lx=32000;if((k&8))g.ly=32000;if((k&4))g.ly=-32000;}ips[ch]=ip;lefts[ch]=left;curs[ch]=cur;noscr:;}
 }
 /* main menu, cursor on "Nintendo Wi-Fi Connection" (now ONLINE ROLLBACK), A pressed: open the online lobby instead */
 if(ch==0){static int pa;int a=(k&0x1100)!=0;extern uint32_t g_wfc_seen,g_frames;extern int g_net;   /* A or Start */
  if(a&&!pa&&!g_net){uint32_t mo=ld32(0x804770A4u),cur=(mo>=0x80000000u&&mo<0x817FFC00u)?ld32(mo+0x224):~0u;int seen=g_wfc_seen&&g_frames-g_wfc_seen<30;
   if(g_wfc_seen&&g_frames-g_wfc_seen<600)fprintf(stderr,"[wfc] press k=%04x seen=%u now=%u cur=%u -> %s\n",k,g_wfc_seen,g_frames,cur,seen&&cur==12?"lobby":"game");
   if(seen&&cur==12){void lobby_open(void);int menu_open(void);if(!menu_open())lobby_open();}}
  pa=a;}
 {int menu_open(void);if(menu_open()){k=0;memset(&g,0,sizeof g);}}
 *h=(k<<16)|0x00800000u|((uint32_t)s8(g.lx)<<8)|s8(g.ly);
 *l=((uint32_t)s8(g.rx)<<24)|((uint32_t)s8(g.ry)<<16)|((uint32_t)g.lt<<8)|g.rt;}
/* ---------- the assistant (F1 menu): si_map_step -1 off, 0 waiting for the pad, 1..12 waiting for that button ---------- */
static const int morder[12]={3,2,0,1,11,10,8,9,6,5,4,12};   /* up down left right, left top right bottom face button, L R Z start */
static volatile int mstep=-1,mcmd,mpl;static volatile LONG mrun;static uint64_t mgot[13];
int si_map_step(void){return mstep;}int si_mapped(int p){return mapon[p];}void si_map_cmd(int c){mcmd=c;}   /* 1 cancel, 2 skip this button, 3 back to automatic */
void si_map_name(int i,char*o){if(i>=mstep-1){strcpy(o,"");return;}jbit_name(mgot[morder[i]],o);}
void cfg_set_str(const char*,const char*);void menu_dirty(void);
static DWORD WINAPI map_thread(LPVOID a){(void)a;int p=mpl,dev=-1,ok=0,id[16],stick=1,quiet=0,held=1;uint64_t base[16];DWORD ts=0;for(int i=0;i<16;i++)id[i]=-1;memset(mgot,0,sizeof mgot);
 for(;;Sleep(8)){int c=mcmd;mcmd=0;if(c==1)break;if(c==3){mapon[p]=0;ajm[p]=-1;char k[16];sprintf(k,"p%d.map",p+1);cfg_set_str(k,"0");break;}
  if(mstep==0){if(!ts||GetTickCount()-ts>2000){ts=GetTickCount();for(int i=0;i<16;i++){int n=joy_id((UINT)i);JOYINFOEX j;if(n>=0&&id[i]<0&&!joy_bits(i,&base[i],&j))n=-1;id[i]=n;}}
   for(int i=0;i<16&&dev<0;i++)if(id[i]>=0&&i!=(mapon[!p]?ajm[!p]:-1)){JOYINFOEX j;uint64_t st;if(!joy_bits(i,&st,&j))continue;base[i]&=st|~0xFFFFFFFFFull;if(st&~base[i]&0xFFFFFFFFull){dev=i;stick=abs((int)j.dwXpos-32768)<9000&&abs((int)j.dwYpos-32768)<9000;}}   /* chosen with a button, not with a drifting stick */
   if(dev>=0){held=1;quiet=0;mstep=1;menu_dirty();}continue;}
  JOYINFOEX j;uint64_t st;if(!joy_bits(dev,&st,&j)){if(++quiet>250)break;continue;}base[dev]&=st|~0xFFFFFFFFFull;uint64_t n=st&~base[dev];
  if(held){if(n)quiet=0;else if(++quiet>=6)held=0;if(c!=2)continue;}
  uint64_t b=n&(~n+1);if(c!=2){if(!b)continue;int used=0;for(int i=0;i<mstep-1;i++)used|=mgot[morder[i]]==b;if(used)continue;}else b=0;
  mgot[morder[mstep-1]]=b;held=1;quiet=0;if(mstep==12){ok=1;break;}mstep++;menu_dirty();}
 if(ok){char k[24],v[32];memcpy(jm[p],mgot,sizeof mgot);mapid[p]=id[dev];mapix[p]=dev;mapstick[p]=stick;ajm[p]=dev;mapon[p]=1;
  sprintf(k,"p%d.map",p+1);sprintf(v,"%04X:%04X:%d",(unsigned)id[dev]>>16,id[dev]&0xFFFF,dev);cfg_set_str(k,v);sprintf(k,"p%d.map.stick",p+1);cfg_set_str(k,stick?"1":"0");
  for(int i=0;i<12;i++){sprintf(k,"p%d.map.%s",p+1,gcn[morder[i]]);jbit_name(mgot[morder[i]],v);cfg_set_str(k,v);}fprintf(stderr,"[pad] P%d configured: %04X:%04X, stick %d\n",p+1,(unsigned)id[dev]>>16,id[dev]&0xFFFF,stick);}
 mstep=-1;menu_dirty();InterlockedExchange(&mrun,0);return 0;}
void si_map_start(int p){if(InterlockedExchange(&mrun,1))return;mpl=p;mcmd=0;mstep=0;HANDLE h=CreateThread(0,0,map_thread,0,0,0);if(h)CloseHandle(h);else{mstep=-1;InterlockedExchange(&mrun,0);}}
static uint8_t bget(int i){return (uint8_t)(buf[i>>2]>>(24-8*(i&3)));}
static void bset(int i,uint8_t v){int s=24-8*(i&3);buf[i>>2]=(buf[i>>2]&~(0xFFu<<s))|((uint32_t)v<<s);}
static void transfer(void){int ch=(csr>>1)&3,inl_=(csr>>8)&0x7F;if(!inl_)inl_=128;uint8_t cmd=bget(0);
 if(!connected(ch)){csr|=1u<<29;sr|=0x08u<<(8*(3-ch));return;}
 switch(cmd){
 case 0x00:case 0xFF:bset(0,0x09);bset(1,0x00);bset(2,0x00);break;                 /* type: standard controller */
 case 0x41:case 0x42:{uint8_t o[10]={0,0x80,128,128,128,128,0,0,0,0};for(int i=0;i<10&&i<inl_;i++)bset(i,o[i]);break;} /* origin */
 case 0x40:{uint32_t h,l;pad_state(ch,&h,&l);for(int i=0;i<4;i++){bset(i,(uint8_t)(h>>(24-8*i)));bset(4+i,(uint8_t)(l>>(24-8*i)));}break;}
 default:fprintf(stderr,"[si] cmd %02X ch%d\n",cmd,ch);}}
static void si_irq(void){g_irq=1;rt_wake();}
uint32_t si_pending(void){uint32_t c=csr;return ((c>>31)&(c>>30)&1)||((c>>28)&(c>>27)&1);}
static uint32_t si_pending_old(void){return ((csr>>31)&(csr>>30)&1)||((csr>>28)&(csr>>27)&1);}
/* SI state is touched by the CPU thread (si_r/si_w) and the timer thread (si_vi_tick): serialize, or interrupts get lost (boot stall in PAD init) */
static SRWLOCK sil=SRWLOCK_INIT;
/* default fight layout like the Wii Classic Controller: A(right)=H, X(top)=M. Table per action (+0 P,+8 H,+16 M,+24 L), low byte GC bits B=20 X=40 A=10 Y=80; live copy 0x803EC240. Only the factory default table is changed (used for a new save and DEFAULT SETTINGS); the save copy
   (0x803EC240) must not be touched: it is checksummed. */
volatile int g_save_seen;static void pad_cfg_fix(void){static const uint32_t ad[]={0x80369120,0x80369170};static int off=-1;if(off<0)off=getenv("TVC_NOPADFIX")!=0;if(off)return;
 for(int i=0;i<2;i++){uint32_t a=ad[i];if(ld32(a)==0x20&&((ld32(a+8)==0x01800040&&ld32(a+16)==0x00800010&&ld32(a+24)==0x00800080)||(ld32(a+8)==0x01800080&&ld32(a+16)==0x00800010&&ld32(a+24)==0x00800040))){st32(a+8,0x01800010);st32(a+16,0x00800040);st32(a+24,0x00800080);}}}
uint64_t g_si_max,g_si_tot;uint64_t rt_tb(void);void si_vi_tick(void){uint64_t t0=rt_tb();AcquireSRWLockExclusive(&sil);pad_cfg_fix();int any=0;for(int ch=0;ch<4;ch++)if((poll_>>(7-ch))&1){if(connected(ch)){{extern int g_net;if(!(g_net&&ch<2))pad_state(ch,&inh[ch],&inl[ch]);}sr|=0x20u<<(8*(3-ch));any=1;}
  else sr|=0x08u<<(8*(3-ch));}
 if(any){csr|=1u<<28;si_irq();}ReleaseSRWLockExclusive(&sil);{uint64_t d=rt_tb()-t0;g_si_tot+=d;if(d>g_si_max)g_si_max=d;}}
/* which glyph set to show: 1 PlayStation, 2 Nintendo, 0 Xbox/other. tvc.ini pads=auto|xbox|ps|switch */
int cfg_padicons=-1;
static int hid_vendor(void){UINT n=0;if(GetRawInputDeviceList(0,&n,sizeof(RAWINPUTDEVICELIST))||!n)return 0;RAWINPUTDEVICELIST*l=malloc(n*sizeof*l);int r=0;
 if(GetRawInputDeviceList(l,&n,sizeof*l)!=(UINT)-1)for(UINT i=0;i<n&&!r;i++)if(l[i].dwType==RIM_TYPEHID){RID_DEVICE_INFO d;UINT sz=sizeof d;d.cbSize=sz;
  if(GetRawInputDeviceInfoA(l[i].hDevice,RIDI_DEVICEINFO,&d,&sz)!=(UINT)-1&&d.hid.usUsagePage==1&&(d.hid.usUsage==4||d.hid.usUsage==5)){if(d.hid.dwVendorId==0x054C)r=1;else if(d.hid.dwVendorId==0x057E)r=2;}}
 free(l);return r;}
int si_pad_kind(void){static int k=-1;if(k<0){k=cfg_padicons>=0?cfg_padicons:hid_vendor();fprintf(stderr,"[pad] icons %s\n",k==1?"PlayStation":k==2?"Nintendo":"Xbox");}return k;}
void si_init(void){HMODULE m=LoadLibraryA("xinput1_4.dll");if(!m)m=LoadLibraryA("xinput9_1_0.dll");if(m)xget=(void*)GetProcAddress(m,"XInputGetState");}
static uint32_t si_r_(uint32_t r);uint32_t si_r(uint32_t r){AcquireSRWLockExclusive(&sil);uint32_t v=si_r_(r);ReleaseSRWLockExclusive(&sil);return v;}
static uint32_t si_r_(uint32_t r){r&=0xFF;
 if(r<0x30){int ch=r/12,o=r%12;if(o==0)return out[ch];
  if(o==4&&ch==0){extern volatile uint32_t g_gframe;g_gframe++;
   /* netplay groundwork: TVC_DET feeds scripted input per game pad read (not per VI); TVC_HASH=n prints a MEM1 hash every n reads */
   static int det=-1,hn=-1;if(det<0){det=getenv("TVC_DET")!=0;const char*e=getenv("TVC_HASH");hn=e?atoi(e):0;}
   {extern int g_net;if(g_net){uint32_t h,l;pad_state(0,&h,&l);uint64_t a,b;void net_frame(uint32_t,uint64_t,uint64_t*,uint64_t*);net_frame(g_gframe,(uint64_t)h<<32|l,&a,&b);inh[0]=(uint32_t)(a>>32);inl[0]=(uint32_t)a;inh[1]=(uint32_t)(b>>32);inl[1]=(uint32_t)b;}
   else if(det){pad_state(0,&inh[0],&inl[0]);if(connected(1))pad_state(1,&inh[1],&inl[1]);}}
   {static int da=-2;if(da==-2){const char*e=getenv("TVC_DUMPAT");da=e?atoi(e):-1;}static int dv=-2,ddone;if(dv==-2){const char*e=getenv("TVC_DUMPVI");dv=e?atoi(e):-1;}extern uint32_t g_frames;
    if((da>0&&(int)g_gframe==da)||(dv>0&&!ddone&&(int)g_frames>=dv&&(ddone=1))){FILE*f=fopen("memdump.bin","wb");if(f){fwrite(MP(0x80000000u),1,24u<<20,f);fclose(f);}f=fopen("memdump2.bin","wb");if(f){fwrite(MP(0x90000000u),1,64u<<20,f);fclose(f);}fprintf(stderr,"[dump] f=%u\n",g_gframe);}}
   {static int dp=-1;static uint8_t*cp;if(dp<0)dp=getenv("TVC_DIRTY")!=0;   /* measure: 4 KB pages changed in one frame (MEM1+MEM2), every 120 frames */
    if(dp&&g_gframe%120==0){if(!cp)cp=malloc(88u<<20);memcpy(cp,MP(0x80000000u),24u<<20);memcpy(cp+(24u<<20),MP(0x90000000u),64u<<20);}
    if(dp&&g_gframe%120==1&&cp){int n1=0,n2=0;for(uint32_t o=0;o<(24u<<20);o+=4096)n1+=memcmp(cp+o,MP(0x80000000u+o),4096)!=0;for(uint32_t o=0;o<(64u<<20);o+=4096)n2+=memcmp(cp+(24u<<20)+o,MP(0x90000000u+o),4096)!=0;
     fprintf(stderr,"[dirty] f=%u mem1 %d pages mem2 %d pages\n",g_gframe,n1,n2);}}
   {static int rb=-2;static uint32_t last;if(rb==-2){const char*e=getenv("TVC_RBTEST");rb=e?atoi(e):0;}   /* TVC_RBTEST=n: snapshot every frame, roll back n frames every 30 */
    if(rb>0&&g_gframe>300){int st_save(uint32_t);void st_load(uint32_t);int st_have(uint32_t);extern uint64_t g_st_save_tb,g_st_load_tb;extern uint32_t g_st_pages;
     st_save(g_gframe);if(g_gframe%30==0&&g_gframe>last&&st_have(g_gframe-rb)){last=g_gframe;if(g_gframe%600==0)fprintf(stderr,"[rb] f=%u pages=%u save %.3f ms/f load %.3f ms\n",g_gframe,g_st_pages,g_st_save_tb/60.75e3/600,g_st_load_tb/60.75e3/20),g_st_save_tb=g_st_load_tb=0;st_load(g_gframe-rb);}}}
   {static int gt=-2;if(gt==-2){const char*e=getenv("TVC_GXTEST");gt=e?atoi(e):-1;}   /* inject the logged freeze pattern: flash quad XYZ f32 sent with a format saying XY s16 */
    if(gt>0&&(int)g_gframe%gt==0){void wgp_push(uint32_t,int);void gx_drain(void);extern uint32_t g_cp[256];gx_drain();uint32_t lo=g_cp[0x50],hi=g_cp[0x60],v7=g_cp[0x77],v6=g_cp[0x76],v0=g_cp[0x70];
     #define CPW(r,v) wgp_push(0x08,1),wgp_push(r,1),wgp_push(v,4)
     CPW(0x50,0x2200);CPW(0x60,0);CPW(0x70,0x41377006);CPW(0x77,0x41377008);CPW(0x76,0x41377009);
     wgp_push(0x80,1);wgp_push(4,2);const uint32_t q[4][4]={{0,0,0,0xFFFFFF20},{0x44200000,0,0,0xFFFFFF20},{0x44200000,0x43F00000,0,0xFFFFFF20},{0,0x43F00000,0,0xFFFFFF20}};
     for(int i=0;i<4;i++)for(int j=0;j<4;j++)wgp_push(q[i][j],4);
     CPW(0x50,lo);CPW(0x60,hi);CPW(0x77,v7);CPW(0x76,v6);CPW(0x70,v0);
     #undef CPW
     fprintf(stderr,"[gxtest] injected at f=%u\n",g_gframe);}}
   {static int sa=-2,la,done;if(sa==-2){const char*e=getenv("TVC_STTEST");sa=-1;if(e)sscanf(e,"%d,%d",&sa,&la);}   /* TVC_STTEST=save,load: snapshot test */
    if((int)g_gframe==sa){int st_save(uint32_t);uint64_t t0=GetTickCount64();int r=st_save(g_gframe);fprintf(stderr,"[st] %s at f=%u (%llu ms)\n",r?"resumed":"saved",g_gframe,GetTickCount64()-t0);}
    else if((int)g_gframe==la&&!done){void st_load(uint32_t);done=1;fprintf(stderr,"[st] loading at f=%u\n",g_gframe);st_load((uint32_t)sa);}}
   if(hn&&g_gframe%hn==0){const uint64_t*p=(const uint64_t*)MP(0x80000000u);uint64_t h=1469598103934665603ull;for(uint32_t i=0;i<(24u<<20)/8;i++){h^=p[i];h*=1099511628211ull;}fprintf(stderr,"[hash] f=%u %016llx\n",g_gframe,(unsigned long long)h);}}
  if(o==4){sr&=~(0x20u<<(8*(3-ch)));if(!(sr&0x20202020u))csr&=~(1u<<28);return inh[ch];}return inl[ch];}
 if(r==0x30)return poll_;if(r==0x34)return csr;if(r==0x38)return sr;if(r>=0x80)return buf[(r-0x80)>>2];return 0;}
static void si_w_(uint32_t r,uint32_t v);void si_w(uint32_t r,uint32_t v){AcquireSRWLockExclusive(&sil);si_w_(r,v);ReleaseSRWLockExclusive(&sil);}
static void si_w_(uint32_t r,uint32_t v){r&=0xFF;
 if(r<0x30){if(r%12==0)out[r/12]=v;return;}
 if(r==0x30){poll_=v;return;}
 if(r==0x34){if(v&(1u<<31))csr&=~(1u<<31);
  csr=(csr&0xB0000000u)|(v&0x4FFFFFFEu);
  if(v&1){csr&=~(1u<<29);transfer();csr|=1u<<31;si_irq();}return;}
 if(r==0x38){sr&=~(v&0x0F0F0F0Fu);return;}
 if(r>=0x80)buf[(r-0x80)>>2]=v;}

void si_state(void(*f)(void*,size_t)){f((void*)&g_gframe,4);f(out,sizeof out);f(inh,sizeof inh);f(inl,sizeof inl);f(&poll_,4);f(&csr,4);f(&sr,4);f(buf,sizeof buf);}
uint32_t ld32_dbg(uint32_t a){return ld32(a);}
