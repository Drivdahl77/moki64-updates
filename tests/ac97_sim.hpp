// A simulated AC'97 card for the host tests: registers, codec reset, and bus-master DMA that
// plays and records in steps, the way the ICH (and QEMU) behave. Used by tests/studio_ac97.cpp
// and tests/studio_gui.cpp.
#pragma once
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <map>
#include "../apps/studio/ac97.hpp"
// ---- the simulated card --------------------------------------------------------------------------
struct Box {uint32_t bdbar=0;uint8_t civ=0,lvi=0,cr=0;uint16_t sr=ac97::sr_dch,picb=0;bool halted=true;};
struct Sim {
 static constexpr uint16_t NAM=0x1000,NABM=0x1400;
 std::map<uint32_t,uint8_t*> memory;     // physical address -> host buffer
 std::map<uint16_t,uint16_t> mixer;
 uint32_t glob_cnt=0;bool codec_ready=false;unsigned ready_after=50;
 Box box[2];                              // 0: PCM in, 1: PCM out
 std::vector<int16_t> played;             // everything the card played (stereo samples)
 int32_t next_input=0;                    // what the "microphone" says next
 int16_t (*voice)(uint64_t frame)=nullptr;  // if set, the input signal for each frame (both channels)
 uint64_t in_frame=0;
 uint8_t* at(uint32_t phys){for(auto& [a,p]:memory)if(phys>=a&&phys<a+4096)return p+(phys-a);std::printf("bad DMA address %x\n",phys);std::abort();}
 ac97::Descriptor desc(Box& b,unsigned i){ac97::Descriptor d;std::memcpy(&d,at(b.bdbar+8*i),8);return d;}
 Box* which(uint16_t port,uint16_t& reg){if(port>=NABM&&port<NABM+0x20){unsigned k=(port-NABM)/0x10;reg=uint16_t((port-NABM)%0x10);return &box[k];}return nullptr;}
 uint8_t in8(uint16_t p){uint16_t r;if(Box* b=which(p,r)){if(r==ac97::r_civ)return b->civ;if(r==ac97::r_lvi)return b->lvi;if(r==ac97::r_cr)return b->cr;}return 0;}
 uint16_t in16(uint16_t p){uint16_t r;if(Box* b=which(p,r)){if(r==ac97::r_sr)return b->sr;if(r==ac97::r_picb)return b->picb;}if(p>=NAM&&p<NAM+0x80){if(p-NAM==ac97::m_ext_id)return 1;return mixer[uint16_t(p-NAM)];}return 0;}
 uint32_t in32(uint16_t p){if(p==NABM+ac97::r_glob_sta){if(glob_cnt&2){if(ready_after)--ready_after;else codec_ready=true;}return codec_ready?ac97::sta_codec_ready:0;}return 0;}
 void out8(uint16_t p,uint8_t v){uint16_t r;Box* b=which(p,r);if(!b)return;
  if(r==ac97::r_lvi){b->lvi=v&31;}
  if(r==ac97::r_cr){
   if(v&ac97::cr_reset){*b=Box{};return;}
   const bool start=!(b->cr&1)&&(v&1);b->cr=v;
   if(start){b->halted=false;b->sr&=uint16_t(~ac97::sr_dch);b->picb=desc(*b,b->civ).samples;}
   if(!(v&1)){b->halted=true;b->sr|=ac97::sr_dch;}
  }}
 void out16(uint16_t p,uint16_t v){uint16_t r;if(Box* b=which(p,r)){if(r==ac97::r_sr)b->sr&=uint16_t(~(v&0x1c));return;}if(p>=NAM&&p<NAM+0x80)mixer[uint16_t(p-NAM)]=v;}
 void out32(uint16_t p,uint32_t v){if(p==NABM+ac97::r_glob_cnt)glob_cnt=v;uint16_t r;if(Box* b=which(p,r))if(r==ac97::r_bdbar)b->bdbar=v;}
 // Let `frames` stereo frames of time pass: both boxes move together, like the codec clock.
 void advance(unsigned frames){
  for(int k=0;k<2;++k){Box& b=box[k];unsigned samples=frames*2;
   while(samples&&!b.halted){
    const ac97::Descriptor d=desc(b,b.civ);const unsigned done=d.samples-b.picb;
    unsigned n=b.picb<samples?b.picb:samples;
    int16_t* buf=(int16_t*)at(d.address);
    for(unsigned i=0;i<n;++i){if(k==1)played.push_back(buf[done+i]);else{if(voice){buf[done+i]=voice(in_frame);if((done+i)&1)++in_frame;}else buf[done+i]=int16_t(next_input++/2);}}
    b.picb=uint16_t(b.picb-n);samples-=n;
    if(!b.picb){
     b.sr|=ac97::sr_bcis;
     if(b.civ==b.lvi){b.sr|=ac97::sr_dch|ac97::sr_celv|ac97::sr_lvbci;b.halted=true;break;}
     b.civ=uint8_t((b.civ+1)&31);b.picb=desc(b,b.civ).samples;
    }
   }
  }
 }
};
static Sim sim;
struct SimIo {
 uint8_t in8(uint16_t p){return sim.in8(p);}uint16_t in16(uint16_t p){return sim.in16(p);}uint32_t in32(uint16_t p){return sim.in32(p);}
 void out8(uint16_t p,uint8_t v){sim.out8(p,v);}void out16(uint16_t p,uint16_t v){sim.out16(p,v);}void out32(uint16_t p,uint32_t v){sim.out32(p,v);}
 void pause(){}
};

static uint32_t next_phys=0x100000;
[[maybe_unused]] static void give(ac97::Ring& r){
 auto page=[&](){uint8_t* p=(uint8_t*)std::aligned_alloc(4096,4096);std::memset(p,0,4096);sim.memory[next_phys]=p;uint32_t a=next_phys;next_phys+=0x1000;return std::pair<uint8_t*,uint32_t>{p,a};};
 auto l=page();r.list=(ac97::Descriptor*)l.first;r.list_phys=l.second;
 for(unsigned i=0;i<ac97::ring;++i){auto b=page();r.buffer[i]=(int16_t*)b.first;r.buffer_phys[i]=b.second;}
}

