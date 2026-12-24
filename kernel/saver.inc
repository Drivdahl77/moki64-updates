// MOKI 64 0.66.49: the screensaver, a program outside the kernel (apps/user/saver_app.cpp, installed as C:\APPS\SAVER.APP; the fifteenth program slot).
// After some minutes with no key and no mouse movement the desktop hands the whole screen to the program: it draws one picture (the slow
// color waves) with the picture call (17) and the kernel puts it on the screen. Any key or mouse movement ends it (and is not passed on).
// The minutes are in C:\SYSTEM\SETTINGS.TXT (SAVER=5; 0 = never). In the Console: SAVER, SAVER 10, SAVER OFF, SAVER NOW.
// Included inside namespace gui by kernel/desktop.inc, after conp.inc.
#ifdef MOKI_USERLAND
struct SaverHost{bool program=false,failed=false,on=false;uint64_t last=0,painted=0,try_at=0;};
SaverHost sv;
constexpr unsigned saver_slot=14;
bool saver_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==10){r[14]=timer_ticks;return true;}
 if(n==13||n==14){r[14]=0;return true;}
 if(n==17||n==18)return calc_syscall(r);
 if(n==105){clk::Civil c;r[14]=local_now(c)?uint64_t(c.hour)*10000+uint64_t(c.minute)*100+c.second+(settings.h24?1000000u:0u):~0ull;return true;}   // the local time: h*10000+m*100+s, plus 1000000 for a 24-hour clock
 return false;
}
bool saver_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0,uint64_t d=0){
 if(!sv.program||userland::running)return false;
 userland::select(saver_slot);
 if(!userland::call(type,a,b,c,d)){log("SCREENSAVER: the program stopped\n");sv.program=false;sv.failed=true;sv.on=false;dirty=true;return false;}
 return true;
}
bool saver_load(){
 userland::select(saver_slot);
 if(sv.program&&userland::procs[saver_slot].resident)return true;
 sv.program=false;
 size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\SAVER.APP",fsize);bool from_file=img!=nullptr;
 if(!img){img=app_saver_start;fsize=size_t(app_saver_end-app_saver_start);}
 if(from_file&&!userland::load(img,fsize)){log("SCREENSAVER: C:\\APPS\\SAVER.APP did not load; using the built-in copy\n");from_file=false;img=app_saver_start;fsize=size_t(app_saver_end-app_saver_start);}
 if(!from_file&&!userland::load(img,fsize))return false;
 log(from_file?"SCREENSAVER PROGRAM LOADED FROM C:\\APPS\\SAVER.APP\n":"SCREENSAVER PROGRAM LOADED FROM THE BUILT-IN COPY\n");
 userland::procs[saver_slot].gui_call=&saver_syscall;sv.program=true;
 return true;
}
bool saver_use(){
 if(sv.program)return true;
 if(sv.failed)return false;
 if(!saver_load()){sv.failed=true;return false;}
 return true;
}
bool sv_on(){return sv.on;}
void saver_start(){if(!saver_use())return;menu=false;sv.on=true;sv.painted=0;}
// Called for every key and every mouse movement. True if it only woke the screen up (it is then not passed on).
bool saver_touch(){sv.last=timer_ticks;if(sv.on){sv.on=false;dirty=true;return true;}return false;}
void saver_paint(){
 fb=&canvas;tu_clip={0,0,width,height};prog_ox=0;prog_oy=0;prog_drawing=true;
 const bool ok=saver_call(1,uint64_t(width),uint64_t(height),timer_ticks,settings.saver_look);
 prog_drawing=false;fb=screen;
 if(!ok)return;
 for(int y=0;y<height;++y){auto dst=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(screen->address)+y*screen->pitch);const uint32_t*src=buffer+y*width;for(int x=0;x<width;++x)dst[x]=src[x];}
}
void saver_try(){sv.try_at=timer_ticks+200;}                  // two seconds: time to let go of the mouse
void saver_tick(){
 if(!sv.last)sv.last=timer_ticks;
 if(sv.try_at&&timer_ticks>=sv.try_at){sv.try_at=0;if(!sv.on){sv.last=timer_ticks;saver_start();}}
 if(!sv.on){
  if(!settings.saver||timer_ticks-sv.last<uint64_t(settings.saver)*6000)return;
  saver_start();if(!sv.on)sv.last=timer_ticks;
 }
 if(sv.on&&timer_ticks-sv.painted>=8){sv.painted=timer_ticks;saver_paint();}
}
#else
bool sv_on(){return false;}
void saver_start(){}
void saver_try(){}
bool saver_touch(){return false;}
void saver_tick(){}
#endif
unsigned saver_get(){return unsigned(settings.saver)|(unsigned(settings.saver_look)<<16);}
void saver_set(unsigned minutes,unsigned look){if(minutes<=240)settings.saver=uint8_t(minutes);if(look<4)settings.saver_look=uint8_t(look);settings_changed();}
void saver_console(const char* text){
 while(*text==' ')++text;
 auto show=[&]{if(!settings.saver)say("SCREENSAVER: OFF.\n");else{char b[16];decimal(settings.saver,b);say("SCREENSAVER: STARTS AFTER ");say(b);say(settings.saver==1?" MINUTE":" MINUTES");say(" WITHOUT USING THE KEYBOARD OR MOUSE.\n");}};
 if(!*text){show();say("SAVER 10 SETS THE MINUTES. SAVER OFF TURNS IT OFF. SAVER NOW STARTS IT.\n");return;}
 if(jfs::same(text,"OFF")){settings.saver=0;settings_changed();show();return;}
 if(jfs::same(text,"NOW")){if(!running){say("THE SCREENSAVER NEEDS THE DESKTOP. TYPE DESKTOP FIRST.\n");return;}saver_start();return;}
 unsigned v=0;bool ok=*text!=0;for(const char* d=text;*d;++d){if(*d<'0'||*d>'9'||v>1000){ok=false;break;}v=v*10+unsigned(*d-'0');}
 if(!ok||v<1||v>240){say("USE SAVER 1 TO SAVER 240 (MINUTES), SAVER OFF OR SAVER NOW.\n");return;}
 settings.saver=uint8_t(v);settings_changed();show();
}
