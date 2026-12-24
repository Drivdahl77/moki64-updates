// MOKI 64 0.66.49: the screensaver as a program outside the kernel (installed as C:\APPS\SAVER.APP; the fifteenth program slot).
// Four looks (settings: 0 waves, 1 stars, 2 clock, 3 logo): soft colors that drift across the whole screen; stars flying toward you; a big clock
// that drifts around; the MOKI 64 name bouncing. The kernel starts it after some minutes with no keyboard or
// mouse use (kernel/saver.inc) and calls it about ten times a second with the screen size and the time; it draws one picture in its own
// memory and asks the kernel to put it on the screen (call 17). No floating point: a table of sine values and whole numbers.
#include "sys.h"
#include <stdint.h>
#include <stddef.h>
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(15ull<<39)+0x10000000ull,"The screensaver lives in slot 15: its mail page is 256 MB above 15<<39");
extern "C" void* memset(void* p,int v,unsigned long n){unsigned char* b=(unsigned char*)p;for(unsigned long i=0;i<n;++i)b[i]=(unsigned char)v;return p;}
extern "C" void* memcpy(void* d,const void* s,unsigned long n){unsigned char* a=(unsigned char*)d;const unsigned char* b=(const unsigned char*)s;for(unsigned long i=0;i<n;++i)a[i]=b[i];return d;}
#endif
enum {PE_PAINT=1};
enum {SYS_SAVER_TIME=105};   // the local time: hour*10000+minute*100+second, plus 1000000 for a 24-hour clock; ~0 if the clock is not set
constexpr int max_w=1920,max_h=1080,cell=4;
static uint32_t picture[max_w*max_h];
static int8_t sine[256];static uint32_t palette[256];static bool ready=false;
static int ax[max_w/cell+2];
static void setup(){
 for(int i=0;i<256;++i){const int h=i&127;int v=h*(128-h)*127/4096;sine[i]=int8_t((i&128)?-v:v);}
 for(int i=0;i<256;++i){   // deep blue, teal, violet, rose: dark enough to rest the eyes
  const unsigned r=unsigned(15+((sine[i&255]+128)*80>>8)),g=unsigned(10+((sine[(i+85)&255]+128)*70>>8)),b=unsigned(40+((sine[(i+170)&255]+128)*150>>8));
  palette[i]=0xff000000u|(r<<16)|(g<<8)|b;
 }
 ready=true;
#ifndef HOST_SHIM
 sys_log("SCREENSAVER PROGRAM: first picture");
#endif
}
static void show(int w,int h){
 UBlit q{0,0,w,h,unsigned(w),0,(u64)picture};
 sys3(SYS_BLIT,(u64)&q,0,0);
}
static void waves(int w,int h,uint64_t ticks){
 const int t1=int(ticks/6),t2=int(ticks/9),t3=int(ticks/13),tc=int(ticks/5);
 const int gw=(w+cell-1)/cell,gh=(h+cell-1)/cell;
 for(int cx=0;cx<gw;++cx)ax[cx]=sine[(cx+t1)&255];
 for(int cy=0;cy<gh;++cy){
  const int ay=sine[(cy*2+t2)&255];
  uint32_t* row=picture+size_t(cy*cell)*size_t(w);
  for(int cx=0;cx<gw;++cx){
   const int v=ax[cx]+ay+sine[((cx+cy)+t3)&255];          // -381 .. 381
   const uint32_t c=palette[(v/3+tc)&255];
   for(int k=0;k<cell;++k){const int x=cx*cell+k;if(x<w)row[x]=c;}
  }
  for(int dy=1;dy<cell;++dy){const int y=cy*cell+dy;if(y>=h)break;uint32_t* d=picture+size_t(y)*size_t(w);for(int x=0;x<w;++x)d[x]=row[x];}
 }
}
static void clear(int w,int h,uint32_t c){for(size_t i=0;i<size_t(w)*size_t(h);++i)picture[i]=c;}
static void rect(int w,int h,int x,int y,int rw,int rh,uint32_t c){
 if(x<0){rw+=x;x=0;}if(y<0){rh+=y;y=0;}if(x+rw>w)rw=w-x;if(y+rh>h)rh=h-y;
 for(int j=0;j<rh;++j){uint32_t* d=picture+size_t(y+j)*size_t(w)+size_t(x);for(int i=0;i<rw;++i)d[i]=c;}
}
// ---- stars: they fly toward you out of the middle -----------------------------------------------------------------
struct Star{int x,y,z;};
constexpr int star_count=400;
static Star stars[star_count];static bool stars_ready=false;static uint32_t seed=2463534242u;
static int rnd(int n){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return int(seed%uint32_t(n));}
static void respawn(Star& s,bool far){s.x=rnd(2048)-1024;s.y=rnd(2048)-1024;s.z=far?1024:1+rnd(1023);}
static void starfield(int w,int h){
 if(!stars_ready){for(auto& s:stars)respawn(s,false);stars_ready=true;}
 clear(w,h,0xff02030au);
 const int cx=w/2,cy=h/2,scale=h>w?w:h;
 for(auto& s:stars){
  s.z-=14;if(s.z<=8){respawn(s,true);continue;}
  const int sx=cx+s.x*scale/(s.z*3/2),sy=cy+s.y*scale/(s.z*3/2);
  if(sx<0||sy<0||sx>=w||sy>=h){respawn(s,true);continue;}
  const int lum=110+(1024-s.z)*145/1024;const int size=1+(1024-s.z)/260;
  const uint32_t c=0xff000000u|(unsigned(lum)<<16)|(unsigned(lum)<<8)|unsigned(lum>235?255:lum+20);
  rect(w,h,sx,sy,size,size,c);
 }
}
// ---- the clock -------------------------------------------------------------------------------------------------------
static int tri(uint64_t p,int range){if(range<=0)return 0;const int m=int(p%uint64_t(2*range));return m<range?m:2*range-m;}
static uint32_t bright(int i){
 const unsigned r=unsigned(110+((sine[i&255]+128)*120>>8)),g=unsigned(110+((sine[(i+85)&255]+128)*120>>8)),b=unsigned(130+((sine[(i+170)&255]+128)*110>>8));
 return 0xff000000u|(r<<16)|(g<<8)|b;
}
static void segment_digit(int w,int h,int x,int y,int dw,int dh,int t,int d,uint32_t c){
 static const uint8_t mask[10]={0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};   // bits: a b c d e f g
 const int m=mask[d%10];const int hh=dh/2;
 if(m&1)rect(w,h,x+t,y,dw-2*t,t,c);
 if(m&2)rect(w,h,x+dw-t,y+t,t,hh-t,c);
 if(m&4)rect(w,h,x+dw-t,y+hh,t,hh-t,c);
 if(m&8)rect(w,h,x+t,y+dh-t,dw-2*t,t,c);
 if(m&16)rect(w,h,x,y+hh,t,hh-t,c);
 if(m&32)rect(w,h,x,y+t,t,hh-t,c);
 if(m&64)rect(w,h,x+t,y+hh-t/2,dw-2*t,t,c);
}
static void clock_look(int w,int h,uint64_t ticks){
 clear(w,h,0xff000000u);
 const u64 tv=sys3(SYS_SAVER_TIME,0,0,0);
 int hour=0,minute=0;bool h24=false;
 if(tv!=~0ul){h24=tv>=1000000;const u64 v=tv%1000000;hour=int(v/10000);minute=int((v/100)%100);}
 if(!h24){hour%=12;if(hour==0)hour=12;}
 const bool two=hour>=10;
 int dh=h/3;if(dh<60)dh=60;int dw=dh/2;const int t=dh/9>2?dh/9:2;const int gap=dw/3;
 const int chars=(two?2:1)+2,total=chars*dw+(chars-1)*gap+dw/2;      // digits, the colon, and room
 int cw=total;if(cw>w)cw=w;
 const int x0=tri(ticks*3/5,w-cw),y0=tri(ticks*2/5,h-dh);
 const uint32_t c=bright(int(ticks/12));
 int x=x0;
 if(two){segment_digit(w,h,x,y0,dw,dh,t,hour/10,c);x+=dw+gap;}
 segment_digit(w,h,x,y0,dw,dh,t,hour%10,c);x+=dw+gap;
 const bool dots=((ticks/50)&1)==0;                              // the colon blinks once a second
 if(dots){rect(w,h,x+dw/4-t/2,y0+dh/3-t/2,t,t,c);rect(w,h,x+dw/4-t/2,y0+2*dh/3-t/2,t,t,c);}
 x+=dw/2+gap;
 segment_digit(w,h,x,y0,dw,dh,t,minute/10,c);x+=dw+gap;
 segment_digit(w,h,x,y0,dw,dh,t,minute%10,c);
}
// ---- the name, bouncing ----------------------------------------------------------------------------------------------
static const uint8_t glyph[6][7]={   // M O K I 6 4, five dots across (bit 4 is the left dot)
 {0x11,0x1b,0x15,0x15,0x11,0x11,0x11},{0x0e,0x11,0x11,0x11,0x11,0x11,0x0e},{0x11,0x12,0x14,0x18,0x14,0x12,0x11},
 {0x0e,0x04,0x04,0x04,0x04,0x04,0x0e},{0x06,0x08,0x10,0x1e,0x11,0x11,0x0e},{0x02,0x06,0x0a,0x12,0x1f,0x02,0x02}};
static void logo(int w,int h,uint64_t ticks){
 clear(w,h,0xff000000u);
 int ps=w/110;if(ps<3)ps=3;
 const int cols=41,lw=cols*ps,lh=7*ps;
 const uint64_t px=ticks*6/10,py=ticks*4/10;
 const int rx=w-lw>1?w-lw:1,ry=h-lh>1?h-lh:1;
 const int x0=tri(px,rx),y0=tri(py,ry);
 const uint32_t c=bright(int((px/uint64_t(rx)+py/uint64_t(ry))*47));   // a new color at every bounce
 static const int order[7]={0,1,2,3,-1,4,5};
 for(int k=0;k<7;++k){
  if(order[k]<0)continue;
  const int gx=x0+k*6*ps;
  for(int r=0;r<7;++r)for(int cc=0;cc<5;++cc)if(glyph[order[k]][r]&(0x10>>cc))rect(w,h,gx+cc*ps,y0+r*ps,ps,ps,c);
 }
}
static void frame(int w,int h,uint64_t ticks,unsigned look){
 if(w<1||h<1)return;if(w>max_w)w=max_w;if(h>max_h)h=max_h;
 if(!ready)setup();
 if(look==1)starfield(w,h);else if(look==2)clock_look(w,h,ticks);else if(look==3)logo(w,h,ticks);else waves(w,h,ticks);
 show(w,h);
}
extern "C" void app_event(){
 Mail* m=mail();
 if(m->type==PE_PAINT)frame(int(m->a),int(m->b),m->c,unsigned(m->d));
 m->ret=0;
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
