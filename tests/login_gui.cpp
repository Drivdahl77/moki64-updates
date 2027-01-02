// Host GUI test for the Control Panel and the start menu (0.18.0). It compiles the real
// kernel/settings.inc and kernel/start_menu.inc (with tuey.inc and book.inc) against a
// software framebuffer and a RAM-disk JoeFS, then drives it with the same key
// codes and mouse calls the desktop sends. Screenshots go to the directory
// given as argv[1] (PPM). It does NOT test PS/2, the taskbar launcher or the
// window manager; those are covered by the QEMU guest test.
// Build: g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Iinclude tests/settings_gui.cpp -o build/settings-gui
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <memory>
#include "joefs64.hpp"
#include "perf.hpp"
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
int console_control_pressed=-1,control_window=2;bool desktop_key_input=false;int drawn_x=-1,drawn_y=-1;void paint_pointer(){}
}
using namespace gui;


#define MOKI_UNUSED
unsigned pointer_buttons=0,pointer_generation=0;
bool console_boot(){return false;}
void redraw_view(){}
static std::string out,input;static size_t ip=0;
static unsigned cx=1,cy=0;struct Cell{char c;bool b;uint8_t t;};static Cell cells[4][80];static uint8_t console_tint=0;
static bool z_drive_current=false;static bool wc_capture=false;struct Pager{bool active=false;}pager;
static void say(const char* s){out+=s;}
static void console_char(char c,bool=false){out+=c;}
static void draw_cell(unsigned,unsigned){}
static void clear_console(){}
static bool stop_at_end=false;static char key(){if(ip>=input.size()){if(stop_at_end)throw 1;return 0;}return input[ip++];}
static bool confirm(const char*){return true;}
static void history_save(){}
static void history_load(){}
static void command(char*){}
static unsigned history_count=0,history_index=0;static bool history_dirty=false;
#include "../kernel/accounts_core.inc"
#include "../kernel/login.inc"
int main(int argc,char** argv){
 const char* dir=argc>1?argv[1]:".";
 static uint32_t pix[1024*768];limine_framebuffer real{pix,1024*4,1024,768,16,8,0};fb=&real;
 jfs::Fs dummy;(void)dummy;
 const uint8_t s[8]={1,2,3,4,5,6,7,8};
 accounts::clear(users);
 accounts::add(users,"admin","adminpw",accounts::Level::Admin,s);
 accounts::add(users,"joe","joepw",accounts::Level::User,s);
 accounts::add(users,"ann","annpw",accounts::Level::Operator,s);
 // wrong password, then switch to ann with Down, right password
 input="xx\n\x02\x02" "annpw\n";ip=0;
 const bool ok=gui::gui_login();
 int bad=0;
 if(!ok||!session.in||strcmp(session.name,"ANN")){printf("FAIL login ok=%d name=%s\n",ok,session.name);bad=1;}
 // screenshot of the window with a name picked and 3 stars typed
 session=accounts::Session{};input="\x02" "abc";ip=0;stop_at_end=true;
 try{gui::gui_login();}catch(int){}
 FILE* f=fopen((std::string(dir)+"/login.ppm").c_str(),"wb");fprintf(f,"P6\n1024 768\n255\n");
 for(int i=0;i<1024*768;++i){uint32_t v=pix[i];fputc((v>>16)&255,f);fputc((v>>8)&255,f);fputc(v&255,f);}fclose(f);
 printf("login window test %s\n",bad?"FAILED":"passed");return bad;
}
