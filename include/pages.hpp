#pragma once
#include <stdint.h>
#include <stddef.h>
namespace mokie {
// Bounded to the first 1 GiB. 0 = excluded, 1 = free, 2 = allocated.
struct Pages {
 static constexpr uint64_t size=4096, limit=1ull<<30, count=limit/size;
 uint8_t state[count]{};
 uint64_t available=0, managed=0, next=0;
 void usable(uint64_t base,uint64_t length){
  if(base>=limit||!length||length>UINT64_MAX-base)return;
  uint64_t end=base+length;if(end>limit)end=limit;
  uint64_t first=(base+size-1)/size,last=end/size;
  for(uint64_t p=first;p<last;++p)if(!state[p]){state[p]=1;++available;++managed;}
 }
 void reserve(uint64_t base,uint64_t length){
  if(base>=limit||!length)return;
  uint64_t end=length>limit-base?limit:base+length;
  for(uint64_t p=base/size;p<(end+size-1)/size;++p)if(state[p]){
   if(state[p]==1)--available;
   state[p]=0;--managed;
  }
 }
 uint64_t alloc(){
  if(!available)return 0;
  for(uint64_t n=0;n<count;++n){uint64_t p=(next+n)%count;
   if(state[p]==1){state[p]=2;--available;next=(p+1)%count;return p*size;}}
  return 0;
 }
 bool free(uint64_t address){
  if(!address||address%size||address>=limit||state[address/size]!=2)return false;
  state[address/size]=1;++available;return true;
 }
};
// 0.82.0: memory from 1 GiB up, to 64 GiB. Only programs get it: the system's own pages and everything a device reads or writes
// by itself (network, USB, sound, disk) stay in Pages above, because some devices cannot reach higher.
struct HighPages {
 static constexpr uint64_t size=4096, first=1ull<<30, limit=64ull<<30, count=(limit-first)/size, words=(count+63)/64;
 uint64_t mine[words]{}, spare[words]{};      // a bit for each page: is it ours to give, and is it free now
 uint64_t available=0, managed=0, next=0;
 void usable(uint64_t base,uint64_t length){
  if(length>UINT64_MAX-base)return;
  uint64_t end=base+length;if(end>limit)end=limit;
  if(base<first)base=first;
  if(end<=base)return;
  for(uint64_t p=(base+size-1)/size;p<end/size;++p){const uint64_t i=p-first/size,b=1ull<<(i&63);if(!(mine[i/64]&b)){mine[i/64]|=b;spare[i/64]|=b;++available;++managed;}}
 }
 void reserve(uint64_t base,uint64_t length){
  if(!length||base>=limit)return;
  uint64_t end=length>limit-base?limit:base+length;
  if(end<=first)return;
  if(base<first)base=first;
  for(uint64_t p=base/size;p<(end+size-1)/size;++p){const uint64_t i=p-first/size,b=1ull<<(i&63);if(mine[i/64]&b){if(spare[i/64]&b)--available;mine[i/64]&=~b;spare[i/64]&=~b;--managed;}}
 }
 uint64_t alloc(){
  if(!available)return 0;
  for(uint64_t n=0;n<words;++n){const uint64_t w=(next+n)%words;if(!spare[w])continue;
   const unsigned b=unsigned(__builtin_ctzll(spare[w]));spare[w]&=spare[w]-1;--available;next=w;return first+(w*64+b)*size;}
  return 0;
 }
 bool free(uint64_t a){
  if(a<first||a>=limit||a%size)return false;
  const uint64_t i=(a-first)/size,b=1ull<<(i&63);if(!(mine[i/64]&b)||(spare[i/64]&b))return false;
  spare[i/64]|=b;++available;return true;
 }
};
}
