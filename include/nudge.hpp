// MOKI 64 0.104.0, new in 0.107.0: small pieces to the Dell (send me the next picture) that nobody confirms. TCP by itself waits 0.2 seconds or more before it says
// them again, and in a video that shows. Here EVERYTHING that is not confirmed is said again after twice the usual time, 30 to 60 ms, then after half as long again,
// and from 100 ms on twice as long every time. As soon as anything gets through it starts afresh.
// Until 0.106.0 it was one piece at a time, the first after up to 200 ms: two lost pieces, or one lost twice, stopped a video for 0.3 to 0.6 seconds.
// Pure sums: tests/nudge.cpp. The connection itself: again() below, used by kernel/remote.inc and tests/net_loss.cpp.
#pragma once
#include <stdint.h>
namespace nudge{
struct Nudge{
 uint32_t since=0,wait=0,usual=20,again=0,base=0;bool on=false,said=false;       // usual: how long a confirmation takes, in ms, kept on the high side; again: how often it was needed
 // Once a round. open: something of ours is not confirmed. acked: up to where it is. True: say it again now.
 bool look(uint32_t now,bool open,uint32_t acked){
  if(on&&(!open||acked!=base)){
   if(!said){const uint32_t t=now-since;usual=t>usual?t:usual-(usual-t)/8;}
   else usual+=usual/4+1;                                                        // said twice: which one was answered is not known. Perhaps only too early, so a little more patience
   if(usual>100)usual=100;
   on=false;}
  base=acked;
  if(!open)return false;
  if(!on){on=true;said=false;since=now;wait=usual*2<30?30:usual*2>60?60:usual*2;return false;}
  if(now-since<wait)return false;
  since=now;wait=wait<100?wait+wait/2:wait*2>2000?2000:wait*2;said=true;++again;return true;}
};
}
#ifdef LWIP_HDR_TCP_PRIV_H
namespace nudge{
// Sends everything that is not confirmed once more. lwIP's own count of tries (after 12 it gives up) stays as it is.
inline bool all(tcp_pcb* p){
 if(tcp_rexmit_rto_prepare(p)!=ERR_OK)return false;
 const auto tries=p->nrtx;tcp_rexmit_rto_commit(p);p->nrtx=tries;return true;}
}
#endif
