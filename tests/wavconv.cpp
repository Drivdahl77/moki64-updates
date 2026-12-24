// Host test for include/wavconv.hpp: every float checked against the real arithmetic.
#include "wavconv.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
int main(){
 unsigned checks=0;
 auto bits=[](float f){uint32_t b;memcpy(&b,&f,4);return b;};
 assert(wavconv::from_float32(bits(0.0f))==0);assert(wavconv::from_float32(bits(1.0f))==32767);assert(wavconv::from_float32(bits(-1.0f))==-32767);
 assert(wavconv::from_float32(bits(5.0f))==32767&&wavconv::from_float32(bits(-5.0f))==-32767);
 assert(wavconv::from_float32(0x7fc00000u)==0&&wavconv::from_float32(0x7f800000u)==0);   // NaN, infinity
 assert(wavconv::from_float32(bits(1e-12f))==0);checks+=6;
 int worst=0;
 for(int i=-20000;i<=20000;++i){float f=float(i)/20000.0f;int got=wavconv::from_float32(bits(f));int want=int(std::lround(f*32768.0f));if(want>32767)want=32767;if(want<-32767)want=-32767;
  int err=got>want?got-want:want-got;if(err>worst)worst=err;assert(err<=1);++checks;}
 for(float f=1e-6f;f<1.0f;f*=1.37f){int got=wavconv::from_float32(bits(f));int want=int(f*32768.0f);assert(got-want>=-1&&got-want<=1);assert(wavconv::from_float32(bits(-f))==-got);checks+=2;}
 assert(wavconv::from_int32(0x7fffffffu)==32767&&wavconv::from_int32(0x80000000u)==-32768&&wavconv::from_int32(0x00010000u)==1&&wavconv::from_int32(0xffff0000u)==-1);checks+=4;
 printf("WAV conversion tests passed: %u checks (largest float error %d)\n",checks,worst);return 0;}
