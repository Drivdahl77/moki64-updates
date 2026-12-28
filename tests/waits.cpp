// Why the Dell Browser stood still (include/waits.hpp).
#include "waits.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
using namespace waits;
int main(){
 Waits w;uint32_t t=5000;w.reset(t);
 const auto still=[&](uint32_t ms,Why y){for(uint32_t i=0;i<ms;++i)w.waiting(++t,y);w.picture(t);};
 still(9000,Nothing);assert(!w.longest);                                                       // the first one says nothing
 for(int i=0;i<3;++i)still(50,Half);still(5000,Nothing);assert(!w.longest);                        // three pictures are not a video
 for(int i=0;i<12;++i)still(50,Half);assert(w.longest==50&&w.why==Half);
 for(uint32_t i=0;i<30;++i)w.waiting(++t,Asked);for(int i=0;i<600;++i)w.waiting(++t,Missing);still(100,Half);
 assert(w.longest==730&&w.why==Missing&&w.slow[Missing]==1&&!w.slow[Half]);
 for(int i=0;i<8;++i)still(40,Nothing);still(1000,Nothing);assert(w.longest==1000&&w.why==Nothing&&w.slow[Nothing]==1);
 for(int i=0;i<4;++i)still(400,Nothing);assert(w.slow[Nothing]==4);                              // slower and slower: the fourth is no longer right after a video
 for(int i=0;i<8;++i)still(10,Half);w.skip();t+=9000;still(5,Half);assert(w.longest==1000);
 w.reset(t);assert(!w.pictures&&!w.longest&&!w.slow[Nothing]);puts("PASS why it stood still");}
