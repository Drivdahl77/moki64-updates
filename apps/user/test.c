// A tiny test program for the new "programs outside the kernel" step. APP TEST <0..4>:
// 0 says hello and adds numbers, 1 writes to memory it does not own, 2 tries a privileged instruction,
// 3 tries to read kernel memory, 4 loops forever (the timer must stop it). The last three must be stopped by the processor, not hurt the system.
#include "sys.h"
static const char closed[4096]="not for writing";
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
 // 0.115.0: 5 reads and 6 changes the memory of the game that is open (part 2): both must be stopped. 7 and 8 hand MOKI an address where this program
 // has nothing, or may not write: MOKI must stop the program and not fall over itself.
 if(which==5){sys_log("reading the memory of the game");volatile u64 x=*(volatile u64*)0x10000001000ul;(void)x;}
 if(which==6){sys_log("changing the memory of the game");volatile u64* p=(volatile u64*)0x10010000000ul;*p=*p;}
 if(which==7){sys_log("giving MOKI an address where nothing is");sys3(SYS_LOG,0x8020000000ul,50,0);}
 if(which==8){sys_log("asking MOKI to write where I may not");sys3(83,(u64)closed,64,0);}
 sys_log("that should not have been possible");sys_exit(99);
}
void _start_c(u64 which){app_main(which);sys_exit(0);}
__attribute__((naked,noreturn)) void _start(void){__asm__ volatile("and $-16,%rsp; call _start_c");}
