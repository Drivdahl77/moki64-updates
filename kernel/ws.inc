// MOKI 64 0.66.14: the window for Wordsmith as a program outside the kernel (apps/user/wordsmith_app.cpp, installed as
// C:\APPS\WORDSMITH.APP; the fifth program slot). While the built-in Wordsmith is still in the kernel, this one opens
// with the console command APP WORDSMITH so the two can be compared. This file gives it a window, passes on keys and
// the mouse, and answers its calls (the shared ones, in kernel/progfs.inc and kernel/calc.inc).
// Included inside namespace gui by kernel/desktop.inc, after edit.inc.
#ifdef MOKI_USERLAND
struct WsHost{bool program=false,capture=false,quit=false,pend=false,paw=false,lens=false;uint64_t tick_at=0;int hover_control=-1;int lx=-9999,ly=-9999,hx=-9999,hy=-9999;char title[160]="Wordsmith";};
WsHost wsh;
enum WsEv:uint64_t{WE_HOVER=4,WE_DOWN=5,WE_MOVE=6,WE_UP=7,WE_WHEEL=8,WE_OPEN=9,WE_CLOSE=10,WE_TICK=11,WE_PRINT=12,WE_CONTEXT=13,WE_COMMAND=14};
constexpr unsigned ws_slot=4;
bool ws_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==7){const uint64_t len=r[10]>131072?131072:r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}clip_put(ws_window,reinterpret_cast<const char*>(r[9]),uint32_t(len));r[14]=0;return true;}   // clip_put(ptr,len), up to 128 KB
 if((n>=3&&n<=6)||n==8||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);          // drawing, text widths, clipboard, the window canvas, files, fonts
 if(n==37)return progfs_syscall(r);                                      // the word list for spell check
 if(n>=31&&n<=34){r[14]=ws_print_call(r);return true;}                  // printing (kernel/print.inc)
 if(n==35){                                                              // rich_put(text,styles,length): Wordsmith's own copy, with styles
  const uint64_t len=r[11];
  if(len>tuey::max_clip||!userland::in_program(r[9],len)||!userland::in_program(r[10],len*sizeof(tuey::Style))||(r[10]&(alignof(tuey::Style)-1))){r[14]=~0ull;return true;}
  const uint8_t* t=reinterpret_cast<const uint8_t*>(r[9]);const tuey::Style* a=reinterpret_cast<const tuey::Style*>(r[10]);
  for(uint64_t i=0;i<len;++i){tclip[i]=t[i];tclip_attr[i]=a[i];}
  tclip_len=uint32_t(len);tclip_serial=clip_serial;r[14]=0;return true;}
 if(n==36){                                                              // rich_get(text,styles,cap) -> length; 0 when the clipboard no longer holds Wordsmith's copy
  const uint64_t cap=r[11];
  if(!tclip_len||tclip_serial!=clip_serial||tclip_len>cap||!userland::in_program(r[9],cap)||!userland::in_program(r[10],cap*sizeof(tuey::Style))||(r[10]&(alignof(tuey::Style)-1))){r[14]=0;return true;}
  uint8_t* t=reinterpret_cast<uint8_t*>(r[9]);tuey::Style* a=reinterpret_cast<tuey::Style*>(r[10]);
  for(uint32_t i=0;i<tclip_len;++i){t[i]=tclip[i];a[i]=tclip_attr[i];}
  r[14]=tclip_len;return true;}
 if(n==13){wsh.quit=true;r[14]=0;return true;}                           // quit: the program is done and the window closes
 if(n==14){char t[160];uint64_t len=r[10]>sizeof t-1?sizeof t-1:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}t[len]=0;if(!jfs::same(t,wsh.title)){copystr(wsh.title,t,sizeof wsh.title);dirty=true;}r[14]=0;return true;}
 return false;
}
void ws_close_now(){
 if(wsh.program){userland::select(ws_slot);userland::unload();wsh.program=false;}
 wsh.quit=false;wsh.capture=false;copystr(wsh.title,"Wordsmith",sizeof wsh.title);
 auto& w=windows[ws_window];w.open=false;w.hidden=false;focus_visible_window();log("WORDSMITH: closed\n");dirty=true;
}
bool ws_prog_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!wsh.program)return false;
 userland::select(ws_slot);
 const bool alive=userland::call(type,a,b,c);
 if(alive&&!wsh.quit)return true;
 if(!alive)log("WORDSMITH: the program stopped\n");
 ws_close_now();return false;
}
// Starts Wordsmith (loading C:\APPS\WORDSMITH.APP, else the copy built into the kernel) and opens `path`, or an empty page.
bool ws_launch(const char* path){
 userland::select(ws_slot);
 auto& w=windows[ws_window];
 if(!(wsh.program&&userland::procs[ws_slot].resident)){
  wsh.program=false;
  size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\WORDSMITH.APP",fsize);bool from_file=img!=nullptr;
  if(!img){img=app_ws_start;fsize=size_t(app_ws_end-app_ws_start);}
  if(from_file&&!userland::load(img,fsize)){log("WORDSMITH: C:\\APPS\\WORDSMITH.APP did not load; using the built-in copy\n");from_file=false;img=app_ws_start;fsize=size_t(app_ws_end-app_ws_start);}
  if(!from_file&&!userland::load(img,fsize))return false;
  say(from_file?"WORDSMITH PROGRAM LOADED FROM C:\\APPS\\WORDSMITH.APP\n":"WORDSMITH PROGRAM LOADED FROM THE BUILT-IN COPY (TYPE APP INSTALL TO PUT IT IN C:\\APPS)\n");
  userland::procs[ws_slot].gui_call=&ws_syscall;wsh.program=true;wsh.quit=false;wsh.capture=false;copystr(wsh.title,"Wordsmith",sizeof wsh.title);
 }
 char* where=reinterpret_cast<char*>(userland::cur->mail_addr+0x800);
 if(path&&path[0]){char full[512];edit_full_path(path,full,sizeof full);copystr(where,full,512);}else where[0]=0;
 w.hidden=false;
 if(!w.open){w.open=true;if(!w.max){w.w=900;w.h=640;}}
 menu=false;fit(w);focus_window(ws_window);dirty=true;
 if(!ws_prog_call(WE_OPEN))return false;
 return true;
}
void ws_request_close(){
 if(!wsh.program){ws_close_now();return;}
 ws_prog_call(WE_CLOSE);dirty=true;
}
void paint_ws_frame(const Window& w){tu_paint_frame(w,ws_window,wsh.title,tuey_icon_16,wsh.hover_control);}
void paint_ws(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 ws_prog_call(PE_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
uint64_t ws_mods(){return (key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);}
void ws_key(char c){wsh.hx=-9999;if(ws_prog_call(PE_KEY,uint64_t(uint8_t(c)),ws_mods()))dirty=true;}
void ws_press(const Window& w){
 wsh.capture=true;wsh.lx=pointer_x;wsh.ly=pointer_y;wsh.hx=-9999;
 if(ws_prog_call(WE_DOWN,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),ws_mods()))dirty=true;else wsh.capture=false;
}
bool ws_mouse_active(){return wsh.capture;}
void ws_mouse(bool held){
 auto& w=windows[ws_window];
 if(!wsh.program||!w.open){wsh.capture=false;return;}
 if(held){
  if(pointer_x==wsh.lx&&pointer_y==wsh.ly)return;
  wsh.lx=pointer_x;wsh.ly=pointer_y;
  if(ws_prog_call(WE_MOVE,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;else wsh.capture=false;
  return;
 }
 wsh.capture=false;
 if(ws_prog_call(WE_UP,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;
}
void ws_wheel(int ticks){
 auto& w=windows[ws_window];
 if(!wsh.program||focus!=ws_window||!w.open||w.hidden||menu||file_menu||file_dialog!=FileDialog::None)return;
 if(window_at_pointer()!=ws_window)return;
 if(ws_prog_call(WE_WHEEL,uint64_t(int64_t(ticks))))dirty=true;
}
void ws_print_wake(){wsh.pend=true;}
// Called from the desktop loop: the print answer, and the blinking cursor (the program decides whether it blinks).
void ws_tick(){
 auto& w=windows[ws_window];
 if(!wsh.program||!w.open||w.hidden)return;
 if(wsh.pend){wsh.pend=false;if(ws_prog_call(WE_PRINT))dirty=true;return;}
 if(focus!=ws_window||menu||file_menu||file_dialog!=FileDialog::None||drag>=0||wsh.capture)return;
 if(timer_ticks-wsh.tick_at<53)return;
 wsh.tick_at=timer_ticks;
 if(ws_prog_call(WE_TICK)&&userland::mail()->ret)dirty=true;
}
bool ws_hover(){
 auto& w=windows[ws_window];
 const int ctl=tu_control_under_pointer(ws_window);bool changed=ctl!=wsh.hover_control;wsh.hover_control=ctl;
 if(wsh.program&&w.open&&!w.hidden&&window_at_pointer()==ws_window&&(pointer_x!=wsh.hx||pointer_y!=wsh.hy)){
  wsh.hx=pointer_x;wsh.hy=pointer_y;
  if(ws_prog_call(WE_HOVER,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)))){const uint64_t ret=userland::mail()->ret;if(ret)changed=true;wsh.paw=(ret&2)!=0;wsh.lens=(ret&4)!=0;}
 }
 if(!wsh.program||!w.open||w.hidden||window_at_pointer()!=ws_window||menu||file_menu||file_dialog!=FileDialog::None)wsh.paw=false;
 if(!wsh.program||!w.open||w.hidden||window_at_pointer()!=ws_window)wsh.lens=false;
 {const unsigned now=wsh.lens?(pointer_lens_bits|1u):(pointer_lens_bits&~1u);if(now!=pointer_lens_bits){pointer_lens_bits=now;changed=true;}}   // 0.66.66: a magnifying glass over a print preview
 {const unsigned now=wsh.paw?(pointer_paw_bits|1u):(pointer_paw_bits&~1u);if(now!=pointer_paw_bits){pointer_paw_bits=now;changed=true;}}   // 0.66.37: the pointer is a paw over a misspelled word
 return changed;
}
#else
void ws_print_wake(){}
void ws_tick(){}
bool ws_launch(const char*){return false;}
void ws_request_close(){}
void paint_ws_frame(const Window&){}
void paint_ws(const Window&){}
void ws_key(char){}
void ws_press(const Window&){}
bool ws_mouse_active(){return false;}
void ws_mouse(bool){}
void ws_wheel(int){}
bool ws_hover(){return false;}
#endif
