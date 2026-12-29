// MOKI 64 0.108.0: the Dell Browser's program: everything that works on what comes from the Dell. See include/dellink.hpp for what stays in MOKI.
//   SSH (include/ssh2.hpp) -> there python3 gets tools/dell/moki_web.py from us and runs it -> it shares its screen (RFB) through the same link -> include/rfb.hpp
// It draws nothing itself: MOKI copies the new part of the picture out of this program's memory. It lives for one connection; for the next one MOKI loads it afresh.
#include "sys.h"
#include "../../include/dellink.hpp"
#include "../../include/rfb.hpp"
#include "../../include/ssh2.hpp"
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(uint64_t(dl::slot+1)<<39)+0x10000000ull,"the Dell Browser's program lives in slot 18");
extern "C"{                                                                      // what BearSSL and the compiler expect
void* memcpy(void* d,const void* s,size_t n){void* r=d;__asm__ volatile("rep movsb":"+D"(d),"+S"(s),"+c"(n)::"memory");return r;}
void* memset(void* d,int v,size_t n){void* r=d;__asm__ volatile("rep stosb":"+D"(d),"+c"(n):"a"(v):"memory");return r;}
void* memmove(void* d,const void* s,size_t n){uint8_t* a=static_cast<uint8_t*>(d);const uint8_t* b=static_cast<const uint8_t*>(s);if(a<=b||a>=b+n)return memcpy(d,s,n);while(n--)a[n]=b[n];return d;}
int memcmp(const void* x,const void* y,size_t n){const uint8_t* a=static_cast<const uint8_t*>(x),*b=static_cast<const uint8_t*>(y);for(;n--;++a,++b)if(*a!=*b)return *a-*b;return 0;}
size_t strlen(const char* s){size_t n=0;while(s[n])++n;return n;}
}
#endif
extern "C" const uint8_t dell_web_start[],dell_web_end[];
static rfb::Room room;static rfb::Client screen;static rfb::Link link_;static ssh2::Client ssh;
static dl::Say say;static dl::Answer answer;static uint8_t in_bytes[dl::in_cap];static uint32_t in_n=0,in_at=0;static char clip_in[dl::clip_in_cap];
static uint32_t got=0,script=0,said_w=0,said_h=0;static bool pieces=false,dead=false,to_log_in=false;static int trust=0;
static void copy_text(char* d,const char* s,size_t cap){size_t i=0;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;}
static void add(char* d,size_t cap,const char* s){size_t n=ssh2::length(d);copy_text(d+n,s,cap-n);}
static void add(char* d,size_t cap,uint32_t v){char t[12];int k=11;t[k]=0;do{t[--k]=char('0'+v%10);v/=10;}while(v);add(d,cap,t+k);}
// The command that takes the program for the Dell (its length is known) and runs it there.
static void run_there(){
 const uint32_t n=uint32_t(dell_web_end-dell_web_start);char c[400]="exec python3 -c 'import os,sys\nb=b\"\"\nwhile len(b)<";
 add(c,sizeof c,n);add(c,sizeof c,":b+=os.read(0,");add(c,sizeof c,n);add(c,sizeof c,"-len(b))\nsys.argv=[\"moki\",\"");
 said_w=answer.w;said_h=answer.h;add(c,sizeof c,said_w);add(c,sizeof c,"\",\"");add(c,sizeof c,said_h);
 add(c,sizeof c,"\"]\nexec(compile(b,\"moki_web\",\"exec\"))' 2>/dev/null");
 ssh.run(c,80,25);}
// Works through what is here, up to the next whole picture. True: something was done.
static bool work(){
 bool any=false;const uint32_t pictures=screen.updates;
 while(!dead&&!screen.changed){
  const uint32_t seq=ssh.rx_seq;const auto step=ssh.step_;const size_t held=ssh.in_n;
  if(in_at<in_n)in_at+=uint32_t(ssh.feed(in_bytes+in_at,in_n-in_at));
  // one message at a time while pictures come, so that MOKI gets each picture as soon as it is whole
  ssh.step([&](const uint8_t* p,size_t n){if(dead)return;pieces=true;got+=uint32_t(n);if(!link_.take(p,uint32_t(n)))dead=true;});
  if(ssh.rx_seq==seq&&ssh.step_==step&&(in_at>=in_n||ssh.in_n==held))break;
  any=true;if(screen.updates!=pictures)break;}
 return any;}
static void orders(){
 if(answer.order&dl::Start){ssh.start(answer.seed,sizeof answer.seed);ssh2::wipe(answer.seed,sizeof answer.seed);link_.start(&screen,&room);script=0;}
 if(answer.order&dl::Trust)trust=1;
 if(answer.order&dl::Distrust)trust=-1;
 if(answer.order&dl::Login)to_log_in=true;
 if(answer.order&dl::Ping)ssh.ping();
 if((answer.order&dl::Refresh)&&screen.state==rfb::Client::Running)screen.ask(true);
 if(trust&&ssh.step_==ssh2::Client::Trust){ssh.trust(trust>0);trust=0;}
 if(to_log_in&&ssh.step_==ssh2::Client::Login){to_log_in=false;ssh.login(answer.user,answer.pass);ssh2::wipe(answer.pass,sizeof answer.pass);}
 if(ssh.step_==ssh2::Client::Ready)run_there();
 for(uint32_t i=0;i<answer.ev_n&&i<dl::ev_max;++i){const dl::Event& e=answer.ev[i];
  if(e.kind==dl::Pointer)screen.pointer(e.a,e.b,e.c);
  else if(e.kind==dl::Key)screen.key(e.a,e.b!=0);
  else if(e.kind==dl::Paste&&e.a<=sizeof clip_in)screen.clipboard(clip_in,e.a);}
 answer.ev_n=0;
}
static void talk_back(){
 if(dead||ssh.step_!=ssh2::Client::Running)return;
 const uint32_t n=uint32_t(dell_web_end-dell_web_start);
 while(script<n){const size_t k=ssh.write(dell_web_start+script,n-script);if(!k)break;script+=uint32_t(k);}
 if(screen.state==rfb::Client::Running&&!screen.asked&&!answer.hidden)screen.ask(screen.whole);
 if(script>=n){
  if(link_.sharings&&!answer.hidden&&answer.w&&answer.h&&(answer.w!=said_w||answer.h!=said_h)){said_w=answer.w;said_h=answer.h;link_.size(said_w,said_h);}
  while(screen.out_n){const size_t k=ssh.write(screen.out,screen.out_n);if(!k)break;screen.sent(uint32_t(k));}}
}
// Tells MOKI how things are, and sleeps there when there is nothing to do.
static void swap(bool idle){
 say.step=uint32_t(ssh.step_);say.error=uint32_t(ssh.error);say.seq=ssh.rx_seq;for(int i=0;i<32;++i)say.hash[i]=ssh.host_hash[i];
 say.updates=screen.updates;say.half=screen.rects||screen.n!=screen.at||link_.left||link_.head_n;say.sharings=link_.sharings;say.pieces=pieces;say.running=screen.state==rfb::Client::Running;
 say.over=say.failed=say.said=0;say.asked=screen.asked;say.got=got;
 if(link_.said){link_.said=false;say.said=1;copy_text(say.text,link_.text,sizeof say.text);}
 if(dead){if(link_.over){say.over=1;copy_text(say.text,link_.text,sizeof say.text);}else{say.failed=1;copy_text(say.text,screen.error?screen.error:"What came from the Dell was damaged.",sizeof say.text);}}
 say.w=screen.w;say.h=screen.h;say.changed=screen.changed;say.x0=screen.hx0;say.y0=screen.hy0;say.x1=screen.hx1;say.y1=screen.hy1;
 say.out_n=uint32_t(ssh.out_n);say.clip_n=screen.clip_new?screen.clip_n:0;say.idle=idle;say.room=screen.out_n<4096?32:0;
 if(in_at>=in_n)in_n=in_at=0;
 say.in=in_n?0:u64(in_bytes);say.px=u64(room.px);say.out=u64(ssh.out);say.clip=u64(screen.clip);say.clip_in=u64(clip_in);
 answer.took=answer.in_n=answer.order=answer.ev_n=0;
 if(sys3(dl::call_swap,u64(&say),u64(&answer),0)!=0)sys_exit(1);
 screen.clip_new=false;screen.resized=false;if(screen.changed){screen.changed=false;screen.fresh();}
 if(answer.took&&answer.took<=ssh.out_n)ssh.sent(answer.took);
 if(answer.in_n&&!in_n){in_n=answer.in_n<=sizeof in_bytes?answer.in_n:0;in_at=0;}
}
static void turn(){const bool any=work();talk_back();swap(!any&&!screen.changed);orders();talk_back();}
#ifndef HOST_SHIM
static void worker(u64){for(;;)turn();}
extern "C" void (*init_from[])();extern "C" void (*init_to[])();
extern "C" void app_event(){
 if(mail()->type==9){for(auto f=init_from;f<init_to;++f)(*f)();}                  // what C++ wants done before anything else
 if(mail()->type==9)sys3(88,u64(worker),0,0);                                    // 9: MOKI has loaded us. 88: from here on the work goes on beside the desktop
 mail()->ret=0;sys3(SYS_RETURN,0,0,0);for(;;){}
}
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
