#include "../include/printqueue.hpp"
#include <cstdio>
#include <cstring>
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
int main(){
 printq::Queue q;
 CHECK(q.room()&&q.used()==0&&!q.sending()&&q.next()<0);
 const int a=q.add("Letter",1000,2,false,"",false,true,4);
 const int b=q.add("Budget",2000,1,true,"192.168.1.114",true,false,0);
 const int c=q.add("Notes",300,1,false,"",false,false,0);
 CHECK(a==0&&b==1&&c==2&&!q.room()&&q.used()==3);
 CHECK(q.add("Fourth",1,1,false,"",false,false,0)<0);                 // full
 CHECK(q.job[a].id==1&&q.job[b].id==2&&q.job[c].id==3);
 CHECK(q.job[b].direct&&std::strcmp(q.job[b].host,"192.168.1.114")==0&&q.job[a].program&&q.job[a].owner==4&&q.job[b].sheet);
 CHECK(q.next()==a);                                                  // first come, first served
 q.begin(a);CHECK(q.sending()&&q.next()<0);                           // only one at a time
 CHECK(q.ahead(b)==1&&q.ahead(c)==2&&q.ahead(a)==0);
 q.done(a,"Sent");
 CHECK(q.used()==2&&q.room()&&q.hist_n==1&&q.hist[0].id==1&&std::strcmp(q.hist[0].result,"Sent")==0&&std::strcmp(q.hist[0].name,"Letter")==0);
 CHECK(q.next()==b);
 // a failure keeps the job; the next one still goes
 q.begin(b);q.fail(b,"Could not reach the printer");
 CHECK(q.job[b].state==printq::Failed&&!q.sending()&&q.next()==c&&q.used()==2);
 q.begin(c);q.done(c,"Sent");
 CHECK(q.used()==1&&q.next()<0);                                      // failed jobs are not picked up by themselves
 CHECK(q.retry(2)&&q.job[b].state==printq::Waiting&&q.job[b].id==4&&q.job[b].why[0]==0&&q.next()==b);
 CHECK(!q.retry(2)&&!q.retry(99));                                    // old number is gone; unknown number
 // retry goes to the back of the line
 const int d=q.add("Later",5,1,false,"",false,false,0);
 q.begin(b);q.fail(b,"x");CHECK(q.retry(4)&&q.job[b].id>q.job[d].id&&q.next()==d);
 // cancel: waiting, sending, unknown
 CHECK(q.cancel(q.job[b].id)==1);
 {printq::Queue r;r.add("A",1,1,false,"",false,false,0);r.add("B",1,1,false,"",false,false,0);
  r.begin(0);CHECK(r.cancel(1)==2&&r.used()==1&&r.hist[0].id==1&&std::strcmp(r.hist[0].result,"Cancelled")==0);
  CHECK(r.cancel(1)==0&&r.cancel(2)==1&&r.used()==0&&r.hist_n==2);}
 // failed jobs can be cleared
 {printq::Queue r;r.add("A",1,1,false,"",false,false,0);r.add("B",1,1,false,"",false,false,0);r.add("C",1,1,false,"",false,false,0);
  r.begin(0);r.fail(0,"no");r.begin(1);r.done(1,"Sent");CHECK(r.clear_failed()==1&&r.used()==1&&r.job[2].state==printq::Waiting);CHECK(r.clear_failed()==0);}
 // history keeps the newest 8, newest first
 {printq::Queue r;for(int k=0;k<12;++k){const int i=r.add("J",1,1,false,"",false,false,0);r.begin(i);r.done(i,"Sent");}
  CHECK(r.hist_n==8&&r.hist[0].id==12&&r.hist[7].id==5);}
 // long names and empty names are safe
 {printq::Queue r;char big[400];std::memset(big,'x',399);big[399]=0;r.add(big,1,1,false,big,false,false,0);
  CHECK(std::strlen(r.job[0].name)==printq::name_max-1&&std::strlen(r.job[0].host)==printq::host_max-1);
  r.done(0,big);CHECK(std::strlen(r.hist[0].name)==39&&std::strlen(r.hist[0].result)==printq::note_max-1);
  r.add("",1,1,false,nullptr,false,false,0);CHECK(std::strcmp(r.job[0].name,"Untitled")==0);}
 if(fails){std::printf("%d failures\n",fails);return 1;}
 std::printf("print queue tests passed\n");return 0;
}
