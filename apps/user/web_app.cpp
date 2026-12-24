// MOKI 64 0.66.28: the Browser as a program outside the kernel (installed as C:\APPS\BROWSER.APP; the ninth program slot).
// It is the very same window code the kernel has (kernel/web.inc, compiled with WEB_PROGRAM), so it looks and acts the same.
// This file supplies what that code asks the kernel for: a picture to draw into, the file service, the clipboard, the right-click menu,
// and the network: names and pages are fetched by the kernel (calls 56 to 63) while the program carries on.
#define WEB_PROGRAM 1
#include "ws_shim.hpp"
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(9ull<<39)+0x10000000ull,"the Browser lives in slot 9: its mail page is 256 MB above 9<<39");
#endif
#include "../../include/net_parse.hpp"
#include "../../include/html.hpp"
#include "../../include/image.hpp"
enum {SYS_NET_INFO=56,SYS_DNS_START=57,SYS_DNS_POLL=58,SYS_DNS_ABANDON=59,SYS_HTTP_START=60,SYS_HTTP_POLL=61,SYS_HTTP_READ=62,SYS_HTTP_CANCEL=63};
constexpr int web_window=6,panel=0;
enum {CTX_WEB=5};
bool print_busy(){return false;}bool print_room(){return !print_busy();}
void print_start(){}void print_preview(){}
bool tu_update_hover_control(){return false;}
int tu_control_under_pointer(int){return -1;}   // the title-bar buttons belong to the kernel window
static void fit(Window&){}
static uint32_t sys_now(){return uint32_t(sys3(SYS_TICKS,0,0,0)*10);}   // milliseconds (the clock ticks 100 times a second)
static void ws_rich_push(uint32_t){}
static void ws_rich_pull(){}
#define WS_RICH_PUSH(n) ws_rich_push(n)
#define WS_RICH_PULL() ws_rich_pull()
// ---- the network, as the kernel's calls (the same names kernel/web.inc uses in the kernel) -----------------------------------
constexpr int ERR_RST=-14;
static uint16_t net_https_port_v=0;
static uint16_t net_https_port(){return net_https_port_v;}
static uint8_t web_buffer[4u<<20];
namespace net{
struct Addr{uint32_t v=0;};
struct Lookup{bool done=false,found=false;Addr addr;};
inline Lookup lookup_state;
struct Http{bool connected=false,done=false,failed=false,truncated=false;int error=0;uint32_t len=0;};
inline Http http;
inline bool started=false,have_link=false,have_address=false;
inline void info(){const u64 v=sys3(SYS_NET_INFO,0,0,0);started=v&1;have_link=(v>>1)&1;have_address=(v>>2)&1;net_https_port_v=uint16_t(v>>16);}
inline bool link_up(){info();return have_link;}
inline bool has_address(){info();return have_address;}
inline Addr computer(){Addr a;a.v=0x0202000au;return a;}          // 10.0.2.2 (the bytes are in network order)
inline bool lookup_start(const char* name){
 lookup_state=Lookup{};
 char q[256];unsigned i=0;for(;name[i]&&i+1<sizeof q;++i)q[i]=name[i];q[i]=0;
 return sys3(SYS_DNS_START,(u64)q,0,0)==0;
}
inline void lookup_abandon(){sys3(SYS_DNS_ABANDON,0,0,0);}
inline void lookup_poll(){
 if(lookup_state.done)return;
 uint32_t o[3]={0,0,0};if(sys3(SYS_DNS_POLL,(u64)o,0,0)!=0)return;
 if(o[0]){lookup_state.done=true;lookup_state.found=o[1]!=0;lookup_state.addr.v=o[2];}
}
static bool http_copied=false;
static uint8_t* http_buf=nullptr;static uint32_t http_cap=0;
inline bool http_start(const Addr& to,const Url& u,uint8_t* buf,uint32_t cap,uint16_t via=0){
 http=Http{};http_copied=false;http_buf=buf;http_cap=cap;
 static Url copy;copy=u;
 return sys3(SYS_HTTP_START,(u64)&copy,to.v,via)==0;
}
inline void http_cancel(){sys3(SYS_HTTP_CANCEL,0,0,0);http=Http{};http_copied=false;}
// Asks the kernel how the transfer is going; when it is over, the page is copied into web_buffer.
inline void http_poll(){
 uint32_t o[6]={0,0,0,0,0,0};
 if(sys3(SYS_HTTP_POLL,(u64)o,0,0)!=0)return;
 http.connected=o[0];http.done=o[1];http.failed=o[2];http.truncated=o[3];http.error=int(int32_t(o[4]));http.len=o[5];
 if((http.done||http.failed)&&!http_copied){http_copied=true;if(http.len)sys3(SYS_HTTP_READ,(u64)(http_buf?http_buf:web_buffer),http_buf?http_cap:sizeof web_buffer,0);}
}
}
// The file service instead of the kernel's own C: volume (web_open_file).
static const char* web_file_read(const char* path,uint64_t& size){return b_read_all(path,web_buffer,sizeof web_buffer,size);}

#include "../../kernel/tuey.inc"
void tu_paint_frame(const Window&,int,const char*,const uint8_t*,int,bool=false){}
#include "../../kernel/web.inc"
// ---- the right-click menu (the commands are those of kernel/web_menu.inc) ----------------------------------------------------
static bool web_context(const Window& w){
 const WebView v=web_view(w);
 if(!hit(v.px,v.py,v.pw,v.ph))return false;
 web_menu_link=web_link_under_pointer(v);
 ctx_clear(CTX_WEB);
 if(web_menu_link){ctx_add("Open Link","",-2);ctx_add("Copy Link Address","",WC_COPY_LINK);ctx_sep();}
 ctx_add("Back","Alt+Left",WC_BACK,web.nback>0);ctx_add("Forward","Alt+Right",WC_FORWARD,web.nfwd>0);
 if(web_loading())ctx_add("Stop","Esc",WC_STOP);else ctx_add("Reload","F5",WC_RELOAD,web.address[0]!=0);
 ctx_add("Home","",WC_HOME);
 ctx_sep();ctx_add("Copy Page Address","",WC_COPY_ADDRESS,web.address[0]!=0);ctx_add("Copy Page Text","",WC_COPY_TEXT,web_layout.nline>0);
 ctx_show();return true;
}
static void web_context_run(int cmd){if(cmd==-2)web_follow(web_menu_link);else web_command(cmd);}

// ---- events ------------------------------------------------------------------------------------------------
static bool started=false;
static void prepare(){windows[web_window]=Window{0,0,width,height,true,false,false};focus=web_window;}
static void set_pointer(u64 a,u64 b){pointer_x=int(int64_t(a));pointer_y=int(int64_t(b));}
static void paint_all(){
 if(width>canvas_max_w)width=canvas_max_w;if(height>canvas_max_h)height=canvas_max_h;
 prepare();
 tu_clip={0,0,width,height};
 for(size_t i=0;i<size_t(width)*size_t(height);++i)buffer[i]=0xff000000u;
 paint_web(windows[web_window]);
 UBlit b;b.x=0;b.y=0;b.w=width;b.h=height;b.stride=unsigned(width);b.flags=0;b.pixels=(u64)buffer;
 sys5(SYS_BLIT,(u64)&b,0,0,0,0);
}
static void start_up(){
 static uint8_t font_blob[4800000];
 const u64 n=sys3(SYS_FONT_COPY,(u64)font_blob,sizeof font_blob,0);
 if(n==~0ull){sys_log("BROWSER: the fonts could not be loaded\n");sys_exit(1);}
 tfonts.blob=font_blob;
 net::info();
 prepare();
}
static void send_title(){const char* t=web_title_text();u64 n=0;while(t[n])++n;sys3(SYS_TITLE,(u64)t,n,0);}
// ret: bit 0 repaint, bit 1 a scroll-bar drag is going on, bit 2 call again at once (a page is loading)
static void answer(Mail* m){
 u64 r=0;if(dirty){r|=1;dirty=false;}
 if(web.thumb_drag)r|=2;
 if(web_loading())r|=4;
 m->ret=r;send_title();
}
extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;start_up();}
 switch(m->type){
  case PE_PAINT:width=int(m->a);height=int(m->b);paint_all();break;
  case PE_KEY:key_ctrl=(m->b&MOD_CTRL)!=0;key_alt=(m->b&MOD_ALT)!=0;key_shift=(m->b&MOD_SHIFT)!=0;prepare();web_key(char(m->a));answer(m);break;
  case PE_DOWN:key_shift=(m->c&MOD_SHIFT)!=0;key_ctrl=(m->c&MOD_CTRL)!=0;key_alt=(m->c&MOD_ALT)!=0;set_pointer(m->a,m->b);prepare();web_click(windows[web_window]);answer(m);break;
  case PE_MOVE:set_pointer(m->a,m->b);prepare();web_mouse(true);answer(m);break;
  case PE_UP:set_pointer(m->a,m->b);prepare();web_mouse(false);answer(m);break;
  case PE_HOVER:{set_pointer(m->a,m->b);prepare();const bool c=web_hover();answer(m);if(c)m->ret|=1;break;}
  case PE_WHEEL:prepare();web_scroll_by(-int(int64_t(m->a))*60);answer(m);break;
  case PE_OPEN:{
   prepare();
   const char* a=OPEN_PATH;
   if(a[0])web_go(a,true);
   else if(!web.address[0]){web.nback=web.nfwd=0;web_go(web_home,false);}
   answer(m);m->ret|=1;break;}
  case PE_CLOSE:prepare();web_stop();web.editing=false;answer(m);break;
  case PE_TICK:prepare();if(web_loading()){net::lookup_poll();net::http_poll();}web_tick();answer(m);break;
  case PE_CONTEXT:set_pointer(m->a,m->b);prepare();ctx_answer(web_context(windows[web_window]));break;
  case PE_COMMAND:prepare();web_context_run(int(m->a));answer(m);m->ret|=1;break;
  default:m->ret=0;break;
 }
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
