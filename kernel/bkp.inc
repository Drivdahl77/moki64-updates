// MOKI 64 0.66.19: the window for Bookkeeper as a program outside the kernel (apps/user/bookkeeper_app.cpp, installed as
// C:\APPS\BOOKKEEPER.APP; the sixth program slot). Built the same way as kernel/ws.inc (Wordsmith): it gives the program a window,
// passes on keys and the mouse, and answers its calls (the shared ones, in kernel/progfs.inc and kernel/calc.inc).
// Included inside namespace gui by kernel/desktop.inc, after ws.inc.
#ifdef MOKI_USERLAND
struct BkpHost{bool program=false,capture=false,quit=false,pend=false,lens=false;uint64_t tick_at=0;int hover_control=-1;int lx=-9999,ly=-9999,hx=-9999,hy=-9999;char title[160]="Bookkeeper";};
BkpHost bph;
enum BkpEv:uint64_t{BE_HOVER=4,BE_DOWN=5,BE_MOVE=6,BE_UP=7,BE_WHEEL=8,BE_OPEN=9,BE_CLOSE=10,BE_TICK=11,BE_PRINT=12,BE_CONTEXT=13,BE_COMMAND=14};
constexpr unsigned bkp_slot=5;
bool bkp_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==7){const uint64_t len=r[10]>131072?131072:r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}clip_put(bkp_window,reinterpret_cast<const char*>(r[9]),uint32_t(len));r[14]=0;return true;}   // clip_put(ptr,len), up to 128 KB
 if((n>=3&&n<=6)||n==8||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);          // drawing, text widths, clipboard, the window canvas, files, fonts
 if(n>=31&&n<=34){r[14]=ws_print_call(r);return true;}                  // printing (kernel/print.inc)
 if(n==13){bph.quit=true;r[14]=0;return true;}                           // quit: the program is done and the window closes
 if(n==14){char t[160];uint64_t len=r[10]>sizeof t-1?sizeof t-1:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}t[len]=0;if(!jfs::same(t,bph.title)){copystr(bph.title,t,sizeof bph.title);dirty=true;}r[14]=0;return true;}
 return false;
}
void bkp_close_now(){
 if(bph.program){userland::select(bkp_slot);userland::unload();bph.program=false;}
 bph.quit=false;bph.capture=false;copystr(bph.title,"Bookkeeper",sizeof bph.title);
 auto& w=windows[bkp_window];w.open=false;w.hidden=false;focus_visible_window();log("BOOKKEEPER: closed\n");dirty=true;
}
bool bkp_prog_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!bph.program)return false;
 userland::select(bkp_slot);
 const bool alive=userland::call(type,a,b,c);
 if(alive&&!bph.quit)return true;
 if(!alive)log("BOOKKEEPER: the program stopped\n");
 bkp_close_now();return false;
}
// Starts Bookkeeper (loading C:\APPS\BOOKKEEPER.APP, else the copy built into the kernel) and opens `path`, or an empty page.
bool bkp_launch(const char* path){
 userland::select(bkp_slot);
 auto& w=windows[bkp_window];
 if(!(bph.program&&userland::procs[bkp_slot].resident)){
  bph.program=false;
  size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\BOOKKEEPER.APP",fsize);bool from_file=img!=nullptr;
  if(!img){img=app_bk_start;fsize=size_t(app_bk_end-app_bk_start);}
  if(from_file&&!userland::load(img,fsize)){log("BOOKKEEPER: C:\\APPS\\BOOKKEEPER.APP did not load; using the built-in copy\n");from_file=false;img=app_bk_start;fsize=size_t(app_bk_end-app_bk_start);}
  if(!from_file&&!userland::load(img,fsize))return false;
  say(from_file?"BOOKKEEPER PROGRAM LOADED FROM C:\\APPS\\BOOKKEEPER.APP\n":"BOOKKEEPER PROGRAM LOADED FROM THE BUILT-IN COPY (TYPE APP INSTALL TO PUT IT IN C:\\APPS)\n");
  userland::procs[bkp_slot].gui_call=&bkp_syscall;bph.program=true;bph.quit=false;bph.capture=false;copystr(bph.title,"Bookkeeper",sizeof bph.title);
 }
 char* where=reinterpret_cast<char*>(userland::cur->mail_addr+0x800);
 if(path&&path[0]){char full[512];edit_full_path(path,full,sizeof full);copystr(where,full,512);}else where[0]=0;
 w.hidden=false;
 if(!w.open){w.open=true;if(!w.max){w.w=900;w.h=640;}}
 menu=false;fit(w);focus_window(bkp_window);dirty=true;
 if(!bkp_prog_call(BE_OPEN))return false;
 return true;
}
void bkp_request_close(){
 if(!bph.program){bkp_close_now();return;}
 bkp_prog_call(BE_CLOSE);dirty=true;
}
void paint_bkp_frame(const Window& w){tu_paint_frame(w,bkp_window,bph.title,book_icon_16,bph.hover_control);}
void paint_bkp(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 bkp_prog_call(PE_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
uint64_t bkp_mods(){return (key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);}
void bkp_key(char c){bph.hx=-9999;if(bkp_prog_call(PE_KEY,uint64_t(uint8_t(c)),bkp_mods()))dirty=true;}
void bkp_press(const Window& w){
 bph.capture=true;bph.lx=pointer_x;bph.ly=pointer_y;bph.hx=-9999;
 if(bkp_prog_call(BE_DOWN,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),bkp_mods()))dirty=true;else bph.capture=false;
}
bool bkp_mouse_active(){return bph.capture;}
void bkp_mouse(bool held){
 auto& w=windows[bkp_window];
 if(!bph.program||!w.open){bph.capture=false;return;}
 if(held){
  if(pointer_x==bph.lx&&pointer_y==bph.ly)return;
  bph.lx=pointer_x;bph.ly=pointer_y;
  if(bkp_prog_call(BE_MOVE,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;else bph.capture=false;
  return;
 }
 bph.capture=false;
 if(bkp_prog_call(BE_UP,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;
}
void bkp_wheel(int ticks){
 auto& w=windows[bkp_window];
 if(!bph.program||focus!=bkp_window||!w.open||w.hidden||menu||file_menu||file_dialog!=FileDialog::None)return;
 if(window_at_pointer()!=bkp_window)return;
 if(bkp_prog_call(BE_WHEEL,uint64_t(int64_t(ticks))))dirty=true;
}
void bkp_print_wake(){bph.pend=true;}
// Called from the desktop loop: the print answer, and the blinking cursor (the program decides whether it blinks).
void bkp_tick(){
 auto& w=windows[bkp_window];
 if(!bph.program||!w.open||w.hidden)return;
 if(bph.pend){bph.pend=false;if(bkp_prog_call(BE_PRINT))dirty=true;return;}
 if(focus!=bkp_window||menu||file_menu||file_dialog!=FileDialog::None||drag>=0||bph.capture)return;
 if(timer_ticks-bph.tick_at<53)return;
 bph.tick_at=timer_ticks;
 if(bkp_prog_call(BE_TICK)&&userland::mail()->ret)dirty=true;
}
bool bkp_hover(){
 auto& w=windows[bkp_window];
 const int ctl=tu_control_under_pointer(bkp_window);bool changed=ctl!=bph.hover_control;bph.hover_control=ctl;
 if(bph.program&&w.open&&!w.hidden&&window_at_pointer()==bkp_window&&(pointer_x!=bph.hx||pointer_y!=bph.hy)){
  bph.hx=pointer_x;bph.hy=pointer_y;
  if(bkp_prog_call(BE_HOVER,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)))){const uint64_t ret=userland::mail()->ret;if(ret)changed=true;bph.lens=(ret&4)!=0;}
 }
 if(!bph.program||!w.open||w.hidden||window_at_pointer()!=bkp_window)bph.lens=false;
 {const unsigned now=bph.lens?(pointer_lens_bits|2u):(pointer_lens_bits&~2u);if(now!=pointer_lens_bits){pointer_lens_bits=now;changed=true;}}   // 0.66.66: a magnifying glass over a print preview
 return changed;
}
#else
void bkp_print_wake(){}
void bkp_tick(){}
bool bkp_launch(const char*){return false;}
void bkp_request_close(){}
void paint_bkp_frame(const Window&){}
void paint_bkp(const Window&){}
void bkp_key(char){}
void bkp_press(const Window&){}
bool bkp_mouse_active(){return false;}
void bkp_mouse(bool){}
void bkp_wheel(int){}
bool bkp_hover(){return false;}
#endif
