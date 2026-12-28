// Joining a WPA2-PSK network with the AIC8800DC (0.43.0). Included inside namespace usbx from aic.inc.
// The card does the radio and the 802.11 association; MOKI does the 4-way handshake itself (wpa_eapol.inc)
// and tells the card the resulting keys. Sends and receives Wi-Fi data on endpoint 1.
// UNVERIFIED on real hardware until Joe tries it. Nothing here is ever written to disk; the password is not logged.
#include "wpa.inc"
#include "wpa_eapol.inc"
#include "aicframe.inc"

void aic_net_attach();
struct Join{bool up=false;uint8_t bssid[6];unsigned ap_idx=0,vif_idx=0;char ssid[33];};
Join aic_link;

// ---- a line typed on the console (the password echoes as stars) ----------------------------------------
unsigned aic_ask(const char* label,char* out,unsigned max,bool secret){
 unsigned n=0;
 say(label);
 for(;;){
  const char k=::key();
  if(!k){asm volatile("pause");continue;}
  if(k=='\n'||k=='\r'){say("\n");out[n]=0;return n;}
  if(k==27){say("\n");out[0]=0;return 0;}
  if(k==8||k==127){
   if(n){--n;say("\n");say(label);for(unsigned i=0;i<n;++i){char t[2]={secret?'*':out[i],0};say(t);}}
   continue;
  }
  if(k>=32&&k<127&&n+1<max){out[n++]=k;char t[2]={secret?'*':k,0};say(t);}
 }
}

// ---- Wi-Fi data on endpoint 1 -----------------------------------------------------------------------------
// Sends one Ethernet frame (see aicframe.inc for the card's own header).
bool aic_tx(const uint8_t* dst,uint16_t ethertype,const uint8_t* payload,unsigned plen,uint32_t status_addr){
 if(plen>1500)return false;
 unsigned total=aic_build_tx(virt(aio.txbuf),dst,aic_mac,ethertype,payload,plen,status_addr,aic_link.ap_idx);
 // 0.104.0: a USB transfer ends with a packet that is not full. At exactly 512, 1024 or 1536 bytes the card would wait for more, and take the next frame
 // for the rest of this one: both are lost. One byte extra ends it; Linux does the same.
 if(total%512==0)virt(aio.txbuf)[total++]=0;
 aio.d_out_done=false;
 aio.ro1.push(aio.txbuf,total,(1u<<10)|(1u<<5)|(1u<<2));
 wr(X.db,4*wf.dev.slot,AIC_DCI_O1);
 if(!aic_pump(1000,[]{return aio.d_out_done;}))return false;
 return aio.d_out_code==1||aio.d_out_code==13;
}
// Waits up to `ms` for one transfer on the data channel. Returns its buffer (-1 = none), to be given back with aio.line.back(); aio.line.len says how long it is.
int aic_data_wait(unsigned ms){
 aic_rx_ready();
 if(!aic_pump(ms,[]{return aio.line.done>0;}))return -1;
 const int i=aio.line.next();if(i<0)return -1;
 if(aio.line.good[i]&&aio.line.len[i])return i;
 aio.line.back(unsigned(i));return -1;
}
// ---- the join ------------------------------------------------------------------------------------------
uint32_t aic_eapol_tx_count=0;
void aic_random(uint8_t* out,unsigned n,const uint8_t* mix,unsigned mixn){
 uint8_t st[20];for(unsigned i=0;i<20;++i)st[i]=uint8_t(i);
 for(unsigned r=0;r<n;r+=20){
  uint8_t buf[64];unsigned m=0;
  for(unsigned i=0;i<8;++i){const uint64_t t=perf::ticks();for(unsigned j=0;j<8;++j)buf[m++]=uint8_t(t>>(8*j));for(unsigned w=0;w<(unsigned(t)&63);++w)asm volatile("pause");}
  uint8_t h[20];wpa::hmac_sha1(st,20,buf,m,h);
  uint8_t h2[20];wpa::hmac_sha1(h,20,mix,mixn,h2);
  for(unsigned i=0;i<20;++i){st[i]=h2[i];if(r+i<n)out[r+i]=h2[i];}
 }
}
const char* aic_join_status(unsigned code){return code==0?"OK":code==1?"UNSPECIFIED FAILURE":code==17?"ACCESS POINT FULL":code==23?"ACCESS POINT REFUSED THE KEY TYPE":"REFUSED";}
bool aic_install_key(bool pairwise,unsigned key_idx,unsigned sta,const uint8_t* key,unsigned klen){
 bool ok=false;
 const bool sent=aic_send_p(pairwise?aic_key_ptk_idx:aic_key_gtk_idx,[&](uint8_t* m){
  m[0]=uint8_t(key_idx);m[1]=uint8_t(sta);
  for(unsigned i=0;i<32;++i)m[8+i]=i<klen?key[i]:0;
  m[4]=uint8_t(klen);
 });
 if(sent){
  const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
  while(perf::ticks()-start<per*1500){                         // skip any stray notices until the answer to the key arrives
   const unsigned id=aic_recv(300);
   if(id==0x25){ok=aio.in_len>=17&&virt(aio.inbuf)[16]==0;break;}
  }
 }
 return ok;
}
bool aic_join_core(const Net& net,const uint8_t* pmk);
void wifi_offer_save(const char* ssid,const uint8_t* pmk);
void aic_join(){
 if(!aic_nnets){if(!aic_scan())return;}
 // choose the network
 unsigned count=0;for(unsigned i=0;i<aic_nnets;++i)if(aic_nets[i].ssid[0])++count;
 if(!count){say("NO NAMED NETWORKS WERE FOUND. TYPE AIC SCAN TO TRY AGAIN.\n");return;}
 char line[80];
 const unsigned got=aic_ask("TYPE THE NUMBER OF THE NETWORK TO JOIN (ENTER = CANCEL): ",line,sizeof line,false);
 if(!got)return;
 unsigned pick=0;for(unsigned i=0;line[i];++i){if(line[i]<'0'||line[i]>'9'){pick=0;break;}pick=pick*10+unsigned(line[i]-'0');}
 if(pick<1||pick>aic_nnets||!aic_nets[pick-1].ssid[0]){say("THAT IS NOT ON THE LIST.\n");return;}
 const Net net=aic_nets[pick-1];
 if(!net.wpa2psk){say("THIS NETWORK DOES NOT USE WPA2 WITH A PASSWORD (CCMP + PSK). NOT SUPPORTED YET.\n");return;}
 unsigned slen=0;while(net.ssid[slen])++slen;
 char pass[72];
 const unsigned pl=aic_ask("TYPE THE WI-FI PASSWORD (IT SHOWS AS STARS; THE PASSWORD ITSELF IS NEVER KEPT): ",pass,sizeof pass,true);
 if(pl<8||pl>63){say("A WPA2 PASSWORD HAS 8 TO 63 CHARACTERS.\n");return;}
 uint8_t pmk[32];
 say("WORKING OUT THE KEY FROM THE PASSWORD...\n");
 wpa::pbkdf2_psk(pass,pl,reinterpret_cast<const uint8_t*>(net.ssid),slen,pmk);
 for(unsigned i=0;i<sizeof pass;++i)pass[i]=0;
 if(aic_join_core(net,pmk))wifi_offer_save(net.ssid,pmk);
 for(unsigned i=0;i<32;++i)pmk[i]=0;
}
// The join itself, from the 32-byte network key (worked out from the typed password, or the saved key). True = joined and the network is in use.
bool aic_join_core(const Net& net,const uint8_t* pmkin){
 unsigned slen=0;while(net.ssid[slen])++slen;
 wpa::Hs h;for(unsigned i=0;i<32;++i)h.pmk[i]=pmkin[i];
 for(unsigned i=0;i<6;++i){h.aa[i]=net.bssid[i];h.spa[i]=aic_mac[i];}
 { // the RSN element we put in the association request (and must repeat in message 2)
  unsigned off=0;for(unsigned i=0;i<aic_connect_idx;++i)off+=aic_len[i];
  const uint8_t* t=aic_blob+off+16;h.rsn_len=0;
  for(unsigned i=0;i+24<aic_len[aic_connect_idx];++i)if(t[i]==0x30&&t[i+1]==0x14&&t[i+2]==1&&t[i+3]==0){h.rsn_len=22;for(unsigned j=0;j<22;++j)h.rsn[j]=t[i+j];break;}
  if(!h.rsn_len){say("INTERNAL ERROR: NO RSN ELEMENT IN THE TEMPLATE.\n");return false;}
 }
 uint8_t mix[12];for(unsigned i=0;i<6;++i){mix[i]=aic_mac[i];mix[6+i]=net.bssid[i];}
 aic_random(h.snonce,32,mix,12);
 aic_link=Join();aic_link.up=false;for(unsigned i=0;i<6;++i)aic_link.bssid[i]=net.bssid[i];
 for(unsigned i=0;i<33;++i)aic_link.ssid[i]=net.ssid[i];
 // 1. connect (scan first, like Linux does)
 bool connected=false;
 for(unsigned attempt=1;attempt<=3&&!connected;++attempt){
  say("CONNECTING, TRY ");number(attempt);say("...\n");
  aic_send(aic_vendor_idx);aic_recv(700);
  aic_scan_run(aic_scan2_idx,[&](uint8_t* m){m[252]=uint8_t(slen);for(unsigned i=0;i<32;++i)m[253+i]=i<slen?uint8_t(net.ssid[i]):0;},false);
  const bool sent=aic_send_p(aic_connect_idx,[&](uint8_t* m){
   m[0]=uint8_t(slen);for(unsigned i=0;i<32;++i)m[1+i]=i<slen?uint8_t(net.ssid[i]):0;
   for(unsigned i=0;i<6;++i)m[34+i]=net.bssid[i];                      // (one padding byte after the name)
   m[40]=uint8_t(net.freq);m[41]=uint8_t(net.freq>>8);m[42]=net.freq>=5000?1:0;
  });
  if(!sent){say("COULD NOT SEND THE CONNECT REQUEST.\n");return false;}
  const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
  while(perf::ticks()-start<per*7000){
   const unsigned id=aic_recv(1000);
   if(id==0x1802){
    const uint8_t* r=virt(aio.inbuf)+16;const unsigned st=r[0]|(r[1]<<8);
    if(st==0){aic_link.vif_idx=r[9];aic_link.ap_idx=r[10];connected=true;say("   CONNECTED TO THE ACCESS POINT (STATION ");number(aic_link.ap_idx);say(").\n");}
    else{say("   THE ACCESS POINT SAID NO (CODE ");number(st);say(", ");say(aic_join_status(st));say(").\n");}
    break;
   }
  }
 }
 if(!connected){say("COULD NOT CONNECT. CHECK THE NETWORK IS IN RANGE AND TRY AIC JOIN AGAIN.\n");return false;}
 // 2. the 4-way handshake
 say("DOING THE SECURITY HANDSHAKE...\n");
 bool have_m2=false,have_m4=false;
 {
  const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
  while(!have_m4&&perf::ticks()-start<per*8000){
   const int got=aic_data_wait(500);
   if(got<0)continue;
   aic_rx_frames(virt(aio.rx[got]),aio.line.len[got],[&](const uint8_t* dst,const uint8_t* src,unsigned type,const uint8_t* pay,unsigned len){
    (void)dst;
    if(type!=0x888e||wpa::cmp(src,net.bssid,6)!=0)return;
    uint8_t out[160];unsigned l;
    if(!have_m2){
     l=wpa::handle_msg1(h,pay,len,out);
     if(l){have_m2=aic_tx(net.bssid,0x888e,out,l,0x80000000u+aic_eapol_tx_count++);say("   MESSAGE 1 RECEIVED, MESSAGE 2 SENT.\n");}
    }else{
     l=wpa::handle_msg3(h,pay,len,out);
     if(l){have_m4=aic_tx(net.bssid,0x888e,out,l,0x80000000u+aic_eapol_tx_count++);say("   MESSAGE 3 RECEIVED AND CHECKED, MESSAGE 4 SENT.\n");}
     else{uint8_t o2[160];const unsigned l1=wpa::handle_msg1(h,pay,len,o2);if(l1){aic_tx(net.bssid,0x888e,o2,l1,0x80000000u+aic_eapol_tx_count++);say("   MESSAGE 1 AGAIN, MESSAGE 2 RESENT.\n");}}
    }
   });
   aio.line.back(unsigned(got));
  }
 }
 if(!have_m4){say(have_m2?"THE HANDSHAKE DID NOT FINISH. THE PASSWORD IS PROBABLY WRONG (MESSAGE 3 NEVER ARRIVED OR FAILED ITS CHECK).\n":"THE ACCESS POINT NEVER STARTED THE HANDSHAKE.\n");return false;}
 // 3. give the keys to the card
 const bool k1=aic_install_key(true,0,aic_link.ap_idx,h.ptk+32,16);
 say(k1?"   PAIRWISE KEY INSTALLED.\n":"   PAIRWISE KEY: THE CARD DID NOT ACCEPT IT.\n");
 const bool k2=aic_install_key(false,h.gtk_idx,0xFF,h.gtk,h.gtk_len>16?16:h.gtk_len);
 say(k2?"   GROUP KEY INSTALLED.\n":"   GROUP KEY: THE CARD DID NOT ACCEPT IT.\n");
 if(!k1||!k2)return false;
 aic_send(aic_p56_idx);aic_recv(500);
 aic_send_p(aic_p75_idx,[&](uint8_t* m){m[0]=uint8_t(aic_link.ap_idx);});aic_recv(500);                 // get station info (the station number Linux used was 1; ours is whatever the card gave us)
 aic_send_p(aic_p1404_idx,[&](uint8_t* m){m[0]=uint8_t(aic_link.ap_idx);m[1]=1;});aic_recv(500);        // open the controlled port for OUR station
 aic_link.up=true;
 say("JOINED \"");say(aic_link.ssid);say("\". THE LINK IS SECURE.\n");
 aic_net_attach();
 return true;
}
