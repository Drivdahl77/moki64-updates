// The Task Manager's sums (include/taskview.hpp).
#include "taskview.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace taskview;
int main(){
 Ring r;assert(r.get(0)==0);for(unsigned i=1;i<=75;++i)r.push(i);assert(r.n==60&&r.get(0)==75&&r.get(59)==16&&r.get(60)==0);r.push(5000);assert(r.get(0)==1000);
 assert(share(1,2)==500&&share(0,0)==0&&share(5,0)==0&&share(7,3)==1000&&share(1,3)==333&&share(~0ull/2,~0ull)==500);
 assert(since(10,4)==6&&since(3,10)==3);
 // empty rounds are not work
 Rounds m;m.begin(1000);
 for(int i=0;i<1000;++i)assert(!m.add(100,false));assert(m.second()==0&&m.empty==100);
 for(int i=0;i<1000;++i)m.add(100+i%50,false);assert(m.second()==0);                 // a little unevenness neither
 // rounds in which something was done, and slow ones
 m.add(100,false);assert(m.add(500,true));assert(m.add(900,false));assert(m.second()==500+700);
 // every round is slow: that is work, not a slow computer
 for(int i=0;i<10;++i)m.add(100000,false);m.second();assert(m.empty==1000);for(int i=0;i<10;++i)m.add(100000,false);assert(m.second()==10*98000);
 // and quick again afterwards
 m.add(100,false);m.second();assert(m.empty==100);
 char t[16];const auto mem=[&](uint64_t p,const char* w){memory_text(t,sizeof t,p);if(strcmp(t,w)){printf("%s, not %s\n",t,w);assert(0);}};
 mem(0,"0 KB");mem(1,"4 KB");mem(255,"1020 KB");mem(256,"1.0 MB");mem(384,"1.5 MB");mem(2559,"9.9 MB");mem(2560,"10 MB");mem(512*256,"512 MB");mem(262144,"1.0 GB");mem(2097152,"8.0 GB");mem(1939865,"7.4 GB");mem(16ull*262144,"16.0 GB");
 const auto pc=[&](unsigned v,const char* w){percent_text(t,sizeof t,v);if(strcmp(t,w)){printf("%s, not %s\n",t,w);assert(0);}};
 pc(0,"0%");pc(4,"0.4%");pc(99,"9.9%");pc(100,"10%");pc(256,"26%");pc(1000,"100%");
 char s[4];percent_text(s,sizeof s,1000);assert(!strcmp(s,"100"));memory_text(s,sizeof s,512*256);assert(!strcmp(s,"512"));
 assert(columns(1)==1&&columns(2)==2&&columns(4)==2&&columns(8)==3&&columns(16)==4&&columns(64)==5);
 puts("PASS Task Manager sums");
}
