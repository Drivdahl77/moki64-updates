// A strict pretend CD burner (0.85.0): it keeps what is written to it and counts every breach of the rules. For tests/burn.cpp and tests/optical.cpp.
#pragma once
#include "disc.hpp"
#include <cstring>
#include <vector>
using B=std::vector<uint8_t>;
struct Burner{
 bool in=true,rw=false,dvd=false;int status=0;uint32_t room=359844;              // 0 blank, 1 open, 2 finished
 struct T{bool data;uint32_t first;B d;bool closed=false;};std::vector<T> t;
 bool mode=false,test=false,music=false;int busy=0,full=0,fail_write=-1,ua=0;long writes=0,rules=0;bool locked=false,no_bufe=false,open_track=false,sees=true,no_test=false,implicit=true; uint32_t at=0;unsigned speed=0;
 // 0.111.0: the whole disc at once, with titles. takes: which block types and lead-in times this drive accepts (1: type 0, 2: type 3, 4: time zero, 8: the lead-in's time); late: it only says no when the lead-in comes
 int takes=15;bool late=false,knows_sao=true,says_lead=true,tells_titles=true,wrong_titles=false,sao=false,planned=false;uint8_t type=0;B cue,titles;int32_t sao_at=0;uint32_t sao_end=0;static constexpr uint32_t lead_time=(97*60+15)*75+5;
 int32_t lead()const{return int32_t(lead_time)-450150;}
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
   case 0x46:memset(to,0,len);if((d[1]&3)==2){if(d[3]!=0x2e||len!=16)++rules;to[3]=12;to[9]=0x2e;to[11]=4;to[12]=uint8_t(knows_sao?0x67:0x07);return true;}to[7]=dvd?0x11:rw?10:status==2?8:9;return true;
   case 0x51:if(status==2&&!rw&&false)return no(s,5,0x20);memset(to,0,len);to[1]=32;to[2]=uint8_t(status|(rw?16:0));if(len!=34)++rules;to[17]=to[18]=to[19]=0xff;if(says_lead&&status!=2){to[17]=97;to[18]=15;to[19]=5;}return true;
   case 0x52:{memset(to,0,len);if(d[5]!=0xff||d[1]!=1)++rules;if(status==2)return no(s,5,0x21);if(open_track)return no(s,2,4,8);to[7]=1;w32(to+12,nwa());w32(to+16,room-nwa());return true;}
   case 0x5a:memset(to,0,len);to[1]=58;to[8]=5;to[9]=0x32;to[10]=0x40;to[11]=0xc5;to[15]=0;to[8+15]=150;return true;
   case 0x35:if(sao&&planned){if(sao_at!=int32_t(sao_end))++rules;planned=false;if(test){t.clear();titles.clear();status=0;}else status=2;busy=40;return true;}
    if(!open_track)return no(s,5,0x2c);open_track=false;if(implicit&&!test)t.back().closed=true;if(test)t.pop_back();busy=5;return true;
   case 0x5b:if(test)++rules;if(d[2]==1){if(t.empty()||d[5]!=t.size())return no(s,5,0x24);if(t.back().closed)return no(s,5,0x2c);t.back().closed=true;busy=3;return true;}
    if(d[2]==2){if(open_track||t.empty()||!t.back().closed)return no(s,5,0x2c);status=2;busy=9;return true;}return no(s,5,0x24);
   case 0xa1:if(!rw)return no(s,5,0x30);if(d[1]!=0x11)++rules;t.clear();status=0;busy=20;ua=1;return true;
   case 0x25:if(!sees||status!=2)return no(s,5,0x30);w32(to,nwa()-1);w32(to+4,2048);return true;
   case 0x43:{if(d[2]==4){memset(to,0,len);to[8]=97;to[9]=15;to[10]=5;return true;}
    if(d[2]==5){if(!tells_titles||titles.empty()||status!=2)return no(s,5,0x24);B b(4);b.insert(b.end(),titles.begin(),titles.end());if(wrong_titles)b[30]^=1;b[0]=uint8_t((b.size()-2)>>8);b[1]=uint8_t(b.size()-2);memcpy(to,b.data(),b.size()<len?b.size():len);return true;}
    if(!sees||status!=2)return no(s,5,0x30);B b(4);if(d[2]==1){b.resize(12);b[1]=10;}else{for(size_t i=0;i<t.size();++i){B e{0,uint8_t(t[i].data?0x14:0x10),uint8_t(i+1),0,0,0,0,0};w32(&e[4],t[i].first);b.insert(b.end(),e.begin(),e.end());}B e{0,0x10,0xaa,0,0,0,0,0};w32(&e[4],sao?sao_end:nwa()-152);b.insert(b.end(),e.begin(),e.end());b[0]=uint8_t((b.size()-2)>>8);b[1]=uint8_t(b.size()-2);}
    memcpy(to,b.data(),b.size()<len?b.size():len);return true;}
   case 0x28:case 0xbe:{const uint32_t a=b32(d+2),n=uint32_t(d[7]<<8|d[8]);const bool m=d[0]==0xbe;const unsigned z=m?2352:2048;if(status!=2)return no(s,5,0x30);
    for(uint32_t i=0;i<n;++i){bool ok=false;for(auto&x:t)if(x.data!=m&&a+i>=x.first&&(a+i-x.first+1)*size_t(z)<=x.d.size()){memcpy(to+i*z,&x.d[(a+i-x.first)*size_t(z)],z);ok=true;}if(!ok)return no(s,5,0x21);}return true;}
  }
  return no(s,5,0x20);}
 bool put(const uint8_t*d,const uint8_t*from,unsigned len,disc::Sense&s){
  if(!in)return no(s,2,0x3a);
  if(d[0]==0x55){if(len!=60||d[8]!=60||d[1]!=0x10||from[8]!=5||from[9]!=0x32||((from[10]&15)!=1&&(from[10]&15)!=2))++rules;for(int i=0;i<8;++i)if(from[i])++rules;
   if((from[10]&0x40)&&no_bufe)return no(s,5,0x26);if((from[10]&0x10)&&no_test)return no(s,5,0x26);
   test=from[10]&0x10;music=!(from[11]&4);sao=(from[10]&15)==2;planned=false;type=from[12]&15;if(sao){if(!knows_sao||!(takes&(type==3?2:1)))return no(s,5,0x26);if(type!=0&&type!=3)++rules;}else if(type!=(music?0:8)||(from[11]&15)!=(music?0:4)||from[8+15]!=150)++rules;mode=true;return true;}
  if(d[0]==0x5d){if(!sao||!mode||status||len!=unsigned(d[6]<<16|d[7]<<8|d[8])||len%8||len<32){++rules;return no(s,5,0x24);}
   cue.assign(from,from+len);const auto line=[&](size_t i){return &cue[8*i];};const auto when=[&](const uint8_t* p){return int32_t((p[5]*60+p[6])*75+p[7]);};const size_t n=len/8;
   if(line(0)[0]!=1||line(0)[1]||line(0)[2]||line(0)[3]!=0x41)++rules;
   const bool zero=!when(line(0));if(!zero&&uint32_t(when(line(0)))!=lead_time)++rules;if(!(takes&(zero?4:8))&&!late)return no(s,5,0x26);
   int32_t was=-1;for(size_t i=1;i+1<n;++i){const uint8_t* p=line(i);if(p[0]!=1||p[1]!=(i+1)/2||p[2]!=(i+1)%2*0+((i&1)?0:1)||p[3]||p[4]||p[6]>59||p[7]>74||when(p)<=was)++rules;if(!(i&1)&&when(p)-was!=150)++rules;was=when(p);}
   if(when(line(1)))++rules;const uint8_t* e=line(n-1);if(e[0]!=1||e[1]!=0xaa||e[2]!=1||e[3]!=1||when(e)-was<300)++rules;
   if(uint32_t(when(e)-150)>room)return no(s,5,0x26);sao_end=uint32_t(when(e)-150);sao_at=lead();planned=true;t.clear();titles.clear();
   for(size_t i=2;i+1<n;i+=2)t.push_back({false,uint32_t(when(line(i))-150),{},true});return true;}
  if(d[0]!=0x2a)return no(s,5,0x20);
  if(busy){--busy;return no(s,2,4,7);}
  if(full&&++writes%full==0){busy=3;return no(s,2,4,8);}
  if(sao)return whole(int32_t(b32(d+2)),uint32_t(d[7]<<8|d[8]),from,len,s);
  const uint32_t a=b32(d+2),n=uint32_t(d[7]<<8|d[8]);if(!mode||!locked||len!=n*(music?2352:2048)||!n||len>32768)++rules;
  if(status==2)return no(s,5,0x30);
  if(!open_track){if(a!=nwa())return no(s,5,0x21);t.push_back({!music,a,{},false});open_track=true;status=test?0:1;}
  if(a!=nwa()){++rules;return no(s,5,0x21);}
  if(fail_write>=0&&!fail_write--)return no(s,3,0x0c);
  if(a+n>room)return no(s,5,0x21);
  auto&x=t.back().d;x.insert(x.end(),from,from+len);return true;}
 // a piece of a disc written in one go: the lead-in with the titles, the silences, the songs, each right behind the one before
 bool whole(int32_t a,uint32_t n,const uint8_t* from,unsigned len,disc::Sense& s){
  if(!planned||!mode||!locked||!n){++rules;return no(s,5,0x2c);}
  if(a!=sao_at){++rules;return no(s,5,0x21);}
  if(a==lead()&&late&&(!(takes&(type==3?2:1))||!(takes&((cue[5]|cue[6]|cue[7])?8:4)))){planned=false;return no(s,5,0x24);}
  if(fail_write>=0&&!fail_write--)return no(s,3,0x0c);
  if(!test)status=1;
  if(a<-150){if(a+int32_t(n)>-150||len!=n*96){++rules;return no(s,5,0x24);}
   for(uint32_t i=0;i<n;++i)for(unsigned k=0;k<4;++k){B p(18);const uint8_t* q=from+96*i+24*k;for(unsigned z=0;z<24;++z){if(q[z]&0xc0)++rules;for(unsigned bit=0;bit<6;++bit)if(q[z]>>(5-bit)&1)p[(z*6+bit)/8]|=uint8_t(128>>((z*6+bit)%8));}
     uint16_t c=0;for(unsigned z=0;z<16;++z)for(int bit=7;bit>=0;--bit){const bool top=(c>>15)^(p[z]>>bit&1);c=uint16_t(c<<1);if(top)c^=0x1021;}c^=0xffff;if(p[16]!=c>>8||p[17]!=(c&255))++rules;
     const size_t at=seen++;if(a==lead()&&!i&&!k){seen=1;closed=false;titles=p;continue;}
     if(!closed){if(!memcmp(p.data(),titles.data(),18))closed=true;else{if(p[2]!=at)++rules;titles.insert(titles.end(),p.begin(),p.end());continue;}}      // the first round, then the same again and again
     if(memcmp(p.data(),&titles[at*18%titles.size()],18))++rules;}
  }else{if(len!=n*2352||a+int32_t(n)>int32_t(sao_end)){++rules;return no(s,5,0x21);}
   if(!closed)++rules;
   for(uint32_t i=0;i<n;++i){const int32_t x=a+int32_t(i);T* in=nullptr;for(size_t k=0;k<t.size();++k){const int32_t e=k+1<t.size()?int32_t(t[k+1].first)-150:int32_t(sao_end);if(x>=int32_t(t[k].first)&&x<e)in=&t[k];}
    if(in)in->d.insert(in->d.end(),from+2352*i,from+2352*(i+1));else for(unsigned z=0;z<2352;++z)if(from[2352*i+z]){++rules;break;}}}
  sao_at+=int32_t(n);return true;}
 size_t seen=0;bool closed=false;
};
