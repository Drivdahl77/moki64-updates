// 0.101.0: Studio is ended while it plays and records. The sound chip must not touch its memory any more after stp_silence() (kernel/stp.inc).
// Build: see test-studio.sh (build/stp_silence.inc is that function, cut out of the kernel's file).
#include "ac97_sim.hpp"
static uint16_t stp_nabm=0;static bool st_hda_mode=false;using StudioIo=SimIo;
#include "../build/stp_silence.inc"
int main(){
 stp_silence();                                                          // no sound card was ever used: nothing happens
 ac97::Card<SimIo> card;give(card.out);give(card.in);if(!card.init(Sim::NAM,Sim::NABM)){puts("FAIL init");return 1;}
 auto fill=[](int16_t* s,unsigned n){for(unsigned i=0;i<2*n;++i)s[i]=7;};card.start_both(fill);sim.advance(3000);
 if(sim.box[0].halted||sim.box[1].halted||!sim.next_input){puts("FAIL: it did not run");return 1;}
 stp_nabm=Sim::NABM;stp_silence();const auto in=sim.next_input;const auto out=sim.played.size();
 sim.memory.clear();                                                     // the pages belong to somebody else now: touching one ends this test
 sim.advance(100000);
 if(sim.next_input!=in||sim.played.size()!=out||!sim.box[0].halted||!sim.box[1].halted){puts("FAIL: it went on");return 1;}
 stp_silence();puts("PASS the sound chip lets go of Studio's memory");}
