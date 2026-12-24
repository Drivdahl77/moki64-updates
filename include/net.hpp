// MOKI 64 networking: lwIP 2.2.1 connected to a network card driver, plus the pieces the
// console commands use (DHCP status, ping, name lookup, an HTTP client).
//
// lwIP runs without threads ("NO_SYS"): poll() hands received frames to lwIP and runs its
// timers. It is called from the keyboard loop and the desktop loop, and by the wait loops
// below, so the network keeps working whatever MOKI 64 is doing.
//
// The card is reached through a Driver (function pointers), so the same code runs in the
// kernel with the e1000 driver and in tests/net_host.cpp against a simulated card.
//
// The environment provides:  extern "C" uint32_t sys_now();          milliseconds
//                            extern "C" void moki_lwip_assert(...);   a failed lwIP check
#pragma once
#include "net_parse.hpp"
#include <stdint.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wpedantic"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#pragma GCC diagnostic ignored "-Wold-style-cast"
#include "lwip/init.h"
#include "lwip/netif.h"
#include "lwip/etharp.h"
#include "lwip/dhcp.h"
#include "lwip/dns.h"
#include "lwip/raw.h"
#include "lwip/icmp.h"
#include "lwip/inet_chksum.h"
#include "lwip/tcp.h"
#include "lwip/timeouts.h"
#include "lwip/ip4.h"
#include "lwip/prot/ip4.h"
#include "lwip/prot/icmp.h"
#include "netif/ethernet.h"
#pragma GCC diagnostic pop

extern "C" uint32_t sys_now(void);

// Random numbers for lwIP (TCP sequence numbers, DNS and DHCP ids): xorshift, stirred
// with the processor's cycle counter on every call.
inline uint64_t moki_rand_state=0x9e3779b97f4a7c15ull;
extern "C" unsigned int moki_lwip_rand(void){   // defined here: this header is included in one file only
 uint32_t lo,hi;asm volatile("rdtsc":"=a"(lo),"=d"(hi));
 uint64_t x=moki_rand_state^((uint64_t(hi)<<32)|lo);
 x^=x<<13;x^=x>>7;x^=x<<17;moki_rand_state=x;
 return unsigned(x>>16);
}

namespace net {

struct Driver{
 bool (*send)(const uint8_t* frame,uint32_t len)=nullptr;
 uint32_t (*receive)(uint8_t* out,uint32_t cap)=nullptr;    // copies the next frame; 0 = none waiting
 bool (*link)()=nullptr;
 uint8_t mac[6]{};
 const char* name="";
};

inline Driver drv;
inline netif nif;
inline bool started=false;
inline uint32_t last_link_check=0;
inline uint64_t frames_in=0,frames_out=0,dropped_in=0,dropped_out=0;
inline uint8_t frame_out[1536],frame_in[2048];

inline err_t link_output(netif*,pbuf* p){
 if(p->tot_len>sizeof frame_out){++dropped_out;return ERR_IF;}
 pbuf_copy_partial(p,frame_out,p->tot_len,0);
 if(!drv.send(frame_out,p->tot_len)){++dropped_out;return ERR_MEM;}
 ++frames_out;return ERR_OK;
}
inline err_t netif_setup(netif* n){
 n->name[0]='e';n->name[1]='n';
 n->hwaddr_len=6;for(int i=0;i<6;++i)n->hwaddr[i]=drv.mac[i];
 n->mtu=1500;
 n->flags=NETIF_FLAG_BROADCAST|NETIF_FLAG_ETHARP|NETIF_FLAG_ETHERNET;
 n->output=etharp_output;n->linkoutput=link_output;
 netif_set_hostname(n,"moki64");
 return ERR_OK;
}
// Starts lwIP on the card and asks for an address by DHCP.
inline void start(const Driver& d){
 drv=d;
 lwip_init();
 netif_add(&nif,nullptr,nullptr,nullptr,nullptr,netif_setup,ethernet_input);
 netif_set_default(&nif);
 netif_set_up(&nif);
 if(drv.link&&drv.link())netif_set_link_up(&nif);
 dhcp_start(&nif);
 started=true;last_link_check=sys_now();
}
// Switches to another network card (the USB Wi-Fi card, after AIC JOIN): the old card's address is given back,
// the new card's hardware address is used, and DHCP starts again on the new card. The old card is remembered so
// restore_driver() can go back to it.
inline Driver saved_driver;
inline bool have_saved=false;
inline void switch_driver(const Driver& d){
 if(!started){start(d);return;}
 if(!have_saved){saved_driver=drv;have_saved=true;}
 dhcp_release_and_stop(&nif);
 drv=d;
 for(int i=0;i<6;++i)nif.hwaddr[i]=drv.mac[i];
 netif_set_link_down(&nif);
 etharp_cleanup_netif(&nif);
 if(drv.link&&drv.link())netif_set_link_up(&nif);
 dhcp_start(&nif);
 last_link_check=sys_now();
}
inline bool restore_driver(){if(!started||!have_saved)return false;const Driver d=saved_driver;have_saved=false;switch_driver(d);have_saved=false;return true;}
// Moves received frames into lwIP, follows the cable (link) state and runs lwIP's timers.
inline void poll(){
 if(!started)return;
 for(int i=0;i<64;++i){
  const uint32_t n=drv.receive(frame_in,sizeof frame_in);
  if(!n)break;
  ++frames_in;
  pbuf* p=pbuf_alloc(PBUF_RAW,uint16_t(n),PBUF_POOL);
  if(!p){++dropped_in;continue;}
  pbuf_take(p,frame_in,uint16_t(n));
  if(nif.input(p,&nif)!=ERR_OK)pbuf_free(p);
 }
 const uint32_t now=sys_now();
 if(now-last_link_check>=500){
  last_link_check=now;
  const bool up=drv.link&&drv.link();
  if(up&&!netif_is_link_up(&nif))netif_set_link_up(&nif);
  else if(!up&&netif_is_link_up(&nif))netif_set_link_down(&nif);
 }
 sys_check_timeouts();
}
inline bool link_up(){return started&&netif_is_link_up(&nif);}
inline bool has_address(){return started&&!ip4_addr_isany_val(*netif_ip4_addr(&nif));}
inline bool from_dhcp(){return started&&dhcp_supplied_address(&nif);}
// Starts DHCP again (IPCONFIG /RENEW).
inline void renew(){if(!started)return;dhcp_release_and_stop(&nif);dhcp_start(&nif);}

// Text forms -----------------------------------------------------------------------------------------
inline void ip_text(const ip4_addr_t& a,char* out){ip4addr_ntoa_r(&a,out,16);}
inline void mac_text(const uint8_t* m,char* out){
 const char* h="0123456789ABCDEF";
 for(int i=0;i<6;++i){out[i*3]=h[m[i]>>4];out[i*3+1]=h[m[i]&15];out[i*3+2]=i<5?'-':0;}
}
inline bool parse_ip(const char* s,ip_addr_t& out){return ipaddr_aton(s,&out)!=0;}

// Waiting --------------------------------------------------------------------------------------------
// Runs poll() until done() is true. idle() is called in between and returns true to cancel
// (the console uses Esc). Returns 0 done, 1 timed out, 2 cancelled.
enum Wait{W_DONE=0,W_TIMEOUT=1,W_CANCEL=2};
template<class Done,class Idle> int wait(Done done,uint32_t ms,Idle idle){
 const uint32_t start=sys_now();
 for(;;){
  poll();
  if(done())return W_DONE;
  if(sys_now()-start>=ms)return W_TIMEOUT;
  if(idle())return W_CANCEL;
 }
}

// Ping (ICMP echo) ------------------------------------------------------------------------------------
struct Ping{
 raw_pcb* pcb=nullptr;
 uint16_t id=0x4d4b,seq=0;
 bool got=false;
 uint32_t sent=0,rtt=0;uint8_t ttl=0;uint16_t bytes=0;
 ip_addr_t target{};
};
inline Ping ping_state;
inline u8_t ping_receive(void*,raw_pcb*,pbuf* p,const ip_addr_t* from){
 Ping& s=ping_state;
 if(p->tot_len<sizeof(ip_hdr)+sizeof(icmp_echo_hdr))return 0;
 ip_hdr ih;pbuf_copy_partial(p,&ih,sizeof ih,0);
 const uint16_t hl=uint16_t(IPH_HL_BYTES(&ih));
 if(p->tot_len<hl+sizeof(icmp_echo_hdr))return 0;
 icmp_echo_hdr eh;pbuf_copy_partial(p,&eh,sizeof eh,hl);
 if(eh.type!=ICMP_ER||eh.id!=lwip_htons(s.id)||eh.seqno!=lwip_htons(s.seq)||!ip_addr_eq(from,&s.target))return 0;
 s.got=true;s.rtt=sys_now()-s.sent;s.ttl=IPH_TTL(&ih);s.bytes=uint16_t(p->tot_len-hl-sizeof(icmp_echo_hdr));
 pbuf_free(p);return 1;                                         // ours: lwIP need not look at it
}
// Sends one echo request with `size` bytes of data. False if it could not be sent.
inline bool ping_send(const ip_addr_t& to,uint16_t size=32){
 Ping& s=ping_state;
 if(!s.pcb){s.pcb=raw_new(IP_PROTO_ICMP);if(!s.pcb)return false;raw_recv(s.pcb,ping_receive,nullptr);raw_bind(s.pcb,IP_ADDR_ANY);}
 pbuf* p=pbuf_alloc(PBUF_IP,uint16_t(sizeof(icmp_echo_hdr)+size),PBUF_RAM);
 if(!p)return false;
 icmp_echo_hdr* h=static_cast<icmp_echo_hdr*>(p->payload);
 ++s.seq;s.got=false;s.target=to;
 h->type=ICMP_ECHO;h->code=0;h->chksum=0;h->id=lwip_htons(s.id);h->seqno=lwip_htons(s.seq);
 uint8_t* data=reinterpret_cast<uint8_t*>(h+1);
 for(uint16_t i=0;i<size;++i)data[i]=uint8_t('a'+i%23);      // the same filler other systems use
 h->chksum=inet_chksum(h,uint16_t(sizeof(icmp_echo_hdr)+size));
 s.sent=sys_now();
 const err_t e=raw_sendto(s.pcb,p,&to);
 pbuf_free(p);
 return e==ERR_OK;
}

// Name lookup (DNS) -----------------------------------------------------------------------------------
// One lookup at a time. A late answer to an abandoned lookup is ignored (the token changes).
struct Lookup{uint32_t token=0;bool done=false,found=false;ip_addr_t addr{};};
inline Lookup lookup_state;
inline void lookup_found(const char*,const ip_addr_t* ip,void* arg){
 Lookup& l=lookup_state;
 if(uint32_t(reinterpret_cast<uintptr_t>(arg))!=l.token)return;
 l.done=true;l.found=ip!=nullptr;if(ip)l.addr=*ip;
}
// Starts looking up `name` (a dotted address is converted at once). Returns false if it cannot
// start; otherwise lookup_state.done becomes true when the answer is in.
inline bool lookup_start(const char* name){
 Lookup& l=lookup_state;
 ++l.token;l.done=false;l.found=false;
 if(parse_ip(name,l.addr)){l.done=true;l.found=true;return true;}
 const err_t e=dns_gethostbyname(name,&l.addr,lookup_found,reinterpret_cast<void*>(uintptr_t(l.token)));
 if(e==ERR_OK){l.done=true;l.found=true;return true;}
 return e==ERR_INPROGRESS;
}
inline void lookup_abandon(){++lookup_state.token;}
inline int dns_count(){int n=0;for(u8_t i=0;i<DNS_MAX_SERVERS;++i){const ip_addr_t* a=dns_getserver(i);if(a&&!ip_addr_isany(a))++n;}return n;}

// HTTP client -----------------------------------------------------------------------------------------
// HTTP/1.0 GET over TCP into a caller's buffer. One transfer at a time.
// 0.75.0: secure pages (kernel/tls.inc). Nothing here when the kernel has not filled it in (the host tests).
struct SecureOps{bool(*begin)(const Url&)=nullptr;void(*connected)()=nullptr;void(*received)(tcp_pcb*,pbuf*)=nullptr;void(*pump)()=nullptr;void(*end)()=nullptr;};
inline SecureOps secure_ops;
struct Http{
 bool secure=false;uint16_t port=80;
 tcp_pcb* pcb=nullptr;
 uint8_t* buf=nullptr;uint32_t cap=0,len=0;
 uint64_t total=0;               // every byte that arrived, including what did not fit in buf (SPEED)
 bool connected=false,done=false,failed=false,truncated=false;
 err_t error=ERR_OK;
 char request[3000];uint32_t request_len=0,request_sent=0;
 bool aborted=false;               // tcp_abort was used inside one of lwIP's own calls: lwIP must be told
 const uint8_t* out=nullptr;   // a caller's request (http_send) instead of `request`
};
inline Http http;
inline void http_detach(){
 if(!http.pcb)return;
 tcp_arg(http.pcb,nullptr);tcp_recv(http.pcb,nullptr);tcp_sent(http.pcb,nullptr);tcp_err(http.pcb,nullptr);tcp_poll(http.pcb,nullptr,0);
}
inline void http_finish(){
 if(!http.pcb)return;
 http_detach();
 if(tcp_close(http.pcb)!=ERR_OK){tcp_abort(http.pcb);http.aborted=true;}
 http.pcb=nullptr;
}
inline void http_cancel(){
 if(http.secure&&secure_ops.end)secure_ops.end();
 if(!http.pcb)return;
 http_detach();tcp_abort(http.pcb);http.pcb=nullptr;http.aborted=true;
}
inline void http_push(){
 // As much of the request as the send buffer takes.
 while(http.pcb&&http.request_sent<http.request_len){
  uint32_t n=http.request_len-http.request_sent;const uint32_t room=tcp_sndbuf(http.pcb);if(n>room)n=room;if(n>0xffff)n=0xffff;if(!n)break;
  const uint8_t* src=http.out?http.out:reinterpret_cast<const uint8_t*>(http.request);
  if(tcp_write(http.pcb,src+http.request_sent,uint16_t(n),TCP_WRITE_FLAG_COPY)!=ERR_OK)break;
  http.request_sent+=n;
 }
 if(http.pcb)tcp_output(http.pcb);
}
inline err_t http_sent(void*,tcp_pcb*,u16_t){if(http.secure){secure_ops.pump();return http.aborted?(http.aborted=false,ERR_ABRT):ERR_OK;}http_push();return ERR_OK;}
inline bool reply_complete(const uint8_t* data,uint32_t len);
inline err_t http_recv(void*,tcp_pcb* pcb,pbuf* p,err_t){
 if(http.secure){secure_ops.received(pcb,p);return http.aborted?(http.aborted=false,ERR_ABRT):ERR_OK;}
 if(!p){http.done=true;http_finish();return ERR_OK;}         // the server closed: the reply is complete
 http.total+=p->tot_len;
 for(pbuf* q=p;q;q=q->next){
  const uint8_t* d=static_cast<const uint8_t*>(q->payload);
  for(uint16_t i=0;i<q->len;++i){if(http.len<http.cap)http.buf[http.len++]=d[i];else http.truncated=true;}
 }
 tcp_recved(pcb,p->tot_len);pbuf_free(p);
 // A server that keeps the connection open: the reply is complete once Content-Length bytes are in.
 if(!http.truncated&&reply_complete(http.buf,http.len)){
  http.done=true;http_detach();
  if(tcp_close(pcb)!=ERR_OK){tcp_abort(pcb);http.pcb=nullptr;return ERR_ABRT;}
  http.pcb=nullptr;
 }
 return ERR_OK;
}
inline void http_err(void*,err_t e){
 http.pcb=nullptr;                                              // lwIP has already freed it
 if(e==ERR_RST&&http.connected&&http.len>0){http.done=true;return;}   // some servers reset after a complete reply
 http.failed=true;http.error=e;
}
inline err_t http_connected(void*,tcp_pcb*,err_t e){
 if(e!=ERR_OK){http.failed=true;http.error=e;return e;}
 http.connected=true;if(http.secure){secure_ops.connected();return http.aborted?(http.aborted=false,ERR_ABRT):ERR_OK;}http_push();return ERR_OK;
}
// Connects for the request that is ready in `http`.
inline bool http_connect(const ip_addr_t& to){
 http.pcb=tcp_new_ip_type(IPADDR_TYPE_V4);
 if(!http.pcb)return false;
 tcp_arg(http.pcb,nullptr);tcp_recv(http.pcb,http_recv);tcp_sent(http.pcb,http_sent);tcp_err(http.pcb,http_err);
 if(tcp_connect(http.pcb,&to,http.port,http_connected)!=ERR_OK){http_cancel();return false;}
 http.aborted=false;return true;
}
// Opens the connection and queues the request. False if it cannot start.
// With `via_port` (0.25.0), the connection goes to `to`:via_port instead, and the request
// names the whole address (GET https://host/path), as a request to a proxy does: that is how
// secure pages go through run.sh's helper on the computer.
inline bool http_start(const ip_addr_t& to,const Url& u,uint8_t* buf,uint32_t cap,uint16_t via_port=0){
 http_cancel();
 const bool secure=u.https&&(via_port==0||via_port==443)&&secure_ops.begin;if(secure)via_port=0;   // MOKI does it itself; `to` is not used
 http.secure=secure;http.aborted=false;
 http.buf=buf;http.cap=cap;http.len=0;http.total=0;http.connected=http.done=http.failed=http.truncated=false;http.error=ERR_OK;http.out=nullptr;
 // the request
 uint32_t n=0;auto add=[&](const char* s){while(*s&&n+1<sizeof http.request)http.request[n++]=*s++;};
 add("GET ");
 if(via_port){
  add(u.https?"https://":"http://");add(u.host);
  const uint16_t dflt=u.https?443:80;
  if(u.port!=dflt){char p[8];uint32_t k=0;char t[8];uint32_t v=u.port;do{t[k++]=char('0'+v%10);v/=10;}while(v);uint32_t j=0;p[j++]=':';while(k)p[j++]=t[--k];p[j]=0;add(p);}
 }
 add(u.path);add(" HTTP/1.0\r\nHost: ");add(u.host);
 if(u.port!=(u.https?443:80)){char p[8];uint32_t k=0;char t[8];uint32_t v=u.port;do{t[k++]=char('0'+v%10);v/=10;}while(v);uint32_t j=0;p[j++]=':';while(k)p[j++]=t[--k];p[j]=0;add(p);}
 add("\r\nUser-Agent: MOKI64/0.27.0\r\nAccept: */*\r\nConnection: close\r\n\r\n");
 http.request_len=n;http.request_sent=0;
 http.port=via_port?via_port:u.port;
 if(secure)return secure_ops.begin(u);
 return http_connect(to);
}
// The computer MOKI 64 runs on, in QEMU's network: where run.sh's helpers are.
inline ip_addr_t computer(){ip_addr_t a;IP_ADDR4(&a,10,0,2,2);return a;}

// Sends a request the caller has written in full (`data`, which must stay put until the
// transfer ends) to port `port` and collects the reply in buf, like http_start (0.23.0).
inline bool http_send(const ip_addr_t& to,uint16_t port,const uint8_t* data,uint32_t len,uint8_t* buf,uint32_t cap){
 http_cancel();http.secure=false;
 http.buf=buf;http.cap=cap;http.len=0;http.total=0;http.connected=http.done=http.failed=http.truncated=false;http.error=ERR_OK;
 http.out=data;http.request_len=len;http.request_sent=0;
 http.pcb=tcp_new_ip_type(IPADDR_TYPE_V4);
 if(!http.pcb){http.out=nullptr;return false;}
 tcp_arg(http.pcb,nullptr);tcp_recv(http.pcb,http_recv);tcp_sent(http.pcb,http_sent);tcp_err(http.pcb,http_err);
 if(tcp_connect(http.pcb,&to,port,http_connected)!=ERR_OK){http_cancel();http.out=nullptr;return false;}
 return true;
}

// True when the headers are in, give a Content-Length (no chunks), and the whole body is in.
inline bool reply_complete(const uint8_t* data,uint32_t len){
 // only the headers are read (a copy, so a chunked body is never touched)
 uint32_t end=0;for(uint32_t i=0;i+1<len&&i<16384;++i){if(data[i]=='\n'&&(data[i+1]=='\n'||(data[i+1]=='\r'&&i+2<len&&data[i+2]=='\n'))){end=i+(data[i+1]=='\n'?2:3);break;}}
 if(!end)return false;
 static uint8_t head[16400];for(uint32_t i=0;i<end;++i)head[i]=data[i];
 Reply r;if(!parse_reply(head,end,r,false))return false;
 return !r.chunked&&r.length>=0&&uint64_t(len-r.body)>=uint64_t(r.length);
}

} // namespace net
