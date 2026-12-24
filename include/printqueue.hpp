// MOKI 64 0.66.58: the print queue. This file keeps the list of jobs and decides which one goes next; it knows nothing about the network
// or the printer (kernel/print.inc does the sending). Tested on the host in tests/printqueue.cpp.
//
// A job is a finished file (a PDF, or dots for a network printer) waiting for its turn. Up to `slots` jobs are kept at once.
// States: Waiting (its turn has not come), Sending (the one being sent now; only one at a time), Failed (held: it can be retried or
// cancelled; it keeps its place's file). A job that was sent is forgotten, apart from a line in a short history.
#pragma once
#include <stdint.h>
namespace printq{
constexpr unsigned slots=3,history_size=8,name_max=128,host_max=24,note_max=48;
enum State:uint8_t{Free,Waiting,Sending,Failed};
struct Job{
 State state=Free;uint32_t id=0,len=0,pages=0;
 bool direct=false,sheet=false,program=false;unsigned owner=0;   // owner = the program slot that asked (when program)
 char host[host_max]{};char name[name_max]{};char why[note_max]{};
};
struct Done{uint32_t id=0,pages=0;char name[40]{};char result[note_max]{};};
inline void copy(char* d,unsigned cap,const char* s){unsigned i=0;if(cap){for(;s&&s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;}}
struct Queue{
 Job job[slots];Done hist[history_size];unsigned hist_n=0;   // hist: newest at index 0
 uint32_t next_id=1;
 unsigned used()const{unsigned n=0;for(auto& j:job)if(j.state!=Free)++n;return n;}
 bool room()const{return used()<slots;}
 bool sending()const{for(auto& j:job)if(j.state==Sending)return true;return false;}
 int find(uint32_t id)const{for(unsigned i=0;i<slots;++i)if(job[i].state!=Free&&job[i].id==id)return int(i);return -1;}
 // Takes a job into a free slot. Returns the slot, or -1 when the queue is full.
 int add(const char* name,uint32_t len,uint32_t pages,bool direct,const char* host,bool sheet,bool program,unsigned owner){
  for(unsigned i=0;i<slots;++i)if(job[i].state==Free){
   Job& j=job[i];j=Job{};j.state=Waiting;j.id=next_id++;j.len=len;j.pages=pages;j.direct=direct;j.sheet=sheet;j.program=program;j.owner=owner;
   copy(j.host,sizeof j.host,host?host:"");copy(j.name,sizeof j.name,name&&name[0]?name:"Untitled");
   return int(i);
  }
  return -1;
 }
 // The Waiting job that has waited longest, if nothing is being sent.
 int next()const{
  if(sending())return -1;
  int best=-1;for(unsigned i=0;i<slots;++i)if(job[i].state==Waiting&&(best<0||job[i].id<job[unsigned(best)].id))best=int(i);
  return best;
 }
 // How many jobs are ahead of this one (a Sending job counts).
 unsigned ahead(int i)const{
  unsigned n=0;for(unsigned k=0;k<slots;++k)if((job[k].state==Waiting||job[k].state==Sending)&&job[k].id<job[unsigned(i)].id)++n;
  return n;
 }
 void begin(int i){job[unsigned(i)].state=Sending;}
 void remember(const Job& j,const char* result){
  for(unsigned k=history_size-1;k>0;--k)hist[k]=hist[k-1];
  Done& d=hist[0];d=Done{};d.id=j.id;d.pages=j.pages;copy(d.name,sizeof d.name,j.name);copy(d.result,sizeof d.result,result);
  if(hist_n<history_size)++hist_n;
 }
 void done(int i,const char* result){Job& j=job[unsigned(i)];remember(j,result);j=Job{};}
 // The send did not work: keep the job (state Failed) so it can be retried.
 void fail(int i,const char* why){Job& j=job[unsigned(i)];j.state=Failed;copy(j.why,sizeof j.why,why);}
 // Cancel by id. Returns 0 not found, 1 removed, 2 it was being sent (the caller must stop the connection).
 int cancel(uint32_t id){
  const int i=find(id);if(i<0)return 0;
  Job& j=job[unsigned(i)];const bool was=j.state==Sending;remember(j,"Cancelled");j=Job{};return was?2:1;
 }
 // A failed job goes back to the end of the line (it gets a new number so it does not jump ahead of others).
 bool retry(uint32_t id){
  const int i=find(id);if(i<0||job[unsigned(i)].state!=Failed)return false;
  job[unsigned(i)].state=Waiting;job[unsigned(i)].id=next_id++;job[unsigned(i)].why[0]=0;return true;
 }
 // Forgets every failed job. Returns how many.
 unsigned clear_failed(){unsigned n=0;for(auto& j:job)if(j.state==Failed){remember(j,"Cleared");j=Job{};++n;}return n;}
};
}
