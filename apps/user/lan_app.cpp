// MOKI 64 0.66.30: My Network as a program outside the kernel (installed as C:\APPS\NETWORK.APP; the eleventh program slot).
// It is the very same window code the kernel has (kernel/lan.inc, compiled with LAN_PROGRAM). The scanner stays in the kernel
// (it needs the network card): the program starts and stops it and fetches the list of devices (calls 70 to 75).
#define LAN_PROGRAM 1
#include "ws_shim.hpp"
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(11ull<<39)+0x10000000ull,"My Network lives in slot 11: its mail page is 256 MB above 11<<39");
#endif
#include "../../include/netscan_types.hpp"
enum {SYS_LAN_INFO=70,SYS_LAN_START=71,SYS_LAN_STOP=72,SYS_LAN_HOSTS=73,SYS_LAN_TEXT=74,SYS_LAN_WEB=75};
constexpr int lan_window=7,panel=0;
enum {CTX_LAN=6};
namespace accounts{enum class Level{Operator};}
static bool can_scan=false;
static bool accounts_can(accounts::Level){return can_scan;}
bool print_busy(){return false;}bool print_room(){return !print_busy();}
void print_start(){}void print_preview(){}
bool tu_update_hover_control(){return false;}
int tu_control_under_pointer(int){return -1;}
static void fit(Window&){}
static uint32_t sys_now(){return uint32_t(sys3(SYS_TICKS,0,0,0)*10);}
static void ws_rich_push(uint32_t){}
static void ws_rich_pull(){}
#define WS_RICH_PUSH(n) ws_rich_push(n)
#define WS_RICH_PULL() ws_rich_pull()
namespace scan{struct Scanner{static constexpr int max_hosts=254;static const char* label(const Host& h){return host_label(h);}};}
// What kernel/lan.inc reads from the scanner: a copy of what the kernel has found.
struct NetscanShim{
 scan::Phase phase=scan::P_IDLE;int count=0;scan::Host hosts[254];char status[120]{};uint32_t took=0;int prog=0,nfound=0;bool is_running=false;
 bool running()const{return is_running;}int progress()const{return prog;}int found()const{return nfound;}
};
NetscanShim netscan;
#include "../../kernel/tuey.inc"
void tu_paint_frame(const Window&,int,const char*,const uint8_t*,int,bool=false){}
#include "../../kernel/lan.inc"
// ---- the calls ---------------------------------------------------------------------------------------------
void lan_sync(bool hosts){
 uint32_t o[8]={0,0,0,0,0,0,0,0};
 if(sys3(SYS_LAN_INFO,(u64)o,0,0)!=0)return;
 ::netscan.is_running=o[0]!=0;::netscan.phase=scan::Phase(o[1]);::netscan.prog=int(o[2]);::netscan.nfound=int(o[3]);::netscan.took=o[4];can_scan=o[7]!=0;
 if(!::netscan.is_running)sys3(SYS_LAN_TEXT,1,(u64)::netscan.status,sizeof ::netscan.status);else ::netscan.status[0]=0;
 if(hosts){const u64 n=sys3(SYS_LAN_HOSTS,(u64)::netscan.hosts,254,0);::netscan.count=n>254?0:int(n);}
}
unsigned long lan_sys_start(const char* text){char t[48];copystr(t,text,sizeof t);return (unsigned long)sys3(SYS_LAN_START,(u64)t,0,0);}
void lan_sys_stop(){sys3(SYS_LAN_STOP,0,0,0);}
void lan_sys_web(const char* address){char a[80];copystr(a,address,sizeof a);sys3(SYS_LAN_WEB,(u64)a,0,0);}
// ---- the right-click menu (the commands are those of kernel/lan.inc) ----------------------------------------
static bool lan_context_prog(const Window& w){
 const LanView v=lan_view(w);
 if(!hit(v.lx,v.ly,v.lw,v.lh))return false;
 lan_blur();
 const int k=lan.top+(pointer_y-v.ly)/lan_row;
 if(k>=0&&k<lan.n)lan.sel=k;
 const scan::Host* h=lan_selected();
 ctx_clear(CTX_LAN);
 if(h){ctx_add("Open Web Page","Enter",LC_OPEN,lan_has_web(*h));ctx_add("Copy Address","",LC_COPY_ADDRESS);ctx_sep();}
 if(::netscan.running())ctx_add("Stop Scanning","Esc",LC_STOP);else ctx_add("Scan Again","F5",LC_SCAN);
 ctx_add("Copy List","",LC_COPY_LIST,lan.n>0);
 ctx_show();return true;
}
// ---- events ------------------------------------------------------------------------------------------------
static bool started=false;
static void prepare(){windows[lan_window]=Window{0,0,width,height,true,false,false};focus=lan_window;}
static void set_pointer(u64 a,u64 b){pointer_x=int(int64_t(a));pointer_y=int(int64_t(b));}
static void paint_all(){
 if(width>canvas_max_w)width=canvas_max_w;if(height>canvas_max_h)height=canvas_max_h;
 prepare();
 tu_clip={0,0,width,height};
 for(size_t i=0;i<size_t(width)*size_t(height);++i)buffer[i]=0xff000000u;
 lan_sync(false);
 paint_lan(windows[lan_window]);
 UBlit b;b.x=0;b.y=0;b.w=width;b.h=height;b.stride=unsigned(width);b.flags=0;b.pixels=(u64)buffer;
 sys5(SYS_BLIT,(u64)&b,0,0,0,0);
}
static void start_up(){
 static uint8_t font_blob[4800000];
 const u64 n=sys3(SYS_FONT_COPY,(u64)font_blob,sizeof font_blob,0);
 if(n==~0ull){sys_log("NETWORK: the fonts could not be loaded\n");sys_exit(1);}
 tfonts.blob=font_blob;
 lan_sync(true);lan_refresh_list();
 prepare();
}
extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;start_up();}
 u64 ret=0;
 switch(m->type){
  case PE_PAINT:width=int(m->a);height=int(m->b);paint_all();break;
  case PE_KEY:key_ctrl=(m->b&MOD_CTRL)!=0;key_alt=(m->b&MOD_ALT)!=0;key_shift=(m->b&MOD_SHIFT)!=0;prepare();lan_key(char(m->a));break;
  case PE_CLICK:set_pointer(m->a,m->b);prepare();lan_click(windows[lan_window]);break;
  case PE_WHEEL:{prepare();const LanView v=lan_view(windows[lan_window]);const int rows=lan_rows(v);const int t=int(int64_t(m->a));
   lan.top-=t;if(lan.top>lan.n-rows)lan.top=lan.n-rows;if(lan.top<0)lan.top=0;break;}
  case PE_OPEN:prepare();if(!lan.field.len){char d[40];d[0]=0;sys3(SYS_LAN_TEXT,0,(u64)d,sizeof d);lan.field.set(d);}lan_sync(true);lan_refresh_list();break;
  case PE_CLOSE:lan.editing=false;break;
  case PE_TICK:prepare();{const int before=lan.n,prog=lan.last_progress;lan_tick();ret=(lan.n!=before||lan.last_progress!=prog||dirty)?1:0;dirty=false;}break;
  case PE_CONTEXT:set_pointer(m->a,m->b);prepare();ctx_answer(lan_context_prog(windows[lan_window]));
#ifndef HOST_SHIM
   sys3(SYS_RETURN,0,0,0);for(;;){}
#else
   return;
#endif
  case PE_COMMAND:prepare();if(m->a==100)lan_blur();else lan_command(int(m->a));break;
  default:break;
 }
 m->ret=m->type==PE_TICK?ret:(dirty?1:0);dirty=false;
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
