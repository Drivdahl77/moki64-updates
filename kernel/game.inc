// MOKI 64 0.65.0: the window for games that run as programs outside the kernel (the second program slot).
// Solitaire is the first. Included inside namespace gui by kernel/desktop.inc, after calc.inc.
// The program draws the inside of the window through the same box and text calls the Calculator program uses.
#ifdef MOKI_USERLAND
extern "C" const uint8_t calc_icon_16[];
struct GameState{bool program=false;int hover_control=-1;bool prog_in=false;const char* title="Solitaire";const char* score=nullptr;bool capture=false;int lx=-9999,ly=-9999;bool ticks=false,calm=false;uint64_t last_ms=0;};   // ticks: the game wants event 9 about 30 times a second; calm: it says itself (ret=1) when that needs a new picture
GameState gms;
constexpr int game_w=820,game_h=680;
bool game_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if((n>=3&&n<=6)||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);                         // box, text, text width, font metrics, the window canvas
 if(n==10){uint32_t lo,hi;asm volatile("rdtsc":"=a"(lo),"=d"(hi));r[14]=(uint64_t(hi)<<32)|lo;return true;}   // a number that differs every time
 if(n==107){r[14]=key_held[r[9]&0xff]&&focus==game_window?1:0;return true;}                                  // key_down(scan code, +128 for the grey keys)
 if(n==108){synth::set(hdax::engine,r[9],r[10],r[11]);r[14]=hdax::engine_failed?0:1;return true;}   // engine sound (pitch in 1/16 Hz, loudness, wind): game_sound() does the rest
 if((n==120||n==121)&&gms.score){                                                                            // 0.112.0: the game's own small file in the person's folder, and no other: get(buffer, room) -> bytes, put(text, length) -> 0
  char f[64];accounts::personal_file(session.in?&session:nullptr,gms.score,f,sizeof f);char t[256];r[14]=n==120?0:~0ull;
  if(!filesystem.mounted)return true;
  if(n==121){const uint64_t len=r[10];if(len&&len<=sizeof t&&!filesystem.failed&&userland::from_user(t,r[9],len)&&filesystem.store_text(f,t,uint32_t(len)))r[14]=0;return true;}
  const int id=filesystem.resolve(f);if(id<0||filesystem.entries()[id].kind!=1)return true;
  const uint64_t len=filesystem.entries()[id].size;if(!len||len>sizeof t||len>r[10]||!userland::in_program(r[9],len)||!filesystem.read_at(unsigned(id),0,t,size_t(len)))return true;
  uint8_t* d=reinterpret_cast<uint8_t*>(r[9]);for(uint64_t i=0;i<len;++i)d[i]=uint8_t(t[i]);
  r[14]=len;return true;}
 return false;
}
bool game_prog_call(uint64_t type,uint64_t a=0,uint64_t b=0){
 if(!gms.program)return false;
 userland::select(1);
 if(userland::call(type,a,b))return true;
 gms.program=false;log("GAME: the program stopped\n");
 auto& w=windows[game_window];w.open=false;w.hidden=false;focus_visible_window();dirty=true;
 return false;
}
void game_sound();
// Loads the game: the file in C:\GAMES first, else the copy built into the kernel. Returns false if neither works.
bool game_launch_program(const char* path,const uint8_t* builtin_from,const uint8_t* builtin_to,const char* title,const char* want=nullptr){
 userland::select(1);
 auto& w=windows[game_window];
 if(gms.program&&userland::procs[1].resident&&!jfs::same(gms.title,title)){userland::unload();gms.program=false;synth::set(hdax::engine,0,0,0);game_sound();}   // one game at a time: they share a place in memory
 if(gms.program&&userland::procs[1].resident){w.open=true;w.hidden=false;focus_window(game_window);dirty=true;return true;}
 size_t fsize=0;const uint8_t* img=userland::file_image(path,fsize);
 if(img&&want){                                                          // 0.113.0: a copy without these words was installed by an older MOKI: the built-in game is the newer one
  const size_t l=jfs::length(want);bool has=false;for(size_t i=0;i+l<=fsize&&!has;++i){has=true;for(size_t k=0;k<l&&has;++k)has=img[i+k]==uint8_t(want[k]);}
  if(!has)img=nullptr;}
 bool from_file=img!=nullptr;
 if(!img){img=builtin_from;fsize=size_t(builtin_to-builtin_from);}
 if(from_file&&!userland::load(img,fsize)){log("GAME: the file did not load; using the built-in copy\n");from_file=false;img=builtin_from;fsize=size_t(builtin_to-builtin_from);}
 if(!from_file&&!userland::load(img,fsize))return false;
 log(from_file?"GAME LOADED FROM ":"GAME LOADED FROM THE BUILT-IN COPY (");if(from_file)log(path);else log(title);if(!from_file)log(")");log("\n");
 userland::procs[1].gui_call=&game_syscall;gms.program=true;gms.hover_control=-1;gms.prog_in=false;gms.title=title;gms.ticks=gms.calm=false;gms.score=nullptr;gms.last_ms=0;gms.capture=false;userland::cur->extra_allowed=0;
 if(!w.open){w.open=true;w.hidden=false;if(!w.max){w.w=game_w;w.h=game_h;}}
 menu=false;fit(w);focus_window(game_window);dirty=true;log("GAME: running as a program outside the kernel\n");
 return true;
}
void solitaire_launch(){game_launch_program("C:\\GAMES\\SOLITAIRE.APP",app_game_start,app_game_end,"Solitaire");}
void hearts_launch(){game_launch_program("C:\\GAMES\\HEARTS.APP",app_hearts_start,app_hearts_end,"Hearts");}
void blackjack_launch(){                                                 // 0.112.0
 if(!game_launch_program("C:\\GAMES\\BLACKJACK.APP",app_blackjack_start,app_blackjack_end,"Blackjack","BLACKJACK 2"))return;
 gms.ticks=gms.calm=true;gms.score="BLACKJACK.TXT";
}
void bowling_launch(){                                                   // 0.114.0: the sound goes through call 108, like Flight's engine
 if(!game_launch_program("C:\\GAMES\\BOWLING.APP",app_bowling_start,app_bowling_end,"Bowling","BOWLING 1"))return;
 gms.ticks=gms.calm=true;gms.score="BOWLING.TXT";
}
void flight_launch(){
 auto& w=windows[game_window];const bool was=w.open;
 if(!game_launch_program("C:\\APPS\\FLIGHT.APP",app_flight_start,app_flight_end,"Moki Flight"))return;
 userland::procs[1].extra_allowed=perm::Files;userland::procs[1].budget=1000;gms.ticks=true;
 if(!was&&!w.max){w.w=width*4/5;w.h=height*4/5;w.x=(width-w.w)/2;w.y=(height-panel-w.h)/2;if(w.y<0)w.y=0;fit(w);}
}
// 0.78.0: the engine sound runs only while the game that asked for it is in front, and gives way to music.
void game_sound(){
 using namespace hdax;const auto& w=windows[game_window];
 const bool want=gms.program&&gms.ticks&&w.open&&!w.hidden&&focus==game_window&&(engine.want_loud||engine.want_noise);
 if(want&&!P.held)engine_start();
 else if(!want&&P.synth)pl_stop();
 if(P.synth)pl_tick();
}
// From the desktop loop: tells a game that wants it how much time has passed, and how big its window is.
void game_tick(){
 game_sound();
 auto& w=windows[game_window];
 if(!gms.ticks||!gms.program||!w.open||w.hidden||focus!=game_window)return;
 const uint64_t ms=perf::ticks()/(tsc_per_ms?tsc_per_ms:1000000);uint64_t d=33;
 if(gms.last_ms){d=ms-gms.last_ms;if(d<33)return;if(d>200)d=200;}
 userland::select(1);if(userland::busy())return;
 gms.last_ms=ms;
 if(game_prog_call(9,d,(uint64_t(uint32_t(w.h))<<32)|uint32_t(w.w))){userland::select(1);if(!userland::busy()&&(!gms.calm||userland::mail()->ret))dirty=true;}
}
void game_request_close(){
 if(gms.program){userland::select(1);userland::unload();gms.program=false;synth::set(hdax::engine,0,0,0);game_sound();}
 auto& w=windows[game_window];w.open=false;w.hidden=false;focus_visible_window();log("GAME: closed\n");dirty=true;
}
void paint_game_frame(const Window& w){tu_paint_frame(w,game_window,gms.title,calc_icon_16,gms.hover_control);}
void paint_game(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 game_prog_call(PE_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
// 0.65.6: the mouse button goes down in the game window: tell the program, and keep telling it about moves and the release
void game_press(const Window& w){
 gms.capture=true;gms.lx=pointer_x;gms.ly=pointer_y;
 if(game_prog_call(5,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;else gms.capture=false;
}
bool game_mouse_active(){return gms.capture;}
void game_mouse(bool held){
 auto& w=windows[game_window];
 if(!gms.program||!w.open){gms.capture=false;return;}
 if(held){
  if(pointer_x==gms.lx&&pointer_y==gms.ly)return;
  gms.lx=pointer_x;gms.ly=pointer_y;
  if(game_prog_call(6,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;else gms.capture=false;
  return;
 }
 gms.capture=false;
 if(game_prog_call(7,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;
}
void game_key(char c){if(game_prog_call(PE_KEY,uint64_t(uint8_t(c)),key_ctrl?1:0))dirty=true;}
bool game_hover(){
 const int ctl=tu_control_under_pointer(game_window);const bool changed=ctl!=gms.hover_control;gms.hover_control=ctl;return changed;
}
#else
void solitaire_launch(){}
void hearts_launch(){}
void blackjack_launch(){}
void bowling_launch(){}
void flight_launch(){}
void game_tick(){}
void game_request_close(){}
void paint_game_frame(const Window&){}
void paint_game(const Window&){}
void game_press(const Window&){}
bool game_mouse_active(){return false;}
void game_mouse(bool){}
void game_key(char){}
bool game_hover(){return false;}
#endif
