// MOKI 64 0.66.30: My Network as a program outside the kernel (apps/user/lan_app.cpp, installed as C:\APPS\NETWORK.APP; the eleventh program
// slot). The program is the window and the list of devices (the same code as kernel/lan.inc, built with LAN_PROGRAM). The scanner itself
// (include/netscan.hpp: pings, port knocks, names) stays in the kernel because it needs the network card; the program asks about it:
//   70 lan_info(out u32[8]): running, phase, progress, found, took ms, network card there, has an address, may scan (Operator or Admin)
//   71 lan_start(text) -> 0, or 1 not an address, 2 no card, 3 no address yet, 4 could not start     72 lan_stop()
//   73 lan_hosts(buf,max) -> how many devices were found (scan::Host each, include/netscan_types.hpp)
//   74 lan_text(which,buf,cap): 0 the home network's address, 1 the scanner's status line     75 lan_web(address): open it in the Browser
//   7 clip_put(text,length)
// If the program cannot be loaded or stops, the built-in window (kernel/lan.inc) takes over.
// Included inside namespace gui by kernel/desktop.inc, after fmp.inc.
#ifdef MOKI_USERLAND
struct LanpHost{bool program=false,failed=false,web_wanted=false;uint64_t tick_at=0;char web[80]{};};
LanpHost lph;
enum LanpEv:uint64_t{LN_E_PAINT=1,LN_E_KEY=2,LN_E_CLICK=3,LN_E_WHEEL=8,LN_E_OPEN=9,LN_E_CLOSE=10,LN_E_TICK=11,LN_E_CONTEXT=13,LN_E_COMMAND=14};
constexpr unsigned lanp_slot=10;
bool lanp_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==10){r[14]=timer_ticks;return true;}
 if(n==14||n==13){r[14]=0;return true;}
 if(n==7){const uint64_t len=r[10]>clip_text_max?clip_text_max:r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}clip_put(-1,reinterpret_cast<const char*>(r[9]),uint32_t(len));r[14]=0;return true;}
 if(n==70){
  if(!userland::in_program(r[9],32)||(r[9]&3)){r[14]=~0ull;return true;}
  uint32_t* o=reinterpret_cast<uint32_t*>(r[9]);
  o[0]=::netscan.running();o[1]=uint32_t(::netscan.phase);o[2]=uint32_t(::netscan.progress());o[3]=uint32_t(::netscan.found());o[4]=::netscan.took;
  o[5]=net::started;o[6]=net::has_address();o[7]=accounts_can(accounts::Level::Operator);r[14]=0;return true;}
 if(n==71){
  if(!accounts_can(accounts::Level::Operator)){r[14]=4;return true;}
  char t[48];uint64_t len=sizeof t-1;if(!userland::from_user(t,r[9],len)){r[14]=4;return true;}t[sizeof t-1]=0;
  if(t[0]){uint32_t ip;int p;if(!scan::parse_net(t,ip,p)){r[14]=1;return true;}}
  if(!net::started){r[14]=2;return true;}
  if(!net::has_address()){r[14]=3;return true;}
  if(!::netscan.start(t,::net_own_ip(),::netscan_buffer,sizeof ::netscan_buffer)){r[14]=4;return true;}
  log("MY NETWORK: scan ");log(t[0]?t:"(looking for the home network)");log("\n");r[14]=0;return true;}
 if(n==72){::netscan.stop();r[14]=0;return true;}
 if(n==73){
  const uint64_t max=r[10]>scan::Scanner::max_hosts?scan::Scanner::max_hosts:r[10];
  if(!userland::in_program(r[9],max*sizeof(scan::Host))||(r[9]&7)){r[14]=~0ull;return true;}
  scan::Host* o=reinterpret_cast<scan::Host*>(r[9]);uint64_t k=0;
  for(int i=0;i<::netscan.count&&k<max;++i)if(::netscan.hosts[i].alive)o[k++]=::netscan.hosts[i];
  r[14]=k;return true;}
 if(n==74){
  const uint64_t cap=r[11];if(cap<2||!userland::in_program(r[10],cap)){r[14]=~0ull;return true;}
  char* d=reinterpret_cast<char*>(r[10]);char t[160];t[0]=0;
  if(r[9]==0)::net_default_lan(t,sizeof t);else copystr(t,::netscan.status,sizeof t);
  uint64_t i=0;for(;t[i]&&i+1<cap;++i)d[i]=t[i];d[i]=0;r[14]=i;return true;}
 if(n==75){
  char t[80];if(!userland::from_user(t,r[9],sizeof t)){r[14]=~0ull;return true;}t[sizeof t-1]=0;
  copystr(lph.web,t,sizeof lph.web);lph.web_wanted=true;r[14]=0;return true;}   // opened once the program has answered (a program cannot be called inside another's call)
 return false;
}
bool lanp_gui_call(uint64_t* r){
 if(lanp_syscall(r))return true;
 const uint64_t n=r[14];
 if((n>=3&&n<=6)||n==8||n==9||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);
 return false;
}
bool lanp_on(){return lph.program;}
bool lanp_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!lph.program)return false;
 userland::select(lanp_slot);
 if(!userland::call(type,a,b,c)){
  log("MY NETWORK: the program stopped; the My Network window shows that it is not running\n");
  lph.program=false;lph.failed=true;dirty=true;return false;
 }
 if(type!=LN_E_PAINT&&type!=LN_E_TICK)dirty=true;
 if(type==LN_E_TICK&&(userland::mail()->ret&1))dirty=true;
 if(lph.web_wanted){lph.web_wanted=false;char a2[80];copystr(a2,lph.web,sizeof a2);web_launch();web_go(a2,true,-1);}
 return true;
}
bool lanp_load(){
 userland::select(lanp_slot);
 if(lph.program&&userland::procs[lanp_slot].resident)return true;
 lph.program=false;
 size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\NETWORK.APP",fsize);bool from_file=img!=nullptr;
 if(!img){img=app_lan_start;fsize=size_t(app_lan_end-app_lan_start);}
 if(from_file&&!userland::load(img,fsize)){log("MY NETWORK: C:\\APPS\\NETWORK.APP did not load; using the built-in copy\n");from_file=false;img=app_lan_start;fsize=size_t(app_lan_end-app_lan_start);}
 if(!from_file&&!userland::load(img,fsize))return false;
 say(from_file?"MY NETWORK PROGRAM LOADED FROM C:\\APPS\\NETWORK.APP\n":"MY NETWORK PROGRAM LOADED FROM THE BUILT-IN COPY (TYPE APP INSTALL TO PUT IT IN C:\\APPS)\n");
 userland::procs[lanp_slot].gui_call=&lanp_gui_call;lph.program=true;lph.tick_at=0;
 return true;
}
// True when My Network is the program (loaded the first time it is wanted).
bool lanp_use(){
 if(lph.program)return true;
 if(lph.failed)return false;
 if(!lanp_load()){lph.failed=true;return false;}
 return true;
}
// The window has been asked for: open it and let the program set itself up.
void lanp_launch_done(){
 menu=false;auto& w=windows[lan_window];
 if(!w.open){w.open=true;w.hidden=false;log("MY NETWORK: opened\n");}
 fit(w);focus_window(lan_window);dirty=true;
 lanp_call(LN_E_OPEN);
}
void lanp_close(){
 lanp_call(LN_E_CLOSE);
 auto& w=windows[lan_window];w.open=false;w.hidden=false;focus_visible_window();log("MY NETWORK: closed\n");dirty=true;
}
void lanp_paint(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 lanp_call(LN_E_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
uint64_t lanp_mods(){return (key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);}
void lanp_key(char c){lanp_call(LN_E_KEY,uint64_t(uint8_t(c)),lanp_mods());}
void lanp_click(const Window& w){lanp_call(LN_E_CLICK,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));}
void lanp_wheel(int ticks){lanp_call(LN_E_WHEEL,uint64_t(int64_t(ticks)));}
void lanp_blur(){lanp_call(LN_E_COMMAND,100);}
void lanp_command(int cmd){lanp_call(LN_E_COMMAND,uint64_t(cmd));}
bool lanp_hover(){
 auto& w=windows[lan_window];
 const int now=tu_control_under_pointer(lan_window);
 (void)w;if(now!=lan.hover_control){lan.hover_control=now;return true;}return false;
}
void lanp_tick(){
 const auto& w=windows[lan_window];
 if(!lph.program||!w.open||w.hidden)return;
 if(timer_ticks-lph.tick_at<12)return;
 lph.tick_at=timer_ticks;
 lanp_call(LN_E_TICK);
}
bool lanp_context(const Window& w){return program_context(CTX_LAN,[](uint64_t t,uint64_t a,uint64_t b,uint64_t c){return lanp_call(t,a,b,c);},lph.program,w);}
#else
bool lanp_on(){return false;}
bool lanp_use(){return false;}
void lanp_launch_done(){}
void lanp_close(){}
void lanp_paint(const Window&){}
void lanp_key(char){}
void lanp_click(const Window&){}
void lanp_wheel(int){}
bool lanp_hover(){return false;}
void lanp_tick(){}
bool lanp_context(const Window&){return false;}
void lanp_blur(){}
void lanp_command(int){}
#endif
