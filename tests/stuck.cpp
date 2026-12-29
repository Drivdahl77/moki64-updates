// When the Dell Browser counts as stuck (include/stuck.hpp).
#include "stuck.hpp"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
using namespace stuck;
int main(){
 Watch w;uint32_t t=0xfffff000u,talk=5;const auto run=[&](uint32_t ms,bool q){for(uint32_t i=0;i<ms;++i){const Do d=w.look(++t,q,talk);if(d!=Nothing)return d;}return Nothing;};
 CHECK(run(100000,true)==Nothing);                                               // a page that stands still, nobody touches it
 w.input(t);CHECK(run(2990,true)==Nothing);w.sign();w.picture(true);CHECK(run(100000,true)==Nothing&&!w.asked);       // the usual: a click, a picture
 w.input(t);CHECK(run(3000,true)==Ask&&w.asked==1&&!w.forgotten);run(200,true);w.picture(false);CHECK(w.same==1&&!w.old&&run(100000,true)==Nothing);      // the click did nothing: one question, no more
 for(int i=0;i<1000;++i){w.input(t);const Do d=run(100,true);CHECK(d!=Reconnect);if(d==Ask)w.picture(false);}CHECK(w.asked>20&&w.asked<40);w.reset();       // somebody hammers on a dead spot: at most every 3 s
 w.input(t);CHECK(run(3000,false)==Ask&&w.forgotten==1);w.picture(true);CHECK(w.old==1);                                 // our own mistake, cured
 w.input(t);CHECK(run(3000,true)==Ask);++talk;CHECK(run(8000,true)==Reconnect&&w.again==1&&w.state==Watch::Fine);        // the sharing is stuck, the Dell is not
 w.input(t);CHECK(run(3000,true)==Ask);CHECK(run(60000,true)==Nothing&&w.again==1);w.drop();                             // the network is gone: not ours to judge
 w.input(t);CHECK(run(3000,true)==Ask);for(int i=0;i<20;++i){++talk;CHECK(run(3000,true)==Nothing);w.coming(t);}w.picture(true);CHECK(w.again==1&&w.old==2);     // a slow line
 puts("PASS stuck or not");}
