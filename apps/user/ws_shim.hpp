// MOKI 64 0.66.19: what the code in kernel/tuey.inc and kernel/book.inc asks the kernel for, supplied for programs outside the kernel:
// a picture to draw into (copied into the window with the canvas call), the file service (calls 20 to 30), recent files,
// the plain clipboard, and small helpers. Shared by apps/user/wordsmith_app.cpp and apps/user/bookkeeper_app.cpp.
#pragma once
#define WS_PROGRAM 1
#include "sys.h"
#include <stdint.h>
#include <stddef.h>
#include "../../include/tuey.hpp"
#include "../../include/tuey_outline.hpp"
#include "../../include/print.hpp"
#include "../../include/printraster.hpp"
#include "../../include/tuey_font.hpp"
#include "../../include/spell.hpp"

#ifndef HOST_SHIM
extern "C" void* memset(void* p,int v,unsigned long n){unsigned char* b=(unsigned char*)p;for(unsigned long i=0;i<n;++i)b[i]=(unsigned char)v;return p;}
extern "C" void* memcpy(void* d,const void* s,unsigned long n){unsigned char* a=(unsigned char*)d;const unsigned char* b=(const unsigned char*)s;for(unsigned long i=0;i<n;++i)a[i]=b[i];return d;}
extern "C" void* memmove(void* d,const void* s,unsigned long n){unsigned char* a=(unsigned char*)d;const unsigned char* b=(const unsigned char*)s;if(a<b)for(unsigned long i=0;i<n;++i)a[i]=b[i];else for(unsigned long i=n;i>0;--i)a[i-1]=b[i-1];return d;}
extern "C" int memcmp(const void* x,const void* y,unsigned long n){const unsigned char* a=(const unsigned char*)x;const unsigned char* b=(const unsigned char*)y;for(unsigned long i=0;i<n;++i)if(a[i]!=b[i])return a[i]<b[i]?-1:1;return 0;}
#endif

enum Ev{PE_PAINT=1,PE_KEY=2,PE_CLICK=3,PE_HOVER=4,PE_DOWN=5,PE_MOVE=6,PE_UP=7,PE_WHEEL=8,PE_OPEN=9,PE_CLOSE=10,PE_TICK=11,PE_PRINT=12,PE_CONTEXT=13,PE_COMMAND=14};
constexpr u64 PATH_AT_OFFSET=0x800;
constexpr unsigned MOD_CTRL=1,MOD_ALT=2,MOD_SHIFT=4;
#ifdef HOST_SHIM
extern char host_path[1024];
#define OPEN_PATH ((const char*)host_path)
#else
#define OPEN_PATH ((const char*)(MAIL_ADDR+PATH_AT_OFFSET))
#endif

// ---- the picture the window is drawn into -------------------------------------------------------
constexpr int canvas_max_w=2048,canvas_max_h=1280;
static uint32_t canvas_px[canvas_max_w*canvas_max_h];
static uint32_t* buffer=canvas_px;
static int width=800,height=600;                  // this window's size: also the row length of the picture
struct WsFb{unsigned red_mask_shift=16,green_mask_shift=8,blue_mask_shift=0;};
static WsFb ws_fb;static WsFb* fb=&ws_fb;
struct TuRect;
struct Window{int x,y,w,h;bool open,hidden,max;};
static Window windows[16];
constexpr int navigator_window=0,tuey_window=3,book_window=2;
static void box(int x,int y,int w,int h,uint32_t rgb){
 int x1=x+w,y1=y+h;if(x<0)x=0;if(y<0)y=0;if(x1>width)x1=width;if(y1>height)y1=height;
 for(int j=y;j<y1;++j){uint32_t* row=buffer+size_t(j)*size_t(width);for(int i=x;i<x1;++i)row[i]=0xff000000u|(rgb&0xffffff);}
}
// ---- the right-click menu: the program fills it, the kernel shows it (event 13) and sends back the chosen command (event 14) ------
enum CtxOwner{CTX_NONE,CTX_TUEY,CTX_BOOK};
struct CtxItem{const char* label;const char* keys;int cmd;bool enabled;};
struct CtxMenu{int owner,count;bool shown;CtxItem items[32];};
static CtxMenu ctx;
static void ctx_clear(int o){ctx.owner=o;ctx.count=0;ctx.shown=false;}
static void ctx_add(const char* label,const char* keys,int cmd,bool enabled=true){if(ctx.count<32)ctx.items[ctx.count++]={label,keys,cmd,enabled};}
static void ctx_sep(){if(ctx.count&&ctx.items[ctx.count-1].label[0])ctx_add("","",-1,false);}
static void ctx_show(){ctx.shown=true;}
struct CtxWire{int32_t cmd;uint32_t flags;char label[40];char keys[16];};   // 64 bytes each, in the mail page from +0x400 (flags: 1 enabled, 2 separator)
#ifdef HOST_SHIM
extern CtxWire host_ctx_wire[32];
#define CTX_WIRE host_ctx_wire
#else
#define CTX_WIRE ((CtxWire*)(MAIL_ADDR+0x400))
#endif
// Copies the menu just built into the mail page; the answer (ret) is how many items there are, 0 for no menu.
static void ctx_answer(bool ok){
 Mail* m=mail();m->ret=0;
 if(!ok||!ctx.shown)return;
 while(ctx.count&&!ctx.items[ctx.count-1].label[0])--ctx.count;
 int n=ctx.count>32?32:ctx.count;
 for(int i=0;i<n;++i){
  CtxWire& w=CTX_WIRE[i];const CtxItem& it=ctx.items[i];
  w.cmd=it.cmd;w.flags=it.label[0]?(it.enabled?1u:0u):2u;
  unsigned k=0;for(;k<sizeof w.label-1&&it.label[k];++k)w.label[k]=it.label[k];w.label[k]=0;
  k=0;for(;k<sizeof w.keys-1&&it.keys[k];++k)w.keys[k]=it.keys[k];w.keys[k]=0;
 }
 m->ret=u64(n);
}
// ---- small helpers the window code uses -----------------------------------------------------------
static int pointer_x=0,pointer_y=0;static bool key_ctrl=false,key_alt=false,key_shift=false,dirty=false;
static bool menu=false,file_menu=false;static int drag=-1,focus=tuey_window;
enum class FileDialog{None};static FileDialog file_dialog=FileDialog::None;
static bool hit(int x,int y,int w,int h){return pointer_x>=x&&pointer_y>=y&&pointer_x<x+w&&pointer_y<y+h;}
static void copystr(char* d,const char* s,unsigned cap){unsigned i=0;if(!cap)return;while(s[i]&&i+1<cap){d[i]=s[i];++i;}d[i]=0;}
static void append(char* out,unsigned cap,const char* v){unsigned n=0;while(out[n])++n;copystr(out+n,v,cap>n?cap-n:0);}
static void decimal(uint64_t v,char* out){char b[24];unsigned n=0;do{b[n++]=char('0'+v%10);v/=10;}while(v);unsigned i=0;while(n)out[i++]=b[--n];out[i]=0;}
static void log(const char* s){sys_log(s);}
// 0.77.0: buttons sink in while the mouse button is held on them (kernel/press.inc keeps track; call 18).
static bool press_button(int x,int y,int w,int h){return sys5(18,u64(uint32_t(x)),u64(uint32_t(y)),u64(uint32_t(w)),u64(uint32_t(h)),0)==1;}
static void press_face(int x,int y,int w,int h){
 box(x,y,w,h,0x0e171e);box(x+3,y+3,w-4,h-4,0x1f2c37);
 box(x+1,y+h-1,w-1,1,0x6a8396);box(x+w-1,y+1,1,h-1,0x6a8396);
}
static void refresh(){}
static void focus_window(int){}
static void focus_visible_window(){}
static int window_at_pointer(){return tuey_window;}
static uint64_t click_time(){return sys3(SYS_TICKS,0,0,0);}            // 100 ticks a second
static uint64_t clock_now(){return click_time()/100;}
static uint64_t folder_elapsed(uint64_t a,uint64_t b){return a-b;}
static uint64_t folder_interval(uint64_t ms){return ms/10;}
constexpr unsigned double_click_limit_ms=1200;
namespace jfs{
constexpr unsigned capacity=1;
inline unsigned length(const char* s){unsigned n=0;while(s[n])++n;return n;}
inline char fold(char c){return c>='a'&&c<='z'?char(c-32):c;}
inline bool same(const char* a,const char* b){while(*a&&fold(*a)==fold(*b)){++a;++b;}return fold(*a)==fold(*b);}
inline bool name_ok(const char* n){if(!n[0]||length(n)>127)return false;for(;*n;++n)if(*n=='\\'||*n=='/'||*n==':'||*n=='*'||*n=='?'||*n=='"'||*n=='<'||*n=='>'||*n=='|')return false;return true;}
}
static int name_order(const char* x,const char* y){while(*x&&jfs::fold(*x)==jfs::fold(*y)){++x;++y;}return int(uint8_t(jfs::fold(*x)))-int(uint8_t(jfs::fold(*y)));}
// The code never reaches the kernel's own C: volume here (every drive goes through the file service), but it must still compile.
struct NoEntry{uint32_t kind,parent;uint64_t size;char name[128];};
struct NoFs{bool mounted=false;const char* error="";unsigned cwd=0;
 int resolve(const char*){return -1;}NoEntry* entries(){static NoEntry e[1];return e;}
 bool read_at(unsigned,uint64_t,void*,size_t){return false;}bool store_text(const char*,const void*,size_t,bool=false){return false;}};
static NoFs filesystem;

// ---- files: the kernel's file service ------------------------------------------------------------
struct FsEntry{char name[128];uint32_t dir,pad;uint64_t size;};
static FsEntry fs_entries[1024];
static char fs_err[160];
static void fs_path(char (&out)[512],const char* p){copystr(out,p,sizeof out);}
static const char* fs_why(const char* fallback){sys3(SYS_FS_ERR,(u64)fs_err,sizeof fs_err,0);return fs_err[0]?fs_err:fallback;}
static bool is_b_path(const char* p){return p&&p[0]&&p[1]==':';}   // every drive (C:, B:, Z:) goes the same way
static int b_kind(const char* p){char q[512];fs_path(q,p);u64 st[2]={0,0};if(sys3(SYS_FS_STAT,(u64)q,(u64)st,0)!=0)return 0;return int(st[0]);}
static const char* b_read_all(const char* p,uint8_t* buf,uint64_t cap,uint64_t& size){
 char q[512];fs_path(q,p);const u64 r=sys3(SYS_FS_READ,(u64)q,(u64)buf,cap);
 if(r==~1ull)return "NO SUCH FILE.";
 if(r==~2ull)return "THE FILE IS TOO LARGE.";
 if(r==~0ull)return fs_why("THE FILE COULD NOT BE READ.");
 size=r;return nullptr;
}
static const char* b_write_all(const char* p,const void* bytes,uint32_t n){
 char q[512];fs_path(q,p);
 if(sys3(SYS_FS_WRITE,(u64)q,(u64)bytes,n)!=0)return fs_why("THE FILE COULD NOT BE SAVED.");
 return nullptr;
}
template<class F> static bool b_list(const char* folder,F fn){
 char q[512];fs_path(q,folder);const u64 n=sys3(SYS_FS_LIST,(u64)q,(u64)fs_entries,1024);
 if(n==~0ull)return false;
 for(u64 i=0;i<n;++i)if(!fn(fs_entries[i].name,fs_entries[i].dir!=0,uint32_t(fs_entries[i].size)))break;
 return true;
}
static const char* drive_root(const char* p){static char r[4];r[0]=jfs::fold(p[0]);r[1]=':';r[2]='\\';r[3]=0;return r;}
static unsigned drive_choices(const char* folder,char out[3][4]){
 unsigned n=0;const char me=folder&&folder[0]?jfs::fold(folder[0]):0;
 if(me!='C'){out[n][0]='C';out[n][1]=':';out[n][2]='\\';out[n++][3]=0;}
 if(me!='B'&&b_kind("B:\\")==2){out[n][0]='B';out[n][1]=':';out[n][2]='\\';out[n++][3]=0;}
 if(me!='Z'&&b_kind("Z:\\")==2){out[n][0]='Z';out[n][1]=':';out[n][2]='\\';out[n++][3]=0;}
 return n;
}
static bool any_folder(const char* p){return b_kind(p)==2;}
static bool sp_is_file(const char* p){return b_kind(p)==1;}
static bool search_path_find(const char*,char*,unsigned){return false;}
// ---- recently opened files ------------------------------------------------------------------------
namespace recent{enum App{WORDSMITH,BOOKKEEPER,APPS};constexpr int keep=3;constexpr unsigned path_max=1024;}
static int recent_count(int app){const u64 r=sys3(SYS_RECENT_COUNT,u64(app),0,0);return r>3?0:int(r);}
static const char* recent_path(int app,int k){static char p[3][recent::path_max];static int at=0;char* b=p[at++%3];b[0]=0;sys5(SYS_RECENT_GET,u64(app),u64(k),(u64)b,recent::path_max,0);return b;}
static void recent_add(int app,const char* p){char q[512];fs_path(q,p);sys3(SYS_RECENT_ADD,u64(app),(u64)q,0);}
static void recent_remove(int app,const char* p){char q[512];fs_path(q,p);sys3(SYS_RECENT_REMOVE,u64(app),(u64)q,0);}
static void recent_label(int app,int k,char* out,unsigned cap,unsigned room){
 out[0]=0;const char* p=recent_path(app,k);if(!p[0])return;
 const char* leaf=p;for(const char* q=p;*q;++q)if(*q=='\\')leaf=q+1;
 char n[4]={char('1'+k),' ',' ',0};copystr(out,n,cap);
 const unsigned l=jfs::length(leaf);
 if(l+3<=room)append(out,cap,leaf);
 else{char cut[128];copystr(cut,leaf,room>6&&room-5<sizeof cut?room-5:4);append(out,cap,cut);append(out,cap,"...");}
}
// ---- the clipboard: plain text for every program; Wordsmith's styled copy is kept by the kernel (calls 35, 36) -------
constexpr uint32_t clip_text_max=131072;
static char clip_text[clip_text_max];static uint32_t clip_text_len=0;
static uint32_t clip_serial_v=1;
static void clip_refresh(){clip_text_len=uint32_t(sys3(SYS_CLIP_GET,(u64)clip_text,sizeof clip_text,0));if(clip_text_len>sizeof clip_text)clip_text_len=0;}
static bool clip_has(){clip_refresh();return clip_text_len>0;}
static void clip_put(int,const char* t,uint32_t n){sys3(SYS_CLIP_PUT,(u64)t,n,0);}
#define clip_serial clip_serial_v
