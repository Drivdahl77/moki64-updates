#include "no_battery.hpp"
// Host GUI test for the Control Panel and the start menu (0.18.0). It compiles the real
// kernel/settings.inc and kernel/start_menu.inc (with tuey.inc and book.inc) against a
// software framebuffer and a RAM-disk JoeFS, then drives it with the same key
// codes and mouse calls the desktop sends. Screenshots go to the directory
// given as argv[1] (PPM). It does NOT test PS/2, the taskbar launcher or the
// window manager; those are covered by the QEMU guest test.
// Build: g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Iinclude tests/settings_gui.cpp -o build/settings-gui
#include "../include/version.hpp"
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <memory>
#include "joefs64.hpp"
#include "console_font.hpp"
#include "tuey.hpp"
#include "tuey_outline.hpp"
#include "tuey_font.hpp"
#include "book.hpp"
#include "clock.hpp"
// The kernel embeds the rich-text fonts in arch/x86_64/logo.S; the test does the same.
asm(".section .rodata\n.global tuey_fonts_blob\ntuey_fonts_blob:\n.incbin \"assets/fonts/tuey-fonts.bin\"\n.global tuey_icon_48\ntuey_icon_48:\n.incbin \"assets/branding/tuey-icon-48.rgba\"\n.global tuey_icon_16\ntuey_icon_16:\n.incbin \"assets/branding/tuey-icon-16.rgba\"\n.global book_icon_48\nbook_icon_48:\n.incbin \"assets/branding/book-icon-48.rgba\"\n.global book_icon_16\nbook_icon_16:\n.incbin \"assets/branding/book-icon-16.rgba\"\n.global settings_icon_48\nsettings_icon_48:\n.incbin \"assets/branding/settings-icon-48.rgba\"\n.global settings_icon_16\nsettings_icon_16:\n.incbin \"assets/branding/settings-icon-16.rgba\"\n.global web_icon_16\nweb_icon_16:\n.incbin \"assets/branding/web-icon-16.rgba\"\n.global lan_icon_16\nlan_icon_16:\n.incbin \"assets/branding/lan-icon-16.rgba\"\n.global calc_icon_16\ncalc_icon_16:\n.incbin \"assets/branding/calc-icon-16.rgba\"\n.global info_icon_16\ninfo_icon_16:\n.incbin \"assets/branding/info-icon-16.rgba\"\n.global files_icon_16\nfiles_icon_16:\n.incbin \"assets/branding/files-icon-16.rgba\"\n.global console_icon_16\nconsole_icon_16:\n.incbin \"assets/branding/console-icon-16.rgba\"\n.previous");
extern "C" const uint8_t web_icon_16[],lan_icon_16[],calc_icon_16[],info_icon_16[],files_icon_16[],console_icon_16[];

struct limine_framebuffer{void* address;uint64_t pitch,width,height;uint8_t red_mask_shift,green_mask_shift,blue_mask_shift;};
static std::string logbuf;
void log(const char* s){logbuf+=s;}
limine_framebuffer* fb=nullptr;
uint32_t color(uint32_t rgb){return ((rgb>>16)&255)<<fb->red_mask_shift | ((rgb>>8)&255)<<fb->green_mask_shift | (rgb&255)<<fb->blue_mask_shift;}
void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint32_t rgb){uint32_t c=color(rgb);
 for(unsigned yy=y;yy<y+h&&yy<fb->height;++yy){auto row=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(fb->address)+yy*fb->pitch);
  for(unsigned xx=x;xx<x+w&&xx<fb->width;++xx)row[xx]=c;}}
int pointer_x=0,pointer_y=0;bool key_ctrl=false,key_alt=false,key_shift=false;
jfs::Fs filesystem;

uint64_t fake_second=1;
uint64_t clock_now(){return fake_second;}
unsigned double_click_limit_ms=1200;
int pointer_speed_halves=2;bool pointer_reverse_wheel=false;
uint64_t total_usable=2040ull<<20;
static const char* fake_network="10.0.2.15 (Intel e1000)";
void net_summary(char* out,unsigned cap){unsigned i=0;for(;fake_network[i]&&i+1<cap;++i)out[i]=fake_network[i];out[i]=0;}
struct{bool mounted=false;} exchange;
namespace gui{
constexpr int maxw=1920,maxh=1080,panel=44;
static uint32_t buffer[maxw*maxh],screen_buffer[maxw*maxh];
limine_framebuffer canvas{},screen_fb{};limine_framebuffer* screen=nullptr;
int width=1024,height=768;bool dirty=true,menu=false;int menu_item=0;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, book_window=4, settings_window=5, window_count=6;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0},{60,24,880,640,0,0,0,0},{150,50,740,560,0,0,0,0}};
int order[window_count]={0,1,2,3,4,5};
int focus=settings_window,drag=-1;
enum class FileDialog { None, Details, Rename,NewFolder, Copy, Delete };
FileDialog file_dialog=FileDialog::None;bool file_menu=false;
uint64_t fake_time=0;
uint64_t click_time(){return fake_time;}
uint64_t folder_elapsed(uint64_t now,uint64_t start){return now-start;}
uint64_t folder_interval(unsigned ms){return uint64_t(ms)*1000;}
bool hit(int x,int y,int w,int h){return pointer_x>=x&&pointer_y>=y&&pointer_x<x+w&&pointer_y<y+h;}
void box(int x,int y,int w,int h,uint32_t rgb){
 if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
 if(x+w>width)w=width-x;if(y+h>height)h=height-y;
 if(w>0&&h>0)rect(unsigned(x),unsigned(y),unsigned(w),unsigned(h),rgb);
}
void label(int x,int y,const char* s,uint32_t rgb=0xe9eef2,int limit=10000,int right=-1){
 if(right<0||right>width)right=width;
 for(int n=0;*s&&n<limit;++s,++n,x+=10){if(x+10>right)break;unsigned code=uint8_t(*s);if(code>127)code='?';
 for(int yy=0;yy<20;++yy)for(int xx=0;xx<10;++xx)if(console_font[code][yy]&(512>>xx))box(x+xx,y+yy,1,1,rgb);}
}
void multiline(int x,int y,const char* s,int right,int bottom,int skip=0){
 int visible_y=y;y-=skip*24;int start=x;for(;*s&&y+20<=bottom;++s){if(*s=='\n'){x=start;y+=24;continue;}if(x+10>right){x=start;y+=24;}if(y+20>bottom)break;char b[2]={*s,0};if(y>=visible_y)label(x,y,b);x+=10;}
}
void decimal(uint64_t v,char* out){char b[24];unsigned n=0;do{b[n++]=char('0'+v%10);v/=10;}while(v);unsigned i=0;while(n)out[i++]=b[--n];out[i]=0;}
void copystr(char* d,const char*s,unsigned cap){unsigned i=0;while(s[i]&&i+1<cap){d[i]=s[i];++i;}d[i]=0;}
void append(char* out,unsigned cap,const char* value){unsigned n=unsigned(jfs::length(out));copystr(out+n,value,cap-n);}
int name_order(const char* x,const char* y){
 while(*x&&jfs::fold(*x)==jfs::fold(*y)){++x;++y;}
 return int(uint8_t(jfs::fold(*x)))-int(uint8_t(jfs::fold(*y)));
}
void button(int x,int y,int w,const char*s,bool hot=false){box(x,y,w,30,hot?0x466e83:0x354452);label(x+8,y+5,s,0xffffff,(w-12)/10);}
unsigned refreshes=0;
void refresh(){++refreshes;}
void focus_visible_window(){focus=0;dirty=true;}
void focus_window(int id){focus=id;windows[id].hidden=false;dirty=true;}
void fit(Window&){}
int window_at_pointer(){for(int id:{settings_window,book_window}){const auto& w=windows[id];if(w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h))return id;}return -1;}
std::vector<int> launched;
void launch(int id){launched.push_back(id);menu=false;}
void rw_launch(){}void tm_launch(){}const uint8_t* taskman_icon(){static uint8_t p[1024];return p;}
void my_programs(){}bool code_open(const char*){return true;}
void web_launch(){launched.push_back(100);menu=false;}
bool spp_use(){return false;}bool spp_page(){return false;}void spp_open(){}void spp_paint(const Window&){}void spp_click(const Window&){}void spp_key(char){}void spp_wheel(int){}
void lan_launch(){launched.push_back(101);menu=false;}
void calc_launch(){launched.push_back(102);menu=false;}
void calc_launch_program(){calc_launch();}void pw_launch(){}
void solitaire_launch(){launched.push_back(103);menu=false;}
void blackjack_launch(){}void bowling_launch(){}void hearts_launch(){launched.push_back(119);menu=false;}
void flight_launch(){launched.push_back(120);menu=false;}
void restore_pointer(){}
void present_pointer(){}
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
bool print_busy(){return false;}bool print_room(){return !print_busy();}void print_start(){}void print_sheet(){}   // kernel/print.inc is not part of this test
#include "ruth.hpp"
#include "../kernel/book.inc"
#include "../kernel/settings.inc"
#include "../kernel/start_menu.inc"
int power_calls=0,logout_calls=0;void desktop_power(bool restart){power_calls+=restart?10:1;}
void desktop_logout(){++logout_calls;}
int console_control_pressed=-1,control_window=2;   // kernel/desktop.inc owns these
}
using namespace gui;

// ---------------------------------------------------------------------------
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
static std::string shots_dir;
static void shot(const char* name){
 std::string path=shots_dir+"/"+name+".ppm";FILE* f=fopen(path.c_str(),"wb");
 fprintf(f,"P6\n%d %d\n255\n",width,height);
 for(int i=0;i<width*height;++i){uint32_t p=buffer[i];fputc((p>>16)&255,f);fputc((p>>8)&255,f);fputc(p&255,f);}
 fclose(f);
}
static void setup_framebuffer(){
 canvas.address=buffer;canvas.pitch=uint64_t(width)*4;canvas.width=uint64_t(width);canvas.height=uint64_t(height);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;
 screen_fb=canvas;screen_fb.address=screen_buffer;screen=&screen_fb;fb=screen;
}
static void repaint(){
 fb=&canvas;box(0,0,width,height,desktop_color());
 const auto& w=windows[settings_window];if(w.open&&!w.hidden){paint_settings_frame(w);paint_settings(w);}
 box(0,height-panel,width,panel,0x29353f);
 char clock[48];taskbar_clock_text(clock,sizeof clock);label(width-int(jfs::length(clock))*10-12,height-panel+12,clock);
 paint_start_menu();
 fb=screen;dirty=false;
}
// Nothing is drawn outside the window (and its shadow), the start menu and the taskbar.
static bool outside_clean(){
 const auto& w=windows[settings_window];const TuRect m=start_rect();const uint32_t bg=desktop_color();
 for(int y=0;y<height-panel;++y)for(int x=0;x<width;++x){
  if(w.open&&!w.hidden&&x>=w.x&&x<w.x+w.w+8&&y>=w.y&&y<w.y+w.h+8)continue;
  if(menu&&x>=m.x&&x<m.x+m.w+6&&y>=m.y&&y<m.y+m.h+6)continue;
  if(buffer[y*width+x]!=bg){fprintf(stderr,"stray pixel at %d,%d\n",x,y);return false;}
 }
 return true;
}
static void click_at(int x,int y,bool same_time=false){if(!same_time)fake_time+=5000000;pointer_x=x;pointer_y=y;if(window_at_pointer()==settings_window)settings_click(windows[settings_window]);}
static void key(char c,bool shift=false){key_shift=shift;settings_key(c);key_shift=false;}
static std::string taskbar(){char b[48];taskbar_clock_text(b,sizeof b);return b;}
static std::vector<uint8_t> disk(jfs::disk_blocks*jfs::block_size);
static bool dread(void*,uint64_t b,void*o){if(b>=jfs::disk_blocks)return false;memcpy(o,disk.data()+b*4096,4096);return true;}
static bool dwrite(void*,uint64_t b,const void*i){if(b>=jfs::disk_blocks)return false;memcpy(disk.data()+b*4096,i,4096);return true;}
static bool dflush(void*){return true;}
static std::string file_text(const char* path){
 const int id=filesystem.resolve(path);if(id<0)return "<missing>";
 std::string s(filesystem.entries()[id].size,'\0');if(!s.empty()&&!filesystem.read_at(unsigned(id),0,s.data(),s.size()))return "<read failed>";return s;
}
static uint64_t utc(int y,unsigned m,unsigned d,unsigned h,unsigned mi){return uint64_t(clk::days_from_civil(y,m,d)*86400+h*3600+mi*60);}

int main(int argc,char**argv){
 shots_dir=argc>1?argv[1]:".";
 setup_framebuffer();
 CHECK(filesystem.format_blank({nullptr,dread,dwrite,dflush}));
 CHECK(filesystem.resolve("C:\\SYSTEM")>=0||filesystem.create("C:\\SYSTEM",true));
 fake_second=utc(2026,11,21,21,5);
 // ---- defaults, with no settings file ----------------------------------------------------------
 settings_load();
 CHECK(settings.zone==clk::default_zone&&!settings.h24&&settings.show_date&&!settings.rtc_local&&settings.background==0);
 CHECK(double_click_limit_ms==1200&&pointer_speed_halves==2);
 CHECK(taskbar()=="Sat Nov 21  2:05 PM");
 fake_second=0;CHECK(taskbar()=="Clock unavailable");fake_second=utc(2026,7,4,18,30);CHECK(taskbar()=="Sat Jul 4  12:30 PM");
 fake_second=utc(2026,11,21,21,5);
 // ---- the Control Panel opens on Date & Time --------------------------------------------------------
 cp_launch(CP_TIME);CHECK(windows[settings_window].open&&focus==settings_window&&cp.page==CP_TIME);
 CHECK(logbuf.find("CONTROL PANEL: opened")!=std::string::npos);
 repaint();shot("01-date-and-time");CHECK(outside_clean());
 // The pages are the Settings program's now (its own host test, tests/settings_app_host.cpp); here the kernel side:
 // the window opens and closes, and the settings the program sends change the clock, pointer and file.
 CHECK(!spp_page());repaint();shot("02-program-missing");CHECK(outside_clean());
 settings.zone=0;settings_changed();CHECK(taskbar()=="Sat Nov 21  9:05 PM");
 // the change shows at once; SETTINGS.TXT is written once things settle (half a second)
 CHECK(settings_pending&&file_text(settings_file).find("ZONE=0\n")==std::string::npos);
 settings_tick();CHECK(settings_pending);                       // not yet
 fake_time+=folder_interval(600);settings_tick();CHECK(!settings_pending);
 CHECK(file_text(settings_file).find("ZONE=0\n")!=std::string::npos);
 settings.zone=4;settings_changed();CHECK(taskbar()=="Sat Nov 21  2:05 PM");
 settings.h24=true;settings_changed();CHECK(taskbar()=="Sat Nov 21  14:05");
 settings.show_date=false;settings_changed();CHECK(taskbar()=="14:05");
 settings.rtc_local=true;settings_changed();CHECK(settings.rtc_local);
 fake_second=utc(2026,11,21,14,5);CHECK(taskbar()=="14:05");                 // the PC's clock reads local time
 fake_second=utc(2026,7,4,12,0);CHECK(taskbar()=="12:00");
 settings.rtc_local=false;settings_changed();fake_second=utc(2026,11,21,21,5);
 settings.h24=false;settings.show_date=true;settings_changed();CHECK(taskbar()=="Sat Nov 21  2:05 PM");
 settings.background=5;settings_changed();
 settings.pointer_speed=3;settings.double_click=2;settings_changed();CHECK(pointer_speed_halves==3&&double_click_limit_ms==500);
 CHECK(!settings.reverse_wheel&&!pointer_reverse_wheel);
 settings.reverse_wheel=true;settings_changed();CHECK(pointer_reverse_wheel);
 cp_go(CP_ABOUT);CHECK(cp.page==CP_ABOUT);cp_go(CP_TIME);
 { char cpu[64];cp_cpu_name(cpu,sizeof cpu);CHECK(cpu[0]);}
 // ---- the file: written, read back, and odd files are harmless ---------------------------------------------------
 settings_flush();
 { const std::string f=file_text(settings_file);
   CHECK(f.find("ZONE=4\n")!=std::string::npos&&f.find("BACKGROUND=5\n")!=std::string::npos&&f.find("POINTER=3\n")!=std::string::npos&&f.find("DOUBLECLICK=2\n")!=std::string::npos&&f.find("WHEEL=1\n")!=std::string::npos);}
 const Settings kept=settings;settings=default_settings;settings_apply();settings_load();
 CHECK(settings.zone==kept.zone&&settings.background==kept.background&&settings.pointer_speed==kept.pointer_speed&&settings.double_click==kept.double_click&&settings.reverse_wheel&&pointer_reverse_wheel);
 CHECK(double_click_limit_ms==500&&pointer_speed_halves==3);
 { const char odd[]="# hand edited\nZONE=99\nH24=1\nBACKGROUND=x\nPOINTER=0\nDOUBLECLICK=1\r\nNOPE=3\n=5\nDATE\n";
   CHECK(filesystem.store_text(settings_file,odd,sizeof odd-1));settings_load();
   CHECK(settings.zone==clk::default_zone&&settings.h24&&settings.background==0&&settings.pointer_speed==2&&settings.double_click==1&&settings.show_date&&!settings.reverse_wheel);}
 { std::string junk(4000,'\xff');CHECK(filesystem.store_text(settings_file,junk.data(),junk.size()));settings_load();
   CHECK(settings.zone==default_settings.zone&&settings.background==0);}
 CHECK(filesystem.store_text(settings_file,"",0));settings_load();CHECK(settings.zone==default_settings.zone);
 // a save that fails says so in the window
 filesystem.mounted=false;settings.h24=true;CHECK(!settings_save());CHECK(settings_problem[0]);
 repaint();shot("06-not-saved");CHECK(outside_clean());
 filesystem.mounted=true;CHECK(settings_save()&&!settings_problem[0]);settings.h24=false;settings_save();
 // Esc closes it
 key(27);CHECK(!windows[settings_window].open&&logbuf.find("CONTROL PANEL: closed")!=std::string::npos);
 // ---- the start menu --------------------------------------------------------------------------------------
 menu=true;menu_item=0;repaint();shot("07-start-menu");CHECK(outside_clean());
 { const TuRect r=start_rect();CHECK(r.x==4&&r.y+r.h<=height-panel&&r.y>0);
   for(int i=0;i<start_count;++i){
    pointer_x=r.x+60;pointer_y=r.y+start_item_y(i)+(start_items[i].action==SA_SEPARATOR?start_sep/2:start_row_now()/2);
    CHECK(start_item_at()==(start_items[i].action==SA_SEPARATOR?-1:i));
   }
   pointer_x=r.x+r.w+20;CHECK(start_item_at()<0);}
 // the keys skip the separator and wrap round
 {int sep=0;while(start_items[sep].action!=SA_SEPARATOR)++sep;menu_item=sep-1;start_step(1);CHECK(menu_item==sep+1);start_step(-1);CHECK(menu_item==sep-1);}   // 0.66.59: Print Queue adds another row above the separator
 menu_item=0;start_step(-1);CHECK(menu_item==start_count-1);
 // each entry does what it says
 auto index_of=[&](StartAction a){for(int i=0;i<start_count;++i)if(start_items[i].action==a)return i;return -1;};
 launched.clear();
 // 0.53.0: drag Calculator from the Start menu to the desktop; move it; drag it onto the taskbar to remove it
 { auto at=[&](int x,int y){fake_time+=5000000;pointer_x=x;pointer_y=y;};
   const TuRect r=start_rect();const int ci=index_of(SA_CALC);const int iy=r.y+start_item_y(ci)+start_row_now()/2;
   desk_n=0;desk_sel=-1;menu=true;
   at(r.x+60,iy);CHECK(start_item_at()==ci);start_press(ci);CHECK(start_pending==ci&&menu);
   at(r.x+80,iy-30);CHECK(start_release_step(true));at(400,200);CHECK(start_release_step(true)&&start_dragging);
   CHECK(start_release_step(false));
   CHECK(desk_n==1&&desk_icons[0].action==SA_CALC&&!menu&&!start_dragging&&start_pending<0);
   CHECK(desk_icons[0].x==((400-44)&~7)&&desk_icons[0].y==((200-44)&~7));
   // 0.61.0: Wordsmith and Bookkeeper can be left on the desktop and moved like the others
   CHECK(desk_allowed(SA_TUEY)&&desk_allowed(SA_BOOK)&&desk_allowed(SA_PLAYER)&&!desk_allowed(SA_SEPARATOR)&&!desk_allowed(SA_SHUTDOWN));
   { const int keep=desk_n;desk_add(SA_TUEY,300,150);desk_add(SA_BOOK,500,150);CHECK(desk_n==keep+2&&desk_icons[keep].action==SA_TUEY&&desk_icons[keep+1].action==SA_BOOK);
     const int bx=desk_icons[keep+1].x;desk_n=0;desk_load();bool found=false;for(int i=0;i<desk_n;++i)if(desk_icons[i].action==SA_BOOK&&desk_icons[i].x==bx)found=true;CHECK(found);
     desk_n=keep;desk_save();}
   { const int sx=desk_icons[0].x,sy=desk_icons[0].y;desk_n=0;desk_load();CHECK(desk_n==1&&desk_icons[0].action==SA_CALC&&desk_icons[0].x==sx&&desk_icons[0].y==sy);}
   menu=true;at(r.x+60,iy);start_press(ci);at(r.x+100,iy-60);start_release_step(true);at(300,300);start_release_step(true);start_release_step(false);CHECK(desk_n==1);
   menu=true;{const int ai=index_of(SA_ABOUT);const int ay=r.y+start_item_y(ai)+start_row_now()/2;launched.clear();
     at(r.x+60,ay);start_press(ai);at(300,300);start_release_step(true);CHECK(!start_dragging);start_release_step(false);CHECK(desk_n==1&&launched.size()==1&&launched.back()==3);}
   launched.clear();menu=true;at(r.x+60,iy);start_press(ci);CHECK(launched.empty());start_release_step(false);CHECK(!menu&&launched.size()==1&&launched.back()==102);launched.pop_back();
   { const int cx=desk_icons[0].x+40,cy=desk_icons[0].y+40;launched.clear();desk_click.count=0;
     at(cx,cy);CHECK(desk_press()&&desk_sel==0&&desk_drag==0);desk_drag_step(false);CHECK(launched.empty()&&desk_n==1);
     pointer_x=cx;pointer_y=cy;CHECK(desk_press());CHECK(launched.size()==1&&launched.back()==102);launched.pop_back();desk_drag_step(false);
     at(5,5);CHECK(!desk_press()&&desk_sel<0);
     fake_time+=50000000;desk_click.count=0;at(cx,cy);CHECK(desk_press());at(cx+120,cy+60);desk_drag_step(true);desk_drag_step(false);
     CHECK(desk_n==1&&desk_icons[0].x==((cx+120-desk_dx)&~7)&&desk_icons[0].y==((cy+60-desk_dy)&~7));
     { const int nx=desk_icons[0].x+40,ny=desk_icons[0].y+40;fake_time+=50000000;desk_click.count=0;at(nx,ny);CHECK(desk_press());at(nx+10,height-10);desk_drag_step(true);desk_drag_step(false);CHECK(desk_n==0);}
     desk_n=0;desk_load();CHECK(desk_n==0);
   } }
 menu=true;start_activate(index_of(SA_FILES));CHECK(!menu&&launched.back()==0);
 menu=true;start_activate(index_of(SA_BROWSER));CHECK(launched.back()==100);
 menu=true;start_activate(index_of(SA_LAN));CHECK(launched.back()==101);launched.pop_back();
 menu=true;start_activate(index_of(SA_CALC));CHECK(!menu&&launched.back()==102);launched.pop_back();
 menu=true;start_activate(index_of(SA_CONSOLE));CHECK(launched.back()==2);
 menu=true;start_activate(index_of(SA_ABOUT));CHECK(launched.back()==3);
 menu=true;start_activate(index_of(SA_EXIT));CHECK(launched.back()==4&&launched.size()==5);
 menu=true;start_activate(index_of(SA_CONTROL));CHECK(!menu&&windows[settings_window].open&&focus==settings_window);
 menu=true;start_activate(index_of(SA_BOOK));CHECK(windows[book_window].open&&focus==book_window);
 menu=true;start_activate(index_of(SA_TUEY));CHECK(windows[tuey_window].open&&focus==tuey_window);
 // 0.47.0: Restart and Shut Down need a second click
 menu=true;power_arm=SA_SEPARATOR;start_activate(index_of(SA_SHUTDOWN));CHECK(menu&&power_calls==0&&power_arm==SA_SHUTDOWN);
 start_activate(index_of(SA_RESTART));CHECK(menu&&power_calls==0&&power_arm==SA_RESTART);    // another item re-arms, nothing happens
 start_activate(index_of(SA_RESTART));CHECK(!menu&&power_calls==10&&power_arm==SA_SEPARATOR);
 menu=true;start_activate(index_of(SA_SHUTDOWN));start_activate(index_of(SA_SHUTDOWN));CHECK(!menu&&power_calls==11);
 // 0.66.51: Log Out needs a second click too
 menu=true;power_arm=SA_SEPARATOR;start_activate(index_of(SA_LOGOUT));CHECK(menu&&logout_calls==0&&power_arm==SA_LOGOUT);
 start_activate(index_of(SA_LOGOUT));CHECK(!menu&&logout_calls==1&&power_arm==SA_SEPARATOR&&power_calls==11);
 menu=true;power_arm=SA_SHUTDOWN;start_activate(index_of(SA_FILES));CHECK(power_arm==SA_SEPARATOR);launched.pop_back();
 menu=true;start_activate(index_of(SA_SEPARATOR));CHECK(menu);menu=false;
 // the title bars of Files, a message box and the Console (desktop.inc paints them with tu_paint_frame, 0.26.0)
 { fb=&canvas;box(0,0,width,height,0x3f6f8a);
   const Window files_w{30,20,460,200,0,0,0,0,true,false,false},about{520,20,460,190,0,0,0,0,true,false,false},con{30,260,460,200,0,0,0,0,true,false,false},about_hot{520,260,460,190,0,0,0,0,true,false,false};
   focus=settings_window;   // none of these has the focus
   tu_paint_frame(files_w,0,"Files - C:\\",files_icon_16,-1);
   focus=1;tu_paint_frame(about,1,"About MOKI 64",info_icon_16,-1,true);
   label(about.x+14,about.y+48,"MOKI 64 " MOKI_VERSION " - Moki Navigator");label(about.x+14,about.y+70,"No Windows. No Gates. No Problems.");
   tu_paint_frame(con,2,"Console",console_icon_16,1);
   tu_paint_frame(about_hot,1,"About MOKI 64",info_icon_16,2,true);
   // the message box has no minimize or maximize buttons: nothing drawn where they would be
   const TuRect mn=tu_control_rect(about,0);bool plain=true;
   for(int y=mn.y+4;y<mn.y+mn.h-4;++y)for(int x=mn.x+4;x<mn.x+mn.w-4;++x)if((buffer[y*width+x]&0xffffff)==0xffffff)plain=false;
   CHECK(plain);
   fb=screen;shot("10-title-bars");focus=0;}
 // a small screen
 width=640;height=480;setup_framebuffer();windows[settings_window]={0,0,640,436,0,0,0,0,true,false,true};
 cp.page=CP_TIME;repaint();shot("08-small-screen");CHECK(outside_clean());
 menu=true;repaint();shot("09-start-menu-small");CHECK(outside_clean());
 { const TuRect r=start_rect();CHECK(r.y>0);}
 printf("Control Panel and start menu tests passed: %u checks\n",checks);
 return 0;
}
