// MOKI 64 0.102.0: the buffers that lie ready for the Wi-Fi card (kernel/aicnet.inc). The card fills them by itself, one after the other, also while
// MOKI is drawing. Before, one lay ready at a time: whatever came during a drawing had to wait in the card, and got lost when that was full.
// Pure bookkeeping, no hardware: tests/rxline.cpp.
#pragma once
#include <stdint.h>
namespace rxline{
template<unsigned N> struct Line{
 static_assert(N&&N<256);
 enum:uint8_t{Free,Out,Done};                                                 // ours, with the card, filled
 uint8_t state[N]{};uint8_t order[N]{};uint32_t len[N]{};bool good[N]{};
 unsigned head=0,done=0,out=0;                                                // order[head..head+done): the filled ones, oldest first
 unsigned most=0;uint32_t full=0;                                             // the most that were filled at once; how often none was left for the card
 // A buffer to give to the card, or -1.
 int give(){for(unsigned i=0;i<N;++i)if(state[i]==Free){state[i]=Out;++out;return int(i);}return -1;}
 void filled(unsigned i,uint32_t n,bool ok){
  if(i>=N||state[i]!=Out)return;
  state[i]=Done;len[i]=n;good[i]=ok;order[(head+done)%N]=uint8_t(i);++done;--out;if(done>most)most=done;if(!out)++full;}
 // The oldest filled one, or -1. It stays ours until back().
 int next(){if(!done)return -1;const int i=order[head];head=(head+1)%N;--done;return i;}
 void back(unsigned i){if(i<N&&state[i]==Done)state[i]=Free;}
 void count_again(){most=0;full=0;}
};
}
