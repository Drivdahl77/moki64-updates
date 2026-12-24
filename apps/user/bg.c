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
  ++n;int prime=1;
  for(u64 d=2;d*d<=n;++d)if(n%d==0){prime=0;break;}
  if(prime)++primes;
  rounds+=1;((volatile u64*)&mail()->a)[0]=n;((volatile u64*)&mail()->b)[0]=primes;
 }
}
void _start_c(u64 which){app_main(which);sys_exit(0);}
__attribute__((naked,noreturn)) void _start(void){__asm__ volatile("and $-16,%rsp; call _start_c");}
