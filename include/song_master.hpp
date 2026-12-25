// Mastering finished songs one after the other (0.88.0), with the chain of Moki Studio's Mastering page (apps/studio/master.hpp) and its Match loudness:
// the same style and the same loudness for all of them. The song comes from burn::Song (any .wav, or an MP3), and is kept at 44100 or 48000 a second.
// Pure logic, in small steps. tests/song_master.cpp compares it with what Studio itself writes.
#pragma once
#include "burn.hpp"
#include "../apps/studio/master.hpp"
namespace album{
namespace mx=studio::mfx;
struct Master{
 mx::Mastering chain;burn::Song* song=nullptr;uint8_t* out=nullptr;uint64_t at=0;int pass=0;bool writing=false,done=false,silent=false;int32_t loudness=-1000,target=0;uint8_t raw[1024];
 static constexpr int most_passes=5;                                    // like Studio: one to measure, at most four to get closer; then one to write
 static uint64_t bytes(const burn::Song& s){return 44+s.out*4;}
 uint64_t all()const{return song->out+mx::Mastering::latency();}
 void begin(burn::Song& s,uint8_t* to,int style,int loud){
  song=&s;out=to;chain.init();chain.set.on=true;mx::apply_preset(chain.set,style);chain.set.target=uint8_t(loud);target=mx::targets[loud];chain.loud.cd=s.goal()==44100;chain.changed=true;
  pass=0;writing=done=silent=false;loudness=-1000;rewind();}
 void rewind(){at=0;chain.reset();chain.reset_meters();}
 bool closer(){                                                         // Studio's match_step
  const int delta=target-loudness;if(delta>-2&&delta<2)return false;
  auto& v=chain.set.v;const int gain=mx::value(mx::P_LGAIN,v[mx::P_LGAIN])+(v[mx::P_INPUT]<24?mx::value(mx::P_INPUT,v[mx::P_INPUT]):0);
  int want=gain+delta;if(want>240)want=240;if(want<-120)want=-120;if(want==gain)return false;
  if(want>=0){v[mx::P_LGAIN]=uint8_t(want);if(v[mx::P_INPUT]<24)v[mx::P_INPUT]=24;}else{v[mx::P_LGAIN]=0;v[mx::P_INPUT]=uint8_t(mx::index_of(mx::P_INPUT,want));}
  chain.set.lim_on=true;chain.changed=true;return true;}
 void header(){
  static constexpr uint8_t h[44]={'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,0,0,0,0,0,0,0,0,4,0,16,0,'d','a','t','a',0,0,0,0};
  for(unsigned i=0;i<44;++i)out[i]=h[i];
  const auto put=[&](unsigned o,uint32_t v){for(unsigned i=0;i<4;++i)out[o+i]=uint8_t(v>>(8*i));};
  const uint32_t n=uint32_t(song->out*4);put(4,n+36);put(24,song->goal());put(28,song->goal()*4);put(40,n);}
 // 256 moments. True while there is more.
 bool step(){
  if(done)return false;
  if(at>=all()){
   loudness=chain.loud.integrated();
   if(writing){done=true;return false;}
   ++pass;silent=loudness<=-1000;
   if(silent||pass>=most_passes||!closer()){writing=true;header();}
   rewind();return true;}
  const unsigned n=all()-at<256?unsigned(all()-at):256;song->make(at,n,raw);
  for(unsigned i=0;i<n;++i){
   int32_t l=int32_t(int16_t(raw[4*i]|raw[4*i+1]<<8))*256,r=int32_t(int16_t(raw[4*i+2]|raw[4*i+3]<<8))*256;chain.process(l,r);chain.measure(l,r);
   const uint64_t o=at+i;
   if(writing){const int16_t a=chain.out16(l),b=chain.out16(r);if(o>=unsigned(mx::Mastering::latency())){uint8_t* q=out+44+(o-unsigned(mx::Mastering::latency()))*4;q[0]=uint8_t(a);q[1]=uint8_t(a>>8);q[2]=uint8_t(b);q[3]=uint8_t(b>>8);}}
  }
  at+=n;return true;}
 unsigned percent()const{const unsigned p=unsigned(at*100/all());return writing?75+p/4:pass<4?pass*18+p*18/100:72;}
};
}
