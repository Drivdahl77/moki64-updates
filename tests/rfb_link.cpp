// The pieces from tools/dell/moki_web.py, cut in every possible way (rfb::Link, 0.108.1): a delivery may end anywhere, also right after a piece's head.
#include "rfb.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#define CHECK(x) do{if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static rfb::Room room;static rfb::Client c;static rfb::Link l;
static std::vector<uint8_t> all;
static void piece(uint8_t kind,const std::vector<uint8_t>& d){all.insert(all.end(),{kind,uint8_t(d.size()>>16),uint8_t(d.size()>>8),uint8_t(d.size())});all.insert(all.end(),d.begin(),d.end());}
int main(){
 const char* line="Starting the browser";piece(2,{line,line+strlen(line)});piece(1,{});
 const char* v="RFB 003.008\n";piece(0,{v,v+7});piece(0,{v+7,v+12});piece(0,{1,1});piece(0,{0,0,0,0});
 std::vector<uint8_t> init={0,8,0,4};init.resize(20);init.insert(init.end(),{0,0,0,2,'m','o'});piece(0,init);
 for(int k=0;k<3;++k){std::vector<uint8_t> u={0,0,0,1,0,0,0,0,0,8,0,4,0,0,0,0};for(int i=0;i<32;++i)u.insert(u.end(),{uint8_t(k),uint8_t(i),9,0});piece(0,{u.begin(),u.begin()+5});piece(0,{});piece(0,{u.begin()+5,u.end()});}
 const auto good=[&]{return c.state==c.Running&&c.updates==3&&c.w==8&&c.h==4&&room.px[31]==(9u<<16|31u<<8|2u)&&!strcmp(l.text,line)&&l.sharings==1&&!l.over;};
 for(size_t cut=1;cut<all.size();++cut){l.start(&c,&room);CHECK(l.take(all.data(),uint32_t(cut)));CHECK(l.take(all.data()+cut,uint32_t(all.size()-cut)));CHECK(good());}      // in two, at every place
 for(int round=0;round<20000;++round){l.start(&c,&room);for(size_t at=0;at<all.size();){size_t k=1+size_t(rand())%(round%2?3:40);if(k>all.size()-at)k=all.size()-at;CHECK(l.take(all.data()+at,uint32_t(k)));at+=k;}CHECK(good());}
 printf("PASS pieces cut anywhere: %zu places, 20000 rounds\n",all.size()-1);}
