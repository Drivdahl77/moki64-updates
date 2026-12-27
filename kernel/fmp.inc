// MOKI 64 0.66.29: the Files window as a program outside the kernel (apps/user/files_app.cpp, installed as C:\APPS\FILES.APP;
// the tenth program slot). The program is the window itself: the drive and folder tree, the address box, Back/Forward/Up/Home,
// the list of files, scrolling and selecting. The kernel keeps what touches the disks and the desktop: it reads the folders
// (calls 64 to 69), and it still shows the right-click menu and the Copy/Move/Rename/Delete/Properties/New Folder boxes, which work on
// the folder and the selected item that the program has told it about.
//   64 fm_list(path,Entry*,max,flags) -> count or ~0 (call 28 says why). flags: 1 make this the folder the menus work on, 2 keep the selected name
//   65 fm_where(buf,cap) -> selected item + 1 (0: none); buf gets the folder's full name     66 fm_select(item+1, 0: none)
//   67 fm_info() -> 1 B: is there, 2 B: can be written, 4 Z: is there, 8 C: is usable
//   (0.84.2: 32 there is a disc in D:)
//   66 also takes a second argument: which of the items are marked (64 bits each), and a third: how many times 64 bits (0: 4, a FILES.APP from before 0.90.0)
//   68 fm_do(op) op 1: the New Folder box, op 2: open the selected item, 3: delete, 4: copy, 5: cut, 6: paste     69 fm_label(UFmLabel*): text in the Files font
// If the program cannot be loaded or stops, the built-in Files (kernel/navigator.inc) takes over.
// Included inside namespace gui by kernel/desktop.inc, after wbp.inc.
#ifdef MOKI_USERLAND
struct FmpHost{bool program=false,failed=false,editing=false,open_wanted=false,folder_wanted=false;int op=0;char title[1080]="Moki Navigator";};
FmpHost fmh;
enum FmpEv:uint64_t{FM_E_PAINT=1,FM_E_KEY=2,FM_E_CLICK=3,FM_E_WHEEL=8,FM_E_OPEN=9,FM_E_CONTEXT=13,FM_E_COMMAND=14};
constexpr unsigned fmp_slot=9;
struct UFmLabel{int32_t x,y;uint32_t color;int32_t limit,right;char text[256];};
bool fmp_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==10){r[14]=timer_ticks;return true;}
 if(n==14){char t[260];uint64_t len=r[10]>sizeof t-1?sizeof t-1:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}t[len]=0;if(!jfs::same(t,navigator_title)){copystr(navigator_title,t,sizeof navigator_title);dirty=true;}r[14]=0;return true;}
 if(n==13){r[14]=0;return true;}
 if(n==64){
  const uint64_t fail=~0ull,max=r[11]>file_items?file_items:r[11];
  char target[512];
  if(!progfs_path(r[9],target)||!userland::in_program(r[10],max*sizeof(progfs::Entry))||(r[10]&7)){r[14]=fail;return true;}
  char where[1024];copystr(where,target,sizeof where);
  const bool mirror=(r[5]&1)!=0,keep=(r[5]&2)!=0;unsigned listed=0,listed_id=0;
  if(mirror){
   if(!load_location(where,keep)){progfs_set_err(error?error:"The folder could not be read.");error=nullptr;r[14]=fail;return true;}
  }else{
   const char* why=read_folder(where,listed,listed_id);
   if(why){progfs_set_err(why);r[14]=fail;return true;}
  }
  const Item* src=mirror?items:pending_items;
  const unsigned c=mirror?count:listed;
  if(c>max){progfs_set_err(too_many);r[14]=fail;return true;}
  progfs::Entry* out=reinterpret_cast<progfs::Entry*>(r[10]);
  unsigned k=0;
  for(;k<c&&k<max;++k){copystr(out[k].name,src[k].name,sizeof out[k].name);out[k].dir=src[k].directory?1:0;out[k].pad=0;out[k].size=src[k].size;}
  r[14]=k;return true;}
 if(n==65){
  const uint64_t cap=r[10];if(cap<4||!userland::in_program(r[9],cap)){r[14]=~0ull;return true;}
  copystr(reinterpret_cast<char*>(r[9]),path,unsigned(cap>sizeof path?sizeof path:cap));
  r[14]=selected>=0?uint64_t(selected)+1:0;return true;}
 if(n==82){   // fm_roots(buf,cap): the places a regular user has on C: ("C:\\USERS\\NAME\nC:\\SHARED\n..."); an empty text for everyone else
  const uint64_t cap=r[10];if(cap<700||!userland::in_program(r[9],cap)){r[14]=~0ull;return true;}
  char* d=reinterpret_cast<char*>(r[9]);d[0]=0;char roots[8][80];const unsigned c=user_roots(roots,8);uint64_t k=0;
  for(unsigned i=0;i<c;++i){for(const char* q=roots[i];*q&&k+2<cap;++q)d[k++]=*q;d[k++]='\n';}
  d[k]=0;r[14]=k;return true;}
 if(n==66){selected=(r[9]>0&&r[9]<=count)?int(r[9])-1:-1;for(auto& w:fm_marks)w=0;const uint64_t words=r[11]?r[11]:4;if(r[10]&&(words>sizeof fm_marks/8||!userland::from_user(fm_marks,r[10],words*8))){r[14]=~0ull;return true;}
  r[14]=0;return true;}
 if(n==67){r[14]=uint64_t(exchange.mounted?1:0)|(exchange.mounted&&exchange.writable?2:0)|(z_mounted()?4:0)|(d_mounted()?32:0)|((filesystem.mounted&&!filesystem.failed)?8:0)|(fm_clip_cut?16:0)|(uint64_t(fm_clip_n)<<8);return true;}
 if(n==68){
  // These may start other programs. A program cannot be called while another one is running, so they wait until Files has answered.
  if(r[9]==1){fmh.folder_wanted=true;r[14]=0;return true;}
  if(r[9]==2){fmh.open_wanted=true;r[14]=0;return true;}
  if(r[9]>=3&&r[9]<=6){fmh.op=int(r[9]);r[14]=0;return true;}
  r[14]=~0ull;return true;}
 if(n==69){
  UFmLabel q;if(!prog_drawing||!userland::from_user(&q,r[9],sizeof q)){r[14]=~0ull;return true;}
  q.text[sizeof q.text-1]=0;
  label(prog_ox+q.x,prog_oy+q.y,q.text,q.color,q.limit,q.right<0?-1:prog_ox+q.right);r[14]=0;return true;}
 if(n==115){char p[512];if(!progfs_path(r[9],p)){r[14]=0;return true;}if(r[10]==1||r[10]==2)fv_set(p,r[10]==2);r[14]=fv_icons(p)?1:0;return true;}
 if(n==116){
  UFmIcon q;if(!prog_drawing||!userland::from_user(&q,r[9],sizeof q)||q.w<48||q.w>400){r[14]=~0ull;return true;}
  q.name[sizeof q.name-1]=0;const int x=prog_ox+q.x,y=prog_oy+q.y;fi_picture_of(q.name,q.dir!=0,x+(q.w-48)/2,y+4);char t[128];if(q.dir)copystr(t,q.name,sizeof t);else fi_shown(q.name,t,sizeof t);fi_name(t,x+4,y+fi_text_y,q.w-8);r[14]=0;return true;}
 return false;
}
bool fmp_gui_call(uint64_t* r){
 if(fmp_syscall(r))return true;
 const uint64_t n=r[14];
 if(n==3||n==6||n==9||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);
 return false;
}
bool fmp_on(){return fmh.program;}
bool fmp_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!fmh.program)return false;
 userland::select(fmp_slot);
 if(!userland::call(type,a,b,c)){
  log("FILES: the program stopped; the built-in Files takes over\n");
  fmh.program=false;fmh.failed=true;dirty=true;refresh();return false;
 }
 if(type!=FM_E_PAINT){dirty=true;if(type!=FM_E_CONTEXT)fmh.editing=(userland::mail()->ret&1)!=0;}
 if(fmh.open_wanted){fmh.open_wanted=false;open_item();}
 if(fmh.folder_wanted){fmh.folder_wanted=false;new_folder();}
 if(fmh.op){const int op=fmh.op;fmh.op=0;menu_on_item=true;if(op==3)fm_delete_ask();else if(op==6)fm_paste();else fm_clip(op==5);}
 return true;
}
bool fmp_load(){
 userland::select(fmp_slot);
 if(fmh.program&&userland::procs[fmp_slot].resident)return true;
 fmh.program=false;
 size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\FILES.APP",fsize);bool from_file=img!=nullptr;
 if(img){                                                               // 0.97.0: a copy on C: from before the icon view is left alone, and the built-in program runs
  const char* want="FILES VIEW 1";const size_t l=jfs::length(want);bool has=false;for(size_t i=0;i+l<=fsize&&!has;++i){has=img[i]=='F';for(size_t k=1;k<l&&has;++k)has=img[i+k]==uint8_t(want[k]);}if(!has)img=nullptr;from_file=has;}
 if(!img){img=app_files_start;fsize=size_t(app_files_end-app_files_start);}
 if(from_file&&!userland::load(img,fsize)){log("FILES: C:\\APPS\\FILES.APP did not load; using the built-in copy\n");from_file=false;img=app_files_start;fsize=size_t(app_files_end-app_files_start);}
 if(!from_file&&!userland::load(img,fsize))return false;
 log(from_file?"FILES PROGRAM LOADED FROM C:\\APPS\\FILES.APP\n":"FILES PROGRAM LOADED FROM THE BUILT-IN COPY\n");
 userland::procs[fmp_slot].gui_call=&fmp_gui_call;fmh.program=true;
 return true;
}
// True when the Files window is the program (it is loaded the first time it is wanted).
bool fmp_use(){
 if(fmh.program)return true;
 if(fmh.failed)return false;
 if(!fmp_load()){fmh.failed=true;return false;}
 const bool ok=fmp_call(FM_E_OPEN);
 return ok;
}
void fmp_open(const char* target){
 if(!fmp_use())return;
 userland::select(fmp_slot);
 char* where=reinterpret_cast<char*>(userland::cur->mail_addr+0x800);copystr(where,target,1024);
 fmp_call(FM_E_OPEN);
}
void fmp_refresh(){fmp_call(FM_E_COMMAND,1);}
void fmp_blur(){if(fmh.editing)fmp_call(FM_E_COMMAND,2);}
void fmp_paint(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 fmp_call(FM_E_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
uint64_t fmp_mods(){return (key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);}
void fmp_key(char c){fmp_call(FM_E_KEY,uint64_t(uint8_t(c)),fmp_mods());}
TuClick fmp_clicks{};
void fmp_click(const Window& w){
 const int clicks=tu_click_count(fmp_clicks,0);
 fmp_call(FM_E_CLICK,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),uint64_t(clicks)|(fmp_mods()<<8));
}
void fmp_wheel(int ticks){const auto& w=windows[0];fmp_call(FM_E_WHEEL,uint64_t(int64_t(ticks)),uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)));}
// A right-click on the list: the program picks the item under the pointer. 0: nothing there, 1: an item (now selected), 2: empty space.
int fmp_context(const Window& w){
 userland::select(fmp_slot);if(userland::busy())return 0;
 userland::Whole now;
 if(!fmp_call(FM_E_CONTEXT,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))return 0;
 return int(userland::mail()->ret);
}
#else
bool fmp_on(){return false;}
bool fmp_use(){return false;}
void fmp_open(const char*){}
void fmp_refresh(){}
void fmp_blur(){}
void fmp_paint(const Window&){}
void fmp_key(char){}
void fmp_click(const Window&){}
void fmp_wheel(int){}
int fmp_context(const Window&){return 0;}
#endif
