// MOKI 64 0.101.0: the sums behind the Task Manager (kernel/taskman.inc). No screen and no hardware here, so tests/taskview.cpp can check them.
#pragma once
#include <stdint.h>
namespace taskview{
constexpr unsigned history=60;                                  // one minute, a value a second
// The last minute of one line in a graph, in tenths of a percent.
struct Ring{
 uint16_t v[history]{};unsigned n=0,at=0;
 void push(unsigned x){v[at]=uint16_t(x>1000?1000:x);at=(at+1)%history;if(n<history)++n;}
 unsigned get(unsigned age)const{return age<n?v[(at+history-1-age)%history]:0;}      // 0: the newest
};
// part of whole, in tenths of a percent; never more than 1000, never a division by zero.
inline unsigned share(uint64_t part,uint64_t whole){
 if(!whole)return 0;if(part>=whole)return 1000;
 while(part>(~0ull)/1000){part>>=1;whole>>=1;}
 return unsigned((part*1000+whole/2)/whole);
}
// What was added since last time. A program that was closed and opened again starts from 0, so its count can be lower than before.
inline uint64_t since(uint64_t now,uint64_t before){return now>=before?now-before:now;}
// How busy the first core is. It never sleeps: the desktop goes round and round looking for something to do, and an empty round is not work.
// So the quickest round of the last second says what an empty one costs. A round with nothing to do counts as work only for
// what it took beyond twice that. `most` is the longest an empty round can be believed to take: when every round of a second was slow, MOKI was busy.
struct Rounds{
 uint64_t most=0,empty=0,least=~0ull,busy=0;
 void begin(uint64_t longest){most=empty=longest;least=~0ull;busy=0;}
 // One round of `t`. worked: something was done for the person. True when any of it was work.
 bool add(uint64_t t,bool worked){
  if(t<least)least=t;
  if(worked){busy+=t;return true;}
  if(t<=empty*2)return false;
  busy+=t-empty*2;return true;
 }
 // Once a second. Returns the work since the last time.
 uint64_t second(){const uint64_t b=busy;busy=0;empty=least<most?least:most;least=~0ull;return b;}
};
// "84 KB", "512 MB", "7.4 GB". From pages of 4 KB.
inline void memory_text(char* o,unsigned cap,uint64_t pages){
 char t[24];unsigned n=0;
 const auto num=[&](uint64_t v){char d[20];unsigned k=0;do{d[k++]=char('0'+v%10);v/=10;}while(v);while(k&&n<20)t[n++]=d[--k];};
 const uint64_t mb10=pages*10/256;
 if(pages<256){num(pages*4);t[n++]=' ';t[n++]='K';}
 else if(mb10>=10240){const uint64_t g=(mb10+512)/1024;num(g/10);t[n++]='.';t[n++]=char('0'+g%10);t[n++]=' ';t[n++]='G';}
 else if(mb10>=100){num((mb10+5)/10);t[n++]=' ';t[n++]='M';}
 else{num(mb10/10);t[n++]='.';t[n++]=char('0'+mb10%10);t[n++]=' ';t[n++]='M';}
 t[n++]='B';unsigned i=0;for(;i<n&&i+1<cap;++i)o[i]=t[i];if(cap)o[i]=0;
}
// "3.4%", "12%", "0%".
inline void percent_text(char* o,unsigned cap,unsigned tenths){
 char t[8];unsigned n=0;
 if(tenths>=100||!tenths){const unsigned p=(tenths+5)/10;if(p>=100)t[n++]='1';if(p>=10)t[n++]=char('0'+p/10%10);t[n++]=char('0'+p%10);}
 else{t[n++]=char('0'+tenths/10);t[n++]='.';t[n++]=char('0'+tenths%10);}
 t[n++]='%';unsigned i=0;for(;i<n&&i+1<cap;++i)o[i]=t[i];if(cap)o[i]=0;
}
// How the graphs of the cores are laid out: as many next to each other as looks even.
inline unsigned columns(unsigned cores){unsigned c=1;while(c*c<cores)++c;return c>5?5:c;}
}
