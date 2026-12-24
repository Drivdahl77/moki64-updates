// MOKI 64 0.64.0: what a program may ask the kernel (int 0x80; number in rax, arguments in rdi, rsi, rdx, r10, r8).
#pragma once
typedef unsigned long u64;
enum {SYS_EXIT=0,SYS_LOG=1,SYS_RETURN=2,SYS_BOX=3,SYS_TEXT=4,SYS_TEXTW=5,SYS_METRICS=6,SYS_CLIP_PUT=7,SYS_CLIP_GET=8,SYS_SET_WIDTH=9,SYS_TICKS=10,SYS_FILE_READ=11,SYS_FILE_WRITE=12,SYS_QUIT=13,SYS_TITLE=14,SYS_MONO=15,SYS_ERRTEXT=16,SYS_BLIT=17,SYS_FS_STAT=20,SYS_FS_LIST=21,SYS_FS_READ=22,SYS_FS_WRITE=23,SYS_RECENT_COUNT=24,SYS_RECENT_GET=25,SYS_RECENT_ADD=26,SYS_RECENT_REMOVE=27,SYS_FS_ERR=28,SYS_FS_FULLPATH=29,SYS_FONT_COPY=30,SYS_PRINT_BEGIN=31,SYS_PRINT_SEND=32,SYS_PRINT_POLL=33,SYS_PRINT_BUSY=34,SYS_RICH_PUT=35,SYS_RICH_GET=36,SYS_DICT_COPY=37};
// 0.66.9: the window canvas. Draw a picture in your own memory (one 32-bit 0xAARRGGBB per pixel: alpha 255 solid, 0 see-through) and
// ask for it to be copied into the window at x,y. stride = pixels per row in your memory. Returns 0, or ~0 if the request was refused.
typedef struct UBlit{int x,y,w,h;unsigned stride,flags;u64 pixels;} UBlit;
#ifdef HOST_SHIM
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e);   // the host test draws into a picture instead
#else
static inline u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 register u64 r10 __asm__("r10")=d;register u64 r8 __asm__("r8")=e;u64 r;
 __asm__ volatile("int $0x80":"=a"(r):"a"(n),"D"(a),"S"(b),"d"(c),"r"(r10),"r"(r8):"memory");return r;}
#endif
static inline u64 sys3(u64 n,u64 a,u64 b,u64 c){return sys5(n,a,b,c,0,0);}
static inline void sys_log(const char* s){u64 n=0;while(s[n])++n;sys3(SYS_LOG,(u64)s,n,0);}
static inline __attribute__((noreturn)) void sys_exit(u64 code){sys3(SYS_EXIT,code,0,0);for(;;){}}
// The page the kernel uses to say what to do (see kernel/userland.inc).
typedef struct Mail{u64 type,a,b,c,d,ret;} Mail;
#ifndef MAIL_ADDR
#define MAIL_ADDR 0x8010000000ul   // 0.66.11: 256 MB above the program's start (it was 1 MB). The games are in the second slot and say -DMAIL_ADDR=0x10010000000ul
#endif
#ifdef HOST_SHIM
extern Mail host_mail;static inline Mail* mail(){return &host_mail;}
#else
static inline Mail* mail(){return (Mail*)MAIL_ADDR;}
#endif
