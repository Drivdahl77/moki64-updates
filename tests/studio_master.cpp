// Host tests for Moki Studio's mastering chain (apps/studio/master.hpp), against floating point.
// Build: g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/studio_master.cpp -o build/studio-master
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <chrono>
#include <vector>
#include "../apps/studio/master.hpp"
using namespace studio::mfx;
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
#define NEAR(a,b,tol) do{++checks;const double _a=(a),_b=(b);if(!(std::fabs(_a-_b)<=(tol))){fprintf(stderr,"FAILED line %d: %s = %g, want %g (+-%g)\n",__LINE__,#a,_a,_b,double(tol));exit(1);}}while(0)

// ---- the floating-point reference ---------------------------------------------------------------------
struct D{double b0,b1,b2,a1,a2;};
static D ref(Shape t,double f,double q,double g){
 const double w=2*M_PI*f/48000,c=cos(w),s=sin(w),al=s/(2*q),A=pow(10,g/40);
 double b0=1,b1=0,b2=0,a0=1,a1=0,a2=0;
 switch(t){
 case LOWPASS:b0=(1-c)/2;b1=1-c;b2=b0;a0=1+al;a1=-2*c;a2=1-al;break;
 case HIGHPASS:b0=(1+c)/2;b1=-(1+c);b2=b0;a0=1+al;a1=-2*c;a2=1-al;break;
 case ALLPASS:b0=1-al;b1=-2*c;b2=1+al;a0=1+al;a1=-2*c;a2=1-al;break;
 case BANDPASS:b0=al;b1=0;b2=-al;a0=1+al;a1=-2*c;a2=1-al;break;          // 0.32.0 (the analyzer)
 case PEAK:b0=1+al*A;b1=-2*c;b2=1-al*A;a0=1+al/A;a1=-2*c;a2=1-al/A;break;
 case LOWSHELF:case HIGHSHELF:{const double k=2*sqrt(A)*s/2*sqrt(2.0);
  if(t==LOWSHELF){b0=A*((A+1)-(A-1)*c+k);b1=2*A*((A-1)-(A+1)*c);b2=A*((A+1)-(A-1)*c-k);a0=(A+1)+(A-1)*c+k;a1=-2*((A-1)+(A+1)*c);a2=(A+1)+(A-1)*c-k;}
  else{b0=A*((A+1)+(A-1)*c+k);b1=-2*A*((A-1)+(A+1)*c);b2=A*((A+1)+(A-1)*c-k);a0=(A+1)-(A-1)*c+k;a1=2*((A-1)-(A+1)*c);a2=(A+1)-(A-1)*c-k;}
  break;}
 }
 return {b0/a0,b1/a0,b2/a0,a1/a0,a2/a0};
}
static double resp_db(const D& d,double f){
 const double w=2*M_PI*f/48000;
 const double nr=d.b0+d.b1*cos(w)+d.b2*cos(2*w),ni=-d.b1*sin(w)-d.b2*sin(2*w);
 const double dr=1+d.a1*cos(w)+d.a2*cos(2*w),di=-d.a1*sin(w)-d.a2*sin(2*w);
 return 10*log10((nr*nr+ni*ni)/(dr*dr+di*di));
}
// Steady-state gain of a processing function at frequency f (dB), measured with a sine.
template<class F> static double sine_gain(F f,double hz,double amp=0.25,int settle=48000,int measure=48000){
 double in=0,out=0;
 for(int n=0;n<settle+measure;++n){
  const double x=amp*sin(2*M_PI*hz*n/48000);
  const int32_t q=int32_t(lround(x*full));
  const int32_t y=f(q);
  if(n>=settle){in+=double(q)*q;out+=double(y)*y;}
 }
 return 10*log10(out/in);
}
static Mastering chain;   // big: keep it off the stack, and zero like the kernel's

int main(){
 // ---- maths ------------------------------------------------------------------------------------------
 for(double x=0;x<=M_PI/2;x+=0.01){NEAR(double(sin56(int64_t(x*double(one56))))/double(one56),sin(x),1e-12);}
 for(int hz:{1,20,30,100,1000,10000,20000}){int64_t s,c;sincos56(hz,s,c);const double w=2*M_PI*hz/48000;
  NEAR(double(s)/double(one56),sin(w),1e-12);NEAR(double(one56-c)/double(one56),2*pow(sin(w/2),2),2*pow(sin(w/2),2)*1e-9+1e-17);}
 for(int t=-240;t<=240;t+=5){NEAR(double(db_a56(t))/double(one56),pow(10,t/400.0),1e-12);NEAR(double(db_lin56(t))/double(one56),pow(10,t/200.0),1e-12);}
 for(uint64_t v:{1ull,2ull,3ull,1000ull,65535ull,1ull<<23,123456789ull,(1ull<<62)+12345}){NEAR(log2q16(v)/65536.0,log2(double(v)),5e-5);}
 for(int x=-20*65536;x<=65536;x+=777){NEAR(double(pow2q16(x))/double(1<<30),pow(2,x/65536.0),pow(2,x/65536.0)*3e-6+1e-9);}
 NEAR(l2_to_db(db_to_l2(-123)),-123,0);NEAR(db_to_l2(60)/65536.0,6.0/6.0206,1e-4);
 // ---- filter design against the cookbook in floating point ----------------------------------------------
 {double worst=0;
  for(Shape t:{LOWPASS,HIGHPASS,PEAK,LOWSHELF,HIGHSHELF,BANDPASS})for(int f:{20,30,80,250,1000,3400,12000,18000})for(int g:{-120,-35,0,25,120})for(int q:{3,7,14,40,43,80}){
   if((t==LOWPASS||t==HIGHPASS)&&(g||q!=7))continue;
   if(t==BANDPASS&&g)continue;                                     // 0.32.0: no gain
   const bool bw=t==LOWPASS||t==HIGHPASS;
   const Bq b=design(t,f,bw?butterworth:q,g);const D d=ref(t,f,bw?M_SQRT1_2:q/10.0,g/10.0);
   if(!b.active){CHECK(g==0);continue;}
   NEAR(b.b0/268435456.0,d.b0,3e-8);NEAR(b.b1/268435456.0,d.b1,3e-8);NEAR(b.b2/268435456.0,d.b2,3e-8);NEAR(b.a1/268435456.0,d.a1,3e-8);NEAR(b.a2/268435456.0,d.a2,3e-8);
   for(int k=0;k<40;++k){const double fr=20*pow(1000.0,k/39.0);const double want=resp_db(d,int64_t(fr));const double e=std::fabs(bq_db100(b,int64_t(fr))/100.0-want)/(want<-60?10:1);if(e>worst)worst=e;}
  }
  printf("filter design: coefficients within 3e-8; drawn curve within %.3f dB (a tenth of that below -60 dB)\n",worst);CHECK(worst<0.05);}
 // the filters themselves, run on sines: the gain they give is what the design says
 for(int f:{30,100,1000,8000}){
  const Bq b=design(PEAK,1000,10,60);BqState st{};
  NEAR(sine_gain([&](int32_t x){return run(b,st,x);},f),resp_db(ref(PEAK,1000,1,6),f),0.01);
  const Bq h=design(HIGHPASS,30,butterworth);BqState s2{};
  NEAR(sine_gain([&](int32_t x){return run(h,s2,x);},f),resp_db(ref(HIGHPASS,30,M_SQRT1_2,0),f),0.01);
 }
 // a 20 Hz low cut leaves quiet signals clean: the error feedback keeps its noise down
 {const Bq h=design(HIGHPASS,20,butterworth);BqState st{};double err=0;D d=ref(HIGHPASS,20,M_SQRT1_2,0);double x1=0,x2=0,y1=0,y2=0;
  for(int n=0;n<96000;++n){const int32_t x=int32_t(lround(256*100*sin(2*M_PI*440*n/48000)));const int32_t y=run(h,st,x);
   const double yd=d.b0*x+d.b1*x1+d.b2*x2-d.a1*y1-d.a2*y2;x2=x1;x1=x;y2=y1;y1=yd;if(n>48000)err=std::max(err,std::fabs(y-yd));}
  printf("20 Hz low cut: worst difference from floating point %.2f (in 1/256 of a 16-bit step)\n",err);CHECK(err<16);}   // under 1/16 of a 16-bit step
 // ---- settings, presets -------------------------------------------------------------------------------------
 {Settings s;s.neutral();CHECK(value(P_INPUT,s.v[P_INPUT])==0&&value(P_LOWCUT,s.v[P_LOWCUT])==0&&value(eq_param(2,1),s.v[eq_param(2,1)])==0);
  CHECK(value(eq_param(0,0),s.v[eq_param(0,0)])==80&&value(eq_param(1,0),s.v[eq_param(1,0)])==254&&value(eq_param(2,0),s.v[eq_param(2,0)])==1016&&value(eq_param(4,0),s.v[eq_param(4,0)])==12178);
  CHECK(step_hz(0)==20&&step_hz(12)==40&&step_hz(120)==20480);
  CHECK(value(P_XLOW,s.v[P_XLOW])==202&&value(P_XHIGH,s.v[P_XHIGH])==3225&&value(P_CEIL,s.v[P_CEIL])==-10&&value(P_LGAIN,s.v[P_LGAIN])==0);
  for(int p=0;p<P_COUNT;++p){const Info& in=info(p);CHECK(in.count>0&&in.def<in.count&&in.name);for(int i=0;i<in.count;++i)CHECK(index_of(p,value(p,i))==i||in.kind==K_HZ);}
  for(int n=0;n<preset_count;++n){Settings t;t.neutral();t.on=true;t.target=5;apply_preset(t,n);CHECK(t.on&&t.target==5&&presets()[n].name&&presets()[n].about);}
  apply_preset(s,2);CHECK(value(eq_param(0,1),s.v[eq_param(0,1)])==15&&value(comp_param(1,1),s.v[comp_param(1,1)])==25&&value(P_LGAIN,s.v[P_LGAIN])==50&&value(P_WIDTH,s.v[P_WIDTH])==110);
  s.defaults();CHECK(!s.on&&s.target==3&&value(P_LGAIN,s.v[P_LGAIN])==30);}
 // ---- the chain ------------------------------------------------------------------------------------------------
 auto flat=[&](){chain.init();chain.set.neutral();chain.set.on=true;chain.set.lim_on=false;chain.changed=true;chain.reset();};
 auto through=[&](int32_t x){int32_t l=x,r=x;chain.process(l,r);return l;};
 // everything neutral (limiter off): the crossover bands add back up to flat
 flat();
 {double worst=0;for(double f:{25.0,60.0,150.0,200.0,300.0,1000.0,2500.0,3200.0,4500.0,10000.0,16000.0}){flat();const double g=sine_gain(through,f,0.25,9600,24000);worst=std::max(worst,std::fabs(g));}
  printf("neutral chain (EQ, 3 bands, width): flat within %.4f dB from 25 Hz to 16 kHz\n",worst);CHECK(worst<0.02);}
 // the EQ in the chain does what its curve says
 flat();chain.set.v[eq_param(2,1)]=uint8_t(index_of(eq_param(2,1),60));chain.set.v[eq_param(4,1)]=uint8_t(index_of(eq_param(4,1),-45));chain.changed=true;
 for(double f:{100.0,1000.0,5000.0,15000.0}){chain.reset();const double want=chain.eq_db100(int64_t(f))/100.0;NEAR(sine_gain(through,f,0.1,9600,24000),want,0.05);}
 // the compressor: a steady tone 12 dB over a 4:1 threshold comes out 9 dB down (plus makeup)
 flat();
 for(int b=0;b<3;++b){chain.set.v[comp_param(b,0)]=uint8_t(index_of(comp_param(b,0),-240));chain.set.v[comp_param(b,1)]=uint8_t(index_of(comp_param(b,1),40));chain.set.v[comp_param(b,4)]=uint8_t(index_of(comp_param(b,4),20));}
 chain.changed=true;
 for(double f:{80.0,1000.0,8000.0}){
  chain.reset();const double amp=pow(10,-12/20.0);   // peak -12 dB: 12 dB over -24
  const double g=sine_gain(through,f,amp,48000,24000);
  printf("comp %g Hz: gain %.2f dB, reduction %.2f dB\n",f,g,l2_to_db(int32_t(chain.gr[f<200?0:f<3000?1:2]>>16))/10.0);
  // 12 dB over at 4:1 is 3 over: 9 dB of reduction (a little less on a wave's way between peaks),
  // then +2 dB of makeup; the other bands' share of the tone is not reduced, which adds a little
  const double red=l2_to_db(int32_t(chain.gr[f<200?0:f<3000?1:2]>>16))/10.0;
  // (at 8 kHz the samples miss the top of each wave by up to 1.2 dB, so the level reads a little low)
  NEAR(red,8.7,0.6);NEAR(g,2-red,0.5);
 }
 // below the threshold (and the knee) nothing happens but the makeup
 chain.reset();NEAR(sine_gain(through,1000,pow(10,-36/20.0),24000,24000),2,0.05);
 // solo: only that band is heard
 chain.set.solo=0;chain.reset();CHECK(sine_gain(through,8000,0.01,24000,24000)<-40);chain.set.solo=-1;
 // width: 0 % is mono, 200 % doubles the difference
 flat();chain.set.v[P_WIDTH]=0;chain.changed=true;{int32_t l=1000000,r=-200000;chain.process(l,r);for(int i=0;i<200;++i){l=300000*(i%7);r=-50000*(i%5);chain.process(l,r);CHECK(l==r);}}
 // ---- the limiter: never over the ceiling, and late by exactly its lookahead --------------------------------------
 flat();chain.set.lim_on=true;chain.set.v[P_LGAIN]=uint8_t(index_of(P_LGAIN,120));chain.set.v[P_CEIL]=uint8_t(index_of(P_CEIL,-10));chain.changed=true;chain.reset();
 {uint32_t r=1;int32_t top=0;const int32_t ceil=int32_t(lround(pow(10,-0.05)*(full-1)));
  for(int n=0;n<480000;++n){r=r*1103515245+12345;const int32_t x=int32_t(((r>>8)%(2*full))-full)/((n/48000)%4+1);int32_t a=x,b=-x/2;chain.process(a,b);top=std::max(top,std::max(std::abs(a),std::abs(b)));}
  printf("limiter, 10 s of noise driven 12 dB over: loudest out %d, ceiling %d\n",top,ceil);CHECK(top<=ceil&&top>ceil*9/10);}
 {chain.set.v[P_LGAIN]=0;chain.changed=true;chain.reset();int at=-1;
  for(int n=0;n<300;++n){int32_t a=n==10?full/4:0,b=0;chain.process(a,b);if(a&&at<0)at=n;}
  CHECK(at==10+Mastering::latency());}
 // a sine 6 dB over the ceiling comes out just under it, without distortion to speak of
 {chain.set.v[P_LGAIN]=uint8_t(index_of(P_LGAIN,60));chain.set.v[P_LREL]=uint8_t(index_of(P_LREL,300));chain.changed=true;chain.reset();
  int32_t top=0;for(int n=0;n<96000;++n){int32_t a=int32_t(lround(0.89*full*sin(2*M_PI*1000*n/48000))),b=a;chain.process(a,b);if(n>48000)top=std::max(top,std::abs(a));}
  NEAR(20*log10(double(top)/full),-1.0,0.15);}
 // ---- loudness, by the book (EBU Tech 3341): a stereo 1 kHz sine at -23 dBFS is -23.0 LUFS ---------------------
 {Loudness L;L.reset();
  for(int n=0;n<48000*20;++n){const int32_t x=int32_t(lround(pow(10,-23/20.0)*full*sin(2*M_PI*1000*n/48000)));L.add(x,x);}
  NEAR(L.momentary/10.0,-23,0.1);NEAR(L.short_term/10.0,-23,0.1);NEAR(L.integrated()/10.0,-23,0.1);
  // and 20 s at -23 then 20 s at -36 then silence: gating gives the EBU figure
  L.reset();
  for(int n=0;n<48000*20;++n){const int32_t x=int32_t(lround(pow(10,-36/20.0)*full*sin(2*M_PI*1000*n/48000)));L.add(x,x);}
  for(int n=0;n<48000*60;++n){const int32_t x=int32_t(lround(pow(10,-23/20.0)*full*sin(2*M_PI*1000*n/48000)));L.add(x,x);}
  for(int n=0;n<48000*20;++n){const int32_t x=int32_t(lround(pow(10,-36/20.0)*full*sin(2*M_PI*1000*n/48000)));L.add(x,x);}
  for(int n=0;n<48000*10;++n)L.add(0,0);
  NEAR(L.integrated()/10.0,-23,0.15);                // the -36 parts are gated out (Tech 3341 test 3)
  // K-weighting: a 100 Hz and a 10 kHz tone against the floating-point filter
  for(double f:{100.0,10000.0}){L.reset();for(int n=0;n<48000*5;++n){const int32_t x=int32_t(lround(0.1*full*sin(2*M_PI*f*n/48000)));L.add(x,0);}
   const D k1={1.53512485958697,-2.69169618940638,1.19839281085285,-1.69065929318241,0.73248077421585},k2={1,-2,1,-1.99004745483398,0.99007225036621};
   NEAR(L.momentary/10.0,-0.691+10*log10(0.005)+resp_db(k1,f)+resp_db(k2,f),0.1);}}
 // ---- dither ----------------------------------------------------------------------------------------------------
 {chain.set.dither=true;double sum=0;int lo=0,hi=0;for(int i=0;i<100000;++i){const int16_t v=chain.out16(1000*256+64);sum+=v;if(v<lo||!lo)lo=v;if(v>hi)hi=v;}
  NEAR(sum/100000,1000.25,0.02);CHECK(lo>=999&&hi<=1002);
  chain.set.dither=false;CHECK(chain.out16(1000*256+127)==1000&&chain.out16(1000*256+128)==1001&&chain.out16(-1000*256-129)==-1001&&chain.out16(full*2)==32767&&chain.out16(-full*2)==-32768);}
 // ---- speed --------------------------------------------------------------------------------------------------------
 {chain.init();chain.set.on=true;apply_preset(chain.set,5);chain.changed=true;chain.reset();
  const auto t0=std::chrono::steady_clock::now();int64_t sink=0;
  for(int n=0;n<48000*10;++n){int32_t a=int32_t(lround(0.5*full*sin(n*0.05))),b=-a/3;chain.process(a,b);chain.measure(a,b);sink+=a;}
  const double s=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
  printf("speed: 10 s of stereo through the whole chain in %.3f s (%.0fx real time)%s\n",s,10/s,sink?"":" ");}
 printf("Mastering tests passed: %u checks\n",checks);
}
