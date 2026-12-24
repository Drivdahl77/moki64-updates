// Moki Studio for Windows (0.31.0): the host around the unchanged Moki Studio code.
//
// apps/studio/studio.inc is the same file MOKI 64 uses. It draws with MOKI 64's own helpers into
// a picture (here a block of memory that Windows shows in its window), talks to an AC'97 sound
// card (here HostCard, which behaves like one and is driven by Windows' sound), and reads and writes
// files through a few st_* functions (here ordinary files):
//
//   B:\...            your Documents\Moki Studio folder (songs in B:\STUDIO, mixes in B:\)
//   C:\..., D:\...    the real Windows drives (Import can open music from anywhere)
//
// This file has no Windows code in it, so the host test (tests/win_host_test.cpp) runs all of it on
// Linux. The Windows part - the window, the sound devices, the clock - is windows/win32_main.cpp,
// which provides the os_* functions declared below and calls host_* in return.
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <map>
#include <vector>
#include <deque>
#include <algorithm>
#include <filesystem>
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#include "joefs64.hpp"
#include "console_font.hpp"
#include "tuey.hpp"
#include "tuey_outline.hpp"
#include "tuey_font.hpp"
#include "../apps/studio/studio.hpp"

// ---- what the operating system gives the host --------------------------------------------------------
uint64_t os_ms();                                  // milliseconds since some moment
std::string os_documents();                        // the user's Documents folder
uint64_t os_free_memory();                         // bytes of memory free for audio
bool os_audio_present(char* name,unsigned cap);    // is there a sound device to play through?
unsigned os_audio_room();                          // how many blocks the output can take now
void os_audio_play(const int16_t* stereo,unsigned frames);   // one block (host_block frames)
void os_audio_input(bool on);                      // start or stop the recording device
unsigned os_audio_take(int16_t* stereo,unsigned frames);     // recorded frames ready (up to `frames`)
void os_title(const char* text);                   // the window's title
void os_log(const char* text);
std::vector<std::pair<char,std::string>> os_drives();          // 0.33.0: the computer's drives and their names
bool os_decode(const char* path,std::vector<uint8_t>& wav,std::string& why);   // 0.33.0: MP3 and the like -> WAV bytes

constexpr unsigned host_block=480;                 // 10 ms of sound per step

// ---- MOKI 64's desktop, as much as Moki Studio needs --------------------------------------------------
asm(
#ifdef _WIN32
 ".section .rdata,\"dr\"\n"
#else
 ".section .rodata\n"
#endif
 ".global tuey_fonts_blob\ntuey_fonts_blob:\n.incbin \"assets/fonts/tuey-fonts.bin\"\n"
 ".global tuey_icon_48\ntuey_icon_48:\n.incbin \"assets/branding/tuey-icon-48.rgba\"\n"
 ".global tuey_icon_16\ntuey_icon_16:\n.incbin \"assets/branding/tuey-icon-16.rgba\"\n"
#ifdef _WIN32
 ".text\n"
#else
 ".previous\n"
#endif
);
struct limine_framebuffer{void* address;uint64_t pitch,width,height;uint8_t red_mask_shift,green_mask_shift,blue_mask_shift;};
void log(const char* s){os_log(s);}
limine_framebuffer* fb=nullptr;
inline uint32_t color(uint32_t rgb){return rgb&0xffffff;}          // the picture is 0x00RRGGBB, as Windows wants it
void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint32_t rgb){
 for(unsigned yy=y;yy<y+h&&yy<fb->height;++yy){auto row=reinterpret_cast<uint32_t*>(reinterpret_cast<uintptr_t>(fb->address)+yy*fb->pitch);
  for(unsigned xx=x;xx<x+w&&xx<fb->width;++xx)row[xx]=rgb;}}
int pointer_x=0,pointer_y=0;bool key_ctrl=false,key_alt=false,key_shift=false;
jfs::Fs filesystem;                                 // MOKI 64's own C: is not here (never mounted)
uint64_t clock_now(){return os_ms()/1000;}
unsigned double_click_limit_ms=500;

namespace gui{
int width=1240,height=740;bool dirty=true,menu=false;int menu_item=0;
constexpr int panel=0;
std::vector<uint32_t> pixels;
uint32_t* buffer=nullptr;                 // tuey.inc draws text straight into this
limine_framebuffer canvas{};limine_framebuffer* screen=&canvas;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0,dialog_window=1,console_window=2,tuey_window=3,studio_window=4,window_count=5;
Window windows[window_count]={{0,0,10,10,0,0,0,0},{0,0,10,10,0,0,0,0},{0,0,10,10,0,0,0,0},{0,0,10,10,0,0,0,0},{0,0,1240,740,0,0,0,0}};
int focus=studio_window,drag=-1;
enum class FileDialog { None, Details, Rename,NewFolder, Copy, Delete };
FileDialog file_dialog=FileDialog::None;bool file_menu=false;
uint64_t click_time(){return os_ms()*1000;}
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
void focus_visible_window(){focus=studio_window;dirty=true;}
void focus_window(int id){focus=id;windows[id].hidden=false;dirty=true;}
int window_at_pointer(){const auto& w=windows[studio_window];return w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h)?studio_window:-1;}
void fit(Window&){}
void restore_pointer(){}
void present_pointer(){}
void (*host_show)()=nullptr;               // win32_main.cpp: paint and show at once (for "Saving..." during long work)
void paint(){dirty=true;if(host_show)host_show();}
#define STUDIO_HOST_TEST
#include "../tests/b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
int console_control_pressed=-1,control_window=2;
bool print_busy(){return false;}void print_start(){}

// ---- the sound card: an AC'97 that plays through Windows ------------------------------------------------
// Moki Studio drives its card through registers and two rings of 32 buffers in memory; HostCard keeps
// those registers and, every 10 ms of sound (host_step), moves both rings on by one block: what the
// play ring holds goes to the speakers, what the microphone heard goes into the record ring. Studio
// never knows the difference, so its timing and recording line-up are exactly as in MOKI 64.
struct HostBox {uint32_t bdbar=0;uint8_t civ=0,lvi=0,cr=0;uint16_t sr=ac97::sr_dch,picb=0;bool halted=true;};
struct HostCard {
 static constexpr uint16_t NAM=0x1000,NABM=0x1400;
 std::map<uint32_t,uint8_t*> memory;
 std::map<uint16_t,uint16_t> mixer;
 uint32_t glob_cnt=0;
 HostBox box[2];                              // 0: record, 1: play
 uint8_t* at(uint32_t phys){auto it=memory.upper_bound(phys);if(it==memory.begin())return nullptr;--it;return phys-it->first<4096?it->second+(phys-it->first):nullptr;}
 bool desc(HostBox& b,unsigned i,ac97::Descriptor& d){uint8_t* p=at(b.bdbar+8*i);if(!p)return false;std::memcpy(&d,p,8);return true;}
 HostBox* which(uint16_t port,uint16_t& reg){if(port>=NABM&&port<NABM+0x20){unsigned k=(port-NABM)/0x10;reg=uint16_t((port-NABM)%0x10);return &box[k];}return nullptr;}
 uint8_t in8(uint16_t p){uint16_t r;if(HostBox* b=which(p,r)){if(r==ac97::r_civ)return b->civ;if(r==ac97::r_lvi)return b->lvi;if(r==ac97::r_cr)return b->cr;}return 0;}
 uint16_t in16(uint16_t p){uint16_t r;if(HostBox* b=which(p,r)){if(r==ac97::r_sr)return b->sr;if(r==ac97::r_picb)return b->picb;}
  if(p>=NAM&&p<NAM+0x80){if(p-NAM==ac97::m_ext_id)return 1;return mixer[uint16_t(p-NAM)];}return 0;}
 uint32_t in32(uint16_t p){if(p==NABM+ac97::r_glob_sta)return ac97::sta_codec_ready;return 0;}
 void out8(uint16_t p,uint8_t v){uint16_t r;HostBox* b=which(p,r);if(!b)return;
  if(r==ac97::r_lvi)b->lvi=v&31;
  if(r==ac97::r_cr){
   if(v&ac97::cr_reset){*b=HostBox{};return;}
   const bool start=!(b->cr&1)&&(v&1);b->cr=v;
   ac97::Descriptor d;
   if(start&&desc(*b,b->civ,d)){b->halted=false;b->sr&=uint16_t(~ac97::sr_dch);b->picb=d.samples;}
   if(!(v&1)){b->halted=true;b->sr|=ac97::sr_dch;}
  }}
 void out16(uint16_t p,uint16_t v){uint16_t r;if(HostBox* b=which(p,r)){if(r==ac97::r_sr)b->sr&=uint16_t(~(v&0x1c));return;}if(p>=NAM&&p<NAM+0x80)mixer[uint16_t(p-NAM)]=v;}
 void out32(uint16_t p,uint32_t v){if(p==NABM+ac97::r_glob_cnt)glob_cnt=v;uint16_t r;if(HostBox* b=which(p,r))if(r==ac97::r_bdbar)b->bdbar=v;}
 bool recording()const{return !box[0].halted;}
 // `frames` of time: play out of the play ring into `out`, record `in` into the record ring.
 void advance(unsigned frames,int16_t* out,const int16_t* in){
  std::memset(out,0,size_t(frames)*4);
  for(int k=0;k<2;++k){HostBox& b=box[k];unsigned samples=frames*2,pos=0;
   while(samples&&!b.halted){
    ac97::Descriptor d;if(!desc(b,b.civ,d)){b.halted=true;b.sr|=ac97::sr_dch;break;}
    const unsigned done=d.samples-b.picb;const unsigned n=b.picb<samples?b.picb:samples;
    int16_t* buf=reinterpret_cast<int16_t*>(at(d.address));
    if(buf){if(k==1)std::memcpy(out+pos,buf+done,n*2);else std::memcpy(buf+done,in+pos,n*2);}
    b.picb=uint16_t(b.picb-n);samples-=n;pos+=n;
    if(!b.picb){
     b.sr|=ac97::sr_bcis;
     if(b.civ==b.lvi){b.sr|=ac97::sr_dch|ac97::sr_celv|ac97::sr_lvbci;b.halted=true;break;}
     b.civ=uint8_t((b.civ+1)&31);ac97::Descriptor nd;if(desc(b,b.civ,nd))b.picb=nd.samples;else{b.halted=true;b.sr|=ac97::sr_dch;}
    }
   }
  }
 }
};
static HostCard host_card;
struct HostIo {
 uint8_t in8(uint16_t p){return host_card.in8(p);}uint16_t in16(uint16_t p){return host_card.in16(p);}uint32_t in32(uint16_t p){return host_card.in32(p);}
 void out8(uint16_t p,uint8_t v){host_card.out8(p,v);}void out16(uint16_t p,uint16_t v){host_card.out16(p,v);}void out32(uint16_t p,uint32_t v){host_card.out32(p,v);}
 void pause(){}
};

// ---- files: B: is Documents\Moki Studio, the other letters are the real drives --------------------------
namespace fs=std::filesystem;
static fs::path host_root;                       // Documents\Moki Studio
static std::string host_other_root;              // the tests: where "C:\..." goes (empty on Windows: the real C:)
static char host_error[200];
const char* host_fail(const char* what,const std::string& why){std::snprintf(host_error,sizeof host_error,"%s %s",what,why.c_str());return host_error;}
fs::path host_path(const char* moki){
 std::string s=moki?moki:"";
 const bool lettered=s.size()>=2&&s[1]==':'&&((s[0]>='A'&&s[0]<='Z')||(s[0]>='a'&&s[0]<='z'));
 if(!lettered)return host_root/s;
 const char letter=char(s[0]&~0x20);
 std::string rest=s.substr(2);
 fs::path base;
 if(letter=='B')base=host_root;
 else if(!host_other_root.empty())base=fs::path(host_other_root)/std::string(1,letter);
 else base=fs::path(std::string(1,letter)+":\\");
 fs::path p=base;size_t at=0;
 while(at<=rest.size()){size_t cut=rest.find('\\',at);if(cut==std::string::npos)cut=rest.size();
  if(cut>at)p/=rest.substr(at,cut-at);at=cut+1;}
 return p;
}

// ---- apps/studio/platform.inc, Windows edition -----------------------------------------------------------
using StudioIo=HostIo;
static long host_pages=0;
bool st_input_missing=false;int st_vol=40;void st_apply_volume(){}int st_sound=0;bool st_hda_mode=false;
bool st_find_card(uint16_t& nam,uint16_t& nabm,char* what,unsigned cap){
 if(!os_audio_present(what,cap))return false;
 nam=HostCard::NAM;nabm=HostCard::NABM;return true;
}
int16_t* st_page_alloc(void*){auto p=static_cast<int16_t*>(std::malloc(4096));if(p){++host_pages;std::memset(p,0,4096);}return p;}
void st_page_free(void*,int16_t* p){if(p){--host_pages;std::free(p);}}
uint64_t st_free_bytes(){return os_free_memory();}
bool st_dma_page(void*& virt,uint32_t& phys){
 static uint32_t next=0x100000;
 uint8_t* p=static_cast<uint8_t*>(std::calloc(1,4096));if(!p)return false;
 host_card.memory[next]=p;virt=p;phys=next;next+=0x1000;return true;
}
uint8_t* st_stage_alloc(uint64_t bytes){return static_cast<uint8_t*>(std::malloc(bytes?size_t(bytes):1));}
void st_stage_free(uint8_t* v,uint64_t){std::free(v);}
bool st_is_b(const char* p){return p&&p[0]&&p[1]==':'&&(p[0]=='B'||p[0]=='b');}
uint64_t st_seconds(){return os_ms()/1000;}
bool st_b_ready(){std::error_code e;return fs::is_directory(host_root,e);}
bool st_b_free(uint64_t& bytes){std::error_code e;const auto s=fs::space(host_root,e);if(e)return false;bytes=s.available;return true;}
// Written to NAME.part first and then put in place, so a song is never left half-written.
template<class P> const char* st_write_progress(const char* path,const void* data,uint64_t n,P progress){
 const fs::path to=host_path(path);std::error_code e;
 if(st_is_b(path))fs::create_directories(to.parent_path(),e);
 else if(!fs::is_directory(to.parent_path(),e))return "There is no such folder.";
 fs::path part=to;part+=".part";
 FILE* f=std::fopen(part.string().c_str(),"wb");
 if(!f)return host_fail("Could not write",to.string());
 const uint8_t* p=static_cast<const uint8_t*>(data);uint64_t at=0;
 while(at<n){const size_t k=size_t(std::min<uint64_t>(n-at,4u<<20));
  if(std::fwrite(p+at,1,k,f)!=k){std::fclose(f);fs::remove(part,e);return "The disk is full.";}
  at+=k;if(at<n)progress(at,n);}
 if(std::fclose(f)!=0){fs::remove(part,e);return "The disk is full.";}
 fs::rename(part,to,e);
 if(e){fs::remove(to,e);std::error_code e2;fs::rename(part,to,e2);if(e2){fs::remove(part,e2);return host_fail("Could not replace",to.string());}}
 return nullptr;
}
const char* st_write(const char* path,const void* data,uint64_t n){return st_write_progress(path,data,n,[](uint64_t,uint64_t){});}
bool host_ends(const char* n,const char* ext){const size_t k=std::strlen(n),e=std::strlen(ext);if(k<e)return false;
 for(size_t i=0;i<e;++i){char x=n[k-e+i];if(x>='A'&&x<='Z')x+=32;if(x!=ext[i])return false;}return true;}
bool st_can_decode(){return true;}
template<class F> const char* st_read(const char* path,F fn){
 // 0.33.0: MP3, M4A, AAC, WMA and FLAC: Windows turns them into WAV first
 if(host_ends(path,".mp3")||host_ends(path,".m4a")||host_ends(path,".aac")||host_ends(path,".wma")||host_ends(path,".flac")){
  static std::vector<uint8_t> wav;wav.clear();std::string why;
  if(!os_decode(host_path(path).string().c_str(),wav,why)){std::snprintf(host_error,sizeof host_error,"Windows could not read that song%s%s",why.empty()?".":": ",why.c_str());return host_error;}
  for(size_t at=0;at<wav.size();at+=65536){const size_t k=wav.size()-at<65536?wav.size()-at:65536;if(!fn(wav.data()+at,unsigned(k)))break;}
  wav.clear();wav.shrink_to_fit();return nullptr;
 }
 FILE* f=std::fopen(host_path(path).string().c_str(),"rb");
 if(!f)return "There is no such file.";
 static uint8_t chunk[1<<16];
 for(;;){const size_t k=std::fread(chunk,1,sizeof chunk,f);if(!k)break;if(!fn(chunk,unsigned(k)))break;}
 std::fclose(f);return nullptr;
}
bool st_exists(const char* path){std::error_code e;return fs::is_regular_file(host_path(path),e);}
const char* st_folder(const char* path){
 std::error_code e;const fs::path p=host_path(path);
 if(fs::is_directory(p,e))return nullptr;
 if(fs::exists(p,e))return "A file has the folder's name.";
 fs::create_directories(p,e);return e?host_fail("Could not make the folder",p.string()):nullptr;
}
const char* st_remove(const char* path){std::error_code e;return fs::remove(host_path(path),e)?nullptr:"There is no such file.";}
bool st_is_folder(const char* path){std::error_code e;return fs::is_directory(host_path(path),e);}
static void host_subfolders(const fs::path& dir,std::vector<std::string>& out){
 std::error_code e;fs::directory_iterator it(dir,fs::directory_options::skip_permission_denied,e);
 for(;!e&&it!=fs::directory_iterator();it.increment(e)){std::error_code e2;if(it->is_directory(e2)){const std::string n=it->path().filename().string();if(!n.empty()&&n[0]!='.')out.push_back(n);}}
 std::sort(out.begin(),out.end(),[](const std::string& a,const std::string& b){return name_order(a.c_str(),b.c_str())<0;});
}
template<class F> void st_list_drives(F fn){
 fn("B:\\","B: Moki Studio (Documents)");
 static char root[26][4],label[26][48];int n=0;
 for(auto& d:os_drives()){
  if(d.first=='B'||n>=26)continue;
  root[n][0]=d.first;root[n][1]=':';root[n][2]='\\';root[n][3]=0;
  std::snprintf(label[n],sizeof label[n],"%c: %s",d.first,d.second.c_str());
  fn(root[n],label[n]);++n;
 }
}
template<class F> void st_list_songs(F fn){
 std::vector<std::string> b,c;host_subfolders(host_path("B:\\STUDIO"),b);host_subfolders(host_path("C:\\STUDIO"),c);
 for(auto& n:b)fn(n.c_str(),true);
 for(auto& n:c)fn(n.c_str(),false);
}
template<class F> const char* st_list_dir(const char* path,F fn){
 const fs::path p=host_path(path);std::error_code e;
 if(!fs::is_directory(p,e))return "There is no such folder.";
 struct Item{std::string name;bool dir;uint64_t size;};std::vector<Item> items;
 fs::directory_iterator it(p,fs::directory_options::skip_permission_denied,e);
 for(;!e&&it!=fs::directory_iterator();it.increment(e)){
  std::error_code e2;const std::string n=it->path().filename().string();
  if(n.empty()||n[0]=='.'||(n.size()>5&&n.compare(n.size()-5,5,".part")==0))continue;
  const bool d=it->is_directory(e2);const uint64_t sz=d?0:uint64_t(it->file_size(e2));
  items.push_back({n,d,e2?0:sz});
 }
 std::sort(items.begin(),items.end(),[](const Item& a,const Item& b){return name_order(a.name.c_str(),b.name.c_str())<0;});
 for(auto& i:items)fn(i.name.c_str(),i.dir,i.size);
 return nullptr;
}

// Messages that differ from MOKI 64 (see the ST_NOTE_* hooks in studio.inc).
#define ST_NOTE_SAVED " (B: is your Documents > Moki Studio folder.)"
#define ST_NOTE_MIX " (B: is your Documents > Moki Studio folder.)"
#define ST_NOTE_FULL " free. Delete songs or mixes you are done with from Documents > Moki Studio to make room."
#define ST_NOTE_BUSY "Recording stopped: the computer was busy for too long and sound was lost. The take up to there is kept."
#define ST_NOTE_NOCARD "No sound device was found, so nothing can play or record. Editing, WAV import and mixdown still work. Plug in speakers or a headset and start Moki Studio again."
#define ST_NOTE_FOLDER "Type a folder, such as B:\\ (Documents > Moki Studio) or C:\\Users\\"
#define ST_NOTE_NOPLAY "There is no sound device, so Moki Studio cannot play or record. Plug in speakers or a headset and start Moki Studio again."
#include "../apps/studio/studio.inc"
}  // namespace gui
using namespace gui;

// ---- what the window does, called by win32_main.cpp (and the host test) ----------------------------------
// The studio "window" covers the whole picture; its MOKI-style title bar sits just above the top.
void host_layout(){
 auto& w=windows[studio_window];
 w.x=-1;w.y=-31;w.w=width+2;w.h=height+31;w.open=true;w.hidden=false;w.max=true;
}
void host_resize(int w,int h){
 if(w<1)w=1;if(h<1)h=1;
 width=w;height=h;pixels.assign(size_t(w)*size_t(h),0);
 canvas.address=pixels.data();buffer=pixels.data();canvas.pitch=uint64_t(w)*4;canvas.width=uint64_t(w);canvas.height=uint64_t(h);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;fb=&canvas;
 host_layout();dirty=true;
}
static std::string host_last_title;
// Paints when something changed; true when the picture is new.
bool host_paint(){
 if(!dirty)return false;
 fb=&canvas;press_frame();box(0,0,width,height,0x1b252d);
 paint_studio(windows[studio_window]);
 dirty=false;
 char title[96]="MokiStudio-10 - ";studio::cat(title,sizeof title,st_song.name);if(st_unsaved())studio::cat(title,sizeof title," *");
 if(host_last_title!=title){host_last_title=title;os_title(title);}
 return true;
}
bool host_start(int w,int h){
 host_root=fs::path(os_documents())/"Moki Studio";
 std::error_code e;fs::create_directories(host_root,e);
 host_resize(w,h);
 tdoc.set_metrics(tuey::font_metrics(tfonts));
 studio_launch();host_layout();
 return !e;
}
// Keeps the sound going: every free output block is one more step of the card. Call often.
void host_sound(){
 static int16_t out[host_block*2],in[host_block*2];
 static bool listening=false;
 if(host_card.recording()!=listening){listening=host_card.recording();os_audio_input(listening);}
 for(unsigned n=os_audio_room();n;--n){
  std::memset(in,0,sizeof in);
  if(listening)os_audio_take(in,host_block);
  host_card.advance(host_block,out,in);
  os_audio_play(out,host_block);
 }
}
void host_tick(){host_sound();studio_tick();host_sound();}
// The mouse. `held`: the left button is down while it moves.
void host_mouse_move(int x,int y,bool held){
 pointer_x=x;pointer_y=y;
 if(held&&studio_mouse_active()){studio_mouse(true);dirty=true;return;}
 if(studio_hover())dirty=true;
}
void host_mouse_down(int x,int y,bool ctrl=false,bool shift=false){
 pointer_x=x;pointer_y=y;key_ctrl=ctrl;key_shift=shift;
 studio_click(windows[studio_window]);
 key_ctrl=key_shift=false;dirty=true;
}
void host_mouse_up(int x,int y){pointer_x=x;pointer_y=y;if(studio_mouse_active())studio_mouse(false);dirty=true;}
void host_wheel(int ticks){studio_wheel(ticks);dirty=true;}
void host_right_click(int x,int y){pointer_x=x;pointer_y=y;studio_right_click();dirty=true;}   // 0.32.0
// Keys. Windows' virtual-key numbers for the keys that are not characters.
constexpr unsigned vk_left=0x25,vk_up=0x26,vk_right=0x27,vk_down=0x28,vk_home=0x24,vk_end=0x23,vk_delete=0x2e,vk_f2=0x71;
// A key went down: true when it was used (then its character, if any, is not sent again).
bool host_key_down(unsigned vk,bool ctrl,bool shift){
 key_ctrl=ctrl;key_shift=shift;
 char c=0;
 switch(vk){case vk_up:c=1;break;case vk_down:c=2;break;case vk_left:c=3;break;case vk_right:c=4;break;
  case vk_home:c=5;break;case vk_end:c=6;break;case vk_delete:c=7;break;case vk_f2:c=18;break;default:break;}
 if(!c&&ctrl&&vk>='A'&&vk<='Z')c=char(vk-'A'+'a');                 // Ctrl+S, Ctrl+Z ...
 if(c)studio_key(c);
 key_ctrl=false;
 if(c)dirty=true;
 return c!=0;
}
// A typed character (Enter, Backspace, Esc and Tab included).
void host_char(unsigned ch,bool shift){
 key_ctrl=false;key_shift=shift;
 char c=0;
 if(ch=='\r'||ch=='\n')c='\n';else if(ch==8)c='\b';else if(ch==27)c=27;else if(ch=='\t')c='\t';
 else if(ch>=32&&ch<=126)c=char(ch);
 if(c){studio_key(c);dirty=true;}
}
// Closing: true when it may close now (nothing unsaved, or the user said so).
bool host_unsaved(){return st_unsaved();}
// For win32_main.cpp, which does not see the gui namespace.
const uint32_t* host_pixels(){return pixels.data();}
int host_width(){return width;}
int host_height(){return height;}
bool host_needs_paint(){return dirty;}
void host_say(const char* text,bool bad){st_say(text,bad);dirty=true;}
void host_set_show(void (*fn)()){host_show=fn;}
const uint8_t* host_icon(int size){return size>=48?studio::icon_48:studio::icon_16;}   // straight RGBA
void host_stop(){if(sts.playing)st_stop();if(sts.card_ok&&st_card.in_running)st_card.stop_in();os_audio_input(false);}
