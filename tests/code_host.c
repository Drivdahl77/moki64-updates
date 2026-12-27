// Runs Moki Code's compiler (toolkit/code/cc.c) on Linux without Linux' C library, so that it is the same machine code as in MOKI. test-code.sh
//   code_host build FILE.C OUT.APP     prints the messages; "MADE size main"      code_host where HEXADDRESS (after build in the same run)
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "moki.h"
#include "../toolkit/code/cc.h"
static long sys(long n,long a,long b,long c){long r;__asm__ volatile("syscall":"=a"(r):"a"(n),"D"(a),"S"(b),"d"(c):"rcx","r11","memory");return r;}
void mk_log(const char* t){sys(1,1,(long)t,(long)strlen(t));}
void exit(int c){sys(60,c,0,0);for(;;){}}
void abort(void){exit(9);}
void mk_assert(const char* w,const char* f,int l){printf("ASSERT %s %s %d\n",w,f,l);exit(8);}
int mk_time(int*a,int*b,int*c){return 0;}int mk_date(int*a,int*b,int*c){return 0;}
long mk_load(const char* name,void* to,long room){char p[600];strlcpy(p,name,sizeof p);for(char* q=p;*q;++q)if(*q=='\\')*q='/';const long f=sys(2,(long)p,0,0);if(f<0)return -1;long n=0;for(;;){const long k=sys(0,f,(long)to+n,room-n);if(k<=0)break;n+=k;if(n==room){sys(3,f,0,0);return -2;}}sys(3,f,0,0);return n;}
int mk_save(const char* name,const void* d,long n){const long f=sys(2,(long)name,01101,0644);if(f<0)return 0;while(n>0){const long k=sys(1,f,(long)d,n);if(k<=0)return 0;d=(const char*)d+k;n-=k;}sys(3,f,0,0);return 1;}
static char text[1<<20];static cc_message msg[100];
int run(int c,char** v){
 if(c<4)return 2;int code=0;
 for(int i=1;i+2<c&&!strcmp(v[i],"build");i+=3){
  const long n=mk_load(v[i+1],text,sizeof text-1);if(n<0){printf("NO FILE\n");return 2;}text[n]=0;
  const char* b=strrchr(v[i+1],'/');char dir[400]="";if(b){memcpy(dir,v[i+1],(size_t)(b+1-v[i+1]));dir[b+1-v[i+1]]=0;}
  cc_job j={b?b+1:v[i+1],dir,msg,100,0,0,0,0,0};const int ok=cc_build(text,&j);
  for(int k=0;k<j.count;++k)printf("%s:%d: %s: %s\n",msg[k].file,msg[k].line,msg[k].warning?"warning":"error",msg[k].text);
  if(ok){printf("MADE %ld%s\n",j.size,j.has_main?" main":"");mk_save(v[i+2],j.app,j.size);free(j.app);}else{printf("NOT MADE\n");code=1;}
  if(ok&&i+4<c&&!strcmp(v[i+3],"where")){char f[60];const int l=cc_where(strtoul(v[i+4],0,16),f,sizeof f);printf("WHERE %d %s\n",l,f);i+=2;}}
 return code;}
__asm__(".globl _start\n_start: mov (%rsp),%rdi\n lea 8(%rsp),%rsi\n and $-16,%rsp\n call run\n mov %eax,%edi\n mov $60,%eax\n syscall\n");
