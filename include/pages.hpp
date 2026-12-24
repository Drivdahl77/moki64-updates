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
}
