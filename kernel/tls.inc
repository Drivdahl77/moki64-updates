// MOKI 64 0.75.0: secure (https://) pages, without any helper. BearSSL (third_party/bearssl) does the TLS 1.2 protocol and all
// the cryptography; TLS 1.3 is include/tls13.hpp (0.80.0). This file connects them to net::http. A site is asked with TLS 1.2 first; one that
// turns that down is asked again with TLS 1.3, and remembered. (Both are safe; neither is ever used with anything weaker.) The site's certificate must be valid today, carry the site's name, and
// lead back to one of the authorities in include/trust_anchors.inc; otherwise the connection fails and says why.
#include "../include/trust_anchors.inc"
#include "tls13.hpp"
#include "ssh2.hpp"
void acct_random(uint8_t* o,unsigned n);
namespace tls{
br_ssl_client_context sc;br_x509_minimal_context xc;
unsigned char iobuf[BR_SSL_BUFSIZE_BIDI];
pbuf* in=nullptr;uint32_t in_at=0;                               // what arrived and is not decoded yet (one chain)
char host[256];uint32_t token=0;int last_error=0;uint64_t started=0;uint32_t handshake_ms=0;bool shaking=false;
struct Known{char host[256];br_ssl_session_parameters s;bool ok;};Known known[8]{};unsigned known_next=0;   // sites met before: the second connection is quicker
tls13::Client c13;bool newer=false;ip_addr_t site;                 // newer: this connection is TLS 1.3
char only13[8][256]={};unsigned only13_next=0;                    // sites that want TLS 1.3
int find13(){for(int i=0;i<8;++i)if(only13[i][0]&&jfs::same(only13[i],host))return i;return -1;}
const char* why(int e){
 switch(e){
  case tls13::E_SIGNATURE:return "THE SITE DID NOT PROVE THAT THE CERTIFICATE IS ITS OWN";
  case tls13::E_FINISHED:case tls13::E_RECORD:return "WHAT ARRIVED WAS DAMAGED OR CHANGED ON THE WAY";
  case tls13::E_OLD:case tls13::E_RETRY:return "THE SITE AND MOKI HAVE NO KIND OF SECURE CONNECTION IN COMMON";
  case BR_ERR_X509_EXPIRED:return "THE SITE'S CERTIFICATE IS OUT OF DATE (OR THIS COMPUTER'S CLOCK IS WRONG)";
  case BR_ERR_X509_BAD_SERVER_NAME:return "THE CERTIFICATE BELONGS TO ANOTHER SITE";
  case BR_ERR_X509_NOT_TRUSTED:return "THE CERTIFICATE IS NOT FROM AN AUTHORITY MOKI TRUSTS";
  case BR_ERR_X509_TIME_UNKNOWN:return "THIS COMPUTER'S CLOCK IS NOT SET";
  case BR_ERR_X509_BAD_SIGNATURE:return "THE CERTIFICATE HAS A BAD SIGNATURE";
  case BR_ERR_UNSUPPORTED_VERSION:case BR_ERR_BAD_VERSION:case BR_ERR_RECV_FATAL_ALERT+70:return "THE SITE AND MOKI HAVE NO KIND OF SECURE CONNECTION IN COMMON";
 }
 return e>=BR_ERR_X509_OK&&e<BR_ERR_X509_OK+64?"THE SITE'S CERTIFICATE COULD NOT BE CHECKED":"THE SECURE CONNECTION FAILED";
}
void drop_input(){if(in){pbuf_free(in);in=nullptr;}in_at=0;}
void end(){++token;drop_input();shaking=false;if(newer)c13.close();}
void open_to(const ip_addr_t& to);
void again(void* t){if(uint32_t(uintptr_t(t))==token&&!net::http.pcb&&!net::http.done&&!net::http.failed)open_to(site);}
// The site hung up before anything was agreed: ask again with the other kind, once. (Not at once: lwIP is in the middle of the old connection.)
bool tried_other=false;
bool try_other(int e){
 if(!shaking||tried_other)return false;
 if(newer?!(e==tls13::E_OLD||e==BR_ERR_RECV_FATAL_ALERT+70||e==BR_ERR_RECV_FATAL_ALERT+40):!(e==BR_ERR_RECV_FATAL_ALERT+70||e==BR_ERR_RECV_FATAL_ALERT+40||e==BR_ERR_RECV_FATAL_ALERT+47||e==BR_ERR_RECV_FATAL_ALERT+80||e==BR_ERR_IO||e==BR_ERR_BAD_VERSION||e==BR_ERR_UNSUPPORTED_VERSION))return false;
 if(newer){const int i=find13();if(i>=0)only13[i][0]=0;}         // it has gone back to the older kind
 newer=!newer;tried_other=true;shaking=false;drop_input();
 if(net::http.pcb){net::http_detach();tcp_abort(net::http.pcb);net::http.pcb=nullptr;net::http.aborted=true;}
 net::http.request_sent=0;sys_timeout(1,again,reinterpret_cast<void*>(uintptr_t(token)));return true;
}
void fail(int e){
 if(try_other(e))return;
 last_error=e;log("TLS: ");log(host);log(": ");log(why(e));log(" (");char d[12];int n=0;unsigned v=unsigned(e);do{d[n++]=char('0'+v%10);v/=10;}while(v);while(n){char c[2]={d[--n],0};log(c);}log(")\n");
 net::http.failed=true;net::http.error=ERR_ABRT;net::http_cancel();drop_input();
}
// How long the last secure pages took (NETTIME).
struct Took{char host[64];uint32_t shake,all,bytes;bool newer;};Took times[8]{};unsigned times_n=0;uint64_t asked_at=0;
void took(){Took& x=times[times_n++%8];jfs::copy(x.host,host,jfs::length(host)<63?jfs::length(host)+1:63);x.host[63]=0;x.shake=handshake_ms;x.all=uint32_t(timer_ticks-asked_at)*10;x.bytes=net::http.len;x.newer=newer;}
bool pumping=false;
void agreed(){                                                   // the connection is open
 shaking=false;handshake_ms=uint32_t(timer_ticks-started)*10;
 if(newer&&find13()<0){jfs::copy(only13[only13_next],host,jfs::length(host)+1);only13_next=(only13_next+1)%8;}
}
void pump13(){
 auto& h=net::http;auto& c=c13;bool more=true,finished=false,complete=false;
 const auto page=[&](const uint8_t* p,size_t n){
  if(complete)return;
  h.total+=n;const size_t fit=h.cap-h.len<n?h.cap-h.len:n;__builtin_memcpy(h.buf+h.len,p,fit);h.len+=uint32_t(fit);if(fit<n)h.truncated=true;
  if(!h.truncated&&net::reply_complete(h.buf,h.len))complete=true;};
 while(more&&h.pcb){
  more=false;
  if(c.step==tls13::Client::Open){
   if(shaking)agreed();
   if(h.request_sent<h.request_len){const size_t k=c.write((h.out?reinterpret_cast<const char*>(h.out):h.request)+h.request_sent,h.request_len-h.request_sent);if(k){h.request_sent+=uint32_t(k);more=true;}}
  }
  if(c.out_n){size_t n=tcp_sndbuf(h.pcb);if(n>c.out_n)n=c.out_n;if(n>0xffff)n=0xffff;
   if(n&&tcp_write(h.pcb,c.out,uint16_t(n),TCP_WRITE_FLAG_COPY)==ERR_OK){c.sent(n);more=true;}}
  if(complete){finished=true;break;}
  if(c.step==tls13::Client::Closed){if(c.error){tcp_output(h.pcb);fail(c.error);}else finished=true;break;}
  if(in){static uint8_t part[4096];uint32_t n=in->tot_len-in_at;if(n>sizeof part)n=sizeof part;
   pbuf_copy_partial(in,part,uint16_t(n),uint16_t(in_at));in_at+=n;if(in_at>=in->tot_len)drop_input();
   c.feed(part,n,page);more=true;}
 }
 if(finished&&h.pcb){c.close();if(c.out_n&&tcp_write(h.pcb,c.out,uint16_t(c.out_n),TCP_WRITE_FLAG_COPY)==ERR_OK)c.out_n=0;took();h.done=true;net::http_finish();drop_input();}
 else if(h.pcb)tcp_output(h.pcb);
}
// Moves everything that can move: records out and in, the request out, the page in.
void pump(){
 if(pumping||!net::http.pcb)return;
 if(newer){pumping=true;pump13();pumping=false;return;}
 pumping=true;auto& eng=sc.eng;auto& h=net::http;bool more=true,finished=false;
 while(more&&h.pcb){
  more=false;const unsigned st=br_ssl_engine_current_state(&eng);
  if(st==BR_SSL_CLOSED){const int e=br_ssl_engine_last_error(&eng);if(e)  {fail(e);}else finished=true;break;}
  size_t n;
  if(st&BR_SSL_SENDREC){
   unsigned char* p=br_ssl_engine_sendrec_buf(&eng,&n);const size_t room=tcp_sndbuf(h.pcb);if(n>room)n=room;if(n>0xffff)n=0xffff;
   if(n&&tcp_write(h.pcb,p,uint16_t(n),TCP_WRITE_FLAG_COPY)==ERR_OK){br_ssl_engine_sendrec_ack(&eng,n);more=true;}
  }
  if(st&BR_SSL_SENDAPP){
   if(shaking){agreed();
    Known* k=nullptr;for(auto& x:known)if(x.ok&&jfs::same(x.host,host))k=&x;if(!k){k=&known[known_next];known_next=(known_next+1)%8;}
    jfs::copy(k->host,host,jfs::length(host)+1);br_ssl_engine_get_session_parameters(&eng,&k->s);k->ok=true;}
   if(h.request_sent<h.request_len){
    unsigned char* p=br_ssl_engine_sendapp_buf(&eng,&n);const uint32_t left=h.request_len-h.request_sent;if(n>left)n=left;
    if(n){__builtin_memcpy(p,(h.out?reinterpret_cast<const char*>(h.out):h.request)+h.request_sent,n);br_ssl_engine_sendapp_ack(&eng,n);h.request_sent+=uint32_t(n);more=true;}
    if(h.request_sent==h.request_len)br_ssl_engine_flush(&eng,0);
   }
  }
  if(st&BR_SSL_RECVAPP){
   const unsigned char* p=br_ssl_engine_recvapp_buf(&eng,&n);h.total+=n;
   const size_t fit=h.cap-h.len<n?h.cap-h.len:n;__builtin_memcpy(h.buf+h.len,p,fit);h.len+=uint32_t(fit);if(fit<n)h.truncated=true;
   br_ssl_engine_recvapp_ack(&eng,n);more=true;
   if(!h.truncated&&net::reply_complete(h.buf,h.len)){finished=true;break;}
  }
  if((br_ssl_engine_current_state(&eng)&BR_SSL_RECVREC)&&in){
   unsigned char* p=br_ssl_engine_recvrec_buf(&eng,&n);const uint32_t left=in->tot_len-in_at;if(n>left)n=left;
   if(n){pbuf_copy_partial(in,p,uint16_t(n),uint16_t(in_at));br_ssl_engine_recvrec_ack(&eng,n);in_at+=uint32_t(n);more=true;}
   if(in_at>=in->tot_len)drop_input();
  }
 }
 pumping=false;
 if(finished&&h.pcb){took();h.done=true;net::http_finish();drop_input();}
 else if(h.pcb)tcp_output(h.pcb);
}
void received(tcp_pcb* pcb,pbuf* p){                             // p null: the other side closed
 if(!p){pump();auto& h=net::http;
  if(h.pcb){if(h.len){took();h.done=true;net::http_finish();}else fail(newer?int(tls13::E_CLOSED):shaking?BR_ERR_IO:0);drop_input();}return;}
 tcp_recved(pcb,p->tot_len);
 if(!in){in=p;in_at=0;}
 else{if(in_at){in=pbuf_free_header(in,uint16_t(in_at));in_at=0;}if(in)pbuf_cat(in,p);else in=p;}
 pump();
}
// Bytes nobody can guess: the pool MOKI stirs with every key and mouse move, and the processor's own generator when it has one. (SSH uses this too.)
struct Seed{uint8_t pool[32];uint64_t hw[8];uint64_t t[4];};
void fill(Seed& seed){
 acct_random(seed.pool,32);
 uint32_t a=1,b,c=0,d;asm volatile("cpuid":"+a"(a),"=b"(b),"+c"(c),"=d"(d));
 for(auto& x:seed.hw){x=0;if(c&(1u<<30))for(int k=0;k<10;++k){bool ok;asm volatile("rdrand %0":"=r"(x),"=@ccc"(ok));if(ok)break;}}
 seed.t[0]=perf::ticks();seed.t[1]=timer_ticks;seed.t[2]=uint64_t(clock_now());static uint64_t count=0;seed.t[3]=++count;
}
void connected(){
 const uint64_t now=clock_now();
 Seed seed;fill(seed);
 started=timer_ticks;shaking=true;last_error=0;
 if(newer){c13.start(host,TAs,TAs_NUM,now?uint32_t(now/86400+719528):0,uint32_t(now%86400),&seed,sizeof seed);tls13::wipe(&seed,sizeof seed);pump();return;}
 br_ssl_client_init_full(&sc,&xc,TAs,TAs_NUM);
 br_ssl_engine_set_versions(&sc.eng,BR_TLS12,BR_TLS12);
 if(now)br_x509_minimal_set_time(&xc,uint32_t(now/86400+719528),uint32_t(now%86400));
 br_ssl_engine_set_buffer(&sc.eng,iobuf,sizeof iobuf,1);
 br_ssl_engine_inject_entropy(&sc.eng,&seed,sizeof seed);
 int again=0;for(auto& x:known)if(x.ok&&jfs::same(x.host,host)){br_ssl_engine_set_session_parameters(&sc.eng,&x.s);again=1;}
 if(!br_ssl_client_reset(&sc,host,again)){fail(br_ssl_engine_last_error(&sc.eng));return;}
 pump();
}
void open_to(const ip_addr_t& to){site=to;if(!net::http_connect(to))net::http.failed=true;}
void found(const char*,const ip_addr_t* ip,void* arg){
 if(uint32_t(uintptr_t(arg))!=token)return;                      // an older question
 if(ip)open_to(*ip);else{net::http.failed=true;net::http.error=ERR_VAL;}
}
// Looks the name up and connects. The rest follows from the callbacks.
bool begin(const net::Url& u){
 end();unsigned n=0;while(u.host[n]&&n+1<sizeof host){host[n]=u.host[n];++n;}host[n]=0;newer=find13()>=0;tried_other=false;asked_at=timer_ticks;
 ip_addr_t to;const err_t e=dns_gethostbyname(host,&to,found,reinterpret_cast<void*>(uintptr_t(token)));
 if(e==ERR_OK){open_to(to);return true;}
 return e==ERR_INPROGRESS;
}
void start(){net::secure_ops={begin,connected,received,pump,end};}
}
