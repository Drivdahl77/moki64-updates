// Keeps an eye on the Wi-Fi link (0.79.0). The card does not say when the access point has forgotten us, so silence is the sign: nothing
// received for 10 seconds brings a question to the router, asked three times, and no answer in 10 more seconds means the link is gone. Then the
// saved network is joined again: 3 times a minute apart, and after that every 3 minutes for as long as it takes (0.99.1; it used to give up).
// A try keeps the desktop waiting, so the later ones only come while nobody is using the computer. tests/wifiwatch.cpp runs these rules.
#pragma once
#include <stdint.h>
namespace wifiwatch{
enum class Do{Nothing,Ask,Lost,Join};             // Lost: mark the link as down (Join follows on the next step)
struct Watch{
 bool armed=false;unsigned tries=0,asks=0;uint64_t seen=0,since=0,asked=0,next=0;
 void off(){*this=Watch{};}                       // the Wi-Fi was left on purpose
 // 0.83.2: the card did not wake, or the network was not found, when MOKI started: try again too, the first time after 20 seconds.
 void start_failed(uint64_t ms){off();armed=true;next=ms+20000;}
 bool away(bool up)const{return armed&&!up;}      // it should be there and is not
 Do step(uint64_t ms,bool up,uint64_t received,bool idle=true){
  if(up){
   armed=true;tries=0;next=0;
   if(received!=seen||!since){seen=received;since=ms?ms:1;asked=0;asks=0;return Do::Nothing;}
   if(ms-since<10000)return Do::Nothing;
   if(!asks||(asks<3&&ms-asked>=3000)){asked=ms;++asks;return Do::Ask;}
   if(asks<3||ms-asked<4000)return Do::Nothing;
   since=asked=0;asks=0;return Do::Lost;
  }
  if(!armed||ms<next||(tries>=3&&!idle))return Do::Nothing;
  if(tries<1000)++tries;
  return Do::Join;
 }
 void joined(uint64_t ms,bool ok){since=asked=0;asks=0;if(!ok)next=ms+(tries<3?60000:180000);}      // how the try ended
};
}
