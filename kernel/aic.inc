// AIC8800DC USB Wi-Fi card (0.42.0): wake it up by replaying what Linux sends, show its MAC, list networks.
// Included inside namespace usbx. Everything has time-outs. UNVERIFIED on real hardware until Joe tries it.
#include "aic_replay.inc"
#include "../include/aicset.hpp"
#include "../include/rxline.hpp"
constexpr unsigned aic_rx_n=48;             // 0.102.0: buffers that lie ready for what the card receives; more than a whole TCP window (32 pieces)
struct AicIo{
 bool ready=false;Ring ro1,ri1,ro2,ri2;uint64_t outbuf=0,inbuf=0;
 bool out_done=false,in_done=false,in_pending=false;unsigned out_code=0,in_code=0,in_len=0;
 uint64_t txbuf=0,rx[aic_rx_n]{};            // Wi-Fi data channel (endpoint 1): one page to send from, many to receive into
 rxline::Line<aic_rx_n> line;uint8_t owner[256]{};      // owner: which buffer a place in the ring ri1 stands for
 bool d_out_done=false;unsigned d_out_code=0;
};
AicIo aio;
uint64_t aic_in_events=0;
enum{AIC_DCI_O1=2,AIC_DCI_I1=3,AIC_DCI_O2=4,AIC_DCI_I2=5};
void aic_ep(uint32_t* e,Ring& r,bool in,unsigned mps){e[0]=0;e[1]=(3u<<1)|((in?6u:2u)<<3)|(mps<<16);e[2]=uint32_t(r.phys)|1u;e[3]=uint32_t(r.phys>>32);e[4]=mps;}
bool aic_event(const Trb& t);
bool aic_open(){
 Device& d=wf.dev;
 if(aio.ready)return true;
 unsigned code=control(d,0x00,9,1,0,0);
 if(code!=1){say("SET CONFIGURATION FAILED (");number(code);say(").\n");return false;}
 if(!aio.ro1.init(16)||!aio.ri1.init(128)||!aio.ro2.init(16)||!aio.ri2.init(16)){say("OUT OF MEMORY.\n");return false;}
 aio.outbuf=page();aio.inbuf=page();aio.txbuf=page();
 bool all=true;for(auto& b:aio.rx){b=page();all=all&&b;}
 if(!aio.outbuf||!aio.inbuf||!aio.txbuf||!all){say("OUT OF MEMORY.\n");return false;}
 uint32_t* ic=ctx_at(d.in_ctx,0);for(unsigned i=0;i<X.ctx/4*33;++i)ic[i]=0;
 ic[1]=1u|(1u<<AIC_DCI_O1)|(1u<<AIC_DCI_I1)|(1u<<AIC_DCI_O2)|(1u<<AIC_DCI_I2);
 uint32_t* sl=ctx_at(d.in_ctx,1);
 const uint32_t* cur=reinterpret_cast<const uint32_t*>(virt(d.out_ctx));
 for(unsigned i=0;i<8;++i)sl[i]=cur[i];
 sl[0]=(sl[0]&~(31u<<27))|(AIC_DCI_I2<<27);
 aic_ep(ctx_at(d.in_ctx,AIC_DCI_O1+1),aio.ro1,false,wf.out_mps[1]);
 aic_ep(ctx_at(d.in_ctx,AIC_DCI_I1+1),aio.ri1,true,wf.in_mps[1]);
 aic_ep(ctx_at(d.in_ctx,AIC_DCI_O2+1),aio.ro2,false,wf.out_mps[2]);
 aic_ep(ctx_at(d.in_ctx,AIC_DCI_I2+1),aio.ri2,true,wf.in_mps[2]);
 code=command(d.in_ctx,(12u<<10)|(d.slot<<24));
 if(code!=1){say("CONFIGURE ENDPOINT FAILED (");number(code);say(").\n");return false;}
 aio.ready=true;wifi_hook=aic_event;return true;
}
// One transfer event of the Wi-Fi card: sets the flags the waiting code looks at. (Also called from usb_tick, so no event is lost.)
bool aic_event(const Trb& t){
 const unsigned slot=t.control>>24,dci=(t.control>>16)&31,code=t.status>>24;
 if(slot!=wf.dev.slot||!wf.ok)return false;
 if(dci==AIC_DCI_O2){aio.out_done=true;aio.out_code=code;}
 else if(dci==AIC_DCI_I2){aio.in_done=true;aio.in_pending=false;aio.in_code=code;aio.in_len=2048-(t.status&0xFFFFFF);}
 else if(dci==AIC_DCI_I1){++aic_in_events;const uint64_t at=((uint64_t(t.p1)<<32|t.p0)-aio.ri1.phys)/16;const uint32_t left=t.status&0xFFFFFF;if(at<128)aio.line.filled(aio.owner[at],left<4096?4096-left:0,code==1||code==13);}
 else if(dci==AIC_DCI_O1){aio.d_out_done=true;aio.d_out_code=code;}
 else return false;
 return true;
}
// Gives the card every buffer that is free.
void aic_rx_ready(){
 bool any=false;
 for(int i;(i=aio.line.give())>=0;any=true){aio.owner[aio.ri1.idx]=uint8_t(i);aio.ri1.push(aio.rx[i],4096,(1u<<10)|(1u<<5)|(1u<<2));}
 if(any)wr(X.db,4*wf.dev.slot,AIC_DCI_I1);
}
// Collects transfer events for up to `ms`, until `stop()` says so.
template<class F> bool aic_pump(unsigned ms,F stop){
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 for(;;){
  Trb t;
  while(next_event(t)){
   if(((t.control>>10)&63)!=32)continue;
   handle_transfer(t);                                    // the hook sends the card's events to aic_event
  }
  if(stop())return true;
  if(perf::ticks()-start>per*ms)return false;
  asm volatile("pause");
 }
}
void aic_arm(){
 if(aio.in_pending)return;
 aio.in_done=false;aio.in_pending=true;
 aio.ri2.push(aio.inbuf,2048,(1u<<10)|(1u<<5)|(1u<<2));
 wr(X.db,4*wf.dev.slot,AIC_DCI_I2);
}
// Sends table message k; `patch` may change the copy (it gets a pointer to the message parameters).
template<class F> bool aic_send_p(unsigned k,F patch){
 const unsigned len=aic_len[k];unsigned off=0;for(unsigned i=0;i<k;++i)off+=aic_len[i];
 uint8_t* b=virt(aio.outbuf);for(unsigned i=0;i<len;++i)b[i]=aic_blob[off+i];
 patch(b+16);
 aio.out_done=false;
 aio.ro2.push(aio.outbuf,len,(1u<<10)|(1u<<5)|(1u<<2));
 wr(X.db,4*wf.dev.slot,AIC_DCI_O2);
 if(!aic_pump(1000,[]{return aio.out_done;}))return false;
 return aio.out_code==1||aio.out_code==13;
}
bool aic_send(unsigned k){return aic_send_p(k,[](uint8_t*){});}
// Waits for one answer from the card; returns its message number (0 = none).
unsigned aic_recv(unsigned ms){
 aic_arm();
 if(!aic_pump(ms,[]{return aio.in_done;}))return 0;
 aio.in_done=false;
 if(!(aio.in_code==1||aio.in_code==13)||aio.in_len<16)return 0;
 const uint8_t* r=virt(aio.inbuf);
 return r[4]|(r[5]<<8);
}
uint8_t aic_mac[6]={0,0,0,0,0,0};aicset::Air aic_air;bool aic_awake=false;             // aic_awake: the card was told not to doze, and it answered
void aic_hex2(unsigned v){char t[12];hex_text(v,2,t);say(t);}
bool aic_wake(){
 unsigned bad=0,silent=0,shown=0;aic_awake=false;
 for(unsigned k=0;k<aic_startup_n;++k){
  bool woke=false;
  if(!aic_send_p(k,[&](uint8_t* m){woke=aicset::stay_awake(aic_id[k],aic_len[k],m);})){say("COULD NOT SEND MESSAGE ");number(k);say(".\n");return false;}
  const unsigned id=aic_recv(aic_id[k]==0x69?1500:700);
  if(!id){++silent;if(silent>=3){say("THE CARD STOPPED ANSWERING AT MESSAGE ");number(k);say(" OF ");number(aic_startup_n);say(".\n");return false;}continue;}
  if(aic_expect[k]&&id!=aic_expect[k]){++bad;if(shown<3){++shown;say("   MESSAGE ");number(k);say(": EXPECTED ANSWER ");say_hex(aic_expect[k],4);say(", GOT ");say_hex(id,4);say("\n");}}
  if(woke&&id==aic_expect[k])aic_awake=true;
  const uint8_t* r=virt(aio.inbuf);
  if(id==0x74&&aio.in_len>=22){for(unsigned i=0;i<6;++i)aic_mac[i]=r[16+i];say("   CARD MAC ADDRESS: ");for(unsigned i=0;i<6;++i){if(i)say(":");aic_hex2(r[16+i]);}say("\n");}
  if(id==0x81&&aio.in_len>=36){say("   CARD SOFTWARE: ");say_text(r+16,32);say("\n");}
 }
 say("   SENT ");number(aic_startup_n);say(" START-UP MESSAGES, ");number(bad);say(" ANSWERED DIFFERENTLY, ");number(silent);say(" NOT ANSWERED.\n");
 wf.awake=true;return true;
}
struct Net{char ssid[33];unsigned ch,rssi_neg,freq;uint8_t bssid[6];bool wpa2psk;};
Net aic_nets[32];unsigned aic_nnets=0;
void aic_result(const uint8_t* r,unsigned n){
 if(n<16+12+36)return;
 const uint8_t* p=r+16;unsigned flen=p[0]|(p[1]<<8);
 const unsigned freq=p[4]|(p[5]<<8);const int rssi=int(int8_t(p[9]));
 const uint8_t* f=p+12;if(flen+28>n)flen=n-28;
 if(flen<36)return;
 const unsigned fc=f[0];if(fc!=0x80&&fc!=0x50)return;     // beacon or probe response
 Net x;x.ssid[0]=0;unsigned slen=0;
 for(unsigned i=0;i<6;++i)x.bssid[i]=f[16+i];
 x.freq=freq;x.wpa2psk=false;
 x.ch=freq>=5000?(freq-5000)/5:freq==2484?14:(freq-2407)/5;x.rssi_neg=rssi<0?unsigned(-rssi):0;
 bool got=false;
 for(unsigned i=36;i+2<=flen;){
  const unsigned tag=f[i],l=f[i+1];if(i+2+l>flen)break;
  if(tag==0){slen=l>32?32:l;for(unsigned j=0;j<slen;++j)x.ssid[j]=char(f[i+2+j]);x.ssid[slen]=0;got=true;}
  else if(tag==3&&l==1&&freq<5000)x.ch=f[i+2];
  else if(tag==48&&l>=20){                                   // RSN: needs CCMP for pairwise and PSK for the key management
   bool ccmp=false,psk=false;
   for(unsigned j=i+2;j+4<=i+2+l;++j){
    if(f[j]==0x00&&f[j+1]==0x0f&&f[j+2]==0xac){if(f[j+3]==4)ccmp=true;if(f[j+3]==2)psk=true;}
   }
   x.wpa2psk=ccmp&&psk;
  }
  i+=2+l;
 }
 if(!got)return;
 for(unsigned i=0;i<aic_nnets;++i){bool same=true;for(unsigned j=0;j<6;++j)if(aic_nets[i].bssid[j]!=x.bssid[j])same=false;if(same){aic_nets[i]=x;return;}}
 if(aic_nnets<32)aic_nets[aic_nnets++]=x;
}
// Runs one scan (table message `idx`, optionally patched) and collects the results.
template<class F> bool aic_scan_run(unsigned idx,F patch,bool show){
 if(!aic_send_p(idx,patch)){say("COULD NOT SEND THE SCAN REQUEST.\n");return false;}
 if(show)say("SCANNING...\n");
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 bool done=false;
 while(!done&&perf::ticks()-start<per*9000){
  const unsigned id=aic_recv(1500);
  if(id==0x1004)aic_result(virt(aio.inbuf),aio.in_len);
  else if(id==0x1001)done=true;
 }
 if(!show)return done;
 say(done?"SCAN FINISHED. NETWORKS FOUND: ":"SCAN DID NOT REPORT AN END. NETWORKS FOUND SO FAR: ");number(aic_nnets);say("\n");
 for(unsigned i=0;i<aic_nnets;++i){
  say("   ");number(i+1);say(". \"");say(aic_nets[i].ssid);say("\"  CHANNEL ");number(aic_nets[i].ch);say("  SIGNAL -");number(aic_nets[i].rssi_neg);
  say(aic_nets[i].wpa2psk?"":"  (NOT WPA2-PSK)");say("\n");
 }
 return true;
}
bool aic_scan(){aic_nnets=0;return aic_scan_run(aic_scan_idx,[](uint8_t*){},true);}
#include "aicjoin.inc"
#include "aicnet.inc"
// what: 0 = wake (if needed) and scan, 1 = wake only, 2 = scan only, 3 = join a network
void aic_command(unsigned what){
 quiet=false;
 if(what==4){aic_net_detach();return;}
 if(!X.running){say("THE USB DRIVER IS NOT RUNNING.\n");return;}
 if(!wf.ok){
  say(aic.ok?"THE CARD IS STILL IN FAKE-DRIVE MODE. TYPE USB SWITCH FIRST.\n":"NO AWAKE WI-FI CARD (368B:88DF) WAS FOUND. PLUG IT IN, RESTART MOKI 64, AND TYPE USB.\n");
  return;
 }
 if(!aic_open())return;
 if(what!=2&&!wf.awake){say("WAKING THE CARD...\n");if(!aic_wake())return;}
 else if(what==2&&!wf.awake){say("WAKE THE CARD FIRST: TYPE AIC.\n");return;}
 if(what==3){aic_join();return;}
 if(what==4){aic_net_detach();return;}
 if(what!=1)aic_scan();
}
