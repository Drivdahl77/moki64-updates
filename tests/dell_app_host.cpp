// The Dell Browser's program (apps/user/dell_app.cpp) at full speed on this computer, against a real SSH server: how much it works and how well it sleeps.
// build/dell-host ADDRESS PORT USER PASSWORD SECONDS [OUT.ppm]      What MOKI does in kernel/remote.inc (rw_swap, rw_tick) is done here with a plain socket.
#define HOST_SHIM 1
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include "../apps/user/dell_app.cpp"
Mail host_mail;
static double clock_of(clockid_t c){timespec t;clock_gettime(c,&t);return double(t.tv_sec)+double(t.tv_nsec)/1e9;}
static int fd;static uint32_t order=dl::Start,left_=0,pictures=0,last_updates=0,last_step=~0u;static unsigned swaps=0,naps=0,not_idle=0,sent=0,came=0;static uint64_t bytes=0;static double kernel=0,began,limit;static bool said_in=false,in_trust=false;static char** arg;
static void report(){const double wall=clock_of(CLOCK_MONOTONIC)-began,cpu=clock_of(CLOCK_PROCESS_CPUTIME_ID)-kernel;
 printf("%.0f s: %u pictures, %.1f MB; the program worked %.1f%% of the time; %u calls, %u sleeps, %u not idle, %u with something sent, %u with something that came\n",wall,pictures,double(bytes)/1e6,cpu*100/wall,swaps,naps,not_idle,sent,came);fflush(stdout);}
u64 sys5(u64 n,u64 a,u64 b,u64,u64,u64){
 if(n!=dl::call_swap)exit(9);
 const double t0=clock_of(CLOCK_PROCESS_CPUTIME_ID);
 const dl::Say& s=*reinterpret_cast<dl::Say*>(a);dl::Answer& o=*reinterpret_cast<dl::Answer*>(b);o=dl::Answer{};++swaps;if(!s.idle)++not_idle;
 if(s.failed||s.over){printf("over: %s\n",s.text);exit(1);}if(s.said)printf("said: %s\n",s.text);
 if(s.step==uint32_t(ssh2::Client::Ended)){printf("ended, error %u\n",s.error);exit(1);}
 if(s.out_n){const ssize_t k=write(fd,reinterpret_cast<void*>(s.out),s.out_n);if(k>0){o.took=uint32_t(k);++sent;}}left_=s.out_n-o.took;
 if(s.in){const ssize_t k=read(fd,reinterpret_cast<void*>(s.in),dl::in_cap-1);if(k==0){puts("cut");exit(1);}if(k>0){o.in_n=uint32_t(k);bytes+=uint64_t(k);++came;}}
 if(s.changed)++pictures;
 if(s.step==uint32_t(ssh2::Client::Trust)&&!in_trust){in_trust=true;order|=dl::Trust;}
 if(s.step==uint32_t(ssh2::Client::Login)&&!said_in){said_in=true;order|=dl::Login;strcpy(o.user,arg[3]);strcpy(o.pass,arg[4]);}
 o.order=order;order=0;if(o.order&dl::Start){FILE* f=fopen("/dev/urandom","rb");if(!f||fread(o.seed,1,sizeof o.seed,f)!=sizeof o.seed)exit(8);fclose(f);}
 if(o.order&dl::Login){strcpy(o.user,arg[3]);strcpy(o.pass,arg[4]);}
 o.w=1200;o.h=800;
 const bool nap=s.idle&&!o.took&&!o.in_n&&!o.order&&s.updates==last_updates&&s.step==last_step;last_updates=s.updates;last_step=s.step;
 static double told=began;const double now=clock_of(CLOCK_MONOTONIC);if(now-told>5){told=now;report();}
 if(now>limit){report();if(arg[6]){FILE* f=fopen(arg[6],"wb");fprintf(f,"P6 %u %u 255\n",s.w,s.h);for(uint32_t i=0;i<s.w*s.h;++i){const uint32_t v=room.px[i];const uint8_t c[3]={uint8_t(v>>16),uint8_t(v>>8),uint8_t(v)};fwrite(c,1,3,f);}fclose(f);}exit(0);}
 if(nap){++naps;pollfd p{fd,short(POLLIN|(left_?POLLOUT:0)),0};poll(&p,1,1000);}
 kernel+=clock_of(CLOCK_PROCESS_CPUTIME_ID)-t0;return 0;}
int main(int n,char** v){
 if(n<6)return 2;arg=v;fd=socket(AF_INET,SOCK_STREAM,0);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(uint16_t(atoi(v[2])));inet_pton(AF_INET,v[1],&a.sin_addr);
 if(connect(fd,reinterpret_cast<sockaddr*>(&a),sizeof a)){perror("connect");return 2;}
 int one=1;setsockopt(fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);fcntl(fd,F_SETFL,O_NONBLOCK);
 began=clock_of(CLOCK_MONOTONIC);limit=began+atof(v[5]);for(;;)turn();}
