// Moki Studio 0.33.2: auto-tune's sound side (0.33.0 had a note editor here).
//
//   listen()     finds the pitch of a single voice every 256 frames (5.3 ms), with YIN on a copy
//                taken down to 12 kHz;
//   make_tune()  works out how far to move each reading: toward the nearest note of the key, by
//                `strength`, and only as fast as `speed` allows (slow keeps slides and vibrato,
//                fast is the robot sound);
//   render()     re-sings a stretch at those pitches by PSOLA: short pieces of the voice, one or
//                two periods long, laid down closer together (higher) or further apart (lower).
//                The pieces keep the voice's own colour, so it does not sound like a chipmunk;
//   guess_key()  which key the singing fits best (Krumhansl-Kessler profiles).
//
// Whole numbers only (MOKI 64's kernel has no floating point). Pitches are in cents, MIDI style:
// 6900 is A4 = 440 Hz, 6000 is middle C; 0 means no pitch (silence, breath, an "s").
#pragma once
#include <stdint.h>
#include "master.hpp"

namespace studio {
namespace pitch {
constexpr uint32_t hop=256;                   // frames per pitch reading
constexpr uint32_t max_hops=48000u*600u/hop+2;
constexpr int min_cents=3100,max_cents=8300;  // G1 (49 Hz) .. B5 (988 Hz): voices and most instruments
constexpr uint32_t max_note_frames=48000*8;   // render works 8 s at a time (with a little to spare)

// cents of a frequency given in 1/256 Hz
inline int32_t cents_of(uint64_t hz256){return 6900+int32_t(int64_t(mfx::log2q16(hz256)-mfx::log2q16(uint64_t(440)<<8))*1200/65536);}
// frames per period at 48 kHz, Q8, for a pitch in cents
inline uint32_t period_q8(int32_t cents){
 // 48000/440 * 2^((6900-cents)/1200)
 int32_t x=int32_t(int64_t(6900-cents)*65536/1200);
 int64_t g=int64_t(1)<<30;                      // 2^(x/65536) in 2.30, in steps pow2q16 can take (<= one doubling at a time)
 while(x>65536){g<<=1;x-=65536;}
 g=x<-30*65536?0:int64_t((mfx::i128(g)*mfx::pow2q16(x))>>30);
 return uint32_t((int64_t(48000)*256/440*g)>>30);
}
// 2^(cents/1200) as a 2.30 ratio, for |cents| <= 1200
inline int64_t ratio_q30(int32_t cents){if(cents>1200)cents=1200;if(cents<-1200)cents=-1200;return mfx::pow2q16(int32_t(int64_t(cents)*65536/1200));}

// YIN on x[0 .. W+T): the pitch in cents (0 for none: too quiet, no clear period, out of range).
// diff needs T+2 entries. Used by auto-tune (every reading of a track) and the tuner (live).
inline int32_t yin(const int32_t* x,int64_t* diff,int W,int T,int64_t quiet){
 int64_t energy=0;for(int i=0;i<W;++i)energy+=int64_t(x[i])*x[i];
 if(energy<=quiet)return 0;                    // loud enough to have a pitch?
 // the difference, then the cumulative-mean normalised difference; the first dip under 0.12
 int64_t run=0;int best=-1;
 diff[0]=0;
 for(int tau=1;tau<=T;++tau){int64_t d=0;for(int j=0;j<W;++j){const int64_t e=x[j]-x[j+tau];d+=e*e;}diff[tau]=d;}
 for(int tau=1;tau<=T&&best<0;++tau){run+=diff[tau];if(tau>=12&&run&&diff[tau]*tau*100<run*12)best=tau;}
 if(best<0)return 0;
 while(best<T&&diff[best+1]<diff[best])++best;      // down to the bottom of the dip
 // a parabola through the three around it, for a fraction of a sample
 int64_t num=0,den=1;
 if(best>1&&best<T){num=diff[best-1]-diff[best+1];den=2*(diff[best-1]-2*diff[best]+diff[best+1]);}
 int64_t tau256=int64_t(best)*256+(den>0?num*256/den:0);
 if(tau256<12*256)tau256=12*256;
 const int32_t c=cents_of(uint64_t(12000*256)*256/uint64_t(tau256));
 return c<min_cents||c>max_cents?0:c;
}

// 0.34.0: the tuner. feed() takes the input as it comes (48 kHz); now() says the pitch of the last
// 43 ms in cents (0: none), steadied over the last five readings.
struct Tuner {
 int32_t ring[1024];uint32_t made;int32_t sub,acc_n;mfx::BqState s1,s2;mfx::Bq lp;bool ready;
 int32_t last[5];int filled;int64_t diff[260];int32_t x[512];
 void reset(){made=0;sub=0;acc_n=0;s1={};s2={};lp=mfx::design(mfx::LOWPASS,2500,mfx::butterworth);ready=true;filled=0;for(auto& v:last)v=0;}
 void feed(int16_t in){
  if(!ready)reset();
  const int32_t y=mfx::run(lp,s2,mfx::run(lp,s1,int32_t(in)<<8));
  if(++acc_n>=4){acc_n=0;ring[made&1023]=y>>8;++made;}
 }
 // One reading from the newest 510 samples at 12 kHz (call it about 20 times a second).
 int32_t read(){
  if(!ready)reset();
  if(made<512)return 0;
  for(int i=0;i<510;++i)x[i]=ring[(made-510+uint32_t(i))&1023];
  const int32_t c=yin(x,diff,300,210,int64_t(300)*40*40);   // the tuner listens to quieter strings than auto-tune
  for(int i=4;i>0;--i){last[i]=last[i-1];}
  last[0]=c;
  if(filled<5)++filled;
  // the middle of the five (ignoring silences): one wrong reading cannot move the needle
  int32_t v[5];int n=0;for(int i=0;i<filled;++i)if(last[i])v[n++]=last[i];
  if(n<3)return n&&last[0]?last[0]:0;
  for(int i=1;i<n;++i)for(int j=i;j>0&&v[j-1]>v[j];--j){const int32_t t=v[j];v[j]=v[j-1];v[j-1]=t;}
  return v[n/2];
 }
};

struct Editor {
 // what was heard
 uint32_t hops,first;                          // readings, and the frame of reading 0
 int16_t cents[max_hops];
 int16_t tune[max_hops];                       // how far each reading is moved, in cents (make_tune)
 // work space
 int32_t low[2048];int64_t diff[260];
 int64_t acc[max_note_frames+48000];int32_t wsum[max_note_frames+48000];
 uint16_t hann[1025];bool hann_ok;

 // ---- hearing ----------------------------------------------------------------------------------------
 // `get(f)` gives frame f of the voice; `frames` how many there are.
 template<class Get> void listen(Get get,uint32_t frames){
  hops=frames/hop+1;if(hops>max_hops)hops=max_hops;first=0;
  for(uint32_t h=0;h<hops;++h)tune[h]=0;
  // down to 12 kHz through two 2.5 kHz low-pass stages (aliases would fool the pitch finder)
  mfx::Bq lp=mfx::design(mfx::LOWPASS,2500,mfx::butterworth);mfx::BqState s1{},s2{};
  const int W=300,T=210;                        // window and longest period, at 12 kHz (57 Hz)
  // a ring of the 12 kHz signal: reading h looks at frames h*hop .. h*hop + 4*(W+T)
  static int32_t ring[1<<14];uint32_t made=0;  // 12 kHz samples made so far
  auto make_until=[&](uint32_t n12){
   while(made<n12){
    int32_t y=0;
    for(int k=0;k<4;++k){const uint32_t f=made*4+uint32_t(k);const int32_t x=f<frames?int32_t(get(f))<<8:0;y=mfx::run(lp,s2,mfx::run(lp,s1,x));}
    ring[made&((1<<14)-1)]=y>>8;++made;
   }
  };
  int32_t prev=0,prev2=0;
  for(uint32_t h=0;h<hops;++h){
   const uint32_t s=h*hop/4;                    // reading h centred at frame h*hop: its window starts a little before
   const uint32_t start=s>uint32_t((W+T)/2)?s-uint32_t((W+T)/2):0;
   make_until(start+uint32_t(W+T)+1);
   const int32_t* x=low;
   for(int i=0;i<W+T;++i)low[i]=ring[(start+uint32_t(i))&((1<<14)-1)];
   const int32_t c=yin(x,diff,W,T,int64_t(W)*80*80);
   cents[h]=int16_t(c);
   // a median of three takes out single wrong readings (octave slips)
   if(h>=2){int32_t a=prev2,b=prev,d=c;if(a&&b&&d){int32_t m=a>b?(b>d?b:(a>d?d:a)):(a>d?a:(b>d?d:b));cents[h-1]=int16_t(m);}}
   prev2=prev;prev=c;
  }
 }
 // ---- tuning ----------------------------------------------------------------------------------------
 // Scales: 0 major, 1 (natural) minor, 2 every note.
 static bool in_scale(int32_t note,int key,int scale){
  static const bool major[12]={1,0,1,0,1,1,0,1,0,1,0,1},minor[12]={1,0,1,1,0,1,0,1,1,0,1,0};
  if(scale==2)return true;
  const int i=((int(note)-key)%12+12)%12;
  return scale==1?minor[i]:major[i];
 }
 // The nearest note of the scale to a pitch, in cents (a whole number of 100s).
 static int32_t nearest(int32_t c,int key,int scale){
  const int32_t n=(c+50)/100;int32_t best=n*100;int32_t bd=1<<30;
  for(int32_t m=n-2;m<=n+2;++m)if(in_scale(m,key,scale)){const int32_t d=c>m*100?c-m*100:m*100-c;if(d<bd){bd=d;best=m*100;}}
  return best;
 }
 // Speed 0..100 as a time to get there: 100 at once (the robot), 50 is 100 ms, 0 is 400 ms.
 static uint32_t speed_ms(int speed){const int s=100-(speed<0?0:speed>100?100:speed);return uint32_t(400*s*s/10000);}
 // tune[h] for readings h0..h1-1 (0 elsewhere): each voiced reading pulled `strength` % of the way
 // to its note, the pull following at `speed`. A note is kept until the voice is 65 cents away from
 // it (so vibrato around the half-way point does not flip between two notes).
 void make_tune(int key,int scale,int speed,int strength,uint32_t h0,uint32_t h1){
  if(h1>hops)h1=hops;
  for(uint32_t h=0;h<hops;++h)tune[h]=0;
  // the pull moves this share (Q16) of the way each reading: 5.33 ms against the time it should take
  const uint32_t t=speed_ms(speed);
  const int64_t alpha=t?int64_t(65536)*256/(256+int64_t(t)*48):65536;
  int64_t s=0;int32_t target=0;int quiet=0;
  for(uint32_t h=h0;h<h1;++h){
   const int32_t c=cents[h];int64_t want=0;
   if(c){
    quiet=0;
    if(!target||c-target>65||target-c>65)target=nearest(c,key,scale);
    want=int64_t(target-c)*strength/100;
   }else if(++quiet>=3)target=0;                // a breath: the next note chooses afresh
   s+=((want<<16)-s)*alpha>>16;
   const int64_t v=s>>16;tune[h]=int16_t(v>1200?1200:v<-1200?-1200:v);
  }
 }
 // Which key the readings h0..h1 fit best. Each voiced reading counts for its note; the counts are
 // compared with how much each note belongs in each major and minor key.
 bool guess_key(uint32_t h0,uint32_t h1,int& key,int& scale)const{
  if(h1>hops)h1=hops;
  int64_t count[12]{};int64_t n=0;
  for(uint32_t h=h0;h<h1;++h)if(cents[h]){++count[((cents[h]+50)/100)%12];++n;}
  if(n<20)return false;
  static const int prof[2][12]={{635,223,348,233,438,409,252,519,239,366,229,288},{633,268,352,538,260,353,254,475,398,269,334,317}};
  int64_t best=-(int64_t(1)<<62);
  for(int sc=0;sc<2;++sc){
   int sum=0;for(int i=0;i<12;++i)sum+=prof[sc][i];
   for(int k=0;k<12;++k){
    int64_t score=0;for(int i=0;i<12;++i)score+=count[i]*(prof[sc][((i-k)%12+12)%12]*12-sum);
    if(score>best){best=score;key=k;scale=sc;}
   }
  }
  return true;
 }
 // The pitch ratio wanted at reading h.
 int64_t ratio_at(uint32_t h)const{return tune[h]?ratio_q30(tune[h]):int64_t(1)<<30;}
 // ---- singing ---------------------------------------------------------------------------------------
 void make_hann(){
  // sin^2(pi i / 1024) in Q15, i = 0..1024
  for(int i=0;i<=1024;++i){const int j=i<=512?i:1024-i;const int64_t s=mfx::sin56(mfx::pi56/1024*j);hann[i]=uint16_t(mfx::mul56(s,s)>>41);}
  hann_ok=true;
 }
 // Frames a..b-1, at the pitches the notes now want, into out[0..b-a). get(f) gives the original.
 template<class Get> bool render(Get get,uint32_t frames,uint32_t a,uint32_t b,int16_t* out,bool fade_in=true,bool fade_out=true){
  if(!hann_ok)make_hann();
  if(b<=a)return true;
  const uint32_t n=b-a;
  if(n>max_note_frames+48000)return false;
  for(uint32_t i=0;i<n;++i){acc[i]=0;wsum[i]=0;}
  // analysis marks: one period apart where there is pitch, 5 ms apart where there is none
  auto period_at=[&](uint32_t f)->uint32_t{const uint32_t h=f/hop<hops?f/hop:hops-1;return cents[h]?period_q8(cents[h])>>8:240;};
  // synthesis marks, from a little before a to a little after b
  uint32_t ts=a>960?a-960:0;
  uint32_t ta=ts;                               // the analysis mark it takes its piece from
  while(ts<b+960){
   const uint32_t P=period_at(ta);
   const int64_t r=ratio_at(ts/hop<hops?ts/hop:hops-1);
   // the piece: 2P frames around ta, under a Hann window, laid down around ts
   const uint32_t len=2*P;
   for(uint32_t j=0;j<len;++j){
    const int64_t src=int64_t(ta)-int64_t(P)+int64_t(j),dst=int64_t(ts)-int64_t(P)+int64_t(j);
    if(dst<int64_t(a)||dst>=int64_t(b))continue;
    const int32_t w=hann[j*1024/len];
    const int32_t x=src>=0&&src<int64_t(frames)?get(uint32_t(src)):0;
    acc[dst-a]+=int64_t(x)*w;wsum[dst-a]+=w;
   }
   // the next synthesis mark is one (changed) period on; the analysis mark follows the clock,
   // stepping by its own periods to the one nearest the synthesis time
   const uint32_t step=uint32_t((int64_t(P)<<30)/r);ts+=step?step:1;
   while(ta+period_at(ta)/2<ts)ta+=period_at(ta);
  }
  for(uint32_t i=0;i<n;++i){
   int64_t y=wsum[i]>2000?acc[i]/wsum[i]:get(a+i);
   out[i]=int16_t(y>32767?32767:y<-32768?-32768:y);
  }
  // fade in and out of the original over 5 ms at both ends, so the seams do not click
  const uint32_t fade=240<n/2?240:n/2;
  for(uint32_t i=0;i<fade;++i){
   const int32_t o1=get(a+i),o2=get(b-1-i);
   if(fade_in)out[i]=int16_t((int32_t(out[i])*int32_t(i)+o1*int32_t(fade-i))/int32_t(fade));
   if(fade_out)out[n-1-i]=int16_t((int32_t(out[n-1-i])*int32_t(i)+o2*int32_t(fade-i))/int32_t(fade));
  }
  return true;
 }
};
}  // namespace pitch
}  // namespace studio
