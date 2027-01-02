// MOKI 64 0.65.3: a background program. It never finishes: it hunts for prime numbers and keeps its count in the
// mail page, where the kernel can read it (APP BG STATUS). The timer pauses it every slice so the desktop stays quick.
#include "sys.h"
static const char hello[]="background program started";   // (a little read-only and writable data, like every program)
static u64 rounds=7;
void app_main(u64 unused){
 (void)unused;
 sys_log(hello);
 u64 n=1,primes=0;
 for(;;){
  {const u64 w=((volatile u64*)&mail()->c)[0];                            // 0.115.0: APP BG PEEK, POKE: the same mistakes as APP TEST 5 and 7, but on another core
   if(w==1){volatile u64 x=*(volatile u64*)0x10000001000ul;(void)x;((volatile u64*)&mail()->c)[0]=99;}
   if(w==2){((volatile u64*)&mail()->c)[0]=99;sys3(SYS_LOG,(MAIL_ADDR&~0xfffffffful)+0x20000000ul,50,0);}}
  ++n;int prime=1;
  for(u64 d=2;d*d<=n;++d)if(n%d==0){prime=0;break;}
  if(prime)++primes;
  rounds+=1;((volatile u64*)&mail()->a)[0]=n;((volatile u64*)&mail()->b)[0]=primes;
 }
}
void _start_c(u64 which){app_main(which);sys_exit(0);}
__attribute__((naked,noreturn)) void _start(void){__asm__ volatile("and $-16,%rsp; call _start_c");}
