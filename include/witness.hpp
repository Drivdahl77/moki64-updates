// MOKI 64 0.106.0: when a video in the Dell Browser stands still, is the air dead, and where? As soon as a picture is 120 ms late MOKI calls the router and the Dell
// (ping), every 40 ms, until the picture comes. A call counts once it is 100 ms old: answered within that time or not. Pure sums: tests/witness.cpp.
// The calls themselves go out in kernel/remote.inc. LAG shows the result.
#pragma once
#include <stdint.h>
namespace witness{
constexpr uint32_t late=120,every=40,patience=100;
enum Who:unsigned{Router,Dell,people};
// Both: the way is fine, so it is the programs or a piece that got lost. RouterOnly: the Dell or its Wi-Fi. Neither: MOKI's Wi-Fi or the router. DellOnly: the router does not like calls.
enum Where:unsigned{Both,RouterOnly,Neither,DellOnly,wheres};
constexpr const char* names[wheres]={"BOTH ANSWERED","ONLY THE ROUTER ANSWERED","NOBODY ANSWERED","ONLY THE DELL ANSWERED"};
constexpr unsigned calls_max=64;
struct Seen{uint32_t ms=0,confirm=0;unsigned why=0,where=0;uint8_t good[people]{},of[people]{};};      // confirm: after how many ms the Dell confirmed our question; 0: not before the picture
struct Witness{
 uint32_t sent[calls_max]{};bool back[people][calls_max]{};unsigned n=0;uint16_t serial=0;bool on=false,open=false;uint32_t confirm=0;
 uint32_t count[wheres]{};Seen last[6]{};unsigned seen=0;
 void reset(){const uint16_t s=serial;*this=Witness{};serial=uint16_t(s+calls_max);}
 // A round in which the picture is not there. began: when the last one came. True: send call number() to both now.
 bool look(uint32_t now,uint32_t began,bool confirmed){
  if(!open){open=true;n=0;confirm=0;serial=uint16_t(serial+calls_max);}                     // a new wait: answers to older calls do not count any more
  const uint32_t t=now-began;
  if(!confirmed)confirm=0;else if(!confirm)confirm=t?t:1;
  if(t<late||n>=calls_max||(n&&now-sent[n-1]<every))return false;
  sent[n]=now;back[0][n]=back[1][n]=false;++n;return true;}
 uint16_t number()const{return uint16_t(serial+n-1);}
 void answer(Who w,uint16_t nr,uint32_t now){const uint16_t k=uint16_t(nr-serial);if(open&&k<n&&now-sent[k]<=patience)back[w][k]=true;}
 void drop(){open=false;n=0;}
 // The picture is there. slow: it was a long wait in a video, so keep what the calls said.
 void end(uint32_t now,uint32_t ms,unsigned why,bool slow){
  if(!open)return;
  open=false;if(!slow)return;
  Seen s;s.ms=ms;s.why=why;s.confirm=confirm;
  for(unsigned k=0;k<n;++k)if(now-sent[k]>=patience)for(unsigned w=0;w<people;++w){++s.of[w];s.good[w]=uint8_t(s.good[w]+back[w][k]);}
  if(!s.of[0])return;
  const bool r=2*s.good[Router]>=s.of[Router],d=2*s.good[Dell]>=s.of[Dell];
  s.where=r?d?Both:RouterOnly:d?DellOnly:Neither;++count[s.where];last[seen++%6]=s;}
};
}
