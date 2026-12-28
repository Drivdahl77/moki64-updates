// MOKI 64 0.104.0: a small question on its own (send me the next picture) that nobody confirms. TCP by itself waits 0.2 seconds or more before it says it again,
// and in a video that shows. Here it is said again after some four times as long as an answer usually takes, 40 ms at least, and then twice as long every time.
// Only while nothing of an answer has come. Pure sums: tests/nudge.cpp. The connection itself is in kernel/remote.inc.
#pragma once
#include <stdint.h>
namespace nudge{
struct Nudge{
 uint32_t since=0,wait=0,usual=20,again=0;bool on=false,said=false;             // usual: how long a confirmation takes, in ms, kept on the high side; again: how often it was needed
 // Once a round. open: something of ours is not confirmed. True: say it again now.
 bool look(uint32_t now,bool open){
  if(!open){if(on&&!said){const uint32_t t=now-since;usual=t>usual?t:usual-(usual-t)/8;if(usual>100)usual=100;}
   else if(on){usual+=usual/4+1;if(usual>100)usual=100;}                         // said twice: which one was answered is not known. Perhaps only too early, so a little more patience
   on=false;return false;}
  if(!on){on=true;said=false;since=now;wait=usual*4<40?40:usual*4>200?200:usual*4;return false;}
  if(now-since<wait)return false;
  since=now;wait=wait*2>2000?2000:wait*2;said=true;++again;return true;}
};
}
