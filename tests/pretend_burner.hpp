// A strict pretend CD burner (0.85.0): it keeps what is written to it and counts every breach of the rules. For tests/burn.cpp and tests/optical.cpp.
#pragma once
#include "disc.hpp"
#include <cstring>
#include <vector>
using B=std::vector<uint8_t>;
struct Burner{
 bool in=true,rw=false,dvd=false;int status=0;uint32_t room=359844;              // 0 blank, 1 open, 2 finished
 struct T{bool data;uint32_t first;B d;bool closed=false;};std::vector<T> t;
 bool mode=false,test=false,music=false;int busy=0,full=0,fail_write=-1,ua=0;long writes=0,rules=0;bool locked=false,no_bufe=false,open_track=false,sees=true,no_test=false,implicit=true;uint32_t at=0;unsigned speed=0;
 bool no(disc::Sense&s,int k,int a,int q=0){s.key=uint8_t(k);s.asc=uint8_t(a);s.ascq=uint8_t(q);return false;}
 uint32_t nwa()const{return t.empty()?0:t.back().first+uint32_t(t.back().d.size()/(t.back().data?2048:2352))+(t.back().closed?152:0);}
 static uint32_t b32(const uint8_t*p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}static void w32(uint8_t*p,uint32_t v){p[0]=uint8_t(v>>24);p[1]=uint8_t(v>>16);p[2]=uint8_t(v>>8);p[3]=uint8_t(v);}
 static bool packet(void*c,const uint8_t*d,uint8_t*to,unsigned len,unsigned,disc::Sense&s){return ((Burner*)c)->get(d,to,len,s);}
 static bool out(void*c,const uint8_t*d,const uint8_t*from,unsigned len,unsigned,disc::Sense&s){return ((Burner*)c)->put(d,from,len,s);}
 bool get(const uint8_t*d,uint8_t*to,unsigned len,disc::Sense&s){
  if(d[0]==0x1e){locked=d[4]&1;return true;}
  if(!in)return no(s,2,0x3a);
  if(ua){--ua;return no(s,6,0x28);}
  if(busy&&d[0]!=0x46){--busy;return no(s,2,4,8);}
  switch(d[0]){
   case 0:return true;
   case 0xbb:if(d[4]!=0xff)speed=unsigned(d[4]<<8|d[5]);return true;
   case 0x46:memset(to,0,len);to[7]=dvd?0x11:rw?10:status==2?8:9;return true;
   case 0x51:if(status==2&&!rw&&false)return no(s,5,0x20);memset(to,0,len);to[1]=32;to[2]=uint8_t(status|(rw?16:0));if(len!=34)++rules;return true;
   case 0x52:{memset(to,0,len);if(d[5]!=0xff||d[1]!=1)++rules;if(status==2)return no(s,5,0x21);if(open_track)return no(s,2,4,8);to[7]=1;w32(to+12,nwa());w32(to+16,room-nwa());return true;}
   case 0x5a:memset(to,0,len);to[1]=58;to[8]=5;to[9]=0x32;to[10]=0x40;to[11]=0xc5;to[15]=0;to[8+15]=150;return true;
   case 0x35:if(!open_track)return no(s,5,0x2c);open_track=false;if(implicit&&!test)t.back().closed=true;if(test)t.pop_back();busy=5;return true;
   case 0x5b:if(test)++rules;if(d[2]==1){if(t.empty()||d[5]!=t.size())return no(s,5,0x24);if(t.back().closed)return no(s,5,0x2c);t.back().closed=true;busy=3;return true;}
    if(d[2]==2){if(open_track||t.empty()||!t.back().closed)return no(s,5,0x2c);status=2;busy=9;return true;}return no(s,5,0x24);
   case 0xa1:if(!rw)return no(s,5,0x30);if(d[1]!=0x11)++rules;t.clear();status=0;busy=20;ua=1;return true;
   case 0x25:if(!sees||status!=2)return no(s,5,0x30);w32(to,nwa()-1);w32(to+4,2048);return true;
   case 0x43:{if(!sees||status!=2)return no(s,5,0x30);B b(4);if(d[2]==1){b.resize(12);b[1]=10;}else{for(size_t i=0;i<t.size();++i){B e{0,uint8_t(t[i].data?0x14:0x10),uint8_t(i+1),0,0,0,0,0};w32(&e[4],t[i].first);b.insert(b.end(),e.begin(),e.end());}B e{0,0x10,0xaa,0,0,0,0,0};w32(&e[4],nwa()-152);b.insert(b.end(),e.begin(),e.end());b[0]=uint8_t((b.size()-2)>>8);b[1]=uint8_t(b.size()-2);}
    memcpy(to,b.data(),b.size()<len?b.size():len);return true;}
   case 0x28:case 0xbe:{const uint32_t a=b32(d+2),n=uint32_t(d[7]<<8|d[8]);const bool m=d[0]==0xbe;const unsigned z=m?2352:2048;if(status!=2)return no(s,5,0x30);
    for(uint32_t i=0;i<n;++i){bool ok=false;for(auto&x:t)if(x.data!=m&&a+i>=x.first&&(a+i-x.first+1)*size_t(z)<=x.d.size()){memcpy(to+i*z,&x.d[(a+i-x.first)*size_t(z)],z);ok=true;}if(!ok)return no(s,5,0x21);}return true;}
  }
  return no(s,5,0x20);}
 bool put(const uint8_t*d,const uint8_t*from,unsigned len,disc::Sense&s){
  if(!in)return no(s,2,0x3a);
  if(d[0]==0x55){if(len!=60||d[8]!=60||d[1]!=0x10||from[8]!=5||from[9]!=0x32||(from[10]&15)!=1)++rules;for(int i=0;i<8;++i)if(from[i])++rules;
   if((from[10]&0x40)&&no_bufe)return no(s,5,0x26);if((from[10]&0x10)&&no_test)return no(s,5,0x26);
   test=from[10]&0x10;music=!(from[11]&4);if((from[12]&15)!=(music?0:8)||(from[11]&15)!=(music?0:4)||from[8+15]!=150)++rules;mode=true;return true;}
  if(d[0]!=0x2a)return no(s,5,0x20);
  if(busy){--busy;return no(s,2,4,7);}
  if(full&&++writes%full==0){busy=3;return no(s,2,4,8);}
  const uint32_t a=b32(d+2),n=uint32_t(d[7]<<8|d[8]);if(!mode||!locked||len!=n*(music?2352:2048)||!n||len>32768)++rules;
  if(status==2)return no(s,5,0x30);
  if(!open_track){if(a!=nwa())return no(s,5,0x21);t.push_back({!music,a,{},false});open_track=true;status=test?0:1;}
  if(a!=nwa()){++rules;return no(s,5,0x21);}
  if(fail_write>=0&&!fail_write--)return no(s,3,0x0c);
  if(a+n>room)return no(s,5,0x21);
  auto&x=t.back().d;x.insert(x.end(),from,from+len);return true;}
};
