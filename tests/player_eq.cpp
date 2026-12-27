// Host test of the Player's equalizer (include/player_eq.hpp): what it does to a sound, a slider that moves while a song plays, the limiter, the meters.
#include "../include/player_eq.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <cstring>
#include <vector>
#include <functional>
#include <chrono>
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
constexpr unsigned total=128*1024,half=total/2;
static int16_t raws[total][2],outs[total][2];
struct Mem{static int16_t* raw(unsigned i){if(i>=total)std::abort();return raws[i];}static int16_t* out(unsigned i){if(i>=total)std::abort();return outs[i];}};
using Rings=peq::Rings<Mem,total>;
// Plays like kernel/hda.inc: two halves, one filled in pieces while the other plays. The "chip" reads `step` frames at a time.
struct Play{
 Rings q;std::function<void(uint64_t,int16_t&,int16_t&)> song;uint64_t at=0,left=0;std::vector<int16_t> heard;unsigned step=480;
 void fill(unsigned n,unsigned& f){for(unsigned i=0;i<n&&f<half;++i,++f){int16_t* o=q.next_raw();song(q.filled,o[0],o[1]);++q.filled;}q.make(n+16384);}
 unsigned f=0;bool busy=false;unsigned last=0;
 void begin(unsigned rate){std::memset(outs,0x55,sizeof outs);std::memset(raws,0x33,sizeof raws);q.begin(rate);f=0;fill(half,f);f=0;busy=true;last=0;at=0;heard.clear();}
 void run(uint64_t frames){
  for(uint64_t e=at+frames;at<e;){
   CHECK(at+step<=q.made);                                            // never reads what is not made
   for(unsigned i=0;i<step;++i,++at){heard.push_back(outs[at%total][0]);heard.push_back(outs[at%total][1]);}
   const unsigned now=(at%total)>=half;
   if(now!=last){if(busy&&f<half)fill(half,f);f=0;busy=true;last=now;}
   if(busy&&f<half)fill(16384,f);else q.make(32768);
  }}
};
static double level(const std::vector<int16_t>& h,size_t a,size_t n,double hz,double rate){
 double s=0,c=0;for(size_t i=0;i<n;++i){const double w=2*M_PI*hz*double(a+i)/rate,win=1-cos(2*M_PI*double(i)/double(n));s+=win*h[(a+i)*2]*sin(w);c+=win*h[(a+i)*2]*cos(w);}
 return 20*log10(2*sqrt(s*s+c*c)/double(n)+1e-9);}
static peq::Setting make(int a,int b,int c,int d,int e,int f,bool on=true){peq::Setting s{};int v[6]={a,b,c,d,e,f};for(int i=0;i<6;++i)s.db[i]=int8_t(v[i]);s.on=on;return s;}
int main(){
 {const auto s=make(-12,-3,0,1,7,12);CHECK(peq::unpack(peq::pack(s))==s);CHECK(peq::unpack(0x7f80ull).db[0]==-12&&peq::unpack(0x7f80ull).db[1]==12);}
 auto noise=[](uint64_t n,int16_t& l,int16_t& r){uint64_t x=(n+1)*0x9E3779B97F4A7C15ull;x^=x>>31;x*=0xBF58476D1CE4E5B9ull;x^=x>>29;l=int16_t(x);r=int16_t(x>>16);};
 // flat, and switched off with the sliders anywhere: every sample as it was
 for(auto s:{make(0,0,0,0,0,0),make(9,-9,3,4,5,6,false)}){
  static Play p;p.song=noise;p.q.set=s;p.begin(44100);p.run(480*900);bool same=true;for(uint64_t i=0;i<p.at;++i){int16_t l,r;noise(i,l,r);if(p.heard[i*2]!=l||p.heard[i*2+1]!=r)same=false;}CHECK(same);}
 // single tones come out as loud as the sliders say, at several speeds
 double worst=0;
 for(unsigned rate:{44100u,48000u,96000u,192000u,22050u})for(double hz:{40.,80.,130.,200.,500.,1250.,3150.,8000.,15000.}){
  if(hz>rate*.45)continue;
  const auto s=make(-4,-2,3,-6,5,-8);static Play p;p.q.set=s;p.song=[&](uint64_t n,int16_t& l,int16_t& r){l=r=int16_t(lrint(6000*sin(2*M_PI*hz*double(n)/rate)));};
  p.begin(rate);p.run(rate);const double got=level(p.heard,rate/4,rate/2,hz,rate)-20*log10(6000),want=peq::response(s,int(hz),rate)/100.;
  worst=std::max(worst,fabs(got-want));if(fabs(got-want)>.06)std::printf("%u %g: %.2f, should be %.2f\n",rate,hz,got,want);}
 CHECK(worst<.06);
 // each slider has most of its gain at the frequency on the screen
 for(int b=0;b<6;++b){auto s=make(0,0,0,0,0,0);s.db[b]=10;const int g=peq::response(s,peq::centre_hz[b],48000);std::printf("slider %d at +10: %.1f dB at %d Hz\n",b,g/100.,peq::centre_hz[b]);CHECK(g>=650&&g<=1010);}
 {std::printf("Beats Pill:");for(int hz:{40,80,125,200,300,500,1000})std::printf(" %d Hz %.1f,",hz,peq::response(make(-4,-2,0,0,0,0),hz,44100)/100.);std::puts("");}
 // the loudest music and every slider up: never over the top, and quiet music is left alone by the limiter
 {static Play p;p.q.set=make(12,12,12,12,12,12);p.song=noise;p.begin(48000);p.run(480*600);int top=0;for(int16_t v:p.heard)top=std::max(top,std::abs(int(v)));std::printf("loudest sample %d\n",top);CHECK(top<=32441&&top>25000);}
 {static Play p;p.q.set=make(12,12,12,12,12,12);p.song=[](uint64_t n,int16_t& l,int16_t& r){l=(n/200)%2?32767:-32768;r=n%997?0:32767;};p.begin(44100);p.run(480*600);int top=0;for(int16_t v:p.heard)top=std::max(top,std::abs(int(v)));CHECK(top<=32441);}
 {peq::Chain c;c.start(make(-12,-12,-12,-12,-12,-12),48000);int16_t l,r;for(int i=0;i<200000;++i)c.step(i%2?32767:-32768,32767,l,r);CHECK(std::abs(int(l))<=32441);}
 // a slider moves while a tone plays: no click (the slope never jumps), it is heard within a tenth of a second, also many times in a row and at the edges of the ring
 for(uint64_t when:{uint64_t(480),uint64_t(480*100),uint64_t(half-480),uint64_t(half),uint64_t(half+480*3),uint64_t(total-480),uint64_t(total),uint64_t(total*3+480*7)}){
  static Play p;const unsigned rate=48000;p.q.set=make(0,0,0,0,0,0);p.song=[](uint64_t n,int16_t& l,int16_t& r){l=r=int16_t(lrint(9000*sin(2*M_PI*200*double(n)/48000)));};
  when-=when%480;p.begin(rate);p.run(when);p.q.change(make(0,-10,0,0,0,0),true,unsigned(p.at%total),32768);p.run(480*100);
  for(int g=-9;g<=0;++g){p.q.change(make(0,g,0,0,0,0),true,unsigned(p.at%total),32768);p.run(480*2);}
  p.q.change(make(0,-10,0,0,0,0),true,unsigned(p.at%total),32768);p.run(480*30);p.q.change(make(0,-10,0,0,0,0,false),true,unsigned(p.at%total),32768);p.run(480*400);
  const double w=2*M_PI*200/48000,most=9000*w*w*2.2;double jump=0;
  for(size_t i=2;i*2<p.heard.size();++i)jump=std::max(jump,fabs(double(p.heard[i*2])-2*p.heard[i*2-2]+p.heard[i*2-4]));
  if(jump>most+6)std::printf("at %llu: a jump of %.1f (%.1f allowed)\n",(unsigned long long)when,jump,most+6);
  CHECK(jump<=most+6);
  const double before=when>=4800?level(p.heard,when-4800,4800,200,48000):20*log10(9000),after=level(p.heard,when+4800,9600,200,48000);
  CHECK(fabs(before-20*log10(9000))<.1&&fabs(after-before+10)<.15);
  int16_t l,r;p.song(p.at-1,l,r);CHECK(p.heard.back()==r);              // off again: the song itself
 }
 // paused, a slider moves, on again
 {static Play p;p.q.set=make(0,0,0,0,0,0);p.song=noise;p.begin(48000);p.run(48000);for(int i=1;i<12;++i)p.q.change(make(-i,0,0,0,0,i),true,unsigned(p.at%total),32768);p.run(480*500);CHECK(p.q.made<=p.q.filled);}
 // the meters: a tone shows in its own part, and nothing shows when nothing plays
 for(int b=0;b<6;++b){
  static Play p;p.q.set=make(0,0,0,0,0,0);const int hz=peq::centre_hz[b];p.song=[&](uint64_t n,int16_t& l,int16_t& r){l=r=int16_t(lrint(16384*sin(2*M_PI*hz*double(n)/44100)));};
  p.begin(44100);p.run(44100);p.q.meters(true,unsigned(p.at%total));p.run(4800);const uint64_t m=p.q.meters(true,unsigned(p.at%total));
  int best=0;for(int k=0;k<6;++k)if(((m>>(8*k))&255)>((m>>(8*best))&255))best=k;
  CHECK(best==b);const int v=int((m>>(8*b))&255);CHECK(v>=118&&v<=121);  // half of full scale: -6 dB, 120 of 132
 }
 {Rings q{};CHECK(q.meters(false,0)==0);}
 // how long the work takes: a second of music, and a slider that moves
 {static Play p;p.q.set=make(1,2,3,4,5,6);p.song=noise;p.begin(48000);auto t=std::chrono::steady_clock::now();for(int i=0;i<20;++i)p.q.change(make(i%12,2,3,4,5,6),true,0,32768);const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count()/20;std::printf("a slider's step takes %.2f ms here\n",ms);}
 std::printf(fails?"player eq: %d FAILED\n":"player eq: all passed\n",fails);return fails?1:0;
}
