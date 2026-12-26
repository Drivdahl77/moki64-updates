#pragma once
#include <stdint.h>
// 0.91.0: the way from a microphone to the sound chip's recording converter (ADC), for any HDA chip: it is looked up in the chip's own list
// of connections and then switched on step by step. Chip is what carries the commands: param(nid,which,answer), verb(nid,v12,payload,answer),
// set(nid,v12,payload), set16(nid,v4,payload16). The kernel's is in kernel/hda.inc; tests/hdamic.cpp has a pretend one.
namespace hdamic{
struct Step{unsigned nid=0,index=0,kind=0,count=0;};             // index: which of its `count` inputs leads to the microphone. kind: 2 mixer, 3 selector
struct Way{unsigned pin=0,adc=0,adc_index=0,adc_count=0;Step step[6];unsigned n=0;bool jack=false;};
template<class C> unsigned conns(C& c,unsigned nid,unsigned* out,unsigned max){
 uint32_t len=0;if(!c.param(nid,0x0E,len))return 0;
 const unsigned n=len&0x7f;const bool wide=(len&0x80)!=0;unsigned got=0;
 for(unsigned i=0;i<n&&got<max;){uint32_t a=0;if(!c.verb(nid,0xF02,i,a))return got;
  for(unsigned k=0;k<(wide?2u:4u)&&i<n&&got<max;++k,++i)out[got++]=wide?(a>>(16*k))&0x7fff:(a>>(8*k))&0x7f;}
 return got;
}
template<class C> unsigned kind_of(C& c,unsigned nid){uint32_t a=0;return c.param(nid,9,a)?(a>>20)&15:15;}
template<class C> bool walk(C& c,unsigned nid,unsigned pin,Way& w,unsigned depth){
 unsigned list[16];const unsigned n=conns(c,nid,list,16),kind=kind_of(c,nid);
 for(unsigned pass=0;pass<2;++pass)for(unsigned i=0;i<n;++i){     // the pin itself first, then through other nodes
  if(pass==0?list[i]!=pin:list[i]==pin)continue;
  const unsigned k=kind_of(c,list[i]);
  if(pass==1&&(depth>=4||(k!=2&&k!=3)||!walk(c,list[i],pin,w,depth+1)))continue;
  if(kind==1){w.adc=nid;w.adc_index=i;w.adc_count=n;}
  else{if(w.n==6)return false;w.step[w.n++]={nid,i,kind,n};}
  return true;
 }
 return false;
}
// Finds the built-in microphone (or the one in the jack) among the nodes from n0 on, and a converter that can hear it.
template<class C> bool find(C& c,unsigned n0,unsigned nn,bool jack,Way& w){
 w=Way{};w.jack=jack;
 for(unsigned device=0xA;device>=0x8;device-=2){                                  // a microphone; else a line input
  for(unsigned nid=n0;nid<n0+nn;++nid){
   if(kind_of(c,nid)!=4)continue;
   uint32_t cfg=0,cap=0;if(!c.verb(nid,0xF1C,0,cfg)||!c.param(nid,0x0C,cap))continue;
   const unsigned at=cfg>>30;
   if(((cfg>>20)&15)!=device||!(cap&0x20)||(jack?at!=0&&at!=3:at!=2))continue;
   for(unsigned adc=n0;adc<n0+nn;++adc){
    uint32_t a=0;if(!c.param(adc,9,a)||((a>>20)&15)!=1||(a&(1u<<9)))continue;       // digital inputs do not count
    w.n=0;w.pin=nid;if(walk(c,adc,nid,w,0))return true;
   }
  }
 }
 w.pin=0;return false;
}
// The value for an input amplifier that makes it louder by up to want_db; `got` says by how much it does (in quarters of a dB).
template<class C> unsigned loud(C& c,unsigned nid,unsigned fg,int want_quarters,int& got){
 uint32_t a=0;got=0;uint32_t wc=0;c.param(nid,9,wc);c.param((wc&8)?nid:fg,0x0D,a);
 const int zero=int(a&0x7f),steps=int((a>>8)&0x7f),size=int((a>>16)&0x7f)+1;
 if(!steps)return unsigned(zero);
 int k=want_quarters/size;if(zero+k>steps)k=steps-zero;if(zero+k<0)k=-zero;
 got=k*size;return unsigned(zero+k);
}
// Switches every step on. db: how much louder than the microphone gives it.
template<class C> void open(C& c,unsigned fg,const Way& w,int db){
 c.set(fg,0x705,0);c.set(w.pin,0x705,0);c.set(w.adc,0x705,0);
 uint32_t cap=0;c.param(w.pin,0x0C,cap);unsigned bias=0;                        // a microphone in a jack needs a small voltage
 if(w.jack){if(cap&(1u<<12))bias=4;else if(cap&(1u<<13))bias=5;else if(cap&(1u<<9))bias=1;}
 c.set(w.pin,0x707,0x20|bias);
 int left=db*4,got=0;uint32_t wc=0;c.param(w.pin,9,wc);
 if(wc&2){const unsigned v=loud(c,w.pin,fg,left,got);c.set16(w.pin,3,0x7000u|v);left-=got;}
 for(unsigned k=0;k<w.n;++k){const Step& s=w.step[k];
  c.set(s.nid,0x705,0);wc=0;c.param(s.nid,9,wc);
  if(s.kind==3&&s.count>1)c.set(s.nid,0x701,s.index);
  if(wc&2)for(unsigned i=0;i<s.count;++i){int g=0;const bool ours=i==s.index;if(!ours&&s.kind!=2)continue;c.set16(s.nid,3,0x7000u|(i<<8)|(ours?loud(c,s.nid,fg,0,g):0x80u));}
 }
 if(w.adc_count>1)c.set(w.adc,0x701,w.adc_index);
 c.set16(w.adc,3,0x7000u|(w.adc_count>1?w.adc_index<<8:0)|loud(c,w.adc,fg,left,got));
}
template<class C> void close(C& c,const Way& w){if(!w.pin)return;c.set(w.adc,0x706,0);c.set(w.pin,0x707,0);}
// Where in the ring sound is surely in memory. The chip counts what has arrived over the wire; the last bit may still be on its way.
struct Place{unsigned total=0,behind=0;bool warm=false;
 void begin(unsigned ring_bytes,unsigned fifo){total=ring_bytes;behind=((fifo+1+63)&~63u)+512;if(behind>total/4)behind=total/4;warm=false;}
 unsigned at(unsigned count){count%=total;if(!warm){if(count<behind)return 0;warm=true;}return (count+total-behind)%total;}};
// 20*log10(v/32768), in whole dB, for the messages (0: as loud as it gets).
inline int decibels(unsigned v){if(!v)return -99;int d=0;while(v<16384){v*=2;d-=6;}static const uint16_t edge[6]={30935,27571,24573,21900,19519,17396};for(unsigned i=0;i<6;++i){if(v>=edge[i])return d-int(i);}return d-6;}
}
