// Moki Studio 0.34.0: the drum machine.
//
//   Kit    eight drum sounds: built in (made here from sine waves, square waves and noise when
//          Studio starts, like an '80s drum machine) or your own WAV file for any of them.
//   Part   the song's drums: a style (Rock, Pop, Ballad, Shuffle...), its three one-bar patterns
//          (the beat, a fill and an ending) on a 16-step grid you can change, which bars they
//          play, how loud, how much swing, and a "human feel" that moves each hit a little.
//   render adds the drums for any stretch of the song to a stereo buffer. It works out every hit
//          from the song position alone (no state), so playing, looping, jumping about and Mix
//          down all hear the same drums.
//
// Whole numbers only (MOKI 64's kernel has no floating point). Everything here starts as zero (the
// engine's big objects must, so the kernel keeps them out of its image): Part::reset() and
// Kit::make() fill them in.
#pragma once
#include <stdint.h>
#include "master.hpp"

namespace studio {
namespace drums {
constexpr int voices=8,steps=16,kinds=3;
enum Voice:int{KICK,SNARE,HAT,OPEN_HAT,HIGH_TOM,LOW_TOM,CRASH,RIDE};
enum Kind:int{BEAT,FILL,ENDING};
inline const char* const voice_name[voices]={"Kick","Snare","Hi-hat","Open hat","High tom","Low tom","Crash","Ride"};
inline const char* const kind_name[kinds]={"Beat","Fill","Ending"};
constexpr uint32_t own_max=48000*2;                       // your own sound: up to 2 seconds
constexpr uint32_t built_len[voices]={26400,16800,6000,28800,21600,26400,72000,52800};
constexpr uint32_t built_max=72000;
// where each sits, -32 (left) .. 32 (right), as the audience hears a kit; and how loud, Q15
constexpr int voice_pan[voices]={0,0,9,9,-7,7,-13,13};
constexpr int32_t voice_gain[voices]={19500,17500,9000,9000,15000,16000,11000,9500};   // the kit at full volume peaks near -6 dB
// a cell of the grid: 0 off, 1 soft, 2 normal, 3 accent
constexpr int32_t cell_gain[4]={0,12500,23500,32767};
constexpr uint32_t longest=48000u*11u;                        // no hit lasts longer than this

// ---- the styles --------------------------------------------------------------------------------------
// Each row is 16 steps (sixteenth notes): '.' nothing, 's' soft, 'x' a hit, 'X' an accent.
// Rows: kick, snare, hi-hat, open hat, high tom, low tom, crash, ride. An empty string: no hits.
struct Style{const char* name;int swing;const char* row[kinds][voices];};
inline const Style styles[]={
 {"Rock",0,{
  {"x.......x.x.....","....X.......X...","X.x.x.x.X.x.x.x.","","","","",""},
  {"x.......x.......","....X...xxXX....","X.x.x.x.........","","............xx..","..............xx","",""},
  {"X...............","X...............","","","","","X...............",""}}},
 {"Pop",0,{
  {"x.....x.x.......","....X.......X...","x.s.x.s.x.s.x.s.","","","","",""},
  {"x.....x.x.......","....X.......xsxX","x.s.x.s.x.s.....","","","","",""},
  {"X...............","X...............","","","","","X...............",""}}},
 {"Ballad",0,{
  {"x.........x.....","........X.......","x.s.x.s.x.s.x.s.","","","","",""},
  {"x.........x.....","........X.......","x.s.x.s.........","","........x.x.....","............x.x.","",""},
  {"X...............","","","","","","X...............",""}}},
 {"Shuffle",100,{
  {"x.......x.......","....X.......X...","x.x.x.x.x.x.x.x.","","","","",""},
  {"x.......x.......","....X.......x.xX","x.x.x.x.x.x.....","","","","",""},
  {"X...............","X...............","","","","","X...............",""}}},
 {"Country",35,{
  {"x.......x.......","s.s.X.s.s.s.X.s.","","","","","",""},
  {"x.......x.......","s.s.X.s.s.s.xxXX","","","","","",""},
  {"X...............","X...............","","","","","X...............",""}}},
 {"Funk",20,{
  {"x..x..x...x..x..","....X..s.s..X..s","xsxsxsxsxsxsxsxs","","","","",""},
  {"x..x..x...x.....","....X..s.s..XsXX","xsxsxsxsxsxs....","","","","",""},
  {"X...............","X...............","","","","","X...............",""}}},
 {"Reggae",40,{
  {"........X.......","........X.......","x.x.x.x.x.x.x.x.","","","","",""},
  {"........X.......","........X...xxxX","x.x.x.x.x.x.....","","","","",""},
  {"X...............","X...............","","","","","X...............",""}}},
 {"Disco",0,{
  {"x...x...x...x...","....X.......X...","x...x...x...x...","..x...x...x...x.","","","",""},
  {"x...x...x...x...","....X.......xxXX","x...x...x.......","..x...x...x.....","","","",""},
  {"X...............","X...............","","","","","X...............",""}}},
 {"Hip-hop",30,{
  {"x......x..x.....","....X.......X...","x.x.x.x.x.x.x.x.","","","","",""},
  {"x......x..x.....","....X.......X.XX","x.x.x.x.x.x.x...","","","","",""},
  {"X...............","X...............","","","","","X...............",""}}},
 {"Jazz ride",100,{
  {"x...............","","....x.......x...","","","","","X...x.x.X...x.x."},
  {"x...............","........x.x.X.xX","....x.......x...","","","","","X...x.x........."},
  {"X...............","X...............","","","","","X...............",""}}},
};
// Additional country and classic-rock grooves. Existing style indexes stay unchanged so
// songs saved by earlier versions keep their original patterns.
inline const Style roots_styles[]={
 {"Country two-step",0,{
  {"x.......x.......","....X.......X...","x.x.x.x.x.x.x.x.","","","","",""},
  {"x.......x.......","....X...xx..X.XX","x.x.x.x.x.x.x...","","....x.......x...","......x.........","",""},
  {"X...............","X...............","x.x.x.x.x.x.x.x.","","","","X...............",""}}},
 {"Country train",0,{
  {"x...x...x...x...","x.x.x.x.x.x.x.x.","x.x.x.x.x.x.x.x.","","","","",""},
  {"x...x...x...x...","x.x.X.x.x.x.X.x.","x.x.x.x.x.x.x.x.","","....x.......x...","......x.........","",""},
  {"X...............","x.x.x.x.x.x.x.x.","","","","","X...............",""}}},
 {"Country shuffle",100,{
  {"x.......x.......","....X.......X...","x.x.x.x.x.x.x.x.","","","","",""},
  {"x.......x.......","s.s.X.s.s.s.X.s.","x.x.x.x.x.x.x...","","....x.......x...","......x.........","",""},
  {"X...............","....X.......X...","","","","","X...............",""}}},
 {"Country rock",0,{
  {"x...x...x.x.....","....X.......X...","x.x.x.x.x.x.x.x.","","","","",""},
  {"x...x...x.......","....X.......X.XX","x.x.x.x.x.x.x...","","....x.......x...","......x.........","",""},
  {"X...............","....X.......X...","","","","","X...............",""}}},
 {"Classic rock 60s",0,{
  {"x.......x.......","....X.......X...","x.x.x.x.x.x.x.x.","","","","",""},
  {"x.......x.......","....X.......X.XX","x.x.x.x.x.x.x...","","....x.......x...","......x.........","",""},
  {"X...............","....X.......X...","","","","","X...............",""}}},
 {"Classic rock 70s",0,{
  {"x...x...x.x.....","....X.......X...","x.x.x.x.x.x.x.x.","","","","",""},
  {"x...x...x.......","....X...xx..X.XX","x.x.x.x.x.x.x...","","....x.......x...","......x.........","",""},
  {"X...............","....X.......X...","","","","","X...............",""}}},
 {"Rock ballad",0,{
  {"x.........x.....","........X.......","x...x...x...x...","","","","",""},
  {"x.........x.....","........X...x.XX","x...x...x...x...","","....x.......x...","......x.........","",""},
  {"X...............","........X.......","","","","","X...............",""}}},
};
constexpr int style_count=int(sizeof styles/sizeof styles[0])+int(sizeof roots_styles/sizeof roots_styles[0]);
inline const Style& style_at(int s){return s<int(sizeof styles/sizeof styles[0])?styles[s]:roots_styles[s-int(sizeof styles/sizeof styles[0])];}
// The selector focuses on country and classic rock. The older Pop/Funk/Reggae/Disco/Hip-hop/Jazz
// definitions stay in the table so songs saved with those style numbers still open unchanged.
inline constexpr int style_choices[]={0,2,3,4,10,11,12,13,14,15,16};
constexpr int style_choice_count=int(sizeof style_choices/sizeof style_choices[0]);
inline int step_style(int current,int direction){
 int at=-1;
 for(int i=0;i<style_choice_count;++i)if(style_choices[i]==current){at=i;break;}
 if(at<0){
  if(direction<0){for(int i=style_choice_count-1;i>=0;--i)if(style_choices[i]<current)return style_choices[i];return style_choices[style_choice_count-1];}
  for(int i=0;i<style_choice_count;++i){if(style_choices[i]>current)return style_choices[i];}
  return style_choices[0];
 }
 at=(at+(direction<0?style_choice_count-1:1))%style_choice_count;
 return style_choices[at];
}
inline uint8_t cell_of(char c){return c=='X'?3:c=='x'?2:c=='s'?1:0;}

// ---- the sounds ------------------------------------------------------------------------------------------
struct Kit {
 int16_t built[voices][built_max];uint32_t built_n[voices];bool made;
 int16_t own[voices][own_max];uint32_t own_n[voices];       // legacy per-song custom sound; overrides the selected kit
 // Sample banks are paged rather than held in one enormous static array. This keeps the kernel's
 // image small, preserves long cymbal tails, and lets the active kit use only the memory it needs.
 static constexpr uint32_t sample_page_frames=2048;
 static constexpr uint32_t sample_max_frames=48000u*11u;
 static constexpr uint32_t sample_pages=(sample_max_frames+sample_page_frames-1)/sample_page_frames;
 struct Sample{int16_t* left[sample_pages]{};int16_t* right[sample_pages]{};uint32_t n=0;};
 Sample bank[voices][3]{};void* alloc_ctx=nullptr;
 int16_t* (*alloc_page)(void*)=nullptr;void (*free_page)(void*,int16_t*)=nullptr;
 bool bank_loaded=false;
 void allocator(void* c,int16_t*(*a)(void*),void(*f)(void*,int16_t*)){alloc_ctx=c;alloc_page=a;free_page=f;}
 void clear_sample(Sample& s){for(uint32_t i=0;i<sample_pages;++i){if(s.left[i]){if(free_page)free_page(alloc_ctx,s.left[i]);s.left[i]=nullptr;}if(s.right[i]){if(free_page)free_page(alloc_ctx,s.right[i]);s.right[i]=nullptr;}}s.n=0;}
 void clear_bank(){for(int v=0;v<voices;++v)for(int l=0;l<3;++l)clear_sample(bank[v][l]);bank_loaded=false;}
 bool ensure_page(Sample& s,uint32_t pg){
  if(s.left[pg]&&s.right[pg])return true;
  if(!alloc_page||!free_page)return false;
  if(!s.left[pg])s.left[pg]=alloc_page(alloc_ctx);
  if(!s.right[pg])s.right[pg]=alloc_page(alloc_ctx);
  if(!s.left[pg]||!s.right[pg]){if(s.left[pg]&&free_page)free_page(alloc_ctx,s.left[pg]);if(s.right[pg]&&free_page)free_page(alloc_ctx,s.right[pg]);s.left[pg]=s.right[pg]=nullptr;return false;}
  for(uint32_t i=0;i<sample_page_frames;++i)s.left[pg][i]=s.right[pg][i]=0;
  return true;
 }
 bool put_channel(Sample& s,uint32_t at,int channel,int16_t value){
  if(at>=sample_max_frames)return false;
  const uint32_t pg=at/sample_page_frames,off=at%sample_page_frames;
  if(!ensure_page(s,pg))return false;
  (channel?s.right[pg]:s.left[pg])[off]=value;
  if(at>=s.n)s.n=at+1;
  return true;
 }
 int16_t at(const Sample& s,uint32_t i,int channel)const{
  if(i>=s.n)return 0;
  int16_t* p=channel?s.right[i/sample_page_frames]:s.left[i/sample_page_frames];
  return p?p[i%sample_page_frames]:0;
 }
 uint32_t sample_length(int v,int layer)const{if(own_n[v])return own_n[v];if(bank[v][layer].n)return bank[v][layer].n;return built_n[v];}
 bool sample_stereo(int v,int layer)const{return !own_n[v]&&bank[v][layer].n!=0;}
 void sample_at(int v,int layer,uint32_t i,int16_t& left,int16_t& right)const{
  if(own_n[v]){left=right=i<own_n[v]?own[v][i]:0;return;}
  if(bank[v][layer].n){left=at(bank[v][layer],i,0);right=at(bank[v][layer],i,1);return;}
  left=right=i<built_n[v]?built[v][i]:0;
 }
 const int16_t* sound(int v,uint32_t& n)const{if(own_n[v]){n=own_n[v];return own[v];}n=built_n[v];return built[v];}

 // ---- making the built-in kit (once) ----
 struct Noise{uint32_t s;int32_t next(){s=s*1664525u+1013904223u;return int32_t(s>>16)-32768;}};
 // e goes from 1 (Q30) down by 1/tau each frame (tau in frames): e^(-t/tau), near enough
 static int64_t decay(int64_t e,uint32_t tau){return e-e/int64_t(tau);}
 static uint32_t inc(int64_t hz_q8){return uint32_t((uint64_t(hz_q8)<<24)/48000u);}  // phase step for hz (Q8)
 void normalize(int v,int32_t* x,uint32_t n){
  int32_t peak=1;for(uint32_t i=0;i<n;++i){const int32_t a=x[i]<0?-x[i]:x[i];if(a>peak)peak=a;}
  for(uint32_t i=0;i<n;++i){int64_t y=int64_t(x[i])*30000/peak;
   if(i+480>n)y=y*int64_t(n-i)/480;                          // the last 10 ms fade out: no click at the end
   built[v][i]=int16_t(y);}
  built_n[v]=n;
 }
 void make();
};

// A sine wave cycle (1.15) for the kit, interpolated between 256 points.
inline int32_t sine_q15(uint32_t phase){
 static const int16_t t[257]={0,804,1608,2410,3212,4011,4808,5602,6393,7179,7962,8739,9512,10278,11039,11793,12539,13279,14010,14732,15446,16151,16846,17530,18204,18868,19519,20159,20787,21403,22005,22594,23170,23731,24279,24811,25329,25832,26319,26790,27245,27683,28105,28510,28898,29268,29621,29956,30273,30571,30852,31113,31356,31580,31785,31971,32137,32285,32412,32521,32609,32678,32728,32757,32767,32757,32728,32678,32609,32521,32412,32285,32137,31971,31785,31580,31356,31113,30852,30571,30273,29956,29621,29268,28898,28510,28105,27683,27245,26790,26319,25832,25329,24811,24279,23731,23170,22594,22005,21403,20787,20159,19519,18868,18204,17530,16846,16151,15446,14732,14010,13279,12539,11793,11039,10278,9512,8739,7962,7179,6393,5602,4808,4011,3212,2410,1608,804,0,-804,-1608,-2410,-3212,-4011,-4808,-5602,-6393,-7179,-7962,-8739,-9512,-10278,-11039,-11793,-12539,-13279,-14010,-14732,-15446,-16151,-16846,-17530,-18204,-18868,-19519,-20159,-20787,-21403,-22005,-22594,-23170,-23731,-24279,-24811,-25329,-25832,-26319,-26790,-27245,-27683,-28105,-28510,-28898,-29268,-29621,-29956,-30273,-30571,-30852,-31113,-31356,-31580,-31785,-31971,-32137,-32285,-32412,-32521,-32609,-32678,-32728,-32757,-32767,-32757,-32728,-32678,-32609,-32521,-32412,-32285,-32137,-31971,-31785,-31580,-31356,-31113,-30852,-30571,-30273,-29956,-29621,-29268,-28898,-28510,-28105,-27683,-27245,-26790,-26319,-25832,-25329,-24811,-24279,-23731,-23170,-22594,-22005,-21403,-20787,-20159,-19519,-18868,-18204,-17530,-16846,-16151,-15446,-14732,-14010,-13279,-12539,-11793,-11039,-10278,-9512,-8739,-7962,-7179,-6393,-5602,-4808,-4011,-3212,-2410,-1608,-804,0};
 const uint32_t i=phase>>24,f=(phase>>8)&0xffff;
 return t[i]+int32_t((int64_t(t[i+1]-t[i])*f)>>16);
}

inline void Kit::make(){
 if(made)return;
 static int32_t x[built_max];
 Noise rng{0x2545F491u};
 using mfx::Bq;using mfx::BqState;
 // A drum (kick, toms): a sine falling in pitch, a short knock of noise at the start.
 auto drum=[&](int v,uint32_t n,int64_t hz_hi,int64_t hz_lo,uint32_t pitch_tau,uint32_t amp_tau,int knock){
  int64_t pe=int64_t(1)<<30,ae=int64_t(1)<<30,ke=int64_t(1)<<30;uint32_t ph=0;
  Bq bp=mfx::design(mfx::BANDPASS,v==KICK?3000:1800,10);BqState bs{};
  for(uint32_t i=0;i<n;++i){
   const int64_t hz=hz_lo*256+((hz_hi-hz_lo)*256*pe>>30);
   ph+=inc(hz);
   const int32_t body=int32_t(int64_t(sine_q15(ph))*ae>>30);
   const int32_t k=int32_t((int64_t(mfx::run(bp,bs,rng.next()<<8)>>8)*ke>>30)*knock/100);
   x[i]=body+k;
   pe=decay(pe,pitch_tau);ae=decay(ae,amp_tau);ke=decay(ke,v==KICK?96:240);
  }
  normalize(v,x,n);
 };
 drum(KICK,built_len[KICK],150,52,1500,7200,45);
 drum(HIGH_TOM,built_len[HIGH_TOM],240,168,3000,8600,25);
 drum(LOW_TOM,built_len[LOW_TOM],165,104,3400,10400,25);
 // Snare: two tones for the shell, a burst of bright noise for the wires.
 {
  const uint32_t n=built_len[SNARE];int64_t te=int64_t(1)<<30,ne=int64_t(1)<<30;uint32_t p1=0,p2=0;
  Bq hp=mfx::design(mfx::HIGHPASS,1200,mfx::butterworth);Bq lp=mfx::design(mfx::LOWPASS,9000,mfx::butterworth);BqState h1{},l1{};
  for(uint32_t i=0;i<n;++i){
   p1+=inc(185*256);p2+=inc(332*256);
   const int32_t tone=int32_t((int64_t(sine_q15(p1))*6+int64_t(sine_q15(p2))*4)/10*te>>30);
   const int32_t wires=int32_t(int64_t(mfx::run(lp,l1,mfx::run(hp,h1,rng.next()<<8))>>8)*ne>>30);
   x[i]=tone*5/10+wires*9/10;
   te=decay(te,1900);ne=decay(ne,4600);
  }
  normalize(SNARE,x,n);
 }
 // Cymbals: six square waves at clashing frequencies (as the 808 did) with noise, kept high.
 auto metal=[&](int v,uint32_t n,int64_t scale100,int64_t hp_hz,int64_t lp_hz,uint32_t tau,int noise_pct,int64_t bell_hz){
  static const int64_t f[6]={205,304,370,523,540,800};
  uint32_t ph[6]{};uint32_t pb=0;int64_t e=int64_t(1)<<30,be=int64_t(1)<<30;
  Bq h1=mfx::design(mfx::HIGHPASS,hp_hz,mfx::butterworth),h2=mfx::design(mfx::HIGHPASS,hp_hz,mfx::butterworth),lp=mfx::design(mfx::LOWPASS,lp_hz,mfx::butterworth);BqState s1{},s2{},s3{};
  for(uint32_t i=0;i<n;++i){
   int32_t sq=0;
   for(int k=0;k<6;++k){ph[k]+=inc(f[k]*256*scale100/100);sq+=ph[k]<0x80000000u?5000:-5000;}
   int32_t src=sq*(100-noise_pct)/100+rng.next()*noise_pct/100;
   int32_t y=mfx::run(lp,s3,mfx::run(h2,s2,mfx::run(h1,s1,src<<8)))>>8;
   int64_t att=i<96?int64_t(i)*(int64_t(1)<<30)/96:e;          // 2 ms to come in (no click)
   int32_t out=int32_t(int64_t(y)*att>>30);
   if(bell_hz){pb+=inc(bell_hz*256);out+=int32_t(int64_t(sine_q15(pb))*be>>30)/3;be=decay(be,tau/2);}
   x[i]=out;e=decay(e,tau);
  }
  normalize(v,x,n);
 };
 metal(HAT,built_len[HAT],100,6500,10500,900,45,0);
 metal(OPEN_HAT,built_len[OPEN_HAT],100,6000,10500,8000,45,0);
 metal(CRASH,built_len[CRASH],150,3800,11500,24000,60,0);
 metal(RIDE,built_len[RIDE],220,3200,10000,19000,25,3150);
 made=true;
}

// ---- the song's drums ---------------------------------------------------------------------------------
struct Hit{int64_t at;int v;int32_t gain;uint8_t layer;};
struct Part {
 bool on,human,ending,edited;
 int style,level,swing,fill_every,kit;        // kit: 0 built-in, 1 Big Rusty, 2 DRS; level: a fader step (0..fader_top); swing 0..100; fill every 0/2/4/8 bars
 int first,last;                               // bars (1 = the first bar); last 0: on and on
 uint8_t grid[kinds][voices][steps];

 void load_style(int s){
  style=s<0?0:s>=style_count?style_count-1:s;swing=style_at(style).swing;
  for(int k=0;k<kinds;++k)for(int v=0;v<voices;++v){const char* r=style_at(style).row[k][v];
   for(int i=0;i<steps;++i){const char c=r[0]?r[i]:'.';grid[k][v][i]=cell_of(c=='\0'?'.':c);} }
  edited=false;
 }
 void reset(int unity){on=false;human=true;ending=true;level=unity;fill_every=4;first=1;last=0;kit=0;load_style(0);}
 bool same_as_style()const{
  for(int k=0;k<kinds;++k)for(int v=0;v<voices;++v){const char* r=style_at(style).row[k][v];
   for(int i=0;i<steps;++i)if(grid[k][v][i]!=cell_of(r[0]?r[i]:'.'))return false;}
  return true;
 }
 // What bar b (0 = the first bar of the song) plays: -1 nothing, else BEAT, FILL or ENDING.
 int kind_at(int64_t b)const{
  if(!on||b<0)return -1;
  const int64_t n=b+1;
  if(n<first||(last&&n>last))return -1;
  if(last&&ending&&n==last)return ENDING;
  if(fill_every>0&&(n-first+1)%fill_every==0)return FILL;
  return BEAT;
 }
 // Where the drums stop, in frames (0: they go on as long as the song plays).
 uint32_t end_frame(uint32_t bar)const{return on&&last?uint32_t(last)*bar:0;}
 // Every hit that starts in [a, b), in order, as f(Hit).
 template<class F> void hits(int64_t a,int64_t b,uint32_t bar,F f)const{
  if(!on||b<=0||bar<16)return;
  const int64_t beat=bar/4,step_len=bar/16;
  int64_t b0=(a-int64_t(longest))/int64_t(bar)-1;if(b0<0)b0=0;
  const int64_t b1=b/int64_t(bar);
  for(int64_t br=b0;br<=b1;++br){
   const int k=kind_at(br);if(k<0)continue;
   const bool crash_in=k==BEAT&&kind_at(br-1)==FILL;      // a crash on the one after a fill
   for(int s=0;s<steps;++s)for(int v=0;v<voices;++v){
    int c=grid[k][v][s];
    if(crash_in&&s==0&&v==CRASH&&!c)c=3;
    if(!c)continue;
    int64_t at=br*int64_t(bar)+s*step_len;
    if(s%4==2)at+=beat*swing/600;                          // swing: the off-beat eighths late (100: a triplet shuffle)
    else if(s%2==1)at+=beat*swing/1200;                    // and the odd sixteenths half as much
    int32_t gain=cell_gain[c];
    if(human){
     uint32_t h=uint32_t(br*131+s*17+v*7919+1)*2654435761u;h^=h>>15;h*=2246822519u;h^=h>>13;
     const int64_t spread=(s%4==0&&(v==KICK||v==SNARE))?72:168;   // up to 1.5 ms on the beat, 3.5 ms elsewhere
     at+=int64_t(h%uint32_t(2*spread+1))-spread;
     gain=gain*int32_t(100-int32_t((h>>12)%12))/100;       // and up to 11% softer
    }
    if(at<0)at=0;
    if(at>=a&&at<b)f(Hit{at,v,gain,uint8_t(c==1?0:c==2?1:2)});
   }
  }
 }
};

// Adds the drums for frames pos .. pos+n to L and R (16-bit scale, before the drum fader).
inline void render(const Part& part,const Kit& kit,uint32_t bar,int64_t pos,uint32_t n,int32_t* L,int32_t* R){
 if(!part.on||n==0)return;
 static Hit hit[2048];int count=0;
 part.hits(pos-int64_t(longest),pos+n,bar,[&](const Hit& h){if(count<1024)hit[count++]=h;});
 // hi-hats choke each other: a hit cuts the open hat before it (10 ms fade)
 static int16_t pan_l[voices],pan_r[voices];static bool pans=false;
 if(!pans){for(int v=0;v<voices;++v){const int p=voice_pan[v];
   // constant power, as the tracks: cos and sin of (p+32)/64 * 90 degrees
   const uint32_t q=uint32_t(p+32)*(0x40000000u/64);pan_l[v]=int16_t(sine_q15(q+0x40000000u));pan_r[v]=int16_t(sine_q15(q));}pans=true;}
 for(int i=0;i<count;++i){
  const Hit& h=hit[i];const uint32_t len=kit.sample_length(h.v,h.layer);
  int64_t stop=h.at+len;
  if(h.v==OPEN_HAT)                                       // the next hat hit (even past this window) cuts it
   part.hits(h.at+1,stop,bar,[&](const Hit& g){if((g.v==HAT||g.v==OPEN_HAT)&&g.at<stop)stop=g.at;});
  const int64_t from=h.at>pos?h.at:pos,to=stop<pos+n?stop:pos+int64_t(n);
  if(from>=to)continue;
  int64_t hit_gain=h.gain;
  if(kit.sample_stereo(h.v,h.layer)){
   // The recorded velocity layers already carry their real soft/medium/hard level. Remove the
   // extra grid attenuation used by the synthesized kit, while retaining human-feel variation.
   const int32_t grid_gain=cell_gain[int(h.layer)+1];
   if(grid_gain)hit_gain=hit_gain*32767/grid_gain;
  }
  const int64_t g=hit_gain*voice_gain[h.v]>>15;
  const int p=voice_pan[h.v];
  const int32_t balance_l=p>0?32767*(32-p)/32:32767;
  const int32_t balance_r=p<0?32767*(32+p)/32:32767;
  const bool stereo=kit.sample_stereo(h.v,h.layer);
  for(int64_t t=from;t<to;++t){
   int16_t sl=0,sr=0;kit.sample_at(h.v,h.layer,uint32_t(t-h.at),sl,sr);
   int64_t l=int64_t(sl)*g>>15,r=int64_t(sr)*g>>15;
   if(stop<h.at+int64_t(len)&&stop-t<480){l=l*(stop-t)/480;r=r*(stop-t)/480;} // choked: a quick fade
   if(stereo){L[t-pos]+=int32_t(l*balance_l>>15);R[t-pos]+=int32_t(r*balance_r>>15);}
   else{L[t-pos]+=int32_t(l*pan_l[h.v]>>15);R[t-pos]+=int32_t(r*pan_r[h.v]>>15);}
  }
 }
}

}  // namespace drums
}  // namespace studio
