// MOKI 64 0.66.1: the window for Edit, the text editor. Edit itself is a program outside the kernel
// (apps/user/edit_app.cpp, installed as C:\APPS\EDIT.APP; the fourth program slot). This file only gives it a window,
// passes on keys and the mouse, and answers its file calls (open and save on drive C:).
// Included inside namespace gui by kernel/desktop.inc, after game.inc.
#ifdef MOKI_USERLAND
struct EditHost{bool program=false,capture=false,quit=false;int hover_control=-1;int lx=-9999,ly=-9999;char title[160]="Edit";char err[120]={0};};
EditHost eh;
enum EditEv:uint64_t{EE_DOWN=5,EE_MOVE=6,EE_UP=7,EE_WHEEL=8,EE_OPEN=9,EE_CLOSE=10};
constexpr uint64_t edit_path_offset=0x800;                 // where the file to open is left for the program (inside its mail page)
struct EditMono{int32_t x,y;uint32_t color;int32_t len;char text[200];};
// Turns a typed name into a full path, so a later CD in the Console cannot move the file.
void edit_full_path(const char* in,char* out,unsigned cap){
 const bool absolute=in[0]=='\\'||in[0]=='/'||(in[0]&&in[1]==':');
 if(absolute){copystr(out,in,cap);return;}
 char base[400];base[0]=0;
 if(!filesystem.path(filesystem.cwd,base,sizeof base))base[0]=0;
 copystr(out,base,cap);
 unsigned n=0;while(out[n])++n;
 if(n&&out[n-1]!='\\'&&n+1<cap){out[n++]='\\';out[n]=0;}
 tu_cat(out,cap,in);
}
void edit_set_err(const char* s){copystr(eh.err,s?s:"",sizeof eh.err);}
// The program's path buffer is 512 bytes; the kernel writes the full path back into it.
bool edit_path_arg(uint64_t ptr,char (&out)[512]){
 if(!userland::from_user(out,ptr,sizeof out))return false;
 out[sizeof out-1]=0;
 char full[512];edit_full_path(out,full,sizeof full);copystr(out,full,sizeof out);
 uint8_t* back=reinterpret_cast<uint8_t*>(ptr);for(unsigned i=0;i<sizeof out;++i)back[i]=uint8_t(out[i]);
 return true;
}
bool edit_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==7){const uint64_t len=r[10]>32768?32768:r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}clip_put(edit_window,reinterpret_cast<const char*>(r[9]),uint32_t(len));r[14]=0;return true;}   // clip_put(ptr,len), longer than the Calculator's
 if((n>=3&&n<=8)||n==17||n==18||(n>=20&&n<=30))return calc_syscall(r);                         // box, text, widths, clipboard get, the window canvas
 if(n==15){                                                                // mono(ptr to EditMono): 10 x 20 cells
  EditMono m;if(!prog_drawing||!userland::from_user(&m,r[9],sizeof m)){r[14]=~0ull;return true;}
  m.text[sizeof m.text-1]=0;
  for(int i=0;i<m.len&&i<int(sizeof m.text)-1;++i)if(m.text[i]!=' ')tu_glyph(prog_ox+m.x+i*10,prog_oy+m.y,uint8_t(m.text[i]),m.color);
  r[14]=0;return true;}
 if(n==11){                                                                // file_read(path,buf,cap) -> size, ~1 missing, ~2 too big, ~0 other
  char path[512];if(!edit_path_arg(r[9],path)){r[14]=~0ull;return true;}
  edit_set_err("");
  if(is_b_path(path)){edit_set_err("Edit works on drive C: for now.");r[14]=~0ull;return true;}
  if(!filesystem.mounted){edit_set_err("Drive C is not mounted.");r[14]=~0ull;return true;}
  const int id=filesystem.resolve(path);
  if(id<0){r[14]=~1ull;return true;}
  if(filesystem.entries()[id].kind!=1){edit_set_err("That is a folder, not a file.");r[14]=~0ull;return true;}
  const uint64_t size=filesystem.entries()[id].size,cap=r[11];
  if(size>cap){r[14]=~2ull;return true;}
  uint8_t* d=reinterpret_cast<uint8_t*>(r[10]);
  if(!userland::in_program(r[10],size)||cap>userland::cur->limit){r[14]=~0ull;return true;}
  for(uint64_t at=0;at<size;){const unsigned c=unsigned(size-at<4096?size-at:4096);if(!filesystem.read_at(unsigned(id),at,d+at,c)){edit_set_err(filesystem.error);r[14]=~0ull;return true;}at+=c;}
  r[14]=size;return true;}
 if(n==12){                                                                // file_write(path,buf,len) -> 0 or ~0
  char path[512];if(!edit_path_arg(r[9],path)){r[14]=~0ull;return true;}
  edit_set_err("");
  if(is_b_path(path)){edit_set_err("Edit saves to drive C: for now.");r[14]=~0ull;return true;}
  if(!filesystem.mounted||!userland::in_program(r[10],r[11])){r[14]=~0ull;return true;}
  if(!filesystem.store_text(path,reinterpret_cast<const void*>(r[10]),size_t(r[11]))){edit_set_err(filesystem.error?filesystem.error:"Could not save.");r[14]=~0ull;return true;}
  log("EDIT: saved a file\n");r[14]=0;return true;}
 if(n==13){eh.quit=true;r[14]=0;return true;}                              // quit: the program is done and the window closes
 if(n==14){char t[160];uint64_t len=r[10]>sizeof t-1?sizeof t-1:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}t[len]=0;copystr(eh.title,t,sizeof eh.title);dirty=true;r[14]=0;return true;}
 if(n==16){uint64_t cap=r[10];if(cap==0||!userland::in_program(r[9],cap)){r[14]=~0ull;return true;}char* d=reinterpret_cast<char*>(r[9]);uint64_t i=0;for(;eh.err[i]&&i+1<cap;++i)d[i]=eh.err[i];d[i]=0;r[14]=i;return true;}
 return false;
}
void edit_close_now(){
 if(eh.program){userland::select(3);userland::unload();eh.program=false;}
 eh.quit=false;eh.capture=false;copystr(eh.title,"Edit",sizeof eh.title);
 auto& w=windows[edit_window];w.open=false;w.hidden=false;focus_visible_window();log("EDIT: closed\n");dirty=true;
}
bool edit_prog_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!eh.program)return false;
 userland::select(3);
 const bool alive=userland::call(type,a,b,c);
 if(alive&&!eh.quit)return true;
 if(!alive)log("EDIT: the program stopped\n");
 edit_close_now();return false;
}
// Starts Edit (loading C:\APPS\EDIT.APP, else the copy built into the kernel) and opens `path`, or an empty page.
bool edit_launch(const char* path){
 userland::select(3);
 auto& w=windows[edit_window];
 if(eh.program&&userland::busy()){say("EDIT IS STILL WORKING ON SOMETHING. TRY AGAIN WHEN IT IS DONE.\n");return false;}   // 0.72.0
 if(!(eh.program&&userland::procs[3].resident)){
  eh.program=false;
  size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\EDIT.APP",fsize);bool from_file=img!=nullptr;
  if(!img){img=app_edit_start;fsize=size_t(app_edit_end-app_edit_start);}
  if(from_file&&!userland::load(img,fsize)){log("EDIT: C:\\APPS\\EDIT.APP did not load; using the built-in copy\n");from_file=false;img=app_edit_start;fsize=size_t(app_edit_end-app_edit_start);}
  if(!from_file&&!userland::load(img,fsize))return false;
  say(from_file?"EDIT LOADED FROM C:\\APPS\\EDIT.APP\n":"EDIT LOADED FROM THE BUILT-IN COPY (TYPE APP INSTALL TO PUT IT IN C:\\APPS)\n");
  userland::procs[3].gui_call=&edit_syscall;eh.program=true;eh.quit=false;eh.capture=false;copystr(eh.title,"Edit",sizeof eh.title);
 }
 char* where=reinterpret_cast<char*>(userland::cur->mail_addr+edit_path_offset);
 if(path&&path[0]){char full[512];edit_full_path(path,full,sizeof full);copystr(where,full,512);}else where[0]=0;
 if(!w.open){w.open=true;w.hidden=false;if(!w.max){w.w=800;w.h=600;}}
 menu=false;fit(w);focus_window(edit_window);dirty=true;
 {userland::Whole now;if(!edit_prog_call(EE_OPEN))return false;}
 userland::select(3);
 if(userland::mail()->ret==0){say("EDIT ALREADY HAS UNSAVED CHANGES. SAVE OR CLOSE IT FIRST.\n");return false;}
 return true;
}
void edit_request_close(){
 if(!eh.program){edit_close_now();return;}
 edit_prog_call(EE_CLOSE);dirty=true;
}
void paint_edit_frame(const Window& w){tu_paint_frame(w,edit_window,eh.title,tuey_icon_16,eh.hover_control);}
void paint_edit(const Window& w){
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 edit_prog_call(PE_PAINT,uint64_t(w.w),uint64_t(w.h));
 prog_drawing=false;tu_clip=saved;
}
void edit_key(char c){
 const uint64_t mods=(key_ctrl?1u:0u)|(key_alt?2u:0u)|(key_shift?4u:0u);
 if(edit_prog_call(PE_KEY,uint64_t(uint8_t(c)),mods))dirty=true;
}
void edit_press(const Window& w){
 eh.capture=true;eh.lx=pointer_x;eh.ly=pointer_y;
 if(edit_prog_call(EE_DOWN,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y)),key_shift?4u:0u))dirty=true;else eh.capture=false;
}
bool edit_mouse_active(){return eh.capture;}
void edit_mouse(bool held){
 auto& w=windows[edit_window];
 if(!eh.program||!w.open){eh.capture=false;return;}
 if(held){
  if(pointer_x==eh.lx&&pointer_y==eh.ly)return;
  eh.lx=pointer_x;eh.ly=pointer_y;
  if(edit_prog_call(EE_MOVE,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;else eh.capture=false;
  return;
 }
 eh.capture=false;
 if(edit_prog_call(EE_UP,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;
}
void edit_wheel(int ticks){
 auto& w=windows[edit_window];
 if(!eh.program||focus!=edit_window||!w.open||w.hidden||menu||file_menu||file_dialog!=FileDialog::None)return;
 if(window_at_pointer()!=edit_window)return;
 if(edit_prog_call(EE_WHEEL,uint64_t(int64_t(ticks))))dirty=true;
}
bool edit_hover(){const int ctl=tu_control_under_pointer(edit_window);const bool changed=ctl!=eh.hover_control;eh.hover_control=ctl;return changed;}
#else
bool edit_launch(const char*){return false;}
void edit_request_close(){}
void paint_edit_frame(const Window&){}
void paint_edit(const Window&){}
void edit_key(char){}
void edit_press(const Window&){}
bool edit_mouse_active(){return false;}
void edit_mouse(bool){}
void edit_wheel(int){}
bool edit_hover(){return false;}
#endif
