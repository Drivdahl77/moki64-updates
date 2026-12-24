// Moki Studio 0.32.0: the spectrum analyzer - the row of light bars that shows how much of the
// sound is in each part of the range, from deep bass on the left to the top of the treble.
//
// 31 bands a third of an octave wide (the ISO centres, 20 Hz to 20 kHz), each a band-pass filter
// from master.hpp, on what leaves Moki Studio (after mastering and the master fader). Each band
// keeps the loudest it has been since the screen last looked; the screen turns that into bars.
// Fixed point, like the rest; it only runs while it is on screen.
#pragma once
#include <stdint.h>
#include "master.hpp"

namespace studio {
struct Spectrum {
 static constexpr int bands=31;
 static constexpr int32_t centre_hz[bands]={20,25,32,40,50,63,80,100,125,160,200,250,315,400,500,630,800,1000,1250,1600,2000,2500,3150,4000,5000,6300,8000,10000,12500,16000,20000};
 bool on;                                  // set by the screen while the analyzer is showing
 bool designed;
 mfx::Bq bq[bands];
 mfx::BqState st[bands];
 uint32_t peak[bands];                     // loudest |output| of each band (Q8) since take()
 void design(){
  for(int b=0;b<bands;++b){bq[b]=mfx::design(mfx::BANDPASS,centre_hz[b],43);st[b]={};}   // Q 4.3: a third of an octave
  designed=true;
 }
 void clear(){for(int b=0;b<bands;++b){st[b]={};peak[b]=0;}}
 // One frame of the final output.
 void feed(int32_t l,int32_t r){
  if(!designed)design();
  const int32_t x=(l+r)*128;                // (l+r)/2 in Q8
  for(int b=0;b<bands;++b){
   int32_t y=mfx::run(bq[b],st[b],x);if(y<0)y=-y;
   if(uint32_t(y)>peak[b])peak[b]=uint32_t(y);
  }
 }
 // The loudest of band b since the last look, in tenths of a dB below full scale (0 = full, -900 = nothing).
 int32_t take(int b){
  const uint32_t p=peak[b];peak[b]=0;
  if(p<8)return -900;
  // full scale is 32767 << 8; log2 in Q16, then x 6.0206 dB per doubling
  const int32_t l2=mfx::log2q16(uint64_t(p))-mfx::log2q16(uint64_t(32767)<<8);
  int32_t db10=int32_t(int64_t(l2)*60206/65536/1000);
  return db10<-900?-900:db10>60?60:db10;
 }
};
}  // namespace studio
