// A tiny test program for the new "programs outside the kernel" step. APP TEST <0..4>:
// 0 says hello and adds numbers, 1 writes to memory it does not own, 2 tries a privileged instruction,
// 3 tries to read kernel memory, 4 loops forever (the timer must stop it). The last three must be stopped by the processor, not hurt the system.
#include "sys.h"
static char text[64]="sum of 1..1000 is 500500";   // (the digits are overwritten below)
void app_main(u64 which){
 if(which==0){
  sys_log("hello from a program running outside the kernel");
  u64 sum=0;for(u64 i=1;i<=1000;++i)sum+=i;
  char* p=text+18;                       // write the real answer over the placeholder
  char d[8];int n=0;u64 v=sum;while(v){d[n++]=(char)('0'+v%10);v/=10;}
  int k=0;while(n)p[k++]=d[--n];p[k]=0;
  sys_log(text);
  sys_exit(sum%251);
 }
 if(which==1){sys_log("writing to address 0x1234 (not mine)");*(volatile int*)0x1234=1;}
 if(which==2){sys_log("trying HLT");__asm__ volatile("hlt");}
 if(which==3){sys_log("reading kernel memory");volatile u64 x=*(volatile u64*)0xffffffff80000000ull;(void)x;}
 if(which==4){sys_log("looping forever; the timer should stop me");for(;;){__asm__ volatile("");}}
 sys_log("that should not have been possible");sys_exit(99);
}
void _start_c(u64 which){app_main(which);sys_exit(0);}
__attribute__((naked,noreturn)) void _start(void){__asm__ volatile("and $-16,%rsp; call _start_c");}
