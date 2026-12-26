// The window for programs made with the toolkit (toolkit/, 0.93.0): any .APP file on C:, B:, D: or Z: that is not one of MOKI's own. One at a time.
// Included inside namespace gui by kernel/desktop.inc, after edit.inc. The program has part 17 (index 16) and the permissions of PROGRAM.
// Events: 1 paint, 2 key(c,mods), 4 mouse over(x,y) -> 1 if it looks different now, 5 down(x,y,mods), 6 moved, 7 up, 8 wheel, 9 start, 10 close, 11 tick(ms);
// d is always the window's size. Calls besides those of the others: 109 every(ms): event 11 so often, 110 size(w,h), 111 the date.
#ifdef MOKI_USERLAND
constexpr unsigned my_slot=16;constexpr uint32_t my_max=8u<<20;
extern "C" const uint8_t console_icon_16[];
struct MyHost{bool program,capture,quit;int hover_control,lx,ly,ox,oy;uint64_t every,last,asked,stuck;bool told;char title[100],path[512],next[512];};
MyHost myh;
void my_open(const char* path);
bool my_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==7){const uint64_t len=r[10]>32768?32768:r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}clip_put(my_window,reinterpret_cast<const char*>(r[9]),uint32_t(len));r[14]=0;return true;}
 if((n>=3&&n<=6)||n==8||n==17||n==18||(n>=20&&n<=23)||n==28)return calc_syscall(r);
 if(n==10){r[14]=optical::now_ms();return true;}
 if(n==13){myh.quit=true;r[14]=0;return true;}
 if(n==14){char t[100];const uint64_t len=r[10]>sizeof t-1?sizeof t-1:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}t[len]=0;for(char* q=t;*q;++q)if(uint8_t(*q)<32)*q=' ';copystr(myh.title,t[0]?t:"Program",sizeof myh.title);dirty=true;r[14]=0;return true;}
 if(n==105||n==111){clk::Civil c;if(!local_now(c)){r[14]=~0ull;return true;}r[14]=n==105?uint64_t(c.hour)*10000+uint64_t(c.minute)*100+c.second:uint64_t(c.year)*10000+uint64_t(c.month)*100+uint64_t(c.day);return true;}
 if(n==109){myh.every=r[9]?(r[9]<20?20:r[9]>3600000?3600000:r[9]):0;myh.last=optical::now_ms();r[14]=0;return true;}
 if(n==110){auto& w=windows[my_window];int a=int(int32_t(r[9])),b=int(int32_t(r[10]));if(a<200)a=200;if(b<120)b=120;if(!w.max){w.w=a;w.h=b;fit(w);}dirty=true;r[14]=0;return true;}
 return false;
}
void my_close_now(){
 if(myh.program){userland::select(my_slot);userland::unload();myh.program=false;}
 myh.quit=myh.capture=myh.told=false;myh.every=myh.stuck=0;auto& w=windows[my_window];w.open=false;w.hidden=false;focus_visible_window();log("PROGRAM: closed\n");dirty=true;
 if(myh.next[0]){static char p[512];copystr(p,myh.next,sizeof p);myh.next[0]=0;if(optical::now_ms()-myh.asked<60000)my_open(p);}   // the question was answered soon enough
}
bool my_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!myh.program)return false;
 const auto& w=windows[my_window];userland::select(my_slot);const bool was_busy=userland::busy();
 const bool alive=userland::call(type,a,b,c,uint64_t(uint32_t(w.h))<<32|uint32_t(w.w));
 if(alive&&(!myh.quit||(userland::busy()&&!was_busy)))return true;
 if(!alive&&!myh.quit){static char t[200];copystr(t,myh.title,sizeof t);tu_cat(t,sizeof t," stopped working and was closed. MOKI is fine.");myh.next[0]=0;my_close_now();show_dialog("Program",t);return false;}
 if(prog_drawing)return true;                                            // not while its window is being painted: my_tick does it
 my_close_now();return false;
}
bool my_ret(){userland::select(my_slot);return !userland::busy()&&userland::mail()->ret;}
const uint8_t* my_read(const char* p,size_t& size,const char*& why){       // the whole program file, from any drive
 static uint8_t image[my_max];why=nullptr;uint64_t n=0;
 if(is_z_path(p)){
  if(!hook_up(p)||!hooks(p).rbegin){why=hook_off(p);return nullptr;}
  if((why=hooks(p).rbegin(p,n)))return nullptr;
  uint64_t at=0;while(at<n&&n<=my_max){uint32_t got=0;why=hooks(p).rchunk(image+at,uint32_t(n-at<65536?n-at:65536),got);if(why||!got)break;at+=got;}
  if(hooks(p).rend)hooks(p).rend();if(!why&&n<=my_max&&at<n)why="The file could not be read to its end.";
 }else{const uint64_t r=progfs::read(kernel_fs,p,image,my_max,why);if(r==progfs::MISSING)why="That file is not there.";else if(r==progfs::TOO_BIG)n=~0ull;else if(r!=progfs::FAIL)n=r;else if(!why)why="The file could not be read.";}
 if(why)return nullptr;if(n>my_max){why="The program is too big. 8 MB is the most.";return nullptr;}
 size=size_t(n);return image;
}
// Opens a program. One that is already open is asked to close first; it may want to ask something, then the new one waits.
void my_open(const char* path){
 menu=false;dirty=true;auto& w=windows[my_window];
 if(myh.program){
  if(jfs::same(path,myh.path)){w.open=true;w.hidden=false;focus_window(my_window);return;}
  copystr(myh.next,path,sizeof myh.next);w.hidden=false;focus_window(my_window);myh.asked=optical::now_ms();my_call(EE_CLOSE);return;}
 size_t size=0;const char* why=nullptr;const uint8_t* f=my_read(path,size,why);
 static char t[400];const auto no=[&](const char* s){copystr(t,"MOKI cannot open ",sizeof t);tu_cat(t,sizeof t,burner::leaf(path));tu_cat(t,sizeof t,".\n");tu_cat(t,sizeof t,s);show_dialog("Program",t);};
 if(!f){no(why);return;}
 userland::select(my_slot);
 {static elf::Plan plan;if(const char* e=elf::plan(f,size,userland::cur->base+0x1000,userland::cur->base+0x10000000ull,16000,plan,true)){no(jfs::same(e,"THE PROGRAM WANTS MEMORY IT MAY NOT HAVE.")?"It was made for another place in MOKI. Programs made with the toolkit work here.":"It is not a program that MOKI can run.");log("PROGRAM: ");log(e);log("\n");return;}}
 if(!userland::load(f,size)){no("There is not enough memory.");return;}
 userland::procs[my_slot].gui_call=&my_syscall;userland::cur->extra_allowed=0;userland::cur->budget=1000;
 myh.program=true;myh.quit=myh.capture=false;myh.every=0;myh.hover_control=-1;myh.ox=myh.oy=-1;copystr(myh.path,path,sizeof myh.path);
 copystr(myh.title,burner::leaf(path),sizeof myh.title);if(const size_t l=jfs::length(myh.title);l>4)myh.title[l-4]=0;
 log("PROGRAM: ");log(path);log("\n");if(!w.max){w.w=480;w.h=360;}w.open=true;w.hidden=false;fit(w);focus_window(my_window);
 userland::Whole now;my_call(EE_OPEN);
}
void my_request_close(){if(!myh.program){my_close_now();return;}myh.next[0]=0;userland::select(my_slot);
 if(userland::busy()){if(myh.told){my_close_now();return;}if(!myh.stuck)myh.stuck=optical::now_ms();}      // it hangs: the second X closes it (my_tick tells so)
 my_call(EE_CLOSE);dirty=true;}
void paint_my_frame(const Window& w){tu_paint_frame(w,my_window,myh.title,console_icon_16,myh.hover_control);}
void paint_my(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;my_call(PE_PAINT,uint64_t(w.w),uint64_t(w.h));prog_drawing=false;tu_clip=saved;}
void my_key(char c){if(my_call(PE_KEY,uint64_t(uint8_t(c)),(key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u)))dirty=true;}
void my_mouse_call(uint64_t type){const auto& w=windows[my_window];if(my_call(type,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),(key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u)))dirty=true;else myh.capture=false;}
void my_press(){myh.capture=true;myh.lx=pointer_x;myh.ly=pointer_y;my_mouse_call(EE_DOWN);}
bool my_mouse_active(){return myh.capture;}
void my_mouse(bool held){
 if(!myh.program||!windows[my_window].open){myh.capture=false;return;}
 if(held){if(pointer_x==myh.lx&&pointer_y==myh.ly)return;myh.lx=pointer_x;myh.ly=pointer_y;my_mouse_call(EE_MOVE);return;}
 myh.capture=false;my_mouse_call(EE_UP);
}
void my_wheel(int ticks){if(!myh.program||focus!=my_window||windows[my_window].hidden||menu||file_menu||file_dialog!=FileDialog::None||window_at_pointer()!=my_window)return;if(my_call(EE_WHEEL,uint64_t(int64_t(ticks))))dirty=true;}
bool my_hover(){
 const int ctl=tu_control_under_pointer(my_window);bool changed=ctl!=myh.hover_control;myh.hover_control=ctl;
 if(!myh.program||windows[my_window].hidden)return changed;const auto& w=windows[my_window];
 const bool in=!menu&&!file_menu&&window_at_pointer()==my_window&&pointer_y>=w.y+31;const int x=in?pointer_x-w.x:-1,y=in?pointer_y-w.y:-1;
 if(x==myh.ox&&y==myh.oy)return changed;myh.ox=x;myh.oy=y;userland::select(my_slot);if(userland::busy())return changed;
 if(my_call(PE_HOVER,uint64_t(int64_t(x)),uint64_t(int64_t(y)))&&my_ret())changed=true;return changed;
}
void my_tick(){
 if(!myh.program)return;userland::select(my_slot);
 if(userland::busy()){if(myh.stuck&&!myh.told&&optical::now_ms()-myh.stuck>3000){myh.told=true;static char t[260];copystr(t,myh.title,sizeof t);tu_cat(t,sizeof t," is busy and does not answer. Give it a little time, or press its X again to close it anyway. What was not saved is then lost.");show_dialog("Program",t);}return;}
 myh.stuck=0;myh.told=false;
 if(myh.quit){my_close_now();return;}
 if(!myh.every)return;const uint64_t t=optical::now_ms();if(t-myh.last<myh.every)return;const uint64_t d=t-myh.last;myh.last=t;
 if(my_call(11,d)&&!windows[my_window].hidden)dirty=true;
}
void my_finished(){if(myh.program&&(myh.quit||!userland::procs[my_slot].resident)){const bool crashed=!myh.quit;my_close_now();if(crashed)show_dialog("Program","The program stopped working and was closed. MOKI is fine.");}}
#else
void my_open(const char*){}
void my_request_close(){}
void paint_my_frame(const Window&){}
void paint_my(const Window&){}
void my_key(char){}
void my_press(){}
bool my_mouse_active(){return false;}
void my_mouse(bool){}
void my_wheel(int){}
bool my_hover(){return false;}
void my_tick(){}
#endif
