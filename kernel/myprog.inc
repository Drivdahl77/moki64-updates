// The window for programs made with the toolkit (toolkit/, 0.93.0): any .APP file on C:, B:, D: or Z: that is not one of MOKI's own. One at a time.
// Included inside namespace gui by kernel/desktop.inc, after edit.inc. The program has part 17 (index 16) and the permissions of PROGRAM.
// Events: 1 paint, 2 key(c,mods), 4 mouse over(x,y) -> 1 if it looks different now, 5 down(x,y,mods), 6 moved, 7 up, 8 wheel, 9 start, 10 close, 11 tick(ms);
// d is always the window's size. Calls besides those of the others: 109 every(ms): event 11 so often, 110 size(w,h), 111 the date.
#ifdef MOKI_USERLAND
constexpr unsigned my_slot=16,code_slot=17;constexpr uint32_t my_max=8u<<20;
extern "C" const uint8_t console_icon_16[];
struct MyHost{bool program,capture,quit;int hover_control,lx,ly,ox,oy;uint64_t every,last,asked,stuck;bool told;char title[100],path[512],next[512];};
MyHost myhs[2];                                                          // 0: a program of the person's own; 1: Moki Code (0.95.0), which has part 18 and its own window
char code_run[512],code_file[512],code_last[512];uint64_t code_fault=0;                 // what Moki Code asked to run, what it is to open, and where a program of the person's own crashed
void my_open(const char* path);
bool my_syscall(uint64_t* r){
 const uint64_t n=r[14];const int k=userland::cur==&userland::procs[code_slot]?1:0;
 if(n==7){const uint64_t len=r[10]>32768?32768:r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}clip_put((my_window+k),reinterpret_cast<const char*>(r[9]),uint32_t(len));r[14]=0;return true;}
 if((n>=3&&n<=6)||n==8||n==17||n==18||(n>=20&&n<=23)||n==28)return calc_syscall(r);
 if(n==10){r[14]=optical::now_ms();return true;}
 if(n==13){myhs[k].quit=true;r[14]=0;return true;}
 if(n==14){char t[100];const uint64_t len=r[10]>sizeof t-1?sizeof t-1:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}t[len]=0;for(char* q=t;*q;++q)if(uint8_t(*q)<32)*q=' ';copystr(myhs[k].title,t[0]?t:"Program",sizeof myhs[k].title);dirty=true;r[14]=0;return true;}
 if(n==105||n==111){clk::Civil c;if(!local_now(c)){r[14]=~0ull;return true;}r[14]=n==105?uint64_t(c.hour)*10000+uint64_t(c.minute)*100+c.second:uint64_t(c.year)*10000+uint64_t(c.month)*100+uint64_t(c.day);return true;}
 if(n==109){myhs[k].every=r[9]?(r[9]<20?20:r[9]>3600000?3600000:r[9]):0;myhs[k].last=optical::now_ms();r[14]=0;return true;}
 if(n==110){auto& w=windows[(my_window+k)];int a=int(int32_t(r[9])),b=int(int32_t(r[10]));if(a<200)a=200;if(b<120)b=120;if(!w.max){w.w=a;w.h=b;fit(w);}dirty=true;r[14]=0;return true;}
 if(n==15)return edit_syscall(r);                                         // letters of one width
 if(k==1&&n==112){char t[512];const uint64_t len=r[10]>sizeof t-1?sizeof t-1:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}t[len]=0;copystr(code_run,t,sizeof code_run);r[14]=0;return true;}      // my_tick opens it
 if(k==1&&n==113){const size_t len=jfs::length(code_file);if(!len||r[10]<=len||!userland::in_program(r[9],len+1)){r[14]=0;return true;}__builtin_memcpy(reinterpret_cast<void*>(r[9]),code_file,len+1);code_file[0]=0;r[14]=len;return true;}
 return false;
}
void my_close_now(int k){
 if(myhs[k].program){userland::select((my_slot+unsigned(k)));userland::unload();myhs[k].program=false;}
 myhs[k].quit=myhs[k].capture=myhs[k].told=false;myhs[k].every=myhs[k].stuck=0;auto& w=windows[(my_window+k)];w.open=false;w.hidden=false;focus_visible_window();log("PROGRAM: closed\n");dirty=true;
 if(myhs[k].next[0]){static char p[512];copystr(p,myhs[k].next,sizeof p);myhs[k].next[0]=0;if(optical::now_ms()-myhs[k].asked<60000)my_open(p);}   // the question was answered soon enough
}
bool my_call(int k,uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!myhs[k].program)return false;
 const auto& w=windows[(my_window+k)];userland::select((my_slot+unsigned(k)));const bool was_busy=userland::busy();
 const bool alive=userland::call(type,a,b,c,uint64_t(uint32_t(w.h))<<32|uint32_t(w.w));
 if(alive&&(!myhs[k].quit||(userland::busy()&&!was_busy)))return true;
 if(!alive&&!myhs[k].quit){const bool own=!k&&myhs[1].program&&code_last[0]&&jfs::same(code_last,myhs[0].path);if(own){code_fault=userland::fault_rip;myhs[k].next[0]=0;my_close_now(k);windows[my_window+1].hidden=false;focus_window(my_window+1);return false;}      // Moki Code says where it crashed
  static char t[200];copystr(t,myhs[k].title,sizeof t);tu_cat(t,sizeof t," stopped working and was closed. MOKI is fine.");myhs[k].next[0]=0;my_close_now(k);show_dialog("Program",t);return false;}
 if(prog_drawing)return true;                                            // not while its window is being painted: my_tick does it
 my_close_now(k);return false;
}
bool my_ret(int k){userland::select((my_slot+unsigned(k)));return !userland::busy()&&userland::mail()->ret;}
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
 constexpr int k=0;menu=false;dirty=true;auto& w=windows[(my_window+k)];
 if(myhs[k].program){
  if(jfs::same(path,myhs[k].path)){w.open=true;w.hidden=false;focus_window((my_window+k));return;}
  copystr(myhs[k].next,path,sizeof myhs[k].next);w.hidden=false;focus_window((my_window+k));myhs[k].asked=optical::now_ms();my_call(k,EE_CLOSE);return;}
 size_t size=0;const char* why=nullptr;const uint8_t* f=my_read(path,size,why);
 static char t[400];const auto no=[&](const char* s){copystr(t,"MOKI cannot open ",sizeof t);tu_cat(t,sizeof t,burner::leaf(path));tu_cat(t,sizeof t,".\n");tu_cat(t,sizeof t,s);show_dialog("Program",t);};
 if(!f){no(why);return;}
 userland::select((my_slot+unsigned(k)));
 {static elf::Plan plan;if(const char* e=elf::plan(f,size,userland::cur->base+0x1000,userland::cur->base+0x10000000ull,16000,plan,true)){no(jfs::same(e,"THE PROGRAM WANTS MEMORY IT MAY NOT HAVE.")?"It was made for another place in MOKI. Programs made with the toolkit work here.":"It is not a program that MOKI can run.");log("PROGRAM: ");log(e);log("\n");return;}}
 if(!userland::load(f,size)){no("There is not enough memory.");return;}
 userland::procs[(my_slot+unsigned(k))].gui_call=&my_syscall;userland::cur->extra_allowed=0;userland::cur->budget=1000;
 myhs[k].program=true;myhs[k].quit=myhs[k].capture=false;myhs[k].every=0;myhs[k].hover_control=-1;myhs[k].ox=myhs[k].oy=-1;copystr(myhs[k].path,path,sizeof myhs[k].path);
 copystr(myhs[k].title,burner::leaf(path),sizeof myhs[k].title);if(const size_t l=jfs::length(myhs[k].title);l>4)myhs[k].title[l-4]=0;
 log("PROGRAM: ");log(path);log("\n");if(!w.max){w.w=480;w.h=360;}w.open=true;w.hidden=false;fit(w);focus_window((my_window+k));
 userland::Whole now;my_call(k,EE_OPEN);
}
void my_request_close(int k){if(!myhs[k].program){my_close_now(k);return;}myhs[k].next[0]=0;userland::select((my_slot+unsigned(k)));
 if(userland::busy()){if(myhs[k].told){my_close_now(k);return;}if(!myhs[k].stuck)myhs[k].stuck=optical::now_ms();}      // it hangs: the second X closes it (my_tick tells so)
 my_call(k,EE_CLOSE);dirty=true;}
void paint_my_frame(int k,const Window& w){tu_paint_frame(w,(my_window+k),myhs[k].title,console_icon_16,myhs[k].hover_control);}
void paint_my(int k,const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;my_call(k,PE_PAINT,uint64_t(w.w),uint64_t(w.h));prog_drawing=false;tu_clip=saved;}
void my_key(int k,char c){if(my_call(k,PE_KEY,uint64_t(uint8_t(c)),(key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u)))dirty=true;}
void my_mouse_call(int k,uint64_t type){const auto& w=windows[(my_window+k)];if(my_call(k,type,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),(key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u)))dirty=true;else myhs[k].capture=false;}
void my_press(int k){myhs[k].capture=true;myhs[k].lx=pointer_x;myhs[k].ly=pointer_y;my_mouse_call(k,EE_DOWN);}
bool my_mouse_active(){return myhs[0].capture||myhs[1].capture;}
void my_mouse(bool held){
 const int k=myhs[1].capture?1:0;
 if(!myhs[k].program||!windows[(my_window+k)].open){myhs[k].capture=false;return;}
 if(held){if(pointer_x==myhs[k].lx&&pointer_y==myhs[k].ly)return;myhs[k].lx=pointer_x;myhs[k].ly=pointer_y;my_mouse_call(k,EE_MOVE);return;}
 myhs[k].capture=false;my_mouse_call(k,EE_UP);
}
void my_wheel(int ticks){const int k=focus==my_window+1?1:0;if(!myhs[k].program||focus!=(my_window+k)||windows[(my_window+k)].hidden||menu||file_menu||file_dialog!=FileDialog::None||window_at_pointer()!=(my_window+k))return;if(my_call(k,EE_WHEEL,uint64_t(int64_t(ticks))))dirty=true;}
bool my_hover_one(int k){
 const int ctl=tu_control_under_pointer((my_window+k));bool changed=ctl!=myhs[k].hover_control;myhs[k].hover_control=ctl;
 if(!myhs[k].program||windows[(my_window+k)].hidden)return changed;const auto& w=windows[(my_window+k)];
 const bool in=!menu&&!file_menu&&window_at_pointer()==(my_window+k)&&pointer_y>=w.y+31;const int x=in?pointer_x-w.x:-1,y=in?pointer_y-w.y:-1;
 if(x==myhs[k].ox&&y==myhs[k].oy)return changed;myhs[k].ox=x;myhs[k].oy=y;userland::select((my_slot+unsigned(k)));if(userland::busy())return changed;
 if(my_call(k,PE_HOVER,uint64_t(int64_t(x)),uint64_t(int64_t(y)))&&my_ret(k))changed=true;return changed;
}
void my_tick_one(int k){
 if(!myhs[k].program)return;userland::select((my_slot+unsigned(k)));
 if(userland::busy()){if(myhs[k].stuck&&!myhs[k].told&&optical::now_ms()-myhs[k].stuck>3000){myhs[k].told=true;static char t[260];copystr(t,myhs[k].title,sizeof t);tu_cat(t,sizeof t," is busy and does not answer. Give it a little time, or press its X again to close it anyway. What was not saved is then lost.");show_dialog("Program",t);}return;}
 myhs[k].stuck=0;myhs[k].told=false;
 if(myhs[k].quit){my_close_now(k);return;}
 if(!myhs[k].every)return;const uint64_t t=optical::now_ms();if(t-myhs[k].last<myhs[k].every)return;const uint64_t d=t-myhs[k].last;myhs[k].last=t;
 if(my_call(k,11,d)&&!windows[(my_window+k)].hidden)dirty=true;
}
void my_finished(int k){if(myhs[k].program&&(myhs[k].quit||!userland::procs[(my_slot+unsigned(k))].resident)){const bool crashed=!myhs[k].quit;my_close_now(k);if(crashed)show_dialog("Program","The program stopped working and was closed. MOKI is fine.");}}
bool my_hover(){const bool a=my_hover_one(0),b=my_hover_one(1);return a||b;}
void my_tick(){
 if(code_run[0]){                                                        // Moki Code built a program: the old one goes, the new one opens
  static char p[512];copystr(p,code_run,sizeof p);code_run[0]=0;copystr(code_last,p,sizeof code_last);code_fault=0;
  if(myhs[0].program){userland::select(my_slot);const bool stuck=userland::busy();copystr(myhs[0].next,p,sizeof p);myhs[0].asked=optical::now_ms();windows[my_window].hidden=false;focus_window(my_window);if(stuck)my_close_now(0);else my_call(0,EE_CLOSE);}
  else my_open(p);}
 my_tick_one(0);my_tick_one(1);
 if(code_fault&&myhs[1].program){userland::select(code_slot);if(!userland::busy()){const uint64_t at=code_fault;code_fault=0;my_call(1,13,at);dirty=true;}}}
// Opens Moki Code; with a path, that file in it.
extern "C" const uint8_t app_code_start[],app_code_end[];
bool code_open(const char* path){
 constexpr int k=1;menu=false;dirty=true;auto& w=windows[my_window+1];auto& h=myhs[1];copystr(code_file,path?path:"",sizeof code_file);
 if(h.program){w.open=true;w.hidden=false;focus_window(my_window+1);if(path)my_call(k,12);return true;}
 programs_fill();
 userland::select(code_slot);
 if(!userland::load(app_code_start,size_t(app_code_end-app_code_start))){show_dialog("Moki Code","There is not enough memory to open Moki Code.");return false;}
 userland::procs[code_slot].gui_call=&my_syscall;userland::cur->extra_allowed=0;userland::cur->budget=1000;
 h.program=true;h.quit=h.capture=h.told=false;h.every=h.stuck=0;h.hover_control=-1;h.ox=h.oy=-1;h.next[0]=0;copystr(h.title,"Moki Code",sizeof h.title);
 log("CODE: opened\n");w.open=true;w.hidden=false;fit(w);focus_window(my_window+1);
 userland::Whole now;if(my_call(k,EE_OPEN)&&path)my_call(k,12);return true;}
#else
void my_open(const char*){}
bool code_open(const char*){return false;}
void my_request_close(int){}
void paint_my_frame(int,const Window&){}
void paint_my(int,const Window&){}
void my_key(int,char){}
void my_press(int){}
bool my_mouse_active(){return false;}
void my_mouse(bool){}
void my_wheel(int){}
bool my_hover(){return false;}
void my_tick(){}
#endif
