// MOKI 64 0.103.0: why did the Dell Browser stand still? While MOKI waits for a picture it looks at the connection, every round. A wait counts when pictures came
// quickly right before it (a video), since a page on which nothing moves sends nothing. LAG shows the result (kernel/remote.inc). Pure sums: tests/waits.cpp.
#pragma once
#include <stdint.h>
namespace waits{
// Missing: a later piece is here, an earlier one is not, so it got lost and must be sent again. Asked: the Dell has not confirmed that it got our question.
// Half: a part of the picture is here and the rest does not come. Nothing: the Dell knows that we wait, and sends nothing.
enum Why:unsigned{Missing,Asked,Half,Nothing,kinds};
constexpr const char* names[kinds]={"A PIECE GOT LOST","THE DELL DID NOT CONFIRM","THE REST DID NOT COME","THE DELL SENT NOTHING"};
constexpr uint32_t slow_ms=300;
struct Waits{
 uint32_t pictures=0,longest=0,slow[kinds]{},began=0;unsigned why=Nothing;
 uint32_t last=0,seen=0,time[kinds]{},recent[8]{};unsigned at=0;bool any=false;
 void reset(uint32_t now){*this=Waits{};began=now;}
 void waiting(uint32_t now,Why w){if(any){const uint32_t d=now-seen;time[w]+=d;}seen=now;}
 // Forget the wait that goes on now (the window was hidden, the link was new).
 void skip(){any=false;for(auto& t:time)t=0;at=0;for(auto& r:recent)r=0;pictures_before=0;}
 uint32_t pictures_before=0;
 bool video()const{return any&&pictures_before>=8&&last-recent[at]<=2000;}                    // eight pictures in the two seconds before: a wait counts
 unsigned mostly()const{unsigned most=0;for(unsigned k=1;k<kinds;++k)if(time[k]>time[most])most=k;return most;}
 void picture(uint32_t now){
  if(any){const uint32_t gap=now-last;
   if(video()){
    const unsigned most=mostly();
    if(gap>longest){longest=gap;why=most;}if(gap>=slow_ms)++slow[most];}
  }
  recent[at]=now;at=(at+1)%8;++pictures;++pictures_before;last=seen=now;any=true;for(auto& t:time)t=0;}
};
}
