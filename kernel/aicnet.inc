// The USB Wi-Fi card as MOKI's network card (0.44.0). Included inside namespace usbx from aic.inc, after aicjoin.inc.
// lwIP (the network stack) talks to the card through net::Driver: send one Ethernet frame, receive one frame.
// Received frames wait in a small queue; the card is polled without ever waiting. UNVERIFIED on real hardware.
void aic_command(unsigned);
struct RxFrame{uint16_t len;uint8_t d[1536];};
constexpr unsigned aic_q_n=64;RxFrame aic_q[aic_q_n];unsigned aic_qh=0,aic_qt=0;
uint64_t aic_rx_count=0,aic_rx_drop=0,aic_tx_count=0,aic_tx_fail=0,aic_last_ka=0;
// Looks at the data channel once, without waiting, and queues whatever frames arrived.
void aic_data_poll(){
 if(!aio.ready||!aic_link.up)return;
 aic_rx_ready();
 aic_pump(0,[]{return true;});
 // a delivery can also be without a frame for us (an answer of the card, or damaged): then the next one
 for(int got;aic_qh==aic_qt&&(got=aio.line.next())>=0;){
 if(aio.line.good[got])aic_rx_frames(virt(aio.rx[got]),aio.line.len[got],[&](const uint8_t* dst,const uint8_t* src,unsigned type,const uint8_t* pay,unsigned len){
  if(len+14>sizeof(RxFrame::d)){++aic_rx_drop;return;}
  const unsigned next=(aic_qt+1)%aic_q_n;
  if(next==aic_qh){++aic_rx_drop;return;}                                      // queue full: drop (TCP will resend)
  RxFrame& f=aic_q[aic_qt];
  for(unsigned i=0;i<6;++i){f.d[i]=dst[i];f.d[6+i]=src[i];}
  f.d[12]=uint8_t(type>>8);f.d[13]=uint8_t(type);
  for(unsigned i=0;i<len;++i)f.d[14+i]=pay[i];
  f.len=uint16_t(14+len);aic_qt=next;++aic_rx_count;
 });
 aio.line.back(unsigned(got));aic_rx_ready();}
}
bool aic_net_send(const uint8_t* f,uint32_t n){
 if(n<14||!aic_link.up)return false;
 const bool ok=aic_tx(f,uint16_t((unsigned(f[12])<<8)|f[13]),f+14,n-14,0);
 if(ok)++aic_tx_count;else ++aic_tx_fail;
 return ok;
}
uint32_t aic_net_receive(uint8_t* out,uint32_t cap){
 if(aic_qh==aic_qt)aic_data_poll();
 if(aic_qh==aic_qt)return 0;
 const RxFrame& f=aic_q[aic_qh];aic_qh=(aic_qh+1)%aic_q_n;
 if(f.len>cap)return 0;
 for(unsigned i=0;i<f.len;++i)out[i]=f.d[i];
 return f.len;
}
uint64_t aic_counter(unsigned w){return w==0?aic_rx_count:w==1?aic_rx_drop:w==2?aic_tx_count:aic_tx_fail;}
bool aic_net_link(){return aic_link.up;}
// Every 6 seconds Linux asks the card how the link to the router is; so do we.
void aic_tick(){
 if(!aic_link.up||!aio.ready)return;
 const uint64_t now=perf::ticks(),per=tsc_per_ms?tsc_per_ms:1000000;
 if(now-aic_last_ka<per*6000)return;
 aic_last_ka=now;
 if(aic_send_p(aic_p75_idx,[](uint8_t* m){m[0]=uint8_t(aic_link.ap_idx);}))
  for(unsigned i=0;i<3;++i){                                                     // 0.105.0: the answer has the signal in it. Something else the card had to tell can come first
   const unsigned id=aic_recv(200);if(id==118)aic_air.answer(virt(aio.inbuf)+16,aio.in_len-16);if(!id||id==118)break;}
}
#ifdef USB_HOST_TEST
void aic_watchdog(){}
void aic_net_attach(){}                                   // the host USB tests have no network stack
void aic_net_detach(){}
void wifi_offer_save(const char*,const uint8_t*){}
void aic_start(bool){}
#else
void aic_status(){
 say("   SENT ");number(aic_tx_count);say(" FRAMES (");number(aic_tx_fail);say(" FAILED). CARD TRANSFERS IN ");number(aic_in_events);
 say(", FRAMES QUEUED ");number(aic_rx_count);say(", DROPPED ");number(aic_rx_drop);say(".\n");
}
void aic_net_attach(){
 net::Driver d;
 d.send=aic_net_send;d.receive=aic_net_receive;d.link=aic_net_link;
 for(unsigned i=0;i<6;++i)d.mac[i]=aic_mac[i];
 d.name="USB Wi-Fi (AIC8800DC)";
 aic_qh=aic_qt=0;aic_last_ka=perf::ticks();
 net::switch_driver(d);
 say("ASKING THE ROUTER FOR AN INTERNET ADDRESS...\n");
 const int w=net::wait([]{return net::from_dhcp();},20000,[]{return false;});
 if(w==net::W_DONE){
  char t[16];
  say("GOT AN ADDRESS: ");net::ip_text(*netif_ip4_addr(&net::nif),t);say(t);
  say(", ROUTER ");net::ip_text(*netif_ip4_gw(&net::nif),t);say(t);say(".\n");
  say("MOKI 64 NOW USES THE WI-FI CARD FOR THE NETWORK. TYPE IPCONFIG, PING OR START THE BROWSER.\n");
 }else{
  say("THE ROUTER DID NOT GIVE AN ADDRESS IN 20 SECONDS. TYPE IPCONFIG TO SEE IF IT ARRIVED LATE.\n");
  aic_status();
 }
 say("(AIC WIRED GOES BACK TO THE CABLE.)\n");
}
wifiwatch::Watch aic_watch;bool aic_watch_busy=false,aic_start_missed=false;   // aic_start_missed: the saved network was not joined when MOKI started
void aic_net_detach(){
 aic_watch.off();aic_start_missed=false;aic_link.up=false;if(net::restore_driver())say("BACK TO THE WIRED NETWORK PORT. DHCP STARTED THERE.\n");
 else say("THE WI-FI CARD IS NOT IN USE AS THE NETWORK.\n");
}
// ---- saved network and automatic start (0.45.0) -------------------------------------------------------------
#include "wifikey.inc"
void aic_machine_key(uint8_t out[20]){
 char brand[49];uint32_t r[4];
 for(unsigned i=0;i<3;++i){
  asm volatile("cpuid":"=a"(r[0]),"=b"(r[1]),"=c"(r[2]),"=d"(r[3]):"a"(0x80000002u+i),"c"(0));
  for(unsigned j=0;j<16;++j)brand[i*16+j]=char(r[j/4]>>(8*(j%4)));
 }
 brand[48]=0;
 uint32_t a,b,c,d;asm volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1u),"c"(0));
 wifikey::machine_key(::ahci_model(),brand,a,out);
}
void wifi_offer_save(const char* ssid,const uint8_t* pmk){
 char a[8];
 if(!rescue_boot())if(!aic_ask("SAVE THIS NETWORK SO WI-FI STARTS BY ITSELF AT BOOT? (Y/N): ",a,sizeof a,false)||(a[0]!='y'&&a[0]!='Y')){say("NOT SAVED.\n");return;}
 unsigned slen=0;while(ssid[slen])++slen;
 uint8_t key[20],salt[8],blob[wifikey::SIZE];
 aic_machine_key(key);aic_random(salt,8,reinterpret_cast<const uint8_t*>(ssid),slen);
 if(!wifikey::seal(key,ssid,slen,pmk,salt,blob)){say("COULD NOT SAVE (NAME TOO LONG).\n");return;}
 if(::wifi_store_save(blob,wifikey::SIZE))say("SAVED. FROM NOW ON WI-FI STARTS BY ITSELF AT BOOT. WIFI FORGET ERASES IT. THE PASSWORD ITSELF IS NOT KEPT.\n");
 else say("COULD NOT SAVE IT (IS THE MOKI64 PARTITION READY?).\n");
}
// Wakes the card (USB SWITCH first if it is still in fake-drive mode). False if there is no usable card.
bool aic_bring_up(){
 if(!X.running)return false;
 if(!wf.ok&&aic.ok)usb_switch();
 if(!wf.ok)return false;
 aic_command(1);
 return wf.awake;
}
// Tells the card to leave the network it thinks it is in (SM_DISCONNECT_REQ, reason 3), and lets it finish.
void aic_leave(){
 uint8_t* b=virt(aio.outbuf);for(unsigned i=0;i<20;++i)b[i]=0;
 b[0]=0x0f;b[2]=0x11;b[8]=0x03;b[9]=0x18;b[10]=6;b[12]=0x64;b[14]=3;b[16]=3;b[18]=uint8_t(aic_link.vif_idx);
 aio.out_done=false;aio.ro2.push(aio.outbuf,19,(1u<<10)|(1u<<5)|(1u<<2));wr(X.db,4*wf.dev.slot,AIC_DCI_O2);
 if(!aic_pump(1000,[]{return aio.out_done;}))return;
 for(unsigned i=0;i<4;++i){const unsigned id=aic_recv(500);if(!id||id==0x1805)break;}
}
void aic_start(bool boot);
int wifi_state=0;                                                              // for the desktop: 0 fine, 1 the saved network is away, 2 joining it now
// 0.79.0: joins the saved network again when the link is lost (include/wifiwatch.hpp has the rules).
void aic_watchdog(){
 if(aic_watch_busy||(!aio.ready&&!aic_start_missed)){wifi_state=0;return;}
 wifi_state=aic_watch.away(aic_link.up)?1:0;
 if(aic_link.up)aic_start_missed=false;
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000;
 switch(aic_watch.step(perf::ticks()/per,aic_link.up,aic_rx_count,::desktop_idle())){
  case wifiwatch::Do::Ask:{const ip4_addr_t gw=*netif_ip4_gw(&net::nif);if(!ip4_addr_isany_val(gw))etharp_request(&net::nif,&gw);break;}
  case wifiwatch::Do::Lost:aic_link.up=false;break;
  case wifiwatch::Do::Join:
   aic_watch_busy=true;wifi_state=2;::desktop_show();say(aic_start_missed?"THE WI-FI DID NOT START. TRYING AGAIN...\n":"THE WI-FI LINK WAS LOST. JOINING THE SAVED NETWORK AGAIN...\n");
   if(aio.ready&&aic_watch.tries<3)aic_leave();
   aic_start(true);if(aic_link.up)aic_start_missed=false;aic_watch.joined(perf::ticks()/per,aic_link.up);aic_watch_busy=false;wifi_state=aic_link.up?0:1;::desktop_show();break;
  default:break;
 }
}
void aic_missed(bool boot){if(boot&&!aic_watch_busy){aic_start_missed=true;aic_watch.start_failed(perf::ticks()/(tsc_per_ms?tsc_per_ms:1000000));}}
// boot: true when started at boot (silent if nothing is saved or no card is plugged in)
void aic_start(bool boot){
 uint8_t blob[wifikey::SIZE+8];
 const unsigned n=::wifi_store_load(blob,sizeof blob);
 if(!X.running){if(!boot)say("THE USB DRIVER IS NOT RUNNING.\n");return;}
 if(!wf.ok&&!aic.ok){if(!boot)say("NO WI-FI CARD WAS FOUND. PLUG IT IN, RESTART MOKI 64 AND TRY AGAIN.\n");return;}
 if(!n){
  if(boot)return;
  say("NO NETWORK IS SAVED YET, SO YOU CHOOSE ONE NOW.\n");
  if(!aic_bring_up()){say("COULD NOT WAKE THE CARD.\n");return;}
  if(aic_scan())aic_join();
  return;
 }
 uint8_t key[20],pmk[32];char ssid[33];
 aic_machine_key(key);
 const unsigned o=wifikey::open(key,blob,n,ssid,pmk);
 if(o){say(o==2?"THE SAVED WI-FI KEY WAS MADE ON ANOTHER COMPUTER (OR IS DAMAGED). WIFI FORGET ERASES IT; AIC JOIN JOINS BY HAND.\n":"THE SAVED WI-FI FILE IS NOT A VALID KEY. WIFI FORGET ERASES IT.\n");return;}
 if(boot&&!aic_watch_busy&&net::link_up()){say("CABLE IS PLUGGED IN, SO WI-FI WAS NOT STARTED. TYPE WIFI START TO USE WI-FI.\n");return;}
 say("STARTING WI-FI \"");say(ssid);say("\" (SAVED). THIS TAKES ABOUT HALF A MINUTE.");say(boot&&!aic_watch_busy?" BOOT CONTINUES AFTERWARDS.\n":"\n");
 if(!aic_bring_up()){say("COULD NOT WAKE THE WI-FI CARD. TYPE WIFI START TO TRY AGAIN.\n");aic_missed(boot);return;}
 if(!aic_scan()){say("COULD NOT SCAN. TYPE WIFI START TO TRY AGAIN.\n");aic_missed(boot);return;}
 for(unsigned i=0;i<aic_nnets;++i){
  if(!aic_nets[i].wpa2psk)continue;
  unsigned k=0;while(ssid[k]&&aic_nets[i].ssid[k]==ssid[k])++k;
  if(ssid[k]||aic_nets[i].ssid[k])continue;
  const Net net=aic_nets[i];
  if(!aic_join_core(net,pmk)){say("COULD NOT JOIN. IF YOU CHANGED THE WI-FI PASSWORD, TYPE WIFI FORGET AND THEN AIC JOIN.\n");aic_missed(boot);}
  for(unsigned j=0;j<32;++j)pmk[j]=0;
  return;
 }
 for(unsigned j=0;j<32;++j)pmk[j]=0;
 say("THE SAVED NETWORK IS NOT IN RANGE. TYPE WIFI START TO TRY AGAIN.\n");
 aic_missed(boot);
}
#endif
