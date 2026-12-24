// Host tests for auto-tune's sound side (0.33.2, apps/studio/pitch.hpp): pitch is heard within a
// few cents; make_tune pulls toward the key's notes by the strength and at the speed asked;
// rendering moves the pitch by that much and leaves untouched readings as they were; guess_key.
#include <cstdio>
#include <cmath>
#include <vector>
#include "../apps/studio/pitch.hpp"
static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){++failures;std::printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);}}while(0)
using namespace studio;
static pitch::Editor E;
static std::vector<int16_t> voice;
// a sung-like tone: a fundamental and falling harmonics (a voice's buzz), at `cents`, with vibrato
static void sing(double from_s,double to_s,double cents,double vib=0,double amp=0.4){
 static double phase=0;
 for(uint32_t f=uint32_t(from_s*48000);f<uint32_t(to_s*48000);++f){
  const double c=cents+vib*std::sin(2*M_PI*5.5*f/48000);
  const double hz=440*std::pow(2,(c-6900)/1200);phase+=2*M_PI*hz/48000;
  double v=0;for(int k=1;k<=8;++k)v+=std::sin(k*phase)/k;
  voice[f]=int16_t(std::lround(amp*12000*v));
 }
}
// the pitch of out[] over a stretch, measured with the editor's own ear
static double heard(const std::vector<int16_t>& w,uint32_t a,uint32_t b){
 static pitch::Editor M;M.listen([&](uint32_t f){return f>=a&&f<b?w[f]:int16_t(0);},uint32_t(w.size()));
 double s=0;int n=0;for(uint32_t h=(a+4800)/pitch::hop;h<(b-4800)/pitch::hop;++h)if(M.cents[h]){s+=M.cents[h];++n;}
 return n?s/n:0;
}
int main(){
 // ---- hearing: steady tones across the range, within 15 cents
 for(double c:{3600.0,4500.0,5700.0,6400.0,7200.0,7900.0}){
  voice.assign(48000,0);sing(0,1,c);
  E.listen([&](uint32_t f){return voice[f];},48000);
  double s=0;int n=0;for(uint32_t h=20;h<170;++h)if(E.cents[h]){s+=E.cents[h];++n;}
  std::printf("tone at %.0f cents: heard %.1f (%d of 150 readings)\n",c,n?s/n:0,n);
  CHECK(n>140&&std::fabs(s/n-c)<15);
 }
 // ---- the key's notes
 CHECK(pitch::Editor::in_scale(60,0,0)&&!pitch::Editor::in_scale(61,0,0)&&pitch::Editor::in_scale(66,7,0)&&!pitch::Editor::in_scale(65,7,0));   // C major; G major has F#, not F
 CHECK(pitch::Editor::in_scale(63,0,1)&&!pitch::Editor::in_scale(64,0,1)&&pitch::Editor::in_scale(61,0,2));                                  // C minor has Eb; "all" has everything
 CHECK(pitch::Editor::nearest(6030,0,0)==6000);
 CHECK(pitch::Editor::nearest(6130,0,0)==6200&&pitch::Editor::nearest(6120,0,2)==6100&&pitch::Editor::nearest(6470,0,0)==6500);   // C# is not in C major: D; E+70 is nearer F
 CHECK(pitch::Editor::speed_ms(100)==0&&pitch::Editor::speed_ms(50)==100&&pitch::Editor::speed_ms(0)==400);
 // ---- three sung notes, each a little off: C4 +30, E4 -25, G4 +40, with vibrato
 voice.assign(48000*3,0);
 sing(0.20,0.80,6030,20);sing(0.95,1.60,6375,20);sing(1.70,2.60,6740,20);
 const uint32_t N=uint32_t(voice.size());auto get=[&](uint32_t f){return voice[f];};
 E.listen(get,N);
 auto mean=[&](const int16_t* x,double a,double b){double s=0;int n=0;for(uint32_t h=uint32_t(a*48000)/256;h<uint32_t(b*48000)/256;++h)if(E.cents[h]){s+=x[h];++n;}return n?s/n:0;};
 auto moved=[&](double a,double b){double s=0;int n=0;for(uint32_t h=uint32_t(a*48000)/256;h<uint32_t(b*48000)/256;++h)if(E.cents[h]){s+=E.cents[h]+E.tune[h];++n;}return n?s/n:0;};
 std::printf("heard: %.1f %.1f %.1f\n",mean(E.cents,0.3,0.7),mean(E.cents,1.05,1.5),mean(E.cents,1.8,2.5));
 // the robot: speed 100, all the way - every reading right on the note, vibrato and all flattened
 E.make_tune(0,0,100,100,0,E.hops);
 {int worst=0;for(uint32_t h=0;h<E.hops;++h)if(E.cents[h]&&E.tune[h]){const int c=E.cents[h]+E.tune[h];const int d=c-(c+50)/100*100;if(std::abs(d)>worst)worst=std::abs(d);}
  std::printf("speed 100: worst %d cents off a note\n",worst);CHECK(worst<=1);}
 CHECK(std::fabs(moved(0.3,0.7)-6000)<2&&std::fabs(moved(1.05,1.5)-6400)<2&&std::fabs(moved(1.8,2.5)-6700)<2);
 // natural: speed 50 (100 ms) - the held part of each note gets there, the vibrato stays
 E.make_tune(0,0,50,100,0,E.hops);
 std::printf("speed 50: %.1f %.1f %.1f\n",moved(0.4,0.75),moved(1.15,1.55),moved(1.9,2.55));
 CHECK(std::fabs(moved(0.4,0.75)-6000)<6&&std::fabs(moved(1.15,1.55)-6400)<6&&std::fabs(moved(1.9,2.55)-6700)<6);
 {double vin=0,vout=0;int n=0;const double m0=mean(E.cents,1.9,2.55),m1=moved(1.9,2.55);
  for(uint32_t h=uint32_t(1.9*48000)/256;h<uint32_t(2.55*48000)/256;++h)if(E.cents[h]){vin+=(E.cents[h]-m0)*(E.cents[h]-m0);vout+=(E.cents[h]+E.tune[h]-m1)*(E.cents[h]+E.tune[h]-m1);++n;}
  std::printf("vibrato kept: %.0f%%\n",100*std::sqrt(vout/vin));CHECK(vout>vin*0.25);}
 // half strength: half way
 E.make_tune(0,0,100,50,0,E.hops);
 CHECK(std::fabs(moved(0.3,0.7)-6015)<3&&std::fabs(moved(1.8,2.5)-6720)<3);
 // only readings in the range move
 E.make_tune(0,0,100,100,uint32_t(0.9*48000)/256,uint32_t(1.65*48000)/256);
 {bool outside=true;for(uint32_t h=0;h<E.hops;++h)if((h<uint32_t(0.9*48000)/256||h>=uint32_t(1.65*48000)/256)&&E.tune[h])outside=false;CHECK(outside);}
 // in E major, G4 +40 goes to G#4 (G is not in the key)
 E.make_tune(4,0,100,100,0,E.hops);CHECK(std::fabs(moved(1.8,2.5)-6800)<2);
 // the key: C, E and G sung -> C major
 {int k=-1,sc=-1;CHECK(E.guess_key(0,E.hops,k,sc)&&k==0&&sc==0);std::printf("guessed key %d scale %d\n",k,sc);}
 // A minor: A, C, E, A held longest
 {std::vector<int16_t> keep=voice;voice.assign(48000*4,0);sing(0.1,1.4,5700,0);sing(1.5,2.0,6000);sing(2.1,2.6,6400);sing(2.7,3.9,5700);
  E.listen(get,uint32_t(voice.size()));int k=-1,sc=-1;CHECK(E.guess_key(0,E.hops,k,sc));std::printf("guessed key %d scale %d (A minor is 9 1)\n",k,sc);CHECK(k==9&&sc==1);
  voice=keep;E.listen(get,N);}
 // ---- singing it: speed 100 into notes; the rendered voice is heard on the notes
 E.make_tune(0,0,100,100,0,E.hops);
 {std::vector<int16_t> out(N);CHECK(E.render(get,N,0,N,out.data()));
  const double p0=heard(out,uint32_t(0.2*48000),uint32_t(0.8*48000)),p1=heard(out,uint32_t(0.95*48000),uint32_t(1.6*48000)),p2=heard(out,uint32_t(1.7*48000),uint32_t(2.6*48000));
  std::printf("after tuning: %.1f %.1f %.1f\n",p0,p1,p2);
  CHECK(std::fabs(p0-6000)<10&&std::fabs(p1-6400)<10&&std::fabs(p2-6700)<10);
  double eo=0,ei=0;for(uint32_t f=uint32_t(1.0*48000);f<uint32_t(1.5*48000);++f){eo+=double(out[f])*out[f];ei+=double(voice[f])*voice[f];}
  std::printf("loudness %+.1f dB\n",10*std::log10(eo/ei));CHECK(std::fabs(10*std::log10(eo/ei))<1.5);}
 // a big move (a fifth down) still lands, and nothing moved comes back as it was
 for(uint32_t h=0;h<E.hops;++h)E.tune[h]=0;
 for(uint32_t h=uint32_t(1.0*48000)/256;h<uint32_t(1.55*48000)/256;++h)E.tune[h]=-700;
 {std::vector<int16_t> out(N);CHECK(E.render(get,N,0,N,out.data()));
  const double p=heard(out,uint32_t(0.95*48000),uint32_t(1.6*48000));std::printf("down 700: %.1f\n",p);CHECK(std::fabs(p-5675)<25);
  double e=0,sig=0;for(uint32_t f=uint32_t(0.25*48000);f<uint32_t(0.75*48000);++f){const double d=out[f]-voice[f];e+=d*d;sig+=double(voice[f])*voice[f];}
  std::printf("untouched note: %.1f dB of difference\n",10*std::log10(e/sig+1e-12));CHECK(e<sig*1e-4);}
 // ---- silence and noise: no pitch, nothing to guess
 voice.assign(48000,0);E.listen([&](uint32_t f){return voice[f];},48000);
 {int n=0;for(uint32_t h=0;h<E.hops;++h)if(E.cents[h])++n;CHECK(n==0);int k,sc;CHECK(!E.guess_key(0,E.hops,k,sc));}
 {uint32_t r=7;for(auto& v:voice){r=r*1664525u+1013904223u;v=int16_t(int32_t(r>>16)-32768)/4;}}
 E.listen([&](uint32_t f){return voice[f];},48000);{int n=0;for(uint32_t h=0;h<E.hops;++h)if(E.cents[h])++n;std::printf("noise: %d pitched readings of %u\n",n,E.hops);CHECK(uint32_t(n)<E.hops/10);}
 // period and ratio helpers
 CHECK(std::abs(int(pitch::period_q8(6900))-int(48000*256/440))<=2);
 CHECK(std::abs(int(pitch::period_q8(3600))-int(48000*256/(440*std::pow(2,-33/12.0))))<=40);
 CHECK(std::abs(pitch::ratio_q30(1200)-(int64_t(2)<<30))<2000&&pitch::ratio_q30(0)==int64_t(1)<<30);
 std::printf("%s: %d pitch checks, %d failures\n",failures?"FAIL":"PASS",checks,failures);
 return failures?1:0;
}
