/* Optional texture smoothing (texup=1): the game's own textures are enlarged 2x (small ones 4x) with an edge-directed kernel on
   background threads; the original is shown until the enlarged one is ready, so loading never waits for it. */
#include <windows.h>
#include "rb.h"
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdio.h>
typedef struct J{struct J*nx;uint32_t id,hv,addr;int w,h,K,mips,chr;uint32_t*px;}J;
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
/* characters (shadows=1): their skin is painted in two flat tones with a hard border, and the 4x4 blocks of the compressed format add steps
   of their own. Skin texels of the same hue and not too different in light are averaged, so the tones melt into each other. Clothes, hair
   and armour stay as they are (their folds and seams are just such small steps), and so do the thin drawn lines (fingers, muscles) */
/* 1 = skin tone, 0 = cloth, hair, metal */
static float skin(const float*c){float s=c[0]+c[1]+c[2]+1,r=c[0]/s,g=c[1]/s,b=c[2]/s;if(c[0]<70)return 0;float a=(r-0.36f)/0.03f,e=(0.56f-r)/0.04f,d=(g-0.275f)/0.02f,f=(0.365f-g)/0.015f,h=(g-b)/0.03f,z=(b-0.12f)/0.03f;
 a=a<e?a:e;a=a<d?a:d;a=a<f?a:f;a=a<h?a:h;a=a<z?a:z;return a<0?0:a>1?1:a;}
static void melt(uint32_t*o,int w,int h){size_t n=(size_t)w*h;float*f=malloc(n*20),*q=malloc(n*16);if(!f||!q){free(f);free(q);return;}enum{R=3};
 for(int t=0;t<2;t++){
  for(size_t i=0;i<n;i++){float*c=f+i*5;for(int k=0;k<3;k++)c[k]=(float)(o[i]>>(8*k)&255);float s=c[0]+c[1]+c[2]+24;c[3]=(c[0]+8)/s;c[4]=(c[1]+8)/s;q[i*4+3]=logf(0.3f*c[0]+0.59f*c[1]+0.11f*c[2]+12);}
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){size_t i=(size_t)y*w+x;const float*c=f+i*5;float L=q[i*4+3],a[3]={0,0,0},sw=0;uint32_t al=o[i]>>24;
   for(int j=-R;j<=R;j++){int yy=y+j;if(yy<0||yy>=h)continue;for(int k=-R;k<=R;k++){int xx=x+k;if(xx<0||xx>=w||j*j+k*k>R*R+1)continue;size_t m=(size_t)yy*w+xx;if(o[m]>>24!=al)continue;const float*d=f+m*5;
     float l=(q[m*4+3]-L)*2.2f,u=(d[3]-c[3])*16,v=(d[4]-c[4])*16,e=1+l*l+u*u+v*v,g=1/(e*e*e);for(int b=0;b<3;b++)a[b]+=d[b]*g;sw+=g;}}
   float k=skin(c),ln=0;   /* ln: darker than both sides = a drawn line, not a border between tones */
   if(k>0)for(int r=1;r<=2;r++){static const int D[4][2]={{1,0},{0,1},{1,1},{1,-1}};for(int z=0;z<4;z++){int dx=D[z][0]*r,dy=D[z][1]*r;float p0=q[((size_t)CY(y+dy)*w+CX(x+dx))*4+3],p1=q[((size_t)CY(y-dy)*w+CX(x-dx))*4+3],v=(p0<p1?p0:p1)-L;if(v>ln)ln=v;}}
   ln=1-(ln-0.02f)/0.05f;k*=ln<0?0:ln>1?1:ln;for(int b=0;b<3;b++)q[i*4+b]=c[b]+(a[b]/sw-c[b])*k;}
  for(size_t i=0;i<n;i++)o[i]=(o[i]&0xFF000000u)|(uint32_t)(q[i*4]+.5f)|(uint32_t)(q[i*4+1]+.5f)<<8|(uint32_t)(q[i*4+2]+.5f)<<16;}
 free(f);free(q);}
/* crisp step after enlarging: every pixel near an edge takes its colour from a little farther away from it, so lines and borders get
   thin and clean instead of blurry (no halos: only colours that are already there) */
static void crisp(uint32_t*o,int w,int h,int K){size_t n=(size_t)w*h;float*l=malloc(n*4),*g=malloc(n*4);uint32_t*s=malloc(n*4);if(!l||!g||!s){free(l);free(g);free(s);return;}memcpy(s,o,n*4);
 for(size_t i=0;i<n;i++){uint32_t c=s[i];l[i]=0.3f*(c&255)+0.59f*(c>>8&255)+0.11f*(c>>16&255)+0.5f*(c>>24);}
 for(int y=0;y<h;y++){const float*a=l+(size_t)CY(y-1)*w,*m=l+(size_t)y*w,*c=l+(size_t)CY(y+1)*w;for(int x=0;x<w;x++){int p=CX(x-1),r=CX(x+1);
   float dx=a[r]+2*m[r]+c[r]-a[p]-2*m[p]-c[p],dy=c[p]+2*c[x]+c[r]-a[p]-2*a[x]-a[r],q=sqrtf(dx*dx+dy*dy)*K/8;g[(size_t)y*w+x]=q>70?70:q;}}
 for(int t=0;t<2*K;t++){   /* soften the edge map: thin strands of hair get beaded without this */
  for(int y=0;y<h;y++){const float*m=g+(size_t)y*w;for(int x=0;x<w;x++)l[(size_t)y*w+x]=(m[CX(x-1)]+2*m[x]+m[CX(x+1)])/4;}
  for(int y=0;y<h;y++){const float*a=l+(size_t)CY(y-1)*w,*m=l+(size_t)y*w,*c=l+(size_t)CY(y+1)*w;for(int x=0;x<w;x++)g[(size_t)y*w+x]=(a[x]+2*m[x]+c[x])/4;}}
 /* then along the lines, or thin strands of hair and long straight borders come out wavy */
 {float*T=malloc(n*12),*B=malloc(n*12);if(T&&B){for(size_t i=0;i<n;i++){uint32_t c=s[i];l[i]=0.3f*(c&255)+0.59f*(c>>8&255)+0.11f*(c>>16&255)+0.5f*(c>>24);}
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){float dx=l[(size_t)y*w+CX(x+1)]-l[(size_t)y*w+CX(x-1)],dy=l[(size_t)CY(y+1)*w+x]-l[(size_t)CY(y-1)*w+x],*q=T+((size_t)y*w+x)*3;q[0]=dx*dx;q[1]=dy*dy;q[2]=dx*dy;}
  for(int t=0;t<2*K;t++){for(int y=0;y<h;y++)for(int x=0;x<w;x++)for(int k=0;k<3;k++)B[((size_t)y*w+x)*3+k]=(T[((size_t)y*w+CX(x-1))*3+k]+2*T[((size_t)y*w+x)*3+k]+T[((size_t)y*w+CX(x+1))*3+k])/4;
   for(int y=0;y<h;y++)for(int x=0;x<w;x++)for(int k=0;k<3;k++)T[((size_t)y*w+x)*3+k]=(B[((size_t)CY(y-1)*w+x)*3+k]+2*B[((size_t)y*w+x)*3+k]+B[((size_t)CY(y+1)*w+x)*3+k])/4;}
  for(int y=0;y<h;y++)for(int x=0;x<w;x++){size_t i=(size_t)y*w+x;const float*q=T+i*3;l[i]=g[i];if(g[i]<2)continue;float d=q[0]-q[1],e=sqrtf(d*d+4*q[2]*q[2]),co=e/(q[0]+q[1]+4);float an=0.5f*atan2f(2*q[2],d),tx=-sinf(an),ty=cosf(an),a=g[i],sw=1;
   for(int j=1;j<=4*K;j++){float ww=co*co*(1-(float)j/(4*K+1));for(int sg=-1;sg<=1;sg+=2){int xx=(int)floorf(x+sg*j*tx+.5f),yy=(int)floorf(y+sg*j*ty+.5f);a+=g[(size_t)CY(yy)*w+CX(xx)]*ww;sw+=ww;}}l[i]=a/sw;}
  memcpy(g,l,n*4);}free(T);free(B);}
 float k=K*K*0.045f,lim=K*0.35f;
 for(int y=0;y<h;y++)for(int x=0;x<w;x++){float dx=(g[(size_t)y*w+CX(x+1)]-g[(size_t)y*w+CX(x-1)])*k,dy=(g[(size_t)CY(y+1)*w+x]-g[(size_t)CY(y-1)*w+x])*k,e=(g[(size_t)y*w+x]-10)/22;if(e<=0)continue;   /* outlines only: the soft shades of the skin stay soft */
  if(e<1){dx*=e;dy*=e;}float d=sqrtf(dx*dx+dy*dy);if(d<0.05f)continue;if(d>lim){dx*=lim/d;dy*=lim/d;}float fx=x-dx,fy=y-dy;int ix=(int)floorf(fx),iy=(int)floorf(fy);float u=fx-ix,v=fy-iy;
  uint32_t c0=s[(size_t)CY(iy)*w+CX(ix)],c1=s[(size_t)CY(iy)*w+CX(ix+1)],c2=s[(size_t)CY(iy+1)*w+CX(ix)],c3=s[(size_t)CY(iy+1)*w+CX(ix+1)],r=0;
  for(int b=0;b<32;b+=8){float q=((c0>>b&255)*(1-u)+(c1>>b&255)*u)*(1-v)+((c2>>b&255)*(1-u)+(c3>>b&255)*u)*v;r|=(uint32_t)(q+0.5f)<<b;}o[(size_t)y*w+x]=r;}
 free(l);free(g);free(s);}
static DWORD WINAPI worker(void*a){(void)a;for(;;){WaitForSingleObject(sem,INFINITE);EnterCriticalSection(&cs);J*j=qh;if(j){qh=j->nx;if(!qh)qt=0;}LeaveCriticalSection(&cs);if(!j)continue;
 if(j->chr)melt(j->px,j->w,j->h);uint32_t*o=enlarge(j->px,j->w,j->h,j->K);extern int cfg_texup;if(o&&cfg_texup&&j->w>=32&&j->h>=32)crisp(o,j->w*j->K,j->h*j->K,j->K);free(j->px);j->px=o;EnterCriticalSection(&cs);j->nx=done;done=j;LeaveCriticalSection(&cs);}return 0;}
/* called right after the original was uploaded to texture id */
void texup_queue(uint32_t id,uint32_t hv,uint32_t addr,const uint32_t*px,int w,int h,int fmt,int mips,int chr){extern uint32_t g_frames;extern int cfg_texup;
 if(w<16||h<16||w*h>1024*512||fmt==3||(fmt==1&&(w==640||w==320)))return;   /* ramps, offset maps, video planes */
 static struct{uint32_t a,f;}rc[1024];uint32_t k=(addr>>5^addr>>15)&1023;int hot=rc[k].a==addr&&g_frames-rc[k].f<30;rc[k].a=addr;rc[k].f=g_frames;if(hot&&!chr)return;   /* rewritten all the time */
 if(!up){up=1;InitializeCriticalSection(&cs);sem=CreateSemaphoreA(0,0,1<<20,0);SYSTEM_INFO si;GetSystemInfo(&si);int n=(int)si.dwNumberOfProcessors/4;n=n<1?1:n>3?3:n;for(int i=0;i<n;i++){HANDLE t=CreateThread(0,0,worker,0,0,0);SetThreadPriority(t,THREAD_PRIORITY_BELOW_NORMAL);CloseHandle(t);}}
 if(nq>=512)return;J*j=calloc(1,sizeof*j);j->px=malloc((size_t)w*h*4);if(!j->px){free(j);return;}memcpy(j->px,px,(size_t)w*h*4);
 j->id=id;j->hv=hv;j->addr=addr;j->w=w;j->h=h;j->K=(cfg_texup&&w*h<=256*256&&rb_scale>=3)?4:2;j->mips=mips;j->chr=chr;InterlockedIncrement(&nq);
 EnterCriticalSection(&cs);if(qt)qt->nx=j;else qh=j;qt=j;LeaveCriticalSection(&cs);ReleaseSemaphore(sem,1,0);}
int tex_is(uint32_t id,uint32_t hv,uint32_t addr,int chr);
/* once per frame on the render thread: swap in finished ones, about 2 Mpixel per frame */
void texup_pump(void){static int tot;int bud=2<<20;if(!up)return;
 while(bud>0){EnterCriticalSection(&cs);J*j=done;if(j)done=j->nx;LeaveCriticalSection(&cs);if(!j)return;InterlockedDecrement(&nq);
  if(j->px&&tex_is(j->id,j->hv,j->addr,j->chr)){int W=j->w*j->K,H=j->h*j->K,n=1;if(j->mips)for(int m=W>H?W:H;m>1;m>>=1)n++;
   rb->tex_alloc(j->id,W,H,n,0);rb->tex_upload(j->id,0,W,H,j->px,0,0);if(n>1)rb->tex_mips(j->id);bud-=W*H;if(++tot%200==0)fprintf(stderr,"[texup] %d textures\n",tot);}
  free(j->px);free(j);}}
