// The way from the microphones to the converters on a Realtek ALC257 (Joe's laptop), from its own list of nodes, and the ring's safe place.
#include "../include/hdamic.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <vector>
#define CHECK(x) do{if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
struct N{unsigned wcap,pincap,cfg,amp;std::vector<unsigned> c;};
struct Chip{std::map<unsigned,N> n;std::map<unsigned,unsigned> v[0x1000];std::map<unsigned,unsigned> amp;unsigned sets=0;
 bool param(unsigned nid,unsigned p,uint32_t& a){if(!n.count(nid)){a=p==9?0xf00000:0;return true;}auto& x=n[nid];a=p==9?x.wcap:p==0xC?x.pincap:p==0xD?x.amp:p==0xE?unsigned(x.c.size()):0;return true;}
 bool verb(unsigned nid,unsigned vv,unsigned p,uint32_t& a){a=0;if(vv==0xF1C)a=n[nid].cfg;if(vv==0xF02)for(unsigned i=0;i<4&&p+i<n[nid].c.size();++i)a|=n[nid].c[p+i]<<(8*i);return true;}
 bool set(unsigned nid,unsigned vv,unsigned p){++sets;v[vv][nid]=p;return true;}
 bool set16(unsigned nid,unsigned vv,unsigned p){++sets;CHECK(vv==3&&(p&0x7000)==0x7000);amp[nid<<4|((p>>8)&15)]=p&0xff;return true;}};
static Chip alc257(){const unsigned pa=3u<<8|0x27u<<16,ma=1u<<31,aa=0x17u|0x3fu<<8|2u<<16|1u<<31;Chip c;c.n={
 {2,{0x41d,0,0,0,{}}},{7,{0x10051b,0,0,aa,{0x24}}},{8,{0x10051b,0,0,aa,{0x23}}},{9,{0x10051b,0,0,aa,{0x22}}},{0x12,{0x40040b,0x20,0x90a60120,pa,{}}},{0x13,{0x40040b,0x20,0x40000000,pa,{}}},
 {0x14,{0x40058d,0x10014,0x90170110,0,{2}}},{0x18,{0x40048b,0x3724,0x411111f0,pa,{}}},{0x19,{0x40048b,0x3724,0x04a11030,pa,{}}},{0x1a,{0x40048b,0x3724,0x411111f0,pa,{}}},{0x1b,{0x40058f,0x13734,0x411111f0,pa,{2,3}}},
 {0x1d,{0x400400,0x20,0x40661b45,0,{}}},{0x21,{0x40058d,0x1001c,0x0421101f,0,{2,3}}},{0x22,{0x20010b,0,0,ma,{0x18,0x19,0x1a,0x1b,0x1d,0x13}}},{0x23,{0x20010b,0,0,ma,{0x18,0x19,0x1a,0x1b,0x1d,0x12}}},{0x24,{0x300101,0,0,0,{0x12,0x13}}}};return c;}
int main(){
 {Chip c=alc257();hdamic::Way w;CHECK(hdamic::find(c,2,35,false,w));CHECK(w.pin==0x12&&w.adc==7&&w.n==1&&w.step[0].nid==0x24&&w.step[0].index==0&&w.step[0].kind==3);CHECK(!c.sets);
  hdamic::open(c,1,w,20);CHECK(c.v[0x707][0x12]==0x20);CHECK(c.v[0x701][0x24]==0);CHECK(c.amp[0x120]==2);CHECK(c.amp[0x70]==0x17);for(unsigned x:{1u,7u,0x12u,0x24u})CHECK(c.v[0x705].count(x)&&c.v[0x705][x]==0);
  hdamic::open(c,1,w,36);CHECK(c.amp[0x120]==3&&c.amp[0x70]==0x17+8);hdamic::open(c,1,w,0);CHECK(c.amp[0x120]==0&&c.amp[0x70]==0x17);hdamic::open(c,1,w,99);CHECK(c.amp[0x120]==3&&c.amp[0x70]==0x3f);
  hdamic::close(c,w);CHECK(c.v[0x706][7]==0&&c.v[0x707][0x12]==0);}
 {Chip c=alc257();hdamic::Way w;CHECK(hdamic::find(c,2,35,true,w));CHECK(w.pin==0x19&&w.adc==8&&w.n==1&&w.step[0].nid==0x23&&w.step[0].index==1&&w.step[0].kind==2);
  hdamic::open(c,1,w,20);CHECK(c.v[0x707][0x19]==0x24);for(unsigned i=0;i<6;++i)CHECK(c.amp[0x230|i]==(i==1?0u:0x80u));CHECK(!(c.amp[0x80]&0x80));CHECK(!c.v[0x707].count(0x14)&&!c.v[0x707].count(0x21));}
 {Chip c=alc257();c.n.erase(0x12);hdamic::Way w;CHECK(!hdamic::find(c,2,35,false,w)&&!w.pin);}
 {Chip c=alc257();c.n[0x24].c={0x24};c.n[0x23].c={0x22};c.n[0x22].c={0x23};hdamic::Way w;CHECK(!hdamic::find(c,2,35,false,w));}   // going round in circles ends
 hdamic::Place p;p.begin(65536,191);CHECK(p.behind==704);CHECK(p.at(0)==0&&p.at(700)==0&&p.at(704)==0&&p.at(2752)==2048&&p.at(100)==65536-604);
 CHECK(hdamic::decibels(32767)==0&&hdamic::decibels(16384)==-6&&hdamic::decibels(3277)==-20&&hdamic::decibels(33)==-60&&hdamic::decibels(0)==-99);
 puts("PASS microphones of the ALC257: found, switched on, switched off");return 0;}
