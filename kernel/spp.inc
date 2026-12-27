// MOKI 64 0.66.31: Settings (the Control Panel) as a program outside the kernel (apps/user/settings_app.cpp, installed as C:\APPS\SETTINGS.APP; the
// twelfth program slot). The program draws and runs every page (0.66.39: Ruth and Search Path moved in; the old in-kernel pages stay only as the fallback).
// The values stay in the kernel (the clock, the desktop and the mouse read them), so the program asks for them:
//   76 cp_info(out,size)   the page, the values, the clock in UTC seconds and any problem saving settings
//   77 cp_set(u8[8])       new values (zone, background, pointer speed, double-click, 24 hour, show date, clock in local time, reverse wheel)
//   78 cp_page(n)          show page n          79 cp_about(buf,cap) "Version", then "Name<TAB>Value" lines
//   84 cp_ruth(buf,cap) the Ruth page's values as lines (V W R P N A B)      85 cp_ruth_do(op,index,text,len) change one (0 voice, 1 wait for Ruth, 2 rate, 3 pause, 4 name/address)
//   86 cp_path(buf,cap) the search path, one "1<TAB>folder" (there) or "0<TAB>folder" (not there) per line
//   87 cp_path_do(op,index,text,note,notecap) 0 add, 1 move up, 2 move down, 3 remove, 4 defaults; returns bit 4 = done, low bits 1 = good note, 2 = bad note
//   80 cp_accounts(buf,cap) "N" (nobody) or "Y<TAB>admin", "R<TAB>name<TAB>value" rows and "U<TAB>text" people     81 cp_icon(buf,cap) the 48 x 48 picture
// If the program cannot be loaded or stops, the built-in pages (kernel/settings.inc) take over.
// Included inside namespace gui by kernel/desktop.inc, after lanp.inc.
#ifdef MOKI_USERLAND
extern "C" const uint8_t ruth_icon_48[];
struct SppHost{bool program=false,failed=false;};
bool spp_close_wanted=false;
SppHost spph;
enum SppEv:uint64_t{SP_E_PAINT=1,SP_E_KEY=2,SP_E_CLICK=3,SP_E_WHEEL=8,SP_E_OPEN=9,SP_E_CLOSE=10};
constexpr unsigned spp_slot=11;
struct SppInfo{uint32_t page;uint8_t v[8];int64_t utc;char problem[160];};
static void spp_put(char* d,uint64_t cap,uint64_t& n,const char* s){for(;*s&&n+1<cap;++s)d[n++]=*s;d[n]=0;}
unsigned saver_get();void saver_set(unsigned minutes,unsigned look);void saver_try();
bool spp_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==10){r[14]=timer_ticks;return true;}
 if(n==14||n==13){r[14]=0;return true;}
 if(n==76){
  if(r[10]<sizeof(SppInfo)||!userland::in_program(r[9],sizeof(SppInfo))||(r[9]&7)){r[14]=~0ull;return true;}
  SppInfo* o=reinterpret_cast<SppInfo*>(r[9]);
  o->page=uint32_t(cp.page);o->v[0]=settings.zone;o->v[1]=settings.background;o->v[2]=settings.pointer_speed;o->v[3]=settings.double_click;
  o->v[4]=settings.h24;o->v[5]=settings.show_date;o->v[6]=settings.rtc_local;o->v[7]=settings.reverse_wheel;
  o->utc=utc_now();copystr(o->problem,settings_problem,sizeof o->problem);r[14]=0;return true;}
 if(n==77){
  uint8_t v[8];uint64_t len=sizeof v;if(!userland::from_user(reinterpret_cast<char*>(v),r[9],len)){r[14]=~0ull;return true;}
  if(v[0]<clk::zone_count)settings.zone=v[0];
  if(v[1]<background_count)settings.background=v[1];
  if(v[2]>=1&&v[2]<=4)settings.pointer_speed=v[2];
  if(v[3]<3)settings.double_click=v[3];
  settings.h24=v[4]!=0;settings.show_date=v[5]!=0;settings.rtc_local=v[6]!=0;settings.reverse_wheel=v[7]!=0;
  settings_changed();r[14]=0;return true;}
 if(n==78){
  if(r[9]<uint64_t(CP_COUNT))cp_go(int(r[9]));
  r[14]=0;return true;}
 if(n==79||n==80){
  const uint64_t cap=r[10];if(cap<8||!userland::in_program(r[9],cap)){r[14]=~0ull;return true;}
  char* d=reinterpret_cast<char*>(r[9]);uint64_t k=0;d[0]=0;char line[160];
  auto row=[&](const char* a,const char* b){spp_put(d,cap,k,n==79?"":"R\t");spp_put(d,cap,k,a);spp_put(d,cap,k,"\t");spp_put(d,cap,k,b);spp_put(d,cap,k,"\n");};
  if(n==79){
   spp_put(d,cap,k,MOKI_VERSION);spp_put(d,cap,k,"\n");
   cp_cpu_name(line,sizeof line);row("Processor",line);
   line[0]=0;tu_cat_num(line,sizeof line,total_usable/(1024*1024));tu_cat(line,sizeof line," MB usable");row("Memory",line);
   line[0]=0;tu_cat_num(line,sizeof line,unsigned(width));tu_cat(line,sizeof line," x ");tu_cat_num(line,sizeof line,unsigned(height));tu_cat(line,sizeof line," pixels");row("Screen",line);
   if(filesystem.mounted){
    const auto a=filesystem.accounting();line[0]=0;
    tu_cat_num(line,sizeof line,a.available*jfs::block_size/(1024*1024));tu_cat(line,sizeof line," MB free of ");
    tu_cat_num(line,sizeof line,filesystem.nb*jfs::block_size/(1024*1024));tu_cat(line,sizeof line," MB");
    row("Drive C:",line);
   }else row("Drive C:","not available");
   row("Drive B:",exchange.mounted?exchange.is_ex?"attached (exFAT)":exchange.fat.bits==32?"attached (FAT32)":"attached (FAT16)":"not attached");
   ::net_summary(line,sizeof line);row("Network",line);
   row("Settings file",settings_file);
  }else{
   if(!session.in){spp_put(d,cap,k,"N\n");r[14]=k;return true;}
   const bool admin=session.level==accounts::Level::Admin;
   spp_put(d,cap,k,admin?"Y\t1\n":"Y\t0\n");
   row("Logged in as",session.name);row("Level",accounts::level_name(session.level));
   line[0]=0;tu_cat(line,sizeof line,"C:\\USERS\\");tu_cat(line,sizeof line,session.name);row("Your folder",line);
   row("Shared folder","C:\\SHARED");
   for(const auto& u:users.u){
    if(!u.used)continue;
    if(!admin&&!accounts::same(u.name,session.name))continue;
    line[0]=0;tu_cat(line,sizeof line,u.name);tu_cat(line,sizeof line,"  -  ");tu_cat(line,sizeof line,accounts::level_name(u.level));
    spp_put(d,cap,k,"U\t");spp_put(d,cap,k,line);spp_put(d,cap,k,"\n");
   }
  }
  r[14]=k;return true;}
 if(n==84){
  const uint64_t cap=r[10];if(cap<64||!userland::in_program(r[9],cap)){r[14]=~0ull;return true;}
  char* d=reinterpret_cast<char*>(r[9]);cpr_text(d,unsigned(cap));r[14]=0;return true;}
 if(n==85){
  char t[200];t[0]=0;const uint64_t len=r[5];
  if(len){if(len>=sizeof t||!userland::from_user(t,r[11],len)){r[14]=~0ull;return true;}t[len]=0;}
  cpr_do(r[9],r[10],t);r[14]=0;return true;}
 if(n==86){
  const uint64_t cap=r[10];if(cap<64||!userland::in_program(r[9],cap)){r[14]=~0ull;return true;}
  char* d=reinterpret_cast<char*>(r[9]);uint64_t k=0;d[0]=0;
  for(int i=0;i<search_path_count();++i){spp_put(d,cap,k,search_path_folder_exists(search_path_dir(i))?"1\t":"0\t");spp_put(d,cap,k,search_path_dir(i));spp_put(d,cap,k,"\n");}
  r[14]=0;return true;}
 if(n==87){   // cp_path_do(op,index,text,len,note): the note (up to 119 characters) goes to the program's buffer r[7]
  char t[260];t[0]=0;const uint64_t len=r[5];char note[120];note[0]=0;
  if(!userland::in_program(r[7],sizeof note)){r[14]=~0ull;return true;}
  if(len){if(len>=sizeof t||!userland::from_user(t,r[11],len)){r[14]=~0ull;return true;}t[len]=0;}
  const uint64_t op=r[9];const int idx=int(int64_t(r[10]));uint64_t res=0;   // 4 done, 1 good note, 2 bad note
  const int n_now=search_path_count();
  if(op==0){
   const char* why=nullptr;
   if(!t[0]){copystr(note,"Type a folder first, like C:\\GUITARS.",sizeof note);res=2;}
   else if(!search_path_add(t,why)){copystr(note,why?why:"That folder could not be added.",sizeof note);res=2;}
   else{const bool there=search_path_folder_exists(search_path_dir(search_path_count()-1));copystr(note,there?"Added.":"Added, but that folder isn't there yet.",sizeof note);res=there?5:6;}
  }else if(op==4){search_path_defaults();copystr(note,"Back to your DOCUMENTS folder, C:\\DOCS, C:\\DOCS\\TUEY and C:\\.",sizeof note);res=5;}
  else if(idx<0||idx>=n_now){copystr(note,"Click a folder in the list first.",sizeof note);res=2;}
  else if(op==1){if(search_path_move(idx,-1))res=4;}
  else if(op==2){if(search_path_move(idx,1))res=4;}
  else if(op==3){search_path_remove(idx);copystr(note,"Removed.",sizeof note);res=5;}
  char* d=reinterpret_cast<char*>(r[7]);for(unsigned i=0;i<sizeof note;++i)d[i]=note[i];
  r[14]=res;return true;}
 if(n==102){r[14]=saver_get();return true;}                                        // saver_get(): minutes | look << 16
 if(n==103){saver_set(unsigned(r[9]),unsigned(r[10]));r[14]=0;return true;}       // saver_set(minutes,look)
 if(n==104){saver_try();r[14]=0;return true;}                                      // saver_try(): starts in two seconds
 if(n==81){
  const uint64_t cap=r[10];if(cap<48*48*4||!userland::in_program(r[9],cap)){r[14]=~0ull;return true;}
  uint8_t* d=reinterpret_cast<uint8_t*>(r[9]);const uint8_t* src=r[11]==1?ruth_icon_48:settings_icon_48;for(unsigned i=0;i<48*48*4;++i)d[i]=src[i];
  r[14]=0;return true;}
 return false;
}
bool spp_gui_call(uint64_t* r){
 if(spp_syscall(r))return true;
 const uint64_t n=r[14];
 if((n>=3&&n<=6)||n==8||n==9||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);
 return false;
}
bool spp_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!spph.program)return false;
 userland::select(spp_slot);
 if(!userland::call(type,a,b,c)){
  log("SETTINGS: the program stopped; the built-in pages take over\n");
  spph.program=false;spph.failed=true;dirty=true;return false;
 }
 if(type!=SP_E_PAINT)dirty=true;
 if(userland::mail()->ret&2)spp_close_wanted=true;
 return true;
}
bool spp_load(){
 userland::select(spp_slot);
 if(spph.program&&userland::procs[spp_slot].resident)return true;
 spph.program=false;
 size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\SETTINGS.APP",fsize);bool from_file=img!=nullptr;
 if(!img){img=app_settings_start;fsize=size_t(app_settings_end-app_settings_start);}
 if(from_file&&!userland::load(img,fsize)){log("SETTINGS: C:\\APPS\\SETTINGS.APP did not load; using the built-in copy\n");from_file=false;img=app_settings_start;fsize=size_t(app_settings_end-app_settings_start);}
 if(!from_file&&!userland::load(img,fsize))return false;
 log(from_file?"SETTINGS PROGRAM LOADED FROM C:\\APPS\\SETTINGS.APP\n":"SETTINGS PROGRAM LOADED FROM THE BUILT-IN COPY\n");
 userland::procs[spp_slot].gui_call=&spp_gui_call;spph.program=true;
 return true;
}
bool spp_use(){
 if(spph.program)return true;
 if(spph.failed)return false;
 if(!spp_load()){spph.failed=true;return false;}
 return true;
}
// True when the program is running Settings (0.66.39: it has every page; the built-in pages are only the fallback).
bool spp_page(){return spph.program;}
void spp_open(){spp_call(SP_E_OPEN);}
void spp_paint(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 spp_call(SP_E_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
uint64_t spp_mods(){return (key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);}
void spp_click(const Window& w){spp_call(SP_E_CLICK,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));}
void spp_key(char c){spp_close_wanted=false;spp_call(SP_E_KEY,uint64_t(uint8_t(c)),spp_mods());if(spp_close_wanted){spp_close_wanted=false;settings_request_close();}}
void spp_wheel(int ticks){spp_call(SP_E_WHEEL,uint64_t(int64_t(ticks)));}
#else
bool spp_use(){return false;}
bool spp_page(){return false;}
void spp_open(){}
void spp_paint(const Window&){}
void spp_click(const Window&){}
void spp_key(char){}
void spp_wheel(int){}
#endif
