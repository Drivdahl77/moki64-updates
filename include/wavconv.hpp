#pragma once
// Sample conversions for the Player (0.60.4). Integer only: the kernel is built without floating-point registers.
#include <stdint.h>
namespace wavconv{
// A 32-bit IEEE float sample (-1.0 .. 1.0, given as its raw bits) to a signed 16-bit sample.
inline int16_t from_float32(uint32_t b){
 const bool neg=(b>>31)!=0;const unsigned exp=(b>>23)&255u;const uint32_t mant=b&0x7fffffu;
 if(exp==0||exp==255)return 0;                          // zero, tiny, infinity or not-a-number: silence
 const int shift=int(exp)-127;                          // value = 1.mant * 2^shift
 uint32_t v;
 if(shift>=0)v=32767;                                   // 1.0 or louder: full scale
 else{
  const int r=8-shift;                                  // (1.mant * 2^23) * 2^shift * 2^15 / 2^23
  v=r>=32?0:(mant|0x800000u)>>r;
  if(v>32767)v=32767;
 }
 return neg?int16_t(-int32_t(v)):int16_t(v);
}
// A signed 32-bit integer sample to 16 bits (keeps the top 16 bits).
inline int16_t from_int32(uint32_t b){return int16_t(b>>16);}
}
