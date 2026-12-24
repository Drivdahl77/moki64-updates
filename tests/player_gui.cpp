// Host GUI test for the Player (0.60.0), derived from calc_gui.cpp. The sound engine is a fake (hdax below).
// (Original header: Host GUI test for the Calculator (0.24.0). Compiles the real kernel/calc.inc (with tuey.inc
// for its drawing helpers) against a software framebuffer, clicks its keys and types on the
// keyboard, and checks the display. Screenshots (PPM) go to argv[1].
#define PLAYER_HOST_TEST
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "joefs64.hpp"
#include "accounts.hpp"
#include "console_font.hpp"
#include "tuey.hpp"
#include "tuey_outline.hpp"
#include "tuey_font.hpp"
#include "calc.hpp"
#include <functional>
#include <memory>
#include <vector>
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
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, calc_window=4, player_window=5, window_count=6;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0},{200,40,380,600,0,0,0,0},{150,40,600,520,0,0,0,0}};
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
int window_at_pointer(){const auto& w=windows[player_window];return w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h)?player_window:-1;}
void fit(Window&w){if(w.w>width-20)w.w=width-20;if(w.h>height-panel-20)w.h=height-panel-20;if(w.x+w.w>width)w.x=width-w.w;if(w.x<0)w.x=0;if(w.y<0)w.y=0;if(w.y>height-panel-w.h)w.y=height-panel-w.h;}
void restore_pointer(){}
void present_pointer(){}
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
bool print_busy(){return false;}bool print_room(){return !print_busy();}void print_start(){}   // kernel/print.inc is not part of this test
#include "../kernel/calc.inc"
}
// ---- a fake sound engine: the same names as kernel/hda.inc, no hardware ----
namespace hdax{
struct Player{struct{unsigned channels=2,rate=44100,bits=16;bool flt=false;} w;int state=0;bool finished=false,broken=false,held=false;uint64_t total_frames=0;unsigned volume=100;};
Player P;char msg[96];unsigned rate=44100;uint64_t played=0;std::string last_path;bool fail_next=false;
int last_force=-1;
bool pl_start(const char* path,int force,bool){last_force=force;last_path=path;msg[0]=0;if(fail_next){strcpy(msg,"ONLY PLAIN (PCM) WAV FILES CAN BE PLAYED.");fail_next=false;return false;}
 P.held=true;P.state=1;P.finished=false;P.total_frames=uint64_t(rate)*200;played=0;return true;}
void pl_stop(){P.held=false;P.state=0;}
void pl_pause(bool on){if(on&&P.state==1)P.state=2;else if(!on&&P.state==2)P.state=1;}
void pl_tick(){}
void pl_set_volume(unsigned v){P.volume=v>100?100:v;}
uint64_t pl_played(){return played;}
unsigned pl_seconds(){return P.held?unsigned(played/rate):0;}
unsigned pl_length(){return P.held?unsigned(P.total_frames/rate):0;}
}
namespace gui{
#include "../kernel/accounts_core.inc"
#include "../kernel/plp.inc"
#include "../kernel/player.inc"
int console_control_pressed=-1,control_window=2;   // kernel/desktop.inc owns these
}
extern "C" {extern const uint8_t player_icon_16[16*16*4];const uint8_t player_icon_16[16*16*4]={};extern const uint8_t player_icon_48[48*48*4];const uint8_t player_icon_48[48*48*4]={};}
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
 const auto& w=windows[player_window];if(w.open&&!w.hidden){paint_player_frame(w);paint_player(w);}
 box(0,height-panel,width,panel,0x29353f);
 fb=screen;dirty=false;
}
static bool outside_clean(){
 const auto& w=windows[player_window];
 for(int y=0;y<height-panel;++y)for(int x=0;x<width;++x){
  if(x>=w.x&&x<w.x+w.w+8&&y>=w.y&&y<w.y+w.h+8)continue;
  if(buffer[y*width+x]!=desk){fprintf(stderr,"stray pixel at %d,%d\n",x,y);return false;}
 }
 return true;
}
struct Memory {
 std::vector<uint8_t> bytes=std::vector<uint8_t>(jfs::disk_blocks*jfs::block_size);
 static bool read(void* p,uint64_t b,void* out){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(out,m.bytes.data()+b*4096,4096);return true;}
 static bool write(void* p,uint64_t b,const void* in){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(m.bytes.data()+b*4096,in,4096);return true;}
 static bool flush(void*){return true;}
 jfs::Device device(){return {this,read,write,flush};}
};
static void click_at(int x,int y){const auto& w=windows[player_window];pointer_x=x;pointer_y=y;player_hover();player_click(w);}
static void click_row(int k){const PlView v=pl_view(windows[player_window]);click_at(v.lx+100,v.ly+(k-plw.top)*pl_row+pl_row/2);}
static void click_rect(const TuRect& r){click_at(r.x+r.w/2,r.y+r.h/2);}

int main(int argc,char** argv){
 shots_dir=argc>1?argv[1]:"build/player-shots";
 canvas.address=buffer;canvas.pitch=uint64_t(width)*4;canvas.width=uint64_t(width);canvas.height=uint64_t(height);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;
 screen_fb=canvas;screen_fb.address=screen_buffer;screen=&screen_fb;fb=screen;
 tdoc.set_metrics(tuey::font_metrics(tfonts));

 auto mem=std::make_unique<Memory>();CHECK(filesystem.format_blank(mem->device()));
 filesystem.create("C:\\USERS",true);filesystem.create("C:\\USERS\\ANN",true);filesystem.create("C:\\USERS\\ANN\\MUSIC",true);
 filesystem.create("C:\\SHARED",true);filesystem.create("C:\\SHARED\\MUSIC",true);
 const char* songs[]={"Sunrise.wav","blue moon.WAV","Album Notes.txt","Zebra.wav","Alpha.wav"};
 for(const char* s:songs){char p[100]="C:\\USERS\\ANN\\MUSIC\\";strcat(p,s);filesystem.store_text(p,"x",1);}
 filesystem.create("C:\\USERS\\ANN\\MUSIC\\Rock",true);filesystem.store_text("C:\\USERS\\ANN\\MUSIC\\Rock\\Loud.wav","x",1);
 filesystem.store_text("C:\\SHARED\\MUSIC\\Family.wav","x",1);
 session.in=true;strcpy(session.name,"ANN");

 // opening: My Music, folders first, only .wav files, sorted without regard to case
 player_launch();
 CHECK(windows[player_window].open&&focus==player_window&&plw.loaded&&plw.tab==0);
 CHECK(logbuf.find("PLAYER: opened")!=std::string::npos);
 CHECK(plw.n==5);   // Rock, Alpha, blue moon, Sunrise, Zebra (the .txt is hidden)
 CHECK(plw.items[0].dir&&!strcmp(plw.items[0].name,"Rock"));
 CHECK(!strcmp(plw.items[1].name,"Alpha.wav")&&!strcmp(plw.items[2].name,"blue moon.WAV")&&!strcmp(plw.items[4].name,"Zebra.wav"));
 repaint();CHECK(outside_clean());shot("player-1-open");

 // 0.66.7: a .wav opened from Navigator shows its folder and plays that song (with the folder's songs as the queue)
 player_open_file("C:\\USERS\\ANN\\MUSIC\\Sunrise.wav");
 CHECK(hdax::P.state==1&&!strcmp(plw.playing,"Sunrise.wav")&&hdax::last_path=="C:\\USERS\\ANN\\MUSIC\\Sunrise.wav");
 CHECK(plw.qn==4&&plw.sel>=0&&!strcmp(plw.items[plw.sel].name,"Sunrise.wav"));
 player_open_file("C:\\SHARED\\MUSIC\\family.WAV");   // another folder, name in another case
 CHECK(hdax::P.state==1&&hdax::last_path=="C:\\SHARED\\MUSIC\\Family.wav"&&plw.n==1&&!strcmp(plw.folder,"C:\\SHARED\\MUSIC"));
 player_open_file("B:\\Songs\\x.wav");
 CHECK(hdax::P.state==1&&hdax::last_path=="B:\\Songs\\x.wav"&&!strcmp(plw.folder,"B:\\Songs"));   // 0.84.2: from a thumb drive too
 click_rect(pl_btn_rect(pl_view(windows[player_window]),2));CHECK(hdax::P.state==0);
 pl_select_tab(0);

 // the other tabs
 { const PlView v=pl_view(windows[player_window]);click_rect(pl_tab_rect(v,1));}
 CHECK(plw.tab==1&&plw.n==1&&!strcmp(plw.items[0].name,"Family.wav"));
 { const PlView v=pl_view(windows[player_window]);click_rect(pl_tab_rect(v,2));}
 CHECK(plw.tab==2&&plw.n==0&&strstr(plw.note,"not connected"));repaint();shot("player-2-z-offline");
 { const PlView v=pl_view(windows[player_window]);click_rect(pl_tab_rect(v,0));}
 CHECK(plw.tab==0&&plw.n==5);

 // folders: double-click enters, Up goes back
 click_row(0);CHECK(plw.sel==0);fake_time+=100000;click_row(0);
 CHECK(!strcmp(plw.folder+jfs::length(plw.folder)-5,"\\Rock")&&plw.n==1);
 { const PlView v=pl_view(windows[player_window]);click_rect(pl_up_rect(v));}
 CHECK(plw.n==5&&pl_at_root());
 { const PlView v=pl_view(windows[player_window]);click_rect(pl_up_rect(v));}   // already at the top: nothing happens
 CHECK(plw.n==5);

 // play a song by double-click: the queue is this folder's songs
 click_row(2);fake_time+=100000;click_row(2);
 CHECK(hdax::P.state==1&&plw.qn==4&&plw.qat==1&&!strcmp(plw.playing,"blue moon.WAV"));
 CHECK(hdax::last_path=="C:\\USERS\\ANN\\MUSIC\\blue moon.WAV");
 hdax::played=hdax::rate*65;repaint();CHECK(outside_clean());shot("player-3-playing");

 // buttons: pause, resume, next, previous, stop
 { const PlView v=pl_view(windows[player_window]);
   click_rect(pl_btn_rect(v,1));CHECK(hdax::P.state==2);repaint();shot("player-4-paused");
   click_rect(pl_btn_rect(v,1));CHECK(hdax::P.state==1);
   click_rect(pl_btn_rect(v,3));CHECK(plw.qat==2&&!strcmp(plw.playing,"Sunrise.wav"));
   hdax::played=hdax::rate*10;click_rect(pl_btn_rect(v,0));CHECK(plw.qat==2);   // 10 s in: Previous restarts the song
   hdax::played=hdax::rate*1;click_rect(pl_btn_rect(v,0));CHECK(plw.qat==1);   // 1 s in: Previous goes back
   click_rect(pl_btn_rect(v,2));CHECK(hdax::P.state==0&&!plw.playing[0]);
 }

 // the end of a song starts the next one; the end of the last one stops
 click_row(3);fake_time+=100000;click_row(3);CHECK(plw.qat==2);
 hdax::P.finished=true;hdax::P.held=true;player_tick();CHECK(plw.qat==3&&!strcmp(plw.playing,"Zebra.wav"));
 hdax::P.finished=true;hdax::P.state=0;hdax::P.held=false;player_tick();CHECK(!plw.playing[0]);CHECK(plw.qat==-1);

 // a song that cannot be played says why
 hdax::fail_next=true;click_row(1);fake_time+=100000;click_row(1);
 CHECK(hdax::P.state==0&&strstr(plw.note,"PCM"));repaint();shot("player-5-error");

 // the Sound button: Auto -> Speaker -> Headphones -> Auto; a song that is playing restarts on the new output
 click_row(1);fake_time+=100000;click_row(1);CHECK(hdax::P.state==1&&hdax::last_force==0);
 { const PlView v=pl_view(windows[player_window]);
   click_rect(pl_out_rect(v));CHECK(plw.output==1&&hdax::last_force==1&&hdax::P.state==1);
   click_rect(pl_out_rect(v));CHECK(plw.output==2&&hdax::last_force==2);repaint();shot("player-5b-headphones");
   click_rect(pl_out_rect(v));CHECK(plw.output==0&&hdax::last_force==0);
   click_rect(pl_btn_rect(v,2));CHECK(hdax::P.state==0);
   click_rect(pl_out_rect(v));CHECK(plw.output==1&&hdax::P.state==0);click_rect(pl_out_rect(v));click_rect(pl_out_rect(v));CHECK(plw.output==0);}

 // volume: slider, keys
 { const PlView v=pl_view(windows[player_window]);const TuRect r=pl_vol_rect(v);click_at(r.x+r.w/2,r.y+9);CHECK(hdax::P.volume>=45&&hdax::P.volume<=55);
   click_at(r.x+1,r.y+9);CHECK(hdax::P.volume<=2);click_at(r.x+r.w-1,r.y+9);CHECK(hdax::P.volume>=98);}
 player_key('-');CHECK(hdax::P.volume<=90);player_key('+');player_key('+');CHECK(hdax::P.volume==100);

 // keyboard: choose, play, pause, stop, up
 plw.sel=0;player_key(2);CHECK(plw.sel==1);player_key('\n');CHECK(hdax::P.state==1&&plw.qat==0);
 player_key(' ');CHECK(hdax::P.state==2);player_key(' ');CHECK(hdax::P.state==1);
 player_key('s');CHECK(hdax::P.state==0);

 // closing the window does not stop the music
 player_key('\n');CHECK(hdax::P.state==1);
 player_request_close();CHECK(!windows[player_window].open&&hdax::P.state==1);
 player_launch();CHECK(windows[player_window].open&&hdax::P.state==1);
 // a new person logging in: nothing carries over
 player_reset();CHECK(hdax::P.state==0&&!plw.loaded&&plw.n==0);

 // narrow window: nothing draws outside it
 plw.loaded=false;session.in=false;player_launch();CHECK(plw.n==0&&strstr(plw.note,"not there yet"));
 windows[player_window].w=520;windows[player_window].h=420;repaint();CHECK(outside_clean());shot("player-6-small-no-folder");
 printf("Player GUI tests passed: %u checks\n",checks);
 return 0;
}
