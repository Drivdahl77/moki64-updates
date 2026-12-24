// MOKI 64 0.64.0: reads the headers of a small static x86-64 program (ELF) and says what to map where.
// Freestanding and checked on the host (tests/elf_loader.cpp). Nothing here touches memory it was not given.
#pragma once
#include <stdint.h>
#include <stddef.h>
namespace elf {
struct Segment{uint64_t vaddr,memsz,filesz,offset;bool write,exec;};
constexpr unsigned max_segments=8;
struct Plan{Segment seg[max_segments];unsigned count=0;uint64_t entry=0,pages=0,end=0;};
inline uint16_t u16(const uint8_t* p){return uint16_t(p[0]|(p[1]<<8));}
inline uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline uint64_t u64(const uint8_t* p){return uint64_t(u32(p))|(uint64_t(u32(p+4))<<32);}
// Returns nullptr when the file is a usable program whose every byte lands inside [low,high); else a plain reason.
// The program may not ask for memory that is both writable and runnable.
inline const char* plan(const uint8_t* f,size_t size,uint64_t low,uint64_t high,uint64_t max_pages,Plan& out,bool empty_later=false){   // empty_later: memory that starts out as zeros does not count (it is given when touched)
 out=Plan{};
 if(size<64||f[0]!=0x7f||f[1]!='E'||f[2]!='L'||f[3]!='F')return "NOT A PROGRAM FILE.";
 if(f[4]!=2||f[5]!=1)return "NOT A 64-BIT PROGRAM.";
 if(u16(f+16)!=2)return "THE PROGRAM IS NOT A FIXED-ADDRESS PROGRAM.";
 if(u16(f+18)!=62)return "THE PROGRAM IS NOT FOR THIS PROCESSOR.";
 const uint64_t entry=u64(f+24),phoff=u64(f+32);const unsigned phentsize=u16(f+54),phnum=u16(f+56);
 if(phentsize<56||phnum==0||phnum>16)return "THE PROGRAM HAS AN ODD HEADER.";
 if(phoff>size||uint64_t(phnum)*phentsize>size-phoff)return "THE PROGRAM FILE IS CUT SHORT.";
 uint64_t pages=0;
 for(unsigned i=0;i<phnum;++i){
  const uint8_t* h=f+phoff+uint64_t(i)*phentsize;
  if(u32(h)!=1)continue;                                   // only the parts to load
  const uint32_t flags=u32(h+4);const uint64_t off=u64(h+8),va=u64(h+16),fsz=u64(h+32),msz=u64(h+40);
  if(msz==0)continue;
  if(out.count>=max_segments)return "THE PROGRAM HAS TOO MANY PARTS.";
  if(fsz>msz)return "THE PROGRAM HAS A BAD PART.";
  if(off>size||fsz>size-off)return "THE PROGRAM FILE IS CUT SHORT.";
  if(va<low||va>=high||msz>high-va)return "THE PROGRAM WANTS MEMORY IT MAY NOT HAVE.";
  const bool w=(flags&2)!=0,x=(flags&1)!=0;
  if(w&&x)return "THE PROGRAM WANTS MEMORY THAT IS WRITABLE AND RUNNABLE.";
  const uint64_t first=va&~0xfffull,last=(va+msz+0xfff)&~0xfffull;
  for(unsigned k=0;k<out.count;++k){const uint64_t a=out.seg[k].vaddr&~0xfffull,b=(out.seg[k].vaddr+out.seg[k].memsz+0xfff)&~0xfffull;if(first<b&&a<last)return "THE PROGRAM'S PARTS OVERLAP.";}
  const uint64_t counted=empty_later&&w?((va+fsz+0xfff)&~0xfffull):last;pages+=(counted-first)/4096;if(last>out.end)out.end=last;if(pages>max_pages)return "THE PROGRAM IS TOO BIG.";
  out.seg[out.count++]={va,msz,fsz,off,w,x};
 }
 if(!out.count)return "THE PROGRAM HAS NOTHING TO LOAD.";
 bool runs=false;for(unsigned k=0;k<out.count;++k)if(out.seg[k].exec&&entry>=out.seg[k].vaddr&&entry<out.seg[k].vaddr+out.seg[k].memsz)runs=true;
 if(!runs)return "THE PROGRAM STARTS OUTSIDE ITS OWN CODE.";
 out.entry=entry;out.pages=pages;return nullptr;
}
}
