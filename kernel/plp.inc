// MOKI 64 0.66.26: the Player as a program outside the kernel (apps/user/player_app.cpp, installed as C:\APPS\PLAYER.APP;
// the seventh program slot). The program is the window, the song list and the playlist. The sound chip driver (kernel/hda.inc)
// stays in the kernel; the program asks for it through calls 38 to 43. The music keeps playing when the window is closed:
// the program then stays loaded (hidden) until the last song ends.
// If the program cannot be loaded, the built-in Player (kernel/player.inc) is used instead.
// Included inside namespace gui by kernel/desktop.inc, after bkp.inc.
#ifdef MOKI_USERLAND
struct PlpHost{bool program=false,dragging=false,quick=false;uint64_t tick_at=0;int hx=-9999,hy=-9999;int hover_control=-1;TuClick click{};};
PlpHost plh;
enum PlpEv:uint64_t{PL_PAINT=1,PL_KEY=2,PL_CLICK=3,PL_HOVER=4,PL_DRAG=6,PL_RELEASE=7,PL_WHEEL=8,PL_OPEN=9,PL_TICK=11};
constexpr unsigned plp_slot=6;
// 117 eq_set(sliders and switch in one number, peq::pack); 118 eq_meters: how loud each of the six parts is, a byte each (0.100.0).
// PL_TICK's first number is 1 when the program is about to be put away: last chance to save. An answer with 2 in it asks for quicker ticks.
// Call 38 snd_play(path,output) 0/~0 (why: call 28); 39 snd_ctl(op,arg): 0 stop,1 pause,2 resume,3 volume %;
// 40 snd_status: state(2 bits) held<<2 finished<<3 broken<<4 volume<<8 seconds<<16 length<<36 progress(0..255)<<56 (finished and broken are read once);
// 41 snd_format: channels | rate<<8 | bits<<40; 42 music_root(buf,cap): the person's own music folder; 43 set_clip(x,y,w,h) inside the window.
bool plp_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==38){
  char path[512];
  if(!progfs_path(r[9],path)){r[14]=~0ull;return true;}
  const int out=int(r[10]>2?0:r[10]);
  const bool ok=hdax::pl_start(path,out,true);
  if(!ok)progfs_set_err(hdax::msg[0]?hdax::msg:"That song could not be played.");
  r[14]=ok?0:~0ull;return true;}
 if(n==39){
  switch(r[9]){case 0:hdax::pl_stop();break;case 1:hdax::pl_pause(true);break;case 2:hdax::pl_pause(false);break;case 3:hdax::pl_set_volume(unsigned(r[10]>100?100:r[10]));break;default:break;}
  dirty=true;r[14]=0;return true;}
 if(n==40){
  using hdax::P;
  if(P.synth){r[14]=(uint64_t(P.volume&127u)<<8)|(exchange.mounted?32u:0u)|(d_mounted()?64u:0u);return true;}   // the engine sound is not a song
  uint64_t v=uint64_t(P.state&3)|(P.held?4u:0u)|(P.finished?8u:0u)|(P.broken?16u:0u)|(uint64_t(P.volume&127u)<<8)|(exchange.mounted?32u:0u)|(d_mounted()?64u:0u);   // 32: there is a drive in B:, 64: a disc in D:
  uint64_t s=hdax::pl_seconds(),l=hdax::pl_length();if(s>0xfffffu)s=0xfffffu;if(l>0xfffffu)l=0xfffffu;
  uint64_t prog=0;
  if(P.held&&P.total_frames){uint64_t pl=hdax::pl_played();if(pl>P.total_frames)pl=P.total_frames;prog=pl*255/P.total_frames;}
  v|=(s<<16)|(l<<36)|(prog<<56);
  P.finished=false;P.broken=false;
  r[14]=v;return true;}
 if(n==41){using hdax::P;r[14]=P.held&&!P.synth?(uint64_t(P.w.channels&255u)|(uint64_t(P.w.rate)<<8)|(uint64_t(P.w.bits&255u)<<40)):0;return true;}
 if(n==42){
  const uint64_t cap=r[10];if(cap<2||!userland::in_program(r[9],cap)){r[14]=~0ull;return true;}
  char t[200];
  if(session.in){accounts::home_path(session.name,t,sizeof t);append(t,sizeof t,"\\MUSIC");}else copystr(t,"C:\\MUSIC",sizeof t);
  char* d=reinterpret_cast<char*>(r[9]);uint64_t i=0;for(;t[i]&&i+1<cap;++i)d[i]=t[i];d[i]=0;r[14]=i;return true;}
 if(n==117){hdax::eq_set(peq::unpack(r[9]));r[14]=0;return true;}
 if(n==118){r[14]=hdax::eq_meters();return true;}
 if(n==43){
  if(!prog_drawing){r[14]=~0ull;return true;}
  const auto& w=windows[player_window];
  int x=prog_ox+int(int32_t(r[9])),y=prog_oy+int(int32_t(r[10])),x2=x+int(int32_t(r[11])),y2=y+int(int32_t(r[5]));
  const int ix=w.x+1,iy=w.y+31,ix2=w.x+w.w-1,iy2=w.y+w.h-1;
  if(x<ix)x=ix;if(y<iy)y=iy;if(x2>ix2)x2=ix2;if(y2>iy2)y2=iy2;
  if(x2<x)x2=x;if(y2<y)y2=y;
  tu_clip={x,y,x2-x,y2-y};r[14]=0;return true;}
 if((n>=3&&n<=6)||n==8||n==17||n==18||n==9||(n>=20&&n<=30))return calc_syscall(r);   // drawing, text widths, files (calc_syscall's set_width moves the Calculator window; not used here)
 if(n==7){r[14]=~0ull;return true;}
 return false;
}
void plp_unload(){
 if(plh.program){userland::select(plp_slot);userland::unload();plh.program=false;}
 plh.hover_control=-1;plh.dragging=plh.quick=false;
}
bool plp_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!plh.program)return false;
 userland::select(plp_slot);
 if(userland::call(type,a,b,c))return true;
 log("PLAYER: the program stopped; the Player window shows that it is not running\n");
 plh.program=false;plh.hover_control=-1;plh.dragging=plh.quick=false;hdax::pl_stop();dirty=true;return false;
}
// Loads C:\APPS\PLAYER.APP (else the built-in copy). Returns false when the program could not be started.
bool plp_load(){
 userland::select(plp_slot);
 if(plh.program&&userland::procs[plp_slot].resident)return true;
 plh.program=false;
 size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\PLAYER.APP",fsize);bool from_file=img!=nullptr;
 if(img){                                                                   // 0.100.0: a copy from before the equalizer (as fmp_load does)
  const char* want="PLAYER EQ 1";const size_t l=jfs::length(want);bool has=false;for(size_t i=0;i+l<=fsize&&!has;++i){has=img[i]=='P';for(size_t k=1;k<l&&has;++k)has=img[i+k]==uint8_t(want[k]);}if(!has){img=nullptr;from_file=false;}}
 if(!img){img=app_player_start;fsize=size_t(app_player_end-app_player_start);}
 if(from_file&&!userland::load(img,fsize)){log("PLAYER: C:\\APPS\\PLAYER.APP did not load; using the built-in copy\n");from_file=false;img=app_player_start;fsize=size_t(app_player_end-app_player_start);}
 if(!from_file&&!userland::load(img,fsize))return false;
 log(from_file?"PLAYER PROGRAM LOADED FROM C:\\APPS\\PLAYER.APP\n":"PLAYER PROGRAM LOADED FROM THE BUILT-IN COPY\n");
 userland::procs[plp_slot].gui_call=&plp_syscall;plh.program=true;plh.hover_control=-1;plh.tick_at=0;plh.click=TuClick{};
 hdax::eq_set(peq::Setting{});                                            // flat, until the program has read the person's own settings
 return true;
}
// Opens the window and shows the folder of `path` with that song playing (or just the window when path is empty).
bool plp_launch(const char* path){
 if(!plp_load())return false;
 menu=false;auto& w=windows[player_window];
 if(!w.open){w.open=true;w.hidden=false;log("PLAYER: opened\n");}
 fit(w);focus_window(player_window);dirty=true;
 char* where=reinterpret_cast<char*>(userland::cur->mail_addr+0x800);
 if(path&&path[0]){char full[512];copystr(full,path,sizeof full);copystr(where,full,512);}else where[0]=0;
 return plp_call(PL_OPEN);
}
void plp_close(){
 auto& w=windows[player_window];w.open=false;w.hidden=false;focus_visible_window();
 plh.dragging=plh.quick=false;plp_call(PL_TICK,1);
 if(!hdax::P.held&&!hdax::P.finished&&!hdax::P.broken)plp_unload();
 log("PLAYER: closed (music keeps playing)\n");dirty=true;
}
void plp_paint(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 plp_call(PL_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
uint64_t plp_mods(){return (key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);}
void plp_key(char c){if(plp_call(PL_KEY,uint64_t(uint8_t(c)),plp_mods()))dirty=true;}
void plp_click(const Window& w){
 const int clicks=tu_click_count(plh.click,0);
 plh.dragging=true;
 if(plp_call(PL_CLICK,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),uint64_t(clicks)))dirty=true;
}
void plp_wheel(int ticks){if(plp_call(PL_WHEEL,uint64_t(int64_t(ticks))))dirty=true;}
bool plp_hover(){
 const auto& w=windows[player_window];
 const int ctl=tu_control_under_pointer(player_window);bool changed=ctl!=plh.hover_control;plh.hover_control=ctl;
 const bool in=w.open&&!w.hidden&&window_at_pointer()==player_window;
 const int px=in?pointer_x-w.x:-1,py=in?pointer_y-w.y:-1;
 if(plh.dragging){                                                          // a slider follows the pointer until the button comes up, also outside the window
  const bool down=(pointer_buttons&1)!=0;plh.dragging=down;
  if(plp_call(down?PL_DRAG:PL_RELEASE,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)))&&userland::mail()->ret)changed=true;
  if(down)return changed;
 }
 if(px!=plh.hx||py!=plh.hy){
  plh.hx=px;plh.hy=py;
  if(plp_call(PL_HOVER,uint64_t(int64_t(px)),uint64_t(int64_t(py)))&&userland::mail()->ret)changed=true;
 }
 return changed;
}
// Every pass of the desktop loop, window open or not: the sound driver, and the program's clock (next song, time shown).
void plp_tick(){
 using hdax::P;
 hdax::pl_tick();
 if(!plh.program)return;
 const auto& w=windows[player_window];
 const bool urgent=P.finished||P.broken;
 if(!urgent&&timer_ticks-plh.tick_at<(plh.quick&&P.state==1&&w.open&&!w.hidden?7u:12u))return;
 plh.tick_at=timer_ticks;
 if(!plp_call(PL_TICK))return;
 const uint64_t answer=userland::mail()->ret;plh.quick=(answer&2)!=0;
 if((answer&1)&&w.open&&!w.hidden)dirty=true;
 if(!w.open&&!P.held&&!P.finished&&!P.broken)plp_unload();
}
#else
struct PlpHost{bool program=false;int hover_control=-1;};
PlpHost plh;
bool plp_launch(const char*){return false;}
void plp_close(){}
void plp_paint(const Window&){}
void plp_key(char){}
void plp_click(const Window&){}
void plp_wheel(int){}
bool plp_hover(){return false;}
void plp_tick(){hdax::pl_tick();}
void plp_unload(){}
#endif
