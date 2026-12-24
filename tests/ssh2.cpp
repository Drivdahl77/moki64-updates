// Host test for include/ssh2.hpp and include/ed25519.hpp; tests/ssh2_test.py drives it.
//   ssh2 sig KEYHEX MSGHEX SIGHEX        ssh2 poly KEYHEX MSGHEX
//   ssh2 run PORT USER PASSWORD COMMAND|- [chunk] [flip] [host hash wanted]     (- : a shell; standard input is typed)
#include "ssh2.hpp"
#include <arpa/inet.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <poll.h>
#include <string>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>
static std::vector<uint8_t> hex(const char* s){std::vector<uint8_t> v;for(;s[0]&&s[1];s+=2){char t[3]={s[0],s[1],0};v.push_back(uint8_t(strtol(t,nullptr,16)));}return v;}
int main(int argc,char** argv){
 const std::string what=argc>1?argv[1]:"";
 if(what=="sig"){                                                       // many on one line of input each: key message signature
  char k[200],m[5000],s[300];while(scanf("%199s %4999s %299s",k,m,s)==3){const auto a=hex(k),b=hex(m[0]=='-'?"":m),c=hex(s);putchar(ed25519::verify(a.data(),b.data(),b.size(),c.data())?'1':'0');}
  putchar('\n');return 0;}
 if(what=="poly"){
  char k[200],m[5000];while(scanf("%199s %4999s",k,m)==2){const auto a=hex(k),b=hex(m[0]=='-'?"":m);uint8_t t[16];ssh2::poly1305(a.data(),b.data(),b.size(),t);for(auto x:t)printf("%02x",x);putchar('\n');}
  return 0;}
 if(argc<6)return 2;
 const int chunk=argc>6?atoi(argv[6]):65536;const long flip=argc>7?atol(argv[7]):-1;const char* wanted=argc>8?argv[8]:"";
 static ssh2::Client c;uint8_t seed[64];if(getrandom(seed,64,0)!=64)return 2;c.start(seed,64);
 int s=socket(AF_INET,SOCK_STREAM,0);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(uint16_t(atoi(argv[2])));a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 if(connect(s,(sockaddr*)&a,sizeof a)){fprintf(stderr,"ERROR connect\n");return 1;}
 std::vector<uint8_t> buf(static_cast<size_t>(chunk));size_t bn=0,ba=0;long at=0;std::string typed;bool typing=true,cut=false,logged=false;
 const bool shell=!strcmp(argv[5],"-");
 const auto screen=[](const uint8_t* p,size_t n){fwrite(p,1,n,stdout);};
 for(int idle=0;;){
  c.step(screen);
  if(c.step_==ssh2::Client::Trust){char h[65];for(int i=0;i<32;++i)snprintf(h+2*i,3,"%02x",c.host_hash[i]);c.trust(!*wanted||!strcmp(h,wanted));if(c.step_==ssh2::Client::Ended)break;continue;}
  if(c.step_==ssh2::Client::Login){c.login(argv[3],argv[4]);continue;}
  if(c.step_==ssh2::Client::Ready){logged=true;c.run(shell?nullptr:argv[5],80,25);continue;}
  if(c.step_==ssh2::Client::Running&&!typed.empty()){const size_t k=c.write(typed.data(),typed.size());typed.erase(0,k);}
  while(c.out_n){const ssize_t k=send(s,c.out,c.out_n,MSG_NOSIGNAL);if(k<=0){cut=true;break;}c.sent(size_t(k));}
  if(c.step_==ssh2::Client::Ended||cut)break;
  if(ba<bn){ba+=c.feed(buf.data()+ba,bn-ba);continue;}
  pollfd p[2]={{s,POLLIN,0},{0,POLLIN,0}};const int r=poll(p,shell&&typing&&c.step_==ssh2::Client::Running&&typed.empty()?2:1,250);
  if(!r){if(++idle>40){fprintf(stderr,"ERROR silence in step %d\n",int(c.step_));return 1;}continue;}
  idle=0;
  if(p[1].revents){char t[512];const ssize_t k=read(0,t,sizeof t);if(k<=0)typing=false;else typed.append(t,size_t(k));}
  if(p[0].revents){const ssize_t k=recv(s,buf.data(),buf.size(),0);if(k<=0){cut=true;break;}bn=size_t(k);ba=0;if(flip>=at&&flip<at+k)buf[size_t(flip-at)]^=1;at+=k;}
 }
 fflush(stdout);
 for(size_t i=0;i<sizeof c.pass;++i)if(c.pass[i]){fprintf(stderr,"THE PASSWORD WAS LEFT BEHIND\n");return 1;}
 if(cut&&!c.error)c.error=ssh2::E_CUT;
 fprintf(stderr,"%s %d status %d strict %d logged %d bytes %ld\n",c.error?"ERROR":"OK",c.error,c.status,int(c.strict),int(logged),at);return 0;
}
