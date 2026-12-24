// Host tests for MOKI 64 networking (0.20.0): the e1000 driver against a simulated card, the
// URL and HTTP reply parsers, and - with a TAP interface - the whole stack (driver + lwIP +
// include/net.hpp) talking to the Linux network stack: DHCP, ping both ways, DNS, and HTTP
// downloads with and without lost frames.
//
//   build/net-host            driver and parser tests only
//   build/net-host TAPNAME    also the network tests (scripts/net_tap_test.py sets them up)
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <deque>
#include <map>
#include <functional>

static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
#include "net_sim.hpp"
#include "print.hpp"

// ---- 1. the driver against the simulated card -------------------------------------------------------
static void driver_tests(){
 { SimCard card;e1000::Nic<SimCard> nic;
   CHECK(nic.init(card)&&nic.ready&&!nic.error);
   CHECK(memcmp(nic.mac,card.mac,6)==0);
   CHECK(card.reg[e1000::RCTL]&e1000::RCTL_EN&&card.reg[e1000::TCTL]&e1000::TCTL_EN);
   CHECK(card.reg[e1000::RDT]==e1000::ring-1&&card.reg[e1000::RDLEN]==e1000::ring*16&&card.reg[e1000::TDLEN]==e1000::ring*16);
   CHECK(card.reg[e1000::CTRL]&e1000::CTRL_SLU);
   CHECK(nic.link_up());card.link=false;CHECK(!nic.link_up());card.link=true;
   // send: frames go out unchanged, many times round the ring
   std::vector<std::vector<uint8_t>> sent;card.wire=[&](const uint8_t* f,uint32_t n){sent.emplace_back(f,f+n);};
   for(int k=0;k<200;++k){uint8_t f[1514];const uint32_t n=uint32_t(14+k*7%1500);for(uint32_t i=0;i<n;++i)f[i]=uint8_t(i*31+k);CHECK(nic.send(f,n));
    CHECK(sent.size()==size_t(k+1)&&sent.back().size()==n&&memcmp(sent.back().data(),f,n)==0);}
   CHECK(nic.tx_packets==200);
   uint8_t big[1600]={};CHECK(!nic.send(big,1515));CHECK(!nic.send(big,0));CHECK(nic.tx_dropped==2);
   // a card that stops sending: the ring fills, sends are refused, then it drains and all is well
   card.hold_tx=true;int accepted=0;for(int k=0;k<int(e1000::ring)+8;++k)if(nic.send(big,60))++accepted;
   CHECK(accepted==int(e1000::ring)-1);                      // one slot always stays empty
   card.hold_tx=false;card.transmit();sent.clear();CHECK(nic.send(big,60)&&sent.size()==1);
   // receive: in order, many times round the ring
   std::vector<std::vector<uint8_t>> got;auto take=[&](const uint8_t* d,uint32_t n){got.emplace_back(d,d+n);};
   CHECK(!nic.receive(take));
   for(int k=0;k<300;++k){uint8_t f[1514];const uint32_t n=uint32_t(60+k*13%1450);for(uint32_t i=0;i<n;++i)f[i]=uint8_t(i^k);
    CHECK(card.deliver(f,n));CHECK(nic.receive(take));CHECK(got.size()==size_t(k+1)&&got.back().size()==n&&memcmp(got.back().data(),f,n)==0);}
   CHECK(!nic.receive(take));
   // the ring full: ring-1 frames fit (one slot always stays empty); the next ones are lost by the card
   got.clear();int fit=0;uint8_t f[100]={1,2,3};for(int k=0;k<int(e1000::ring)+9;++k)if(card.deliver(f,100))++fit;
   CHECK(fit==int(e1000::ring)-1&&card.rx_missed==10);
   while(nic.receive(take)){}CHECK(got.size()==size_t(fit));
   CHECK(card.deliver(f,100)&&nic.receive(take));
   // a frame with errors is dropped, the next one still arrives
   const uint64_t errors=nic.rx_errors;got.clear();
   CHECK(card.deliver(f,100,1));CHECK(card.deliver(f,90));CHECK(nic.receive(take)&&got.empty()&&nic.rx_errors==errors+1);
   CHECK(nic.receive(take)&&got.size()==1&&got[0].size()==90);
 }
 { // no address in the receive registers: it comes from the EEPROM
   SimCard card;card.mac_in_ra=false;card.mac[5]=0x99;e1000::Nic<SimCard> nic;
   CHECK(nic.init(card)&&nic.mac[5]==0x99&&nic.mac[0]==0x52);
   CHECK(card.reg[e1000::RAH0]&e1000::RAH_AV);
 }
 { SimCard card;card.mac_in_ra=false;card.eeprom_ok=false;e1000::Nic<SimCard> nic;
   CHECK(!nic.init(card)&&nic.error&&!nic.ready);uint8_t f[60]={};CHECK(!nic.send(f,60));
 }
 CHECK(e1000::supported(0x8086,0x100e)&&e1000::supported(0x8086,0x100f)&&!e1000::supported(0x8086,0x10d3)&&!e1000::supported(0x10ec,0x8139));
}

// ---- 2. URLs and HTTP replies -------------------------------------------------------------------------
static void parser_tests(){
 net::Url u;
 CHECK(net::parse_url("http://Example.COM/a/b?c=1#frag",u)&&std::string(u.host)=="example.com"&&u.port==80&&std::string(u.path)=="/a/b?c=1"&&!u.https);
 CHECK(net::parse_url("example.com",u)&&std::string(u.host)=="example.com"&&std::string(u.path)=="/");
 CHECK(net::parse_url("HTTP://10.0.2.2:8080",u)&&std::string(u.host)=="10.0.2.2"&&u.port==8080&&std::string(u.path)=="/");
 CHECK(net::parse_url("https://secure.example/x",u)&&u.https&&u.port==443);
 CHECK(net::parse_url("http://h?q",u)&&std::string(u.path)=="/?q");
 CHECK(!net::parse_url("ftp://example.com/",u));
 CHECK(!net::parse_url("http://",u));
 CHECK(!net::parse_url("http://host:0/",u)&&!net::parse_url("http://host:65536/",u)&&!net::parse_url("http://host:/",u));
 CHECK(!net::parse_url("http://bad host/",u)&&!net::parse_url("http://ho$t/",u));
 CHECK(!net::parse_url("http://h/with space",u));
 { std::string long_host(300,'a');CHECK(!net::parse_url(("http://"+long_host).c_str(),u));}
 auto reply=[](std::string s,net::Reply& r){static std::vector<uint8_t> b;b.assign(s.begin(),s.end());const bool ok=net::parse_reply(b.data(),uint32_t(b.size()),r);
  return ok?std::string(reinterpret_cast<char*>(b.data())+r.body,r.body_len):std::string("<bad>");};
 net::Reply r;
 CHECK(reply("HTTP/1.0 200 OK\r\nContent-Type: text/plain\r\n\r\nhello",r)=="hello"&&r.status==200&&std::string(r.type)=="text/plain");
 CHECK(reply("HTTP/1.0 200 OK\r\ncontent-type:Text/HTML; charset=UTF-8\r\n\r\nx",r)=="x"&&std::string(r.type)=="text/html");
 CHECK(reply("HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nhello",r)=="hel");
 CHECK(reply("HTTP/1.1 404 Not Found\nX: y\n\nmissing",r)=="missing"&&r.status==404);              // bare newlines
 CHECK(reply("HTTP/1.1 301 Moved\r\nLOCATION:   http://example.com/new\r\n\r\n",r)==""&&r.status==301&&std::string(r.location)=="http://example.com/new");
 CHECK(reply("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n7;ext=1\r\n, world\r\n0\r\n\r\n",r)=="hello, world"&&r.chunked);
 CHECK(reply("HTTP/1.1 200 OK\r\nTransfer-Encoding: Chunked\r\n\r\na\r\n0123456789\r\n3\r\nab",r)=="0123456789ab");      // cut short
 CHECK(reply("HTTP/1.1 200 OK\r\n\r\n",r)==""&&r.body_len==0);
 CHECK(reply("HTTP/1.1 200 OK\r\nX: y\r\n",r)=="<bad>");               // headers never end
 CHECK(reply("SSH-2.0-OpenSSH\r\n\r\n",r)=="<bad>");
 CHECK(reply("HTTP/1.1 2x0 OK\r\n\r\n",r)=="<bad>");
 CHECK(reply("HTTP/1.1",r)=="<bad>");
 char m[20];const uint8_t mac[6]={0x52,0x54,0,0x12,0xab,0xff};net::mac_text(mac,m);CHECK(std::string(m)=="52-54-00-12-AB-FF");
 // random bytes never crash the reply parser
 srand(7);for(int k=0;k<20000;++k){std::string s="HTTP/1.1 200 OK\r\n";const int n=rand()%200;for(int i=0;i<n;++i)s+=char("\r\n:0123456789abcdefTransfer-Encoding: chunked;Content-Length: "[rand()%62]);
  net::Reply rr;std::vector<uint8_t> b(s.begin(),s.end());if(net::parse_reply(b.data(),uint32_t(b.size()),rr))CHECK(rr.body+rr.body_len<=b.size());}
}

// ---- 3. the whole stack over a TAP interface -----------------------------------------------------------
static std::string fetch(const char* address,int& status,bool& failed,uint32_t timeout_ms=60000){
 static std::vector<uint8_t> buf(8u<<20);
 net::Url u;CHECK(net::parse_url(address,u));
 ip_addr_t to;CHECK(net::lookup_start(u.host));CHECK(net::wait([]{return net::lookup_state.done;},5000,idle)==net::W_DONE);CHECK(net::lookup_state.found);to=net::lookup_state.addr;
 CHECK(net::http_start(to,u,buf.data(),uint32_t(buf.size())));
 const int w=net::wait([]{return net::http.done||net::http.failed;},timeout_ms,idle);
 CHECK(w==net::W_DONE);
 failed=net::http.failed;status=0;
 if(failed)return "";
 net::Reply r;CHECK(net::parse_reply(buf.data(),net::http.len,r));status=r.status;
 return std::string(reinterpret_cast<char*>(buf.data())+r.body,r.body_len);
}
static std::string big_file(){std::string s(3u<<20,'\0');uint32_t x=12345;for(auto& c:s){x=x*1103515245u+12345u;c=char(x>>16);}return s;}
static void tap_tests(const char* name){
 tap_start(name);SimCard& card=*card_ptr;
 CHECK(net::link_up()&&!net::has_address());
 // DHCP
 CHECK(net::wait([]{return net::has_address();},15000,idle)==net::W_DONE);
 char t[16];
 net::ip_text(*netif_ip4_addr(&net::nif),t);printf("  DHCP: address %s",t);CHECK(std::string(t)=="10.0.2.15");
 net::ip_text(*netif_ip4_gw(&net::nif),t);printf(", gateway %s",t);CHECK(std::string(t)=="10.0.2.2");
 net::ip_text(*netif_ip4_netmask(&net::nif),t);CHECK(std::string(t)=="255.255.255.0");
 CHECK(net::from_dhcp()&&net::dns_count()==1);net::ip_text(*ip_2_ip4(dns_getserver(0)),t);printf(", DNS %s\n",t);CHECK(std::string(t)=="10.0.2.2");
 // ping the Linux side
 ip_addr_t gw;CHECK(net::parse_ip("10.0.2.2",gw));
 for(int k=0;k<5;++k){CHECK(net::ping_send(gw));CHECK(net::wait([]{return net::ping_state.got;},3000,idle)==net::W_DONE);CHECK(net::ping_state.bytes==32&&net::ping_state.ttl>0);}
 printf("  PING 10.0.2.2: 5 of 5 replies, last %u ms\n",unsigned(net::ping_state.rtt));
 ip_addr_t nobody;CHECK(net::parse_ip("10.0.2.77",nobody));
 CHECK(net::ping_send(nobody));CHECK(net::wait([]{return net::ping_state.got;},1500,idle)==net::W_TIMEOUT);
 // names
 CHECK(net::lookup_start("moki.test"));CHECK(net::wait([]{return net::lookup_state.done;},5000,idle)==net::W_DONE);
 CHECK(net::lookup_state.found);net::ip_text(*ip_2_ip4(&net::lookup_state.addr),t);CHECK(std::string(t)=="10.0.2.2");
 CHECK(net::lookup_start("www.moki.test"));CHECK(net::wait([]{return net::lookup_state.done;},5000,idle)==net::W_DONE);
 CHECK(net::lookup_state.found);net::ip_text(*ip_2_ip4(&net::lookup_state.addr),t);CHECK(std::string(t)=="10.0.2.2");
 CHECK(net::lookup_start("nowhere.test"));CHECK(net::wait([]{return net::lookup_state.done;},5000,idle)==net::W_DONE);CHECK(!net::lookup_state.found);
 CHECK(net::lookup_start("10.0.2.9")&&net::lookup_state.done&&net::lookup_state.found);
 // a lookup abandoned half way does not disturb the next one
 CHECK(net::lookup_start("slow.moki.test"));net::lookup_abandon();
 CHECK(net::lookup_start("moki.test"));CHECK(net::wait([]{return net::lookup_state.done;},5000,idle)==net::W_DONE&&net::lookup_state.found);
 printf("  DNS: moki.test and www.moki.test found, nowhere.test not found\n");
 // HTTP
 int status;bool failed;
 CHECK(fetch("http://moki.test:8080/hello.txt",status,failed)=="Hello from Linux to MOKI 64!\n"&&status==200&&!failed);
 fetch("http://moki.test:8080/missing",status,failed);CHECK(status==404&&!failed);
 { const uint32_t t=sys_now();CHECK(fetch("http://moki.test:8080/keepalive",status,failed)=="Kept open, but complete.\n"&&status==200);CHECK(sys_now()-t<3000);}
 fetch("http://moki.test:8080/old",status,failed);CHECK(status==301);
 CHECK(fetch("http://moki.test:8080/chunked",status,failed)=="This reply came in three chunks."&&status==200);
 const std::string want=big_file();
 uint32_t t0=sys_now();std::string got=fetch("http://moki.test:8080/big.bin",status,failed);uint32_t t1=sys_now();
 CHECK(status==200&&got.size()==want.size()&&got==want);
 printf("  HTTP: hello.txt, 404, 301, chunked, a server that stays open, and 3 MiB in %u ms\n",unsigned(t1-t0));
 // the same download with 5% of frames lost each way: TCP resends and the data is still exact
 loss_percent=5;lost=0;t0=sys_now();got=fetch("http://moki.test:8080/big.bin",status,failed,120000);t1=sys_now();loss_percent=0;
 CHECK(status==200&&got==want&&lost>50);
 printf("  HTTP with 5%% loss: 3 MiB exact, %llu frames lost on purpose, %u ms\n",(unsigned long long)lost,unsigned(t1-t0));
 // a closed port
 fetch("http://10.0.2.2:9/",status,failed);CHECK(failed&&!net::http.connected);
 printf("  HTTP to a closed port: refused\n");
 // a transfer cancelled half way, then another one works
 { static std::vector<uint8_t> buf(8u<<20);net::Url u;CHECK(net::parse_url("http://10.0.2.2:8080/big.bin",u));ip_addr_t to;CHECK(net::parse_ip("10.0.2.2",to));
   CHECK(net::http_start(to,u,buf.data(),uint32_t(buf.size())));
   CHECK(net::wait([]{return net::http.len>100000;},20000,idle)==net::W_DONE);net::http_cancel();CHECK(!net::http.pcb);
   for(int k=0;k<200;++k){net::poll();pump(1);}
   CHECK(fetch("http://moki.test:8080/hello.txt",status,failed)=="Hello from Linux to MOKI 64!\n");}
 // a small buffer: the reply is cut, not overrun
 { static uint8_t small[1000];net::Url u;CHECK(net::parse_url("http://10.0.2.2:8080/big.bin",u));ip_addr_t to;CHECK(net::parse_ip("10.0.2.2",to));
   CHECK(net::http_start(to,u,small,sizeof small));CHECK(net::wait([]{return net::http.done||net::http.failed;},60000,idle)==net::W_DONE);
   CHECK(net::http.truncated&&net::http.len==sizeof small);}
 // printing (0.23.0): ask the pretend CUPS for its default printer, then send it 2 MiB
 { static std::vector<uint8_t> req((2u<<20)+4096),rep(16384);ip_addr_t to;CHECK(net::parse_ip("10.0.2.2",to));
   auto post=[&](uint16_t op,const char* printer,const std::vector<uint8_t>& doc)->std::string{
    static uint8_t ipp_d[1024];printdoc::Buf ipp{ipp_d,sizeof ipp_d};printdoc::ipp_begin(ipp,op,9);
    std::string path="/",uri;
    if(op==printdoc::op_print_job){path=std::string("/printers/")+printer;uri="ipp://localhost"+path;
     printdoc::ipp_attr(ipp,0x45,"printer-uri",uri.c_str());printdoc::ipp_attr(ipp,0x49,"document-format","application/pdf");}
    else printdoc::ipp_attr(ipp,0x44,"requested-attributes","printer-name");
    printdoc::ipp_end(ipp);
    printdoc::Buf all{req.data(),uint32_t(req.size())};printdoc::http_head(all,path.c_str(),ipp.n+uint32_t(doc.size()));
    all.bytes(ipp_d,ipp.n);all.bytes(doc.data(),uint32_t(doc.size()));CHECK(!all.full);
    CHECK(net::http_send(to,631,req.data(),all.n,rep.data(),uint32_t(rep.size())));
    CHECK(net::wait([]{return net::http.done||net::http.failed;},60000,idle)==net::W_DONE&&!net::http.failed);
    net::Reply r;CHECK(net::parse_reply(rep.data(),net::http.len,r)&&r.status==200);
    const uint16_t st=printdoc::ipp_status(rep.data()+r.body,r.body_len);
    char v[128]="";
    if(st==0)printdoc::ipp_text(rep.data()+r.body,r.body_len,op==printdoc::op_print_job?"job-state-message":"printer-name",v,sizeof v);
    char s[160];snprintf(s,sizeof s,"%04x %s",st,v);return s;
   };
   CHECK(post(printdoc::op_cups_get_default,"",{})=="0000 TestPrinter");
   std::vector<uint8_t> doc(2u<<20);uint32_t x=99,sum=0;for(auto& c:doc){x=x*1103515245u+12345u;c=uint8_t(x>>16);sum+=c;}
   char want[64];snprintf(want,sizeof want,"0000 %u %u",unsigned(doc.size()),sum);
   CHECK(post(printdoc::op_print_job,"TestPrinter",doc)==want);
   CHECK(post(printdoc::op_print_job,"NoSuchPrinter",{1,2,3})=="0406 ");
   printf("  PRINT: default printer found, a 2 MiB job sent exactly, an unknown printer refused\n");}
 // Linux pings MOKI: lwIP answers (the script checks the replies while we keep running)
 printf("  SERVING\n");fflush(stdout);
 const uint32_t until=sys_now()+4000;while(sys_now()<until){net::poll();pump(5);}
 // DHCP renew
 net::renew();CHECK(net::wait([]{return net::from_dhcp();},15000,idle)==net::W_DONE);
 // the cable pulled and plugged back in
 card.link=false;CHECK(net::wait([]{return !net::link_up();},3000,idle)==net::W_DONE);
 card.link=true;CHECK(net::wait([]{return net::link_up()&&net::from_dhcp();},15000,idle)==net::W_DONE);
 // switching to another card (the Wi-Fi card does this after AIC JOIN): the address comes back by DHCP on the new driver
 {net::Driver same=net::drv;net::switch_driver(same);CHECK(net::have_saved);
  CHECK(net::wait([]{return net::link_up()&&net::from_dhcp();},15000,idle)==net::W_DONE);
  CHECK(net::restore_driver());CHECK(!net::have_saved);
  CHECK(net::wait([]{return net::link_up()&&net::from_dhcp();},15000,idle)==net::W_DONE);}
 CHECK(fetch("http://moki.test:8080/hello.txt",status,failed)=="Hello from Linux to MOKI 64!\n");
 printf("  RENEW and cable unplug/replug: address back, HTTP works\n");
 printf("  frames in %llu, out %llu; card missed %u\n",(unsigned long long)net::frames_in,(unsigned long long)net::frames_out,card.rx_missed);
}

int main(int argc,char** argv){
 driver_tests();
 parser_tests();
 printf("Network driver and parser tests passed: %u checks\n",checks);
 if(argc>1){const unsigned before=checks;tap_tests(argv[1]);printf("Network stack tests over TAP passed: %u checks\n",checks-before);}
 return 0;
}
