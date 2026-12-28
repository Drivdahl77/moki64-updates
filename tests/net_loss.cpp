// 0.103.0: pictures over a bad connection. MOKI's network code (lwIP with our settings) asks Linux for pictures, one after the other as the Dell Browser
// does, while pieces get lost in the air. scripts/net_loss.py makes the cable and runs it: net-loss TAP SECONDS LOSS(1/1000) DEAD_MS EVERY_MS
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <deque>
#include <algorithm>
#include <fcntl.h>
#include <unistd.h>
#include <ctime>
#include <cmath>
#include <sys/ioctl.h>
#include <linux/if.h>
#include <linux/if_tun.h>
#include "net.hpp"
#include "lwip/priv/tcp_priv.h"
#include "waits.hpp"
#include "nudge.hpp"
#include "witness_net.hpp"
static const bool deaf=getenv("DELL_DEAD")!=nullptr;                                        // nothing from the Dell for 450 ms, every 2 s
static double now(){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return double(t.tv_sec)*1000+double(t.tv_nsec)/1e6;}
extern "C" u32_t sys_now(void){return u32_t(now());}
extern "C" void moki_lwip_assert(const char* m,const char*,int){fprintf(stderr,"lwIP: %s\n",m);abort();}
static int fd;static unsigned loss=0;static const bool ours=getenv("OURS_ONLY")!=nullptr;static double dead=0,every=1e18,air=0;static unsigned lost=0,frames=0;
struct F{double at;std::vector<uint8_t> d;};static std::deque<F> in,out;
// BURST=ms: all of ours is gone for that long, every 1.5 to 4 s, and small pieces go out besides the questions (the script throws them away): several lost at once
static const double burst=getenv("BURST")?atof(getenv("BURST")):0;
static bool gone(bool mine){
 if(burst>0){static double till=0,next=now()+3000;const double n=now();if(!mine)return false;if(n>next&&rand()%12==0){till=n+burst;next=n+1500+rand()%2500;}++frames;if(n<till){++lost;return true;}return false;}
 if(ours&&!mine)return false;++frames;const double t=now();if((loss&&unsigned(rand())%1000<loss)||(dead>0&&std::fmod(t,every)<dead)){++lost;return true;}return false;}
static void pump(){                                                                              // 40 Mbit a second, 1.5 ms on the way
 uint8_t b[2048];for(ssize_t n;(n=read(fd,b,sizeof b))>0;){const double t=now();air=std::max(air,t)+double(n)*8/40000;if(!gone(false))in.push_back({air+1.5,{b,b+n}});}
 while(!out.empty()&&out.front().at<=now()){if(write(fd,out.front().d.data(),out.front().d.size())<0){}out.pop_front();}}
static bool tx(const uint8_t* f,uint32_t n){if(!gone(true))out.push_back({now()+1.5,{f,f+n}});return true;}
static uint32_t rx(uint8_t* o,uint32_t cap){pump();if(in.empty()||in.front().at>now())return 0;const auto f=std::move(in.front().d);in.pop_front();if(deaf&&f.size()>30&&f[12]==8&&f[13]==0&&f[29]==1&&std::fmod(now(),2000)<450)return 0;if(f.size()>cap)return 0;memcpy(o,f.data(),f.size());return uint32_t(f.size());}
static uint32_t got=0;static bool up=false,bad=false;
int main(int,char** v){
 fd=open("/dev/net/tun",O_RDWR|O_NONBLOCK);ifreq r{};strncpy(r.ifr_name,v[1],IFNAMSIZ-1);r.ifr_flags=IFF_TAP|IFF_NO_PI;if(ioctl(fd,TUNSETIFF,&r)<0){perror("tap");return 2;}
 const double secs=atof(v[2]);srand(5);
 net::Driver d;d.send=tx;d.receive=rx;d.link=[]{return true;};const uint8_t mac[6]={2,0,0,0,9,2};memcpy(d.mac,mac,6);d.name="test";net::start(d);dhcp_release_and_stop(&net::nif);
 ip4_addr_t a,m,g;IP4_ADDR(&a,10,9,0,2);IP4_ADDR(&m,255,255,255,0);IP4_ADDR(&g,10,9,0,3);netif_set_addr(&net::nif,&a,&m,&g);netif_set_link_up(&net::nif);
 tcp_pcb* p=tcp_new_ip_type(IPADDR_TYPE_V4);tcp_nagle_disable(p);ip_addr_t to;IP_ADDR4(&to,10,9,0,1);
 tcp_recv(p,[](void*,tcp_pcb* q,pbuf* b,err_t)->err_t{if(!b){bad=true;return ERR_OK;}got+=b->tot_len;tcp_recved(q,b->tot_len);if(burst>0){static uint32_t w=0;w+=b->tot_len;if(w>=28000){w-=28000;static uint8_t z[64]={1};tcp_write(q,z,64,TCP_WRITE_FLAG_COPY);tcp_output(q);}}pbuf_free(b);return ERR_OK;});tcp_err(p,[](void*,err_t){bad=true;});
 tcp_connect(p,&to,7171,[](void*,tcp_pcb*,err_t)->err_t{up=true;return ERR_OK;});
 while(!up&&!bad)net::poll();if(bad){puts("no connection");return 3;}
 loss=unsigned(atoi(v[3]));dead=atof(v[4]);if(dead>0)every=atof(v[5]);
 constexpr uint32_t size=110000;waits::Waits w;static rwcall::Calls calls;nudge::Nudge again;const bool nudging=!getenv("NO_NUDGE");std::vector<double> gaps;double last=now();const double t0=last;const auto ask=[&]{const uint8_t q[4]={112,105,99,10};if(tcp_write(p,q,4,TCP_WRITE_FLAG_COPY)!=ERR_OK)bad=true;tcp_output(p);};
 ask();
 while(now()-t0<secs*1000&&!bad){net::poll();
  if(got>=size){got-=size;const double t=now();gaps.push_back(t-last);last=t;const uint32_t gap=sys_now()-w.last;calls.wit.end(sys_now(),gap,w.mostly(),w.video()&&gap>=300);w.picture(sys_now());ask();}
  else{if(w.video()&&calls.wit.look(sys_now(),w.last,!p->unacked))calls.call(to);w.waiting(sys_now(),p->ooseq?waits::Missing:p->unacked?waits::Asked:got?waits::Half:waits::Nothing);}
  if(nudging&&again.look(sys_now(),p->unacked!=nullptr,p->lastack))nudge::all(p);
  usleep(100);}
 std::sort(gaps.begin(),gaps.end());int n3=0;for(double x:gaps)n3+=x>300;
 printf("%5.1f pictures a second, lost %4.1f%% | wait: usual %4.0f ms, 95%% %4.0f, longest %5.0f, over 0.3 s: %d | MOKI says: longest %u (%s); over 0.3 s: missing %u, asked %u, half %u, nothing %u\n",
  double(gaps.size())/secs,100.0*lost/frames,gaps[gaps.size()/2],gaps[gaps.size()*95/100],gaps.back(),n3,w.longest,waits::names[w.why],w.slow[0],w.slow[1],w.slow[2],w.slow[3]);
 printf("    calls: both %u, only the router %u, nobody %u, only the Dell %u",calls.wit.count[0],calls.wit.count[1],calls.wit.count[2],calls.wit.count[3]);
 if(calls.wit.seen){const auto& x=calls.wit.last[(calls.wit.seen-1)%6];printf("; the last: %u ms, router %u/%u, Dell %u/%u, confirmed at %u",x.ms,x.good[0],x.of[0],x.good[1],x.of[1],x.confirm);}
 puts("");return bad;}
