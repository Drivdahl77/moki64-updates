// MOKI 64 0.66.48: the Console as a program outside the kernel (apps/user/console_app.cpp, installed as C:\APPS\CONSOLE.APP; the
// fourteenth program slot). The program types the command line, remembers where it is in the history, scrolls and draws the window.
// The commands themselves still run in the kernel (the command parser is the kernel's own), and their words are kept in the
// scrolling text of kernel/console_window.inc. A command never runs inside the program's call: the program hands the line over (call 97),
// returns, and this host runs it, so a command that starts other programs is safe.
//   97 con_submit(line,len,overflow)   the line to run (up to 1023 characters)
//   98 con_fetch(k,buf)                the k-th line from the bottom (0 = the one the prompt is on): its characters at buf[0..], their colours at buf[256..];
//                                      bit 7 of a character = bold. Returns the length, or ~0 past the top. buf needs 512 bytes
//   99 con_info(u32[4])                lines kept, command running (1 or 0), lines in the history, 0
//  100 con_row(x,y,chars,tints,n)      draw n console characters (10 x 20 pixels each) at x,y in the window
//  102 con_copy(text,len)           the text marked with the mouse goes to the clipboard
//  101 con_history(i,buf,cap)          the i-th remembered command; returns its length or ~0
// Included inside namespace gui by kernel/desktop.inc, after spp.inc.
#ifdef MOKI_USERLAND
struct ConHost{bool program=false,failed=false,capture=false;int lx=-9999,ly=-9999;};
ConHost conh;
enum ConEv:uint64_t{CO_E_PAINT=1,CO_E_KEY=2,CO_E_DOWN=5,CO_E_MOVE=6,CO_E_UP=7,CO_E_WHEEL=8,CO_E_PASTE=12,CO_E_OPEN=9};
constexpr unsigned conp_slot=13;
char conp_line[wc_input_max+2];bool conp_pending=false,conp_overflow=false;
bool conp_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==10){r[14]=timer_ticks;return true;}
 if(n==13||n==14){r[14]=0;return true;}
 if(n==97){
  const uint64_t len=r[10];if(len>wc_input_max||!userland::from_user(conp_line,r[9],len)){r[14]=~0ull;return true;}
  conp_line[len]=0;conp_overflow=r[11]!=0;conp_pending=true;r[14]=0;return true;}
 if(n==98){
  if(!userland::in_program(r[10],512)){r[14]=~0ull;return true;}
  if(r[9]>=wc_count){r[14]=~0ull;return true;}
  const unsigned idx=(wc_last+wc_lines-unsigned(r[9]))%wc_lines;const unsigned len=wc_len[idx];
  uint8_t* d=reinterpret_cast<uint8_t*>(r[10]);
  for(unsigned i=0;i<len&&i<wc_width;++i){d[i]=uint8_t(wc_text[idx][i]);d[256+i]=wc_tint[idx][i];}
  r[14]=len<wc_width?len:wc_width;return true;}
 if(n==99){
  if(!userland::in_program(r[9],16)||(r[9]&3)){r[14]=~0ull;return true;}
  uint32_t* o=reinterpret_cast<uint32_t*>(r[9]);o[0]=wc_count;o[1]=wc_busy?1u:0u;o[2]=history_count;o[3]=0;r[14]=0;return true;}
 if(n==100){
  const uint64_t cnt=r[7];
  if(!prog_drawing||cnt>2048||!userland::in_program(r[11],cnt)||!userland::in_program(r[5],cnt)){r[14]=~0ull;return true;}
  const uint8_t* c=reinterpret_cast<const uint8_t*>(r[11]);const uint8_t* t=reinterpret_cast<const uint8_t*>(r[5]);
  const int x=prog_ox+int(int32_t(r[9])),y=prog_oy+int(int32_t(r[10]));
  for(uint64_t i=0;i<cnt;++i){const unsigned code=c[i]&0x7f;if(code!=' ')tu_glyph(x+int(i)*10,y,code,c[i]&0x80?0xffffff:console_tint_rgb(t[i],0xb8bcc0));}
  r[14]=0;return true;}
 if(n==102){const uint64_t len=r[10]>clip_text_max?clip_text_max:r[10];if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}clip_put(-1,reinterpret_cast<const char*>(r[9]),uint32_t(len));r[14]=0;return true;}
 if(n==101){
  const uint64_t cap=r[11];if(cap<2||!userland::in_program(r[10],cap)||r[9]>=history_count){r[14]=~0ull;return true;}
  char* d=reinterpret_cast<char*>(r[10]);const char* s=history_lines[r[9]];uint64_t k=0;
  while(s[k]&&k+1<cap){d[k]=s[k];++k;}d[k]=0;r[14]=k;return true;}
 return false;
}
bool conp_gui_call(uint64_t* r){
 if(conp_syscall(r))return true;
 const uint64_t n=r[14];
 if(n==3)return calc_syscall(r);
 return false;
}
bool conp_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0){
 if(!conh.program||userland::running)return false;   // a command that runs a program is busy: nothing to draw until it ends
 userland::select(conp_slot);
 if(!userland::call(type,a,b,c)){
  log("CONSOLE: the program stopped\n");
  conh.program=false;conh.failed=true;dirty=true;return false;
 }
 return true;
}
bool conp_load(){
 userland::select(conp_slot);
 if(conh.program&&userland::procs[conp_slot].resident)return true;
 conh.program=false;
 size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\CONSOLE.APP",fsize);bool from_file=img!=nullptr;
 if(!img){img=app_console_start;fsize=size_t(app_console_end-app_console_start);}
 if(from_file&&!userland::load(img,fsize)){log("CONSOLE: C:\\APPS\\CONSOLE.APP did not load; using the built-in copy\n");from_file=false;img=app_console_start;fsize=size_t(app_console_end-app_console_start);}
 if(!from_file&&!userland::load(img,fsize))return false;
 log(from_file?"CONSOLE PROGRAM LOADED FROM C:\\APPS\\CONSOLE.APP\n":"CONSOLE PROGRAM LOADED FROM THE BUILT-IN COPY (TYPE APP INSTALL TO PUT IT IN C:\\APPS)\n");
 userland::procs[conp_slot].gui_call=&conp_gui_call;conh.program=true;
 return true;
}
bool conp_use(){
 if(conh.program)return true;
 if(conh.failed)return false;
 if(!conp_load()){conh.failed=true;return false;}
 return true;
}
void conp_paint(const Window& w){
 if(!conp_use()||userland::running){
  box(w.x+4,w.y+34,w.w-8,w.h-38,0x000000);
  if(!conh.program)tu_label(w.x+14,w.y+44,"The Console program could not start.",0xffd7d0,(w.w-28)/10);
  return;
 }
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;
 conp_call(CO_E_PAINT,uint64_t(w.w),uint64_t(w.h),focus==console_window?1u:0u);
 prog_drawing=false;tu_clip=saved;
}
void conp_key(char c){
 if(!conp_use())return;
 if(key_ctrl&&(c=='v'||c=='V')){                               // 0.76.0: Ctrl+V types what is on the clipboard (one line; Enter runs it)
  userland::select(conp_slot);if(userland::busy()||!clip_has())return;
  char* where=reinterpret_cast<char*>(userland::cur->mail_addr+0x400);const uint32_t n=clip_text_len<1000?clip_text_len:1000;for(uint32_t i=0;i<n;++i)where[i]=clip_text[i];where[n]=0;
  conp_call(CO_E_PASTE);dirty=true;return;}
 conp_pending=false;
 conp_call(CO_E_KEY,uint64_t(uint8_t(c)),0);dirty=true;
 if(conp_pending){conp_pending=false;char line[wc_input_max+2];jfs::copy(line,conp_line,jfs::length(conp_line)+1);wc_run_line(line,conp_overflow);}
}
void conp_press(const Window& w){
 if(!conp_use())return;
 conh.capture=true;conh.lx=pointer_x;conh.ly=pointer_y;
 if(conp_call(CO_E_DOWN,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;else conh.capture=false;
}
bool conp_mouse_active(){return conh.capture;}
void conp_mouse(bool held){
 auto& w=windows[console_window];if(!w.open){conh.capture=false;return;}
 if(held&&pointer_x==conh.lx&&pointer_y==conh.ly)return;
 conh.lx=pointer_x;conh.ly=pointer_y;if(!held)conh.capture=false;
 if(conp_call(held?CO_E_MOVE:CO_E_UP,uint64_t(int64_t(pointer_x-w.x)),uint64_t(int64_t(pointer_y-w.y))))dirty=true;
}
void conp_wheel(int ticks){if(conp_use())conp_call(CO_E_WHEEL,uint64_t(int64_t(ticks)));dirty=true;}
#else
bool conp_use(){return false;}
void conp_paint(const Window&){}
void conp_key(char){}
void conp_press(const Window&){}
bool conp_mouse_active(){return false;}
void conp_mouse(bool){}
void conp_wheel(int){}
#endif
