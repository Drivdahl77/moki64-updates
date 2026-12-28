// Who answers while a video stands still (include/witness.hpp).
#include "witness.hpp"
#include <cstdio>
#include <cstdlib>
#define CHECK(x) do{if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
using namespace witness;
static Witness w;static uint32_t t=1000;
// one wait of ms; the router and the Dell answer after r and d ms (0: not at all); the Dell confirms after c ms (0: not)
static void wait(uint32_t ms,uint32_t r,uint32_t d,uint32_t c,bool slow=true){
 const uint32_t began=t;struct C{uint32_t at;uint16_t nr;} calls[100];unsigned n=0;
 for(;t-began<ms;++t){if(w.look(t,began,c&&t-began>=c))calls[n++]={t,w.number()};
  for(unsigned k=0;k<n;++k){if(r&&t==calls[k].at+r)w.answer(Router,calls[k].nr,t);if(d&&t==calls[k].at+d)w.answer(Dell,calls[k].nr,t);}}
 w.end(t,ms,1,slow);++t;}
int main(){
 wait(60,5,5,20);CHECK(!w.seen&&!w.open);wait(200,5,5,20,false);CHECK(!w.seen);
 wait(400,5,20,30);CHECK(w.count[Both]==1&&w.last[0].confirm==30&&w.last[0].ms==400&&w.last[0].of[0]==5&&w.last[0].good[0]==5&&w.last[0].good[1]==5);
 wait(400,5,0,0);CHECK(w.count[RouterOnly]==1&&w.last[1].confirm==0&&w.last[1].good[1]==0);
 wait(400,0,0,0);CHECK(w.count[Neither]==1);wait(400,0,9,0);CHECK(w.count[DellOnly]==1);
 wait(400,150,150,0);CHECK(w.count[Neither]==2);                                             // too late is no answer
 wait(600000,3,3,0);CHECK(w.count[Both]==2&&w.last[5].of[0]==calls_max);                     // never more than so many calls
 const uint16_t old=w.number();wait(130,1,1,0,false);w.look(t,t-200,false);w.answer(Router,old,t);CHECK(!w.back[0][0]);w.drop();CHECK(!w.open);
 for(int i=0;i<3000;++i)wait(300+unsigned(rand())%300,1+unsigned(rand())%99,1+unsigned(rand())%99,0);CHECK(w.count[Both]==3002&&w.seen==3006);     // the numbers go round
 w.reset();CHECK(!w.seen&&!w.count[Both]);puts("PASS who answers while a video stands still");}
