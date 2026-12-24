// Host test of include/disc.hpp (0.84.2):   disc PLAIN.iso JOLIET.iso RIDGE.iso MOVIE.iso      with a pretend drive.
#include "disc.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include "pretend_disc.hpp"
static long checks=0;
#define CHECK(x) do{++checks;if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static disc::Drive d;
static B all(const char*p){disc::Entry e;CHECK(d.resolve(p,e)&&!e.dir);B b(size_t(e.size)+1);CHECK(d.read(e,0,b.data(),unsigned(e.size)));b.pop_back();return b;}
int main(int,char**v){
 d.packet=Pretend::packet;
 for(int k=1;k<=4;++k)for(uint32_t base:{0u,12000u}){                                   // also as the second part of a disc written in two goes
  Pretend p;p.iso=load(v[k]);p.iso_at=base;
  if(base){for(size_t a=16*2048;a<p.iso.size();a+=2048){}                                // (its addresses are of the whole disc: move them)
   B q=p.iso;const auto fix=[&](size_t o){uint32_t x;memcpy(&x,&q[o],4);x+=base;memcpy(&q[o],&x,4);};
   std::vector<std::pair<uint32_t,uint32_t>> todo;std::vector<uint32_t> seen;
   for(int s=16;q[size_t(s)*2048]!=255;++s){uint32_t r,z;memcpy(&r,&q[size_t(s)*2048+158],4);memcpy(&z,&q[size_t(s)*2048+166],4);todo.push_back({r,z});fix(size_t(s)*2048+158);}
   while(!todo.empty()){auto [r,z]=todo.back();todo.pop_back();bool was=false;for(auto x:seen)was|=x==r;if(was)continue;seen.push_back(r);
    for(uint32_t o=0;o<z;){const size_t at=size_t(r)*2048+o;if(!q[at]){o=(o/2048+1)*2048;continue;}uint32_t l,n;memcpy(&l,&p.iso[at+2],4);memcpy(&n,&p.iso[at+10],4);if((q[at+25]&2)&&!(q[at+32]==1&&q[at+33]<2))todo.push_back({l,n});fix(at+2);o+=q[at];}}
   p.iso=q;}
  p.end=base+uint32_t(p.iso.size()/2048);p.session=base;p.toc.push_back({1,true,0,0});if(base)p.toc.push_back({2,true,base,0});
  d.ctx=&p;CHECK(d.ready()&&d.look()&&d.kind==disc::Kind::Files&&!strcmp(d.label,"JOES DISC"));CHECK(d.movie==(k==4));CHECK(d.joliet==(k==2||k==4)&&d.ridge==(k==3));
  std::vector<std::string> names;CHECK(d.list("D:\\",[&](const disc::Entry&e){names.push_back(e.name);return true;}));CHECK(names.size()==(k==4?5u:4u));
  if(k==1){CHECK(names[0]=="READM121.TXT"||names[0].substr(0,5)=="READM");CHECK(all(("D:\\"+names[0]).c_str()).size()==36);}
  else{
   CHECK(names[0]=="Read me first.txt"&&names[1]=="Holiday Photos 2026");
   B b=all("D:\\READ ME first.TXT");CHECK(std::string(b.begin(),b.end())=="Hello Joe, this file is on a disc.\r\n");
   b=all("d:\\Holiday Photos 2026\\Deep\\Way down.txt");CHECK(std::string(b.begin(),b.end())=="found me");
   for(int i=0;i<120;++i){char n[80];snprintf(n,80,"D:\\Holiday Photos 2026\\picture number %03d.txt",i);b=all(n);CHECK(atoi(std::string(b.begin(),b.end()).c_str())==i);}
   unsigned n=0;CHECK(d.list("D:\\Holiday Photos 2026",[&](const disc::Entry&){++n;return true;})&&n==122);
   CHECK(all("D:\\EMPTY.DAT").empty());const B s=all("D:\\song.wav"),j=all("D:\\Holiday Photos 2026\\Moki in the snow.jpg");CHECK(s.size()==150001&&!memcmp(s.data(),j.data(),70000));
   disc::Entry e;CHECK(d.resolve("D:\\song.wav",e)&&e.date==((2026-1980)<<9|12<<5|24)&&e.time==(14<<11|45<<5|5));
   srand(4);for(int i=0;i<3000;++i){const unsigned o=unsigned(rand())%150001,m=unsigned(rand())%5000;const unsigned z=m>150001-o?150001-o:m;B x(m+1);CHECK(d.read(e,o,x.data(),z)&&!memcmp(x.data(),&s[o],z));}
   CHECK(!d.read(e,150000,&b[0],2)&&!d.resolve("D:\\nothing",e)&&!d.resolve("D:\\song.wav\\x",e)&&d.resolve("D:\\",e)&&e.dir&&d.resolve("D:",e)&&d.resolve("D:\\Holiday Photos 2026\\",e)&&e.dir);
   CHECK(d.resolve("D:\\song.wav",e));d.buf_n=0;p.bad_sector=long(e.lba)+20;B x(150001);CHECK(d.read(e,0,x.data(),19*2048));CHECK(!d.read(e,20*2048,x.data(),2048));CHECK(d.read(e,25*2048,x.data(),2048)&&!memcmp(x.data(),&s[25*2048],2048));p.bad_sector=-1;   // a scratch: only that place is lost
  }
 }
 for(int extra=0;extra<2;++extra){                                                       // a music CD, and one with files after the music
  Pretend p;p.toc={{1,false,0,0},{2,false,15000,0},{3,false,33333,0}};p.end=60000;d.ctx=&p;
  if(extra){p.iso=load(v[2]);p.iso.clear();p.toc.push_back({4,true,60000,0});p.end=70000;p.session=60000;}
  p.change=1;CHECK(!d.ready()&&d.changed());p.fail=0;CHECK(d.ready()&&d.look()&&d.kind==disc::Kind::Music&&d.songs==3);
  std::vector<disc::Entry> t;CHECK(d.list("D:\\",[&](const disc::Entry&e){t.push_back(e);return true;})&&t.size()==3&&!strcmp(t[1].name,"Track 02.wav"));
  CHECK(t[0].size==44+15000ull*2352&&t[2].size==44+uint64_t(60000-33333-(extra?11400:0))*2352);
  disc::Entry e;CHECK(d.resolve("D:\\track 02.WAV",e));uint8_t h[60];CHECK(d.read(e,0,h,60)&&!memcmp(h,"RIFF",4)&&!memcmp(h+8,"WAVEfmt ",8)&&h[22]==2&&h[34]==16);uint32_t z;memcpy(&z,h+40,4);CHECK(z==(33333u-15000)*2352);memcpy(&z,h+24,4);CHECK(z==44100);for(int i=0;i<16;++i)CHECK(h[44+i]==Pretend::music(15000,unsigned(i)));
  srand(5);for(int i=0;i<3000;++i){const uint64_t o=44+uint64_t(rand())%(e.size-44);unsigned m=1+unsigned(rand())%40000;if(m>e.size-o)m=unsigned(e.size-o);B x(m);CHECK(d.read(e,o,x.data(),m));for(unsigned q=0;q<m;q+=m/7+1)CHECK(x[q]==Pretend::music(15000+uint32_t((o-44+q)/2352),unsigned((o-44+q)%2352)));}
  p.reads=0;B x(4096);for(uint64_t o=44;o+4096<44+2352*130;o+=4096)CHECK(d.read(e,o,x.data(),4096));CHECK(p.reads<=11);           // played in order it reads each piece once
  p.fail=1;d.buf_n=0;CHECK(d.read(e,1000,x.data(),100));CHECK(d.tray(true)&&!d.ready()&&d.no_disc()&&!d.read(e,2000000,x.data(),100));
 }
 {Pretend p;d.ctx=&p;p.end=1;CHECK(!d.look()&&d.kind==disc::Kind::Blank);p.toc={{1,true,0,0}};p.iso=B(2048*40,0x55);p.end=40;CHECK(!d.look()&&d.kind==disc::Kind::Unknown);}
 // nonsense on the disc: it may find nothing, but never go wrong
 srand(6);for(int i=0;i<4000;++i){Pretend p;p.iso=load(v[2+i%2]);for(int q=0;q<30;++q){const size_t a=i&1?16*2048+size_t(rand())%4096:size_t(rand())%p.iso.size();p.iso[a]=uint8_t(rand());}
  const size_t dirs=p.iso.size()-2048*30;for(int q=0;q<40;++q)p.iso[dirs+size_t(rand())%(2048*30)]=uint8_t(rand());
  p.end=uint32_t(p.iso.size()/2048);p.toc={{1,true,0,0}};d.ctx=&p;d.look();disc::Entry e;d.list("D:\\",[&](const disc::Entry&){return true;});d.resolve("D:\\Holiday Photos 2026\\Deep\\Way down.txt",e);d.list("D:\\Holiday Photos 2026",[&](const disc::Entry&){return true;});++checks;}
 printf("PASS discs: %ld checks\n",checks);
}
