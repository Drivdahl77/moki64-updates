// When a question is said again (include/nudge.hpp).
#include "nudge.hpp"
#include <cassert>
#include <cstdio>
int main(){
 nudge::Nudge n;uint32_t t=100;const auto run=[&](uint32_t ms){unsigned k=0;for(uint32_t i=0;i<ms;++i)k+=n.look(++t,true);return k;};
 for(int i=0;i<200;++i){assert(!run(5));assert(!n.look(++t,false));}assert(n.usual<14&&!n.again);          // a quick network: never too early
 assert(run(39)==0&&run(20)==1);assert(run(70)==0);assert(run(45)==1);                              // 40, then twice as long
 n.look(++t,false);assert(n.usual<18);for(int i=0;i<40;++i){run(5);n.look(++t,false);}assert(n.usual<14);       // a little more patience, soon gone again
 assert(run(39)==0);n.look(++t,false);assert(n.usual>=39);assert(run(150)==0);assert(run(20)==1);n.look(++t,false);       // a slow one: more patience
 nudge::Nudge far;t=0;for(int i=0;i<50;++i){for(int k=0;k<90;++k)assert(!far.look(++t,true)||i<2);far.look(++t,false);}
 assert(run(60000)<40);puts("PASS when to say it again");}
