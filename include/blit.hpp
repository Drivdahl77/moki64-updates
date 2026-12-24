// MOKI 64 0.66.9: the window canvas. A program outside the kernel draws a picture into its own memory and asks the
// kernel to copy it into its window (system call 17). Each pixel is 0xAARRGGBB: alpha 255 is copied as it is, alpha 0
// is skipped (so the window shows through), anything in between is blended over what is already on the screen.
// This file is only the copying; the checks on the program's memory are done by the caller (kernel/calc.inc).
#pragma once
#include <stdint.h>

namespace blit {
constexpr int max_side=4096;          // widest or tallest picture in one call
constexpr uint32_t max_stride=8192;   // pixels per row in the program's memory

struct Request{int32_t x,y,w,h;uint32_t stride,flags;uint64_t pixels;};   // what the program hands over (32 bytes)

// Is the request sane? Fills in how many bytes of the program's memory it reads.
inline bool check(const Request& q,uint64_t& bytes){
 if(q.w<=0||q.h<=0||q.w>max_side||q.h>max_side)return false;
 if(q.stride<uint32_t(q.w)||q.stride>max_stride||(q.pixels&3))return false;
 bytes=(uint64_t(q.h-1)*q.stride+uint64_t(q.w))*4;
 return true;
}

// Copies the picture to the screen buffer `dst` (dw x dh pixels, colour channels at the given bit shifts),
// at (x,y) in screen pixels, staying inside the clip rectangle (cx,cy,cw,ch). Returns the number of pixels drawn.
inline uint64_t copy(uint32_t* dst,int dw,int dh,int cx,int cy,int cw,int ch,unsigned rs,unsigned gs,unsigned bs,
                     int x,int y,int w,int h,const uint32_t* src,uint32_t stride){
 int x0=x,y0=y,x1=x+w,y1=y+h;
 if(x0<cx)x0=cx;
 if(y0<cy)y0=cy;
 if(x1>cx+cw)x1=cx+cw;
 if(y1>cy+ch)y1=cy+ch;
 if(x0<0)x0=0;
 if(y0<0)y0=0;
 if(x1>dw)x1=dw;
 if(y1>dh)y1=dh;
 const uint32_t keep=~((255u<<rs)|(255u<<gs)|(255u<<bs));
 uint64_t drawn=0;
 for(int py=y0;py<y1;++py){
  uint32_t* row=dst+uint64_t(py)*uint64_t(dw);
  const uint32_t* s=src+uint64_t(py-y)*stride;
  for(int px=x0;px<x1;++px){
   const uint32_t p=s[px-x];
   const unsigned a=p>>24;
   if(!a)continue;
   const unsigned r=(p>>16)&255,g=(p>>8)&255,b=p&255;
   if(a==255){row[px]=(row[px]&keep)|(r<<rs)|(g<<gs)|(b<<bs);++drawn;continue;}
   const uint32_t d=row[px];
   const unsigned nr=(r*a+((d>>rs)&255)*(255-a)+127)/255;
   const unsigned ng=(g*a+((d>>gs)&255)*(255-a)+127)/255;
   const unsigned nb=(b*a+((d>>bs)&255)*(255-a)+127)/255;
   row[px]=(d&keep)|(nr<<rs)|(ng<<gs)|(nb<<bs);++drawn;
  }
 }
 return drawn;
}
}  // namespace blit
