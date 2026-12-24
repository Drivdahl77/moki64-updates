// The engine sound of Moki Flight (0.78.0). The game says how the engine should sound (pitch, loudness, wind noise) and this makes the
// waves: a buzz at the pitch, a quieter one an octave up, a square one an octave down, and noise that comes in puffs with each turn.
// Whole numbers only. The numbers are those of 0.71.66, whose source was lost. No hardware here: tests/synth.cpp runs it on the host.
#pragma once
#include <stdint.h>
namespace synth{
constexpr unsigned max_pitch=6400,max_level=100;
struct Engine{
 uint32_t want_pitch=0,pitch=0;            // in sixteenths of a Hz
 uint32_t want_loud=0,loud=0;              // 0 to 100
 uint32_t want_noise=0,noise=0;            // 0 to 100
 uint32_t p1=0,p2=0,p3=0,rng=1,step=0;     // where each wave is; the noise maker; how far the first wave moves for one sample
 uint32_t made=0;                          // samples made: the glide takes a step every 64
 int32_t low1=0,low2=0,wind=0;             // three filters that take the edge off
};
inline void set(Engine& e,uint64_t pitch,uint64_t loud,uint64_t noise){
 e.want_pitch=uint32_t(pitch>max_pitch?max_pitch:pitch);e.want_loud=uint32_t(loud>max_level?max_level:loud);e.want_noise=uint32_t(noise>max_level?max_level:noise);
}
// An eighth of the way to what is wanted, and at least one step.
inline uint32_t ease(uint32_t now,uint32_t want){const int32_t d=int32_t(want)-int32_t(now);return uint32_t(int32_t(now)+((d>0?d+7:d)>>3));}
// Makes `n` samples and hands each to put(index,value).
template<class Put> void make(Engine& e,unsigned rate,unsigned n,Put put){
 const uint64_t scale=rate?uint64_t(rate)*16:768000;
 for(unsigned i=0;i<n;++i){
  if(!(e.made++&63)){                                                           // glide, so that nothing jumps (a jump is a click)
   e.pitch=uint32_t(int32_t(e.pitch)+(int32_t(e.want_pitch)-int32_t(e.pitch))/24);
   e.loud=ease(e.loud,e.want_loud);e.noise=ease(e.noise,e.want_noise);
   e.step=uint32_t((uint64_t(e.pitch)<<32)/scale);
  }
  e.p1+=e.step;e.p2+=e.step*2;e.p3+=e.step/2;
  e.rng=e.rng*1664525u+1013904223u;
  const int32_t a=int32_t(e.p1>>16),hiss=int32_t(e.rng>>16)-32768;
  int32_t v=(a-32768)/3+(int32_t(e.p2>>16)-32768)/4+(int32_t(e.p3)<0?3000:-3000);
  if(a<=7000)v+=16000+hiss/3;else v+=hiss/12-3000;                      // the bang of a cylinder, then the rest of the turn
  e.low1+=(v-e.low1)>>1;e.low2+=(e.low1-e.low2)>>2;e.wind+=(hiss-e.wind)>>3;
  int32_t o=int32_t(e.loud)*e.low2/110+int32_t(e.noise)*e.wind/90;
  put(i,int16_t(o>32000?32000:o<-32000?-32000:o));
 }
}
}
