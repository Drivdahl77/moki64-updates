// The MOKI 64 network scanner (0.22.0): finds the devices on a home network and guesses
// what each one is. Used by the NETSCAN command and the My Network window.
//
// It works with nothing but ordinary traffic, so it also works through QEMU's built-in
// network (which passes pings and connections on to the home network, but not broadcasts):
//   1. ping every address (twice, for anything that missed the first time);
//   2. try about twenty well-known ports on every device found (printing, file sharing,
//      web pages, AirPlay, Chromecast, ...);
//   3. ask the name server for each device's name (reverse DNS: home routers usually
//      know the names devices gave them);
//   4. read the title of each device's web page (printers and routers name themselves there);
//   5. knock on a few common ports at the addresses that did not answer (phones and
//      computers with a firewall often ignore pings but still answer on a port), and do
//      steps 2 to 4 for anything found that way.
// The knocking comes last because, on a real home network, asking for hundreds of missing
// addresses fills the card's address table and would slow down talking to the real devices.
// Everything runs a step at a time from tick(), so the desktop keeps working while it scans.
#pragma once
#include <stdint.h>
#include "net.hpp"
#include "html.hpp"
#include "netscan_types.hpp"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"

#ifndef SCAN_TRACE
#define SCAN_TRACE(...) do{}while(0)
#endif
namespace scan {

struct Attempt{tcp_pcb* pcb;int host,port;uint32_t started;bool used;};

struct Scanner{
 static constexpr int max_hosts=254,parallel=64;
 Phase phase=P_IDLE;
 bool stopped=false;
 uint32_t net_base=0;int prefix=24;   // the network scanned (at most 254 addresses: the /24 around `self`)
 uint32_t self=0,first=0;int count=0; // self: the address of the computer MOKI runs on (or MOKI itself)
 uint32_t moki=0;                     // MOKI 64's own address
 Host hosts[max_hosts];
 // ping
 raw_pcb* icmp=nullptr;uint16_t ping_id=0x4e53;int ping_round=0,ping_next=0;uint32_t phase_at=0,last_send=0;
 // tcp
 Attempt slots[parallel];int work_host=0,work_port=0;
 // names
 udp_pcb* udp=nullptr;int name_next=0;uint32_t names_until=0;
 // titles
 int title_host=-1;uint8_t* buf=nullptr;uint32_t cap=0;uint32_t title_started=0;int title_hops=0;
 // finding the network when nobody said which
 int find_next=0;
 char status[120]{};
 int found()const{int n=0;for(int i=0;i<count;++i)if(hosts[i].alive)++n;return n;}

 int index_of(uint32_t ip)const{return ip>=first&&ip<first+uint32_t(count)?int(ip-first):-1;}
 // ---- start and stop ----
 // lan: "a.b.c.d/n" (the computer's own address on the network), or "" to find it.
 // moki_ip: MOKI's address (host order). buffer: room for web pages (64 KiB or more).
 bool start(const char* lan,uint32_t moki_ip,uint8_t* buffer,uint32_t buffer_cap){
  stop();
  moki=moki_ip;buf=buffer;cap=buffer_cap;stopped=false;started_at=sys_now();took=0;
  for(auto& s:slots)s={};
  if(!icmp){icmp=raw_new(IP_PROTO_ICMP);if(!icmp)return false;raw_recv(icmp,on_icmp,this);raw_bind(icmp,IP_ADDR_ANY);}
  if(!udp){udp=udp_new();if(!udp)return false;udp_recv(udp,on_dns,this);udp_bind(udp,IP_ADDR_ANY,0);}
  if(lan&&lan[0]){
   uint32_t ip;int p;if(!parse_net(lan,ip,p))return false;
   self=ip;set_network(ip,p);knocked=false;begin(P_PING);
  }else{self=0;find_next=0;found_router=0;knocked=false;begin(P_FIND);}
  return true;
 }
 void set_network(uint32_t ip,int p){
  prefix=p<24?24:p;                                  // big networks: the 256 addresses around ours
  const uint32_t mask=prefix>=32?0xffffffffu:~((1u<<(32-prefix))-1);
  net_base=ip&mask;
  const uint32_t size=1u<<(32-prefix);
  first=net_base+1;count=int(size>2?size-2:1);if(count>max_hosts)count=max_hosts;
  for(int i=0;i<count;++i){hosts[i]=Host{};hosts[i].ip=first+uint32_t(i);}
 }
 bool knocked=false;
 void begin(Phase p){phase=p;phase_at=sys_now();ping_round=0;ping_next=0;work_host=0;work_port=0;name_next=0;title_host=-1;title_cursor=0;}
 uint32_t started_at=0,took=0;
 void stop(){
  for(auto& s:slots)if(s.used&&s.pcb){tcp_arg(s.pcb,nullptr);tcp_err(s.pcb,nullptr);tcp_abort(s.pcb);s={};}
  if(title_host>=0){net::http_cancel();title_host=-1;}
  if(phase!=P_IDLE&&phase!=P_DONE){
   stopped=true;phase=P_DONE;took=sys_now()-started_at;
   for(int i=0;i<count;++i)if(hosts[i].alive)classify(hosts[i]);    // what was found so far
  }
 }
 bool running()const{return phase!=P_IDLE&&phase!=P_DONE;}
 // 0..100
 int progress()const{
  switch(phase){
   case P_FIND:return 1;
   case P_PING:return 2+(ping_round*count+ping_next)*18/(count>0?2*count:1);
   case P_PROBE:return (knocked?90:20)+work_host*(knocked?5:20)/(count?count:1);
   case P_NAMES:return (knocked?95:40)+name_next*(knocked?2:5)/(count?count:1);
   case P_TITLES:return (knocked?97:45)+title_cursor*(knocked?2:10)/(count?count:1);
   case P_KNOCK:return 55+work_host*35/(count?count:1);
   case P_DONE:return 100;
   default:return 0;
  }
 }

 // ---- ping ----
 static u8_t on_icmp(void* arg,raw_pcb*,pbuf* p,const ip_addr_t* from){
  Scanner& s=*static_cast<Scanner*>(arg);
  if(p->tot_len<sizeof(ip_hdr)+sizeof(icmp_echo_hdr))return 0;
  ip_hdr ih;pbuf_copy_partial(p,&ih,sizeof ih,0);
  const uint16_t hl=uint16_t(IPH_HL_BYTES(&ih));
  icmp_echo_hdr eh;if(pbuf_copy_partial(p,&eh,sizeof eh,hl)!=sizeof eh)return 0;
  if(eh.type!=ICMP_ER||eh.id!=lwip_htons(s.ping_id))return 0;
  const uint32_t ip=lwip_ntohl(ip_2_ip4(from)->addr);
  if(s.phase==P_FIND){if(!s.found_router)s.found_router=ip;}
  else{const int i=s.index_of(ip);if(i>=0){Host& h=s.hosts[i];h.pinged=h.alive=true;}}
  pbuf_free(p);return 1;
 }
 bool ping(uint32_t ip,uint16_t seq){
  pbuf* p=pbuf_alloc(PBUF_IP,uint16_t(sizeof(icmp_echo_hdr)+16),PBUF_RAM);if(!p)return false;
  icmp_echo_hdr* h=static_cast<icmp_echo_hdr*>(p->payload);
  h->type=ICMP_ECHO;h->code=0;h->chksum=0;h->id=lwip_htons(ping_id);h->seqno=lwip_htons(seq);
  uint8_t* d=reinterpret_cast<uint8_t*>(h+1);for(int i=0;i<16;++i)d[i]=uint8_t('M'+i);
  h->chksum=inet_chksum(h,uint16_t(sizeof(icmp_echo_hdr)+16));
  ip_addr_t to;IP_ADDR4(&to,(ip>>24)&255,(ip>>16)&255,(ip>>8)&255,ip&255);
  const err_t e=raw_sendto(icmp,p,&to);pbuf_free(p);return e==ERR_OK;
 }

 // ---- tcp knocks ----
 static err_t on_connected(void* arg,tcp_pcb* pcb,err_t){
  Attempt* a=static_cast<Attempt*>(arg);
  SCAN_TRACE("connected arg=%p used=%d match=%d\n",arg,a?a->used:-1,a?a->pcb==pcb:-1);
  if(a&&a->used&&a->pcb==pcb){owner->hosts[a->host].open|=1u<<a->port;owner->hosts[a->host].alive=true;a->used=false;a->pcb=nullptr;}
  tcp_arg(pcb,nullptr);tcp_err(pcb,nullptr);
  tcp_abort(pcb);return ERR_ABRT;
 }
 static void on_tcp_error(void* arg,err_t e){
  Attempt* a=static_cast<Attempt*>(arg);
  SCAN_TRACE("tcp error %d host %d port %d\n",int(e),a?a->host:-1,a?a->port:-1);
  if(!a||!a->used)return;
  if(e==ERR_RST)owner->hosts[a->host].alive=true;   // "closed": but something is there
  a->used=false;a->pcb=nullptr;                       // lwIP has freed the pcb
 }
 static inline Scanner* owner=nullptr;
 bool knock(Attempt& a,int host,int port){
  tcp_pcb* pcb=tcp_new_ip_type(IPADDR_TYPE_V4);if(!pcb)return false;
  a={pcb,host,port,sys_now(),true};
  tcp_arg(pcb,&a);tcp_err(pcb,on_tcp_error);
  const uint32_t ip=hosts[host].ip;ip_addr_t to;IP_ADDR4(&to,(ip>>24)&255,(ip>>16)&255,(ip>>8)&255,ip&255);
  if(tcp_connect(pcb,&to,ports[port].port,on_connected)!=ERR_OK){tcp_arg(pcb,nullptr);tcp_err(pcb,nullptr);tcp_abort(pcb);a={};return false;}
  return true;
 }
 int busy()const{int n=0;for(const auto& s:slots)if(s.used)++n;return n;}
 void expire(uint32_t limit){
  const uint32_t now=sys_now();
  for(auto& s:slots)if(s.used&&now-s.started>limit){SCAN_TRACE("expire host %d port %d\n",s.host,s.port);tcp_pcb* p=s.pcb;s={};if(p){tcp_arg(p,nullptr);tcp_err(p,nullptr);tcp_abort(p);}}
 }
 // Fills free slots with the next (host,port) pairs; `want` decides which hosts and ports.
 template<class Want> bool feed(int nports,const int* plist,Want want){
  for(auto& s:slots){
   if(s.used)continue;
   while(work_host<count&&(!want(work_host)||work_port>=nports)){++work_host;work_port=0;}
   if(work_host>=count)break;
   // at most 8 at once to one device, so its answers do not arrive in one big burst
   {int same=0;for(const auto& o:slots)if(o.used&&o.host==work_host)++same;if(same>=8)break;}
   const int port=plist?plist[work_port]:work_port;
   ++work_port;
   if(hosts[work_host].ip==moki)continue;
   knock(s,work_host,port);
  }
  return work_host>=count&&!busy();
 }

 // ---- reverse DNS ----
 static void on_dns(void* arg,udp_pcb*,pbuf* p,const ip_addr_t*,u16_t){
  Scanner& s=*static_cast<Scanner*>(arg);
  uint8_t m[512];const uint16_t n=p->tot_len>sizeof m?uint16_t(sizeof m):p->tot_len;pbuf_copy_partial(p,m,n,0);pbuf_free(p);
  if(n<12)return;
  const int id=(m[0]<<8|m[1])-1;
  if(id<0||id>=s.count||(m[3]&15)||!(m[2]&0x80))return;     // not an answer, or an error
  const int qd=m[4]<<8|m[5],an=m[6]<<8|m[7];
  uint32_t at=12;
  for(int q=0;q<qd;++q){if(!skip_name(m,n,at)||at+4>n)return;at+=4;}
  for(int a=0;a<an;++a){
   if(!skip_name(m,n,at)||at+10>n)return;
   const int type=m[at]<<8|m[at+1];const uint32_t len=uint32_t(m[at+8]<<8|m[at+9]);at+=10;
   if(at+len>n)return;
   if(type==12){char name[96];uint32_t k=at;if(read_name(m,n,k,name,sizeof name)){copy_name(s.hosts[id].name,name);return;}}
   at+=len;
  }
 }
 static bool skip_name(const uint8_t* m,uint32_t n,uint32_t& at){
  while(at<n){const uint8_t l=m[at];if(!l){++at;return true;}if((l&0xc0)==0xc0){at+=2;return at<=n;}at+=1+l;}
  return false;
 }
 static bool read_name(const uint8_t* m,uint32_t n,uint32_t at,char* out,uint32_t cap){
  uint32_t o=0;int jumps=0;
  while(at<n){
   const uint8_t l=m[at];
   if(!l){if(o&&out[o-1]=='.')--o;out[o]=0;return o>0;}
   if((l&0xc0)==0xc0){if(at+1>=n||++jumps>10)return false;at=uint32_t((l&0x3f)<<8|m[at+1]);continue;}
   if(at+1+l>n)return false;
   for(uint32_t i=0;i<l&&o+2<cap;++i){const char c=char(m[at+1+i]);out[o++]=c>=32&&c<127?c:'?';}
   if(o+1<cap)out[o++]='.';
   at+=1+l;
  }
  return false;
 }
 // "printer.lan" -> "printer"; names that are only the address are dropped
 static void copy_name(char* to,const char* from){
  uint32_t n=0;while(from[n]&&n<95)++n;
  static const char* tails[]={".lan",".local",".home",".localdomain",".home.arpa",".attlocal.net",".router"};
  for(const char* t:tails){uint32_t l=0;while(t[l])++l;if(n>l){uint32_t k=0;while(k<l&&(from[n-l+k]|32)==t[k])++k;if(k==l){n-=l;break;}}}
  bool digits=true;for(uint32_t i=0;i<n;++i)if(!((from[i]>='0'&&from[i]<='9')||from[i]=='.'||from[i]=='-'))digits=false;
  if(digits){to[0]=0;return;}
  for(uint32_t i=0;i<n;++i)to[i]=from[i];to[n]=0;
 }
 bool ask_name(int i){
  const ip_addr_t* server=dns_getserver(0);if(!server||ip_addr_isany(server))return false;
  uint8_t q[64];uint32_t o=0;const uint16_t id=uint16_t(i+1);
  q[o++]=uint8_t(id>>8);q[o++]=uint8_t(id);q[o++]=1;q[o++]=0;q[o++]=0;q[o++]=1;q[o++]=0;q[o++]=0;q[o++]=0;q[o++]=0;q[o++]=0;q[o++]=0;
  const uint32_t ip=hosts[i].ip;
  for(int k=0;k<4;++k){uint32_t v=(ip>>(8*k))&255;char t[4];int n=0;do{t[n++]=char('0'+v%10);v/=10;}while(v);q[o++]=uint8_t(n);while(n)q[o++]=uint8_t(t[--n]);}
  const char* tail[]={"in-addr","arpa"};for(const char* t:tail){uint8_t l=0;while(t[l])++l;q[o++]=l;for(uint8_t k=0;k<l;++k)q[o++]=uint8_t(t[k]);}
  q[o++]=0;q[o++]=0;q[o++]=12;q[o++]=0;q[o++]=1;
  pbuf* p=pbuf_alloc(PBUF_TRANSPORT,uint16_t(o),PBUF_RAM);if(!p)return false;
  pbuf_take(p,q,uint16_t(o));const err_t e=udp_sendto(udp,p,server,53);pbuf_free(p);return e==ERR_OK;
 }

 // ---- web page titles ----
 static void title_of(const uint8_t* d,uint32_t n,char* out,uint32_t cap){
  out[0]=0;
  const char* s=reinterpret_cast<const char*>(d);
  for(uint32_t i=0;i+7<n;++i){
   if(s[i]!='<'||(s[i+1]|32)!='t'||(s[i+2]|32)!='i'||(s[i+3]|32)!='t'||(s[i+4]|32)!='l'||(s[i+5]|32)!='e')continue;
   uint32_t j=i+6;while(j<n&&s[j]!='>')++j;
   uint32_t o=0;bool sp=false;
   for(++j;j<n&&s[j]!='<'&&o+2<cap;++j){
    char c=s[j];
    if(c=='&'){uint32_t cp,took;if(html::Doc::decode_entity(s+j,n-j,cp,took)){char one[2];const char* a=html::ascii_for(cp,one);if(sp&&o){out[o++]=' ';}sp=false;while(*a&&o+2<cap)out[o++]=*a++;j+=took-1;continue;}}
    if(c==' '||c=='\t'||c=='\r'||c=='\n'){if(o)sp=true;continue;}
    if(uint8_t(c)<32||uint8_t(c)>126)c='?';
    if(sp){out[o++]=' ';sp=false;}
    out[o++]=c;
   }
   out[o]=0;return;
  }
 }
 bool start_title(int i,const char* path="/"){
  const uint32_t ip=hosts[i].ip;ip_addr_t to;IP_ADDR4(&to,(ip>>24)&255,(ip>>16)&255,(ip>>8)&255,ip&255);
  net::Url u;ip_text(ip,u.host);u.port=(hosts[i].open&(1u<<0))?80:8080;u.https=false;
  uint32_t k=0;while(path[k]&&k+1<sizeof u.path){u.path[k]=path[k];++k;}u.path[k]=0;
  title_host=i;title_started=sys_now();
  return net::http_start(to,u,buf,cap);
 }

 // ---- what is it? ----
 void classify(Host& h){
  auto has=[&](uint16_t p){const int i=port_index(p);return i>=0&&(h.open&(1u<<i));};
  char words[300];uint32_t n=0;
  const char* parts[3]={h.name,h.title,h.server};
  for(const char* s:parts){for(;*s&&n+2<sizeof words;++s)words[n++]=char(*s|32);words[n++]=' ';}
  words[n]=0;
  auto says=[&](const char* w){for(uint32_t i=0;words[i];++i){uint32_t k=0;while(w[k]&&words[i+k]==w[k])++k;if(!w[k])return true;}return false;};
  if(h.ip==self&&self){h.kind=K_THIS;return;}
  if(has(9100)||has(631)||has(515)||says("printer")||says("laserjet")||says("officejet")||says("deskjet")||says("envy")||says("epson")||says("brother")||says("canon")||says("ipp"))h.kind=K_PRINTER;
  else if(has(53)||says("router")||says("gateway")||says("netgear")||says("linksys")||says("tp-link")||says("asus")||says("eero")||says("orbi")||says("modem"))h.kind=K_ROUTER;
  else if(has(62078)||says("iphone")||says("ipad"))h.kind=K_PHONE;
  else if(has(8009)||has(8008)||says("chromecast")||says("roku")||says("tv")||says("fire"))h.kind=K_TV;
  else if(has(5001)||says("synology")||says("qnap")||says("nas"))h.kind=K_NAS;
  else if(has(554)||says("camera")||says("cam"))h.kind=K_CAMERA;
  else if(has(548)||says("macbook")||says("imac")||says("mac"))h.kind=K_MAC;
  else if(has(445)||has(139)||has(3389)||says("desktop-")||says("laptop-")||says("windows"))h.kind=K_WINDOWS;
  else if(has(7000))h.kind=K_TV;
  else if(has(22)||has(5900))h.kind=K_COMPUTER;
  else if(has(1883)||says("hue")||says("nest")||says("echo")||says("alexa")||says("ring"))h.kind=K_SMART;
  else if(has(80)||has(443)||has(8080)||has(9000))h.kind=K_WEB;
  else h.kind=K_DEVICE;
  // the router is usually .1 (or .254) and answers on the web too
  if(h.kind==K_WEB&&((h.ip&255)==1||(h.ip&255)==254))h.kind=K_ROUTER;
 }
 // The best short description of what a device is called.
 static const char* label(const Host& h){return host_label(h);}

 // ---- the work ----
 // Call often. http_free: whether the shared web client may be used (not if the Browser is loading).
 void tick(bool http_free=true){
  owner=this;
  if(!running())return;
  const uint32_t now=sys_now();
  switch(int(phase)){
   case P_FIND:{
    // nobody said which network: try where home routers usually are
    static const uint8_t g[][3]={{192,168,1},{192,168,0},{192,168,86},{192,168,68},{192,168,50},{192,168,2},{192,168,100},{10,0,0},{10,0,1},{10,1,1},{172,16,0},{192,168,10},{192,168,88},{192,168,178}};
    constexpr int ng=sizeof g/sizeof g[0];
    if(find_next<ng&&now-last_send>=20){
     const uint32_t ip=uint32_t(g[find_next][0])<<24|uint32_t(g[find_next][1])<<16|uint32_t(g[find_next][2])<<8|1;
     set_network(ip,24);ping(ip,uint16_t(find_next));++find_next;last_send=now;
    }
    // any answer from a router address?
    for(int k=0;k<find_next;++k){
     const uint32_t ip=uint32_t(g[k][0])<<24|uint32_t(g[k][1])<<16|uint32_t(g[k][2])<<8|1;
     if(found_router==ip){self=0;set_network(ip,24);begin(P_PING);return;}
    }
    if(now-phase_at>4000){copy(status,"Could not find your home network. Give its address, for example 192.168.1.0/24.");phase=P_DONE;stopped=true;}
    return;}
   case P_PING:
    if(ping_next<count&&now-last_send>=1){
     for(int k=0;k<8&&ping_next<count;++k,++ping_next){
      Host& h=hosts[ping_next];if(h.pinged||h.ip==moki)continue;
      ping(h.ip,uint16_t(ping_next));
     }
     last_send=now;phase_at=ping_next>=count?now:phase_at;
    }
    if(ping_next>=count&&now-phase_at>=1500){
     if(ping_round==0){ping_round=1;ping_next=0;phase_at=now;}
     else{begin(P_PROBE);}
    }
    return;
   case P_KNOCK:
    expire(1200);
    if(feed(knock_count,knock_ports,[&](int i){return !hosts[i].alive;})){knocked=true;begin(P_PROBE);}
    return;
   case P_PROBE:
    expire(1500);
    if(feed(port_count,nullptr,[&](int i){return hosts[i].alive&&!hosts[i].probed;})){
     for(int i=0;i<count;++i)if(hosts[i].alive)hosts[i].probed=true;
     begin(P_NAMES);
    }
    return;
   case P_NAMES:
    if(name_next<count){
     bool any=false;
     for(int k=0;k<16&&name_next<count;++k,++name_next){Host& h=hosts[name_next];if(h.alive&&!h.named){h.named=true;ask_name(name_next);any=true;}}
     if(any)names_until=now+2000;
     return;
    }
    if(now>=names_until)begin(P_TITLES);
    return;
   case P_TITLES:
    if(title_host>=0){
     if(net::http.done||net::http.failed||now-title_started>5000){
      Host& h=hosts[title_host];
      if(net::http.done||(net::http.len>0)){
       net::Reply r;
       if(net::parse_reply(buf,net::http.len,r,false)){
        copy(h.server,r.server);
        if((r.status==301||r.status==302||r.status==303||r.status==307)&&r.location[0]=='/'&&title_hops==0){title_hops=1;net::http_cancel();start_title(title_host,r.location);return;}
        title_of(buf+r.body,net::http.len-r.body,h.title,sizeof h.title);
       }
      }
      net::http_cancel();
      title_host_next();
     }
     return;
    }
    if(http_free)title_host_next();
    return;
   default:return;
  }
 }
 uint32_t found_router=0;
 int title_cursor=0;
 void title_host_next(){
  title_host=-1;title_hops=0;
  while(title_cursor<count){
   const int i=title_cursor++;
   Host& h=hosts[i];
   if(!h.alive||h.titled||!(h.open&((1u<<0)|(1u<<2)))||h.ip==moki)continue;
   h.titled=true;
   if(start_title(i))return;
  }
  if(!knocked){begin(P_KNOCK);return;}
  finish();
 }
 void finish(){
  for(int i=0;i<count;++i)if(hosts[i].alive)classify(hosts[i]);
  phase=P_DONE;took=sys_now()-started_at;
  char n[12];uint32_t v=uint32_t(found()),k=0;char t[12];do{t[k++]=char('0'+v%10);v/=10;}while(v);uint32_t j=0;while(k)n[j++]=t[--k];n[j]=0;
  copy(status,"Found ");append(status,n);append(status,found()==1?" device.":" devices.");
 }
 static void copy(char* d,const char* s){uint32_t i=0;while(s[i]&&i<119){d[i]=s[i];++i;}d[i]=0;}
 static void append(char* d,const char* s){uint32_t n=0;while(d[n])++n;copy(d+n,s);}
};

} // namespace scan
#pragma GCC diagnostic pop
