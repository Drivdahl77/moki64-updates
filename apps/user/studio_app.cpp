// MOKI 64 0.66.27: Moki Studio as a program outside the kernel (installed as C:\APPS\STUDIO.APP; the eighth and last program slot).
// It is the very same window code the kernel has (apps/studio/studio.inc, compiled with ST_PROGRAM), so it looks and acts the same.
// This file is Studio's "platform" for a program: memory pages, the sound card's registers and the files all come from the
// kernel's calls 44 to 55 (kernel/stp.inc) and the file service (calls 20 to 30). The sound card driver (apps/studio/ac97.hpp)
// and the mixing run here in the program; the kernel only touches the card's registers.
#define ST_PROGRAM 1
#include "ws_shim.hpp"
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(8ull<<39)+0x10000000ull,"Studio lives in slot 8: its mail page is 256 MB above 8<<39");
#endif
#include "../studio/studio.hpp"
#include "../studio/ac97.hpp"
enum {SYS_MEM_PAGE=44,SYS_MEM_FREE=45,SYS_MEM_RUN=46,SYS_MEM_RUN_FREE=47,SYS_MEM_AVAIL=48,SYS_DMA_PAGE=49,SYS_SND_IO=50,SYS_SND_FIND=51,SYS_SND_SET=52,SYS_FS_MKDIR=53,SYS_FS_REMOVE=54,SYS_B_FREE=55};
enum {SYS_WORKER_START=88,SYS_WORKER_STATE=89,SYS_WORKER_DONE=90,SYS_ZW_BEGIN=91,SYS_ZW_CHUNK=92,SYS_ZW_END=93,SYS_ZR_BEGIN=94,SYS_ZR_CHUNK=95,SYS_ZR_END=96};
static int st_stage_state=0;static const char* st_stage_err=nullptr;static int st_job_drive=0;   // a track file staged by the worker: 0 not asked, 1 running, 2 finished
static void st_progress_note(const char* msg);
static bool st_in_worker=false,st_job_on=false;static int st_job_kind=0;static char st_job_path[512];
static bool st_defer(int kind,const char* path,int arg=0);
bool print_busy(){return false;}bool print_room(){return !print_busy();}
void print_start(){}void print_preview(){}
bool tu_update_hover_control(){return false;}
int tu_control_under_pointer(int){return -1;}   // the title-bar buttons belong to the kernel window
constexpr int studio_window=11,panel=0;
static void fit(Window&){}
static bool z_mounted(){return b_kind("Z:\\")==2;}
static bool fm_size(const char* p,uint64_t& size){char q[512];fs_path(q,p);u64 st[2]={0,0};if(sys3(SYS_FS_STAT,(u64)q,(u64)st,0)!=0||st[0]!=1)return false;size=st[1];return true;}

static void ws_rich_push(uint32_t){}
static void ws_rich_pull(){}
#define WS_RICH_PUSH(n) ws_rich_push(n)
#define WS_RICH_PULL() ws_rich_pull()
static bool is_z_path(const char* p){return p&&p[0]&&p[1]==':'&&jfs::fold(p[0])=='Z';}
#include "../../kernel/tuey.inc"
// The parts of kernel/tuey.inc that a program leaves out (the window frame belongs to the kernel) but Studio's painting uses.
void tu_rgba(int x,int y,const uint8_t* px,int size){
 for(int yy=0;yy<size;++yy)for(int xx=0;xx<size;++xx){
  const uint8_t* q=px+4*(yy*size+xx);
  tu_mix(x+xx,y+yy,uint32_t(q[0])<<16|uint32_t(q[1])<<8|q[2],q[3]);
 }
}
void tu_shade(int x,int y,int w,int h,unsigned a){for(int yy=y;yy<y+h;++yy)for(int xx=x;xx<x+w;++xx)tu_mix(xx,yy,0x0a1218,a);}
uint32_t tu_lerp(uint32_t a,uint32_t b,int t,int n){
 uint32_t out=0;
 for(int sh=0;sh<24;sh+=8){const int ca=int((a>>sh)&255),cb=int((b>>sh)&255);out|=uint32_t(ca+(cb-ca)*t/(n?n:1))<<sh;}
 return out;
}
void tu_paint_frame(const Window&,int,const char*,const uint8_t*,int,bool=false){}

// ---- the platform of apps/studio/platform.inc, through the kernel's calls ------------------------------------------
bool st_hda_mode=false;int st_vol=40,st_sound=0;bool st_input_missing=false;
constexpr uint16_t st_fake_nam=0xFE00,st_fake_nabm=0xFF00;
static void st_apply_volume(){sys3(SYS_SND_SET,0,u64(st_vol),0);}
struct StudioIo{
 uint8_t in8(uint16_t p){return uint8_t(sys3(SYS_SND_IO,0,p,0));}
 uint16_t in16(uint16_t p){return uint16_t(sys3(SYS_SND_IO,1,p,0));}
 uint32_t in32(uint16_t p){return uint32_t(sys3(SYS_SND_IO,2,p,0));}
 void out8(uint16_t p,uint8_t v){
  if(st_hda_mode&&p==st_fake_nabm+0x1b&&(v&1)){sys3(SYS_SND_SET,1,u64(st_sound),0);st_apply_volume();}   // starting: tell the kernel the Sound button and the volume
  sys3(SYS_SND_IO,3,p,v);}
 void out16(uint16_t p,uint16_t v){sys3(SYS_SND_IO,4,p,v);}
 void out32(uint16_t p,uint32_t v){sys3(SYS_SND_IO,5,p,v);}
 void pause(){sys3(SYS_SND_IO,6,0,0);}
};
static bool st_find_card(uint16_t& nam,uint16_t& nabm,char* what,unsigned cap){
 char w[64];w[0]=0;const u64 r=sys3(SYS_SND_FIND,(u64)w,sizeof w,0);
 if(!r)return false;
 nam=uint16_t(r&0xffff);nabm=uint16_t((r>>16)&0xffff);st_input_missing=(r>>32)&1;st_hda_mode=(r>>33)&1;
 studio::copy(what,w,cap);return true;
}
static int16_t* st_page_alloc(void*){return reinterpret_cast<int16_t*>(sys3(SYS_MEM_PAGE,0,0,0));}
static void st_page_free(void*,int16_t* v){if(v)sys3(SYS_MEM_FREE,(u64)v,0,0);}
static uint64_t st_free_bytes(){return sys3(SYS_MEM_AVAIL,0,0,0);}
static bool st_dma_page(void*& virt,uint32_t& phys){
 static uint32_t ph;const u64 v=sys3(SYS_DMA_PAGE,(u64)&ph,0,0);
 if(!v)return false;virt=(void*)v;phys=ph;return true;
}
static uint8_t* st_stage_alloc(uint64_t bytes){return reinterpret_cast<uint8_t*>(sys3(SYS_MEM_RUN,bytes,0,0));}
static void st_stage_free(uint8_t* v,uint64_t){if(v)sys3(SYS_MEM_RUN_FREE,(u64)v,0,0);}
// ---- files: the kernel's file service for every drive (C:, B:, Z:) --------------------------------------------------
static bool st_is_b(const char* p){return p&&p[0]&&p[1]==':'&&jfs::fold(p[0])!='C';}
static bool st_is_z(const char* p){return p&&p[0]&&p[1]==':'&&jfs::fold(p[0])=='Z';}
static bool st_bad_drive(const char* p){if(!p||!p[0]||p[1]!=':')return false;const char d=jfs::fold(p[0]);return d!='C'&&d!='B'&&d!='Z';}
static const char* ST_NO_DRIVE="There is no drive with that letter. Use C:, B: or Z:.";
static const char* st_zwrite(const char* path,const void* data,uint64_t n,void(*progress)(uint64_t,uint64_t,const char*));
static const char* st_write(const char* path,const void* data,uint64_t n){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 if(n>0xffffffffull)return "The file is too large.";
 if(st_in_worker&&is_z_path(path)&&n)return st_zwrite(path,data,n,nullptr);
 char q[512];fs_path(q,path);
 if(sys3(SYS_FS_WRITE,(u64)q,(u64)data,n)!=0){static char why[160];why[0]=0;sys3(SYS_FS_ERR,(u64)why,sizeof why,0);return why[0]?why:"The file could not be saved.";}
 return nullptr;
}
// In the worker, a file for Z: goes across in pieces (each call is short, and the timer can pause the worker between them).
static const char* st_zwrite(const char* path,const void* data,uint64_t n,void(*progress)(uint64_t,uint64_t,const char*)){
 static char why[160];
 char q[512];fs_path(q,path);
 int stage=0;   // 1 opening the file on Z:, 2 sending a piece, 3 closing it
 auto fail=[&](){why[0]=0;sys3(SYS_FS_ERR,(u64)why,sizeof why,0);sys3(SYS_ZW_END,0,0,0);if(!why[0]){copystr(why,"The file could not be saved to Z: (",sizeof why);tu_cat(why,sizeof why,stage==1?"opening it":stage==2?"sending it":"closing it");tu_cat(why,sizeof why,").");}return (const char*)why;};
 stage=1;if(sys3(SYS_ZW_BEGIN,(u64)q,0,0)!=0)return fail();stage=2;
 const uint8_t* b=static_cast<const uint8_t*>(data);
 for(uint64_t at=0;at<n;){
  const uint64_t k=n-at<32768?n-at:32768;
  if(sys3(SYS_ZW_CHUNK,(u64)(b+at),k,0)!=0)return fail();
  at+=k;if(progress)progress(at,n,path);
 }
 stage=3;if(sys3(SYS_ZW_END,0,0,0)!=0)return fail();
 return nullptr;
}
template<class P> static const char* st_write_progress(const char* path,const void* data,uint64_t n,P progress){
 if(st_in_worker&&is_z_path(path)&&n){
  static P* cb;cb=&progress;
  return st_zwrite(path,data,n,[](uint64_t done,uint64_t total,const char*){(*cb)(done,total);});
 }
 progress(n,n);return st_write(path,data,n);
}
static uint64_t st_seconds(){return clock_now();}
static bool st_b_free(uint64_t& bytes){const u64 r=sys3(SYS_B_FREE,0,0,0);if(r==~0ull)return false;bytes=r;return true;}
// In the worker, a file from Z: comes across in pieces of 32 KB (calls 94 to 96), with "Loading from Z:... 42%" showing. The last file stays in memory
// until the job ends (mastering reads a stereo file twice).
static char zc_path[512];static uint8_t* zc_buf=nullptr;static u64 zc_size=0;
static void zc_drop(){if(zc_buf){st_stage_free(zc_buf,zc_size?zc_size:1);zc_buf=nullptr;}zc_path[0]=0;zc_size=0;}
static const char* st_zfetch(const char* path){
 if(zc_buf&&jfs::same(zc_path,path))return nullptr;
 zc_drop();
 char q[512];fs_path(q,path);u64 size=0;
 if(sys3(SYS_ZR_BEGIN,(u64)q,(u64)&size,0)!=0)return fs_why("The file could not be opened on Z:.");
 if(size>0x7fffffffull){sys3(SYS_ZR_END,0,0,0);return "That file is too big to read.";}
 uint8_t* buf=st_stage_alloc(size?size:1);if(!buf){sys3(SYS_ZR_END,0,0,0);return "There is not enough free memory to read that file.";}
 const char* e=nullptr;u64 got=0;int shown=-1;
 while(got<size){
  const u64 want=size-got<32768?size-got:32768;
  const u64 r=sys3(SYS_ZR_CHUNK,(u64)(buf+got),want,0);
  if(r==~0ull){e=fs_why("The transfer from Z: broke off.");break;}
  if(r==0){e="The file on Z: ended early.";break;}
  got+=r;
  const int pct=int(got*100/size);
  if(pct!=shown){shown=pct;char m[80]="Loading from Z:... ";tu_cat_num(m,sizeof m,unsigned(pct));tu_cat(m,sizeof m,"%");st_progress_note(m);}
 }
 sys3(SYS_ZR_END,0,0,0);
 if(e){st_stage_free(buf,size?size:1);return e;}
 zc_buf=buf;zc_size=size;copystr(zc_path,path,sizeof zc_path);return nullptr;
}
template<class F> static const char* st_read(const char* path,F fn){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 if(st_in_worker&&is_z_path(path)){
  if(const char* e=st_zfetch(path))return e;
  for(u64 at=0;at<zc_size;){const unsigned k=unsigned(zc_size-at<16384?zc_size-at:16384);if(!fn(zc_buf+at,k))break;at+=k;}
  return nullptr;
 }
 uint64_t size=0;if(!fm_size(path,size))return "There is no such file.";
 if(size>0x7fffffffull)return "That file is too big to read.";
 uint8_t* buf=st_stage_alloc(size?size:1);if(!buf)return "There is not enough free memory to read that file.";
 char q[512];fs_path(q,path);
 const u64 got=sys3(SYS_FS_READ,(u64)q,(u64)buf,size?size:1);
 const char* e=nullptr;
 if(got==~0ull||got==~1ull||got==~2ull)e=fs_why("The file could not be read.");
 else for(u64 at=0;at<got;){const unsigned k=unsigned(got-at<16384?got-at:16384);if(!fn(buf+at,k))break;at+=k;}
 st_stage_free(buf,size?size:1);return e;
}
static bool st_exists(const char* path){return b_kind(path)==1;}
static const char* st_folder(const char* path){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 const int k=b_kind(path);if(k==2)return nullptr;if(k==1)return "A file has the folder's name.";
 char q[512];fs_path(q,path);
 if(sys3(SYS_FS_MKDIR,(u64)q,0,0)!=0){static char why[160];why[0]=0;sys3(SYS_FS_ERR,(u64)why,sizeof why,0);return why[0]?why:"The folder could not be made.";}
 return nullptr;
}
static const char* st_remove(const char* path){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 char q[512];fs_path(q,path);
 if(sys3(SYS_FS_REMOVE,(u64)q,0,0)!=0){static char why[160];why[0]=0;sys3(SYS_FS_ERR,(u64)why,sizeof why,0);return why[0]?why:"That could not be removed.";}
 return nullptr;
}
bool st_b_ready(){return b_kind("B:\\")==2;}
template<class F> static const char* st_list_dir(const char* path,F fn){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 char p[300];studio::copy(p,path,sizeof p);unsigned n=studio::len(p);while(n>3&&p[n-1]=='\\')p[--n]=0;
 const int k=b_kind(p);if(k==0)return "There is no such folder.";if(k==1)return "That is a file, not a folder.";
 char q[512];fs_path(q,p);
 const u64 c=sys3(SYS_FS_LIST,(u64)q,(u64)fs_entries,1024);
 if(c==~0ull)return fs_why("That folder could not be read.");
 static FsEntry copy[1024];for(u64 i=0;i<c;++i)copy[i]=fs_entries[i];
 for(u64 i=0;i<c;++i)fn(copy[i].name,copy[i].dir!=0,copy[i].size);
 return nullptr;
}
static const char* st_song_root(bool b);
// The song folders: B:\STUDIO first, then C:\STUDIO: fn(name,on_b).
template<class F> static void st_list_songs(F fn){
 for(int pass=0;pass<2;++pass){
  const char* dir=st_song_root(pass==0);
  static char names[32][64];int cnt=0;
  st_list_dir(dir,[&](const char* name,bool d,uint64_t){if(d&&name[0]!='.'&&cnt<32){studio::copy(names[cnt],name,sizeof names[cnt]);++cnt;}});
  for(int i=0;i<cnt;++i)fn(names[i],pass==0);
 }
}
template<class F> static void st_list_drives(F fn){
 if(b_kind("B:\\")==2)fn("B:\\","B: (to and from Linux)");
 if(z_mounted())fn("Z:\\","Z: the Dell");
 fn("C:\\","C: MOKI 64");
}
static bool st_can_decode(){return false;}
static bool st_is_folder(const char* path){return b_kind(path)==2;}

// ---- 0.66.41: saving to Z: (the Dell) in the background --------------------------------------------------------------------------
// A save or a mixdown that goes to Z: runs as a worker (a second thread of this program, calls 88 to 90): the kernel pauses it every
// few hundredths of a second and gives the desktop its turns, and the file goes across in pieces of 32 KB (calls 91 to 93). While the worker is
// busy the window shows what it says and ignores clicks and keys. If the kernel cannot start a worker, the save runs the old way, all at once.
#define ST_HAS_WORKER 1
static bool st_job_running(){
 if(!st_job_on)return false;
 if(sys3(SYS_WORKER_STATE,0,0,0)==1)return true;
 st_job_on=false;dirty=true;return false;
}
#include "../studio/studio.inc"
extern "C" void st_worker_c(u64 kind){
 st_in_worker=true;
 if(kind==1)st_save();else if(kind==2)st_export(st_job_path);
 else if(kind==3){st_stage_err=st_stage_track(st_load_tracks.files[st_load_tracks.done]);st_stage_state=2;}
 else if(kind==4)st_master_file(st_job_path);
 else if(kind==5)st_import(st_job_path);
 else if(kind==6)st_load(st_job_path,st_job_drive);
 zc_drop();
 st_in_worker=false;
 sys3(SYS_WORKER_DONE,0,0,0);
 for(;;){}
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void st_worker_entry(){__asm__ volatile("and $-16,%rsp; call st_worker_c");}
#endif
// True when the job was handed to the worker (the caller then stops); false to do it here and now.
static void st_progress_note(const char* msg){st_say(msg);}
static bool st_defer(int kind,const char* path,int arg){
#ifdef HOST_SHIM
 (void)kind;(void)path;return false;
#else
 if(st_in_worker)return false;
 if(kind==1?!sts.song_z:kind==6?arg!=2:kind==3?false:!is_z_path(path))return false;
 if(st_job_running()){st_say("Still saving to Z:. Please wait until it is done.",true);return true;}
 st_job_kind=kind;st_job_drive=arg;st_job_path[0]=0;if(path)studio::copy(st_job_path,path,sizeof st_job_path);
 if(sys3(SYS_WORKER_START,(u64)&st_worker_entry,u64(kind),0)!=0)return false;
 st_job_on=true;if(kind==3)st_stage_state=1;st_say(kind==1?"Saving to Z: in the background...":kind==2?"Mixing down in the background...":"Loading from Z: in the background...");dirty=true;return true;
#endif
}

// ---- events ------------------------------------------------------------------------------------------------
static bool started=false;
static void prepare(){windows[studio_window]=Window{0,0,width,height,true,false,false};focus=studio_window;}
static void set_pointer(u64 a,u64 b){pointer_x=int(int64_t(a));pointer_y=int(int64_t(b));}
static void paint_all(){
 if(width>canvas_max_w)width=canvas_max_w;if(height>canvas_max_h)height=canvas_max_h;
 prepare();
 tu_clip={0,0,width,height};
 for(size_t i=0;i<size_t(width)*size_t(height);++i)buffer[i]=0xff000000u;
 paint_studio(windows[studio_window]);
 UBlit b;b.x=0;b.y=0;b.w=width;b.h=height;b.stride=unsigned(width);b.flags=0;b.pixels=(u64)buffer;
 sys5(SYS_BLIT,(u64)&b,0,0,0,0);
}
// Studio calls paint() to show a message at once while it is busy ("Saving..."); the picture goes to the kernel's canvas, which shows it the next time it paints.
void paint(){paint_all();}
static void start_up(){
 static uint8_t font_blob[4800000];
 const u64 n=sys3(SYS_FONT_COPY,(u64)font_blob,sizeof font_blob,0);
 if(n==~0ull){sys_log("STUDIO: the fonts could not be loaded\n");sys_exit(1);}
 tfonts.blob=font_blob;
 prepare();
}
// What the program says back in mail->ret: bit 0 the window needs painting again, bit 1 a mouse drag is going on,
// bit 2 the kernel should call again at once (sound is playing or recording).
static void answer(Mail* m){
 u64 r=0;if(dirty){r|=1;dirty=false;}
 if(studio_mouse_active())r|=2;
 if(sts.playing||sts.recording||(sts.card_ok&&st_card.in_running)||st_load_tracks_active())r|=4;
 m->ret=r;
}
extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;start_up();}
 switch(m->type){
  case PE_PAINT:width=int(m->a);height=int(m->b);paint_all();dirty=false;break;
  case PE_KEY:if(st_job_running()){answer(m);break;}key_ctrl=(m->b&MOD_CTRL)!=0;key_alt=(m->b&MOD_ALT)!=0;key_shift=(m->b&MOD_SHIFT)!=0;prepare();studio_key(char(m->a));answer(m);break;
  case PE_DOWN:if(st_job_running()){answer(m);break;}key_shift=(m->c&MOD_SHIFT)!=0;key_ctrl=(m->c&MOD_CTRL)!=0;key_alt=(m->c&MOD_ALT)!=0;set_pointer(m->a,m->b);prepare();studio_click(windows[studio_window]);answer(m);break;
  case PE_MOVE:if(st_job_running()){answer(m);break;}set_pointer(m->a,m->b);prepare();studio_mouse(true);answer(m);break;
  case PE_UP:if(st_job_running()){answer(m);break;}set_pointer(m->a,m->b);prepare();studio_mouse(false);answer(m);break;
  case PE_HOVER:{set_pointer(m->a,m->b);prepare();const bool c=studio_hover();answer(m);if(c)m->ret|=1;break;}
  case PE_WHEEL:if(st_job_running()){answer(m);break;}prepare();studio_wheel(int(int64_t(m->a)));answer(m);break;
  case PE_CONTEXT:if(st_job_running()){answer(m);break;}set_pointer(m->a,m->b);prepare();studio_right_click();answer(m);break;
  case PE_TICK:prepare();if(st_job_running()){dirty=true;answer(m);break;}studio_tick();answer(m);break;   // (while the worker saves, the window only shows what it says)
  case PE_CLOSE:prepare();studio_request_close();answer(m);break;            // the window was closed: stop the sound, keep the song
  case PE_OPEN:prepare();studio_launch();answer(m);m->ret|=1;break;
  case PE_COMMAND:prepare();studio_suspend();answer(m);break;                // the full-screen console is coming up
  default:m->ret=0;break;
 }
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
