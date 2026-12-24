// MOKI 64 0.66.28: the Browser as a program outside the kernel (apps/user/web_app.cpp, installed as C:\APPS\BROWSER.APP; the ninth
// program slot). The page engine (include/html.hpp), the window, the address box, history and the right-click menu are the program.
// The network stays in the kernel (the network card and lwIP); the program asks for it through calls 56 to 63:
//   56 net_info() -> started | link_up<<1 | has_address<<2 | https_helper_port<<16
//   57 dns_start(name) 0/~0     58 dns_poll(out{u32 done,found,addr}) 0     59 dns_abandon()
//   60 http_start(Url*,addr,via_port) 0/~0 (the page is collected in the kernel's page buffer, 4 MB)
//   61 http_poll(out{u32 connected,done,failed,truncated,error,len})     62 http_read(buf,cap) -> bytes copied     63 http_cancel()
// If the program cannot be loaded the Browser window shows that it is not running.
// Included inside namespace gui by kernel/desktop.inc, after plp.inc, before web.inc's callers need it.
#ifdef MOKI_USERLAND
struct WbpHost{bool program=false,capture=false,fast=false;uint64_t tick_at=0;int hx=-9999,hy=-9999,lx=-9999,ly=-9999;int hover_control=-1;char title[260]="Browser";};
WbpHost wbh;
enum WbpEv:uint64_t{WB_E_PAINT=1,WB_E_KEY=2,WB_E_HOVER=4,WB_E_DOWN=5,WB_E_MOVE=6,WB_E_UP=7,WB_E_WHEEL=8,WB_E_OPEN=9,WB_E_CLOSE=10,WB_E_TICK=11,WB_E_CONTEXT=13,WB_E_COMMAND=14};
constexpr unsigned wbp_slot=8;
bool wbp_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==10){r[14]=timer_ticks;return true;}
 if(n==14){char t[260];uint64_t len=r[10]>sizeof t-1?sizeof t-1:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}t[len]=0;if(!jfs::same(t,wbh.title)){copystr(wbh.title,t,sizeof wbh.title);dirty=true;}r[14]=0;return true;}
 if(n==13){r[14]=0;return true;}                                        // quit: the Browser stays loaded
 if(n==7){const uint64_t len=r[10]>clip_text_max?clip_text_max:r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}clip_put(-1,reinterpret_cast<const char*>(r[9]),uint32_t(len));r[14]=0;return true;}   // clip_put: 0.66.30 (the Browser's Copy commands)
 if(n==56){r[14]=uint64_t(net::started?1:0)|(net::link_up()?2:0)|(net::has_address()?4:0)|(uint64_t(::net_https_port())<<16);return true;}
 if(n==57){
  char name[256];uint64_t len=sizeof name-1;
  if(!userland::from_user(name,r[9],len>256?256:len)){r[14]=~0ull;return true;}
  name[sizeof name-1]=0;r[14]=net::lookup_start(name)?0:~0ull;return true;}
 if(n==58){
  if(!userland::in_program(r[9],12)||(r[9]&3)){r[14]=~0ull;return true;}
  uint32_t* o=reinterpret_cast<uint32_t*>(r[9]);const auto& l=net::lookup_state;
  o[0]=l.done;o[1]=l.found;o[2]=l.found?ip4_addr_get_u32(ip_2_ip4(&l.addr)):0;r[14]=0;return true;}
 if(n==59){net::lookup_abandon();r[14]=0;return true;}
 if(n==60){
  static net::Url url;
  if(!userland::from_user(&url,r[9],sizeof url)){r[14]=~0ull;return true;}
  url.host[sizeof url.host-1]=0;url.path[sizeof url.path-1]=0;
  ip_addr_t to;ip_addr_set_zero(&to);ip4_addr_set_u32(ip_2_ip4(&to),uint32_t(r[10]));IP_SET_TYPE_VAL(to,IPADDR_TYPE_V4);
  r[14]=net::http_start(to,url,web_buffer,sizeof web_buffer,uint16_t(r[11]))?0:~0ull;return true;}
 if(n==61){
  if(!userland::in_program(r[9],24)||(r[9]&3)){r[14]=~0ull;return true;}
  uint32_t* o=reinterpret_cast<uint32_t*>(r[9]);const auto& h=net::http;
  o[0]=h.connected;o[1]=h.done;o[2]=h.failed;o[3]=h.truncated;o[4]=uint32_t(int32_t(h.error));o[5]=h.len;r[14]=0;return true;}
 if(n==62){
  uint64_t len=net::http.len;if(len>r[10])len=r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}
  uint8_t* d=reinterpret_cast<uint8_t*>(r[9]);for(uint64_t i=0;i<len;++i)d[i]=web_buffer[i];r[14]=len;return true;}
 if(n==106){r[14]=~0ull;return true;}                                   // open this address in the second Browser: there is none yet
 if(n==63){net::http_cancel();r[14]=0;return true;}
 return false;
}
bool wbp_gui_call(uint64_t* r){
 if(wbp_syscall(r))return true;
 const uint64_t n=r[14];
 if((n>=3&&n<=6)||n==8||n==9||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);
 return false;
}
bool wbp_on(){return wbh.program;}
bool wbp_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!wbh.program)return false;
 userland::select(wbp_slot);
 if(!userland::call(type,a,b,c)){
  log("BROWSER: the program stopped; the Browser window shows that it is not running\n");
  wbh.program=false;wbh.capture=false;wbh.fast=false;net::http_cancel();dirty=true;return false;
 }
 if(type==WB_E_PAINT)return true;
 const uint64_t ret=userland::mail()->ret;
 if(type!=WB_E_HOVER&&(ret&1))dirty=true;
 wbh.fast=(ret&4)!=0;
 if(type==WB_E_DOWN||type==WB_E_MOVE)wbh.capture=(ret&2)!=0;
 return true;
}
bool wbp_load(){
 userland::select(wbp_slot);
 if(wbh.program&&userland::procs[wbp_slot].resident)return true;
 wbh.program=false;
 size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\BROWSER.APP",fsize);bool from_file=img!=nullptr;
 if(!img){img=app_browser_start;fsize=size_t(app_browser_end-app_browser_start);}
 if(from_file&&!userland::load(img,fsize)){log("BROWSER: C:\\APPS\\BROWSER.APP did not load; using the built-in copy\n");from_file=false;img=app_browser_start;fsize=size_t(app_browser_end-app_browser_start);}
 if(!from_file&&!userland::load(img,fsize))return false;
 say(from_file?"BROWSER PROGRAM LOADED FROM C:\\APPS\\BROWSER.APP\n":"BROWSER PROGRAM LOADED FROM THE BUILT-IN COPY (TYPE APP INSTALL TO PUT IT IN C:\\APPS)\n");
 userland::procs[wbp_slot].gui_call=&wbp_gui_call;wbh.program=true;wbh.capture=false;wbh.fast=false;wbh.tick_at=0;copystr(wbh.title,"Browser",sizeof wbh.title);
 return true;
}
// Opens the Browser window with the program and shows `address` (nothing: the home page the first time). False: use the built-in Browser.
bool wbp_launch(const char* address){
 if(!wbp_load())return false;
 menu=false;auto& w=windows[web_window];
 if(!w.open){w.open=true;w.hidden=false;log("BROWSER: opened\n");}
 fit(w);focus_window(web_window);dirty=true;
 char* where=reinterpret_cast<char*>(userland::cur->mail_addr+0x800);
 if(address&&address[0])copystr(where,address,1024);else where[0]=0;
 return wbp_call(WB_E_OPEN);
}
// An address from elsewhere (My Network, Ruth): show it in the open Browser.
void wbp_go(const char* address){
 if(!wbh.program)return;
 userland::select(wbp_slot);
 char* where=reinterpret_cast<char*>(userland::cur->mail_addr+0x800);copystr(where,address,1024);
 wbp_call(WB_E_OPEN);
}
void wbp_close(){
 wbp_call(WB_E_CLOSE);
 auto& w=windows[web_window];w.open=false;w.hidden=false;wbh.capture=false;
 focus_visible_window();log("BROWSER: closed\n");dirty=true;
}
void wbp_paint(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 wbp_call(WB_E_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
uint64_t wbp_mods(){return (key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);}
void wbp_key(char c){wbp_call(WB_E_KEY,uint64_t(uint8_t(c)),wbp_mods());}
void wbp_press(const Window& w){wbh.lx=pointer_x;wbh.ly=pointer_y;wbp_call(WB_E_DOWN,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),wbp_mods());}
bool wbp_mouse_active(){return wbh.capture;}
void wbp_mouse(bool held){
 auto& w=windows[web_window];
 if(!w.open){wbh.capture=false;return;}
 if(held){
  if(pointer_x==wbh.lx&&pointer_y==wbh.ly)return;
  wbh.lx=pointer_x;wbh.ly=pointer_y;
  wbp_call(WB_E_MOVE,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));return;
 }
 wbp_call(WB_E_UP,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));wbh.capture=false;
}
void wbp_wheel(int ticks){wbp_call(WB_E_WHEEL,uint64_t(int64_t(ticks)));}
bool wbp_hover(){
 auto& w=windows[web_window];
 const int ctl=tu_control_under_pointer(web_window);bool changed=ctl!=wbh.hover_control;wbh.hover_control=ctl;
 if(w.open&&!w.hidden&&window_at_pointer()==web_window&&(pointer_x!=wbh.hx||pointer_y!=wbh.hy)){
  wbh.hx=pointer_x;wbh.hy=pointer_y;
  if(wbp_call(WB_E_HOVER,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)))&&(userland::mail()->ret&1))changed=true;
 }
 return changed;
}
// Every pass of the desktop loop: a page that is loading is stepped along at once, otherwise now and then.
void wbp_tick(){
 if(!wbh.program)return;
 if(!wbh.fast&&timer_ticks-wbh.tick_at<12)return;
 wbh.tick_at=timer_ticks;
 wbp_call(WB_E_TICK);
}
void wbp_command(int cmd){wbp_call(WB_E_COMMAND,uint64_t(cmd));}
bool wbp_context(const Window& w){return program_context(CTX_WEB,[](uint64_t t,uint64_t a,uint64_t b,uint64_t c){return wbp_call(t,a,b,c);},wbh.program,w);}
const char* wbp_title(){return wbh.title;}
void wbp_frame(const Window& w){tu_paint_frame(w,web_window,wbh.title,web_icon_16,wbh.hover_control);}
#endif
