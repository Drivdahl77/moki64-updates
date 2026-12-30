// MOKI 64 0.66.27: what the Studio program (the eighth and last program slot) may ask of the kernel besides drawing and files:
//   44 mem_page() -> address of a fresh zeroed page in the program (0: none left)      45 mem_free(address)
//   46 mem_run(bytes) -> address of that many bytes, in pages one after the other       47 mem_run_free(address)
//   48 mem_avail() -> bytes still free for audio (the kernel keeps 32 MB for itself)
//   49 dma_page(&phys) -> a page the sound card may read and write: its address in the program, its physical address in *phys (below 4 GB)
//   50 snd_io(op,port,value): the sound card's registers. op 0/1/2 read 8/16/32 bits, 3/4/5 write them, 6 wait about a microsecond. Only the card's own ports.
//   51 snd_find(what,cap) -> nam | nabm<<16 | no_recording<<32 | hda<<33 (0: no sound card); what gets the card's name
//   53 fs_mkdir(path)   54 fs_remove(path)   55 b_free() -> bytes left on B:, or ~0
//   52 snd_set(which,value): 0 listening volume in percent, 1 Sound button (0 Auto, 1 Speaker, 2 Headphones)
// The sound card driver itself (apps/studio/ac97.hpp) runs in the program, through these calls: it fills the card's buffers
// (they are the program's own pages) and the kernel only touches the registers.
// Included inside namespace gui by kernel/desktop.inc, after plp.inc and apps/studio/platform.inc, before apps/studio/studio.inc. The window host is at the end of this file.
#ifdef MOKI_USERLAND
#define ST_HAS_STP 1
uint16_t stp_nam=0,stp_nabm=0;
bool stp_port_ok(uint16_t p){
 if(!stp_nam&&!stp_nabm)return false;
 if(st_hda_mode)return p>=st_fake_nam;
 return (p>=stp_nam&&p<stp_nam+0x80u)||(p>=stp_nabm&&p<stp_nabm+0x80u);
}
bool stp_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==10){r[14]=timer_ticks;return true;}                         // the clock, 100 ticks a second
 if(n<44||n>55)return false;
 if(n==44){r[14]=userland::heap_page();return true;}
 if(n==45){r[14]=userland::heap_free_page(r[9])?0:~0ull;return true;}
 if(n==46){const uint64_t v=userland::run_alloc(r[9]);r[14]=v?v:0;return true;}
 if(n==47){r[14]=userland::run_free(r[9])?0:~0ull;return true;}
 if(n==48){r[14]=userland::heap_room();return true;}
 if(n==49){
  uint64_t phys=0;
  if(!userland::in_program(r[9],4)||(r[9]&3)){r[14]=0;return true;}
  const uint64_t v=userland::heap_page(&phys);
  if(!v||phys>0xffffffffull){if(v)userland::heap_free_page(v);r[14]=0;return true;}
  *reinterpret_cast<uint32_t*>(r[9])=uint32_t(phys);r[14]=v;return true;}
 if(n==50){
  const uint16_t port=uint16_t(r[10]);StudioIo io;
  if(r[9]==6){io.pause();r[14]=0;return true;}
  if(r[9]>6||!stp_port_ok(port)){r[14]=~0ull;return true;}
  switch(r[9]){
   case 0:r[14]=io.in8(port);break;case 1:r[14]=io.in16(port);break;case 2:r[14]=io.in32(port);break;
   case 3:io.out8(port,uint8_t(r[11]));r[14]=0;break;case 4:io.out16(port,uint16_t(r[11]));r[14]=0;break;default:io.out32(port,uint32_t(r[11]));r[14]=0;break;
  }
  return true;}
 if(n==51){
  uint16_t nam=0,nabm=0;char what[64];what[0]=0;
  const bool ok=st_find_card(nam,nabm,what,sizeof what);
  if(!ok){r[14]=0;return true;}
  stp_nam=nam;stp_nabm=nabm;
  if(r[10]>1&&userland::in_program(r[9],r[10])){char* d=reinterpret_cast<char*>(r[9]);uint64_t i=0;for(;what[i]&&i+1<r[10];++i)d[i]=what[i];d[i]=0;}
  r[14]=uint64_t(nam)|(uint64_t(nabm)<<16)|(st_input_missing?1ull<<32:0)|(st_hda_mode?1ull<<33:0);return true;}
 if(n==52){
  if(r[9]==0){st_vol=int(r[10]>100?100:r[10]);st_apply_volume();}
  else if(r[9]==1)st_sound=int(r[10]>2?0:r[10]);
  r[14]=0;return true;}
 if(n==53||n==54){                                                 // mkdir(path), remove(path): the same rules as the built-in Studio
  char path[512];if(!progfs_path(r[9],path)){r[14]=~0ull;return true;}
  const char* e=n==53?st_folder(path):st_remove(path);
  progfs_set_err(e);r[14]=e?~0ull:0;return true;}
 if(n==55){uint64_t b=0;r[14]=st_b_free(b)?b:~0ull;return true;}                 // room left on B:
 return false;
}
// 0.101.0: Studio's memory is about to be taken away (it crashed, or was ended while it played or recorded). The sound chip reads and writes
// that memory by itself, so it is stopped first; otherwise a recording would go on into pages that belong to somebody else by then.
void stp_silence(){
 if(!stp_nabm)return;
 StudioIo io;
 for(unsigned k=0;k<2;++k){
  const uint16_t cr=uint16_t(stp_nabm+(k?0x1b:0x0b));                  // recording, then playing
  if(!(io.in8(cr)&1))continue;
  io.out8(cr,0);if(st_hda_mode)continue;
  io.out8(cr,2);for(unsigned n=0;n<2000&&(io.in8(cr)&2);++n)io.pause();}
}
// ---- the window host -------------------------------------------------------------------------------------------------
// Moki Studio's window (studio_window) is the program's picture. The kernel draws the frame, sends keys and the mouse as events
// and calls the program on every pass of the desktop loop while sound is playing or recording. The program stays loaded when the
// window is closed, so the song is still there when it is opened again. If it cannot be loaded the built-in Studio is used.
struct StpHost{bool program=false,capture=false,fast=false;uint64_t tick_at=0;int hx=-9999,hy=-9999,lx=-9999,ly=-9999;};
StpHost sth;
constexpr unsigned stp_slot=7;
enum StpEv:uint64_t{SE_PAINT=1,SE_KEY=2,SE_HOVER=4,SE_DOWN=5,SE_MOVE=6,SE_UP=7,SE_WHEEL=8,SE_OPEN=9,SE_CLOSE=10,SE_TICK=11,SE_CONTEXT=13,SE_SUSPEND=14};
bool stp_gui_call(uint64_t* r){
 if(stp_syscall(r))return true;
 const uint64_t n=r[14];
 if((n>=3&&n<=6)||n==8||n==9||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);
 if(n>=91&&n<=96)return progfs_syscall(r);   // 0.66.41: Z: written in pieces
 if(n==7){r[14]=~0ull;return true;}
 return false;
}
bool stp_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!sth.program)return false;
 userland::select(stp_slot);
 if(!userland::call(type,a,b,c)){
  log("STUDIO: the program stopped; the built-in Studio takes over\n");
  sth.program=false;sth.capture=false;sth.fast=false;dirty=true;return false;
 }
 const uint64_t ret=userland::mail()->ret;
 if(type==SE_PAINT)return true;                                  // (a paint answers nothing)
 if(type!=SE_HOVER&&(ret&1))dirty=true;
 sth.fast=(ret&4)!=0;
 if(type==SE_DOWN||type==SE_MOVE)sth.capture=(ret&2)!=0;
 return true;
}
bool stp_load(){
 userland::select(stp_slot);
 if(sth.program&&userland::procs[stp_slot].resident)return true;
 sth.program=false;
 size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\STUDIO.APP",fsize);bool from_file=img!=nullptr;
 if(!img){img=app_studio_start;fsize=size_t(app_studio_end-app_studio_start);}
 if(from_file&&!userland::load(img,fsize)){log("STUDIO: C:\\APPS\\STUDIO.APP did not load; using the built-in copy\n");from_file=false;img=app_studio_start;fsize=size_t(app_studio_end-app_studio_start);}
 if(!from_file&&!userland::load(img,fsize))return false;
 log(from_file?"STUDIO PROGRAM LOADED FROM C:\\APPS\\STUDIO.APP\n":"STUDIO PROGRAM LOADED FROM THE BUILT-IN COPY\n");
 userland::before_release=&stp_silence;userland::procs[stp_slot].gui_call=&stp_gui_call;sth.program=true;sth.capture=false;sth.fast=false;sth.tick_at=0;
 return true;
}
// Opens Moki Studio's window with the program. False when the program could not start (the built-in Studio is used then).
bool stp_launch(){
 if(!stp_load())return false;
 menu=false;auto& w=windows[studio_window];
 if(!w.open){
  w.open=true;w.hidden=false;log("STUDIO: opened\n");
  static bool sized=false;
  if(!sized&&!w.max){sized=true;w.w=width-40<1240?width-40:1240;w.h=height-panel-30<740?height-panel-30:740;w.x=(width-w.w)/2;w.y=10;}
 }
 fit(w);focus_window(studio_window);dirty=true;
 return stp_call(SE_OPEN);
}
void stp_close(){
 stp_call(SE_CLOSE);
 auto& w=windows[studio_window];w.open=false;w.hidden=false;sth.capture=false;
 focus_visible_window();log("STUDIO: closed\n");dirty=true;
}
void stp_paint(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 stp_call(SE_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
uint64_t stp_mods(){return (key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);}
void stp_key(char c){stp_call(SE_KEY,uint64_t(uint8_t(c)),stp_mods());}
void stp_press(const Window& w){sth.lx=pointer_x;sth.ly=pointer_y;stp_call(SE_DOWN,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),stp_mods());}
void stp_mouse(bool held){
 auto& w=windows[studio_window];
 if(!w.open){sth.capture=false;return;}
 if(held){
  if(pointer_x==sth.lx&&pointer_y==sth.ly)return;
  sth.lx=pointer_x;sth.ly=pointer_y;
  stp_call(SE_MOVE,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));return;
 }
 stp_call(SE_UP,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));
 sth.capture=false;
}
void stp_wheel(int ticks){stp_call(SE_WHEEL,uint64_t(int64_t(ticks)));}
void stp_right_click(){auto& w=windows[studio_window];stp_call(SE_CONTEXT,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));}
bool stp_hover(){
 auto& w=windows[studio_window];
 if(!w.open||w.hidden||window_at_pointer()!=studio_window)return false;
 if(pointer_x==sth.hx&&pointer_y==sth.hy)return false;
 sth.hx=pointer_x;sth.hy=pointer_y;
 return stp_call(SE_HOVER,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)))&&(userland::mail()->ret&1);
}
// Every pass of the desktop loop: while sound plays or records the program is called every time (about 3 times a second would let the
// card run dry); otherwise now and then.
void stp_tick(){
 if(!sth.program)return;
 if(!sth.fast&&timer_ticks-sth.tick_at<12)return;
 sth.tick_at=timer_ticks;
 stp_call(SE_TICK);
}
void stp_suspend(){stp_call(SE_SUSPEND);}
#endif
