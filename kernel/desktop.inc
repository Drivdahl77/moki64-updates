#include "../include/version.hpp"
// GUI Phase One: bounded single-session desktop, web browser, console handoff.
namespace gui {
constexpr int maxw=1920,maxh=1080,panel=44;
alignas(4096) uint32_t buffer[maxw*maxh];
limine_framebuffer canvas{};limine_framebuffer* screen=nullptr;
int width=0,height=0;bool dirty=true,menu=false,running=false;int menu_item=0;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, book_window=4, settings_window=5, web_window=6, lan_window=7, calc_window=8, ruth_window=9, player_window=10, studio_window=11, game_window=12, edit_window=13, ws_window=14, bkp_window=15, printq_window=16, web2_window=17, my_window=18, code_window=19, remote_window=20, taskman_window=21, window_count=22;   // (window numbers)
Window windows[window_count]={{54,54,720,470,0,0,0,0},
 {180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0},{60,24,880,640,0,0,0,0},{150,50,740,560,0,0,0,0},{80,30,860,640,0,0,0,0},{120,60,760,540,0,0,0,0},{200,40,380,600,0,0,0,0},{170,50,620,560,0,0,0,0},{150,40,600,520,0,0,0,0},{40,20,1040,660,0,0,0,0},{90,30,820,680,0,0,0,0},{100,40,800,600,0,0,0,0},{110,40,900,640,0,0,0,0},{130,36,900,640,0,0,0,0},{230,90,520,400,0,0,0,0},{120,60,860,640,0,0,0,0},{140,60,480,360,0,0,0,0},{40,16,940,680,0,0,0,0},{20,10,1000,690,0,0,0,0},{170,70,660,520,0,0,0,0}};
int order[window_count]={navigator_window,console_window,dialog_window,tuey_window,book_window,settings_window,web_window,lan_window,calc_window,ruth_window,player_window,studio_window,game_window,edit_window,ws_window,bkp_window,printq_window,web2_window,my_window,code_window,remote_window,taskman_window};
constexpr bool is_my(int id){return id==my_window||id==code_window;}
int focus=navigator_window,drag=-1,dragx=0,dragy=0,hover=-1;
unsigned last_buttons=0,last_generation=0;uint64_t last_click=0,last_clock=0;int last_row=-1;int dialog_scroll=0;
uint64_t double_click_ticks=0;
unsigned double_click_limit_ms=1200;   // the Control Panel's double-click speed
// The Q35 ICH9 LPC bridge exposes its ACPI timer at PMBASE + 8.
uint16_t click_timer_port=0;
uint64_t release_second=0;
uint32_t port_read32(uint16_t port){
 uint32_t value;asm volatile("inl %1,%0":"=a"(value):"Nd"(port));return value;
}
uint32_t lpc_register(unsigned offset){
 const uint32_t address=0x8000f800u+offset;
 asm volatile("outl %0,%1"::"a"(address),"Nd"(uint16_t(0xcf8)));
 return port_read32(0xcfc);
}
uint64_t click_time(){
 return click_timer_port?(port_read32(click_timer_port)&0xffffffu):perf::ticks();
}
uint64_t click_gap(uint64_t now){
 if(!click_timer_port)return now-last_click;
 // The low 24 bits wrap every 4.69 seconds. Reject stale pairs.
 uint64_t second=clock_now();
 if(!second||!release_second||second<release_second||second-release_second>2)return UINT64_MAX;
 return (now-last_click)&0xffffffu;
}
// Measure TSC against the PIT channel 2 one-shot (20 ms), independent of CPU speed.
void calibrate_click_timer(){
 click_timer_port=0;
 if(lpc_register(0)==0x29188086u && (lpc_register(0x44)&0x80)){
  uint16_t base=uint16_t(lpc_register(0x40)&0xff80);
  if(base){
   uint16_t port=base+8;
   uint32_t first=port_read32(port);
   for(unsigned i=0;i<128;++i)if(port_read32(port)!=first){
    click_timer_port=port;
    double_click_ticks=4295454; // 1.2 seconds at 3,579,545 Hz
    log("GUI: ACPI click timer ready\n");return;
   }
  }
 }

 uint8_t saved=in(0x61);out(0x61,uint8_t(saved&~3));
 out(0x43,0xb0);out(0x42,0x38);out(0x42,0x5d);
 uint64_t start=perf::ticks();out(0x61,uint8_t((saved&~2)|1));
 unsigned n=0;for(;n<10000000&&!(in(0x61)&32);++n)asm volatile("pause");
 uint64_t elapsed=perf::ticks()-start;out(0x61,saved);
 // Allow 1,200 ms between clicks using the 20 ms calibration sample.
 double_click_ticks=n<10000000?elapsed*60:0;
}
void reset_click(){last_row=-1;last_click=0;}
const char* dialog_title="About MOKI 64";
char message[2300]="MOKI 64 " MOKI_VERSION " - Moki Navigator\nNo Windows. No Gates. No Problems.\nNative desktop. Exit to Console opens the full-screen console.";
struct Item {char name[256];bool directory;uint64_t size;unsigned id;fat32::Entry fat;};
constexpr unsigned file_items=2048;                         // the most a folder in Files can show (256 before 0.90.0)
Item items[file_items];unsigned count=0;int selected=-1,top=0;bool drive_b=false,drive_z=false;unsigned cdir=0;
char path[1024]="C:\\";const char* error=nullptr;
bool hit(int x,int y,int w,int h){return pointer_x>=x&&pointer_y>=y&&pointer_x<x+w&&pointer_y<y+h;}
void box(int x,int y,int w,int h,uint32_t rgb){
 if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
 if(x+w>width)w=width-x;if(y+h>height)h=height-y;
 if(w>0&&h>0)rect(unsigned(x),unsigned(y),unsigned(w),unsigned(h),rgb);
}
// Independent GUI rasterizer; console geometry, font and HELP are untouched.
void label(int x,int y,const char* s,uint32_t rgb=0xe9eef2,int limit=10000,int right=-1){
 if(right<0||right>width)right=width;
 for(int n=0;*s&&n<limit;++s,++n,x+=10){if(x+10>right)break;unsigned code=uint8_t(*s);if(code>127)code='?';
 for(int yy=0;yy<20;++yy)for(int xx=0;xx<10;++xx)if(console_font[code][yy]&(512>>xx))box(x+xx,y+yy,1,1,rgb);}
}
void multiline(int x,int y,const char* s,int right,int bottom,int skip=0){
 int visible_y=y;y-=skip*24;int start=x;for(;*s&&y+20<=bottom;++s){if(*s=='\n'){x=start;y+=24;continue;}
  if(*s!=' '&&x>start&&s[-1]==' '){int n=0;while(s[n]&&s[n]!=' '&&s[n]!='\n')++n;if(x+n*10>right&&start+n*10<=right){x=start;y+=24;}}      // 0.85.0: a line ends between words
  if(*s==' '&&x+10>right)continue;
  if(x+10>right){x=start;y+=24;}if(y+20>bottom)break;char b[2]={*s,0};if(y>=visible_y)label(x,y,b);x+=10;}
}
void decimal(uint64_t v,char* out){char b[24];unsigned n=0;do{b[n++]=char('0'+v%10);v/=10;}while(v);unsigned i=0;while(n)out[i++]=b[--n];out[i]=0;}
void copystr(char* d,const char*s,unsigned cap){unsigned i=0;while(s[i]&&i+1<cap){d[i]=s[i];++i;}d[i]=0;}
int name_order(const char* x,const char* y){
 while(*x&&jfs::fold(*x)==jfs::fold(*y)){++x;++y;}
 return int(uint8_t(jfs::fold(*x)))-int(uint8_t(jfs::fold(*y)));
}
int compare(const Item& a,const Item& b){
 if(a.directory!=b.directory)return a.directory?-1:1;
 return name_order(a.name,b.name);
}
void refresh();void cp_launch(int page);
bool fmp_on();bool fmp_use();void fmp_open(const char* target);void fmp_refresh();void fmp_blur();void fmp_paint(const Window& w);void fmp_key(char c);void fmp_click(const Window& w);void fmp_wheel(int ticks);int fmp_context(const Window& w);
void navigate(const char* target);
void cancel_address();
void tuey_blur();
void book_blur();
void web_blur();
void lan_blur();
void calc_blur();
void player_blur();
void ruth_blur();void ruth_launch();
void studio_blur();void studio_launch();   // 0.29.0: Moki Studio (apps/studio)
void focus_window(int id){
 if(id!=navigator_window)cancel_address();
 if(id!=tuey_window)tuey_blur();
 if(id!=book_window)book_blur();
 if(id!=web_window&&id!=web2_window)web_blur();
 if(id!=lan_window)lan_blur();
 if(id!=calc_window)calc_blur();
 if(id!=player_window)player_blur();
 if(id!=ruth_window)ruth_blur();
 if(id!=studio_window)studio_blur();
 int index=0;
 while(order[index]!=id)++index;
 for(;index<window_count-1;++index)order[index]=order[index+1];
 order[window_count-1]=id;
 focus=id;
 windows[id].hidden=false;
 dirty=true;
}
void focus_visible_window(){
 for(int z=window_count-1;z>=0;--z){
  const int id=order[z];
  if(windows[id].open&&!windows[id].hidden){focus_window(id);return;}
 }
 focus=navigator_window;
 dirty=true;
}
int window_at_pointer(){
 for(int z=window_count-1;z>=0;--z){
  const int id=order[z];
  const auto& w=windows[id];
  if(w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h))return id;
 }
 return -1;
}
void fit(Window&w){if(w.w>width-20)w.w=width-20;if(w.h>height-panel-20)w.h=height-panel-20;
 if(w.x+w.w>width)w.x=width-w.w;if(w.x<0)w.x=0;if(w.y<0)w.y=0;if(w.y>height-panel-w.h)w.y=height-panel-w.h;}
void show_dialog(const char*title,const char*body){dialog_title=title;copystr(message,body,sizeof message);dialog_scroll=0;windows[1].open=true;auto&w=windows[1];if(!w.max){unsigned lines=1,col=0,wrap=unsigned((w.w-28)/10);for(const char*p=body;*p;++p){if(*p=='\n'){++lines;col=0;continue;}if(*p!=' '&&col&&p[-1]==' '){unsigned n=0;while(p[n]&&p[n]!=' '&&p[n]!='\n')++n;if(col+n>wrap&&n<=wrap){++lines;col=0;}}if(*p==' '&&col>=wrap)continue;if(col>=wrap){++lines;col=0;}++col;}w.h=int(lines)*24+70;if(w.h<190)w.h=190;fit(w);}focus_window(1);log("GUI: dialog ");log(title);log("\n");}
void button(int,int,int,const char*,bool=false);
void wc_start();
void web_launch();
void launch(int id){menu=false;
 if(id==0){windows[0].open=true;focus_window(0);refresh();}
 else if(id==1)web_launch();
#ifndef MOKI_LEGACY_TERMINAL
 else if(id==2){
  const bool was_open=windows[console_window].open;
  windows[console_window].open=true;wc_start();
  focus_window(console_window);
  log(was_open?"GUI: Console focused\n":"GUI: Console opened\n");
 }
#endif
 else if(id==2||id==4){running=false;log("GUI: console handoff\n");}
 else show_dialog("About MOKI 64","MOKI 64 " MOKI_VERSION " - Moki Navigator\nNo Windows. No Gates. No Problems.\nExit to Console opens the full-screen console.\nType DESKTOP there to return.");dirty=true;
}
bool child_path(char (&out)[1024],const char* parent,const char* name);
void tuey_open_file(const char* full_path);void wordsmith_open(const char* path);
void book_open_file(const char* full_path);void bookkeeper_open(const char* path);
bool bk_is_sheet_name(const char* n);
void calc_launch_program();
void solitaire_launch();
bool is_game_app(const char* n){const char* t="SOLITAIRE.APP";unsigned k=0;for(;t[k];++k){char c=n[k];if(c>='a'&&c<='z')c=char(c-32);if(c!=t[k])return false;}return n[k]==0;}
bool is_calc_app(const char* n){const char* t="CALC.APP";unsigned k=0;for(;t[k];++k){char c=n[k];if(c>='a'&&c<='z')c=char(c-32);if(c!=t[k])return false;}return n[k]==0;}   // 0.66.6: double-click CALC.APP
bool pl_is_wav(const char* s);
bool app_named(const char* n,const char* t){unsigned k=0;for(;t[k];++k){char c=n[k];if(c>='a'&&c<='z')c=char(c-32);if(c!=t[k])return false;}return n[k]==0;}   // 0.66.20: double-click a program in Files
bool ws_launch(const char* path);bool bkp_launch(const char* path);bool edit_launch(const char* path);
void player_open_file(const char* full);void player_launch();
void player_launch_app(){player_launch();}
bool is_app_name(const char* n){const size_t l=jfs::length(n);return l>4&&jfs::same(n+l-4,".APP");}void hearts_launch();void blackjack_launch();void bowling_launch();void flight_launch();void my_open(const char* path);
bool code_open(const char* path);bool is_code_name(const char* n){const size_t l=jfs::length(n);return l>2&&n[l-2]=='.'&&(n[l-1]=='C'||n[l-1]=='c'||n[l-1]=='H'||n[l-1]=='h');}
extern "C" const uint8_t app_hello_start[],app_hello_end[],app_setlist_start[],app_setlist_end[];
void programs_fill(){                                                    // 0.95.0: an empty C:\PROGRAMS gets Hello and Set List
 if(!filesystem.mounted)return;
 if(filesystem.resolve("C:\\PROGRAMS")<0&&!filesystem.make_dirs("C:\\PROGRAMS"))return;
 const int f=filesystem.resolve("C:\\PROGRAMS");if(f<0)return;
 for(unsigned n=1;n<jfs::capacity;++n){const auto& e=filesystem.entries()[n];if(e.kind&&e.parent==unsigned(f))return;}
 const auto put=[](const char* p,const uint8_t* a,const uint8_t* b){filesystem.store_stream(p,uint64_t(b-a),[&](uint8_t* o,unsigned k){__builtin_memcpy(o,a,k);a+=k;return true;});};
 put("C:\\PROGRAMS\\HELLO.APP",app_hello_start,app_hello_end);put("C:\\PROGRAMS\\SETLIST.APP",app_setlist_start,app_setlist_end);}
void my_programs(){programs_fill();launch(0);navigate("C:\\PROGRAMS");dirty=true;}
bool my_open_console(const char* path){if(!running)return false;my_open(path);return true;}
void open_item(){if(selected<0||selected>=int(count))return;auto&i=items[selected];
 if(!i.directory&&pl_is_wav(i.name)){char target[1024];if(child_path(target,path,i.name))player_open_file(target);else error="Path is too long.";dirty=true;}   // 0.66.7: a song opens in the Player
 else if(!i.directory&&is_calc_app(i.name)){calc_launch_program();dirty=true;}
 else if(!i.directory&&app_named(i.name,"BOOKKEEPER.APP")){bkp_launch(nullptr);dirty=true;}
 else if(!i.directory&&app_named(i.name,"BROWSER.APP")){web_launch();dirty=true;}
 else if(!i.directory&&app_named(i.name,"FILES.APP")){launch(0);dirty=true;}
 else if(!i.directory&&app_named(i.name,"NETWORK.APP")){lan_launch();dirty=true;}
 else if(!i.directory&&(app_named(i.name,"SETTINGS.APP")||app_named(i.name,"SAVER.APP"))){cp_launch(-1);dirty=true;}
 else if(!i.directory&&app_named(i.name,"STUDIO.APP")){studio_launch();dirty=true;}
 else if(!i.directory&&app_named(i.name,"PLAYER.APP")){player_launch_app();dirty=true;}
 else if(!i.directory&&app_named(i.name,"WORDSMITH.APP")){ws_launch(nullptr);dirty=true;}
 else if(!i.directory&&app_named(i.name,"EDIT.APP")){edit_launch(nullptr);dirty=true;}
 else if(!i.directory&&is_game_app(i.name)){solitaire_launch();dirty=true;}
 else if(!i.directory&&app_named(i.name,"HEARTS.APP")){hearts_launch();dirty=true;}
 else if(!i.directory&&app_named(i.name,"BLACKJACK.APP")){blackjack_launch();dirty=true;}
 else if(!i.directory&&app_named(i.name,"BOWLING.APP")){bowling_launch();dirty=true;}
 else if(!i.directory&&app_named(i.name,"FLIGHT.APP")){flight_launch();dirty=true;}
 else if(!i.directory&&(app_named(i.name,"MOKICODE.APP")||app_named(i.name,"CONSOLE.APP"))){if(i.name[0]=='C'||i.name[0]=='c')launch(2);else code_open(nullptr);dirty=true;}
 else if(!i.directory&&is_code_name(i.name)){char target[1024];if(child_path(target,path,i.name)&&jfs::length(target)<500)code_open(target);else error="Path is too long.";dirty=true;}   // 0.95.0
 else if(!i.directory&&is_app_name(i.name)){char target[1024];if(child_path(target,path,i.name)&&jfs::length(target)<500)my_open(target);else error="Path is too long.";dirty=true;}   // 0.93.0
 else if(i.directory){char target[1024];if(child_path(target,path,i.name))navigate(target);else error="Path is too long.";dirty=true;}
 else if(tuey::is_text_name(i.name)){char target[1024];if(child_path(target,path,i.name))wordsmith_open(target);else error="Path is too long.";dirty=true;}
 else if(bk_is_sheet_name(i.name)){char target[1024];if(child_path(target,path,i.name))bookkeeper_open(target);else error="Path is too long.";dirty=true;}
 else {char body[1400],size[24];copystr(body,path,sizeof body);unsigned n=unsigned(jfs::length(body));if(n>3)body[n++]='\\';copystr(body+n,i.name,sizeof body-n);n=unsigned(jfs::length(body));copystr(body+n,"\nSize: ",sizeof body-n);n=unsigned(jfs::length(body));decimal(i.size,size);copystr(body+n,size,sizeof body-n);n=unsigned(jfs::length(body));copystr(body+n," bytes\nOpening files in applications is planned for a later phase.",sizeof body-n);show_dialog("File details",body);}
}
constexpr int sidebar=176, rows_y=128, footer=32, row_height=24;
int visible_rows(){return (windows[0].h-rows_y-footer)/row_height;}
#include "file_manager.inc"
#include "press.inc"
void button(int x,int y,int w,const char*s,bool hot){
 if(press_button(x,y,w,30)){press_face(x,y,w,30);label(x+10,y+7,s,0xffffff,(w-12)/10);return;}   // held down: pressed in
 box(x,y,w,30,hot?0x466e83:0x354452);label(x+8,y+5,s,0xffffff,(w-12)/10);}
#include "navigator.inc"
void present_pointer();
void restore_pointer();
#include "new_folder.inc"
#include "clipboard.inc"
#include "tuey.inc"
#include "book.inc"
#include "settings.inc"
bool saver_touch();
#include "gauge.inc"
#include "web.inc"
#include "lan.inc"
#include "print.inc"
#include "printwin.inc"
#include "progfs.inc"
#include "calc.inc"
#include "game.inc"
#include "edit.inc"
#include "myprog.inc"
#include "ws.inc"
#include "bkp.inc"
#include "plp.inc"
#include "player.inc"
#include "start_menu.inc"
#include "fileicons.inc"
// 0.47.0: Restart and Shut Down from the start menu: the same saving as the console commands.
void desktop_power(bool restart){
 if(burner::busy())return;                                             // its window says so
 const char* why=power_prepare();
 if(why){show_dialog(restart?"Restart":"Shut Down",why);return;}
 if(restart)power_reboot();else power_off();
 show_dialog(restart?"Restart":"Shut Down","The computer did not respond. Everything is saved; it is safe to hold the power button for 5 seconds.");
}
#include "console_window.inc"
#include "context_menu.inc"
#include "context_actions.inc"
#include "web_menu.inc"
#include "wbp.inc"
#include "remote.inc"
#include "fmp.inc"
#include "lanp.inc"
#include "spp.inc"
#include "conp.inc"
#include "saver.inc"
#include "ruth.inc"
// 0.29.0: Moki Studio, the multitrack recorder. Its own folder, apps/studio; these are its hooks.
#include "../apps/studio/platform.inc"
#include "stp.inc"
#include "../apps/studio/studio.inc"
#include "nightly.inc"
#include "imager.inc"
#include "../include/taskview.hpp"
#include "taskman.inc"
// Closes a window the way its X button does: a program with unsaved work asks first and the window stays open.
void request_close_window(int cw){
 auto& w=windows[cw];
 if(cw==tuey_window)tuey_request_close();else if(cw==book_window)book_request_close();else if(cw==settings_window)settings_request_close();else if(cw==web_window||cw==web2_window)web_request_close(cw);else if(cw==lan_window)lan_request_close();else if(cw==calc_window)calc_request_close();else if(is_my(cw))my_request_close(cw-my_window);else if(cw==game_window)game_request_close();else if(cw==edit_window)edit_request_close();else if(cw==ws_window)ws_request_close();else if(cw==bkp_window)bkp_request_close();else if(cw==ruth_window)ruth_request_close();else if(cw==studio_window)studio_request_close();else if(cw==player_window)player_request_close();else if(cw==remote_window)rw_close();else{w.open=false;focus_visible_window();log(cw==console_window?"GUI: Console closed\n":"GUI: close\n");}
}
bool logout_pending=false;
// 0.84.0: a thumb drive was plugged in or pulled out (kernel/drives.inc).
bool sv_on();
void player_open_file(const char* full);
void disc_tick(){                                                    // 0.84.2: a disc went in or came out (kernel/optical.inc)
 using optical::news;if(!news)return;
 if(news&16){news&=~16u;if(windows[0].open)refresh();dirty=true;}
 if(news&2){news&=~2u;cancel_address();if(windows[0].open){if(path[0]=='D'){char h[80];home_target(h,sizeof h);navigate(h);}refresh();}dirty=true;return;}
 if(menu||file_menu||file_dialog!=FileDialog::None||drag>=0||sv_on()||pointer_buttons)return;
 if(news&1){news&=~1u;cancel_address();launch(0);navigate("D:\\");dirty=true;return;}
 if(news&8){news&=~8u;if(windows[0].open)refresh();player_open_file("D:\\");dirty=true;return;}
 if(news&4){news&=~4u;show_dialog("Disc",optical::note);dirty=true;}
}
void drive_tick(){
 format_tick();fc_tick();burn_tick();mp3_tick();master_tick();disc_tick();
 if(!drive_news)return;
 if(drive_news&2){                                                  // gone: Files does not stay in it
  drive_news&=~2u;cancel_address();if(file_menu)file_menu=false;
  if(windows[0].open){if(path[0]=='B'){char h[80];home_target(h,sizeof h);navigate(h);}refresh();}      // refresh: B: leaves the list on the left too
  dirty=true;return;
 }
 if(drive_news&8){drive_news&=~8u;if(windows[0].open)refresh();dirty=true;}     // it was there when MOKI started: no window opens by itself
 if(!drive_news||menu||file_menu||file_dialog!=FileDialog::None||drag>=0||sv_on()||pointer_buttons)return;      // not in the middle of something
 if(drive_news&1){drive_news&=~1u;cancel_address();launch(0);navigate("B:\\");dirty=true;return;}
 if(drive_news&4){drive_news&=~4u;show_dialog("Thumb drive",drive_note);if(drive_news&16){drive_news&=~16u;file_dialog=FileDialog::DriveNote;auto& w=windows[1];if(!w.max){w.h+=50;fit(w);}}dirty=true;}
}
// 0.66.51: Log Out. Every window is closed the way its X button closes it; a program with unsaved work asks, and then the log out waits.
void desktop_logout(){
 if(!session.in){show_dialog("Log Out","Nobody is logged in on this computer.");return;}
 for(int i=0;i<window_count;++i)if(i!=dialog_window&&windows[i].open)request_close_window(i);
 for(int i=0;i<window_count;++i)if(i!=dialog_window&&windows[i].open){
  windows[i].hidden=false;focus_window(i);
  show_dialog("Log Out","A window is still open, probably asking about unsaved work. Answer it or close the window, then choose Log Out again.");return;
 }
 const char* why=power_prepare();
 if(why){show_dialog("Log Out",why);return;}
 logout_pending=true;running=false;log("GUI: log out\n");
}
int console_control_pressed=-1,control_window=console_window;
int console_control_at_pointer(const Window& w){
 for(int control=0;control<3;++control)
  if(hit(w.x+w.w-98+32*control,w.y+5,28,23))return control;
 return -1;
}
// Files, the message box and the Console use the same title bar as the programs (0.26.0).
extern "C" const uint8_t files_icon_16[],console_icon_16[],info_icon_16[];
int frame_hover[3]={-1,-1,-1};                  // the title-bar button under the pointer, per window
// Message boxes (the dialog window) have only a close button.
bool close_only(int id){return id==dialog_window;}
bool frame_hover_update(){
 bool changed=false;
 for(int id=0;id<3;++id){
  int now=tu_control_under_pointer(id);
  if(close_only(id)&&now!=2)now=-1;
  if(now!=frame_hover[id]){frame_hover[id]=now;changed=true;}
 }
 return changed;
}
const char* window_title(int id){
 if(id==navigator_window)return navigator_title;
 if(id==console_window)return "Console";
 if(id==tuey_window)return tu_title_text();
 if(id==book_window)return bk_title_text();
 if(id==settings_window)return "Control Panel";
 if(id==web_window||id==web2_window)return web_title_text(id);
 if(id==lan_window)return "My Network";
 if(id==calc_window)return "Calculator";
 if(id==player_window)return "Player";
 if(id==ruth_window)return "Ruth";
 if(id==studio_window)return "Moki Studio";
 if(id==game_window)return gms.title;
 if(id==edit_window)return "Edit";
 if(is_my(id))return myhs[id-my_window].title;
 if(id==ws_window)return "Wordsmith";
 if(id==bkp_window)return "Bookkeeper";
 if(id==printq_window)return "Print Queue";
 if(id==remote_window)return "Dell Browser";
 if(id==taskman_window)return "Task Manager";
 return dialog_title;
}
void paint_window(int id){auto&w=windows[id];if(!w.open||w.hidden)return;
 press_window=id;
 if(id==tuey_window){paint_tuey_frame(w);paint_tuey(w);return;}   // TUEY draws its own frame
 if(id==book_window){paint_book_frame(w);paint_book(w);return;}   // so does Bookkeeper
 if(id==settings_window){paint_settings_frame(w);paint_settings(w);return;}
 if(id==web_window||id==web2_window){paint_web_frame(w);paint_web(w);return;}
 if(id==lan_window){paint_lan_frame(w);paint_lan(w);return;}
 if(id==calc_window){paint_calc_frame(w);paint_calc(w);return;}
 if(id==player_window){paint_player_frame(w);paint_player(w);return;}
 if(id==ruth_window){paint_ruth_frame(w);paint_ruth(w);return;}
 if(id==studio_window){paint_studio_frame(w);paint_studio(w);return;}
 if(id==game_window){paint_game_frame(w);paint_game(w);return;}
 if(id==edit_window){paint_edit_frame(w);paint_edit(w);return;}
 if(is_my(id)){paint_my_frame(id-my_window,w);paint_my(id-my_window,w);return;}
 if(id==ws_window){paint_ws_frame(w);paint_ws(w);return;}
 if(id==bkp_window){paint_bkp_frame(w);paint_bkp(w);return;}
 if(id==printq_window){paint_printq_frame(w);paint_printq(w);return;}
 if(id==remote_window){paint_remote_frame(w);paint_remote(w);return;}
 if(id==taskman_window){paint_taskman_frame(w);paint_taskman(w);return;}
 tu_paint_frame(w,id,window_title(id),id==navigator_window?files_icon_16:id==console_window?console_icon_16:info_icon_16,id<3?frame_hover[id]:-1,close_only(id));
 if(id==console_window)paint_wc(w);
 else if(id==tuey_window)paint_tuey(w);
 else if(id==0)paint_files(w);else if(file_dialog==FileDialog::NewFolder)paint_new_folder(w);else if(file_dialog!=FileDialog::None)paint_file_dialog(w);else multiline(w.x+14,w.y+48,message,w.x+w.w-14,w.y+w.h-10,dialog_scroll);
}
void icon(int id,int x,int y,uint32_t c){
 if(id==0){box(x+4,y+9,26,20,0xe0b858);box(x+5,y+5,12,7,0xf3d283);}
 if(id==1){for(int yy=-14;yy<=14;++yy)for(int xx=-14;xx<=14;++xx){int r=xx*xx+yy*yy;if(r<=196)box(x+17+xx,y+18+yy,1,1,r>150||(xx*xx*4+yy*yy>170&&xx*xx*4+yy*yy<220)||yy==0?0xb6e4ed:0x368fb5);}}
 if(id==2){box(x+3,y+7,30,23,0x101820);label(x+6,y+9,">_",c);}
}
extern "C" const uint8_t mokie_desktop_logo[], mokie_menu_icon[];
void background(){
 const uint32_t bg=desktop_color();
 box(0,0,width,height,bg);
 constexpr int lw=MOKIE_DESKTOP_LOGO_WIDTH,lh=MOKIE_DESKTOP_LOGO_HEIGHT;
 const int left=(width-lw)/2,top=(height-panel-lh)/2;
 const uint8_t* pixel=mokie_desktop_logo;
 for(int y=0;y<lh;++y){
  uint32_t* row=buffer+(top+y)*width+left;
  for(int x=0;x<lw;++x,pixel+=3){
   // the logo's white surround takes the desktop colour
   const uint32_t px=uint32_t(pixel[0])<<16 | uint32_t(pixel[1])<<8 | pixel[2];
   row[x]=color(pixel[0]>=250&&pixel[1]>=250&&pixel[2]>=250?bg:px);
  }
 }
 tuey_paint_desktop_icon();
 book_paint_desktop_icon();
 desk_paint();
}
// Double-clicking the MOKI 64 logo in the middle of the desktop shows Ruth's dedication (0.61.0: back from the quote of the day).
TuClick logo_click{};
void logo_desktop_press(){
 constexpr int lw=MOKIE_DESKTOP_LOGO_WIDTH,lh=MOKIE_DESKTOP_LOGO_HEIGHT;
 const int left=(width-lw)/2,top=(height-panel-lh)/2;
 const TuRect t=tu_desktop_icon_rect(),b=book_desktop_icon_rect();
 if(!hit(left,top,lw,lh)||hit(t.x,t.y,t.w,t.h)||hit(b.x,b.y,b.w,b.h)){logo_click.count=0;return;}
 if(tu_click_count(logo_click,3)>=2){
  logo_click.count=0;
  show_dialog("Dedication","Dedicated to my friend Ruth, who designed the MOKI64 logo. I thought I'd lost her, but somehow we found each other again.");
 }
}
void paint_menu_button(int y,bool hot){
 constexpr int left=4,button_width=88,button_height=30;
 constexpr int iw=MOKIE_MENU_ICON_WIDTH,ih=MOKIE_MENU_ICON_HEIGHT;
 const uint32_t base=hot?0x466e83:0x354452;
 box(left,y,button_width,button_height,base);
 const int icon_x=left+(button_width-iw)/2,icon_y=y+(button_height-ih)/2;
 const uint8_t* pixel=mokie_menu_icon;
 for(int iy=0;iy<ih;++iy){
  uint32_t* row=buffer+(icon_y+iy)*width+icon_x;
  for(int ix=0;ix<iw;++ix,pixel+=4){
   const unsigned alpha=pixel[3];
   if(!alpha)continue;
   const unsigned red=(pixel[0]*alpha+(base>>16)*(255-alpha)+127)/255;
   const unsigned green=(pixel[1]*alpha+((base>>8)&255)*(255-alpha)+127)/255;
   const unsigned blue=(pixel[2]*alpha+(base&255)*(255-alpha)+127)/255;
   row[ix]=color(red<<16 | green<<8 | blue);
  }
 }
}
const char* menu_names[]={"Files","Browser","Terminal","About MOKI 64","Exit to Console"};
// The taskbar clock sits at the right; the Wordsmith and Bookkeeper buttons to its left, then Ruth.
int panel_clock_x(){char clock[48];taskbar_clock_text(clock,sizeof clock);return width-int(jfs::length(clock))*10-12;}
int panel_ruth_x(){return panel_apps_x()-114-(width>=800?120:0)-70;}
// 0.83.0: how far apart the open windows' buttons are: 114 as before, closer when many are open, so they never run under Ruth and the clock.
int panel_step(){int n=0;for(int id=0;id<window_count;++id)if(windows[id].open)++n;const int room=panel_ruth_x()-4-230;if(!n||room<n*30)return n?30:114;return room/n<114?room/n:114;}
void paint_panel(){press_window=-1;int y=height-panel;box(0,y,width,panel,0x29353f);box(0,y,width,1,0x4b606d);
 paint_menu_button(y+6,menu||hover==0);
 for(int i=0;i<3;++i){int x=94+i*44;if(hover==i+1)box(x,y+2,42,40,0x4b606d);icon(i,x+3,y+3,0xffffff);}
 int x=230;const int step=panel_step();for(int id=0;id<window_count;++id)if(windows[id].open){button(x,y+7,step-6,id==navigator_window?"Files":id==taskman_window?"Tasks":window_title(id),focus==id&&!windows[id].hidden);x+=step;}
 const int cx=panel_clock_x();
 const int ax=panel_apps_x();
 button(ax-114,y+7,102,"Wordsmith",false);
 if(width>=800)button(ax-114-120,y+7,112,"Bookkeeper",false);   // the desktop icon also opens it
 {const int rx=panel_ruth_x();box(rx,y+7,62,30,0x2f7f8e);tu_rgba(rx+6,y+14,ruth_icon_16,16);label(rx+26,y+12,"Ruth",0xffffff,4);}   // 0.27.0
 char clock[48];taskbar_clock_text(clock,sizeof clock);
 if(hover==9)box(cx-6,y+6,width-cx,32,0x3a4a56);
 gauge_paint_bar(y,hover==10);
 label(cx,y+12,clock);
 if(i2cx::pad_off){box(cx-6,y-26,width-cx+6,24,0xb26a00);label(cx,y-24,"PAD OFF",0xffffff,7);}   // 0.66.78: the touchpad is off (Alt+T)
 if(usbx::wifi_state){const int yy=y-26-(i2cx::pad_off?26:0);box(cx-6,yy,width-cx+6,24,usbx::wifi_state==2?0x3d718a:0xb04a3a);label(cx,yy+2,usbx::wifi_state==2?"JOINING WI-FI...":"NO WI-FI",0xffffff,16);}      // 0.99.1
 if(hover>=1&&hover<=3){int xx=94+(hover-1)*44;box(xx,y-28,96,26,0x354452);label(xx+6,y-25,menu_names[hover-1]);}
}
// The same hit test controls both the hover cue and the start of a resize.
struct ResizeGrip {int window=-1,x=0,y=0;};
ResizeGrip resizing;
Window resize_start{};
int resize_x=0,resize_y=0;

ResizeGrip resize_grip(){
 if(resizing.window>=0)return resizing;
 if(menu||file_menu||file_dialog!=FileDialog::None||drag>=0||
    pointer_y>=height-panel)return {};
 constexpr int border=5,corner=12;
 for(int z=window_count-1;z>=0;--z){
  const int id=order[z];
  const auto&w=windows[id];
  if(!w.open||w.hidden||!hit(w.x,w.y,w.w,w.h))continue;
  if(w.max)return {};
  const int left=pointer_x-w.x,top=pointer_y-w.y;
  const int right=w.w-1-left,bottom=w.h-1-top;
  int x=left<border?-1:right<border?1:0;
  int y=top<border?-1:bottom<border?1:0;
  if(x&&!y)y=top<corner?-1:bottom<corner?1:0;
  if(y&&!x)x=left<corner?-1:right<corner?1:0;
  if(x||y)return {id,x,y};
  return {};
 }
 return {};
}

int clamp_resize(int value,int low,int high){
 return value<low?low:value>high?high:value;
}
bool rw_sizing(){return resizing.window>=0;}
void update_resize(){
 auto&w=windows[resizing.window];
 const auto&start=resize_start;
 const int dx=pointer_x-resize_x,dy=pointer_y-resize_y;
 const int right=start.x+start.w,bottom=start.y+start.h;
 const int min_w=resizing.window==0?500:resizing.window==tuey_window?480:resizing.window==book_window?560:resizing.window==settings_window?640:resizing.window==web_window||resizing.window==web2_window?480:resizing.window==lan_window?560:resizing.window==calc_window?300:resizing.window==ruth_window?420:resizing.window==studio_window?st_min_w:resizing.window==player_window?520:resizing.window==game_window?520:resizing.window==edit_window?480:resizing.window==ws_window?480:resizing.window==my_window?200:resizing.window==code_window?620:resizing.window==remote_window?560:resizing.window==taskman_window?520:360;
 const int min_h=resizing.window==0?220:resizing.window==tuey_window?360:resizing.window==book_window?360:resizing.window==settings_window?460:resizing.window==web_window||resizing.window==web2_window?300:resizing.window==lan_window?300:resizing.window==calc_window?460:resizing.window==ruth_window?320:resizing.window==studio_window?st_min_h:resizing.window==player_window?420:resizing.window==game_window?440:resizing.window==edit_window?260:resizing.window==ws_window?360:resizing.window==my_window?120:resizing.window==code_window?400:resizing.window==remote_window?400:resizing.window==taskman_window?340:190;
 if(resizing.x<0){
  w.x=clamp_resize(start.x+dx,0,right-min_w);
  w.w=right-w.x;
 }else if(resizing.x>0)w.w=clamp_resize(start.w+dx,min_w,width-start.x);
 if(resizing.y<0){
  w.y=clamp_resize(start.y+dy,0,bottom-min_h);
  w.h=bottom-w.y;
 }else if(resizing.y>0)w.h=clamp_resize(start.h+dy,min_h,height-panel-start.y);
 if(resizing.window==0)clamp_lists();
}

bool resize_fill(int x,int y,ResizeGrip grip){
 // Project onto the arrow axis and its perpendicular.
 const int along=x*grip.x+y*grip.y;
 const int across=x*grip.y-y*grip.x;
 const int distance=along<0?-along:along;
 const int half=grip.x&&grip.y?10:7;
 const int head=half-4;
 const int cross=across<0?-across:across;
 return distance<=half&&(distance>=head?cross<=half-distance:cross<=1);
}
void paint_resize_pointer(ResizeGrip grip){
 for(int y=-9;y<=9;++y)for(int x=-9;x<=9;++x){
  const bool fill=resize_fill(x,y,grip);
  if(!fill&&!resize_fill(x-1,y,grip)&&!resize_fill(x+1,y,grip)&&
     !resize_fill(x,y-1,grip)&&!resize_fill(x,y+1,grip))continue;
  box(pointer_x+x,pointer_y+y,1,1,fill?0x000000:0xffffff);
 }
}

int drawn_x=-1,drawn_y=-1;
void restore_pointer(){
 if(drawn_x<0)return;
 const int y0=drawn_y>paw_reach?drawn_y-paw_reach:0,x0=drawn_x>paw_reach?drawn_x-paw_reach:0;   // the paw (0.66.37) reaches above and left of the pointer
 for(int y=y0;y<drawn_y+int(pointer_height)&&y<height;++y){
  auto dst=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(screen->address)+y*screen->pitch);
  for(int x=x0;x<drawn_x+int(pointer_width)&&x<width;++x)dst[x]=buffer[y*width+x];
 }
}
void present_pointer(){
 fb=screen;
 const auto grip=resize_grip();
 drawn_x=pointer_x;
 drawn_y=pointer_y;
 if(grip.window<0){
  paint_pointer();
  return;
 }
 paint_resize_pointer(grip);
 drawn_x=pointer_x<9?0:pointer_x-9;
 drawn_y=pointer_y<9?0:pointer_y-9;
}
void move_pointer(){restore_pointer();present_pointer();}
void paint(){fb=&canvas;press_frame();background();for(int n=0;n<window_count;++n)paint_window(order[n]);paint_panel();paint_start_menu();paint_file_menu();paint_ctx();gauge_paint();fb=screen;
 for(int y=0;y<height;++y){auto dst=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(screen->address)+y*screen->pitch);const uint32_t*src=buffer+y*width;for(int x=0;x<width;++x)dst[x]=src[x];}present_pointer();dirty=false;
}
void maximize(Window&w){if(!w.max){w.rx=w.x;w.ry=w.y;w.rw=w.w;w.rh=w.h;w.x=w.y=0;w.w=width;w.h=height-panel;}else {w.x=w.rx;w.y=w.ry;w.w=w.rw;w.h=w.rh;}w.max=!w.max;clamp_lists();dirty=true;}
void pointer_event(){
 bool right_press=(pointer_buttons&2)&&!(last_buttons&2);
 bool press=(pointer_buttons&1)&&!(last_buttons&1);bool held=pointer_buttons&1;
 if(!held && (last_buttons&1) && last_row>=0){last_click=click_time();if(click_timer_port)release_second=clock_now();}
 last_buttons=pointer_buttons;
 int previous_hover=hover;
 hover=pointer_y>=height-panel?(pointer_x<92?0:pointer_x>=94&&pointer_x<226?1+(pointer_x-94)/44:pointer_x>=panel_clock_x()-6?9:gauge_on()&&pointer_x>=gauge_x()?10:-1):-1;
 if(!held)calc_release();   // 0.66.85: buttons in programs pop back out when the mouse button is let go
 if(resizing.window>=0){
  update_resize();
  if(!held)resizing={};
  dirty=true;
  return;
 }
 if(drag>=0){if(held){auto&w=windows[drag];w.x=pointer_x-dragx;w.y=pointer_y-dragy;if(w.x<0)w.x=0;if(w.x>width-w.w)w.x=width-w.w;if(w.y<0)w.y=0;if(w.y>height-panel-w.h)w.y=height-panel-w.h;}else drag=-1;dirty=true;return;}
 if(gauge_pointer(press,held,right_press))return;
 if(my_mouse_active()){my_mouse(held);return;}
 if(remote_mouse_active()){remote_mouse(held);return;}
 if(edit_mouse_active()){edit_mouse(held);return;}
 if(ws_mouse_active()){ws_mouse(held);return;}
 if(bkp_mouse_active()){bkp_mouse(held);return;}
 if(conp_mouse_active()){conp_mouse(held);return;}
 if(game_mouse_active()){game_mouse(held);return;}   // 0.66.11: dragging cards in Solitaire
 if(tuey_mouse_active()){tuey_mouse(held);return;}
 if(book_mouse_active()){book_mouse(held);return;}
 if(web_mouse_active()){web_mouse(held);return;}
 if(ruth_mouse_active()){ruth_mouse(held);return;}   // 0.27.0: Ruth's buttons act when let go
 if(studio_mouse_active()){studio_mouse(held);return;}   // 0.29.0: faders and selections in Moki Studio
 // 0.27.0: dialog buttons press in. A press on one is held; letting go on it replays the press
 // and the release, so the dialog's own code runs as before.
 if(press_active){
  if(held){dirty=true;return;}
  press_active=false;dirty=true;
  if(press_inside(press_held)){
   press_replaying=true;
   pointer_buttons=1;last_buttons=0;pointer_event();
   pointer_buttons=0;pointer_event();
   press_replaying=false;
  }
  return;
 }
 if(press&&!press_replaying&&!menu&&!ctx_open()&&!file_menu&&file_dialog!=FileDialog::NewFolder){
  const int top=window_at_pointer();
  for(unsigned i=press_drawn_n;i-->0;){
   const PressRect& r=press_drawn[i];
   if(r.window!=top||!press_inside(r))continue;
   if(r.window==-1&&pointer_y<height-panel)continue;
   press_held=r;press_active=true;dirty=true;return;
  }
 }
 if(file_dialog==FileDialog::NewFolder){new_folder_pointer(press,held);return;}
 if(file_dialog!=FileDialog::None&&(press||right_press)){
  if(press)file_dialog_click();
  return;
 }
 if(console_control_pressed>=0){
  if(!held){
   const int cw=control_window;
   auto& w=windows[cw];
   const int control=console_control_pressed;
   console_control_pressed=-1;
   if(console_control_at_pointer(w)==control){
    if(control==0){w.hidden=true;focus_visible_window();log(cw==tuey_window?"GUI: TUEY minimized\n":cw==book_window?"GUI: Bookkeeper minimized\n":cw==settings_window?"GUI: Control Panel minimized\n":cw==web_window||cw==web2_window?"GUI: Browser minimized\n":cw==lan_window?"GUI: My Network minimized\n":cw==calc_window?"GUI: Calculator minimized\n":cw==ruth_window?"GUI: Ruth minimized\n":cw==console_window?"GUI: Console minimized\n":"GUI: minimize\n");}
    if(control==1){maximize(w);if(cw==book_window)log(w.max?"GUI: Bookkeeper maximized\n":"GUI: Bookkeeper unmaximized\n");else if(cw==tuey_window)log(w.max?"GUI: TUEY maximized\n":"GUI: TUEY unmaximized\n");else if(cw==console_window)log(w.max?"GUI: Console maximized\n":"GUI: Console unmaximized\n");}
    if(control==2){request_close_window(cw);}
   }
  }
  dirty=true;
  return;
 }
 if(right_press){
  // A right-click: the Files window keeps its own menu; TUEY 64, Bookkeeper, the Console
  // and the desktop get one of the menus in context_actions.inc.
  menu=false;dismiss_file_menu();
  if(window_at_pointer()==navigator_window){ctx_close();file_context();return;}
  open_context_menu();dirty=true;return;
 }
 if(press&&ctx_open()){const int i=ctx_item_at();if(i>=0)ctx_run(i);else ctx_close();dirty=true;return;}
 if(press&&file_menu){click_file_menu();return;}
 if(start_release_step(held))return;
 if(desk_drag>=0){desk_drag_step(held);return;}
 if(!press){remote_hover();const bool th=tuey_hover(),bh=book_hover(),sh=settings_hover(),wh=web_hover(),lh=lan_hover(),ch=calc_hover(),rh=ruth_hover(),ph=player_hover(),mh2=studio_hover(),gh=game_hover(),eh=edit_hover(),myh2=my_hover(),wsh2=ws_hover(),bph2=bkp_hover(),fh=frame_hover_update(),tmh=taskman_hover(),xh=ctx_open()&&ctx_hover();bool mh=false;
  if(menu){const int i=start_item_at();if(i>=0&&i!=menu_item){menu_item=i;mh=true;}}
  if(hover!=previous_hover||th||bh||sh||wh||lh||ch||rh||ph||mh2||gh||eh||myh2||wsh2||bph2||fh||tmh||mh||xh)dirty=true;return;}
 // A click outside the file rows interrupts a pending double-click.
 auto& files=windows[0];
 if(focus!=0||!files.open||files.hidden||!contents_hit(files))reset_click();
 if(menu){const int i=start_item_at();if(i>=0){start_press(i);return;}const TuRect r=start_rect();if(hit(r.x,r.y,r.w,r.h))return;menu=false;dirty=true;return;}
 if(pointer_y>=height-panel){if(gauge_on()&&hit(gauge_x(),height-panel+6,gauge_w(),32)){cancel_address();gauge_open();return;}if(hit(panel_apps_x()-114,height-panel+6,102,32)){cancel_address();wordsmith_open(nullptr);dirty=true;return;}if(width>=800&&hit(panel_apps_x()-114-120,height-panel+6,112,32)){cancel_address();bookkeeper_open(nullptr);dirty=true;return;}if(hit(panel_ruth_x(),height-panel+6,62,32)){cancel_address();ruth_launch();dirty=true;return;}if(pointer_x>=panel_clock_x()-6){cancel_address();cp_launch(CP_TIME);return;}if(pointer_x<92){cancel_address();menu=true;menu_item=0;}else if(pointer_x>=94&&pointer_x<226)launch((pointer_x-94)/44);else {int x=230;const int step=panel_step();for(int id=0;id<window_count;++id)if(windows[id].open){if(hit(x,height-panel,step-6,panel))focus_window(id);x+=step;}}dirty=true;return;}
 const auto grip=resize_grip();
 if(grip.window>=0){
  focus_window(grip.window);
  reset_click();
  resizing=grip;
  resize_start=windows[grip.window];
  resize_x=pointer_x;
  resize_y=pointer_y;
  return;
 }
 for(int z=window_count-1;z>=0;--z){int id=order[z];auto&w=windows[id];if(!w.open||w.hidden||!hit(w.x,w.y,w.w,w.h))continue;focus_window(id);
 if(pointer_y<w.y+30&&(id==navigator_window||id==dialog_window||id==console_window||id==tuey_window||id==book_window||id==settings_window||id==web_window||id==web2_window||id==lan_window||id==calc_window||id==ruth_window||id==player_window||id==studio_window||id==game_window||id==edit_window||id==ws_window||id==bkp_window||id==printq_window||id==remote_window||id==taskman_window||is_my(id))&&console_control_at_pointer(w)>=0&&!(close_only(id)&&console_control_at_pointer(w)!=2)){
  if(id==navigator_window)cancel_address();
  control_window=id;
  console_control_pressed=console_control_at_pointer(w);
  return;
 }
 if(pointer_y<w.y+30){if(id==0)cancel_address();if(!w.max){drag=id;dragx=pointer_x-w.x;dragy=pointer_y-w.y;}return;}
 if(id==0)navigator_click(w);else if(id==console_window)conp_press(w);else if(id==tuey_window)tuey_click(w);else if(id==book_window)book_click(w);else if(id==settings_window)settings_click(w);else if(id==web_window||id==web2_window)web_click(w);else if(id==lan_window)lan_click(w);else if(id==calc_window)calc_click(w);else if(id==game_window)game_press(w);else if(id==edit_window)edit_press(w);else if(is_my(id))my_press(id-my_window);else if(id==ws_window)ws_press(w);else if(id==bkp_window)bkp_press(w);else if(id==printq_window)printq_click(w);else if(id==remote_window)remote_press(w);else if(id==taskman_window)taskman_click(w);else if(id==ruth_window)ruth_click(w);else if(id==player_window)player_click(w);else if(id==studio_window)studio_click(w);return;}
 if(!desk_press()){book_desktop_press();tuey_desktop_press();}   // a press on the empty desktop: the desktop icons
 logo_desktop_press();
 dirty=true;
}
// 0.28.17: a pointer for computers whose touchpad MOKI 64 cannot hear (an I2C touchpad, or USB-only).
// Alt+arrows move it (with Shift: fast, with Ctrl: slow), Alt+Enter clicks, Alt+Delete right-clicks,
// Alt+Insert holds the button down (to drag a window), and again to let go.
bool kbm_hold=false;
bool kbm_key(char c){
 if(key_alt&&!key_ctrl&&(c=='t'||c=='T')){      // 0.66.78: Alt+T turns the touchpad off and on (a wrist on it moves the pointer while typing)
  i2cx::pad_off=!i2cx::pad_off;pointer_buttons=0;pointer_event();dirty=true;
  log(i2cx::pad_off?"TOUCHPAD: off (Alt+T turns it on)\n":"TOUCHPAD: on\n");return true;
 }
 if(!key_alt||(key_ctrl&&(c<1||c>4)))return false;
 if(c>=1&&c<=4){
  const int step=key_shift?64:(key_ctrl?2:14);
  if(c==1)pointer_y-=step;else if(c==2)pointer_y+=step;else if(c==3)pointer_x-=step;else pointer_x+=step;
  if(pointer_x<0)pointer_x=0;if(pointer_y<0)pointer_y=0;
  if(pointer_x>=int(fb->width))pointer_x=int(fb->width)-1;
  if(pointer_y>=int(fb->height))pointer_y=int(fb->height)-1;
  ++pointer_generation;return true;
 }
 if(c=='\n'){const unsigned keep=kbm_hold?1u:0u;pointer_buttons=1;pointer_event();pointer_buttons=keep;pointer_event();return true;}
 if(c==7){pointer_buttons=2;pointer_event();pointer_buttons=kbm_hold?1u:0u;pointer_event();return true;}
 if(c==11){kbm_hold=!kbm_hold;pointer_buttons=kbm_hold?1u:0u;pointer_event();return true;}
 return false;
}
void keyboard(char c){
 reset_click();
 if(gauge_key(c))return;
 if(file_dialog==FileDialog::NewFolder){new_folder_key(c);return;}
 if(file_dialog!=FileDialog::None){file_dialog_key(c);return;}
 if(file_menu){file_menu_key(c);return;}
 if(ctx_key(c))return;
 if(c==' '&&key_ctrl&&!key_alt){cancel_address();ruth_launch();return;}   // 0.27.0: Ctrl+Space talks to Ruth
 if(c==22){cancel_address();tm_launch();return;}                          // 0.101.0: Ctrl+Shift+Esc
 if(c==14){cancel_address();menu=!menu;menu_item=0;dirty=true;return;}if(c==16){launch(4);return;}
 if(c==15){
  for(int z=window_count-1;z>=0;--z){
   const int id=order[z];
   if(id!=focus&&windows[id].open){focus_window(id);break;}
  }
  return;
 }
 if(menu){if(c==27)menu=false;else if(c==1)start_step(-1);else if(c==2)start_step(1);else if(c=='\n')start_activate(menu_item);dirty=true;return;}
 if(c==27&&windows[1].open&&!windows[1].hidden&&focus==1){windows[1].open=false;focus_visible_window();return;}
 if(focus==tuey_window&&windows[tuey_window].open&&!windows[tuey_window].hidden){tuey_key(c);return;}
 if(focus==book_window&&windows[book_window].open&&!windows[book_window].hidden){book_key(c);return;}
 if(focus==settings_window&&windows[settings_window].open&&!windows[settings_window].hidden){settings_key(c);return;}
 if((focus==web_window||focus==web2_window)&&windows[focus].open&&!windows[focus].hidden){web_key(c);return;}
 if(focus==lan_window&&windows[lan_window].open&&!windows[lan_window].hidden){lan_key(c);return;}
 if(focus==calc_window&&windows[calc_window].open&&!windows[calc_window].hidden){calc_key(c);return;}
 if(focus==ruth_window&&windows[ruth_window].open&&!windows[ruth_window].hidden){ruth_key(c);return;}
 if(focus==player_window&&windows[player_window].open&&!windows[player_window].hidden){player_key(c);return;}
 if(focus==studio_window&&windows[studio_window].open&&!windows[studio_window].hidden){studio_key(c);return;}
 if(focus==game_window&&windows[game_window].open&&!windows[game_window].hidden){game_key(c);return;}
 if(focus==edit_window&&windows[edit_window].open&&!windows[edit_window].hidden){edit_key(c);return;}
 if(is_my(focus)&&windows[focus].open&&!windows[focus].hidden){my_key(focus-my_window,c);return;}
 if(focus==ws_window&&windows[ws_window].open&&!windows[ws_window].hidden){ws_key(c);return;}
 if(focus==bkp_window&&windows[bkp_window].open&&!windows[bkp_window].hidden){bkp_key(c);return;}
 if(focus==remote_window&&windows[remote_window].open&&!windows[remote_window].hidden){remote_key(c);return;}
 if(focus==taskman_window&&windows[taskman_window].open&&!windows[taskman_window].hidden){taskman_key(c);return;}
 if(focus==printq_window&&windows[printq_window].open&&!windows[printq_window].hidden){printq_key(c);return;}
 if(focus==console_window&&windows[console_window].open&&!windows[console_window].hidden){conp_key(c);return;}
 if(focus==1&&windows[1].open&&!windows[1].hidden){if(c==1||c==12){dialog_scroll-=c==12?4:1;if(dialog_scroll<0)dialog_scroll=0;}else if(c==2||c==13){if(dialog_scroll<60)dialog_scroll+=c==13?4:1;}dirty=true;return;}
 if(focus==0&&windows[0].open&&!windows[0].hidden)navigator_key(c);
}
}
bool console_boot(){return file_req.response&&file_req.response->kernel_file&&file_req.response->kernel_file->cmdline&&equal(file_req.response->kernel_file->cmdline,"console");}
#ifdef MOKI_TASK_DEMO
#include "../sched/desktop_demo.inc"
#endif
bool acct_switch_user();
// 0.72.0: a program finished a call that had been paused (or it is gone): do what its window would have done straight after the call.
namespace gui{
void prog_finished(unsigned slot){
 dirty=true;
 if(slot==3&&eh.program&&(eh.quit||!userland::procs[3].resident))edit_close_now();
 else if(slot==my_slot||slot==code_slot)my_finished(int(slot-my_slot));
 else if(slot==ws_slot&&wsh.program&&(wsh.quit||!userland::procs[slot].resident))ws_close_now();
 else if(slot==bkp_slot&&bph.program&&(bph.quit||!userland::procs[slot].resident))bkp_close_now();
 else if(slot==fmp_slot&&userland::procs[slot].resident){if(fmh.open_wanted){fmh.open_wanted=false;open_item();}if(fmh.folder_wanted){fmh.folder_wanted=false;new_folder();}if(fmh.op)fmp_call(FM_E_COMMAND,0);}
}
// While a program is busy its window keeps showing the last picture. It is copied when the program is paused (only the window
// in front is sure to be whole on the desktop's own picture of the screen); two programs at a time, the others say Working...
alignas(4096) uint32_t kept_px[2][maxw*maxh];struct Kept{int slot=-1,w=0,h=0;};Kept kept[2];unsigned kept_next=0;
int slot_window(unsigned s){
 switch(s){case 0:return calc_window;case 1:return game_window;case 3:return edit_window;case my_slot:return my_window;case code_slot:return code_window;case ws_slot:return ws_window;case bkp_slot:return bkp_window;case plp_slot:return player_window;case stp_slot:return studio_window;
  case wbp_slot:return web_window;case userland::web2_slot:return web2_window;case fmp_slot:return navigator_window;case lanp_slot:return lan_window;case spp_slot:return settings_window;case conp_slot:return console_window;case dl::slot:return remote_window;default:return -1;}
}
void prog_paused(unsigned s){
 const int id=slot_window(s);for(auto& k:kept)if(k.slot==int(s))k.slot=-1;
 if(id<0||focus!=id||menu||ctx_open())return;
 const Window& w=windows[id];if(!w.open||w.hidden||w.x<0||w.y<0||w.x+w.w>width||w.y+w.h>height-panel)return;
 Kept& k=kept[kept_next];uint32_t* to=kept_px[kept_next];kept_next^=1;
 k={int(s),w.w-2,w.h-32};for(int y=0;y<k.h;++y)__builtin_memcpy(to+y*k.w,buffer+(w.y+31+y)*width+w.x+1,size_t(k.w)*4);
}
void prog_waiting_paint(){
 const unsigned s=unsigned(userland::cur-userland::procs);
 for(unsigned i=0;i<2;++i)if(kept[i].slot==int(s)&&kept[i].w==tu_clip.w&&kept[i].h==tu_clip.h){
  const Kept& k=kept[i];for(int y=0;y<k.h;++y){const int yy=tu_clip.y+y;if(yy<0||yy>=height)continue;for(int x=0;x<k.w;++x){const int xx=tu_clip.x+x;if(xx>=0&&xx<width)buffer[yy*width+xx]=kept_px[i][y*k.w+x];}}
  return;}
 tu_text(prog_ox+24,prog_oy+72,tuey::default_style,"Working...",0x506070);}
}
// 0.103.0: a part of LAG: did a video in the Dell Browser stand still, and why (include/waits.hpp)
void lag_dell(bool reset){
 auto& w=gui::rw_waits;if(reset){gui::rw_nudge.again=0;w.reset(sys_now());gui::rw_calls.wit.reset();gui::rw_stuck.reset();return;}
 if(!w.pictures)return;
 say("  DELL BROWSER: ");number(w.pictures);say(" PICTURES, ASKED AGAIN ");number(gui::rw_nudge.again);say(" TIMES; LONGEST WAIT IN A VIDEO ");number(w.longest);say(" MS");if(w.longest){say(" (");say(gui::waits::names[w.why]);say(")");}
 say("\n  WAITS OVER ");number(gui::waits::slow_ms);say(" MS:\n");for(unsigned k=0;k<gui::waits::kinds;++k){say("    ");number(w.slow[k]);say("  ");say(gui::waits::names[k]);say("\n");}
 const auto& k0=gui::rw_stuck;if(k0.asked){say("  NO PICTURE FOR 3 S AFTER A CLICK OR KEY: ");number(k0.asked);say(" TIMES. THE WHOLE PICTURE THEN:\n    ");
  number(k0.same);say("  WAS THE SAME (NOTHING WRONG, OR THE BROWSER THERE HANGS)\n    ");number(k0.old);say("  WAS NEWER (IT WAS STUCK; REPAIRED). MOKI HAD FORGOTTEN TO ASK: ");number(k0.forgotten);say("\n    ");number(k0.again);say("  DID NOT COME: CONNECTED AGAIN\n");}
 const auto& c=gui::rw_calls.wit;if(!c.seen)return;                                                  // 0.106.0: who answered MOKI's calls meanwhile
 say("  CALLS DURING THOSE WAITS:\n");for(unsigned k=0;k<gui::witness::wheres;++k)if(k<3||c.count[k]){say("    ");number(c.count[k]);say("  ");say(gui::witness::names[k]);say("\n");}
 say("  THE LAST ONES (ANSWERED/CALLED):\n");
 for(unsigned k=c.seen>6?c.seen-6:0;k<c.seen;++k){const auto& s=c.last[k%6];say("    ");number(s.ms);say(" MS  ROUTER ");number(s.good[0]);say("/");number(s.of[0]);say("  DELL ");number(s.good[1]);say("/");number(s.of[1]);
  if(s.confirm){say("  CONFIRMED AT ");number(s.confirm);}else say("  NOT CONFIRMED");say("\n");}
}
void desktop_once(){
 userland::drawing_flag=&gui::prog_drawing;userland::finished_hook=&gui::prog_finished;userland::waiting_paint=&gui::prog_waiting_paint;userland::paused_hook=&gui::prog_paused;
 using namespace gui;
 if(fb->width>maxw||fb->height>maxh||fb->width<640||fb->height<480){say("DESKTOP: supported modes are 640x480 through 1920x1080. Console available.\n");return;}
 calibrate_click_timer();reset_click();
 screen=fb;width=int(fb->width);height=int(fb->height);canvas=*fb;canvas.address=buffer;canvas.pitch=uint64_t(width)*4;
 for(auto&w:windows)fit(w);if(windows[0].open)refresh();running=true;desktop_key_input=true;dirty=true;last_buttons=pointer_buttons;last_generation=pointer_generation;pointer_wheel=0;cancel_address();drag=-1;resizing={};console_control_pressed=-1;
 power_watch::start();power_watch::sample();
 settings_load();
 desk_load();
 player_reset();   // 0.60.0
 ruth_load();   // 0.27.0: Ruth's settings and reminders
 tm_begin();
 log("GUI: desktop ready 0.12.8\n");
 while(running){
 // Drain a bounded batch; dispatch every packet so press/release edges survive.
 bool moved=false,busy=false;   // 0.66.11: busy = something to do for the user this round, so the background program waits
 auto pump_pointer=[&]{ if(pointer_generation!=last_generation){busy=true;last_generation=pointer_generation;if(saver_touch()){last_buttons=pointer_buttons;pointer_wheel=0;return;}pointer_event();if(pointer_wheel){navigator_wheel(pointer_wheel);tuey_wheel(pointer_wheel);book_wheel(pointer_wheel);settings_wheel(pointer_wheel);wc_wheel(pointer_wheel);web_wheel(pointer_wheel);lan_wheel(pointer_wheel);ruth_wheel(pointer_wheel);studio_wheel(pointer_wheel);player_wheel(pointer_wheel);edit_wheel(pointer_wheel);my_wheel(pointer_wheel);ws_wheel(pointer_wheel);bkp_wheel(pointer_wheel);remote_wheel(pointer_wheel);taskman_wheel(pointer_wheel);}pointer_wheel=0;moved=true;}};
 for(unsigned n=0;n<256&&running&&(in(0x64)&1);++n){busy=true;char c=key();if(c&&saver_touch()){}else if(c&&!kbm_key(c))keyboard(c);
 pump_pointer();}
 pump_pointer();   // 0.29.2: a USB mouse changes the pointer without any i8042 byte arriving


 static uint64_t sampled=0;uint64_t ticks=perf::ticks();if(ticks-sampled>1000000000ull){sampled=ticks;uint64_t now=clock_now()/60;if(now!=last_clock){last_clock=now;dirty=true;}}if(running){
 if(file_dialog==FileDialog::NewFolder)advance_new_folder();
 saver_tick();
 if(sv_on()){}else if(dirty){busy=true;TmPart p(TK_SCREEN);paint();}else{if(rw.fresh){busy=true;TmPart p(TK_SCREEN);if(!rw_show())paint();}if(moved){busy=true;move_pointer();}}
 if(file_dialog==FileDialog::NewFolder)update_folder_caret();
 tuey_tick();ws_tick();bkp_tick();
 {TmPart p(TK_NET);::net_tick();}
 drive_tick();
 web_tick();
 {TmPart p(TK_DELL);rw_tick();}       // 0.99.0: the browser on the Dell
 net_keep_tick(); // 0.99.1: the Wi-Fi sign above the clock, and Z: comes back by itself
 nb_tick();       // 0.109.0: the nightly backup
 im_tick();       // 0.110.0: an image of drive C
 print_tick();
 lan_tick();
 ruth_tick();
 gui::studio_tick();   // 0.29.0: keeps Moki Studio's sound card fed
 game_tick();     // 0.74.0: Moki Flight
 my_tick();       // 0.93.0: a program made with the toolkit
 player_tick();   // 0.60.0: keeps the music going, window open or not
 settings_tick();   // 0.27.0: Control Panel changes are saved once they settle
 gauge_tick();      // 0.92.0: the battery
 recent_tick();     // 0.28.0: the recent files list, likewise
#ifdef MOKI_TASK_DEMO
 desktop_tasks::tick();
#endif
 }if(!busy)userland::background_tick();else userland::background_starved();tm_round(busy);tm_tick();asm volatile("pause");}
 im_stop();nb_stop();       // 0.109.0: whoever logs in next goes on with it
 studio_suspend();   // 0.29.0: no sound plays while the full-screen console is up
 hdax::pl_stop();   // 0.60.0: no music without the desktop to feed it
 settings_flush();ruth_flush();recent_flush();   // 0.27.0: anything changed in the last half second
 desktop_key_input=false;fb=screen;rect(0,0,unsigned(fb->width),unsigned(fb->height),0);redraw_view();cursor(true);log("GUI: console restored\n");
}
// 0.66.51: the desktop, then (after Log Out) the login screen and the desktop again for whoever signs in.
void desktop(){
 for(;;){
  desktop_once();
  if(!gui::logout_pending)return;
  gui::logout_pending=false;
  if(!acct_switch_user())return;   // nobody signed in: the full-screen console stays
 }
}
