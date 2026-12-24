// Host GUI test for the Calculator (0.24.0). Compiles the real kernel/calc.inc (with tuey.inc
// for its drawing helpers) against a software framebuffer, clicks its keys and types on the
// keyboard, and checks the display. Screenshots (PPM) go to argv[1].
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "joefs64.hpp"
#include "console_font.hpp"
#include "tuey.hpp"
#include "tuey_outline.hpp"
#include "tuey_font.hpp"
#include "calc.hpp"
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
asm(".section .rodata\n.global tuey_fonts_blob\ntuey_fonts_blob:\n.incbin \"assets/fonts/tuey-fonts.bin\"\n.global tuey_icon_48\ntuey_icon_48:\n.incbin \"assets/branding/tuey-icon-48.rgba\"\n.global tuey_icon_16\ntuey_icon_16:\n.incbin \"assets/branding/tuey-icon-16.rgba\"\n.global calc_icon_48\ncalc_icon_48:\n.incbin \"assets/branding/calc-icon-48.rgba\"\n.global calc_icon_16\ncalc_icon_16:\n.incbin \"assets/branding/calc-icon-16.rgba\"\n.previous");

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
uint64_t clock_now(){return 1;}
unsigned double_click_limit_ms=1200;
namespace gui{
constexpr int maxw=1920,maxh=1080,panel=44;
static uint32_t buffer[maxw*maxh],screen_buffer[maxw*maxh];
limine_framebuffer canvas{},screen_fb{};limine_framebuffer* screen=nullptr;
int width=1024,height=768;bool dirty=true,menu=false;int menu_item=0;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, calc_window=4, window_count=5;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0},{200,40,380,600,0,0,0,0}};
int focus=navigator_window,drag=-1;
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
void multiline(int,int,const char*,int,int,int=0){}
void decimal(uint64_t v,char* out){char b[24];unsigned n=0;do{b[n++]=char('0'+v%10);v/=10;}while(v);unsigned i=0;while(n)out[i++]=b[--n];out[i]=0;}
void copystr(char* d,const char*s,unsigned cap){unsigned i=0;while(s[i]&&i+1<cap){d[i]=s[i];++i;}d[i]=0;}
void append(char* out,unsigned cap,const char* value){unsigned n=unsigned(jfs::length(out));copystr(out+n,value,cap-n);}
int name_order(const char* x,const char* y){while(*x&&jfs::fold(*x)==jfs::fold(*y)){++x;++y;}return int(uint8_t(jfs::fold(*x)))-int(uint8_t(jfs::fold(*y)));}
void button(int x,int y,int w,const char*s,bool hot=false){box(x,y,w,30,hot?0x466e83:0x354452);label(x+8,y+5,s,0xffffff,(w-12)/10);}
void refresh(){}
void focus_visible_window(){focus=0;dirty=true;}
void focus_window(int id){focus=id;windows[id].hidden=false;dirty=true;}
int window_at_pointer(){const auto& w=windows[calc_window];return w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h)?calc_window:-1;}
void fit(Window&w){if(w.w>width-20)w.w=width-20;if(w.h>height-panel-20)w.h=height-panel-20;if(w.x+w.w>width)w.x=width-w.w;if(w.x<0)w.x=0;if(w.y<0)w.y=0;if(w.y>height-panel-w.h)w.y=height-panel-w.h;}
void restore_pointer(){}
void present_pointer(){}
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
bool print_busy(){return false;}bool print_room(){return !print_busy();}void print_start(){}   // kernel/print.inc is not part of this test
#include "../kernel/calc.inc"
int console_control_pressed=-1,control_window=2;   // kernel/desktop.inc owns these
}
using namespace gui;

static std::string shots_dir;
static void shot(const char* name){
 std::string path=shots_dir+"/"+name+".ppm";FILE* f=fopen(path.c_str(),"wb");
 fprintf(f,"P6\n%d %d\n255\n",width,height);
 for(int i=0;i<width*height;++i){uint32_t p=buffer[i];fputc((p>>16)&255,f);fputc((p>>8)&255,f);fputc(p&255,f);}
 fclose(f);
}
constexpr uint32_t desk=0x3f6f8a;
static void repaint(){
 fb=&canvas;box(0,0,width,height,desk);
 const auto& w=windows[calc_window];if(w.open&&!w.hidden){paint_calc_frame(w);paint_calc(w);}
 box(0,height-panel,width,panel,0x29353f);
 fb=screen;dirty=false;
}
static bool outside_clean(){
 const auto& w=windows[calc_window];
 for(int y=0;y<height-panel;++y)for(int x=0;x<width;++x){
  if(x>=w.x&&x<w.x+w.w+8&&y>=w.y&&y<w.y+w.h+8)continue;
  if(buffer[y*width+x]!=desk){fprintf(stderr,"stray pixel at %d,%d\n",x,y);return false;}
 }
 return true;
}
static std::string shown(){char t[64];calc_engine.display(t);return t;}
// Clicks the key with this label (scientific keys too).
static void click_key(const char* label){
 const auto& w=windows[calc_window];const CalcView v=calc_view(w);
 const int extra=cs.scientific?3:0;
 for(int row=0;row<6;++row)for(int col=0;col<v.cols;++col){
  const char* l=col<extra?calc_sci[row*3+col].label:calc_basic[row*4+col-extra].label;
  if(std::strcmp(l,label))continue;
  const TuRect r=calc_key_rect(v,col,row);pointer_x=r.x+r.w/2;pointer_y=r.y+r.h/2;calc_hover();calc_click(w);return;
 }
 for(int i=0;i<5;++i)if(!std::strcmp(calc_mem[i].label,label)){const TuRect r=calc_mem_rect(v,i);pointer_x=r.x+5;pointer_y=r.y+5;calc_click(w);return;}
 fprintf(stderr,"no key %s\n",label);abort();
}
static void clicks(std::initializer_list<const char*> keys){for(const char* k:keys)click_key(k);}
static void type(const char* s,bool ctrl=false){for(;*s;++s){key_ctrl=ctrl;calc_key(*s);key_ctrl=false;}}

int main(int argc,char** argv){
 shots_dir=argc>1?argv[1]:"build/calc-shots";
 canvas.address=buffer;canvas.pitch=uint64_t(width)*4;canvas.width=uint64_t(width);canvas.height=uint64_t(height);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;
 screen_fb=canvas;screen_fb.address=screen_buffer;screen=&screen_fb;fb=screen;
 tdoc.set_metrics(tuey::font_metrics(tfonts));

 cs.fpu_ready=true;               // the host's x87 unit is on already (calc_launch turns it on in MOKI 64)
 calc_engine.clear_all();
 calc_launch();
 CHECK(windows[calc_window].open&&focus==calc_window&&windows[calc_window].w==calc_basic_w);
 CHECK(logbuf.find("CALC: opened")!=std::string::npos);
 repaint();CHECK(outside_clean());shot("calc-basic-empty");

 // the mouse
 clicks({"1","2","+","7","="});CHECK(shown()=="19");CHECK(std::string(calc_engine.expr)=="12 + 7 =");
 clicks({"C","9","sqrt","x","4","="});CHECK(shown()=="12");
 clicks({"C","2","0","0","+","1","5","%","="});CHECK(shown()=="230");
 clicks({"C","1","/","0","="});CHECK(shown()=="Cannot divide by 0");repaint();shot("calc-basic-error");
 clicks({"C","1","2","3","4",".","5","6","+/-"});CHECK(shown()=="-1234.56");
 clicks({"Back","Back"});CHECK(shown()=="-1234.");
 clicks({"MS"});CHECK(calc_engine.has_memory);clicks({"C","MR","+","1","="});CHECK(shown()=="-1233");
 clicks({"C","1","2","5","x","8","-"});repaint();CHECK(outside_clean());shot("calc-basic-working");
 clicks({"5","="});CHECK(shown()=="995");

 // Scientific: the window grows, the extra keys work
 { const TuRect r=calc_tab_rect(calc_view(windows[calc_window]),1);pointer_x=r.x+5;pointer_y=r.y+5;calc_click(windows[calc_window]);}
 CHECK(cs.scientific&&windows[calc_window].w==calc_sci_w);
 clicks({"C","3","0","sin"});CHECK(shown()=="0.5");
 clicks({"C","2","x^y","1","0","="});CHECK(shown()=="1024");
 clicks({"C","(","1","+","2",")","x","(","3","+","4",")","="});CHECK(shown()=="21");
 clicks({"C","5","n!"});CHECK(shown()=="120");
 clicks({"C","1","0","0","0","log"});CHECK(shown()=="3");
 clicks({"C","pi"});CHECK(shown()=="3.14159265359");
 clicks({"C","2","7","y root","3","="});CHECK(shown()=="3");
 clicks({"C","1",".","5","EE","3","="});CHECK(shown()=="1500");
 { const TuRect r=calc_angle_rect(calc_view(windows[calc_window]));pointer_x=r.x+5;pointer_y=r.y+5;calc_click(windows[calc_window]);}
 CHECK(!calc_engine.degrees);clicks({"C","pi","cos"});CHECK(shown()=="-1");
 clicks({"C","2","x^y","0",".","5","+","1","="});repaint();CHECK(outside_clean());shot("calc-scientific");
 CHECK(shown()=="2.41421356237");
 clicks({"C","1","e^x"});repaint();shot("calc-scientific-e");CHECK(shown()=="2.71828182846");

 // the keyboard
 type("\x1b""2+3*4\n");CHECK(shown()=="14");
 type("\x1b""(2+3)*4=");CHECK(shown()=="20");
 type("\x1b""100/8\n");CHECK(shown()=="12.5");
 type("\x1b""45t");CHECK(shown()=="1.61977519054");   // still radians: tan(45 rad)
 CHECK(shown()!="Error");
 type("\x1b""1234\x08\x08");CHECK(shown()=="12");
 type("\x1b""5!");CHECK(shown()=="120");
 type("\x1b""2^8\n");CHECK(shown()=="256");
 type("\x1b""9@");CHECK(shown()=="3");
 // copy and paste
 type("\x1b""6*7\n");type("c",true);CHECK(clip_has()&&std::string(clip_text,clip_text_len)=="42");
 clip_put(-1,"$1,234.50\n",10);type("\x1b");type("v",true);CHECK(shown()=="1234.5");type("*2\n");CHECK(shown()=="2469");
 clip_put(-1,"hello",5);type("\x1b");type("v",true);CHECK(std::string(cs.note)=="The clipboard has no number");CHECK(shown()=="0");

 // back to Basic: narrower again
 { const TuRect r=calc_tab_rect(calc_view(windows[calc_window]),0);pointer_x=r.x+5;pointer_y=r.y+5;calc_click(windows[calc_window]);}
 CHECK(!cs.scientific&&windows[calc_window].w==calc_basic_w);
 // hovering a key highlights it
 { const TuRect r=calc_key_rect(calc_view(windows[calc_window]),3,5);pointer_x=r.x+4;pointer_y=r.y+4;CHECK(calc_hover());CHECK(cs.hover==23);CHECK(!calc_hover());}
 // a small window still draws only inside itself
 windows[calc_window].h=470;windows[calc_window].w=300;repaint();CHECK(outside_clean());shot("calc-small");
 calc_request_close();CHECK(!windows[calc_window].open);
 printf("Calculator GUI tests passed: %u checks\n",checks);
 return 0;
}
