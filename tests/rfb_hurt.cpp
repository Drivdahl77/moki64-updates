// 0.102.0: only the part that rfb::Client names is drawn. Drawing it at any moment, and never anything else, must give the whole picture.
#include "../include/rfb.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
static rfb::Room room;static rfb::Client c;static std::vector<uint32_t> seen;
int main(){
 constexpr unsigned W=300,H=200;std::vector<uint8_t> d;const auto b16=[&](unsigned v){d.push_back(uint8_t(v>>8));d.push_back(uint8_t(v));};const auto rect=[&](unsigned x,unsigned y,unsigned a,unsigned b,int k){b16(x);b16(y);b16(a);b16(b);b16(unsigned(k)>>16&0xffff);b16(unsigned(k)&0xffff);};
 for(const char* q="RFB 003.008\n";*q;++q)d.push_back(uint8_t(*q));d.push_back(1);d.push_back(1);b16(0);b16(0);b16(W);b16(H);for(int i=0;i<16;++i)d.push_back(0);b16(0);b16(0);
 srand(3);
 for(int u=0;u<400;++u){const unsigned n=1+unsigned(rand())%5;d.push_back(0);d.push_back(0);b16(n);
  for(unsigned k=0;k<n;++k){const unsigned a=1+unsigned(rand())%60,b=1+unsigned(rand())%40,x=unsigned(rand())%(W-a+1),y=unsigned(rand())%(H-b+1);
   switch(rand()%3){
    case 0:rect(x,y,a,b,0);for(unsigned i=0;i<a*b;++i){for(int j=0;j<3;++j)d.push_back(uint8_t(rand()));d.push_back(0);}break;
    case 1:rect(x,y,a,b,1);b16(unsigned(rand())%(W-a+1));b16(unsigned(rand())%(H-b+1));break;
    default:rect(x,y,a,b,7);d.push_back(0x80);for(int j=0;j<3;++j)d.push_back(uint8_t(rand()));}}}
 c.start(&room);seen.assign(W*H,0);unsigned parts=0;uint64_t drawn=0;
 for(size_t at=0;at<d.size();){size_t k=1+size_t(rand())%4000;if(k>d.size()-at)k=d.size()-at;at+=c.feed(d.data()+at,uint32_t(k));c.out_n=0;assert(c.step());
  if(c.state==c.Running&&rand()%3){++parts;for(uint32_t y=c.hy0;y<c.hy1&&c.hx1;++y)for(uint32_t x=c.hx0;x<c.hx1;++x){seen[y*W+x]=room.px[y*W+x];++drawn;}c.fresh();assert(!memcmp(seen.data(),room.px,W*H*4));}}
 assert(c.updates==400);printf("PASS drawing only what changed: %u parts, %llu of %llu pixels\n",parts,(unsigned long long)drawn,(unsigned long long)parts*W*H);}
