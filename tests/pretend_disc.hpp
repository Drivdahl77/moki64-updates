// A pretend disc drive for tests/disc.cpp and tests/optical.cpp.
#pragma once
#include "disc.hpp"
#include <vector>
#include <cstring>
#include <cstdlib>
#include <cstdio>
using B=std::vector<uint8_t>;
struct Pretend{
 B iso;uint32_t iso_at=0;std::vector<disc::Track> toc;uint32_t end=0,session=0;bool in=true;int fail=0;unsigned change=0;long reads=0,bad_sector=-1;
 static uint8_t music(uint32_t lba,unsigned i){return uint8_t(lba*31+i*7+(i>>8));}
 static bool packet(void* c,const uint8_t* d,uint8_t* to,unsigned len,unsigned,disc::Sense& s){
  auto& p=*(Pretend*)c;const auto no=[&](int k,int a){s.key=uint8_t(k);s.asc=uint8_t(a);return false;};
  const auto b32=[](const uint8_t*q){return uint32_t(q[0])<<24|uint32_t(q[1])<<16|uint32_t(q[2])<<8|q[3];};
  const auto w32=[](uint8_t*q,uint32_t v){q[0]=uint8_t(v>>24);q[1]=uint8_t(v>>16);q[2]=uint8_t(v>>8);q[3]=uint8_t(v);};
  if(p.fail){--p.fail;return no(3,0x11);}
  if(p.change){--p.change;return no(6,0x28);}
  if(d[0]==0x1b){p.in=d[4]==3;return true;}
  if(d[0]==0x1e)return true;
  if(!p.in)return no(2,0x3a);
  switch(d[0]){
   case 0:return true;case 0xbb:return true;
   case 0x25:if(p.toc.empty()&&p.iso.empty())return no(3,2);w32(to,p.end-1);w32(to+4,2048);return true;
   case 0x43:{B b(4);if(p.toc.empty())return no(3,2);
    if(d[2]==1){b[1]=10;b[2]=b[3]=1;b.resize(12);w32(&b[8],p.session);}
    else{for(auto&t:p.toc){B e{0,uint8_t(t.data?0x14:0x10),t.n,0,0,0,0,0};w32(&e[4],t.first);b.insert(b.end(),e.begin(),e.end());}B e{0,0x10,0xaa,0,0,0,0,0};w32(&e[4],p.end);b.insert(b.end(),e.begin(),e.end());b[0]=uint8_t((b.size()-2)>>8);b[1]=uint8_t(b.size()-2);b[2]=1;b[3]=uint8_t(p.toc.size());}
    memcpy(to,b.data(),b.size()<len?b.size():len);return true;}
   case 0x28:{++p.reads;const uint32_t a=b32(d+2),n=uint32_t(d[7]<<8|d[8]);if(len!=n*2048||n>16)abort();if(a+n>p.end)return no(5,0x21);
    if(p.bad_sector>=long(a)&&p.bad_sector<long(a+n))return no(3,0x11);
    for(uint32_t i=0;i<n;++i){const uint64_t o=(uint64_t(a)+i-p.iso_at)*2048;if(a+i<p.iso_at||o+2048>p.iso.size())return no(5,0x64);memcpy(to+i*2048,&p.iso[o],2048);}return true;}
   case 0xbe:{++p.reads;const uint32_t a=b32(d+2),n=uint32_t(d[7]<<8|d[8]);if(len!=n*2352||len>32768||d[9]!=0x10||d[1]!=4)abort();
    for(uint32_t i=0;i<n;++i){bool ok=false;for(size_t t=0;t<p.toc.size();++t){const uint32_t e=t+1<p.toc.size()?p.toc[t+1].first:p.end;if(!p.toc[t].data&&a+i>=p.toc[t].first&&a+i<e)ok=true;}if(!ok)return no(5,0x64);
     for(unsigned k=0;k<2352;++k)to[i*2352+k]=music(a+i,k);}return true;}
  }
  return no(5,0x20);}
};
static B load(const char*p){FILE*f=fopen(p,"rb");B b;fseek(f,0,SEEK_END);b.resize(size_t(ftell(f)));rewind(f);if(fread(b.data(),1,b.size(),f)!=b.size())exit(2);fclose(f);return b;}
