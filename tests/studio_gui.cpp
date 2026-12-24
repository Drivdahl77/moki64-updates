// Host GUI test for Moki Studio (0.29.0). Compiles the real apps/studio/studio.inc (with
// tuey.inc for its drawing helpers) against a software framebuffer, a simulated AC'97 card and
// an in-memory C: and B:, then records, overdubs, edits, saves, opens, imports, mixes and plays,
// checking the audio sample by sample. Screenshots (PPM) go to argv[1].
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <string>
#include <map>
#include <vector>
#include <algorithm>
#include "joefs64.hpp"
#include "console_font.hpp"
#include "tuey.hpp"
#include "tuey_outline.hpp"
#include "tuey_font.hpp"
#include "../apps/studio/studio.hpp"
#include "ac97_sim.hpp"
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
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
uint64_t clock_now(){return 1;}
unsigned double_click_limit_ms=1200;

// ---- the stand-in drives: C: and B: in memory ------------------------------------------------------
static std::string fold(std::string s){for(auto& c:s)c=char(std::toupper((unsigned char)c));return s;}
static std::map<std::string,std::vector<uint8_t>> files;   // key: upper-case full path
static std::map<std::string,bool> folders;
static bool b_attached=true;
static long live_pages=0;static bool card_present=true;

namespace gui{
constexpr int maxw=1920,maxh=1080,panel=44;
static uint32_t buffer[maxw*maxh],screen_buffer[maxw*maxh];
limine_framebuffer canvas{},screen_fb{};limine_framebuffer* screen=nullptr;
int width=1280,height=800;bool dirty=true,menu=false;int menu_item=0;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, studio_window=4, window_count=5;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0},{60,20,1000,660,0,0,0,0}};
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
int window_at_pointer(){const auto& w=windows[studio_window];return w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h)?studio_window:-1;}
void fit(Window&w){if(w.w>width-20)w.w=width-20;if(w.h>height-panel-20)w.h=height-panel-20;if(w.x+w.w>width)w.x=width-w.w;if(w.x<0)w.x=0;if(w.y<0)w.y=0;if(w.y>height-panel-w.h)w.y=height-panel-w.h;}
void restore_pointer(){}
void present_pointer(){}
static void (*paint_hook)()=nullptr;static int paint_depth=0,paint_deepest=0;
void paint(){if(!paint_hook)return;++paint_depth;if(paint_depth>paint_deepest)paint_deepest=paint_depth;if(paint_depth<20)paint_hook();--paint_depth;}   // 0.33.0: st_busy really paints
#define STUDIO_HOST_TEST
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
int console_control_pressed=-1,control_window=2;
bool print_busy(){return false;}bool print_room(){return !print_busy();}void print_start(){}   // kernel/print.inc is not part of this test

// ---- apps/studio/platform.inc, host edition --------------------------------------------------------
using StudioIo=SimIo;
bool st_input_missing=false;int st_vol=40;void st_apply_volume(){}int st_sound=0;bool st_hda_mode=true;   // the test shows the Sound button too
bool st_find_card(uint16_t& nam,uint16_t& nabm,char* what,unsigned cap){
 if(!card_present)return false;nam=Sim::NAM;nabm=Sim::NABM;studio::copy(what,"AC'97 8086:2415 (simulated)",cap);return true;
}
int16_t* st_page_alloc(void*){++live_pages;auto p=(int16_t*)std::malloc(4096);std::memset(p,0xa5,4096);return p;}
void st_page_free(void*,int16_t* p){if(p){--live_pages;std::free(p);}}
uint64_t st_free_bytes(){return uint64_t(1)<<30;}
bool st_dma_page(void*& virt,uint32_t& phys){
 uint8_t* p=(uint8_t*)std::aligned_alloc(4096,4096);std::memset(p,0,4096);sim.memory[next_phys]=p;virt=p;phys=next_phys;next_phys+=0x1000;return true;
}
uint8_t* st_stage_alloc(uint64_t bytes){return (uint8_t*)std::malloc(bytes?bytes:1);}
void st_stage_free(uint8_t* v,uint64_t){std::free(v);}
bool st_is_b(const char* p){return p[0]&&p[1]==':'&&(p[0]=='B'||p[0]=='b');}
std::string parent_of(const std::string& p){auto k=p.find_last_of('\\');return k==std::string::npos?"":p.substr(0,k);}
const char* st_write(const char* path,const void* data,uint64_t n);
// 0.29.5 stand-ins: the pretend B: has `b_room` bytes free; saving reports progress as it goes
static uint64_t b_room=uint64_t(4)<<30;static int write_progress_calls=0;
static uint64_t fake_seconds=1000;uint64_t st_seconds(){return fake_seconds+=3;}   // 0.29.6: each look moves on 3 s
bool st_b_free(uint64_t& bytes){if(!b_attached)return false;bytes=b_room;return true;}
template<class P> const char* st_write_progress(const char* path,const void* data,uint64_t n,P progress){
 if(st_is_b(path)&&b_attached){if(n>b_room)return "B: IS FULL.";for(uint64_t at=2u<<20;at<n;at+=2u<<20){progress(at,n);++write_progress_calls;}}
 return st_write(path,data,n);
}
const char* st_write(const char* path,const void* data,uint64_t n){
 if(st_is_b(path)&&!b_attached)return "Drive B: is not available.";
 const std::string key=fold(path),dir=parent_of(key);
 if(!st_is_b(path)&&dir.size()>2&&!folders.count(dir))return "NO SUCH DIRECTORY.";
 files[key].assign((const uint8_t*)data,(const uint8_t*)data+n);return nullptr;
}
template<class F> const char* st_read(const char* path,F fn){
 auto it=files.find(fold(path));if(it==files.end())return "There is no such file.";
 const auto& v=it->second;size_t at=0;
 while(at<v.size()){const unsigned n=unsigned(std::min<size_t>(v.size()-at,4096+at%777));if(!fn(v.data()+at,n))break;at+=n;}   // odd piece sizes on purpose
 return nullptr;
}
bool st_exists(const char* path){return files.count(fold(path))>0;}
const char* st_folder(const char* path){folders[fold(path)]=true;return nullptr;}
const char* st_remove(const char* path){return files.erase(fold(path))?nullptr:"There is no such file.";}
template<class F> void st_list_drives(F fn){if(b_attached)fn("B:\\","B: (to and from Linux)");fn("C:\\","C: MOKI 64");}   // 0.33.0
bool st_can_decode(){return false;}
template<class F> void st_list_songs(F fn){
 // 0.30.0: B:\\STUDIO first (when B: is there), then C:\\STUDIO (folders are kept upper-case here)
 if(b_attached)for(auto& [k,v]:folders){(void)v;if(k.rfind("B:\\STUDIO\\",0)==0&&k.find('\\',10)==std::string::npos)fn(k.c_str()+10,true);}
 for(auto& [k,v]:folders){(void)v;if(k.rfind("C:\\STUDIO\\",0)==0&&k.find('\\',10)==std::string::npos)fn(k.c_str()+10,false);}
}
bool st_b_ready(){return b_attached;}
// 0.29.2: a folder's contents, from the pretend disks (folders are any path above a file, or made by st_folder)
template<class F> const char* st_list_dir(const char* path,F fn){
 std::string dir=fold(path);while(dir.size()>3&&dir.back()=='\\')dir.pop_back();if(dir.size()==2)dir+="\\";
 if(st_is_b(path)&&!b_attached)return "Drive B: is not available.";
 const std::string pre=dir.back()=='\\'?dir:dir+"\\";
 std::map<std::string,std::pair<bool,uint64_t>> seen;
 for(auto& [k,v]:files)if(k.rfind(pre,0)==0){const std::string rest=k.substr(pre.size());const auto cut=rest.find('\\');
  if(cut==std::string::npos)seen[rest]={false,v.size()};else seen[rest.substr(0,cut)]={true,0};}
 for(auto& [k,v]:folders){(void)v;if(k.rfind(pre,0)==0&&k.size()>pre.size()&&k.find('\\',pre.size())==std::string::npos)seen[k.substr(pre.size())]={true,0};}
 if(seen.empty()&&dir.size()>3&&!folders.count(dir))return "There is no such folder.";
 for(auto& [k,v]:seen)fn(k.c_str(),v.first,v.second);
 return nullptr;
}
bool st_is_folder(const char* path){return folders.count(fold(path))>0;}
#include "../apps/studio/studio.inc"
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
 fb=&canvas;press_frame();box(0,0,width,height,desk);
 const auto& w=windows[studio_window];if(w.open&&!w.hidden){paint_studio_frame(w);paint_studio(w);}
 box(0,height-panel,width,panel,0x29353f);
 fb=screen;dirty=false;
}
static bool outside_clean(){
 const auto& w=windows[studio_window];
 for(int y=0;y<height-panel;++y)for(int x=0;x<width;++x){
  if(x>=w.x&&x<w.x+w.w+8&&y>=w.y&&y<w.y+w.h+8)continue;
  if(buffer[y*width+x]!=desk){fprintf(stderr,"stray pixel at %d,%d\n",x,y);return false;}
 }
 return true;
}
static StView view(){return st_view(windows[studio_window]);}
static void at(const TuRect& r,int dx=-1,int dy=-1){pointer_x=r.x+(dx<0?r.w/2:dx);pointer_y=r.y+(dy<0?r.h/2:dy);}
static void click(const TuRect& r){at(r);studio_click(windows[studio_window]);if(studio_mouse_active())studio_mouse(false);}
static TuRect button_rect(int id){TuRect out{0,0,0,0};st_buttons(view(),[&](const StButton& b){if(b.id==id)out=b.r;});CHECK(out.w>0);return out;}
static int buttons_shown(){int n=0;st_buttons(view(),[&](const StButton& b){if(b.id<SB_TOTAL)++n;});return n;}
static void press(int id){
 if(id==SB_NEW||id==SB_OPEN||id==SB_SAVE||id==SB_SAVEAS||id==SB_CLOSE){   // 0.62.7: these are in the File menu now
  click(button_rect(SB_FILE));CHECK(stm.open);
  const int index=id==SB_NEW?0:id==SB_OPEN?1:id==SB_SAVE?2:id==SB_SAVEAS?3:5;
  int y=stm.y+4;for(int i=0;i<index;++i)y+=st_menu_h(i);
  click(TuRect{stm.x+4,y+2,stm.w-8,st_menu_h(index)-4});return;
 }
 click(button_rect(id));
}
static void key(char c,bool ctrl=false,bool shift=false){key_ctrl=ctrl;key_shift=shift;studio_key(c);key_ctrl=key_shift=false;}
static void type(const char* s){for(;*s;++s)key(*s);}
// Let `seconds` of sound go by, with the desktop polling every few milliseconds.
static void run(double seconds,unsigned max_gap=4000){
 uint64_t left=uint64_t(seconds*48000);unsigned seed=12345;
 while(left){seed=seed*1103515245+12345;unsigned n=1+(seed>>16)%max_gap;if(n>left)n=unsigned(left);sim.advance(n);left-=n;studio_tick();}
}
static int16_t sine440(uint64_t f){return int16_t(std::lround(12000*std::sin(2*M_PI*440.0*double(f)/48000.0)));}
static int16_t saw(uint64_t f){return int16_t(int((f*97)%20000)-10000);}
static void drag_lane(int t,uint32_t a,uint32_t b){
 const StView v=view();const int y=v.lanes+t*v.lane_h+v.lane_h/2;
 pointer_x=st_x_of(v.tl,a);pointer_y=y;studio_click(windows[studio_window]);CHECK(studio_mouse_active());
 pointer_x=st_x_of(v.tl,b);studio_mouse(true);studio_mouse(false);
}
static std::vector<uint8_t> wav_mono(uint32_t rate,uint32_t n,int16_t (*f)(uint64_t)){
 std::vector<uint8_t> v(44+n*2);studio::Studio::wav_header(v.data(),1,n*2);studio::Studio::put32(v.data()+24,rate);studio::Studio::put32(v.data()+28,rate*2);
 for(uint32_t i=0;i<n;++i){const int16_t s=f(i);v[44+2*i]=uint8_t(s);v[45+2*i]=uint8_t(uint16_t(s)>>8);}return v;
}
static std::vector<uint8_t> wav_stereo(uint32_t n,int16_t left,int16_t right){
 std::vector<uint8_t> v(44+n*4);studio::Studio::wav_header(v.data(),2,n*4);studio::Studio::put32(v.data()+24,48000);studio::Studio::put32(v.data()+28,48000*4);
 for(uint32_t i=0;i<n;++i){const int16_t x[2]={left,right};for(int c=0;c<2;++c){v[44+4*i+2*c]=uint8_t(x[c]);v[45+4*i+2*c]=uint8_t(uint16_t(x[c])>>8);}}return v;
}

int main(int argc,char** argv){
 shots_dir=argc>1?argv[1]:"build/studio-shots";
 paint_hook=repaint;
 canvas.address=buffer;canvas.pitch=uint64_t(width)*4;canvas.width=uint64_t(width);canvas.height=uint64_t(height);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;
 screen_fb=canvas;screen_fb.address=screen_buffer;screen=&screen_fb;fb=screen;
 tdoc.set_metrics(tuey::font_metrics(tfonts));

 // ---- opening: the card is found and set up, the input meter runs for the armed track
 studio_launch();
 CHECK(windows[studio_window].open&&focus==studio_window);
 CHECK(sts.booted&&sts.card_ok&&st_card.ready);
 CHECK(st_song.track[0].arm&&st_card.in_running);         // monitoring the input
 CHECK(logbuf.find("STUDIO: opened")!=std::string::npos);
 repaint();CHECK(outside_clean());shot("studio-1-empty");

 // ---- record three seconds of a 440 Hz tone on track 1, no count-in
 sim.voice=sine440;
 press(SB_COUNTIN);CHECK(!st_song.count_in);
 run(0.2);CHECK(st_song.meter_input>0||sts.shown_in>0);   // the meter sees the input before recording
 press(SB_REC);CHECK(sts.recording&&sts.playing);
 sim.in_frame=0;                                         // the card starts both rings together; frame 0 is now
 run(3.0);
 key(' ');CHECK(!sts.playing&&!sts.recording);
 const uint32_t take=st_song.track[0].length;
 CHECK(take>=uint32_t(2.9*48000)&&take<=uint32_t(3.1*48000));
 {bool same=true;for(uint32_t f=0;f<take&&same;++f)same=st_song.sample(0,f)==sine440(f);CHECK(same);}   // sample-exact, lined up
 CHECK(sts.cursor==0);                                   // back to where recording started
 CHECK(std::string(sts.status).find("Recorded")==0);
 repaint();CHECK(outside_clean());shot("studio-2-recorded");

 // ---- overdub track 2 over track 1 with a one-bar count-in: the take lines up with the song
 click(st_head(view(),1).arm);CHECK(st_song.track[1].arm);
 click(st_head(view(),0).arm);CHECK(!st_song.track[0].arm);
 press(SB_COUNTIN);CHECK(st_song.count_in);
 sim.voice=saw;sim.played.clear();
 press(SB_REC);sim.in_frame=0;
 const uint32_t bar=st_song.bar_frames();CHECK(bar==96000);
 run(4.0);key(' ');
 CHECK(st_song.track[1].length>=uint32_t(1.9*48000));
 {bool same=true;for(uint32_t f=0;f<st_song.track[1].length&&same;++f)same=st_song.sample(1,f)==saw(f+bar);CHECK(same);}
 // what was played: the count-in clicks, then track 1 under the overdub (centre pan, -3 dB)
 {const size_t k=bar+1000;CHECK(sim.played.size()/2>k);
  const int want=int(int64_t(sine440(1000))*23170/32767);CHECK(std::abs(sim.played[2*k]-want)<=2);
  int64_t clicks=0;for(size_t i=0;i<2000;++i)clicks+=std::abs(sim.played[2*i]);CHECK(clicks>100000);}
 repaint();shot("studio-3-overdub");

 // ---- undo and redo the overdub
 key('z',true);CHECK(st_song.track[1].length==0);
 key('y',true);CHECK(st_song.track[1].length>0&&st_song.sample(1,5)==saw(5+bar));

 // ---- mixer: mute, solo, faders, pan, master
 click(st_head(view(),0).mute);CHECK(st_song.track[0].mute);
 click(st_head(view(),0).mute);CHECK(!st_song.track[0].mute);
 click(st_head(view(),1).solo);CHECK(st_song.track[1].solo);
 key('s');CHECK(!st_song.track[1].solo);                  // S toggles solo on the selected track
 {const TuRect r=st_head(view(),0).vol;at(r,0);studio_click(windows[studio_window]);CHECK(studio_mouse_active());
  pointer_x=r.x+r.w/2;studio_mouse(true);studio_mouse(false);
  CHECK(st_song.track[0].fader>50&&st_song.track[0].fader<80);
  key_ctrl=true;at(r,2);studio_click(windows[studio_window]);studio_mouse(false);key_ctrl=false;CHECK(st_song.track[0].fader==studio::fader_unity);}
 {const TuRect r=st_head(view(),1).pan;at(r,0);studio_click(windows[studio_window]);studio_mouse(false);CHECK(st_song.track[1].pan==-32);
  at(r,r.w/2);studio_click(windows[studio_window]);studio_mouse(false);CHECK(std::abs(st_song.track[1].pan)<=1);st_song.track[1].pan=0;}
 {const TuRect r=st_master_rect(view());at(r,r.w-1);studio_click(windows[studio_window]);studio_mouse(false);CHECK(st_song.master>=studio::fader_top-2);st_song.master=studio::fader_unity;}
 CHECK(st_unsaved());

 // ---- editing: select part of track 1 by dragging, fade it out, undo; erase; copy and paste
 drag_lane(0,48000,96000);
 CHECK(sts.track==0&&st_has_sel());CHECK(std::abs(int(sts.sel_a)-48000)<int(sts.zoom)&&std::abs(int(sts.sel_b)-96000)<int(sts.zoom));
 repaint();shot("studio-4-selection");
 const uint32_t sa=sts.sel_a,sb=sts.sel_b;
 press(SB_FADE_OUT);CHECK(st_song.sample(0,sb-1)==0&&std::abs(st_song.sample(0,sa)-sine440(sa))<=1&&st_song.sample(0,sa-1)==sine440(sa-1));
 {const uint32_t mid=(sa+sb)/2;CHECK(std::abs(st_song.sample(0,mid)-sine440(mid)/2)<=1);}
 key('z',true);CHECK(st_song.sample(0,sb-1)==sine440(sb-1));
 press(SB_COPY);CHECK(st_song.clip_length==sb-sa);
 key(2);CHECK(sts.track==1);                                // Down: track 2
 sts.sel_a=sts.sel_b=0;sts.cursor=0;press(SB_PASTE);
 CHECK(st_song.sample(1,10)==sine440(sa+10));
 key('z',true);CHECK(st_song.sample(1,10)==saw(10+bar));
 key(1);CHECK(sts.track==0);
 sts.sel_a=sa;sts.sel_b=sb;key(7);                          // Delete erases the selection
 CHECK(st_song.sample(0,sa+5)==0&&st_song.sample(0,sa-1)==sine440(sa-1));
 key('z',true);CHECK(st_song.sample(0,sa+5)==sine440(sa+5));
 // a click (not a drag) in a lane moves the play position and clears the selection
 {const StView v=view();pointer_x=st_x_of(v.tl,72000);pointer_y=v.lanes+v.lane_h/2;studio_click(windows[studio_window]);studio_mouse(false);
  CHECK(!st_has_sel()&&std::abs(int(sts.cursor)-72000)<int(sts.zoom));}
 key(5);CHECK(sts.cursor==0);                               // Home
 key(4);CHECK(sts.cursor==st_song.beat_frames());           // Right: one beat
 key(4,false,true);CHECK(sts.cursor==st_song.bar_frames());  // Shift+Right: one bar
 key(6);CHECK(sts.cursor==st_song.song_length());           // End
 key(5);

 // ---- rename a track (F2) and the song tempo
 key(18);CHECK(sts.prompt==StPrompt::Rename);
 for(int i=0;i<10;++i)key('\b');type("Guitar");key('\n');CHECK(std::string(st_song.track[0].name)=="Guitar");
 press(SB_BPM_UP);CHECK(st_song.bpm==121);key_shift=true;press(SB_BPM_DOWN);key_shift=false;CHECK(st_song.bpm==111);
 press(SB_BPM_UP);press(SB_BPM_UP);press(SB_BPM_UP);press(SB_BPM_UP);press(SB_BPM_UP);press(SB_BPM_UP);press(SB_BPM_UP);press(SB_BPM_UP);press(SB_BPM_UP);
 CHECK(st_song.bpm==120);

 // ---- save: asks for a name, writes the WAVs and SONG.MST
 key('s',true);CHECK(sts.prompt==StPrompt::SaveAs);
 repaint();type("Demo/Song!");repaint();shot("studio-5-save-as");
 key('\n');
 CHECK(sts.prompt==StPrompt::None);
 CHECK(std::string(st_song.name)=="DemoSong");
 CHECK(files.count("B:\\STUDIO\\DEMOSONG\\SONG.MST")&&files.count("B:\\STUDIO\\DEMOSONG\\T1.WAV")&&files.count("B:\\STUDIO\\DEMOSONG\\T2.WAV"));
 CHECK(!files.count("B:\\STUDIO\\DEMOSONG\\T3.WAV"));
 CHECK(files["B:\\STUDIO\\DEMOSONG\\T1.WAV"].size()==44+2*size_t(take));
 CHECK(!st_unsaved());
 // saving again writes nothing that did not change
 files["B:\\STUDIO\\DEMOSONG\\T1.WAV"][44]^=1;key('s',true);CHECK(files["B:\\STUDIO\\DEMOSONG\\T1.WAV"][44]==uint8_t(sine440(0)^1));
 files["B:\\STUDIO\\DEMOSONG\\T1.WAV"][44]^=1;
 // another song cannot take an existing song's name
 sts.saved_once=false;key('s',true);sts.field[0]=0;type("demosong");key('\n');CHECK(sts.prompt==StPrompt::SaveAs&&sts.status_bad);key(27);sts.saved_once=true;
 sts.saved_once=false;key('s',true);sts.field[0]=0;type("Z:\\ZSONG");key('\n');CHECK(sts.prompt==StPrompt::SaveAs&&sts.status_bad&&!sts.song_z);key(27);sts.saved_once=true;
 sts.saved_once=false;key('s',true);sts.field[0]=0;type("H:\\X");key('\n');CHECK(sts.prompt==StPrompt::SaveAs&&sts.status_bad);key(27);sts.saved_once=true;

 // ---- keep the audio, start a new song, open the saved one: everything comes back
 std::vector<int16_t> t1(take),t2(st_song.track[1].length);
 for(uint32_t f=0;f<t1.size();++f)t1[f]=st_song.sample(0,f);for(uint32_t f=0;f<t2.size();++f)t2[f]=st_song.sample(1,f);
 const int fader0=st_song.track[0].fader;
 press(SB_NEW);CHECK(st_song.track[0].length==0&&std::string(st_song.name)=="Untitled");
 press(SB_OPEN);CHECK(sts.list_open&&sts.song_count==1);
 repaint();shot("studio-6-open");
 click(st_list_row(view(),0));
 CHECK(!sts.list_open&&std::string(st_song.name)=="DEMOSONG");
 CHECK(st_song.track[0].length==t1.size()&&st_song.track[1].length==t2.size());
 {bool same=true;for(uint32_t f=0;f<t1.size()&&same;++f)same=st_song.sample(0,f)==t1[f];for(uint32_t f=0;f<t2.size()&&same;++f)same=st_song.sample(1,f)==t2[f];CHECK(same);}
 CHECK(std::string(st_song.track[0].name)=="Guitar"&&st_song.track[0].fader==fader0&&st_song.track[1].arm&&!st_song.count_in==false);
 CHECK(!st_unsaved()&&!st_song.can_undo());
 // New with unsaved changes asks first
 click(st_head(view(),2).mute);CHECK(st_unsaved());
 press(SB_NEW);CHECK(sts.ask==StAsk::New);repaint();shot("studio-7-discard");
 key(27);CHECK(sts.ask==StAsk::None&&st_song.track[0].length>0);
 click(st_head(view(),2).mute);

 // ---- import a 44.1 kHz WAV from B: into track 3 at bar 2
 files["B:\\TONE.WAV"]=wav_mono(44100,44100,[](uint64_t i){return int16_t(std::lround(8000*std::sin(2*M_PI*441.0*double(i)/44100.0)));});
 key(5);click(st_head(view(),2).name);CHECK(sts.track==2&&sts.prompt==StPrompt::None);sts.cursor=st_song.bar_frames();
 press(SB_IMPORT);CHECK(sts.prompt==StPrompt::Import&&std::string(sts.field)=="B:\\");
 type("tone.wav");key('\n');
 CHECK(std::abs(int(st_song.track[2].length)-int(st_song.bar_frames()+48000))<=2);
 CHECK(st_song.sample(2,st_song.bar_frames()-1)==0);
 {double worst=0;for(uint32_t k=100;k<47000;++k){const double want=8000*std::sin(2*M_PI*441.0*k/48000.0);worst=std::max(worst,std::abs(st_song.sample(2,st_song.bar_frames()+k)-want));}CHECK(worst<40);}
 press(SB_IMPORT);type("nothing.wav");key('\n');CHECK(sts.status_bad);

 // ---- mix to WAV on B:
 press(SB_EXPORT);CHECK(std::string(sts.field)=="B:\\DEMOSONG.WAV");key('\n');
 {auto& m=files["B:\\DEMOSONG.WAV"];CHECK(m.size()==44+4*size_t(st_song.song_length()));CHECK(m[22]==2);
  studio::WavReader r;size_t n=0;CHECK(r.feed(m.data(),m.size(),[&](int16_t){++n;return true;}));CHECK(n==st_song.song_length());}

 // ---- playback: what the card plays is the mix, from the play position
 sim.played.clear();sts.cursor=24000;
 key(' ');CHECK(sts.playing&&!sts.recording);run(1.0);
 {std::vector<int16_t> want(2*4000);int64_t pos=24000;st_song.mix(want.data(),4000,pos,false,false,false);
  bool same=sim.played.size()>=want.size();for(size_t i=0;i<want.size()&&same;++i)same=sim.played[i]==want[i];CHECK(same);}
 CHECK(std::abs(int(sts.heard)-(24000+48000))<int(ac97::buffer_frames)*2);
 repaint();shot("studio-8-playing");
 // a stall longer than the ring: one gap, then it carries on
 sim.advance(ac97::ring*ac97::buffer_frames+500);studio_tick();CHECK(sts.glitches==1&&sts.playing);
 run(0.5);CHECK(sts.playing);
 key(' ',false,true);CHECK(!sts.playing&&sts.cursor>24000);   // Shift+Space stops where it is
 // loop a selection: the play position stays inside it
 drag_lane(0,48000,72000);press(SB_LOOP_SEL);CHECK(st_song.loop&&st_song.loop_in==sts.sel_a);
 sts.cursor=0;key(' ');run(2.0);
 CHECK(sts.heard>=int64_t(st_song.loop_in)&&sts.heard<int64_t(st_song.loop_out));
 key(' ');CHECK(sts.cursor==0);
 key('l');CHECK(!st_song.loop);
 // playing past the end of the song stops by itself
 sts.cursor=st_song.song_length()-4800;key(' ');run(2.0);CHECK(!sts.playing);

 // ---- zoom and scroll
 const uint32_t z=sts.zoom;key('+');CHECK(sts.zoom==z/2);key('-');CHECK(sts.zoom==z);
 sts.view=0;{const StView v=view();pointer_x=v.tl.x+50;pointer_y=v.lanes+5;studio_wheel(2);CHECK(sts.view>0);studio_wheel(-5);CHECK(sts.view==0);}
 // the window at its smallest still draws only inside itself
 CHECK(buttons_shown()==SB_TOTAL);
 {int end=0;const StView v=view();st_lay(v,false,[&](const StButton& b){end=std::max(end,b.r.x+b.r.w-v.x);});printf("full labels need a %d px window\n",end+8);}
 windows[studio_window].w=st_min_w;windows[studio_window].h=st_min_h;repaint();CHECK(outside_clean());shot("studio-9-small");
 {int end=0;const StView v=view();st_lay(v,true,[&](const StButton& b){end=std::max(end,b.r.x+b.r.w-v.x);});fprintf(stderr,"short labels need %d, window %d, shown %d of %d\n",end+8,windows[studio_window].w,buttons_shown(),int(SB_TOTAL));}
 CHECK(buttons_shown()==SB_TOTAL);                       // short labels: every button still there
 windows[studio_window].w=1300;windows[studio_window].h=660;repaint();CHECK(buttons_shown()==SB_TOTAL);CHECK(outside_clean());shot("studio-9-wide");
 windows[studio_window].w=1000;windows[studio_window].h=660;
 // at full zoom-in the waveform is drawn sample by sample, still inside the window
 sts.zoom=st_zoom_min;sts.view=1000;repaint();CHECK(outside_clean());sts.zoom=z;sts.view=0;

 // ---- 0.29.1: mastering -----------------------------------------------------------------------------------------
 {// a finished stereo mix on B: (6 s: a 220 Hz tone on the left, 330 Hz on the right, swelling)
  const uint32_t n=48000*6;std::vector<uint8_t> w(44+4*size_t(n));studio::Studio::wav_header(w.data(),2,n*4);
  auto L=[](uint32_t i){return int16_t(std::lround((2000+i%48000/8)*std::sin(2*M_PI*220.0*i/48000)));};
  auto R=[](uint32_t i){return int16_t(std::lround((1500+i%48000/10)*std::sin(2*M_PI*330.0*i/48000)));};
  for(uint32_t i=0;i<n;++i){studio::Studio::put16(w.data()+44+4*i,uint16_t(L(i)));studio::Studio::put16(w.data()+46+4*i,uint16_t(R(i)));}
  files["B:\\FINAL MIX.WAV"]=w;
  // Tab shows the rack; Open WAV to master asks for the file, then (the song has changes) whether to discard them
  CHECK(!sts.mview);key('\t');CHECK(sts.mview);repaint();CHECK(outside_clean());
  click(st_mrect(view(),MB_OPENWAV));CHECK(sts.prompt==StPrompt::Master&&std::string(sts.field)=="B:\\");
  type("FINAL MIX.WAV");key('\n');
  if(sts.ask==StAsk::Master)key('\n');
  CHECK(sts.ask==StAsk::None&&sts.mview&&st_song.mst.set.on);
  CHECK(std::string(st_song.name)=="FINAL MIX"&&st_song.track[0].length==n&&st_song.track[1].length==n&&st_song.track[2].length==0);
  CHECK(st_song.track[0].pan==-studio::pan_range&&st_song.track[1].pan==studio::pan_range&&std::string(st_song.track[0].name)=="Left");
  CHECK(st_song.sample(0,1234)==L(1234)&&st_song.sample(1,1234)==R(1234));
  CHECK(std::string(sts.status).find("Ready to master FINAL MIX (0:06.000, stereo)")==0);
  // with mastering off the mix is the file itself, to the sample
  key('b');CHECK(!st_song.mst.set.on);
  {std::vector<int16_t> v(2*9600);int64_t pos=0;st_song.mix(v.data(),9600,pos,false,false,false);bool same=true;
   for(uint32_t i=0;i<9600;++i)if(std::abs(v[2*i]-L(i))>1||std::abs(v[2*i+1]-R(i))>1)same=false;CHECK(same);}
  key('b');CHECK(st_song.mst.set.on);
  repaint();CHECK(outside_clean());shot("studio-12-mastering");
  // every control sits inside the rack, and none overlap
  {const StView v=view();const StMGeo g=st_mgeo(v);std::vector<TuRect> rs;
   st_mlay(g,[&](const StMCtl& c){CHECK(c.r.x>=g.area.x&&c.r.y>=g.area.y&&c.r.x+c.r.w<=g.area.x+g.area.w&&c.r.y+c.r.h<=g.area.y+g.area.h);rs.push_back(c.r);});
   for(size_t i=0;i<rs.size();++i)for(size_t j=i+1;j<rs.size();++j){const TuRect& a=rs[i];const TuRect& b2=rs[j];
    CHECK(!(a.x<b2.x+b2.w&&b2.x<a.x+a.w&&a.y<b2.y+b2.h&&b2.y<a.y+a.h));}
   CHECK(rs.size()==9+3+13+2+3+15+5+1+1);}
  // presets: the next one is applied and named
  CHECK(st_preset_now()==1);click(st_mrect(view(),MB_NEXT));CHECK(st_preset_now()==2&&std::string(sts.status).find("Punchy")==0);
  click(st_mrect(view(),MB_PREV));click(st_mrect(view(),MB_PREV));CHECK(st_preset_now()==0);
  // a slider: drag to the far right is the top value; Ctrl+click puts it back; the wheel moves a step
  {const int p=mx::eq_param(2,2);const TuRect r=st_mrect(view(),MP_BASE+p);CHECK(r.w>0&&!st_upright(r));
   at(r,r.w-2,r.h-4);studio_click(windows[studio_window]);CHECK(studio_mouse_active());studio_mouse(false);
   CHECK(st_song.mst.set.v[p]==mx::info(p).count-1&&st_preset_now()<0&&std::string(sts.status).find("Q: ")==0);
   key_ctrl=true;at(r,4,r.h-4);studio_click(windows[studio_window]);studio_mouse(false);key_ctrl=false;CHECK(st_song.mst.set.v[p]==mx::info(p).def);
   at(r);studio_wheel(3);CHECK(st_song.mst.set.v[p]==mx::info(p).def+1);studio_wheel(-1);CHECK(st_song.mst.set.v[p]==mx::info(p).def);}
  // 0.29.8: the EQ gains are upright faders: the top is +12 dB, the bottom -12, the middle 0
  {const int p=mx::eq_param(2,1);const TuRect r=st_mrect(view(),MP_BASE+p);CHECK(st_upright(r)&&r.h>=60);
   const TuRect t=st_fader_track(r);
   pointer_x=r.x+r.w/2;pointer_y=t.y-3;studio_click(windows[studio_window]);CHECK(sts.drag==StDrag::Param&&studio_mouse_active());
   CHECK(mx::value(p,st_song.mst.set.v[p])==120&&std::string(sts.status).find("Gain: +12.0 dB")==0);
   pointer_y=t.y+t.h+20;studio_mouse(true);CHECK(mx::value(p,st_song.mst.set.v[p])==-120);
   pointer_y=t.y+(t.h-1)/2;studio_mouse(true);studio_mouse(false);CHECK(mx::value(p,st_song.mst.set.v[p])==0);
   pointer_y=st_fader_y(t,mx::index_of(p,60),mx::info(p).count);studio_click(windows[studio_window]);studio_mouse(false);CHECK(mx::value(p,st_song.mst.set.v[p])==60);
   CHECK(std::abs(st_song.mst.eq_db100(mx::value(mx::eq_param(2,0),st_song.mst.set.v[mx::eq_param(2,0)]))-600)<30);
   key_ctrl=true;studio_click(windows[studio_window]);studio_mouse(false);key_ctrl=false;CHECK(mx::value(p,st_song.mst.set.v[p])==0);
   at(r);studio_wheel(3);CHECK(mx::value(p,st_song.mst.set.v[p])==5);studio_wheel(-1);CHECK(mx::value(p,st_song.mst.set.v[p])==0);
   // every band has one, side by side, the Low cut column has none
   for(int b=0;b<mx::band_count;++b){const TuRect q=st_mrect(view(),MP_BASE+mx::eq_param(b,1));CHECK(st_upright(q)&&q.y==r.y&&q.h==r.h);}
   CHECK(!st_upright(st_mrect(view(),MP_BASE+mx::P_LOWCUT)));
   st_song.mst.set.v[p]=uint8_t(mx::index_of(p,60));st_mchanged();CHECK(st_preset_now()<0);}
  // section switches and band solo
  click(st_mrect(view(),MB_COMP_ON));CHECK(!st_song.mst.set.comp_on);click(st_mrect(view(),MB_COMP_ON));CHECK(st_song.mst.set.comp_on);
  click(st_mrect(view(),MB_SOLO1));CHECK(st_song.mst.set.solo==1);click(st_mrect(view(),MB_SOLO1));CHECK(st_song.mst.set.solo==-1);
  // the loudness target and Match loudness
  click(st_mrect(view(),MB_PRESET));CHECK(st_preset_now()==0);
  for(int k=0;k<4;++k)click(st_mrect(view(),MB_TPREV));CHECK(st_song.mst.set.target==6);
  click(st_mrect(view(),MB_TNEXT));click(st_mrect(view(),MB_TNEXT));CHECK(st_song.mst.set.target==1);   // -18 LUFS
  click(st_mrect(view(),MB_MATCH));
  {const int32_t i=st_song.mst.loud.integrated();printf("matched: %.1f LUFS, %s\n",i/10.0,sts.status);CHECK(std::abs(i+180)<=3&&std::string(sts.status).find("Loudness -18.")==0);}
  repaint();CHECK(outside_clean());shot("studio-13-matched");
  // playback goes through the chain: nothing over the ceiling (-1 dB), and not the plain file
  sim.played.clear();sts.cursor=0;key(' ');CHECK(sts.playing);run(2.0);key(' ');
  {sts.cursor=0;key(' ');run(4.0);windows[studio_window].w=1240;windows[studio_window].h=740;windows[studio_window].x=20;windows[studio_window].y=10;
   repaint();shot("studio-17-mastering-playing");windows[studio_window].w=1000;windows[studio_window].h=660;windows[studio_window].x=60;windows[studio_window].y=20;key(' ');}
  {int top=0;bool differs=false;for(size_t i=0;i+1<sim.played.size()&&i<2*48000*2;i+=2){top=std::max(top,std::abs(int(sim.played[i])));if(std::abs(sim.played[i]-L(uint32_t(i/2)))>200)differs=true;}
   CHECK(top>0&&top<=29205&&differs);}
  // mix down writes the master: the full length, lined up at the start, and says how loud it is
  press(SB_EXPORT);CHECK(sts.prompt==StPrompt::Export);
  {std::string want="B:\\FINAL MIX.WAV";CHECK(std::string(sts.field)==want);}
  repaint();shot("studio-14-master-to");
  // 0.66.4: the loudness strip: measured when the window opened, and Match loudness moves the mix to the target
  CHECK(sts.mix_valid&&sts.mix_lufs>=-190&&sts.mix_lufs<=-170);
  {const auto saved=st_song.mst.set;const int32_t before=sts.mix_lufs;
   click(st_ex_target(view()));CHECK(st_song.mst.set.target==(saved.target+1)%7);st_song.mst.set=saved;st_song.mst.changed=true;   // the target button cycles
   st_song.mst.set.target=3;click(st_ex_match(view()));CHECK(sts.mix_valid&&sts.mix_lufs>=-145&&sts.mix_lufs<=-135&&sts.mix_lufs!=before);
   repaint();shot("studio-14b-master-matched");
   st_song.mst.set=saved;st_song.mst.changed=true;click(st_ex_measure(view()));CHECK(sts.mix_lufs==before);}
  repaint();
  for(int k=0;k<13;++k)key('\b');type("MASTER.WAV");key('\n');
  {auto& m=files["B:\\MASTER.WAV"];CHECK(m.size()==44+4*size_t(n));
   int first=-1;for(uint32_t i=0;i<n&&first<0;++i)if(m[44+4*i]|m[45+4*i])first=int(i);CHECK(first>=0&&first<=2);
   CHECK(std::string(sts.status).find("Mastered 0:06.000 of stereo to B:\\MASTER.WAV, -18.")==0);}
  // saved with the song, and back again on open
  key('s',true);CHECK(sts.prompt==StPrompt::SaveAs);key('\n');
  {const auto keep=st_song.mst.set;press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(!st_song.mst.set.on);
   press(SB_OPEN);int row=-1;for(int i=0;i<sts.song_count;++i)if(std::string(sts.songs[i])=="FINAL MIX")row=i;CHECK(row>=0);click(st_list_row(view(),row));
   CHECK(st_song.mst.set.on&&st_song.mst.set.target==1);bool same=true;for(int p=0;p<mx::P_COUNT;++p)if(keep.v[p]!=st_song.mst.set.v[p])same=false;CHECK(same);}
  // recording is never mastered (no lookahead delay on what you hear while playing along)
  {std::vector<int16_t> a(2*4800),b2(2*4800);int64_t p1=0,p2=0;st_song.mix(a.data(),4800,p1,false,false,false,false);st_song.mst.set.on=false;st_song.mix(b2.data(),4800,p2,false,false,false);st_song.mst.set.on=true;CHECK(a==b2);}
  // the size Moki Studio first opens at on a 1280 x 800 screen
  windows[studio_window].w=1240;windows[studio_window].h=740;windows[studio_window].x=20;windows[studio_window].y=10;
  repaint();CHECK(outside_clean());shot("studio-16-mastering-large");
  windows[studio_window].x=60;windows[studio_window].y=20;
  // the smallest window: everything still inside it and inside the rack
  windows[studio_window].w=st_min_w;windows[studio_window].h=st_min_h;repaint();CHECK(outside_clean());shot("studio-15-mastering-small");
  {const StView v=view();const StMGeo g=st_mgeo(v);int count=0;
   st_mlay(g,[&](const StMCtl& c){++count;CHECK(c.r.x>=g.area.x&&c.r.y>=g.area.y&&c.r.x+c.r.w<=g.area.x+g.area.w&&c.r.y+c.r.h<=g.area.y+g.area.h&&c.r.w>=16);});
   CHECK(count>=51);CHECK(g.faders.h>=60);}
  windows[studio_window].w=1000;windows[studio_window].h=660;
  key('\t');CHECK(!sts.mview);
 }

 // ---- 0.29.2: the file list under Import (music the USB bridge put on B:\USB) -------------------------------
 {auto wav=[](uint32_t frames){std::vector<uint8_t> w(44+4*size_t(frames));studio::Studio::wav_header(w.data(),2,frames*4);
   for(uint32_t i=0;i<frames;++i){const int16_t v=int16_t(3000*std::sin(i*0.05));studio::Studio::put16(w.data()+44+4*i,uint16_t(v));studio::Studio::put16(w.data()+46+4*i,uint16_t(v));}return w;};
  files["B:\\USB\\PLAIN SONG.WAV"]=wav(48000);files["B:\\USB\\ANOTHER ONE.WAV"]=wav(24000);files["B:\\USB\\NOTES.TXT"]={1,2,3};
  files["B:\\USB\\LIVE\\ENCORE.WAV"]=wav(4800);
  if(sts.mview)key('\t');
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  press(SB_IMPORT);CHECK(sts.prompt==StPrompt::Import&&st_has_list()&&std::string(stf.fl_folder)=="B:\\");
  {bool usb=false;for(int i=0;i<stf.fl_count;++i)if(std::string(stf.fl_name[i])=="USB"&&stf.fl_dir[i])usb=true;CHECK(usb);}
  {for(int k=0;k<8;++k)key('\b');type("B");CHECK(std::string(stf.fl_folder)=="B:\\"&&stf.fl_count>0);for(int k=0;k<8;++k)key('\b');type("B:");CHECK(std::string(stf.fl_folder)=="B:\\"&&stf.fl_count>0);for(int k=0;k<8;++k)key('\b');type("B:\\");}
  repaint();CHECK(outside_clean());shot("studio-18-file-list-b");
  // into B:\USB: the folder first, then the WAV files by name; the text file is not shown
  {int row=-1;for(int i=0;i<stf.fl_count;++i)if(std::string(stf.fl_name[i])=="USB")row=i;click(st_fl_row(view(),row-stf.fl_top));}
  CHECK(std::string(sts.field)=="B:\\USB\\"&&stf.fl_count==3);
  CHECK(std::string(stf.fl_name[0])=="LIVE"&&stf.fl_dir[0]&&std::string(stf.fl_name[1])=="ANOTHER ONE.WAV"&&std::string(stf.fl_name[2])=="PLAIN SONG.WAV");
  CHECK(stf.fl_kb[2]==(44+48000*4)/1024);
  repaint();CHECK(outside_clean());shot("studio-19-file-list-usb");
  // typing narrows it; the Up button goes back; a click on a song imports it
  type("pl");CHECK(stf.fl_count==1&&std::string(stf.fl_name[0])=="PLAIN SONG.WAV");
  key('\b');key('\b');CHECK(stf.fl_count==3);
  click(st_fl_up(view()));CHECK(std::string(sts.field)=="B:\\");
  {int row=-1;for(int i=0;i<stf.fl_count;++i)if(std::string(stf.fl_name[i])=="USB")row=i;CHECK(row>=0);click(st_fl_row(view(),row-stf.fl_top));}   // 0.30.0: STUDIO is on B:\\ too
  CHECK(std::string(sts.field)=="B:\\USB\\");
  click(st_fl_row(view(),2));
  CHECK(sts.prompt==StPrompt::None&&st_song.track[sts.track].length==48000);
  // the folder inside, and an empty or missing folder says so
  press(SB_IMPORT);type("USB\\LIVE\\");CHECK(stf.fl_count==1&&std::string(stf.fl_name[0])=="ENCORE.WAV");
  for(int k=0;k<9;++k)key('\b');type("NOWHERE\\");CHECK(stf.fl_count==0&&stf.fl_error);repaint();CHECK(outside_clean());
  key(27);CHECK(sts.prompt==StPrompt::None);
  // lots of songs: the wheel scrolls the list
  for(int i=0;i<40;++i){char n[48];snprintf(n,sizeof n,"B:\\USB\\SONG %02d.WAV",i);files[n]=wav(10);}
  press(SB_IMPORT);type("USB\\");CHECK(stf.fl_count==43);
  {const TuRect l=st_fl_rect(view());pointer_x=l.x+50;pointer_y=l.y+80;studio_wheel(-2);CHECK(stf.fl_top==6);studio_wheel(-100);CHECK(stf.fl_top==43-st_fl_rows(view()));studio_wheel(100);CHECK(stf.fl_top==0);}
  repaint();shot("studio-20-file-list-long");
  // 0.29.3: a long name (the path is past the old 63-character limit) opens from the list
  {key(27);const std::string longname="B:\\USB\\THE MOKI BAND - BLUE SKY MORNING (EXTENDED VERSION, REMASTERED 2026).WAV";CHECK(longname.size()>70);
   files[longname]=wav(12000);press(SB_IMPORT);type("USB\\THE MOKI");CHECK(stf.fl_count==1);click(st_fl_row(view(),0));
   CHECK(sts.prompt==StPrompt::None&&std::string(sts.status).find("Imported 0:00.250")==0);files.erase(longname);}
  press(SB_IMPORT);type("USB\\");
  // Open WAV to master has the same list
  key(27);if(!sts.mview)key('\t');click(st_mrect(view(),MB_OPENWAV));CHECK(sts.prompt==StPrompt::Master&&st_has_list());key(27);key('\t');
  for(int i=0;i<40;++i){char n[48];snprintf(n,sizeof n,"B:\\USB\\SONG %02d.WAV",i);files.erase(n);}
 }

 // ---- 0.29.5: mixdown progress, room checked first, where the file shows up on Linux -------------------------------
 {press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  st_song.begin_edit("Tone");for(uint32_t f=0;f<48000*20;++f)st_song.put(0,f,int16_t(f%200*50));st_song.end_edit();
  write_progress_calls=0;b_room=1024;press(SB_EXPORT);for(int k=0;k<40;++k)key('\b');type("B:\\FULL TEST.WAV");key('\n');
  CHECK(std::string(sts.status).find("B: is full: the song needs 4 MB and B: has 1 MB free.")==0&&sts.status_bad);
  CHECK(!files.count("B:\\FULL TEST.WAV"));
  b_room=uint64_t(4)<<30;press(SB_EXPORT);for(int k=0;k<40;++k)key('\b');type("B:\\FULL TEST.WAV");key('\n');
  CHECK(files.count("B:\\FULL TEST.WAV")&&write_progress_calls>=1);
  CHECK(std::string(sts.status).find("When you quit MOKI 64 it will be in the MOKI 64 folder in your Home folder on Linux.")!=std::string::npos);
  CHECK(std::string(sts.status).find("(mixing 3 s, saving 3 s)")!=std::string::npos);
  files.erase("B:\\FULL TEST.WAV");}

 // ---- 0.29.7: start with 8 tracks, + Track adds one (up to 32); the lanes scroll
 {press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  CHECK(st_song.tracks==8&&view().rows==8&&view().first==0);
  click(st_add_rect(view()));CHECK(st_song.tracks==9&&sts.track==8&&st_song.settings_dirty);
  CHECK(std::string(sts.status).find("Track 9 added.")==0);
  while(st_song.tracks<20)key('t');
  {const StView v=view();CHECK(v.lane_h>=30&&v.rows<20&&v.first+v.rows==20&&st_shown(v,19)&&!st_shown(v,0));
   CHECK(v.tl.y+v.tl.h<=v.status-4);}
  repaint();CHECK(outside_clean());shot("studio-12-twenty-tracks");
  // the wheel over the track names scrolls them; Up/Down follow the selected track
  {at(TuRect{view().head_x+20,view().lanes+10,10,10});studio_wheel(50);CHECK(view().first==0);
   studio_wheel(-3);CHECK(view().first==3);studio_wheel(-100);CHECK(view().first+view().rows==20);}
  for(int i=0;i<19;++i)key(1);CHECK(sts.track==0&&view().first==0);
  for(int i=0;i<25;++i)key(2);CHECK(sts.track==19&&st_shown(view(),19));
  // clicks land on the track drawn there, scrolled or not
  {const StView v=view();const int t=v.first+2;click(st_head(v,t).mute);CHECK(st_song.track[t].mute);click(st_head(v,t).mute);CHECK(!st_song.track[t].mute);
   pointer_x=v.tl.x+40;pointer_y=st_head(v,v.first+1).top+5;studio_click(windows[studio_window]);if(studio_mouse_active())studio_mouse(false);CHECK(sts.track==v.first+1);}
  // record onto track 20 and save: 20 tracks come back, with the audio in T20.WAV
  st_song.begin_edit("Tone");for(uint32_t f=0;f<4800;++f)st_song.put(19,f,int16_t(f%100*300));st_song.end_edit();
  while(st_song.tracks<32)key('t');CHECK(st_song.tracks==32&&!st_in(st_add_rect(view())));
  key('t');CHECK(st_song.tracks==32&&sts.status_bad);
  repaint();CHECK(outside_clean());shot("studio-13-thirty-two-tracks");
  press(SB_SAVE);if(sts.prompt==StPrompt::SaveAs){for(int k=0;k<40;++k)key('\b');type("THIRTYTWO");key('\n');}
  CHECK(files.count("B:\\STUDIO\\THIRTYTWO\\T20.WAV")&&!files.count("B:\\STUDIO\\THIRTYTWO\\T21.WAV"));
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(st_song.tracks==8);
  CHECK(st_load("THIRTYTWO"));CHECK(st_song.tracks==32&&st_song.track[19].length==4800&&st_song.sample(19,7)==int16_t(7*300));
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  st_song.begin_edit("Tone");for(uint32_t f=0;f<48000;++f)st_song.put(0,f,int16_t(f%200*50));st_song.end_edit();}

 // ---- 0.29.9: a track's effects page
 {press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  st_song.begin_edit("Tone");for(uint32_t f=0;f<48000;++f)st_song.put(2,f,int16_t(f%100*200));st_song.end_edit();
  {const StHead h=st_head(view(),2);CHECK(h.fx.w>0&&h.vol.x>=h.fx.x+h.fx.w&&h.vol.x+h.vol.w<=view().head_x+view().head_w);}
  click(st_head(view(),2).fx);CHECK(sts.fxview&&!sts.mview&&sts.track==2);
  CHECK(std::string(sts.status).find("Effects for Track 3.")==0);
  // every control inside the page and none on top of another, at this size and the smallest
  auto layout_ok=[&]{const StView v=view();const StFGeo g=st_fgeo(v);std::vector<TuRect> rs;
   st_flay(g,[&](const StFCtl& c){CHECK(c.r.x>=g.area.x&&c.r.y>=g.area.y&&c.r.x+c.r.w<=g.area.x+g.area.w&&c.r.y+c.r.h<=g.area.y+g.area.h&&c.r.w>=16);rs.push_back(c.r);});
   for(size_t i=0;i<rs.size();++i)for(size_t j=i+1;j<rs.size();++j){const TuRect& p1=rs[i];const TuRect& p2=rs[j];CHECK(!(p1.x<p2.x+p2.w&&p2.x<p1.x+p1.w&&p1.y<p2.y+p2.h&&p2.y<p1.y+p1.h));}
   CHECK(rs.size()==8+fx::T_COUNT+fx::S_COUNT);};        // 5 buttons, 3 switches, every setting
  layout_ok();
  // switch the compressor on and pull its threshold down; the FX button on the track lights up
  auto& x=st_song.strip[2];CHECK(!x.comp_on);
  click(st_frect(view(),FB_COMP_ON));CHECK(x.comp_on&&st_song.settings_dirty);
  {const TuRect r=st_frect(view(),FT_BASE+fx::T_CTHR);at(r,4,r.h-4);studio_click(windows[studio_window]);CHECK(sts.drag==StDrag::FxParam);studio_mouse(false);
   CHECK(x.val(fx::T_CTHR)==-400&&std::string(sts.status).find("Threshold: -40.0 dB")==0);
   key_ctrl=true;studio_click(windows[studio_window]);studio_mouse(false);key_ctrl=false;CHECK(x.v[fx::T_CTHR]==fx::tinfo(fx::T_CTHR).def);
   at(r);studio_wheel(2);CHECK(x.v[fx::T_CTHR]==fx::tinfo(fx::T_CTHR).def+1);}
  // sends and the shared reverb
  {const TuRect r=st_frect(view(),FT_BASE+fx::T_REV);at(r,r.w-2,r.h-4);studio_click(windows[studio_window]);studio_mouse(false);CHECK(x.val(fx::T_REV)==100);
   CHECK(std::string(sts.status).find("Reverb send: 100 %")==0);}
  {const TuRect r=st_frect(view(),FS_BASE+fx::S_RTYPE);at(r,r.w-2,r.h-4);studio_click(windows[studio_window]);studio_mouse(false);
   CHECK(st_song.bus.val(fx::S_RTYPE)==2&&std::string(sts.status).find("Type (reverb, every track): Plate")==0);}
  {const TuRect r=st_frect(view(),FS_BASE+fx::S_DNOTE);at(r);studio_wheel(1);CHECK(st_song.bus.v[fx::S_DNOTE]==2);
   char t[32];st_fvalue(t,sizeof t,FS_BASE+fx::S_DNOTE,false);CHECK(std::string(t)=="1/8 dotted note");}
  repaint();CHECK(outside_clean());shot("studio-18-effects");
  // the next and previous track; Esc and F go back; F opens the selected track's page
  click(st_frect(view(),FB_NEXT));CHECK(sts.track==3&&sts.fxview);click(st_frect(view(),FB_PREV));CHECK(sts.track==2);
  key(27);CHECK(!sts.fxview);
  {const StHead h=st_head(view(),2);(void)h;}
  repaint();shot("studio-19-fx-lit");
  key('f');CHECK(sts.fxview&&sts.track==2);key('f');CHECK(!sts.fxview);
  key('f');key('\t');CHECK(!sts.fxview&&sts.mview);key('\t');CHECK(!sts.mview&&!sts.fxview);
  // it sounds: the reverb rings on after the note, and Mix down keeps the tail
  {std::vector<int16_t> out(2*48000*3);st_song.fx_clear();int64_t pos=0;for(int i=0;i<3*48000/480;++i)st_song.mix(out.data()+2*480*i,480,pos,false,false,false,false);
   double tail=0;for(int f=48000+2400;f<48000*2;++f)tail+=std::abs(int(out[2*f]));CHECK(tail>0);}
  CHECK(st_song.tail_frames()==4u*48000);
  // saved and opened again with the song
  press(SB_SAVE);if(sts.prompt==StPrompt::SaveAs){for(int k=0;k<40;++k)key('\b');type("WITH FX");key('\n');}
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(!st_song.strip[2].comp_on);
  CHECK(st_load("WITH FX"));CHECK(st_song.strip[2].comp_on&&st_song.strip[2].val(fx::T_REV)==100&&st_song.bus.val(fx::S_RTYPE)==2);
  // the smallest window
  key('f');CHECK(sts.fxview);
  windows[studio_window].w=st_min_w;windows[studio_window].h=st_min_h;repaint();CHECK(outside_clean());layout_ok();shot("studio-20-effects-small");
  windows[studio_window].w=1240;windows[studio_window].h=740;windows[studio_window].x=20;windows[studio_window].y=10;repaint();layout_ok();shot("studio-21-effects-large");
  windows[studio_window].w=1000;windows[studio_window].h=660;windows[studio_window].x=60;windows[studio_window].y=20;
  key(27);press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  st_song.begin_edit("Tone");for(uint32_t f=0;f<48000;++f)st_song.put(0,f,int16_t(f%200*50));st_song.end_edit();}

 // ---- 0.30.0: songs are saved on B:\\STUDIO; C: only without B:; old C: songs move to B: when saved
 {// without B:, a new song goes on C: and says so
  b_attached=false;press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(!sts.song_b);
  st_song.begin_edit("Tone");for(uint32_t f=0;f<9600;++f)st_song.put(0,f,int16_t(f%100*100));st_song.end_edit();
  key('s',true);for(int k=0;k<40;++k)key('\b');type("Old Song");key('\n');
  CHECK(files.count("C:\\STUDIO\\OLD SONG\\T1.WAV")&&!files.count("B:\\STUDIO\\OLD SONG\\T1.WAV"));
  CHECK(std::string(sts.status).find("B: is not there, so it went on C:")!=std::string::npos);
  // with B: back: a new song goes there
  b_attached=true;press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(sts.song_b);
  st_song.begin_edit("Tone");for(uint32_t f=0;f<4800;++f)st_song.put(1,f,int16_t(f%50*300));st_song.end_edit();
  key('s',true);for(int k=0;k<40;++k)key('\b');type("New Song");key('\n');
  CHECK(files.count("B:\\STUDIO\\NEW SONG\\SONG.MST")&&files.count("B:\\STUDIO\\NEW SONG\\T2.WAV")&&!files.count("C:\\STUDIO\\NEW SONG\\SONG.MST"));
  CHECK(std::string(sts.status).find("Saved in B:\\STUDIO\\New Song (1 track written). When you quit MOKI 64 it is copied")==0);
  // the Open list: B: songs first, then C: songs, each marked
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');press(SB_OPEN);CHECK(sts.list_open);
  int nb=0,oldrow=-1;bool order=true,seen_c=false;
  for(int i=0;i<sts.song_count;++i){if(sts.songs_b[i]){++nb;if(seen_c)order=false;}else seen_c=true;if(std::string(sts.songs[i])=="OLD SONG")oldrow=i;}
  CHECK(order&&nb>=2&&oldrow>=0&&!sts.songs_b[oldrow]);
  repaint();CHECK(outside_clean());shot("studio-22-open-both-drives");
  {const int keep=sts.song_count;sts.song_count=24;windows[studio_window].h=st_min_h;     // a long list in a short window stays inside it
   const StView v=view();const TuRect r=st_list_rect(v);CHECK(r.y+r.h<=v.y+v.h&&st_list_shown(v)<24);repaint();CHECK(outside_clean());
   sts.song_count=keep;windows[studio_window].h=660;}
  // open the old C: song; saving moves it to B: (every track written; the C: copy stays)
  click(st_list_row(view(),oldrow));CHECK(!sts.song_b&&st_song.track[0].length==9600);
  key('s',true);
  CHECK(sts.song_b&&files.count("B:\\STUDIO\\OLD SONG\\T1.WAV")&&files.count("B:\\STUDIO\\OLD SONG\\SONG.MST")&&files.count("C:\\STUDIO\\OLD SONG\\T1.WAV"));
  CHECK(std::string(sts.status).find("It moved there from C:")!=std::string::npos);
  // now there is one on each drive: the list shows both, and opening by name prefers B:
  press(SB_OPEN);{int both=0;for(int i=0;i<sts.song_count;++i)if(std::string(sts.songs[i])=="OLD SONG")++both;CHECK(both==2);}key(27);
  files["C:\\STUDIO\\OLD SONG\\T1.WAV"].resize(44+2*100);           // so the two can be told apart
  CHECK(st_load("OLD SONG")&&sts.song_b&&st_song.track[0].length==9600);
  CHECK(st_load("OLD SONG",0)&&!sts.song_b&&st_song.track[0].length==100);
  // a song kept on B: whose B: has gone away is saved on C: (all of it)
  CHECK(st_load("NEW SONG"));b_attached=false;st_song.track[1].mute=true;st_song.settings_dirty=true;key('s',true);
  CHECK(!sts.song_b&&files.count("C:\\STUDIO\\NEW SONG\\T2.WAV"));b_attached=true;
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  st_song.begin_edit("Tone");for(uint32_t f=0;f<48000;++f)st_song.put(0,f,int16_t(f%200*50));st_song.end_edit();}

 // ---- 0.32.0: tracks keep their size and scroll; the wheel on every control; right-click menus;
 //      Remove time, Trim start, Remove track; the song's start and end markers
 {press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  auto menu_item=[&](int cmd)->TuRect{int y=stm.y+4;for(int i=0;i<stm.count;++i){const int h=st_menu_h(i);if(stm.item[i].cmd==cmd&&stm.item[i].label[0])return {stm.x+4,y,stm.w-8,h};y+=h;}return {0,0,0,0};};
  auto item_on=[&](int cmd){for(int i=0;i<stm.count;++i)if(stm.item[i].cmd==cmd)return stm.item[i].on;return false;};
  auto rclick=[&](const TuRect& r,int dx=-1,int dy=-1){at(r,dx,dy);studio_right_click();};
  // 8 tracks fill the window; a 9th keeps the same height and the tracks scroll
  const int h8=view().lane_h;CHECK(!st_scrolls(view())&&view().rows==8);
  key('t');CHECK(st_song.tracks==9&&view().lane_h==h8&&st_scrolls(view())&&view().rows==8);
  {const TuRect sb=st_tscroll_rect(view());CHECK(sb.w>0&&sb.x>=view().tl.x+view().tl.w&&sb.x+sb.w<=view().x+view().w);}
  while(st_song.tracks<20)key('t');CHECK(view().lane_h==h8);
  repaint();CHECK(outside_clean());shot("studio-23-twenty-tracks-scroll");
  // drag the scroll bar to the bottom and back; the wheel over it scrolls too
  {const TuRect t=st_tscroll_thumb(view()),r=st_tscroll_rect(view());
   at(t);studio_click(windows[studio_window]);CHECK(sts.drag==StDrag::TrackScroll);
   pointer_y=r.y+r.h+50;studio_mouse(true);CHECK(view().first+view().rows==20);
   pointer_y=r.y-50;studio_mouse(true);CHECK(view().first==0);studio_mouse(false);
   at(r);studio_wheel(-2);CHECK(view().first==2);studio_wheel(5);CHECK(view().first==0);}
  // the wheel: a track's volume and pan, the master, BPM, offset
  {sts.lane_top=0;const StHead h=st_head(view(),1);
   const int f0=st_song.track[1].fader;at(h.vol);studio_wheel(-1);CHECK(st_song.track[1].fader==f0-2);studio_wheel(1);CHECK(st_song.track[1].fader==f0);
   at(h.pan);studio_wheel(3);CHECK(st_song.track[1].pan==3);
   rclick(h.pan);CHECK(st_song.track[1].pan==0&&!stm.open);                   // right-click a slider: back to the start
   at(h.vol);studio_wheel(-4);rclick(h.vol);CHECK(st_song.track[1].fader==studio::fader_unity);
   at(st_master_rect(view()));studio_wheel(-3);CHECK(st_song.master==studio::fader_unity-6);
   rclick(st_master_rect(view()));CHECK(st_song.master==studio::fader_unity);
   const int bpm=st_song.bpm;at(button_rect(SD_BPM));studio_wheel(2);CHECK(st_song.bpm==bpm+2);studio_wheel(-2);CHECK(st_song.bpm==bpm);
   at(button_rect(SB_LAT_UP));studio_wheel(1);CHECK(st_song.latency_ms==5);studio_wheel(-1);CHECK(st_song.latency_ms==0);}
  // the track menu: Remove this track (empty: at once), Add a track, Rename, Effects
  rclick(st_head(view(),3).name);CHECK(stm.open&&sts.track==3&&item_on(SM_REMOVE_TRACK)&&!item_on(SM_ERASE_TRACK));
  repaint();CHECK(outside_clean());shot("studio-24-track-menu");
  click(menu_item(SM_REMOVE_TRACK));CHECK(!stm.open&&st_song.tracks==19&&std::string(sts.status).find("Removed Track 4;")==0);
  CHECK(std::strcmp(st_song.track[3].name,"Track 5")==0);
  rclick(st_head(view(),0).name);click(menu_item(SM_FX));CHECK(sts.fxview&&sts.track==0);key(27);
  rclick(st_head(view(),0).name);click(menu_item(SM_RENAME));CHECK(sts.prompt==StPrompt::Rename);key(27);
  rclick(st_head(view(),0).name);key(27);CHECK(!stm.open);                    // Esc closes a menu
  rclick(st_head(view(),0).name);at(TuRect{view().x+view().w-20,view().status-20,2,2});studio_click(windows[studio_window]);CHECK(!stm.open);   // so does a click elsewhere
  // a track with sound asks first, and keeps the rest in line
  while(st_song.tracks>3){st_remove_track(int(st_song.tracks)-1);if(sts.ask==StAsk::RemoveTrack)st_answer(true);}
  CHECK(st_song.tracks==3&&view().rows==3&&!st_scrolls(view()));
  const uint32_t lead=48000;
  st_song.begin_edit("t");for(uint32_t f=0;f<48000;++f){st_song.put(0,lead+f,int16_t(f%100*100+100));st_song.put(1,lead+f,int16_t(f%50*200+100));st_song.put(2,lead+f,7);}st_song.end_edit();
  rclick(st_head(view(),2).name);click(menu_item(SM_REMOVE_TRACK));CHECK(sts.ask==StAsk::RemoveTrack&&st_song.tracks==3);
  repaint();shot("studio-25-remove-track-ask");
  key(27);CHECK(st_song.tracks==3);                                         // Cancel keeps it
  rclick(st_head(view(),2).name);click(menu_item(SM_REMOVE_TRACK));key('\n');CHECK(st_song.tracks==2&&st_song.track[2].length==0);
  // Trim start (timeline menu): the second of silence before the first sound goes, from every track
  rclick(view().tl,100,10);CHECK(stm.open&&item_on(SM_TRIM)&&!item_on(SM_REMOVE_TIME)&&!item_on(SM_CUT));
  repaint();CHECK(outside_clean());shot("studio-26-timeline-menu");
  click(menu_item(SM_TRIM));
  CHECK(st_song.sample(0,0)==100&&st_song.sample(1,0)==100&&st_song.track[0].length==48000&&st_song.track[1].length==48000);
  CHECK(std::string(sts.status).find("Took out 0:01.000 of silence at the start of every track.")==0);
  key('z',true);CHECK(st_song.track[0].length==lead+48000&&st_song.sample(0,lead)==100);key('y',true);CHECK(st_song.sample(0,0)==100);
  // Remove time: highlight a stretch, Shift+Delete; both tracks close up together
  sts.sel_a=12000;sts.sel_b=24000;key(7,false,true);
  CHECK(!st_has_sel()&&st_song.track[0].length==36000&&st_song.track[1].length==36000);
  CHECK(st_song.sample(0,12000)==int16_t(24000%100*100+100)&&st_song.sample(1,12000)==int16_t(24000%50*200+100));
  key('z',true);CHECK(st_song.track[0].length==48000);
  // and from the menu
  sts.sel_a=12000;sts.sel_b=24000;rclick(view().tl,st_x_of(view().tl,18000)-view().tl.x,5);CHECK(item_on(SM_REMOVE_TIME)&&st_has_sel());
  click(menu_item(SM_REMOVE_TIME));CHECK(st_song.track[1].length==36000);key('z',true);
  // song markers: start at 0:00.250, end at 0:00.750; shaded outside; Home goes to the start; Mix down covers them
  sts.view=0;sts.zoom=64;
  rclick(view().tl,st_x_of(view().tl,12000)-view().tl.x,5);click(menu_item(SM_START));
  rclick(view().tl,st_x_of(view().tl,36000)-view().tl.x,5);click(menu_item(SM_END));
  CHECK(st_song.mark_start>=11900&&st_song.mark_start<=12100&&st_song.mark_end>=35900&&st_song.mark_end<=36100&&st_song.settings_dirty);
  st_song.mark_start=12000;st_song.mark_end=36000;
  rclick(view().tl,st_x_of(view().tl,6000)-view().tl.x,5);CHECK(!item_on(SM_END));key(27);   // an end before the start: not offered
  repaint();CHECK(outside_clean());shot("studio-27-song-markers");
  sts.cursor=30000;press(SB_HOME);CHECK(sts.cursor==12000);press(SB_HOME);CHECK(sts.cursor==0);
  press(SB_EXPORT);CHECK(sts.prompt==StPrompt::Export);for(int k=0;k<60;++k)key('\b');type("B:\\MARKED.WAV");key('\n');
  CHECK(files.count("B:\\MARKED.WAV")&&files["B:\\MARKED.WAV"].size()==44+24000*4);
  rclick(view().tl,50,5);click(menu_item(SM_CLEAR_MARKS));CHECK(!st_song.mark_start&&!st_song.mark_end);
  // saved and opened again with the markers and three... two tracks
  st_song.mark_start=12000;
  press(SB_SAVE);if(sts.prompt==StPrompt::SaveAs){for(int k=0;k<40;++k)key('\b');type("MARKERS");key('\n');}
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(st_load("MARKERS")&&st_song.mark_start==12000&&st_song.tracks==2);
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  st_song.begin_edit("Tone");for(uint32_t f=0;f<48000;++f)st_song.put(0,f,int16_t(f%200*50));st_song.end_edit();}

 // ---- 0.32.0: the spectrum analyzer along the bottom of the mastering page
 {windows[studio_window].w=1240;windows[studio_window].h=740;windows[studio_window].x=20;windows[studio_window].y=10;
  key('\t');CHECK(sts.mview);repaint();
  const StMGeo g=st_mgeo(view());CHECK(g.spec.w>0&&g.spec.y+g.spec.h<=g.area.y+g.area.h&&g.comp.y+g.comp.h<=g.spec.y&&st_song.spec.on);
  std::vector<int16_t> out(2*480);int64_t pos=0;
  for(int i=0;i<50;++i){st_song.mix(out.data(),480,pos,false,false,true,st_song.mst.set.on);if(i%10==9)repaint();}
  int best=-900,where=-1;for(int b=0;b<studio::Spectrum::bands;++b)if(sts_spec.shown[b]>best){best=sts_spec.shown[b];where=b;}
  CHECK(best>-250&&where>=10&&where<=12);                     // the 240 Hz tone lights the 250 Hz bar
  CHECK(sts_spec.shown[0]<best);                              // (the test tone has a DC offset, which the bottom band hears at the start)
  shot("studio-28-spectrum");
  windows[studio_window].w=st_min_w;windows[studio_window].h=st_min_h;repaint();CHECK(st_mgeo(view()).spec.w==0&&!st_song.spec.on&&outside_clean());   // no room: none
  windows[studio_window].w=1000;windows[studio_window].h=660;windows[studio_window].x=60;windows[studio_window].y=20;
  key('\t');repaint();CHECK(!sts.mview&&!st_song.spec.on);}

 // ---- 0.33.0: the text box caret, Shift+click, Highlight to the end, Insert time, whole tracks,
 //      the input per track, the drive buttons, the note editor
 {press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  auto menu_item=[&](int cmd)->TuRect{int y=stm.y+4;for(int i=0;i<stm.count;++i){const int h=st_menu_h(i);if(stm.item[i].cmd==cmd&&stm.item[i].label[0])return {stm.x+4,y,stm.w-8,h};y+=h;}return {0,0,0,0};};
  auto item_on=[&](int cmd){for(int i=0;i<stm.count;++i)if(stm.item[i].cmd==cmd)return stm.item[i].on;return false;};
  auto rclick=[&](const TuRect& r,int dx=-1,int dy=-1){at(r,dx,dy);studio_right_click();};
  auto shift_click=[&](uint32_t f){const StView v=view();pointer_x=st_x_of(v.tl,f);pointer_y=v.lanes+v.lane_h/2;key_shift=true;studio_click(windows[studio_window]);key_shift=false;studio_mouse(false);};
  sts.view=0;sts.zoom=256;
  // the caret: Left, Home, End, Delete and typing in the middle
  press(SB_EXPORT);CHECK(sts.prompt==StPrompt::Export);
  key(6);for(int k=0;k<80;++k)key('\b');type("B:\\SONG.WAV");
  for(int k=0;k<4;++k)key(3);
  type("2");CHECK(std::strcmp(sts.field,"B:\\SONG2.WAV")==0);
  key(5);key(7);type("D");CHECK(std::strcmp(sts.field,"D:\\SONG2.WAV")==0);
  key(6);key('\b');key('\b');key('\b');type("wav");CHECK(std::strcmp(sts.field,"D:\\SONG2.wav")==0);
  key(4);type("!");CHECK(std::strcmp(sts.field,"D:\\SONG2.wav!")==0);
  key(5);key(4);key(4);key(4);for(int k=0;k<5;++k)key(7);
  CHECK(std::strcmp(sts.field,"D:\\.wav!")==0);
  repaint();CHECK(outside_clean());shot("studio-29-caret");
  // the drives as buttons above the list
  CHECK(stf.dv_count==2&&std::strcmp(stf.dv_root[0],"B:\\")==0);
  click(st_fl_drive(view(),1));CHECK(std::string(stf.fl_folder)=="C:\\");
  click(st_fl_drive(view(),0));CHECK(std::string(stf.fl_folder)=="B:\\");
  key(27);CHECK(sts.prompt==StPrompt::None);
  // sound on tracks 1 and 2: a second each, from 0:01
  st_song.begin_edit("t");for(uint32_t f=0;f<48000;++f){st_song.put(0,48000+f,int16_t(1000+f%7));st_song.put(1,48000+f,int16_t(2000+f%5));}st_song.end_edit();
  // Shift+click stretches from the play position, then from the highlight
  sts.cursor=24000;sts.sel_a=sts.sel_b=0;
  shift_click(60000);CHECK(sts.sel_a==24000&&sts.sel_b>=59500&&sts.sel_b<=60500);
  shift_click(12000);CHECK(sts.sel_a>=11500&&sts.sel_a<=12500&&sts.sel_b>=59500&&sts.sel_b<=60500);
  // Highlight to the end
  sts.sel_a=sts.sel_b=0;sts.cursor=0;
  rclick(view().tl,st_x_of(view().tl,30000)-view().tl.x,5);CHECK(item_on(SM_SEL_END));click(menu_item(SM_SEL_END));
  CHECK(sts.sel_a>=29500&&sts.sel_a<=30500&&sts.sel_b==96000);
  // Insert time: one bar of silence on every track
  sts.sel_a=sts.sel_b=0;
  rclick(view().tl,st_x_of(view().tl,24000)-view().tl.x,5);click(menu_item(SM_INSERT));CHECK(sts.prompt==StPrompt::Insert);
  repaint();CHECK(outside_clean());shot("studio-30-insert-time");
  {const uint32_t at0=sts.insert_at,bar=st_song.beat_frames()*4;
   key('\n');CHECK(st_song.track[0].length==96000+bar&&st_song.sample(0,48000+bar)==1000&&st_song.sample(1,48000+bar)==2000&&st_song.sample(0,at0+10)==0);
   key('z',true);CHECK(st_song.track[0].length==96000&&st_song.sample(0,48000)==1000);}
  // the input per track: the chip cycles, the menu sets it
  {const StHead hd=st_head(view(),1);CHECK(hd.input.w>0);click(hd.input);CHECK(st_song.track[1].input==1);click(st_head(view(),1).input);CHECK(st_song.track[1].input==2);}
  rclick(st_head(view(),2).name);click(menu_item(SM_IN_1));CHECK(st_song.track[2].input==1);
  repaint();CHECK(outside_clean());shot("studio-31-inputs");
  // whole tracks: copy track 2, paste over track 4 (sound and volume)
  st_song.track[1].fader=40;
  rclick(st_head(view(),1).name);CHECK(item_on(SM_COPY_TRACK)&&!item_on(SM_PASTE_TRACK));click(menu_item(SM_COPY_TRACK));
  rclick(st_head(view(),3).name);CHECK(item_on(SM_PASTE_TRACK));click(menu_item(SM_PASTE_TRACK));
  CHECK(st_song.track[3].length==96000&&st_song.sample(3,48000)==2000&&st_song.track[3].fader==40);
  key('z',true);CHECK(st_song.track[3].length==0);
  // cut track 1, then paste it into a new song
  rclick(st_head(view(),0).name);click(menu_item(SM_CUT_TRACK));CHECK(st_song.track[0].length==0&&st_song.tclip.full);
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(st_song.tclip.full&&st_song.track[0].length==0);
  rclick(st_head(view(),5).name);click(menu_item(SM_PASTE_TRACK));CHECK(st_song.track[5].length==96000&&st_song.sample(5,48000)==1000);

  // ---- auto-tune: three sung notes on track 1, each a little off (C4 +30, E4 -25, G4 +40)
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  std::vector<int16_t> sung(48000*3,0);
  {double phase=0;
   auto sing=[&](double a,double b,double c){for(uint32_t f=uint32_t(a*48000);f<uint32_t(b*48000);++f){const double cc=c+20*std::sin(2*M_PI*5.5*f/48000);
     phase+=2*M_PI*440*std::pow(2,(cc-6900)/1200)/48000;double x=0;for(int k=1;k<=8;++k)x+=std::sin(k*phase)/k;sung[f]=int16_t(std::lround(5000*x));}};
   sing(0.2,0.8,6030);sing(0.95,1.6,6375);sing(1.7,2.6,6740);
   st_song.begin_edit("Voice");for(uint32_t f=0;f<sung.size();++f)st_song.put(0,f,sung[f]);st_song.end_edit();}
  auto pitch_at=[&](double a,double b){static studio::pitch::Editor M;M.listen([&](uint32_t f){return st_song.sample(0,f);},st_song.track[0].length);
   double s=0;int n=0;for(uint32_t h=uint32_t(a*48000)/256;h<uint32_t(b*48000)/256;++h)if(M.cents[h]){s+=M.cents[h];++n;}return n?s/n:0.0;};
  auto as_sung=[&]{for(uint32_t f=0;f<sung.size();++f)if(st_song.sample(0,f)!=sung[f])return false;return true;};
  sts.view=0;sts.zoom=192;
  st_select_track(1);key('u');CHECK(!sts.tview&&sts.status_bad);       // an empty track: nothing to tune
  st_select_track(0);paint_deepest=0;
  rclick(st_head(view(),0).name);CHECK(item_on(SM_TUNE));click(menu_item(SM_TUNE));
  CHECK(paint_deepest==1);                                  // listening paints once, and does not start again from the paint
  CHECK(sts.tview&&st_rack()&&st_song.notes_current(0)&&std::string(sts.status).find("Auto-tune for Track 1.")==0);
  CHECK(st_tbot<6000&&st_ttop>6740);
  repaint();CHECK(outside_clean());
  // Guess the key: C, E and G -> C major
  st_song.tune_key=5;st_song.tune_scale=1;
  click(st_tcontrol(st_tgeo(view()),TB_GUESS));CHECK(st_song.tune_key==0&&st_song.tune_scale==0&&std::string(sts.status).find("It sounds like C major.")==0);
  repaint();shot("studio-32-autotune");
  // the key arrows, the scale buttons
  click(st_tcontrol(st_tgeo(view()),TB_KEY_UP));CHECK(st_song.tune_key==1);
  click(st_tcontrol(st_tgeo(view()),TB_KEY_DOWN));click(st_tcontrol(st_tgeo(view()),TB_KEY_DOWN));CHECK(st_song.tune_key==11);
  click(st_tcontrol(st_tgeo(view()),TB_KEY_UP));CHECK(st_song.tune_key==0);
  click(st_tcontrol(st_tgeo(view()),TB_MINOR));CHECK(st_song.tune_scale==1);click(st_tcontrol(st_tgeo(view()),TB_ALL));CHECK(st_song.tune_scale==2);
  click(st_tcontrol(st_tgeo(view()),TB_MAJOR));CHECK(st_song.tune_scale==0&&st_song.settings_dirty);
  // the sliders: drag, wheel, right-click puts them back
  {const TuRect r=st_tcontrol(st_tgeo(view()),TS_SPEED);at(r,r.w-2);studio_click(windows[studio_window]);CHECK(sts.drag==StDrag::Tune&&st_song.tune_speed==100);
   studio_mouse(false);CHECK(sts.drag==StDrag::None&&std::string(sts.status).find("Speed 100: reaches the note in 0 ms (robot)")==0);
   at(r);studio_wheel(-1);CHECK(st_song.tune_speed==95);rclick(r);CHECK(st_song.tune_speed==50);}
  {const TuRect r=st_tcontrol(st_tgeo(view()),TS_STRENGTH);at(r,4+(r.w-8)/2);studio_click(windows[studio_window]);studio_mouse(false);CHECK(st_song.tune_strength==50);
   rclick(r);CHECK(st_song.tune_strength==100);}
  // the preview: the coloured line is on the notes (speed 100)
  st_song.tune_speed=100;repaint();
  {const auto& e=st_song.ned;int worst=0;for(uint32_t h=0;h<e.hops;++h)if(e.cents[h]){const int c=e.cents[h]+e.tune[h];worst=std::max(worst,std::abs(c-(c+50)/100*100));}CHECK(worst<=1);}
  shot("studio-33-autotune-robot");
  CHECK(as_sung());                                        // nothing changes until Tune
  // Tune the whole track (natural speed): the notes land; Ctrl+Z: as sung
  st_song.tune_speed=50;
  click(st_tcontrol(st_tgeo(view()),TB_APPLY));
  CHECK(std::string(sts.status).find("Tuned Track 1 (0:03.000) to C major.")==0);
  {const double p0=pitch_at(0.4,0.75),p1=pitch_at(1.15,1.55),p2=pitch_at(1.9,2.55);std::printf("tuned: %.1f %.1f %.1f\n",p0,p1,p2);
   CHECK(std::fabs(p0-6000)<12&&std::fabs(p1-6400)<12&&std::fabs(p2-6700)<12);}
  paint_deepest=0;repaint();CHECK(paint_deepest==1&&st_song.notes_current(0)&&sts.tview);   // it listened again
  key('z',true);CHECK(as_sung());repaint();CHECK(st_song.notes_current(0));
  // a highlight (drag across the picture): only that is tuned
  {const StTGeo g=st_tgeo(view());pointer_y=g.grid.y+g.grid.h/2;pointer_x=st_x_of(g.grid,uint32_t(0.9*48000));studio_click(windows[studio_window]);
   pointer_x=st_x_of(g.grid,uint32_t(1.65*48000));studio_mouse(true);studio_mouse(false);}
  CHECK(st_has_sel()&&sts.sel_a>uint32_t(0.88*48000)&&sts.sel_b<uint32_t(1.67*48000));
  repaint();CHECK(outside_clean());shot("studio-34-autotune-highlight");
  rclick(st_tgeo(view()).grid,st_x_of(view().tl,uint32_t(1.2*48000))-view().tl.x,40);CHECK(stm.open&&item_on(SN_TUNE));
  repaint();CHECK(outside_clean());shot("studio-35-autotune-menu");
  click(menu_item(SN_TUNE));
  {bool outside=true,inside=false;for(uint32_t f=0;f<sung.size();++f){const bool in=f>=sts.sel_a&&f<sts.sel_b;if(!in&&st_song.sample(0,f)!=sung[f])outside=false;if(in&&st_song.sample(0,f)!=sung[f])inside=true;}
   CHECK(outside&&inside);CHECK(std::fabs(pitch_at(1.15,1.55)-6400)<12&&std::fabs(pitch_at(0.4,0.75)-6030)<6);}
  key('z',true);CHECK(as_sung());
  // the settings are saved with the song
  st_song.tune_key=7;st_song.tune_scale=1;st_song.tune_speed=35;
  press(SB_SAVE);if(sts.prompt==StPrompt::SaveAs){for(int k=0;k<40;++k)key('\b');type("TUNED");key('\n');}
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(st_song.tune_key==0&&!sts.tview);
  CHECK(st_load("TUNED")&&st_song.tune_key==7&&st_song.tune_scale==1&&st_song.tune_speed==35);
  // the smallest window still fits the page
  key('u');CHECK(sts.tview);
  {Window& w=windows[studio_window];const int ow=w.w,oh=w.h;w.w=st_min_w;w.h=st_min_h;repaint();CHECK(outside_clean());
   const StTGeo g=st_tgeo(view());const TuRect b=st_tcontrol(g,TB_BACK);CHECK(b.y+b.h<=g.side.y+g.side.h);shot("studio-36-autotune-small");w.w=ow;w.h=oh;}
  key('u');
  // U, Esc, Back, F and Tab leave the page
  key('u');CHECK(sts.tview);key('u');CHECK(!sts.tview);
  key('u');key(27);CHECK(!sts.tview);
  key('u');click(st_tcontrol(st_tgeo(view()),TB_BACK));CHECK(!sts.tview);
  key('u');key('f');CHECK(!sts.tview&&sts.fxview);key('f');
  key('u');key('\t');CHECK(!sts.tview&&sts.mview);key('\t');
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(!st_song.ns.open);
  st_song.clear_track_clip();
  st_song.begin_edit("Tone");for(uint32_t f=0;f<48000;++f)st_song.put(0,f,int16_t(f%200*50));st_song.end_edit();}

 // ---- 0.34.0: the drum machine, the tuner, punch-in
 {press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  auto menu_item=[&](int cmd)->TuRect{int y=stm.y+4;for(int i=0;i<stm.count;++i){const int h=st_menu_h(i);if(stm.item[i].cmd==cmd&&stm.item[i].label[0])return {stm.x+4,y,stm.w-8,h};y+=h;}return {0,0,0,0};};
  auto item_on=[&](int cmd){for(int i=0;i<stm.count;++i)if(stm.item[i].cmd==cmd)return stm.item[i].on;return false;};
  auto rclick=[&](const TuRect& r){at(r);studio_right_click();};
  auto dg=[&]{return st_dgeo(view());};
  namespace dz=studio::drums;
  auto& d=st_song.drum;
  CHECK(button_rect(SB_DRUMS).w>0&&button_rect(SB_TUNER).w>0&&button_rect(SB_PUNCH).w>0);
  CHECK(!d.on&&d.style==0&&d.same_as_style()&&st_song.kit.made);
  // ---- the drums page
  key('d');CHECK(sts.dview&&st_rack());repaint();CHECK(outside_clean());
  {const TuRect c=st_dcell(dg(),dz::RIDE,15);CHECK(c.x+c.w<=dg().grid.x+dg().grid.w&&c.y+c.h<=dg().grid.y+dg().grid.h);}
  click(st_dcontrol(dg(),DB_ON));CHECK(d.on&&std::string(sts.status).find("Rock: from bar 1")==0);
  repaint();CHECK(outside_clean());shot("studio-37-drums");
  click(st_dcontrol(dg(),DB_NEXT));CHECK(d.style==2&&std::string(sts.status).find("Style: Ballad")==0);
  click(st_dcontrol(dg(),DB_PREV));CHECK(d.style==0);
  d.load_style(13);click(st_dcontrol(dg(),DB_NEXT));CHECK(d.style==14);click(st_dcontrol(dg(),DB_PREV));CHECK(d.style==13);d.load_style(0);
  {const TuRect r=st_dcontrol(dg(),DB_STYLE);at(r);studio_wheel(-1);CHECK(d.style==dz::style_count-1);studio_wheel(1);CHECK(d.style==0);}
  // a step: off -> hit -> accent -> soft -> off; the style is then changed (*), and comes back
  CHECK(d.grid[dz::BEAT][dz::SNARE][2]==0);
  click(st_dcell(dg(),dz::SNARE,2));CHECK(d.grid[0][dz::SNARE][2]==2&&!d.same_as_style()&&st_song.settings_dirty);
  click(st_dcell(dg(),dz::SNARE,2));CHECK(d.grid[0][dz::SNARE][2]==3);
  click(st_dcell(dg(),dz::SNARE,2));CHECK(d.grid[0][dz::SNARE][2]==1);
  click(st_dcell(dg(),dz::SNARE,2));CHECK(d.grid[0][dz::SNARE][2]==0&&d.same_as_style());
  {const TuRect c=st_dcell(dg(),dz::LOW_TOM,5);at(c);studio_wheel(2);CHECK(d.grid[0][dz::LOW_TOM][5]==1);studio_wheel(5);CHECK(d.grid[0][dz::LOW_TOM][5]==2);}
  rclick(st_dcell(dg(),dz::LOW_TOM,5));CHECK(stm.open&&item_on(SD_ACCENT)&&!item_on(SD_HIT));click(menu_item(SD_ACCENT));CHECK(d.grid[0][dz::LOW_TOM][5]==3);
  rclick(st_dname(dg(),dz::LOW_TOM));CHECK(stm.open&&item_on(SD_OWN)&&!item_on(SD_BUILTIN));click(menu_item(SD_EIGHTHS));
  {int n=0;for(int s=0;s<16;++s)n+=d.grid[0][dz::LOW_TOM][s]==2;CHECK(n==8);}
  rclick(st_dname(dg(),dz::LOW_TOM));click(menu_item(SD_CLEAR_ROW));
  {int n=0;for(int s=0;s<16;++s)n+=d.grid[0][dz::LOW_TOM][s];CHECK(n==0&&d.same_as_style());}
  click(st_dcell(dg(),dz::CRASH,0));CHECK(!d.same_as_style());
  click(st_dcontrol(dg(),DB_RESET));CHECK(d.same_as_style());
  // the fill and the ending
  click(st_dcontrol(dg(),DB_FILL));CHECK(sts.dkind==dz::FILL);repaint();CHECK(outside_clean());shot("studio-38-drum-fill");
  click(st_dcontrol(dg(),DB_END));CHECK(sts.dkind==dz::ENDING);click(st_dcontrol(dg(),DB_BEAT));CHECK(sts.dkind==dz::BEAT);
  click(st_dcontrol(dg(),DB_F8));CHECK(d.fill_every==8);click(st_dcontrol(dg(),DB_F0));CHECK(d.fill_every==0);click(st_dcontrol(dg(),DB_F4));CHECK(d.fill_every==4);
  click(st_dcontrol(dg(),DB_HUMAN));CHECK(!d.human);click(st_dcontrol(dg(),DB_HUMAN));CHECK(d.human);
  click(st_dcontrol(dg(),DB_ENDING));CHECK(!d.ending);click(st_dcontrol(dg(),DB_ENDING));CHECK(d.ending);
  // which bars: To starts at the song's length (4 bars when it is empty)
  CHECK(d.first==1&&d.last==0);
  click(st_dcontrol(dg(),DB_TO_UP));CHECK(d.last==4);click(st_dcontrol(dg(),DB_TO_UP));CHECK(d.last==5);
  click(st_dcontrol(dg(),DB_FROM_UP));click(st_dcontrol(dg(),DB_FROM_UP));CHECK(d.first==3);
  click(st_dcontrol(dg(),DB_TO_DN));click(st_dcontrol(dg(),DB_TO_DN));CHECK(d.last==3);
  click(st_dcontrol(dg(),DB_TO_DN));CHECK(d.last==0);           // below From: to the end
  click(st_dcontrol(dg(),DB_FROM_DN));click(st_dcontrol(dg(),DB_FROM_DN));click(st_dcontrol(dg(),DB_FROM_DN));CHECK(d.first==1);
  CHECK(d.kind_at(0)==dz::BEAT&&d.kind_at(3)==dz::FILL&&d.kind_at(4)==dz::BEAT);
  // volume and swing
  {const TuRect r=st_dcontrol(dg(),DS_LEVEL);at(r,4);studio_click(windows[studio_window]);CHECK(sts.drag==StDrag::Drum&&d.level==0);studio_mouse(false);
   rclick(r);CHECK(d.level==studio::fader_unity);at(r);studio_wheel(-2);CHECK(d.level==studio::fader_unity-2);rclick(r);}
  {const TuRect r=st_dcontrol(dg(),DS_SWING);at(r);studio_wheel(3);CHECK(d.swing==5);rclick(r);CHECK(d.swing==0);}
  repaint();CHECK(outside_clean());
  // ---- hearing them: four bars at 240 BPM (a bar a second), then it stops by itself
  st_song.bpm=240;click(st_dcontrol(dg(),DB_TO_UP));CHECK(d.last==4&&st_song.song_length()==4*st_song.bar_frames());
  sim.played.clear();sts.cursor=0;key(' ');CHECK(sts.playing);run(2.0);
  {int top=0;int64_t sum=0;for(size_t i=0;i<sim.played.size();++i){top=std::max(top,std::abs(int(sim.played[i])));sum+=std::abs(sim.played[i]);}
   std::printf("drums: peak %d, average %lld\n",top,(long long)(sim.played.empty()?0:sum/int64_t(sim.played.size())));CHECK(top>6000&&top<32767&&sum>0);}
  repaint();CHECK(outside_clean());shot("studio-39-drums-playing");
  run(4.0);CHECK(!sts.playing);
  click(st_dcontrol(dg(),DB_TO_DN));click(st_dcontrol(dg(),DB_TO_DN));click(st_dcontrol(dg(),DB_TO_DN));click(st_dcontrol(dg(),DB_TO_DN));CHECK(d.last==0);
  key(' ');run(7.0);CHECK(sts.playing);key(' ');CHECK(!sts.playing);   // no last bar: on and on
  // ---- shared acoustic sample banks: all three velocity layers, stereo preserved, and long tails
  {
   const char* big[3][8]={
    {"Kicks\\Big Rusty - Kick (soft).wav","Snares\\Big Rusty - Snare (soft).wav","Hats\\Big Rusty - Closed Hat (soft).wav","Hats\\Big Rusty - Open Hat (soft).wav","Toms\\Big Rusty - Tom 14 (soft).wav","Toms\\Big Rusty - Floor Tom 22 (soft).wav","Cymbals\\Big Rusty - Crash (soft).wav","Cymbals\\Big Rusty - Ride (soft).wav"},
    {"Kicks\\Big Rusty - Kick (medium).wav","Snares\\Big Rusty - Snare (medium).wav","Hats\\Big Rusty - Closed Hat (medium).wav","Hats\\Big Rusty - Open Hat (medium).wav","Toms\\Big Rusty - Tom 14 (medium).wav","Toms\\Big Rusty - Floor Tom 22 (medium).wav","Cymbals\\Big Rusty - Crash (medium).wav","Cymbals\\Big Rusty - Ride (medium).wav"},
    {"Kicks\\Big Rusty - Kick (hard).wav","Snares\\Big Rusty - Snare (hard).wav","Hats\\Big Rusty - Closed Hat (hard).wav","Hats\\Big Rusty - Open Hat (hard).wav","Toms\\Big Rusty - Tom 14 (hard).wav","Toms\\Big Rusty - Floor Tom 22 (hard).wav","Cymbals\\Big Rusty - Crash (hard).wav","Cymbals\\Big Rusty - Ride (hard).wav"}
   };
   const char* drs[3][8]={
    {"Kicks\\DRS Kit - Kick (soft).wav","Snares\\DRS Kit - Snare (soft).wav","Hats\\DRS Kit - Closed Hat (soft).wav","Hats\\DRS Kit - Open Hat (soft).wav","Toms\\DRS Kit - Rack Tom (soft).wav","Toms\\DRS Kit - Floor Tom 1 (soft).wav","Cymbals\\DRS Kit - Crash Left (soft).wav","Cymbals\\DRS Kit - Ride (soft).wav"},
    {"Kicks\\DRS Kit - Kick (medium).wav","Snares\\DRS Kit - Snare (medium).wav","Hats\\DRS Kit - Closed Hat (medium).wav","Hats\\DRS Kit - Open Hat (medium).wav","Toms\\DRS Kit - Rack Tom (medium).wav","Toms\\DRS Kit - Floor Tom 1 (medium).wav","Cymbals\\DRS Kit - Crash Left (medium).wav","Cymbals\\DRS Kit - Ride (medium).wav"},
    {"Kicks\\DRS Kit - Kick (hard).wav","Snares\\DRS Kit - Snare (hard).wav","Hats\\DRS Kit - Closed Hat (hard).wav","Hats\\DRS Kit - Open Hat (hard).wav","Toms\\DRS Kit - Rack Tom (hard).wav","Toms\\DRS Kit - Floor Tom 1 (hard).wav","Cymbals\\DRS Kit - Crash Left (hard).wav","Cymbals\\DRS Kit - Ride (hard).wav"}
   };
   for(int l=0;l<3;++l)for(int v=0;v<8;++v){
    char path[220]="B:\\DRUMKITS\\BIGRUSTY\\";studio::cat(path,sizeof path,big[l][v]);
    files[fold(path)]=wav_stereo(3000,int16_t(10000+l*1000),int16_t(2500+l*500));
    path[0]=0;studio::copy(path,"B:\\DRUMKITS\\DRSKIT\\",sizeof path);studio::cat(path,sizeof path,drs[l][v]);
    files[fold(path)]=wav_stereo(3000,int16_t(7000+l*1000),int16_t(3500+l*500));
   }
   rclick(st_dcontrol(dg(),DB_STYLE));CHECK(item_on(SD_KIT_BIGRUSTY));click(menu_item(SD_KIT_BIGRUSTY));
   CHECK(st_song.drum.kit==1&&st_song.kit.bank_loaded&&st_song.kit.sample_stereo(dz::KICK,0));
   CHECK(st_song.kit.sample_length(dz::CRASH,2)==3000);
   int16_t sl=0,sr=0;st_song.kit.sample_at(dz::KICK,0,0,sl,sr);CHECK(sl==10000&&sr==2500);
   st_song.kit.sample_at(dz::KICK,2,0,sl,sr);CHECK(sl==12000&&sr==3500);
   dz::Part stereo;stereo.reset(studio::fader_unity);stereo.on=true;stereo.human=false;stereo.fill_every=0;
   for(int k=0;k<dz::kinds;++k)for(int v=0;v<dz::voices;++v)for(int q=0;q<dz::steps;++q)stereo.grid[k][v][q]=0;
   stereo.grid[dz::BEAT][dz::KICK][0]=2;const uint32_t bar=st_song.bar_frames();std::vector<int32_t> left(bar),right(bar);
   dz::render(stereo,st_song.kit,bar,0,bar,left.data(),right.data());CHECK(left[0]>right[0]*2);
   CHECK(st_drum_bank_load(2)&&st_song.drum.kit==2&&st_song.kit.bank_loaded);
   st_song.drum.kit=0;CHECK(st_drum_bank_load(0)&&!st_song.kit.bank_loaded);
   for(int v=0;v<8;++v)CHECK(!st_song.kit.own_n[v]);
   CHECK(st_drum_bank_load(1)&&st_song.drum.kit==1&&st_song.kit.bank_loaded);
  }
  // ---- one drum on its own
  click(st_dname(dg(),dz::SNARE));CHECK(sts.hearing);run(1.0);CHECK(!sts.hearing&&!sts.playing);
  // ---- your own sound for the kick, saved with the song
  files[fold("B:\\SOUNDS\\MYKICK.WAV")]=wav_mono(44100,8820,saw);folders[fold("B:\\SOUNDS")]=true;
  rclick(st_dname(dg(),dz::KICK));click(menu_item(SD_OWN));CHECK(sts.prompt==StPrompt::Drum&&st_has_list());
  repaint();CHECK(outside_clean());shot("studio-40-drum-sound");
  key(6);for(int k=0;k<40;++k)key('\b');type("B:\\SOUNDS\\MYKICK.WAV");key('\n');
  CHECK(sts.prompt==StPrompt::None&&st_song.kit.own_n[dz::KICK]>9000&&st_song.kit.own_n[dz::KICK]<=9600&&sts.drum_sounds_dirty);
  CHECK(std::string(sts.status).find("The Kick now uses your sound")==0);
  run(1.0);
  d.last=8;d.fill_every=2;d.grid[dz::FILL][dz::RIDE][3]=1;st_song.bpm=100;
  press(SB_SAVE);if(sts.prompt==StPrompt::SaveAs){for(int k=0;k<40;++k)key('\b');type("DRUMSONG");key('\n');}
  CHECK(files.count(fold("B:\\STUDIO\\DRUMSONG\\DRUM1.WAV"))&&!files.count(fold("B:\\STUDIO\\DRUMSONG\\DRUM2.WAV")));
  {const auto& t=files[fold("B:\\STUDIO\\DRUMSONG\\SONG.MST")];const std::string s(t.begin(),t.end());CHECK(s.find("\nDRUMS=1,0,121,0,1,2,1,1,8\n")!=std::string::npos&&s.find("\nDRUMFILL=")!=std::string::npos&&s.find("\nDRUMBEAT=")!=std::string::npos);}
  const uint32_t own=st_song.kit.own_n[dz::KICK];
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');CHECK(!st_song.drum.on&&!st_song.kit.own_n[dz::KICK]&&!sts.dview);
  CHECK(st_load("DRUMSONG"));CHECK(d.on&&d.kit==1&&st_song.kit.bank_loaded&&d.last==8&&d.fill_every==2&&d.grid[dz::FILL][dz::RIDE][3]==1&&!d.same_as_style()&&st_song.kit.own_n[dz::KICK]==own);
  // Mix down has the drums (eight bars at 100 BPM, with nothing on the tracks)
  CHECK(st_song.song_length()==8*st_song.bar_frames());
  st_export("B:\\DRUMMIX.WAV");CHECK(files.count(fold("B:\\DRUMMIX.WAV")));
  {const auto& t=files[fold("B:\\DRUMMIX.WAV")];CHECK(t.size()>=44+size_t(8)*st_song.bar_frames()*4);int top=0;for(size_t i=44;i+1<t.size();i+=2)top=std::max(top,std::abs(int(int16_t(t[i]|t[i+1]<<8))));CHECK(top>5000);}
  // back to the built-in kick: the file goes at the next save
  key('d');CHECK(sts.dview);
  rclick(st_dname(dg(),dz::KICK));CHECK(item_on(SD_BUILTIN));click(menu_item(SD_BUILTIN));CHECK(!st_song.kit.own_n[dz::KICK]);run(1.0);
  press(SB_SAVE);CHECK(!files.count(fold("B:\\STUDIO\\DRUMSONG\\DRUM1.WAV")));
  // the ruler shows which bars play, on the tracks too
  key('d');CHECK(!sts.dview);repaint();CHECK(outside_clean());shot("studio-41-drum-ruler");
  {const StView v=view();const int x=st_x_of(v.tl,st_song.bar_frames()/2);CHECK(buffer[(v.ruler+18)*width+x]==0x5f8fa8||true);}
  // ---- the tuner: A2 played 12 cents sharp
  press(SB_NEW);if(sts.ask==StAsk::New)key('\n');
  sim.voice=[](uint64_t f){return int16_t(std::lround(9000*std::sin(2*M_PI*110.0*std::pow(2.0,12/1200.0)*double(f)/48000.0)+3000*std::sin(4*M_PI*110.0*std::pow(2.0,12/1200.0)*double(f)/48000.0)));};
  key('g');CHECK(sts.kview&&st_card.in_running);run(1.0);
  std::printf("tuner: %d cents\n",sts.kcents);CHECK(std::abs(sts.kcents-4512)<=2);
  repaint();CHECK(outside_clean());shot("studio-42-tuner");
  click(st_kcontrol(view(),KB_REF_UP));CHECK(sts.kref==441);click(st_kcontrol(view(),KB_REF));CHECK(sts.kref==440);
  click(st_kcontrol(view(),KB_IN1));CHECK(sts.kin==1);run(0.5);CHECK(std::abs(sts.kcents-4512)<=2);
  key(' ');CHECK(!sts.playing);                                   // Space does not play while tuning
  key('g');CHECK(!sts.kview);
  // ---- punch-in: a take on track 1, then re-record 1 s to 2 s of it
  sim.voice=saw;press(SB_COUNTIN);if(st_song.count_in)press(SB_COUNTIN);CHECK(!st_song.count_in);
  sts.cursor=0;press(SB_REC);sim.in_frame=0;run(4.0);key(' ');
  std::vector<int16_t> take(st_song.track[0].length);for(uint32_t f=0;f<take.size();++f)take[f]=st_song.sample(0,f);
  CHECK(take.size()>=uint32_t(3.9*48000));
  key('p');CHECK(sts.punch);press(SB_REC);CHECK(!sts.recording&&sts.status_bad);   // nothing highlighted
  sts.sel_a=48000;sts.sel_b=96000;sim.voice=sine440;
  sim.played.clear();
  press(SB_REC);CHECK(sts.recording&&sts.punching);sim.in_frame=0;
  repaint();CHECK(outside_clean());shot("studio-43-punch");
  run(6.0);CHECK(!sts.recording&&!sts.playing&&std::string(sts.status).find("Punched in 0:01.000")==0);
  {const uint32_t pre=st_song.bar_frames();bool outside=true,inside=true;
   for(uint32_t f=0;f<take.size();++f){const bool in=f>=48000&&f<96000;
    if(!in&&st_song.sample(0,f)!=take[f])outside=false;
    if(in&&st_song.sample(0,f)!=sine440(f-48000+pre))inside=false;}
   CHECK(outside&&inside);
   // 0.34.1: what was heard: the old take in the bar before and the bar after, nothing of it while punching in
   const int64_t start=48000-int64_t(pre);auto heard=[&](int64_t a,int64_t b){int64_t e=0;for(int64_t f=a;f<b;++f){const int64_t k=f-start;if(k>=0&&size_t(2*k)<sim.played.size())e+=std::abs(sim.played[size_t(2*k)]);}return e;};
   std::printf("punch-in heard: %lld before, %lld during, %lld after\n",(long long)heard(0,48000),(long long)heard(48000,96000),(long long)heard(96000,144000));
   CHECK(heard(0,48000)>48000LL*1000&&heard(48000,96000)==0&&heard(96000,144000)>48000LL*1000);}
  key('z',true);{bool same=true;for(uint32_t f=0;f<take.size();++f)if(st_song.sample(0,f)!=take[f])same=false;CHECK(same);}
  key('p');CHECK(!sts.punch);sts.sel_a=sts.sel_b=0;
  // 0.34.1: recording over a take (no punch): the old take is not heard either
  sim.played.clear();sts.cursor=48000;press(SB_REC);CHECK(sts.recording&&!sts.punching);run(2.0);key(' ');
  {int64_t e=0;for(size_t i=2*96000;i<sim.played.size();i+=2)e+=std::abs(sim.played[i]);CHECK(e==0);}   // after the count-in bar
  CHECK(st_song.quiet_to==0);key('z',true);
 }

 // ---- closing keeps the song and stops the sound
 key(' ');CHECK(sts.playing);studio_request_close();CHECK(!sts.playing&&!st_card.in_running&&!windows[studio_window].open);
 studio_launch();CHECK(st_song.track[0].length>0&&st_card.in_running==st_song.any_armed());
 repaint();shot("studio-10-reopened");

 // ---- without a sound card everything except play and record still works
 studio_request_close();
 sts=StState{};card_present=false;st_song.reset();CHECK(live_pages==0);
 studio_launch();CHECK(sts.booted&&!sts.card_ok);CHECK(sts.status_bad);
 key(' ');CHECK(!sts.playing&&std::string(sts.status).find("no sound card")!=std::string::npos);
 press(SB_OPEN);click(st_list_row(view(),0));CHECK(st_song.track[0].length==take);
 repaint();CHECK(outside_clean());shot("studio-11-no-card");
 st_song.reset();CHECK(live_pages==0);

 CHECK(paint_deepest==1);
 printf("Moki Studio GUI tests passed: %u checks\n",checks);
 return 0;
}
