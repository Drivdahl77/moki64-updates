// Host test for Moki Studio's spectrum analyzer (0.32.0, apps/studio/spectrum.hpp): a tone lights
// its own third-octave band at its level, the neighbours less, far bands hardly at all.
#include <cstdio>
#include <cmath>
#include "../apps/studio/spectrum.hpp"
static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){++failures;std::printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);}}while(0)
using studio::Spectrum;
static Spectrum S;
static void tone(double hz,double amp,int frames){
 for(int i=0;i<frames;++i){const int32_t v=int32_t(std::lround(amp*32767*std::sin(2*M_PI*hz*i/48000)));S.feed(v,v);}
}
int main(){
 S.design();S.clear();
 for(int b=0;b<Spectrum::bands;++b){CHECK(S.take(b)==-900);}           // silence: nothing lit
 struct T{double hz,amp;int band;};
 const T tests[]={{1000,1.0,17},{1000,0.1,17},{25,0.5,1},{100,0.5,7},{4000,0.5,23},{16000,0.5,29},{20000,0.5,30}};
 for(const T& t:tests){
  S.clear();tone(t.hz,t.amp,48000);
  for(int b=0;b<Spectrum::bands;++b){S.take(b);}   // settle, then look
  tone(t.hz,t.amp,24000);
  int32_t lv[Spectrum::bands];
  for(int b=0;b<Spectrum::bands;++b){lv[b]=S.take(b);}
  const double want=200*std::log10(t.amp);
  std::printf("%6.0f Hz at %+5.1f dB: own band %+5.1f, neighbours %+5.1f %+5.1f, two away %+5.1f, far %+5.1f\n",t.hz,want/10,lv[t.band]/10.0,
   t.band?lv[t.band-1]/10.0:-99,t.band<30?lv[t.band+1]/10.0:-99,t.band>1?lv[t.band-2]/10.0:-99,lv[t.band>15?2:28]/10.0);
  // within 1 dB in its own band (1.5 dB up top: a 16 kHz tone sampled at 48 kHz peaks at 0.87 of itself)
  CHECK(std::abs(lv[t.band]-want)<=(t.hz>10000?15:10));
  for(int b=0;b<Spectrum::bands;++b){if(b!=t.band)CHECK(lv[b]<=lv[t.band]);}
  if(t.band>1)CHECK(lv[t.band-2]<lv[t.band]-100);                        // two bands away: 10 dB down or more
  if(t.band<29)CHECK(lv[t.band+2]<lv[t.band]-100);
  CHECK(lv[t.band>15?2:28]<lv[t.band]-300);                              // far away: 30 dB down or more
 }
 // full-scale noise does not overflow or stick
 S.clear();uint32_t r=1;
 for(int i=0;i<96000;++i){r=r*1664525u+1013904223u;const int32_t v=int32_t(r>>16)-32768;S.feed(v,v);}
 for(int b=0;b<Spectrum::bands;++b){const int32_t x=S.take(b);CHECK(x>-400&&x<=60);}
 S.clear();
 for(int i=0;i<48000;++i){S.feed(0,0);}
 for(int b=0;b<Spectrum::bands;++b){S.take(b);}
 for(int i=0;i<4800;++i){S.feed(0,0);}
 for(int b=0;b<Spectrum::bands;++b){CHECK(S.take(b)<-700);}   // and falls quiet again
 std::printf("%s: %d spectrum checks, %d failures\n",failures?"FAIL":"PASS",checks,failures);
 return failures?1:0;
}
