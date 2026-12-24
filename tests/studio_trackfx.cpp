// Host tests for Moki Studio's track effects (0.29.9, apps/studio/trackfx.hpp): the gate, EQ and
// compressor on a track, the shared reverb and delay, how they sit in the mix, and the song file.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include "../apps/studio/engine.hpp"

static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){++failures;std::printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);}}while(0)
static long live_pages=0;
static int16_t* host_alloc(void*){++live_pages;auto p=(int16_t*)std::malloc(4096);std::memset(p,0,4096);return p;}
static void host_release(void*,int16_t* p){--live_pages;std::free(p);}
static studio::Studio S;
using namespace studio;

static void fill(unsigned t,uint32_t n,double hz,double amp,uint32_t from=0){
 S.begin_edit("t");for(uint32_t f=0;f<n;++f){const int16_t v=int16_t(std::lround(amp*32767*std::sin(2*M_PI*hz*f/48000)));if(v)S.put(t,from+f,v);}
 if(S.track[t].length<from+n){S.track[t].length=from+n;}S.end_edit();S.repeak(t,0,S.track[t].length);
}
static std::vector<int16_t> render(uint32_t frames){S.fx_clear();std::vector<int16_t> v(2*frames);int64_t pos=0;for(uint32_t d=0;d<frames;d+=512){const uint32_t n=frames-d<512?frames-d:512;S.mix(v.data()+2*d,n,pos,false,false,false,false);}return v;}
static double rms(const std::vector<int16_t>& v,uint32_t a,uint32_t b,int ch){double s=0;for(uint32_t f=a;f<b;++f){const double x=v[2*f+ch];s+=x*x;}return std::sqrt(s/(b-a));}
static double db(double a,double b){return 20*std::log10(a/b);}
static int peak(const std::vector<int16_t>& v){int m=0;for(auto x:v)m=std::max(m,std::abs(int(x)));return m;}

int main(){
 S.mem={nullptr,host_alloc,host_release};S.reset();
 auto& x=S.strip[0];
 CHECK(!x.active()&&!x.sends()&&S.tail_frames()==0);

 // ---- nothing switched on: bit for bit the plain mix
 fill(0,48000,440,0.5);
 const auto plain=render(48000);
 x.v[tfx::T_ELOW]=uint8_t(tfx::index_near(tfx::tinfo(tfx::T_ELOW),120));x.changed=true;   // set, but EQ off
 CHECK(render(48000)==plain);

 // ---- EQ: +12 dB low shelf lifts 50 Hz by about 12 dB, leaves 5 kHz alone; mid bell at 1 kHz
 S.reset();fill(0,48000,50,0.05);fill(1,48000,5000,0.05);S.track[1].mute=true;
 {const auto a=render(48000);x.eq_on=true;x.v[tfx::T_ELOW]=uint8_t(tfx::index_near(tfx::tinfo(tfx::T_ELOW),120));x.changed=true;
  const auto b=render(48000);const double g=db(rms(b,24000,48000,0),rms(a,24000,48000,0));std::printf("low shelf +12 dB at 50 Hz: %+.2f dB\n",g);CHECK(g>10.5&&g<12.5);
  S.track[0].mute=true;S.track[1].mute=false;S.strip[1]=x;S.strip[1].clear();
  const auto c=render(48000);S.strip[1].eq_on=false;const auto d=render(48000);
  const double h=db(rms(c,24000,48000,0),rms(d,24000,48000,0));std::printf("low shelf at 5 kHz: %+.2f dB\n",h);CHECK(std::fabs(h)<0.3);}
 S.reset();fill(0,48000,1000,0.05);
 {const auto a=render(48000);x.eq_on=true;x.v[tfx::T_EMID]=uint8_t(tfx::index_near(tfx::tinfo(tfx::T_EMID),-60));x.changed=true;
  const auto b=render(48000);const double g=db(rms(b,24000,48000,0),rms(a,24000,48000,0));std::printf("mid -6 dB at 1 kHz: %+.2f dB\n",g);CHECK(g>-6.4&&g<-5.6);}

 // ---- compressor: a loud tone comes down; a quiet one under the threshold does not
 S.reset();fill(0,48000,200,0.9);fill(1,48000,200,0.02);S.track[1].mute=true;
 {const auto a=render(48000);x.comp_on=true;x.v[tfx::T_CTHR]=uint8_t(tfx::index_near(tfx::tinfo(tfx::T_CTHR),-200));
  x.v[tfx::T_CRATIO]=uint8_t(tfx::index_near(tfx::tinfo(tfx::T_CRATIO),40));x.changed=true;
  const auto b=render(48000);const double g=db(rms(b,24000,48000,0),rms(a,24000,48000,0));std::printf("compressor, 4:1 at -20 dB on a -1 dB tone: %+.2f dB\n",g);
  CHECK(g<-11&&g>-16);CHECK(x.gr_show>0);
  S.track[0].mute=true;S.track[1].mute=false;S.strip[1]=x;S.strip[1].clear();const auto c=render(48000);S.strip[1].comp_on=false;const auto d=render(48000);
  CHECK(std::fabs(db(rms(c,24000,48000,0),rms(d,24000,48000,0)))<0.2);}

 // ---- gate: hiss at -60 dB between notes is shut out; the notes pass
 S.reset();
 S.begin_edit("g");for(uint32_t f=0;f<96000;++f){int v=int((f*2654435761u>>20)%64)-32;if(f>=24000&&f<48000)v=int(std::lround(16000*std::sin(2*M_PI*300*f/48000)));if(v)S.put(0,f,int16_t(v));}
 S.track[0].length=96000;S.end_edit();
 {const auto a=render(96000);x.gate_on=true;x.v[tfx::T_GTHR]=uint8_t(tfx::index_near(tfx::tinfo(tfx::T_GTHR),-400));x.changed=true;
  const auto b=render(96000);
  const double hiss=db(rms(b,70000,96000,0)+1e-9,rms(a,70000,96000,0));std::printf("gate on hiss: %.1f dB\n",hiss);CHECK(hiss<-30);
  std::printf("gate on the note: %+.3f dB\n",db(rms(b,30000,46000,0),rms(a,30000,46000,0)));CHECK(std::fabs(db(rms(b,30000,46000,0),rms(a,30000,46000,0)))<0.2);}

 // ---- delay: 1/8 note at 120 BPM is 12000 frames; ping-pong left, right, left, each quieter
 S.reset();S.begin_edit("i");S.put(0,0,20000);S.track[0].length=1;S.end_edit();S.track[0].pan=0;
 x.v[tfx::T_DLY]=uint8_t(tfx::index_near(tfx::tinfo(tfx::T_DLY),100));x.changed=true;
 CHECK(S.tail_frames()==4u*48000);
 {const auto v=render(48000);
  auto at=[&](uint32_t f,int ch){return std::abs(int(v[2*f+ch]));};
  std::printf("delay taps: L %d at 12000, R %d at 24000, L %d at 36000\n",at(12000,0),at(24000,1),at(36000,0));
  CHECK(at(12000,0)>5000&&at(12000,1)==0);CHECK(at(24000,1)>500&&at(24000,1)<at(12000,0));CHECK(at(36000,0)>50&&at(36000,0)<at(24000,1));
  int stray=0;for(uint32_t f=1;f<48000;++f)if(f!=12000&&f!=24000&&f!=36000&&(std::abs(v[2*f])>2||std::abs(v[2*f+1])>2))++stray;
  CHECK(stray<200);}                                                  // only the taps (and the tone filter's little smear)
 S.bpm=60;{const auto v=render(30000);CHECK(std::abs(v[2*24000])>5000);}S.bpm=120;   // follows the tempo

 // ---- reverb: an impulse rings, decays, stays stable at the longest setting, both sides differ
 S.reset();S.begin_edit("i");S.put(0,0,30000);S.track[0].length=1;S.end_edit();
 x.v[tfx::T_REV]=uint8_t(tfx::index_near(tfx::tinfo(tfx::T_REV),100));x.changed=true;
 for(int type=0;type<3;++type){
  S.bus.v[tfx::S_RTYPE]=uint8_t(type);S.bus.v[tfx::S_RDECAY]=20;S.bus.changed=true;    // Decay 100%
  const auto v=render(48000*6);
  const double early=rms(v,4800,24000,0),late=rms(v,48000*5,48000*6,0);
  std::printf("reverb %s: early %.0f, after 5 s %.2f, peak %d\n",tfx::type_names[type],early,late,peak(v));
  CHECK(early>20);CHECK(late<early/30);CHECK(peak(v)<32767);
  bool differ=false;for(uint32_t f=5000;f<20000;++f)if(v[2*f]!=v[2*f+1])differ=true;CHECK(differ);
 }
 // pre-delay: nothing comes back before it
 S.bus.v[tfx::S_RTYPE]=0;S.bus.v[tfx::S_RPRE]=uint8_t(tfx::index_near(tfx::sinfo(tfx::S_RPRE),40));S.bus.changed=true;
 {const auto v=render(48000);int first=-1;for(uint32_t f=1;f<48000&&first<0;++f)if(v[2*f]||v[2*f+1])first=int(f);
  std::printf("first reverb sample at %d (pre-delay 40 ms + the shortest comb)\n",first);CHECK(first>=1920+1000);}
 // a loud song through 100% reverb and delay: no wrap-around, no runaway
 S.reset();for(unsigned t=0;t<4;++t){fill(t,48000*3,110*(t+1),0.9);S.strip[t].v[tfx::T_REV]=50;S.strip[t].v[tfx::T_DLY]=50;S.strip[t].changed=true;}
 S.bus.v[tfx::S_RDECAY]=20;S.bus.v[tfx::S_DFB]=18;S.bus.changed=true;
 {const auto v=render(48000*7);std::printf("4 loud tracks, everything up: peak %d, last second %.0f\n",peak(v),rms(v,48000*6,48000*7,0));CHECK(rms(v,48000*6,48000*7,0)<rms(v,48000,48000*2,0));}
 // a muted track sends nothing
 S.reset();S.begin_edit("i");S.put(0,0,30000);S.track[0].length=1;S.end_edit();S.strip[0].v[tfx::T_REV]=50;S.track[0].mute=true;
 {const auto v=render(24000);CHECK(peak(v)==0);}

 // ---- Mix down keeps the tail; the song file keeps it all
 S.reset();fill(0,48000,440,0.5);S.strip[0].v[tfx::T_REV]=25;
 {const uint32_t n=S.song_length()+S.tail_frames();CHECK(n==48000*5);std::vector<uint8_t> w(S.mix_wav_size(n));S.mix_wav(w.data(),n);
  double s=0;for(uint32_t f=48000*1+2400;f<48000*2;++f){const int16_t v=int16_t(w[44+4*f]|w[45+4*f]<<8);s+=double(v)*v;}CHECK(s>0);}
 S.strip[2].gate_on=true;S.strip[2].v[tfx::T_GTHR]=5;S.strip[4].comp_on=true;S.strip[4].eq_on=true;S.strip[4].v[tfx::T_EHIGH]=40;S.bus.v[tfx::S_DNOTE]=3;S.bus.v[tfx::S_RTYPE]=2;
 {static char text[16384];const unsigned n=S.save_text(text,sizeof text);
  CHECK(std::strstr(text,"FXBUS=")&&std::strstr(text,"\nFX1=")&&std::strstr(text,"\nFX3=1,0,0,5,")&&std::strstr(text,"\nFX5=0,1,1,")&&!std::strstr(text,"\nFX2="));
  static Studio T;T.mem=S.mem;T.reset();CHECK(T.load_text(text,n));
  bool same=T.bus.v[tfx::S_DNOTE]==3&&T.bus.v[tfx::S_RTYPE]==2;
  for(unsigned t=0;t<track_count;++t){const auto& a=S.strip[t];const auto& b=T.strip[t];if(a.gate_on!=b.gate_on||a.eq_on!=b.eq_on||a.comp_on!=b.comp_on)same=false;for(int p=0;p<tfx::T_COUNT;++p)if(a.v[p]!=b.v[p])same=false;}
  CHECK(same);
  // all 32 tracks with effects still fit
  S.tracks=32;for(auto& st:S.strip){st.comp_on=true;st.v[tfx::T_REV]=50;}
  const unsigned n2=S.save_text(text,sizeof text);CHECK(n2<sizeof text-1&&std::strstr(text,"\nFX32="));std::printf("song file with 32 tracks of effects: %u bytes\n",n2);
  T.reset();CHECK(T.load_text(text,n2)&&T.tracks==32&&T.strip[31].comp_on);
  // older songs: no FX lines, nothing on; junk is ignored
  T.reset();const char* old="MOKI STUDIO 1\nFX0=1,1,1\nFX33=1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1\nFX2=1,1\nFXBUS=1\n";
  CHECK(T.load_text(old,unsigned(std::strlen(old)))&&!T.strip[1].active()&&T.bus.v[0]==tfx::sinfo(0).def);
  T.reset();}
 S.reset();CHECK(live_pages==0);
 std::printf("%s: %d track-effects checks, %d failures\n",failures?"FAIL":"PASS",checks,failures);
 return failures?1:0;
}
