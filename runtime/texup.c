/* Optional texture smoothing (texup=1): the game's own textures are enlarged 2x (small ones 4x) with an edge-directed kernel on
   background threads; the original is shown until the enlarged one is ready, so loading never waits for it. */
#include <windows.h>
#include "rb.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
typedef struct J{struct J*nx;uint32_t id,hv,addr;int w,h,K,mips;uint32_t*px;}J;
static CRITICAL_SECTION cs;static HANDLE sem;static J*qh,*qt,*done;static volatile LONG nq;static int up;
static inline float mn4(float a,float b,float c,float d){float x=a<b?a:b,y=c<d?c:d;return x<y?x:y;}
static inline float mx4(float a,float b,float c,float d){float x=a>b?a:b,y=c>d?c:d;return x>y?x:y;}
static uint32_t*enlarge(const uint32_t*s,int w,int h,int K){size_t n=(size_t)w*h;
 float*p=malloc(n*16),*g=malloc(n*4),*t=malloc(n*12),*b=malloc(n*12);uint32_t*o=malloc(n*K*K*4);if(!p||!g||!t||!b||!o){free(p);free(g);free(t);free(b);free(o);return 0;}
 for(size_t i=0;i<n;i++){uint32_t c=s[i];for(int k=0;k<4;k++)p[i*4+k]=(float)((c>>(8*k))&255);g[i]=0.3f*p[i*4]+0.59f*p[i*4+1]+0.11f*p[i*4+2]+0.5f*p[i*4+3];}
#define CX(v) ((v)<0?0:(v)>=w?w-1:(v))
#define CY(v) ((v)<0?0:(v)>=h?h-1:(v))
 for(int y=0;y<h;y++){const float*a=g+(size_t)CY(y-1)*w,*m=g+(size_t)y*w,*c=g+(size_t)CY(y+1)*w;float*T=t+(size_t)y*w*3;
  for(int x=0;x<w;x++){int l=CX(x-1),r=CX(x+1);float dx=3*(a[r]-a[l])+10*(m[r]-m[l])+3*(c[r]-c[l]),dy=3*(c[l]-a[l])+10*(c[x]-a[x])+3*(c[r]-a[r]);T[x*3]=dx*dx;T[x*3+1]=dy*dy;T[x*3+2]=dx*dy;}}
 for(int y=0;y<h;y++)for(int x=0;x<w;x++)for(int k=0;k<3;k++){float v=0;for(int j=-1;j<=1;j++)for(int i=-1;i<=1;i++)v+=t[((size_t)CY(y+j)*w+CX(x+i))*3+k]*(float)((2-abs(i))*(2-abs(j)));b[((size_t)y*w+x)*3+k]=v/16;}
 for(int y=0;y<h*K;y++){float fy=(y+0.5f)/K-0.5f;int iy=(int)floorf(fy);float vy=fy-iy;
  for(int x=0;x<w*K;x++){float fx=(x+0.5f)/K-0.5f;int ix=(int)floorf(fx);float vx=fx-ix;float q[3];
   const float*b0=b+((size_t)CY(iy)*w+CX(ix))*3,*b1=b+((size_t)CY(iy)*w+CX(ix+1))*3,*b2=b+((size_t)CY(iy+1)*w+CX(ix))*3,*b3=b+((size_t)CY(iy+1)*w+CX(ix+1))*3;
   for(int k=0;k<3;k++)q[k]=(b0[k]*(1-vx)+b1[k]*vx)*(1-vy)+(b2[k]*(1-vx)+b3[k]*vx)*vy;
   float d=q[0]-q[1],e=sqrtf(d*d+4*q[2]*q[2]),sum=q[0]+q[1],co=e/(sum+4000.f);   /* 0 flat or corner .. 1 clean edge */
   float gx=1,gy=0;if(e>1e-3f){float cx=q[2]*2,cy=e-d;if(d>0){cx=e+d;cy=2*q[2];}float l=sqrtf(cx*cx+cy*cy);if(l>1e-6f){gx=cx/l;gy=cy/l;}}   /* across the edge */
   float ax=fabsf(gx),ay=fabsf(gy),st=1/(ax>ay?ax:ay),su=1+(st-1)*co,sv=1-0.5f*co,lob=0.5f-0.29f*co,clp=1/lob;
   float ac[4]={0,0,0,0},aw=0;
   for(int j=-1;j<=2;j++)for(int i=-1;i<=2;i++){if((i==-1||i==2)&&(j==-1||j==2))continue;float ox=i-vx,oy=j-vy,u=(ox*gx+oy*gy)*su,v=(oy*gx-ox*gy)*sv,d2=u*u+v*v;if(d2>clp)d2=clp;
    float wb=0.4f*d2-1,wa=lob*d2-1;wb=1.5625f*wb*wb-0.5625f;float ww=wb*wa*wa;const float*c=p+((size_t)CY(iy+j)*w+CX(ix+i))*4;for(int k=0;k<4;k++)ac[k]+=c[k]*ww;aw+=ww;}
   const float*n0=p+((size_t)CY(iy)*w+CX(ix))*4,*n1=p+((size_t)CY(iy)*w+CX(ix+1))*4,*n2=p+((size_t)CY(iy+1)*w+CX(ix))*4,*n3=p+((size_t)CY(iy+1)*w+CX(ix+1))*4;uint32_t r=0;
   for(int k=0;k<4;k++){float v=ac[k]/aw,lo=mn4(n0[k],n1[k],n2[k],n3[k]),hi=mx4(n0[k],n1[k],n2[k],n3[k]);v=v<lo?lo:v>hi?hi:v;r|=(uint32_t)(v+0.5f)<<(8*k);}
   o[(size_t)y*w*K+x]=r;}}
 free(p);free(g);free(t);free(b);return o;}
static DWORD WINAPI worker(void*a){(void)a;for(;;){WaitForSingleObject(sem,INFINITE);EnterCriticalSection(&cs);J*j=qh;if(j){qh=j->nx;if(!qh)qt=0;}LeaveCriticalSection(&cs);if(!j)continue;
 uint32_t*o=enlarge(j->px,j->w,j->h,j->K);free(j->px);j->px=o;EnterCriticalSection(&cs);j->nx=done;done=j;LeaveCriticalSection(&cs);}return 0;}
/* called right after the original was uploaded to texture id */
void texup_queue(uint32_t id,uint32_t hv,uint32_t addr,const uint32_t*px,int w,int h,int fmt,int mips){extern uint32_t g_frames;
 if(w<16||h<16||w*h>1024*512||fmt==3||(fmt==1&&(w==640||w==320)))return;   /* ramps, offset maps, video planes */
 static struct{uint32_t a,f;}rc[1024];uint32_t k=(addr>>5^addr>>15)&1023;int hot=rc[k].a==addr&&g_frames-rc[k].f<30;rc[k].a=addr;rc[k].f=g_frames;if(hot)return;   /* rewritten all the time */
 if(!up){up=1;InitializeCriticalSection(&cs);sem=CreateSemaphoreA(0,0,1<<20,0);SYSTEM_INFO si;GetSystemInfo(&si);int n=(int)si.dwNumberOfProcessors/4;n=n<1?1:n>3?3:n;for(int i=0;i<n;i++){HANDLE t=CreateThread(0,0,worker,0,0,0);SetThreadPriority(t,THREAD_PRIORITY_BELOW_NORMAL);CloseHandle(t);}}
 if(nq>=512)return;J*j=calloc(1,sizeof*j);j->px=malloc((size_t)w*h*4);if(!j->px){free(j);return;}memcpy(j->px,px,(size_t)w*h*4);
 j->id=id;j->hv=hv;j->addr=addr;j->w=w;j->h=h;j->K=(w*h<=128*128&&rb_scale>=3)?4:2;j->mips=mips;InterlockedIncrement(&nq);
 EnterCriticalSection(&cs);if(qt)qt->nx=j;else qh=j;qt=j;LeaveCriticalSection(&cs);ReleaseSemaphore(sem,1,0);}
int tex_is(uint32_t id,uint32_t hv,uint32_t addr);
/* once per frame on the render thread: swap in finished ones, about 2 Mpixel per frame */
void texup_pump(void){extern int cfg_texup;static int tot;int bud=2<<20;if(!up)return;
 while(bud>0){EnterCriticalSection(&cs);J*j=done;if(j)done=j->nx;LeaveCriticalSection(&cs);if(!j)return;InterlockedDecrement(&nq);
  if(j->px&&cfg_texup&&tex_is(j->id,j->hv,j->addr)){int W=j->w*j->K,H=j->h*j->K,n=1;if(j->mips)for(int m=W>H?W:H;m>1;m>>=1)n++;
   rb->tex_alloc(j->id,W,H,n,0);rb->tex_upload(j->id,0,W,H,j->px,0,0);if(n>1)rb->tex_mips(j->id);bud-=W*H;if(++tot%200==0)fprintf(stderr,"[texup] %d textures\n",tot);}
  free(j->px);free(j);}}
