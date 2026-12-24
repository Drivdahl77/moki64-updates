// Host test for the Wi-Fi watchdog's rules (include/wifiwatch.hpp).
#include "wifiwatch.hpp"
#include <cstdio>
using namespace wifiwatch;
static unsigned n=0,bad=0;static void ok(bool b,const char* w){++n;if(!b){++bad;printf("FAILED: %s\n",w);}}
int main(){
 Watch w;uint64_t t=5000;
 for(int i=0;i<1000;++i)ok(w.step(t+=100,false,0)==Do::Nothing,"never joined: leave it alone");
 for(int i=0;i<2000;++i)ok(w.step(t+=100,true,uint64_t(i/50))==Do::Nothing,"frames keep coming: nothing to do");
 uint64_t rx=40;ok(w.step(t+=100,true,rx)==Do::Nothing,"last frame");const uint64_t q=t;Do d;
 while((d=w.step(t+=100,true,rx))==Do::Nothing&&t<q+99000){}ok(d==Do::Ask&&t-q==30000,"asks after 30 seconds");
 ok(w.step(t+=100,true,++rx)==Do::Nothing&&w.step(t+=20000,true,rx)==Do::Nothing,"an answer: all is well");
 while((d=w.step(t+=100,true,rx))==Do::Nothing){}ok(d==Do::Ask,"asks again");const uint64_t a=t;
 while((d=w.step(t+=100,true,rx))==Do::Nothing){}ok(d==Do::Lost&&t-a==10000,"no answer in 10 seconds: lost");
 for(int k=0;k<3;++k){const uint64_t from=t;while((d=w.step(t+=100,false,rx))==Do::Nothing){}ok(d==Do::Join,"joins again");ok(k?t-from>=60000:t-from==100,"at once, then a minute apart");w.joined(t,false);}
 while((d=w.step(t+=100,false,rx))==Do::Nothing){}ok(d==Do::GiveUp,"says so after 3 tries");
 for(int i=0;i<3000;++i)ok(w.step(t+=100,false,rx)==Do::Nothing,"and stays quiet");
 w.joined(t,true);ok(w.step(t+=100,true,rx)==Do::Nothing&&w.tries==0,"joined by hand: everything starts over");
 ok(w.step(t+=100,false,rx)==Do::Join,"dropped: joins at once");w.off();ok(w.step(t+=100,false,rx)==Do::Nothing,"left on purpose: no joining");
 // 0.83.2: the start itself failed
 w.start_failed(t);const uint64_t t0=t;while(t<t0+19900)ok(w.step(t+=100,false,rx)==Do::Nothing,"waits 20 seconds after a failed start");
 ok(w.step(t+=100,false,rx)==Do::Join,"then tries");w.joined(t,false);int joins=1,gave=0;
 for(int i=0;i<6000;++i){const Do d=w.step(t+=100,false,rx);if(d==Do::Join){++joins;w.joined(t,false);}if(d==Do::GiveUp)++gave;}
 ok(joins==3&&gave==1,"three tries, then gives up once");
 w.start_failed(t);while(w.step(t+=100,false,rx)!=Do::Join);w.joined(t,true);ok(w.step(t+=100,true,rx)==Do::Nothing&&w.tries==0,"joined on the second try: all is well");
 printf("Wi-Fi watchdog tests %s: %u checks\n",bad?"FAILED":"passed",n);return bad?1:0;
}
