#ifndef LAN_PROGRAM
#include "accounts_core.inc"
#endif
// My Network (0.22.0): a window that finds the devices on the home network and shows what
// each one is (printer, router, phone, computer, TV...). The scanning is include/netscan.hpp
// (the same one NETSCAN uses); this file is the window. Included inside namespace gui by
// kernel/desktop.inc, after web.inc (a device's web page opens in the Browser).
#ifndef LAN_PROGRAM
extern "C" const uint8_t lan_icon_48[],lan_icon_16[];
// 0.66.30: My Network can be a program (kernel/lanp.inc, apps/user/lan_app.cpp, built with LAN_PROGRAM from this same file); the kernel's functions below hand over to it when it is loaded.
bool lanp_on();bool lanp_use();void lanp_launch_done();void lanp_close();void lanp_paint(const Window& w);void lanp_key(char c);void lanp_click(const Window& w);void lanp_wheel(int ticks);bool lanp_hover();void lanp_tick();bool lanp_context(const Window& w);void lanp_blur();void lanp_command(int cmd);
#endif

constexpr int lan_toolbar=44,lan_status=24,lan_row=58,lan_sb=14;
struct LanState{
 tuey::Field field;bool editing=false,fresh=false;   // the network box
 int sel=-1,top=0;                                   // selected device (index into the list), first row shown
 int hover_control=-1;
 TuClick click{};
 char note[200];                                     // a message in the status bar
 int last_progress=-1;
 int list[scan::Scanner::max_hosts];int n=0;        // the devices found, as indexes into netscan.hosts
};
LanState lan{};

#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
struct LanView{int tx,ty,tw;int lx,ly,lw,lh;int sb_x;int sy;};
LanView lan_view(const Window& w){
 LanView v{};v.tx=w.x+4;v.ty=w.y+31;v.tw=w.w-8;
 v.lx=w.x+4;v.ly=v.ty+lan_toolbar;v.lw=w.w-8-lan_sb;v.lh=w.h-31-lan_toolbar-lan_status-4;if(v.lh<lan_row)v.lh=lan_row;
 v.sb_x=v.lx+v.lw;v.sy=v.ly+v.lh;return v;
}
TuRect lan_scan_rect(const LanView& v){return {v.tx+8,v.ty+6,96,32};}
TuRect lan_field_rect(const LanView& v){return {v.tx+8+96+104,v.ty+6,190,32};}
int lan_rows(const LanView& v){const int r=v.lh/lan_row;return r<1?1:r;}

#endif
void lan_refresh_list(){
 lan.n=0;for(int i=0;i<::netscan.count;++i)if(::netscan.hosts[i].alive)lan.list[lan.n++]=i;
 if(lan.sel>=lan.n)lan.sel=lan.n-1;
}
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
const scan::Host* lan_selected(){return lan.sel>=0&&lan.sel<lan.n?&::netscan.hosts[lan.list[lan.sel]]:nullptr;}
bool lan_has_web(const scan::Host& h){return h.open&((1u<<0)|(1u<<2));}   // port 80 or 8080

#endif
// ---- starting, stopping, opening -------------------------------------------------------------
#ifdef LAN_PROGRAM
// The program: the scanner is the kernel's (calls 70 to 75); these are the same buttons as the built-in window has.
void lan_sync(bool hosts);
unsigned long lan_sys_start(const char* text);void lan_sys_stop();void lan_sys_web(const char* address);
void lan_start(){
 if(!accounts_can(accounts::Level::Operator))return;
 lan.editing=false;
 const unsigned long r=lan_sys_start(lan.field.text);
 if(r==1)copystr(lan.note,"That is not a network address. Example: 192.168.1.0/24",sizeof lan.note);
 else if(r==2)copystr(lan.note,"No network card: MOKI 64 works with Intel e1000 cards.",sizeof lan.note);
 else if(r==3)copystr(lan.note,"MOKI 64 has no network address yet. Try again in a moment.",sizeof lan.note);
 else if(r!=0)copystr(lan.note,"Could not start the scan.",sizeof lan.note);
 if(r!=0){dirty=true;return;}
 lan.sel=-1;lan.top=0;lan.note[0]=0;lan.last_progress=-1;lan_sync(true);lan_refresh_list();
 dirty=true;
}
void lan_stop(){lan_sys_stop();lan_sync(true);lan_refresh_list();copystr(lan.note,"Stopped.",sizeof lan.note);dirty=true;}
void lan_blur(){if(lan.editing){lan.editing=false;dirty=true;}}
void lan_open_web(){
 const scan::Host* h=lan_selected();if(!h)return;
 if(!lan_has_web(*h)){copystr(lan.note,"This device has no web page to open.",sizeof lan.note);dirty=true;return;}
 char a[64]="http://";char t[16];scan::ip_text(h->ip,t);append(a,sizeof a,t);
 if(!(h->open&1u))append(a,sizeof a,":8080");
 append(a,sizeof a,"/");
 lan_sys_web(a);
}
#else
void lan_start(){
 if(!accounts_can(accounts::Level::Operator))return;
 lan.editing=false;
 char net_text[40];copystr(net_text,lan.field.text,sizeof net_text);
 if(net_text[0]){uint32_t ip;int p;if(!scan::parse_net(net_text,ip,p)){copystr(lan.note,"That is not a network address. Example: 192.168.1.0/24",sizeof lan.note);dirty=true;return;}}
 if(!net::started){copystr(lan.note,"No network card: MOKI 64 works with Intel e1000 cards.",sizeof lan.note);dirty=true;return;}
 if(!net::has_address()){copystr(lan.note,"MOKI 64 has no network address yet. Try again in a moment.",sizeof lan.note);dirty=true;return;}
 if(!::netscan.start(net_text,::net_own_ip(),::netscan_buffer,sizeof ::netscan_buffer)){copystr(lan.note,"Could not start the scan.",sizeof lan.note);dirty=true;return;}
 lan.sel=-1;lan.top=0;lan.note[0]=0;lan.last_progress=-1;lan_refresh_list();
 log("MY NETWORK: scan ");log(net_text[0]?net_text:"(looking for the home network)");log("\n");
 dirty=true;
}
#ifndef MOKI_USERLAND
void lan_stop(){::netscan.stop();lan_refresh_list();copystr(lan.note,"Stopped.",sizeof lan.note);dirty=true;}
#endif
void lan_launch(){
 if(lanp_use()){lanp_launch_done();return;}
#ifdef MOKI_USERLAND
 menu=false;show_dialog("My Network","The My Network program did not load. In the Console type APP INSTALL, then restart.");return;
#else
 menu=false;auto& w=windows[lan_window];
 if(!w.open){
  w.open=true;w.hidden=false;log("MY NETWORK: opened\n");
  if(!lan.field.len){char d[40];::net_default_lan(d,sizeof d);lan.field.set(d);}
 }
 fit(w);focus_window(lan_window);dirty=true;
#endif
}
void lan_request_close(){if(lanp_on()){lanp_close();return;}auto& w=windows[lan_window];w.open=false;w.hidden=false;lan.editing=false;focus_visible_window();log("MY NETWORK: closed\n");dirty=true;}
void lan_blur(){if(lanp_on()){lanp_blur();return;}if(lan.editing){lan.editing=false;dirty=true;}}
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
void lan_open_web(){
 const scan::Host* h=lan_selected();if(!h)return;
 if(!lan_has_web(*h)){copystr(lan.note,"This device has no web page to open.",sizeof lan.note);dirty=true;return;}
 char a[64]="http://";char t[16];scan::ip_text(h->ip,t);append(a,sizeof a,t);
 if(!(h->open&1u))append(a,sizeof a,":8080");
 append(a,sizeof a,"/");
 web_launch();web_go(a,true,-1);
}
#endif
#endif
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
// The list as text (right-click > Copy List).
uint32_t lan_list_text(char* out,uint32_t cap){
 uint32_t n=0;auto put=[&](const char* s){while(*s&&n+1<cap)out[n++]=*s++;};
 for(int k=0;k<lan.n;++k){
  const scan::Host& h=::netscan.hosts[lan.list[k]];char t[16];scan::ip_text(h.ip,t);
  put(t);put("\t");put(scan::kind_name(h.kind));put("\t");put(scan::Scanner::label(h));put("\t");
  bool first=true;for(int i=0;i<scan::port_count;++i)if(h.open&(1u<<i)){if(!first)put(", ");put(scan::ports[i].name);first=false;}
  put("\n");
 }
 return n;
}
#endif
#ifdef LAN_PROGRAM
void lan_tick(){
 lan_sync(false);
 const int p=::netscan.progress();
 if(p!=lan.last_progress||::netscan.found()!=lan.n){lan.last_progress=p;lan_sync(true);lan_refresh_list();dirty=true;}
 else if(!::netscan.running()&&lan.last_progress!=100){lan.last_progress=100;lan_sync(true);lan_refresh_list();dirty=true;}
}
#else
void lan_scan_tick(){
 if(!::netscan.running()){if(lan.last_progress>=0&&lan.last_progress!=100){lan.last_progress=100;lan_refresh_list();dirty=true;}return;}
 ::netscan.tick(!web_loading()&&!print_busy());
 const int p=::netscan.progress();
 if(p!=lan.last_progress||int(::netscan.found())!=lan.n){lan.last_progress=p;lan_refresh_list();if(windows[lan_window].open)dirty=true;}
 if(!::netscan.running()){lan_refresh_list();lan.last_progress=100;dirty=true;log("MY NETWORK: scan done\n");}
}
void lan_tick(){lan_scan_tick();if(lanp_on())lanp_tick();}
#endif

// ---- drawing ---------------------------------------------------------------------------------
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
// A small picture of each kind of device, 32x32.
void lan_device_icon(int x,int y,uint8_t kind,bool sel){
 const uint32_t ink=sel?0xffffff:0x3d5566,light=sel?0x9cc6e0:0xc9d6df,accent=0x4fa3c7;
 switch(kind){
  case scan::K_PRINTER:
   box(x+8,y+3,16,9,0xffffff);box(x+8,y+3,16,1,ink);box(x+8,y+3,1,9,ink);box(x+23,y+3,1,9,ink);
   box(x+3,y+11,26,12,ink);box(x+6,y+14,4,2,accent);box(x+8,y+20,16,9,0xffffff);box(x+8,y+28,16,1,ink);
   box(x+10,y+23,12,1,light);box(x+10,y+25,9,1,light);break;
  case scan::K_ROUTER:
   box(x+3,y+17,26,9,ink);for(int k=0;k<4;++k)box(x+7+k*5,y+21,2,2,0x6fd38c);
   box(x+8,y+6,2,11,ink);box(x+22,y+6,2,11,ink);box(x+7,y+5,4,2,ink);box(x+21,y+5,4,2,ink);break;
  case scan::K_PHONE:
   box(x+10,y+2,13,28,ink);box(x+12,y+5,9,19,light);box(x+15,y+26,3,2,light);break;
  case scan::K_TV:
   box(x+2,y+5,28,18,ink);box(x+4,y+7,24,14,accent);box(x+12,y+24,8,2,ink);box(x+9,y+26,14,2,ink);break;
  case scan::K_NAS:
   for(int k=0;k<3;++k){box(x+6,y+4+k*9,20,8,ink);box(x+9,y+7+k*9,2,2,0x6fd38c);box(x+14,y+7+k*9,9,1,light);}break;
  case scan::K_CAMERA:
   box(x+4,y+10,18,13,ink);box(x+22,y+13,7,7,ink);box(x+9,y+13,7,7,light);box(x+11,y+15,3,3,ink);box(x+10,y+23,2,6,ink);box(x+6,y+28,10,2,ink);break;
  case scan::K_WEB:
   for(int yy=-11;yy<=11;++yy)for(int xx=-11;xx<=11;++xx){const int r=xx*xx+yy*yy;if(r<=121&&(r>=100||yy==0||xx==0||(xx*xx*4+yy*yy>=90&&xx*xx*4+yy*yy<=120)))box(x+16+xx,y+16+yy,1,1,ink);}break;
  case scan::K_COMPUTER:case scan::K_WINDOWS:case scan::K_MAC:case scan::K_THIS:
   box(x+2,y+4,28,19,ink);box(x+4,y+6,24,15,kind==scan::K_THIS?0x6fd38c:kind==scan::K_WINDOWS?0x3d8fd1:kind==scan::K_MAC?0xc9d6df:accent);
   box(x+13,y+23,6,4,ink);box(x+8,y+27,16,2,ink);break;
  case scan::K_SMART:
   box(x+12,y+4,8,4,ink);for(int k=0;k<10;++k)box(x+16-k,y+8+k,2*k+1,1,ink);box(x+7,y+18,19,10,ink);box(x+13,y+21,6,7,light);break;
  default:
   box(x+5,y+8,22,16,ink);box(x+8,y+11,16,10,light);box(x+12,y+26,8,3,ink);break;
 }
}
#endif
#ifndef LAN_PROGRAM
void paint_lan_frame(const Window& w){tu_paint_frame(w,lan_window,"My Network",lan_icon_16,lan.hover_control);}
#endif
void paint_lan(const Window& w){
#ifndef LAN_PROGRAM
 if(lanp_on()){lanp_paint(w);return;}
#ifdef MOKI_USERLAND
 tu_clip_box(w.x+1,w.y+31,w.w-2,w.h-32,0x23303b);
 tu_label(w.x+20,w.y+60,"The My Network program is not running.",0xf3d283,(w.w-40)/10);
 return;
#endif
#endif
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
 const LanView v=lan_view(w);
 if(!accounts_can(accounts::Level::Operator)){   // 0.56.0
  box(v.tx,v.ty,v.tw,v.ly+v.lh-v.ty,0x23303b);
  tu_label(v.tx+20,v.ty+30,"My Network is for Operators and Admins.",0xf3d283,(v.tw-40)/10);
  tu_label(v.tx+20,v.ty+60,"Ask an admin, or log in as one.",0xb7c7d1,(v.tw-40)/10);
  return;
 }
 const TuRect saved=tu_clip;
 const bool running=::netscan.running();
 // toolbar: Scan/Stop, the network box, progress
 box(v.tx,v.ty,v.tw,lan_toolbar,0x23303b);
 { const TuRect r=lan_scan_rect(v);box(r.x,r.y,r.w,r.h,running?0x8a4b4b:0x3d718a);box(r.x,r.y,r.w,1,0x6f9bb3);
   const tuey::Style st=tuey::Style(tuey::with_size(tuey::default_style,3)|tuey::st_bold);
   const char* t=running?"Stop":"Scan";tu_text(r.x+(r.w-tu_text_width(st,t))/2,r.y+22,st,t,0xffffff);}
 tu_label(v.tx+8+96+14,v.ty+12,"Network:",0xc9d6df);
 { const TuRect f=lan_field_rect(v);box(f.x,f.y,f.w,f.h,0xffffff);box(f.x,f.y+f.h-1,f.w,1,lan.editing?0x3d8fd1:0xc5cdd4);
   tu_clip={f.x+2,f.y,f.w-4,f.h};
   const tuey::Style st=tuey::with_size(tuey::default_style,3);
   if(lan.editing&&lan.fresh){const int tw=tu_text_width(st,lan.field.text);box(f.x+6,f.y+6,tw<f.w-12?tw:f.w-12,20,0xc8dcf0);}
   if(lan.field.len)tu_text(f.x+6,f.y+22,st,lan.field.text,0x1b1f23);else tu_text(f.x+6,f.y+22,st,"look for it",0x9aa5ad);
   if(lan.editing&&!lan.fresh){char pre[64];uint32_t k=0;for(;k<lan.field.cursor&&k+1<sizeof pre;++k)pre[k]=lan.field.text[k];pre[k]=0;box(f.x+6+tu_text_width(st,pre),f.y+6,2,20,0x1b1f23);}
   tu_clip=saved;}
 { const int px=lan_field_rect(v).x+lan_field_rect(v).w+14,pw=v.tx+v.tw-8-px;
   if(pw>60){
    if(running||::netscan.phase==scan::P_DONE){
     const int p=running?::netscan.progress():100;
     box(px,v.ty+16,pw,12,0x17242d);box(px+1,v.ty+17,(pw-2)*p/100,10,running?0x4fa3c7:0x6fd38c);
    }
   }}
 // the list
 box(v.lx,v.ly,v.lw,v.lh,0xf4f6f8);
 tu_clip={v.lx,v.ly,v.lw,v.lh};
 if(!lan.n){
  const tuey::Style st=tuey::with_size(tuey::default_style,4),small=tuey::with_size(tuey::default_style,3);
  const char* a=running?"Looking for devices...":"Click Scan to find the devices on your home network.";
  tu_text(v.lx+(v.lw-tu_text_width(st,a))/2,v.ly+v.lh/2-20,st,a,0x3d5566);
  const char* b=running?"Every address is checked; this takes about half a minute.":"Printers, routers, phones, computers and TVs, with what each one offers.";
  tu_text(v.lx+(v.lw-tu_text_width(small,b))/2,v.ly+v.lh/2+12,small,b,0x6b7680);
 }
 const tuey::Style name_st=tuey::Style(tuey::with_size(tuey::default_style,4)|tuey::st_bold),info_st=tuey::with_size(tuey::default_style,2);
 for(int k=lan.top;k<lan.n;++k){
  const int y=v.ly+(k-lan.top)*lan_row;if(y>=v.ly+v.lh)break;
  const scan::Host& h=::netscan.hosts[lan.list[k]];
  const bool sel=k==lan.sel;
  tu_clip_box(v.lx,y,v.lw,lan_row-1,sel?0x3d718a:(k&1)?0xffffff:0xf4f6f8);
  tu_clip_box(v.lx,y+lan_row-1,v.lw,1,0xdde3e8);
  lan_device_icon(v.lx+12,y+13,h.kind,sel);
  char t[16];scan::ip_text(h.ip,t);
  const char* label=scan::Scanner::label(h);
  char title[160];copystr(title,label[0]?label:scan::kind_name(h.kind),sizeof title);
  tu_text(v.lx+58,y+24,name_st,title,sel?0xffffff:0x1b1f23,v.lw-58-150);
  tu_text(v.lx+v.lw-140,y+24,tuey::with_size(tuey::default_style,3),t,sel?0xd5e6ee:0x3d5566);
  char info[300];copystr(info,scan::kind_name(h.kind),sizeof info);
  // the device's own description (a printer's model), when the name is something else
  const char* more=h.title[0]&&label!=h.title?h.title:h.server[0]&&label!=h.server&&label!=h.title?h.server:"";
  if(more[0]){append(info,sizeof info," (");append(info,sizeof info,more);append(info,sizeof info,")");}
  bool first=true;for(int i=0;i<scan::port_count;++i)if(h.open&(1u<<i)){append(info,sizeof info,first?" - ":", ");append(info,sizeof info,scan::ports[i].name);first=false;}
  if(first&&h.pinged)append(info,sizeof info," - answers pings");
  tu_text(v.lx+58,y+45,info_st,info,sel?0xd5e6ee:0x6b7680,v.lw-70);
 }
 tu_clip=saved;
 // scroll bar
 box(v.sb_x,v.ly,lan_sb,v.lh,0xe4e9ed);
 { const int rows=lan_rows(v);
   if(lan.n>rows){int th=v.lh*rows/lan.n;if(th<20)th=20;const int ty=v.ly+(v.lh-th)*lan.top/(lan.n-rows);box(v.sb_x+3,ty+2,lan_sb-6,th-4,0x9aabb6);}}
 // status bar
 box(v.tx,v.sy,v.tw,lan_status,0x29353f);
 { char s[260];
   if(lan.note[0])copystr(s,lan.note,sizeof s);
   else if(running){copystr(s,::netscan.phase==scan::P_FIND?"Looking for your home network...":"Scanning... ",sizeof s);if(::netscan.phase!=scan::P_FIND){char n[12];decimal(unsigned(lan.n),n);append(s,sizeof s,n);append(s,sizeof s,lan.n==1?" device so far":" devices so far");}}
   else if(::netscan.phase==scan::P_DONE){
    if(!lan.n&&::netscan.status[0])copystr(s,::netscan.status,sizeof s);
    else{char n[12];decimal(unsigned(lan.n),n);copystr(s,"Found ",sizeof s);append(s,sizeof s,n);append(s,sizeof s,lan.n==1?" device":" devices");
     append(s,sizeof s," in ");decimal(::netscan.took/1000,n);append(s,sizeof s,n);append(s,sizeof s," s. Double-click one with a web page to open it.");}
   }
   else copystr(s,"Ready.",sizeof s);
   tu_label(v.tx+8,v.sy+2,s,0xd5dde3,(v.tw-16)/10);}
#endif
}

// ---- mouse and keyboard ------------------------------------------------------------------------
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
void lan_reveal(const LanView& v){const int rows=lan_rows(v);if(lan.sel<lan.top)lan.top=lan.sel;if(lan.sel>=lan.top+rows)lan.top=lan.sel-rows+1;if(lan.top<0)lan.top=0;}
#endif
void lan_click(const Window& w){
#ifndef LAN_PROGRAM
 if(lanp_on()){lanp_click(w);return;}
#endif
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
 if(!accounts_can(accounts::Level::Operator))return;
 const LanView v=lan_view(w);dirty=true;lan.note[0]=0;
 { const TuRect r=lan_scan_rect(v);if(hit(r.x,r.y,r.w,r.h)){if(::netscan.running())lan_stop();else lan_start();return;}}
 { const TuRect f=lan_field_rect(v);if(hit(f.x,f.y,f.w,f.h)){if(!lan.editing){lan.editing=true;lan.fresh=true;}else lan.fresh=false;return;}}
 lan.editing=false;
 if(hit(v.sb_x,v.ly,lan_sb,v.lh)){const int rows=lan_rows(v);lan.top+=pointer_y<v.ly+v.lh/2?-rows:rows;if(lan.top>lan.n-rows)lan.top=lan.n-rows;if(lan.top<0)lan.top=0;return;}
 if(!hit(v.lx,v.ly,v.lw,v.lh))return;
 const int k=lan.top+(pointer_y-v.ly)/lan_row;
 if(k<0||k>=lan.n){lan.sel=-1;return;}
 const bool again=k==lan.sel;
 lan.sel=k;
 if(tu_click_count(lan.click,k)>=2&&again)lan_open_web();
#endif
}
#ifndef LAN_PROGRAM
void lan_wheel(int ticks){
 if(lanp_on()){lanp_wheel(ticks);return;}
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
 const auto& w=windows[lan_window];if(!w.open||w.hidden||window_at_pointer()!=lan_window)return;
 const LanView v=lan_view(w);const int rows=lan_rows(v);
 lan.top-=ticks;if(lan.top>lan.n-rows)lan.top=lan.n-rows;if(lan.top<0)lan.top=0;dirty=true;
#endif
}
bool lan_hover(){if(lanp_on())return lanp_hover();const int now=tu_control_under_pointer(lan_window);if(now!=lan.hover_control){lan.hover_control=now;return true;}return false;}
#endif
void lan_key(char c){
#ifndef LAN_PROGRAM
 if(lanp_on()){lanp_key(c);return;}
#endif
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
 if(!accounts_can(accounts::Level::Operator))return;
 dirty=true;lan.note[0]=0;
 if(lan.editing){
  if(c=='\n'){lan_start();return;}
  if(c==27){lan.editing=false;return;}
  if(lan.fresh&&(c==8||c==7||(uint8_t(c)>=32&&uint8_t(c)<127&&!key_ctrl&&!key_alt)))lan.field.set("");
  lan.fresh=false;
  switch(c){
   case 8:lan.field.backspace();break;case 7:lan.field.del();break;
   case 3:lan.field.left();break;case 4:lan.field.right();break;case 5:lan.field.home();break;case 6:lan.field.end();break;
   default:if(((c>='0'&&c<='9')||c=='.'||c=='/')&&lan.field.len<18)lan.field.insert(c);
  }
  return;
 }
 const LanView v=lan_view(windows[lan_window]);
 switch(c){
  case 1:if(lan.sel>0)--lan.sel;else if(lan.n)lan.sel=0;lan_reveal(v);break;
  case 2:if(lan.sel+1<lan.n)++lan.sel;lan_reveal(v);break;
  case 5:if(lan.n){lan.sel=0;lan_reveal(v);}break;
  case 6:if(lan.n){lan.sel=lan.n-1;lan_reveal(v);}break;
  case '\n':lan_open_web();break;
  case 17:if(!::netscan.running())lan_start();break;                 // F5 scans again
  case 27:if(::netscan.running())lan_stop();break;
  default:break;
 }
#endif
}

// ---- the right-click menu's commands (the menu itself is in web_menu.inc) ---------------------------
enum LanCmd{LC_OPEN,LC_COPY_ADDRESS,LC_COPY_LIST,LC_SCAN,LC_STOP};
#ifndef MOKI_USERLAND   // 0.66.63: the old built-in My Network is not in the kernel any more (the program and host tests still build it)
void lan_command(int cmd){
 if(!accounts_can(accounts::Level::Operator))return;
 switch(cmd){
  case LC_OPEN:lan_open_web();break;
  case LC_COPY_ADDRESS:{const scan::Host* h=lan_selected();if(h){char t[16];scan::ip_text(h->ip,t);clip_put(-1,t,uint32_t(jfs::length(t)));copystr(lan.note,"Address copied.",sizeof lan.note);}break;}
  case LC_COPY_LIST:{static char text[16384];const uint32_t n=lan_list_text(text,sizeof text);clip_put(-1,text,n);copystr(lan.note,"List copied: paste it into Bookkeeper or Wordsmith.",sizeof lan.note);break;}
  case LC_SCAN:lan_start();break;case LC_STOP:lan_stop();break;
 }
 dirty=true;
}
#endif
