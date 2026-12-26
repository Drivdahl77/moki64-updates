#include "../include/version.hpp"
// Control Panel and desktop settings (0.18.0). Included by desktop.inc, after book.inc.
// Settings live in C:\SYSTEM\SETTINGS.TXT as KEY=VALUE lines; anything missing or out of
// range falls back to its default, so an old, damaged or hand-edited file is harmless.
extern "C" const uint8_t settings_icon_48[],settings_icon_16[];

struct Settings{uint8_t zone,background,pointer_speed,double_click;bool h24,show_date,rtc_local,reverse_wheel;uint8_t saver,saver_look,bright;};   // saver_look: 0 waves, 1 stars, 2 clock, 3 logo   // saver: minutes of quiet before the screensaver starts; 0 = never
constexpr Settings default_settings{clk::default_zone,0,2,0,false,true,false,false,5,0,0};                        // bright: the screen, 5 to 100; 0 = never chosen, left as the laptop started
Settings settings=default_settings;
struct Swatch{const char* name;uint32_t rgb;};
constexpr Swatch backgrounds[]={{"White",0xffffff},{"Mist",0xe9eef2},{"Sky",0xdcebf7},{"Sage",0xe1eedf},
 {"Sand",0xf3ecdc},{"Lilac",0xebe4f2},{"Rose",0xf6e3e3},{"Stone",0xdfe2e5}};
constexpr unsigned background_count=sizeof backgrounds/sizeof backgrounds[0];
constexpr const char* speed_names[5]={"","Slow","Normal","Fast","Faster"};
constexpr const char* click_names[3]={"Relaxed","Normal","Quick"};
constexpr unsigned click_ms[3]={1200,800,500};
#include "accounts_core.inc"
// settings_file lives in accounts_core.inc
char settings_problem[160]="";            // why the last save failed ("" if it worked)

const clk::Zone& clock_zone(){return clk::zones[settings.zone<clk::zone_count?settings.zone:clk::default_zone];}
uint32_t desktop_color(){return backgrounds[settings.background<background_count?settings.background:0].rgb;}
// Apply what other parts of the desktop read directly.
int64_t utc_now();
void settings_apply(){
 // 0.27.0: file dates on C: (UTC) and B: (local time, as FAT32 keeps them) follow the Control Panel.
 utc_seconds_hook=[]()->int64_t{return utc_now();};
 local_seconds_hook=[]()->int64_t{const int64_t u=utc_now();return u?clk::to_local(clock_zone(),u):0;};
 to_local_hook=[](int64_t u)->int64_t{return clk::to_local(clock_zone(),u);};
 double_click_limit_ms=click_ms[settings.double_click<3?settings.double_click:0];
 pointer_speed_halves=settings.pointer_speed>=1&&settings.pointer_speed<=4?settings.pointer_speed:2;
 pointer_reverse_wheel=settings.reverse_wheel;
 if(settings.bright&&settings.bright!=power_watch::bright())power_watch::bright_set(settings.bright);
}
// UTC seconds now (0 if the PC's clock cannot be read).
int64_t utc_now(){const uint64_t raw=clock_now();if(!raw)return 0;return settings.rtc_local?clk::from_local(clock_zone(),int64_t(raw)):int64_t(raw);}
bool local_now(clk::Civil& c){const int64_t u=utc_now();if(!u)return false;c=clk::civil(clk::to_local(clock_zone(),u));return true;}
// The taskbar clock: "Sat Nov 21  2:05 PM", or the time alone.
void taskbar_clock_text(char* out,unsigned cap){
 clk::Civil c;if(!local_now(c)){copystr(out,"Clock unavailable",cap);return;}
 out[0]=0;
 if(settings.show_date){copystr(out,clk::short_date(c).s,cap);tu_cat(out,cap,"  ");}
 tu_cat(out,cap,clk::time_text(c,settings.h24).s);
}

// ---- the file ---------------------------------------------------------------------------------
bool settings_save(){
 settings_problem[0]=0;
 if(!filesystem.mounted){copystr(settings_problem,"Drive C: is not available, so settings last until restart.",sizeof settings_problem);return false;}
 char t[256];t[0]=0;
 auto line=[&](const char* key,unsigned v){tu_cat(t,sizeof t,key);tu_cat(t,sizeof t,"=");tu_cat_num(t,sizeof t,v);tu_cat(t,sizeof t,"\n");};
 tu_cat(t,sizeof t,"# MOKI 64 settings, written by the Control Panel\n");
 line("ZONE",settings.zone);line("H24",settings.h24);line("DATE",settings.show_date);line("RTCLOCAL",settings.rtc_local);
 line("BACKGROUND",settings.background);line("POINTER",settings.pointer_speed);line("DOUBLECLICK",settings.double_click);line("WHEEL",settings.reverse_wheel);line("SAVER",settings.saver);line("SAVERLOOK",settings.saver_look);if(settings.bright)line("BRIGHT",settings.bright);
 if(!filesystem.store_text(settings_file,t,jfs::length(t))){
  copystr(settings_problem,"Settings were not saved: ",sizeof settings_problem);
  tu_cat(settings_problem,sizeof settings_problem,filesystem.error?filesystem.error:"the disk refused.");return false;
 }
 log("SETTINGS: saved\n");return true;
}
bool settings_read=false;
void settings_load(){
 settings=default_settings;settings_read=true;
 if(filesystem.mounted){
  const int id=filesystem.resolve(settings_file);
  if(id>=0&&filesystem.entries()[id].kind==1&&filesystem.entries()[id].size<4096){
   char t[4097];const uint64_t n=filesystem.entries()[id].size;
   if(!n||filesystem.read_at(unsigned(id),0,t,size_t(n))){
    t[n]=0;
    for(char* p=t;*p;){
     char* e=p;while(*e&&*e!='\n')++e;const bool more=*e!=0;*e=0;
     char* eq=p;while(*eq&&*eq!='=')++eq;
     if(*eq&&p[0]!='#'){
      *eq=0;unsigned v=0;bool ok=eq[1]!=0;for(char* d=eq+1;*d&&*d!='\r';++d){if(*d<'0'||*d>'9'||v>1000){ok=false;break;}v=v*10+unsigned(*d-'0');}
      if(ok){
       if(jfs::same(p,"ZONE")&&v<clk::zone_count)settings.zone=uint8_t(v);
       else if(jfs::same(p,"H24")&&v<2)settings.h24=v;
       else if(jfs::same(p,"DATE")&&v<2)settings.show_date=v;
       else if(jfs::same(p,"RTCLOCAL")&&v<2)settings.rtc_local=v;
       else if(jfs::same(p,"BACKGROUND")&&v<background_count)settings.background=uint8_t(v);
       else if(jfs::same(p,"POINTER")&&v>=1&&v<=4)settings.pointer_speed=uint8_t(v);
       else if(jfs::same(p,"DOUBLECLICK")&&v<3)settings.double_click=uint8_t(v);
       else if(jfs::same(p,"WHEEL")&&v<2)settings.reverse_wheel=v;
       else if(jfs::same(p,"SAVER")&&v<=240)settings.saver=uint8_t(v);
       else if(jfs::same(p,"SAVERLOOK")&&v<4)settings.saver_look=uint8_t(v);
       else if(jfs::same(p,"BRIGHT")&&v>=batt::dimmest&&v<=100)settings.bright=uint8_t(v);
      }
     }
     p=more?e+1:e;
    }
    log("SETTINGS: loaded\n");
   }
  }
 }
 settings_apply();
}
// 0.27.0: a change takes effect at once, but SETTINGS.TXT is written once things settle (half a
// second after the last change, when the Control Panel closes, or when the desktop exits), not
// on every arrow-key press or click.
bool settings_pending=false;uint64_t settings_pending_at=0;
void settings_changed(){settings_apply();settings_pending=true;settings_pending_at=click_time();dirty=true;}
void settings_flush(){if(settings_pending){settings_pending=false;settings_save();}}
void settings_tick(){if(settings_pending&&folder_elapsed(click_time(),settings_pending_at)>=folder_interval(500))settings_flush();}

// ---- the Control Panel window ---------------------------------------------------------------
enum CpPage{CP_TIME,CP_DESKTOP,CP_MOUSE,CP_SAVER,CP_RUTH,CP_PATH,CP_ACCOUNTS,CP_ABOUT,CP_COUNT};
constexpr const char* cp_page_names[CP_COUNT]={"Date & Time","Desktop","Mouse","Screensaver","Ruth","Search Path","Accounts","About This PC"};
struct CpState{int page,zone_top,hover_control;TuClick test_click;int test_hits;bool zone_keys;};   // zone_keys: Up/Down move in the time-zone list (after it is clicked)
CpState cp{0,0,-1,{},0,false};
constexpr int cp_side=190,cp_row=34,cp_zone_rows_most=8;
struct CpView{int x,y,w,h,px,pw,zone_rows;};
CpView cp_view(const Window& w){CpView v{};v.x=w.x+4;v.y=w.y+30;v.w=w.w-8;v.h=w.h-34;v.px=v.x+cp_side+18;v.pw=v.x+v.w-18-v.px;
 // the zone list gives up rows so the boxes below it stay in the window
 v.zone_rows=(v.h-160-150)/26;if(v.zone_rows>cp_zone_rows_most)v.zone_rows=cp_zone_rows_most;if(v.zone_rows<3)v.zone_rows=3;return v;}
int cp_zone_rows=cp_zone_rows_most;   // as last laid out
// The Ruth page (0.27.0) is drawn and run by kernel/ruth.inc, which is included later.
// 0.66.31: Settings can be a program (kernel/spp.inc, apps/user/settings_app.cpp); it draws every page except Ruth and Search Path.
bool spp_use();bool spp_page();void spp_open();void spp_paint(const Window& w);void spp_click(const Window& w);void spp_key(char c);void spp_wheel(int ticks);
void cp_reveal_zone(){
 if(int(settings.zone)<cp.zone_top)cp.zone_top=settings.zone;
 if(int(settings.zone)>=cp.zone_top+cp_zone_rows)cp.zone_top=settings.zone-cp_zone_rows+1;
}
void cp_launch(int page){
 menu=false;auto& w=windows[settings_window];
 if(!w.open){w.open=true;w.hidden=false;log("CONTROL PANEL: opened\n");}
 if(page>=0&&page<CP_COUNT)cp.page=page;
 cp.zone_keys=false;fit(w);
 cp_reveal_zone();focus_window(settings_window);dirty=true;
 if(spp_use())spp_open();
}
void ruth_flush();void cpr_text(char* d,unsigned cap);void cpr_do(uint64_t op,uint64_t idx,const char* s);
void settings_request_close(){settings_flush();ruth_flush();auto& w=windows[settings_window];w.open=false;w.hidden=false;focus_visible_window();log("CONTROL PANEL: closed\n");dirty=true;}
void paint_settings_frame(const Window& w){tu_paint_frame(w,settings_window,"Control Panel",settings_icon_16,cp.hover_control);}

// small widgets
void cp_cpu_name(char* out,unsigned cap){
 uint32_t r[12];
 for(uint32_t k=0;k<3;++k){uint32_t a,b,c,d;asm volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000002u+k),"c"(0));r[4*k]=a;r[4*k+1]=b;r[4*k+2]=c;r[4*k+3]=d;}
 char s[49];for(int i=0;i<48;++i)s[i]=char(r[i/4]>>(8*(i%4)));s[48]=0;
 const char* p=s;while(*p==' ')++p;
 copystr(out,*p?p:"Unknown processor",cap);
}
void paint_settings(const Window& w){
 if(spp_page()){spp_paint(w);return;}
 const CpView v=cp_view(w);
 box(v.x,v.y,v.w,v.h,0x23303b);
 tu_label(v.x+20,v.y+20,"The Settings program could not start.",0xffd7d0,(v.w-40)/10);
 tu_label(v.x+20,v.y+52,"Close this window and open it again.",0xc9d6df,(v.w-40)/10);
 if(settings_problem[0]){box(v.x,v.y+v.h-28,v.w,28,0x5a2a2a);tu_label(v.x+10,v.y+v.h-26,settings_problem,0xffd7d0,(v.w-20)/10);}
}
void settings_click(const Window& w){dirty=true;if(spp_page())spp_click(w);}
// The Settings program asks for a page by number (syscall 78).
void cp_go(int page){cp.page=page;cp.zone_keys=false;cp_reveal_zone();}
void settings_key(char c){
 dirty=true;
 if(spp_page()){spp_key(c);return;}
 if(c==27)settings_request_close();
}
void settings_wheel(int ticks){
 auto& w=windows[settings_window];
 if(focus!=settings_window||!w.open||w.hidden||cp.page!=CP_TIME||window_at_pointer()!=settings_window)return;
 if(spp_page())spp_wheel(ticks);
}
bool settings_hover(){const int now=tu_control_under_pointer(settings_window);if(now!=cp.hover_control){cp.hover_control=now;return true;}return false;}
