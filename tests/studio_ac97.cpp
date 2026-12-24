// Host test of Moki Studio's AC'97 driver against a simulated card: registers, codec reset,
// and bus-master DMA that plays and records in steps, the way the ICH (and QEMU) behave.
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
#include <map>
#include "ac97_sim.hpp"

static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){++failures;std::printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);}}while(0)

int main(){
 static_assert(ac97::buffer_bytes<=4096);
 CHECK(ac97::known(0x8086,0x2415)&&!ac97::known(0x8086,0x100e));
 ac97::Card<SimIo> card;
 CHECK(!card.init(Sim::NAM,Sim::NABM));          // no DMA memory yet
 give(card.out);give(card.in);
 CHECK(card.init(Sim::NAM,Sim::NABM));
 CHECK(card.ready&&card.variable_rate);
 CHECK(sim.mixer[ac97::m_front_rate]==48000&&sim.mixer[ac97::m_adc_rate]==48000);
 CHECK(sim.mixer[ac97::m_master]==0&&sim.mixer[ac97::m_rec_select]==0x0404);
 CHECK((sim.mixer[ac97::m_ext_ctrl]&1)==1);

 // ---- playback: a counting signal must come out whole, whatever the polling rhythm
 int32_t counter=0;
 auto fill=[&](int16_t* s,unsigned frames){for(unsigned i=0;i<frames;++i){s[2*i]=int16_t(counter);s[2*i+1]=int16_t(~counter);++counter;}};
 card.start_out(fill);
 unsigned seed=7;
 for(int step=0;step<4000;++step){
  seed=seed*1103515245+12345;const unsigned frames=(seed>>16)%9000;   // up to ~0.19 s between polls
  sim.advance(frames);
  CHECK(card.pump_out(fill));
  const uint64_t pos=card.out_position();
  CHECK(pos==sim.played.size()/2);
 }
 bool whole=true;for(size_t i=0;i<sim.played.size()/2;++i)if(sim.played[2*i]!=int16_t(i)||sim.played[2*i+1]!=int16_t(~int32_t(i))){whole=false;break;}
 CHECK(whole);
 CHECK(card.underruns==0);
 CHECK(sim.played.size()>2*1000000);

 // a stall longer than the ring: the driver reports it instead of playing stale audio
 sim.advance(ac97::ring*ac97::buffer_frames+100);
 CHECK(!card.pump_out(fill));CHECK(card.underruns==1);CHECK(!card.out_running);
 card.start_out(fill);sim.advance(1000);CHECK(card.pump_out(fill));
 card.stop_out();CHECK(!card.out_running);

 // ---- recording: every captured frame arrives once, in order
 sim.played.clear();sim.next_input=0;
 std::vector<int16_t> got;
 auto take=[&](const int16_t* s,unsigned frames){got.insert(got.end(),s,s+2*frames);};
 counter=0;card.start_both(fill);
 for(int step=0;step<3000;++step){
  seed=seed*1103515245+12345;sim.advance((seed>>16)%9000);
  CHECK(card.pump_out(fill));CHECK(card.pump_in(take));
 }
 bool in_order=got.size()>0;for(size_t i=0;i<got.size()&&in_order;++i)if(got[i]!=int16_t(i/2))in_order=false;
 CHECK(in_order);
 // played and recorded started together: frame k out and frame k in are the same instant
 CHECK(card.out_position()==sim.played.size()/2);
 CHECK(card.in_done*ac97::buffer_frames<=sim.played.size()/2&&sim.played.size()/2-card.in_done*ac97::buffer_frames<ac97::buffer_frames);
 sim.advance(ac97::ring*ac97::buffer_frames+10);
 CHECK(!card.pump_in(take));CHECK(card.overruns==1);
 card.stop();CHECK(!card.in_running&&!card.out_running);

 // a codec that never comes up is an error, not a hang
 {Sim keep=sim;sim=Sim{};sim.ready_after=1u<<30;ac97::Card<SimIo> dead;give(dead.out);give(dead.in);
  CHECK(!dead.init(Sim::NAM,Sim::NABM));CHECK(dead.error!=nullptr);(void)keep;}

 std::printf("%s: %d checks, %d failures\n",failures?"FAIL":"PASS",checks,failures);
 return failures?1:0;
}
