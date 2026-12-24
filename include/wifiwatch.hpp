// Keeps an eye on the Wi-Fi link (0.79.0). The card does not say when the access point has forgotten us, so silence is the sign: nothing
// received for 30 seconds brings a question to the router, and no answer in 10 more means the link is gone. Then the saved network is joined
// again, up to 3 times, a minute apart. The rules (those of 0.71.66) are here, apart from the hardware: tests/wifiwatch.cpp runs them.
#pragma once
#include <stdint.h>
namespace wifiwatch{
enum class Do{Nothing,Ask,Lost,Join,GiveUp};      // Lost: mark the link as down (Join follows on the next step)
struct Watch{
 bool armed=false;unsigned tries=0;uint64_t seen=0,since=0,asked=0,next=0;
 void off(){*this=Watch{};}                       // the Wi-Fi was left on purpose
 // 0.83.2: the card did not wake, or the network was not found, when MOKI started: try again too, the first time after 20 seconds.
 void start_failed(uint64_t ms){off();armed=true;next=ms+20000;}
 Do step(uint64_t ms,bool up,uint64_t received){
  if(up){
   armed=true;tries=0;next=0;
   if(received!=seen||!since){seen=received;since=ms?ms:1;asked=0;return Do::Nothing;}
   if(ms-since<30000)return Do::Nothing;
   if(!asked){asked=ms;return Do::Ask;}
   if(ms-asked<10000)return Do::Nothing;
   since=asked=0;return Do::Lost;
  }
  if(!armed||ms<next)return Do::Nothing;
  if(tries<3){++tries;return Do::Join;}
  if(tries==3){++tries;return Do::GiveUp;}
  return Do::Nothing;
 }
 void joined(uint64_t ms,bool ok){since=asked=0;if(!ok)next=ms+60000;}      // how the try ended
};
}
