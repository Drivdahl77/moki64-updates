#pragma once
#include <stdint.h>
namespace joe {
constexpr bool span(uint64_t base,uint64_t size) { return size && base <= UINT64_MAX-size; }
constexpr bool framebuffer(uint64_t w,uint64_t h,uint64_t pitch,uint16_t bpp,
 uint8_t model,uint8_t rs,uint8_t gs,uint8_t bs,uint8_t r,uint8_t g,uint8_t b) {
 if(w<640 || h<480 || w>4096 || h>2160 || bpp!=32 || model!=1) return false;
 if(pitch<w*4 || pitch>65536 || !span(0,pitch*h)) return false;
 if(rs!=8 || gs!=8 || bs!=8 || r>24 || g>24 || b>24) return false;
 uint32_t rm=255u<<r,gm=255u<<g,bm=255u<<b;
 return !(rm&gm) && !(rm&bm) && !(gm&bm);
}
}
