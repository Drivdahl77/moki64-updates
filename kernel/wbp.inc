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
struct WbpHost{bool program=false,capture=false,fast=false,paw=false,lens=false;uint64_t tick_at=0;int hx=-9999,hy=-9999,lx=-9999,ly=-9999;int hover_control=-1;char title[260]="Browser";};
// 0.79.0: two Browser windows. wbi says which one is meant: 0 the first, 1 the second. Each has its own program part (they are the same
// program, made for two places in memory), so one can load a page while you read in the other.
WbpHost wbs[2];int wbi=0;
#define wbh wbs[wbi]
int wbp_window(){return wbi?web2_window:web_window;}
int wbp_which(int id){return id==web2_window?1:0;}
enum WbpEv:uint64_t{WB_E_PAINT=1,WB_E_KEY=2,WB_E_HOVER=4,WB_E_DOWN=5,WB_E_MOVE=6,WB_E_UP=7,WB_E_WHEEL=8,WB_E_OPEN=9,WB_E_CLOSE=10,WB_E_TICK=11,WB_E_CONTEXT=13,WB_E_COMMAND=14};
constexpr unsigned wbp_slot=8;constexpr unsigned wbp_slots[2]={wbp_slot,userland::web2_slot};
// The kernel fetches one page and looks up one name at a time. When both windows want something the second waits here until the first
// has read its answer. `last` and the dns fields keep a window's own answer, whatever the other one is doing by then.
struct WbpNet{
 bool dns_want=false,dns_done=false,dns_found=false;uint32_t dns_addr=0;char name[256]={};
 bool want=false,read=false;uint64_t since=0;net::Url url;uint32_t to=0;uint16_t via=0;uint32_t last[6]={};
};
WbpNet wbn[2];int wbp_dns_owner=-1,wbp_net_owner=-1;
bool wbp_dns_begin(int i){
 wbn[i].dns_want=false;wbp_dns_owner=i;if(net::lookup_start(wbn[i].name))return true;
 wbp_dns_owner=-1;wbn[i].dns_done=true;return false;
}
bool wbp_net_begin(int i){
 auto& n=wbn[i];n.want=false;n.read=false;n.since=0;wbp_net_owner=i;
 ip_addr_t to;ip_addr_set_zero(&to);ip4_addr_set_u32(ip_2_ip4(&to),n.to);IP_SET_TYPE_VAL(to,IPADDR_TYPE_V4);
 if(net::http_start(to,n.url,web_buffer,sizeof web_buffer,n.via))return true;
 wbp_net_owner=-1;n.last[2]=1;return false;
}
void wbp_net_look(int i){                                               // copy how the owner's page is doing
 auto& n=wbn[i];const auto& h=net::http;
 n.last[0]=h.connected;n.last[1]=h.done;n.last[2]=h.failed;n.last[3]=h.truncated;n.last[4]=uint32_t(int32_t(h.error));n.last[5]=h.len;
 if((h.done||h.failed)&&!n.since)n.since=timer_ticks|1;
}
void wbp_net_leave(int i){                                              // window i wants nothing from the network any more
 auto& n=wbn[i];n.want=n.dns_want=false;
 if(wbp_net_owner==i){net::http_cancel();wbp_net_owner=-1;}
 if(wbp_dns_owner==i){net::lookup_abandon();wbp_dns_owner=-1;}
}
void wbp_net_turns(){
 if(wbp_dns_owner<0)for(int i=0;i<2;++i)if(wbn[i].dns_want){wbp_dns_begin(i);break;}
 if(wbp_net_owner>=0&&wbn[1-wbp_net_owner].want){
  auto& n=wbn[wbp_net_owner];wbp_net_look(wbp_net_owner);
  if(n.since&&(n.read||n.last[2]||timer_ticks-n.since>500))wbp_net_owner=-1;   // it has its answer (or has not asked for it in 5 seconds)
 }
 if(wbp_net_owner<0)for(int i=0;i<2;++i)if(wbn[i].want){wbp_net_begin(i);break;}
}
char wbp_pending[1024]={};int wbp_pending_to=-1;                         // a link to open in the other window (call 106)
bool wbp_syscall(uint64_t* r){
 const uint64_t n=r[14];const int me=unsigned(userland::cur-userland::procs)==wbp_slots[1]?1:0;WbpNet& my=wbn[me];
 if(n==10){r[14]=timer_ticks;return true;}
 if(n==14){char t[260];uint64_t len=r[10]>sizeof t-1?sizeof t-1:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}t[len]=0;if(!jfs::same(t,wbs[me].title)){copystr(wbs[me].title,t,sizeof wbs[me].title);dirty=true;}r[14]=0;return true;}
 if(n==13){r[14]=0;return true;}                                        // quit: the Browser stays loaded
 if(n==7){const uint64_t len=r[10]>clip_text_max?clip_text_max:r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}clip_put(-1,reinterpret_cast<const char*>(r[9]),uint32_t(len));r[14]=0;return true;}   // clip_put: 0.66.30 (the Browser's Copy commands)
 if(n==56){r[14]=uint64_t(net::started?1:0)|(net::link_up()?2:0)|(net::has_address()?4:0)|(uint64_t(::net_https_port())<<16);return true;}
 if(n==57){
  char name[256];uint64_t len=sizeof name-1;
  if(!userland::from_user(name,r[9],len>256?256:len)){r[14]=~0ull;return true;}
  name[sizeof name-1]=0;copystr(my.name,name,sizeof my.name);my.dns_done=my.dns_found=false;my.dns_addr=0;
  if(wbp_dns_owner>=0&&wbp_dns_owner!=me){my.dns_want=true;r[14]=0;return true;}
  r[14]=wbp_dns_begin(me)?0:~0ull;return true;}
 if(n==58){
  if(!userland::in_program(r[9],12)||(r[9]&3)){r[14]=~0ull;return true;}
  if(wbp_dns_owner==me){const auto& l=net::lookup_state;my.dns_done=l.done;my.dns_found=l.found;my.dns_addr=l.found?ip4_addr_get_u32(ip_2_ip4(&l.addr)):0;if(l.done)wbp_dns_owner=-1;}
  uint32_t* o=reinterpret_cast<uint32_t*>(r[9]);o[0]=my.dns_done;o[1]=my.dns_found;o[2]=my.dns_addr;r[14]=0;return true;}
 if(n==59){my.dns_want=false;if(wbp_dns_owner==me){net::lookup_abandon();wbp_dns_owner=-1;}r[14]=0;return true;}
 if(n==60){
  if(!userland::from_user(&my.url,r[9],sizeof my.url)){r[14]=~0ull;return true;}
  my.url.host[sizeof my.url.host-1]=0;my.url.path[sizeof my.url.path-1]=0;my.to=uint32_t(r[10]);my.via=uint16_t(r[11]);for(auto& x:my.last)x=0;
  if(wbp_net_owner>=0&&wbp_net_owner!=me){my.want=true;r[14]=0;return true;}
  r[14]=wbp_net_begin(me)?0:~0ull;return true;}
 if(n==61){
  if(!userland::in_program(r[9],24)||(r[9]&3)){r[14]=~0ull;return true;}
  if(wbp_net_owner==me)wbp_net_look(me);
  uint32_t* o=reinterpret_cast<uint32_t*>(r[9]);for(int i=0;i<6;++i)o[i]=my.last[i];r[14]=0;return true;}
 if(n==62){
  uint64_t len=wbp_net_owner==me?net::http.len:0;if(len>r[10])len=r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}
  uint8_t* d=reinterpret_cast<uint8_t*>(r[9]);for(uint64_t i=0;i<len;++i)d[i]=web_buffer[i];if(wbp_net_owner==me&&net::http.done)my.read=true;r[14]=len;return true;}
 if(n==106){                                                              // open this address in the other window (the desktop does it in wbp_tick)
  uint64_t len=r[10]>sizeof wbp_pending-1?sizeof wbp_pending-1:r[10];if(!userland::from_user(wbp_pending,r[9],len)){r[14]=~0ull;return true;}
  wbp_pending[len]=0;wbp_pending_to=1-me;r[14]=0;return true;}
 if(n==63){my.want=false;if(wbp_net_owner==me){wbp_net_look(me);net::http_cancel();wbp_net_owner=-1;}r[14]=0;return true;}
 return false;
}
// 0.98.0: words typed in the address box are searched for. The source of the finished Browser is lost, but its web_go writes "BROWSER: go " and then
// the address to the log, and only after that looks at the address, in the same 1024 bytes on its stack. So here plain words are
// changed into the address of the search (include/websearch.hpp), and the Browser opens that.
bool wbp_goes[2]={};
void wbp_heard(uint64_t at,uint64_t length,const char* text){
 const unsigned slot=unsigned(userland::cur-userland::procs);if(slot!=wbp_slots[0]&&slot!=wbp_slots[1])return;
 const int me=slot==wbp_slots[1]?1:0;
 if(jfs::same(text,"BROWSER: go ")){wbp_goes[me]=true;return;}
 if(!wbp_goes[me])return;
 wbp_goes[me]=false;
 char t[300],to[960];if(!length||length>=sizeof t||!userland::in_program(at,1024)||!userland::from_user(t,at,length))return;
 t[length]=0;if(!websearch::is_words(t)||!websearch::address(t,to,sizeof to))return;
 char* d=reinterpret_cast<char*>(at);unsigned i=0;for(;to[i];++i)d[i]=to[i];d[i]=0;
 log("BROWSER: searching: ");log(to);log("\n");
}
bool wbp_gui_call(uint64_t* r){
 if(wbp_syscall(r))return true;
 const uint64_t n=r[14];
 if((n>=3&&n<=6)||n==8||n==9||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);
 return false;
}
bool wbp_on(int id){return id==web_window?wbs[0].program:id==web2_window?wbs[1].program:wbs[0].program||wbs[1].program;}   // -1: either
bool wbp_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!wbh.program)return false;
 userland::select(wbp_slots[wbi]);
 if(!userland::call(type,a,b,c)){
  log("BROWSER: the program stopped; the Browser window shows that it is not running\n");
  wbh.program=false;wbh.capture=false;wbh.fast=false;wbp_net_leave(wbi);dirty=true;return false;
 }
 if(type==WB_E_PAINT)return true;
 const uint64_t ret=userland::mail()->ret;
 if(type!=WB_E_HOVER&&(ret&1))dirty=true;
 wbh.fast=(ret&4)!=0;
 if(type==WB_E_DOWN||type==WB_E_MOVE)wbh.capture=(ret&2)!=0;
 return true;
}
// The second window's program: C:\\APPS\\BROWSER2.APP, else made from the built-in Browser. The two differ in some 6000 places (the addresses
// inside them); apps/finished/BROWSER2.DIF lists those: how many, the size, check numbers of both, then (place << 8 | byte) for each.
const uint8_t* wbp_second_image(size_t& size){
 uint32_t h[4];__builtin_memcpy(h,app_browser2_dif_start,16);size=size_t(app_browser_end-app_browser_start);
 if(size!=h[1]||size>sizeof update_scratch||size_t(app_browser2_dif_end-app_browser2_dif_start)!=16+size_t(h[0])*4||parts::crc32(app_browser_start,uint32_t(size))!=h[2])return nullptr;
 __builtin_memcpy(update_scratch,app_browser_start,size);
 for(uint32_t i=0;i<h[0];++i){uint32_t d;__builtin_memcpy(&d,app_browser2_dif_start+16+i*4,4);if((d>>8)>=size)return nullptr;update_scratch[d>>8]=uint8_t(d);}
 return parts::crc32(update_scratch,uint32_t(size))==h[3]?update_scratch:nullptr;
}
bool wbp_load(){
 userland::select(wbp_slots[wbi]);
 if(wbh.program&&userland::procs[wbp_slots[wbi]].resident)return true;
 wbh.program=false;
 size_t fsize=0;const uint8_t* img=userland::file_image(wbi?"C:\\APPS\\BROWSER2.APP":"C:\\APPS\\BROWSER.APP",fsize);bool from_file=img!=nullptr;
 const auto own=[&]{if(wbi)img=wbp_second_image(fsize);else{img=app_browser_start;fsize=size_t(app_browser_end-app_browser_start);}};
 if(!img){own();if(!img)return false;}
 if(from_file&&!userland::load(img,fsize)){log("BROWSER: C:\\APPS\\BROWSER.APP (or BROWSER2.APP) did not load; using the built-in copy\n");from_file=false;own();if(!img)return false;}
 if(!from_file&&!userland::load(img,fsize))return false;
 if(wbi)log("BROWSER: the second window is loaded\n");else log(from_file?"BROWSER PROGRAM LOADED FROM C:\\APPS\\BROWSER.APP\n":"BROWSER PROGRAM LOADED FROM THE BUILT-IN COPY\n");
 userland::procs[wbp_slots[wbi]].gui_call=&wbp_gui_call;userland::on_log=&wbp_heard;wbp_goes[wbi]=false;wbh.program=true;wbh.capture=false;wbh.fast=false;wbh.tick_at=0;copystr(wbh.title,"Browser",sizeof wbh.title);
 return true;
}
// Opens the Browser window with the program and shows `address` (nothing: the home page the first time). False: use the built-in Browser.
bool wbp_open(const char* address){                                       // in the window wbi says
 if(!wbp_load())return false;
 menu=false;auto& w=windows[wbp_window()];
 if(!w.open){w.open=true;log("BROWSER: opened\n");}
 w.hidden=false;fit(w);focus_window(wbp_window());dirty=true;
 char* where=reinterpret_cast<char*>(userland::cur->mail_addr+0x800);
 if(address&&address[0])copystr(where,address,1024);else where[0]=0;
 return wbp_call(WB_E_OPEN);
}
bool wbp_launch(const char* address){wbi=0;return wbp_open(address);}
// An address from elsewhere (My Network, Ruth): show it in the open Browser.
void wbp_go(const char* address){
 wbi=0;if(!wbh.program)return;
 userland::select(wbp_slots[wbi]);
 char* where=reinterpret_cast<char*>(userland::cur->mail_addr+0x800);copystr(where,address,1024);
 wbp_call(WB_E_OPEN);
}
void wbp_close(int id){
 wbi=wbp_which(id);wbp_call(WB_E_CLOSE);wbp_net_leave(wbi);
 auto& w=windows[wbp_window()];w.open=false;w.hidden=false;wbh.capture=false;
 focus_visible_window();log("BROWSER: closed\n");dirty=true;
}
void wbp_paint(const Window& w){
 wbi=wbp_which(int(&w-windows));
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 wbp_call(WB_E_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
uint64_t wbp_mods(){return (key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);}
void wbp_key(char c){
 wbi=wbp_which(focus);
 if(key_ctrl&&!key_alt&&(c==14||c=='n'||c=='N')){wbi=1-wbi;if(!wbp_open(nullptr))show_dialog("Browser","The other Browser window could not open.");return;}   // Ctrl+N: the other window
 wbp_call(WB_E_KEY,uint64_t(uint8_t(c)),wbp_mods());}
void wbp_press(const Window& w){wbi=wbp_which(int(&w-windows));wbh.lx=pointer_x;wbh.ly=pointer_y;wbp_call(WB_E_DOWN,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),wbp_mods());}
bool wbp_mouse_active(){return wbs[0].capture||wbs[1].capture;}
void wbp_mouse(bool held){
 wbi=wbs[1].capture?1:0;auto& w=windows[wbp_window()];
 if(!w.open){wbh.capture=false;return;}
 if(held){
  if(pointer_x==wbh.lx&&pointer_y==wbh.ly)return;
  wbh.lx=pointer_x;wbh.ly=pointer_y;
  wbp_call(WB_E_MOVE,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));return;
 }
 wbp_call(WB_E_UP,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));wbh.capture=false;
}
void wbp_wheel(int ticks){const int at=window_at_pointer();if(at!=web_window&&at!=web2_window)return;wbi=wbp_which(at);wbp_call(WB_E_WHEEL,uint64_t(int64_t(ticks)));}
bool wbp_hover_one(){
 auto& w=windows[wbp_window()];
 const int ctl=tu_control_under_pointer(wbp_window());bool changed=ctl!=wbh.hover_control;wbh.hover_control=ctl;
 if(w.open&&!w.hidden&&window_at_pointer()==wbp_window()&&(pointer_x!=wbh.hx||pointer_y!=wbh.hy)){
  wbh.hx=pointer_x;wbh.hy=pointer_y;
  if(wbp_call(WB_E_HOVER,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)))) {
   const uint64_t ret=userland::mail()->ret;if(ret&1)changed=true;wbh.paw=(ret&8)!=0;wbh.lens=(ret&16)!=0;}      // 0.84.0: as in 0.71.66: over a link the pointer is a paw, over a print preview a magnifying glass
 }
 if(!wbh.program||!w.open||w.hidden||window_at_pointer()!=wbp_window())wbh.paw=wbh.lens=false;
 if(menu||file_menu||file_dialog!=FileDialog::None||ctl>=0)wbh.paw=false;
 return changed;
}
bool wbp_hover(){
 wbi=0;bool c=wbp_hover_one();wbi=1;if(wbp_hover_one())c=true;wbi=0;
 const unsigned p=wbs[0].paw||wbs[1].paw?pointer_paw_bits|2u:pointer_paw_bits&~2u,l=wbs[0].lens||wbs[1].lens?pointer_lens_bits|4u:pointer_lens_bits&~4u;
 if(p!=pointer_paw_bits||l!=pointer_lens_bits){pointer_paw_bits=p;pointer_lens_bits=l;c=true;}
 return c;
}
// Every pass of the desktop loop: a page that is loading is stepped along at once, otherwise now and then.
void wbp_tick_one(){
 if(!wbh.program)return;
 if(!wbh.fast&&timer_ticks-wbh.tick_at<12)return;
 wbh.tick_at=timer_ticks;
 wbp_call(WB_E_TICK);
}
void wbp_tick(){
 wbp_net_turns();for(wbi=0;wbi<2;++wbi)wbp_tick_one();wbi=0;
 if(wbp_pending_to>=0){
  wbi=wbp_pending_to;wbp_pending_to=-1;static char a[1024];copystr(a,wbp_pending,sizeof a);
  if(!wbp_open(a))show_dialog("Browser","The other Browser window could not open.");
 }
}
int wbp_menu_of=0;                                                       // whose right-click menu is showing
void wbp_command(int cmd){wbi=wbp_menu_of;wbp_call(WB_E_COMMAND,uint64_t(cmd));}
bool wbp_context(const Window& w){wbi=wbp_menu_of=wbp_which(int(&w-windows));return program_context(CTX_WEB,[](uint64_t t,uint64_t a,uint64_t b,uint64_t c){return wbp_call(t,a,b,c);},wbh.program,w);}
const char* wbp_title(int id){return wbs[wbp_which(id)].title;}
void wbp_frame(const Window& w){wbi=wbp_which(int(&w-windows));tu_paint_frame(w,wbp_window(),wbh.title,web_icon_16,wbh.hover_control);}
#undef wbh
#endif
