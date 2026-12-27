// rfb live RECORD: reads the server on fd 3 (a socketpair made by tests/rfb_test.py), writes a PPM. rfb damage FILE SEED: a recorded session with bytes changed.
#include "../include/rfb.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unistd.h>
#include <poll.h>
#include <vector>
#include <string>
#include <ctime>
static rfb::Room room;static rfb::Client c;static rfb::Link link_;
static void ppm(const char* f,uint32_t w,uint32_t h){FILE* o=fopen(f,"wb");fprintf(o,"P6\n%u %u\n255\n",w,h);for(uint32_t y=0;y<h;++y)for(uint32_t x=0;x<w;++x){const uint32_t v=room.px[y*c.w+x];fputc(v>>16&255,o);fputc(v>>8&255,o);fputc(v&255,o);}fclose(o);}
int main(int n,char** v){
 if(n>3&&!strcmp(v[1],"damage")){
  FILE* f=fopen(v[2],"rb");std::vector<uint8_t> d(50u<<20);d.resize(fread(d.data(),1,d.size(),f));fclose(f);const int rounds=atoi(v[3]);int ends=0;
  for(int s=0;s<rounds;++s){srand(unsigned(s));auto e=d;const int k=s?1+rand()%20:0;for(int i=0;i<k;++i)e[size_t(rand())%(rand()%2?e.size():e.size()<3000?e.size():3000)]=uint8_t(rand());
   link_.start(&c,&room);size_t at=0;while(at<e.size()){size_t k2=1+size_t(rand())%60000;if(k2>e.size()-at)k2=e.size()-at;c.out_n=0;if(!link_.take(e.data()+at,uint32_t(k2)))break;at+=k2;}
   if(!s&&(c.state!=c.Running||!c.updates||c.rects)){printf("FAILED undamaged: %s\n",c.error?c.error:"?");return 1;}
   if(c.state==c.Failed||link_.over)++ends;}
  printf("PASS damaged screens: %d rounds, %d noticed\n",rounds,ends);return 0;}
 // live OUT.ppm RECORD: runs the commands on stdin: key SYM / type / click X Y / wait MS / shot FILE
 FILE* rec=fopen(v[2],"wb");link_.start(&c,&room);uint64_t bytes=0;clock_t busy=0;
 const auto pump=[&](int ms){timespec t0;clock_gettime(CLOCK_MONOTONIC,&t0);for(;;){
  while(c.out_n){const ssize_t k=write(3,c.out,c.out_n);if(k<=0)exit(2);c.sent(uint32_t(k));}
  if(c.state==c.Running&&!c.asked)c.ask(c.whole);
  while(c.out_n){const ssize_t k=write(3,c.out,c.out_n);if(k<=0)exit(2);c.sent(uint32_t(k));}
  pollfd p{3,POLLIN,0};if(poll(&p,1,10)>0){static uint8_t b[65536];const ssize_t k=read(3,b,sizeof b);if(k<=0){printf("CLOSED\n");exit(3);}fwrite(b,1,size_t(k),rec);bytes+=uint64_t(k);const clock_t q=clock();if(!link_.take(b,uint32_t(k))){printf("FAILED %s\n",link_.over?link_.text:c.error);exit(1);}if(link_.said){link_.said=false;printf("%s\n",link_.text);}busy+=clock()-q;}
  timespec t;clock_gettime(CLOCK_MONOTONIC,&t);if((t.tv_sec-t0.tv_sec)*1000+(t.tv_nsec-t0.tv_nsec)/1000000>ms)break;}};
 for(int i=0;i<200&&c.state!=c.Running;++i)pump(100);
 pump(1500);char l[600];
 while(fgets(l,sizeof l,stdin)){l[strcspn(l,"\n")]=0;int x,y;
  if(sscanf(l,"click %d %d",&x,&y)==2){c.pointer(uint32_t(x),uint32_t(y),0);c.pointer(uint32_t(x),uint32_t(y),1);c.pointer(uint32_t(x),uint32_t(y),0);}
  else if(!strncmp(l,"type ",5))for(char* p=l+5;*p;++p){c.key(uint8_t(*p),true);c.key(uint8_t(*p),false);pump(20);}
  else if(sscanf(l,"key %i",&x)==1){c.key(uint32_t(x),true);c.key(uint32_t(x),false);}
  else if(sscanf(l,"wheel %d %d",&x,&y)==2){for(int i=0;i<5;++i){c.pointer(uint32_t(x),uint32_t(y),16);c.pointer(uint32_t(x),uint32_t(y),0);}}
  else if(sscanf(l,"wait %d",&x)==1)pump(x);
  else if(sscanf(l,"size %d %d",&x,&y)==2){link_.size(uint32_t(x),uint32_t(y));pump(300);}
  else if(!strncmp(l,"shot ",5))ppm(l+5,c.w,c.h);}
 fclose(rec);printf("PASS live: %ux%u, %u updates, %llu bytes, %ld ms of work, clip %s\n",c.w,c.h,c.updates,(unsigned long long)bytes,long(busy*1000/CLOCKS_PER_SEC),c.clip_n?c.clip:"-");return 0;}
