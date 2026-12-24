#pragma once
#include <stdint.h>
#include "perf.hpp"
namespace ata {
inline void out8(uint16_t p,uint8_t v){asm volatile("outb %0,%1"::"a"(v),"Nd"(p));}
inline uint8_t in8(uint16_t p){uint8_t v;asm volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
inline uint16_t in16(uint16_t p){uint16_t v;asm volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
inline void out16(uint16_t p,uint16_t v){asm volatile("outw %0,%1"::"a"(v),"Nd"(p));}
// One sector (256 words) per instruction: a single trap to the emulator instead of 256.
inline void read_words(uint16_t p,void* buffer,unsigned n=256){void* d=buffer;asm volatile("cld; rep insw":"+D"(d),"+c"(n):"d"(p):"memory");}
inline void write_words(uint16_t p,const void* buffer,unsigned n=256){const void* s=buffer;asm volatile("cld; rep outsw":"+S"(s),"+c"(n):"d"(p):"memory");}
inline void delay(){for(unsigned i=0;i<4;++i)(void)in8(0x3f6);}
// 0.29.6: after the first few looks at the status, a short pause between looks. Every look is a
// trip into QEMU, and a tight loop of them can keep QEMU from finishing the very write we are
// waiting for (saving a song to B: took minutes on some computers). A ready disk still answers
// on the first looks, so nothing gets slower.
inline void rest(){for(unsigned i=0;i<400;++i)asm volatile("pause");}
inline bool wait(bool data=false){for(unsigned n=0;n<4000000;++n){++perf::polls;uint8_t s=in8(0x1f7);if(s==0xff||!s)return false;if(!(s&0x80)){if(s&0x21)return false;if(!data||(s&8))return true;}if(n<32)asm volatile("pause");else rest();}++perf::timeouts;return false;}
struct Disk {
 unsigned unit=0;bool present=false;uint64_t sectors=0;
 bool multi=false;   // 0.27.0: 8 sectors (one 4 KB block) per command, see enable_multi()
 bool init(unsigned selected=0){unit=selected;out8(0x3f6,2);out8(0x1f6,uint8_t(0xa0|(unit<<4)));delay();out8(0x1f2,0);out8(0x1f3,0);out8(0x1f4,0);out8(0x1f5,0);out8(0x1f7,0xec);delay();if(!wait(true)||in8(0x1f4)||in8(0x1f5))return false;
 uint16_t id[256];for(auto& w:id)w=in16(0x1f0);delay();if(!wait()||!(id[49]&(1u<<9))||!(id[83]&(1u<<12)))return false;
 if((id[106]&0xc000)==0x4000&&(id[106]&(1u<<12))&&(id[117]!=256||id[118]))return false;
 sectors=uint64_t(id[60])|(uint64_t(id[61])<<16);
 // Prototype only: one explicitly attached 128 MiB legacy IDE data disk.
 present=unit?(sectors>=131072&&sectors<=268435456):sectors==262144;
 if(present&&(id[47]&0xff)>=8)enable_multi();
 return present;
 }
 // 0.27.0: READ/WRITE MULTIPLE moves a whole 4 KB block per command instead of one 512-byte
 // sector: 8 times fewer round trips to the emulated disk, which is most of the time a save
 // takes in QEMU. Turned on only if the drive accepts it and reads block 0 back identically.
 void enable_multi(){
  multi=false;
  out8(0x1f6,uint8_t(0xa0|(unit<<4)));delay();if(!wait())return;
  out8(0x1f2,8);out8(0x1f7,0xc6);delay();if(!wait())return;
  alignas(8) static uint8_t a[4096],b[4096];
  for(unsigned i=0;i<8;++i)if(!sector(i,a+i*512,false))return;
  multi=true;
  if(!block(0,b,false)){multi=false;return;}
  for(unsigned i=0;i<4096;++i)if(a[i]!=b[i]){multi=false;return;}
 }
 bool block(uint32_t lba,void* buffer,bool writing){if(!present||lba+8>sectors)return false;out8(0x1f6,uint8_t(0xe0|(unit<<4)));delay();if(!wait())return false;
 out8(0x1f6,uint8_t(0xe0|(unit<<4)|((lba>>24)&15)));delay();out8(0x1f2,8);out8(0x1f3,uint8_t(lba));out8(0x1f4,uint8_t(lba>>8));out8(0x1f5,uint8_t(lba>>16));out8(0x1f7,writing?0xc5:0xc4);delay();if(!wait(true))return false;
 if(writing)write_words(0x1f0,buffer,2048);else read_words(0x1f0,buffer,2048);
 delay();return wait();}
 bool sector(uint32_t lba,void* buffer,bool writing){if(!present||lba>=sectors)return false;out8(0x1f6,uint8_t(0xe0|(unit<<4)));delay();if(!wait())return false;
 out8(0x1f6,uint8_t(0xe0|(unit<<4)|((lba>>24)&15)));delay();out8(0x1f2,1);out8(0x1f3,uint8_t(lba));out8(0x1f4,uint8_t(lba>>8));out8(0x1f5,uint8_t(lba>>16));out8(0x1f7,writing?0x30:0x20);delay();if(!wait(true))return false;
 if(writing)write_words(0x1f0,buffer);else read_words(0x1f0,buffer);
 delay();return wait();}
 static bool read(void* self,uint64_t block,void* p){perf::Span timing(perf::read_cycles);++perf::reads;if(block>=32768)return false;auto d=(Disk*)self;if(d->multi)return d->block(uint32_t(block*8),p,false);for(unsigned i=0;i<8;++i)if(!d->sector(uint32_t(block*8+i),(uint8_t*)p+i*512,false))return false;return true;}
 static bool write(void* self,uint64_t block,const void* p){perf::Span timing(perf::write_cycles);++perf::writes;if(block>=32768)return false;auto d=(Disk*)self;if(d->multi)return d->block(uint32_t(block*8),const_cast<void*>(p),true);for(unsigned i=0;i<8;++i)if(!d->sector(uint32_t(block*8+i),(void*)((const uint8_t*)p+i*512),true))return false;return true;}
 static bool read_sector(void*self,uint64_t lba,void*p){auto d=(Disk*)self;return lba<d->sectors&&lba<268435456&&d->sector(uint32_t(lba),p,false);}
 static bool write_sector(void*self,uint64_t lba,const void*p){auto d=(Disk*)self;return lba<d->sectors&&lba<268435456&&d->sector(uint32_t(lba),const_cast<void*>(p),true);}
 // 0.29.5: drive B: a cluster at a time. Whole 4 KB pieces go with the same READ/WRITE MULTIPLE
 // command drive C: has used since 0.27.0 (8 sectors per command, checked when the drive starts);
 // what is left over, or a drive without it, goes a sector at a time as before.
 static bool read_run(void* self,uint64_t lba,unsigned count,void* p){auto d=(Disk*)self;uint8_t* b=(uint8_t*)p;
  if(lba+count>d->sectors||lba+count>268435456)return false;
  while(count){if(d->multi&&count>=8){if(!d->block(uint32_t(lba),b,false))return false;lba+=8;b+=4096;count-=8;}else{if(!d->sector(uint32_t(lba),b,false))return false;++lba;b+=512;--count;}}
  return true;}
 static bool write_run(void* self,uint64_t lba,unsigned count,const void* p){auto d=(Disk*)self;uint8_t* b=(uint8_t*)const_cast<void*>(p);
  if(lba+count>d->sectors||lba+count>268435456)return false;
  while(count){if(d->multi&&count>=8){if(!d->block(uint32_t(lba),b,true))return false;lba+=8;b+=4096;count-=8;}else{if(!d->sector(uint32_t(lba),b,true))return false;++lba;b+=512;--count;}}
  return true;}
 static bool flush(void* self){perf::Span timing(perf::flush_cycles);++perf::flushes;auto d=(Disk*)self;out8(0x1f6,uint8_t(0xe0|(d->unit<<4)));delay();if(!d->present||!wait())return false;out8(0x1f7,0xe7);delay();return wait();}
};
}
