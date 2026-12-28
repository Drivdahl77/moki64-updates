// When something is said again (include/nudge.hpp).
#include "nudge.hpp"
#include <cassert>
#include <cstdio>
int main(){
 nudge::Nudge n;uint32_t t=100,a=0;const auto run=[&](uint32_t ms){unsigned k=0;for(uint32_t i=0;i<ms;++i)k+=n.look(++t,true,a);return k;};
 const auto done=[&]{++a;assert(!n.look(++t,false,a));};
 for(int i=0;i<200;++i){assert(!run(5));done();}assert(n.usual<14&&!n.again);                     // a quick network: never too early
 assert(run(30)==0&&run(1)==1);assert(run(44)==0&&run(1)==1);assert(run(66)==0&&run(1)==1);assert(run(99)==0&&run(2)==1);assert(run(190)==0&&run(20)==1);     // 30, 45, 67, 100, 200
 assert(run(20000)<14);                                                                           // nobody there: ever less often
 ++a;assert(run(20)==0);assert(run(45)==1);                                                       // one of several pieces got through: afresh for the rest
 done();for(int i=0;i<60;++i){assert(!run(5));done();}assert(n.usual<14);                         // more patience, soon gone again
 nudge::Nudge slow;t=0;a=0;for(int i=0;i<50;++i){for(int k=0;k<55;++k)assert(!slow.look(++t,true,a)||i<4);slow.look(++t,false,++a);}      // a slow one: not every time too early
 nudge::Nudge flow;t=0;a=0;for(int i=0;i<5000;++i)assert(!flow.look(++t,true,a=uint32_t(i/10)));  // always something on the way, and always getting on
 nudge::Nudge round;t=0xffffff00u;unsigned k=0;for(int i=0;i<600;++i)k+=round.look(++t,true,7);assert(k>=4&&k<=6);                       // the clock goes round
 puts("PASS when to say it again");}
