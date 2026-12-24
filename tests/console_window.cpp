// Host test for the windowed Console (kernel/console_window.inc). Compiles the real include against
// a software framebuffer with fake commands; the original header follows.
// Host GUI test for TUEY 64. It compiles the real kernel/tuey.inc against a
// software framebuffer and a RAM-disk JoeFS, then drives it with the same key
// codes and mouse calls the desktop sends. Screenshots go to the directory
// given as argv[1] (PPM). It does NOT test PS/2, the taskbar launcher or the
// window manager; those are covered by the QEMU guest test.
// Build: g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Iinclude tests/tuey_gui.cpp -o build/tuey-gui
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
// kernel/tuey.inc draws with the fonts that arch/x86_64/logo.S embeds in the kernel.
asm(".section .rodata\n.global tuey_fonts_blob\ntuey_fonts_blob:\n.incbin \"assets/fonts/tuey-fonts.bin\"\n.global tuey_icon_48\ntuey_icon_48:\n.incbin \"assets/branding/tuey-icon-48.rgba\"\n.global tuey_icon_16\ntuey_icon_16:\n.incbin \"assets/branding/tuey-icon-16.rgba\"\n.previous");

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

namespace gui{
constexpr int maxw=1920,maxh=1080,panel=44;
static uint32_t buffer[maxw*maxh],screen_buffer[maxw*maxh];
limine_framebuffer canvas{},screen_fb{};limine_framebuffer* screen=nullptr;
int width=1024,height=768;bool dirty=true,menu=false;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, window_count=4;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0}};
int focus=tuey_window,drag=-1;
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
int window_at_pointer(){const auto& w=windows[console_window];return w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h)?console_window:-1;}
void restore_pointer(){}
void present_pointer(){}
namespace perf{uint64_t t=0;uint64_t ticks(){t+=70000000ull;return t;}}
}
// ---- fakes for the shell side ----
bool wc_capture=false;
#include "console_tint.hpp"
namespace gui{void wc_put(char,bool,uint8_t=0);void wc_clear();void wc_idle();}
void say(const char* s){log(s);if(wc_capture)while(*s)gui::wc_put(*s++,false);}
char history_lines[50][1024]{};unsigned history_count=0,history_index=0;
void history_add(const char*s){if(!*s)return;jfs::copy(history_lines[history_count++],s,jfs::length(s)+1);history_index=history_count;}
void prompt(){say("C:\\> ");}
std::vector<char> pending;unsigned idles=0,painted_idles=0;
char key(){if(!pending.empty()){char c=pending.front();pending.erase(pending.begin());return c;}if(wc_capture)gui::wc_idle();return 0;}
std::vector<std::string> ran;
void command(char* line);
uint64_t fake_second=1;
uint64_t clock_now(){return fake_second;}
unsigned double_click_limit_ms=1200;
namespace gui{
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
bool print_busy(){return false;}bool print_room(){return !print_busy();}void print_start(){}void print_sheet(){}   // kernel/print.inc is not part of this test
int console_control_pressed=-1,control_window=2;   // kernel/desktop.inc owns these
void conp_key(char){}void conp_wheel(int){}void conp_paint(const Window&){}bool conp_use(){return true;}
#include "../kernel/console_window.inc"
}
using namespace gui;
void command(char* line){
 ran.push_back(line);
 std::string c(line);
 if(c=="HELP"){say("HELP - COMMANDS\n");say("DIR   LIST FILES\n");say("C:\\DOCS\\TUEY\\letter.TUI");say("\n");}
 else if(c=="MANY"){for(int i=0;i<120;++i){char b[32];snprintf(b,32,"line %d\n",i);say(b);}}
 else if(c=="LONG"){std::string s(300,'x');s+="\n";say(s.c_str());}
 else if(c=="CLS"){if(wc_capture)gui::wc_clear();}
 else if(c=="ASK"){say("CONTINUE? TYPE YES: ");std::string got;
  for(unsigned guard=0;guard<100000;++guard){char k=key();if(!k)continue;if(k=='\n')break;got+=k;char e[2]={k,0};say(e);}
  say(got=="YES"?"\nOK.\n":"\nCANCELLED.\n");}
 else say("UNKNOWN COMMAND. TYPE HELP.\n");
}
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
static std::string shots_dir;
static void shot(const char* name){
 std::string path=shots_dir+"/"+name+".ppm";FILE* f=fopen(path.c_str(),"wb");
 fprintf(f,"P6\n%d %d\n255\n",width,height);
 for(int i=0;i<width*height;++i){uint32_t p=buffer[i];fputc((p>>16)&255,f);fputc((p>>8)&255,f);fputc(p&255,f);}
 fclose(f);
}
namespace gui{void paint(){
 fb=&canvas;box(0,0,width,height,0x305060);
 const auto& w=windows[console_window];
 box(w.x+4,w.y+5,w.w,w.h,0x101820);box(w.x,w.y,w.w,w.h,0x23303b);box(w.x,w.y,w.w,30,0x3d718a);
 label(w.x+10,w.y+5,"Console",0xffffff);
 paint_wc(w);
 fb=screen;dirty=false;
}}
static void setup_framebuffer(){
 canvas.address=buffer;canvas.pitch=uint64_t(width)*4;canvas.width=uint64_t(width);canvas.height=uint64_t(height);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;
 screen_fb=canvas;screen_fb.address=screen_buffer;screen=&screen_fb;fb=screen;
}
static void enter(const char* s){char b[1100];jfs::copy(b,s,jfs::length(s)+1);wc_run_line(b,false);}
static std::string last_line(unsigned k=0){unsigned idx=(wc_last+wc_lines-k)%wc_lines;std::string s;for(unsigned i=0;i<wc_len[idx];++i)s+=char(wc_text[idx][i]&0x7f);return s;}
static unsigned lit(int x,int y,int w,int h){unsigned n=0;for(int yy=y;yy<y+h;++yy)for(int xx=x;xx<x+w;++xx)if(buffer[yy*width+xx]!=0x000000)++n;return n;}

int main(int argc,char**argv){
 shots_dir=argc>1?argv[1]:".";setup_framebuffer();
 windows[console_window].open=true;focus=console_window;
 const auto& w=windows[console_window];
 // before start: nothing is running
 CHECK(!wc_started);
 wc_start();
 CHECK(wc_started&&!wc_busy&&!::wc_capture);
 CHECK(last_line()=="C:\\> ");
 CHECK(last_line(1).rfind("MOKI 64 CONSOLE",0)==0);
 wc_start();CHECK(wc_count==2);                         // a second start changes nothing
 // a line the program submitted runs: the typed words are echoed after the prompt
 enter("HELP");
 CHECK(ran.size()==1&&ran[0]=="HELP");
 CHECK(last_line()=="C:\\> ");
 CHECK(last_line(1)=="C:\\DOCS\\TUEY\\letter.TUI");CHECK(last_line(3)=="HELP - COMMANDS");
 CHECK(last_line(4)=="C:\\> HELP");
 // history: every run line is remembered once (the program asks for it with call 101)
 enter("MANY");CHECK(history_count==2&&std::string(history_lines[1])=="MANY");
 CHECK(last_line(1)=="line 119");
 // long lines wrap when painted and do not overflow the buffer
 enter("LONG");
 CHECK(wc_len[(wc_last+wc_lines-2)%wc_lines]==240);
 paint();shot("console-long");
 // blocking command: the prompt is painted while it waits, answers come from key()
 pending.clear();ran.clear();idles=0;
 for(char ch:std::string("YES\n"))pending.push_back(ch);
 enter("ASK");
 CHECK(last_line(1)=="OK.");CHECK(last_line(2)=="CONTINUE? TYPE YES: YES");
 // DESKTOP never recurses
 ran.clear();enter("desktop");CHECK(ran.empty()&&last_line(1).rfind("ALREADY ON THE DESKTOP",0)==0);
 // CLS clears the window buffer only
 enter("CLS");CHECK(wc_count==1&&last_line()=="C:\\> ");
 // overlong input: the program says so and the kernel refuses
 {char z[1100];for(int i=0;i<1023;++i)z[i]='z';z[1023]=0;ran.clear();wc_run_line(z,true);CHECK(ran.empty()&&last_line(1).rfind("COMMAND TOO LONG",0)==0);}
 // unknown command
 enter("NOPE");CHECK(last_line(1)=="UNKNOWN COMMAND. TYPE HELP.");
 // very long scrollback keeps only wc_lines lines and never reads out of range
 for(int i=0;i<10;++i)enter("MANY");
 CHECK(wc_count==wc_lines);
 paint();
 // resize: tiny and huge windows paint without crashing
 windows[console_window].w=120;windows[console_window].h=60;paint();
 windows[console_window].w=900;windows[console_window].h=700;windows[console_window].x=20;windows[console_window].y=20;paint();shot("console-big");
 wc_put('B',true);
 // the pending-key queue belongs to the test only
 printf("Console window tests passed: %u checks\n",checks);
 return 0;
}
