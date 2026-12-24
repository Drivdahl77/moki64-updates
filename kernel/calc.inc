// The Calculator (0.24.0): Basic and Scientific. Included inside namespace gui by
// kernel/desktop.inc, after print.inc. The arithmetic is include/calc.hpp (x87, tested on the
// host in tests/calc.cpp); this file is the window: keys on screen, the keyboard, the display.
extern "C" const uint8_t calc_icon_48[],calc_icon_16[];

enum CalcKind:uint8_t{CK_DIGIT,CK_POINT,CK_OP,CK_FN,CK_EQ,CK_C,CK_CE,CK_BACK,CK_NEG,CK_PCT,CK_LPAR,CK_RPAR,CK_PI,CK_E,CK_EE,CK_MEM};
enum CalcMem:uint8_t{CM_CLEAR,CM_RECALL,CM_ADD,CM_SUB,CM_STORE};
struct CalcKey{const char* label;CalcKind kind;uint8_t arg;const char* fn_name;};
#ifndef MOKI_USERLAND   // 0.66.61: the old built-in Calculator is not in the kernel any more (host tests still build it)
// Basic: 4 columns x 6 rows. Scientific puts 3 more columns on the left.
const CalcKey calc_basic[24]={
 {"%",CK_PCT,0,""},{"CE",CK_CE,0,""},{"C",CK_C,0,""},{"Back",CK_BACK,0,""},
 {"1/x",CK_FN,calc::F_RECIP,"1/"},{"x^2",CK_FN,calc::F_SQUARE,"sqr"},{"sqrt",CK_FN,calc::F_SQRT,"sqrt"},{"/",CK_OP,calc::OP_DIV,""},
 {"7",CK_DIGIT,'7',""},{"8",CK_DIGIT,'8',""},{"9",CK_DIGIT,'9',""},{"x",CK_OP,calc::OP_MUL,""},
 {"4",CK_DIGIT,'4',""},{"5",CK_DIGIT,'5',""},{"6",CK_DIGIT,'6',""},{"-",CK_OP,calc::OP_SUB,""},
 {"1",CK_DIGIT,'1',""},{"2",CK_DIGIT,'2',""},{"3",CK_DIGIT,'3',""},{"+",CK_OP,calc::OP_ADD,""},
 {"+/-",CK_NEG,0,""},{"0",CK_DIGIT,'0',""},{".",CK_POINT,0,""},{"=",CK_EQ,0,""}};
const CalcKey calc_sci[18]={
 {"sin",CK_FN,calc::F_SIN,"sin"},{"cos",CK_FN,calc::F_COS,"cos"},{"tan",CK_FN,calc::F_TAN,"tan"},
 {"asin",CK_FN,calc::F_ASIN,"asin"},{"acos",CK_FN,calc::F_ACOS,"acos"},{"atan",CK_FN,calc::F_ATAN,"atan"},
 {"ln",CK_FN,calc::F_LN,"ln"},{"log",CK_FN,calc::F_LOG,"log"},{"n!",CK_FN,calc::F_FACT,"fact"},
 {"e^x",CK_FN,calc::F_EXP,"exp"},{"10^x",CK_FN,calc::F_EXP10,"10^"},{"x^y",CK_OP,calc::OP_POW,""},
 {"(",CK_LPAR,0,""},{")",CK_RPAR,0,""},{"y root",CK_OP,calc::OP_ROOT,""},
 {"pi",CK_PI,0,""},{"e",CK_E,0,""},{"EE",CK_EE,0,""}};
const CalcKey calc_mem[5]={{"MC",CK_MEM,CM_CLEAR,""},{"MR",CK_MEM,CM_RECALL,""},{"M+",CK_MEM,CM_ADD,""},{"M-",CK_MEM,CM_SUB,""},{"MS",CK_MEM,CM_STORE,""}};
#endif


struct CalcState{
 bool scientific=false,fpu_ready=false;
 bool program=false,prog_in=false;     // 0.64.1: the Calculator is the program running outside the kernel (APP CALC)
 int hover=-1,hover_control=-1;       // key under the pointer: 0-23 basic, 100+ scientific, 200+ memory, 300/301 tabs, 302 Deg/Rad
 char note[80];
};
CalcState cs{};
calc::Calc calc_engine;

constexpr int calc_basic_w=380,calc_sci_w=640,calc_h=600,calc_bar=40,calc_disp=118,calc_memrow=34;
#ifndef MOKI_USERLAND
struct CalcView{int x,y,w,h;int disp_y;int mem_y;int keys_y,keys_h;int cols,rows;int key_w,key_h;};
CalcView calc_view(const Window& w){
 CalcView v{};v.x=w.x+8;v.y=w.y+31;v.w=w.w-16;v.h=w.h-31-8;
 v.disp_y=v.y+calc_bar;v.mem_y=v.disp_y+calc_disp+6;v.keys_y=v.mem_y+calc_memrow+6;
 v.keys_h=w.y+w.h-8-v.keys_y;if(v.keys_h<120)v.keys_h=120;
 v.cols=cs.scientific?7:4;v.rows=6;
 v.key_w=(v.w-(v.cols-1)*4)/v.cols;v.key_h=(v.keys_h-(v.rows-1)*4)/v.rows;
 return v;
}
TuRect calc_key_rect(const CalcView& v,int col,int row){return {v.x+col*(v.key_w+4),v.keys_y+row*(v.key_h+4),v.key_w,v.key_h};}
TuRect calc_tab_rect(const CalcView& v,int i){return {v.x+i*112,v.y+6,108,28};}
TuRect calc_angle_rect(const CalcView& v){return {v.x+v.w-92,v.y+6,92,28};}
TuRect calc_mem_rect(const CalcView& v,int i){const int mw=(v.w-4*4)/5;return {v.x+i*(mw+4),v.mem_y,mw,calc_memrow};}
// The key id under the pointer (see CalcState::hover), or -1.
int calc_key_at(const Window& w){
 const CalcView v=calc_view(w);
 for(int i=0;i<2;++i){const TuRect r=calc_tab_rect(v,i);if(hit(r.x,r.y,r.w,r.h))return 300+i;}
 if(cs.scientific){const TuRect r=calc_angle_rect(v);if(hit(r.x,r.y,r.w,r.h))return 302;}
 for(int i=0;i<5;++i){const TuRect r=calc_mem_rect(v,i);if(hit(r.x,r.y,r.w,r.h))return 200+i;}
 const int extra=cs.scientific?3:0;
 for(int row=0;row<6;++row)for(int col=0;col<v.cols;++col){
  const TuRect r=calc_key_rect(v,col,row);if(!hit(r.x,r.y,r.w,r.h))continue;
  return col<extra?100+row*3+col:row*4+(col-extra);
 }
 return -1;
}
const CalcKey* calc_key_of(int id){
 if(id>=0&&id<24)return &calc_basic[id];
 if(id>=100&&id<118)return &calc_sci[id-100];
 if(id>=200&&id<205)return &calc_mem[id-200];
 return nullptr;
}

// ---- doing things -----------------------------------------------------------------------------
void calc_press(const CalcKey& k){
 auto& c=calc_engine;cs.note[0]=0;
 switch(k.kind){
  case CK_DIGIT:c.digit(char(k.arg));break;
  case CK_POINT:c.point();break;
  case CK_OP:c.op(calc::Op(k.arg));break;
  case CK_FN:c.function(calc::Fn(k.arg),k.fn_name);break;
  case CK_EQ:c.equals();break;
  case CK_C:c.clear_all();break;
  case CK_CE:c.clear_entry();break;
  case CK_BACK:c.backspace();break;
  case CK_NEG:c.negate();break;
  case CK_PCT:c.percent();break;
  case CK_LPAR:c.lparen();break;
  case CK_RPAR:c.rparen();break;
  case CK_PI:c.constant(calc::pi(),"pi");break;
  case CK_E:c.constant(calc::exp(calc::one()),"e");break;
  case CK_EE:c.exponent();break;
  case CK_MEM:
   if(k.arg==CM_CLEAR)c.memory_clear();else if(k.arg==CM_RECALL)c.memory_recall();
   else if(k.arg==CM_STORE)c.memory_store();else c.memory_add(k.arg==CM_SUB);
   break;
 }
 dirty=true;
}
void calc_set_mode(bool sci){
 if(sci==cs.scientific)return;
 cs.scientific=sci;auto& w=windows[calc_window];
 if(!w.max){w.w=sci?calc_sci_w:calc_basic_w;fit(w);}
 log(sci?"CALC: scientific\n":"CALC: basic\n");dirty=true;
}
#endif
void calc_launch(){
 menu=false;auto& w=windows[calc_window];
 if(!cs.fpu_ready){calc::fpu_init_kernel();cs.fpu_ready=true;calc_engine.clear_all();log("CALC: x87 ready\n");}
 if(!w.open){w.open=true;w.hidden=false;if(!w.max){w.w=cs.scientific?calc_sci_w:calc_basic_w;w.h=calc_h;}log("CALC: opened\n");}
 fit(w);focus_window(calc_window);dirty=true;
}
void calc_prog_stop();
void calc_request_close(){if(cs.program)calc_prog_stop();auto& w=windows[calc_window];w.open=false;w.hidden=false;focus_visible_window();log("CALC: closed\n");dirty=true;}
void calc_blur(){if(cs.hover>=0){cs.hover=-1;dirty=true;}}
#ifndef MOKI_USERLAND
void calc_copy(){
 char t[64];const uint32_t n=calc_engine.display(t);
 if(calc_engine.error)return;
 clip_put(calc_window,t,n);copystr(cs.note,"Copied",sizeof cs.note);dirty=true;
}
void calc_paste(){
 if(!clip_has())return;
 char t[48];uint32_t n=0;
 for(uint32_t i=0;i<clip_text_len&&n+1<sizeof t;++i){
  const char ch=clip_text[i];
  if(ch=='\n'||ch=='\r'||ch=='\t')break;
  if(ch==','||ch==' '||ch=='$')continue;               // 1,234.50 and $12 paste as numbers
  t[n++]=ch=='E'?'e':ch;
 }
 t[n]=0;
 calc::X v;
 if(!n||!calc::parse(t,v)){copystr(cs.note,"The clipboard has no number",sizeof cs.note);dirty=true;return;}
 auto& c=calc_engine;if(c.error)c.clear_all();
 char f[40];calc::format(v,f);
 c.constant(v,f);copystr(cs.note,"Pasted",sizeof cs.note);dirty=true;
}

#endif
// ---- 0.64.1: the Calculator as a program outside the kernel ---------------------------------------------
// The program (apps/user/calc_app.cpp) holds the arithmetic and the layout and asks the kernel only to draw boxes
// and text, to use the clipboard, and to change the window's width. Coordinates it uses are inside the window.
#ifdef MOKI_USERLAND
enum ProgEvent:uint64_t{PE_PAINT=1,PE_KEY=2,PE_CLICK=3,PE_HOVER=4,PE_UP=5};
int prog_ox=0,prog_oy=0;bool prog_drawing=false;
struct ProgText{int32_t x,y,size,bold;uint32_t color;int32_t maxw;char text[96];};
tuey::Style prog_style(int size,int bold){return tuey::with_size(bool(bold)?tuey::Style(tuey::default_style|tuey::st_bold):tuey::default_style,uint8_t(size<0?0:size>255?255:size));}
bool prog_text(uint64_t ptr,ProgText& t){if(!userland::from_user(&t,ptr,sizeof t))return false;t.text[sizeof t.text-1]=0;return true;}
// 0.66.9: the window canvas (system call 17). The program draws a picture in its own memory; this copies it into its window,
// clipped to the window, with see-through and blended pixels (include/blit.hpp). The pixels are read straight from the program's memory.
bool prog_blit(uint64_t ptr){
 blit::Request q;uint64_t bytes=0;
 if(!prog_drawing||!userland::from_user(&q,ptr,sizeof q)||!blit::check(q,bytes)||!userland::in_program(q.pixels,bytes))return false;
 blit::copy(buffer,width,height,tu_clip.x,tu_clip.y,tu_clip.w,tu_clip.h,fb->red_mask_shift,fb->green_mask_shift,fb->blue_mask_shift,
            prog_ox+q.x,prog_oy+q.y,q.w,q.h,reinterpret_cast<const uint32_t*>(q.pixels),q.stride);
 return true;
}
// The kernel's side of the program's calls. r[14]=call number, r[9]=rdi r[10]=rsi r[11]=rdx r[5]=r10 r[7]=r8.
bool calc_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if(n==3){                                                                  // box(x,y,w,h,color)
  if(!prog_drawing){r[14]=~0ull;return true;}
  tu_clip_box(prog_ox+int(int32_t(r[9])),prog_oy+int(int32_t(r[10])),int(int32_t(r[11])),int(int32_t(r[5])),uint32_t(r[7]));r[14]=0;return true;}
 if(n==4){                                                                  // text(ptr to ProgText)
  ProgText t;if(!prog_drawing||!prog_text(r[9],t)){r[14]=~0ull;return true;}
  r[14]=uint64_t(tu_text(prog_ox+t.x,prog_oy+t.y,prog_style(t.size,t.bold),t.text,t.color,t.maxw));return true;}
 if(n==5){ProgText t;if(!prog_text(r[9],t)){r[14]=~0ull;return true;}r[14]=uint64_t(tu_text_width(prog_style(t.size,t.bold),t.text));return true;}   // text width
 if(n==6){const tuey::Style st=prog_style(int(r[9]),int(r[10]));r[14]=(uint64_t(unsigned(tfonts.ascent(st)))<<16)|(unsigned(tfonts.descent(st))&0xffffu);return true;}  // ascent<<16 | descent
 if(n==7){char t[64];uint64_t len=r[10]>sizeof t?sizeof t:r[10];if(!userland::from_user(t,r[9],len)){r[14]=~0ull;return true;}clip_put(calc_window,t,uint32_t(len));r[14]=0;return true;}   // clip_put(ptr,len)
 if(n==8){                                                                  // clip_get(ptr,cap) -> bytes
  uint64_t cap=r[10];if(!clip_has()){r[14]=0;return true;}
  uint32_t len=clip_text_len>cap?uint32_t(cap):clip_text_len;if(!userland::in_program(r[9],len)){r[14]=~0ull;return true;}
  uint8_t* d=reinterpret_cast<uint8_t*>(r[9]);for(uint32_t i=0;i<len;++i)d[i]=uint8_t(clip_text[i]);r[14]=len;return true;}
 if(n>=20&&n<=30)return progfs_syscall(r);                              // the file service (kernel/progfs.inc)
 if(n==18){                                                                 // 0.77.0: press_button(x,y,w,h) -> 1 while the mouse holds it down (kernel/press.inc)
  if(!prog_drawing){r[14]=~0ull;return true;}
  r[14]=press_button(prog_ox+int(int32_t(r[9])),prog_oy+int(int32_t(r[10])),int(int32_t(r[11])),int(int32_t(r[5])))?1:0;return true;}
 if(n==17){r[14]=prog_blit(r[9])?0:~0ull;return true;}                     // blit(request): the window canvas
 if(n==9){auto& w=windows[calc_window];if(!w.max){w.w=int(int32_t(r[9]));fit(w);}dirty=true;r[14]=0;return true;}   // set_width(w)
 return false;
}
void calc_prog_stop_window();
bool calc_prog_call(uint64_t type,uint64_t a=0,uint64_t b=0,uint64_t c=0,uint64_t d=0){
 if(!cs.program)return false;
 userland::select(0);
 if(userland::call(type,a,b,c,d))return true;
 cs.program=false;cs.hover=-1;dirty=true;log("CALC: the program stopped; closing the Calculator window\n");calc_prog_stop_window();
 return false;
}
void calc_launch();
void calc_launch_program(){
 userland::select(0);
 if(userland::procs[0].resident&&cs.program){calc_launch();return;}
 if(!cs.fpu_ready){calc::fpu_init_kernel();cs.fpu_ready=true;log("CALC: x87 ready\n");}
 size_t fsize=0;const uint8_t* img=userland::file_image("C:\\APPS\\CALC.APP",fsize);   // 0.65.0: the file in C:\\APPS first
 bool from_file=img!=nullptr;
 if(!img){img=app_calc_start;fsize=size_t(app_calc_end-app_calc_start);}
 if(from_file&&!userland::load(img,fsize)){log("CALC: C:\\APPS\\CALC.APP did not load; using the built-in copy\n");from_file=false;img=app_calc_start;fsize=size_t(app_calc_end-app_calc_start);}
 if(!from_file&&!userland::load(img,fsize)){log("CALC: the program did not load\n");say("THE CALCULATOR PROGRAM DID NOT LOAD. TYPE APP INSTALL, THEN RESTART.\n");return;}   // 0.66.57: the Start menu opens the program; this copy is only the safety net
 log(from_file?"CALCULATOR LOADED FROM C:\\APPS\\CALC.APP\n":"CALCULATOR LOADED FROM THE BUILT-IN COPY\n");
 userland::procs[0].gui_call=&calc_syscall;cs.program=true;cs.prog_in=false;
 log("CALC: running as a program outside the kernel\n");
 calc_launch();
}
uint64_t calc_prog_ret(){userland::select(0);return userland::mail()->ret;}
void calc_prog_stop(){userland::select(0);userland::unload();cs.program=false;cs.hover=-1;}
void calc_prog_stop_window(){auto& w=windows[calc_window];w.open=false;w.hidden=false;focus_visible_window();}
#else
// (host tests: no programs outside the kernel)
enum ProgEvent:uint64_t{PE_PAINT=1,PE_KEY=2,PE_CLICK=3,PE_HOVER=4,PE_UP=5};
bool calc_prog_call(uint64_t,uint64_t=0,uint64_t=0,uint64_t=0,uint64_t=0){return false;}
uint64_t calc_prog_ret(){return 0;}
void calc_prog_stop(){}
void calc_prog_stop_window(){}
void calc_launch_program(){calc_launch();}
int prog_ox=0,prog_oy=0;bool prog_drawing=false;
#endif

// ---- painting ------------------------------------------------------------------------------------
void paint_calc_frame(const Window& w){tu_paint_frame(w,calc_window,"Calculator",calc_icon_16,cs.hover_control);}
#ifndef MOKI_USERLAND
void calc_button(const TuRect& r,const char* text,uint32_t bg,uint32_t ink,bool hot,int size=3){
 const uint32_t face=hot?tu_lerp(bg,0xffffff,1,6):bg;
 tu_clip_box(r.x,r.y,r.w,r.h,face);
 tu_clip_box(r.x,r.y,r.w,1,tu_lerp(face,0xffffff,1,5));tu_clip_box(r.x,r.y+r.h-1,r.w,1,tu_lerp(face,0x000000,1,4));
 const tuey::Style st=tuey::with_size(tuey::default_style,uint8_t(size));
 const int tw=tu_text_width(st,text);
 const int base=r.y+(r.h+tfonts.ascent(st)-tfonts.descent(st))/2;
 tu_text(r.x+(r.w-tw)/2,base,st,text,ink,r.w-4);
}
#endif
void paint_calc(const Window& w){
 if(cs.program){const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};prog_ox=w.x;prog_oy=w.y;prog_drawing=true;calc_prog_call(PE_PAINT,uint64_t(w.w),uint64_t(w.h));prog_drawing=false;tu_clip=saved;if(cs.program)return;}
#ifdef MOKI_USERLAND
 // The program is not running: say so, and draw nothing else.
 tu_clip_box(w.x+1,w.y+31,w.w-2,w.h-32,0x16212a);
 tu_label(w.x+20,w.y+60,"The Calculator program is not running.",0xf3d283,(w.w-40)/10);
 return;
#else
 const CalcView v=calc_view(w);
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};
 // the bar: Basic | Scientific, and Deg/Rad
 for(int i=0;i<2;++i){
  const TuRect r=calc_tab_rect(v,i);const bool on=(i==1)==cs.scientific;
  calc_button(r,i?"Scientific":"Basic",on?0x3d718a:0x2f3e4a,on?0xffffff:0xc5d1d9,cs.hover==300+i,2);
 }
 if(cs.scientific){
  const TuRect r=calc_angle_rect(v);
  calc_button(r,calc_engine.degrees?"Degrees":"Radians",0x2f3e4a,0xf3d283,cs.hover==302,2);
 }
 // the display
 tu_clip_box(v.x,v.disp_y,v.w,calc_disp,0x16212a);
 {
  const tuey::Style small=tuey::with_size(tuey::default_style,2);
  const char* e=calc_engine.expr;int tw=tu_text_width(small,e);
  while(*e&&tw>v.w-24){++e;tw=tu_text_width(small,e);}  // keep the end of a long line in view
  tu_text(v.x+v.w-12-tw,v.disp_y+24,small,e,0x9fb1bd);
  char t[64];calc_engine.display(t);
  int size=7;tuey::Style big=tuey::with_size(tuey::default_style,uint8_t(size));
  while(size>4&&tu_text_width(big,t)>v.w-24){--size;big=tuey::with_size(tuey::default_style,uint8_t(size));}
  const int bw=tu_text_width(big,t);
  tu_text(v.x+v.w-12-bw,v.disp_y+calc_disp-22,big,t,calc_engine.error?0xf5a39a:0xffffff,v.w-24);
  const tuey::Style tag=tuey::with_size(tuey::default_style|tuey::st_bold,1);
  int tx=v.x+10;
  if(calc_engine.has_memory){tu_text(tx,v.disp_y+calc_disp-8,tag,"M",0xf3d283);tx+=20;}
  if(cs.scientific){tu_text(tx,v.disp_y+calc_disp-8,tag,calc_engine.degrees?"DEG":"RAD",0x7fb5d0);tx+=40;}
  int open=0;for(int i=0;i<calc_engine.no;++i)if(calc_engine.ops[i]==calc::OP_LPAREN)++open;
  if(open){char p[16];copystr(p,"( ",sizeof p);char n[8];decimal(unsigned(open),n);append(p,sizeof p,n);tu_text(tx,v.disp_y+calc_disp-8,tag,p,0x7fb5d0);tx+=40;}
  if(cs.note[0])tu_text(tx,v.disp_y+calc_disp-8,tag,cs.note,0x9fe3a6);
 }
 // memory
 for(int i=0;i<5;++i){
  const bool off=(i==CM_CLEAR||i==CM_RECALL)&&!calc_engine.has_memory;
  calc_button(calc_mem_rect(v,i),calc_mem[i].label,0x23303b,off?0x5c6973:0xd5dde3,cs.hover==200+i&&!off,2);
 }
 // keys
 const int extra=cs.scientific?3:0;
 for(int row=0;row<6;++row)for(int col=0;col<v.cols;++col){
  const TuRect r=calc_key_rect(v,col,row);
  if(col<extra){const int id=100+row*3+col;calc_button(r,calc_sci[id-100].label,0x2a3843,0xbcd3e0,cs.hover==id,2);continue;}
  const int id=row*4+(col-extra);const CalcKey& k=calc_basic[id];
  uint32_t bg=0x31424e,ink=0xe9eef2;
  if(k.kind==CK_DIGIT||k.kind==CK_POINT||k.kind==CK_NEG){bg=0x435966;ink=0xffffff;}
  if(k.kind==CK_EQ){bg=0x3d9ad1;ink=0xffffff;}
  if(k.kind==CK_C||k.kind==CK_CE||k.kind==CK_BACK){ink=0xf3d283;}
  calc_button(r,k.label,bg,ink,cs.hover==id,k.kind==CK_DIGIT||k.kind==CK_OP||k.kind==CK_EQ?4:2);
 }
 tu_clip=saved;
#endif
}

// ---- mouse and keyboard -----------------------------------------------------------------------------
bool calc_down=false;   // 0.66.85: the mouse button is held on a Calculator key; the program is told when it lets go
void calc_release(){
 if(!calc_down)return;
 calc_down=false;
 if(cs.program&&calc_prog_call(PE_UP))dirty=true;
}
void calc_click(const Window& w){
 if(cs.program){calc_down=true;if(calc_prog_call(PE_CLICK,uint64_t(pointer_x-w.x),uint64_t(pointer_y-w.y)))dirty=true;return;}
#ifndef MOKI_USERLAND
 const int id=calc_key_at(w);
 if(id==300){calc_set_mode(false);return;}
 if(id==301){calc_set_mode(true);return;}
 if(id==302){calc_engine.degrees=!calc_engine.degrees;dirty=true;return;}
 if(const CalcKey* k=calc_key_of(id))calc_press(*k);
#endif
}
bool calc_hover(){
 const auto& w=windows[calc_window];
 const int ctl=tu_control_under_pointer(calc_window);
 if(cs.program){
  const bool in=w.open&&!w.hidden&&window_at_pointer()==calc_window;bool changed=ctl!=cs.hover_control;cs.hover_control=ctl;
  if(in||cs.prog_in){if(calc_prog_call(PE_HOVER,uint64_t(in?pointer_x-w.x:-1),uint64_t(in?pointer_y-w.y:-1))&&calc_prog_ret())changed=true;}
  cs.prog_in=in;return changed;
 }
#ifdef MOKI_USERLAND
 return false;
#else
 const int now=w.open&&!w.hidden&&window_at_pointer()==calc_window?calc_key_at(w):-1;
 if(now==cs.hover&&ctl==cs.hover_control)return false;
 cs.hover=now;cs.hover_control=ctl;return true;
#endif
}
// Keys: digits . + - * / ^ ( ) % ; Enter or = ; Backspace; Esc clears all; Del clears the entry;
// n changes the sign; e is EE; Ctrl+C copies the result, Ctrl+V pastes a number.
// Scientific letters: s c t sin cos tan, l ln, g log, ! n!, p pi, q x^2, r 1/x, @ square root.
void calc_key(char c){
 if(cs.program){if(calc_prog_call(PE_KEY,uint64_t(uint8_t(c)),key_ctrl?1:0))dirty=true;return;}
#ifndef MOKI_USERLAND
 auto find=[](CalcKind k,uint8_t arg)->const CalcKey*{
  for(const auto& x:calc_basic)if(x.kind==k&&x.arg==arg)return &x;
  for(const auto& x:calc_sci)if(x.kind==k&&x.arg==arg)return &x;
  return nullptr;
 };
 const CalcKey* k=nullptr;
 if(key_ctrl){
  const char l=c>='A'&&c<='Z'?char(c+32):c;
  if(l=='c')calc_copy();else if(l=='v')calc_paste();
  return;
 }
 if(c>='0'&&c<='9')k=find(CK_DIGIT,uint8_t(c));
 else switch(c){
  case '.':case ',':k=find(CK_POINT,0);break;
  case '+':k=find(CK_OP,calc::OP_ADD);break;case '-':k=find(CK_OP,calc::OP_SUB);break;
  case '*':case 'x':case 'X':k=find(CK_OP,calc::OP_MUL);break;case '/':k=find(CK_OP,calc::OP_DIV);break;
  case '^':k=find(CK_OP,calc::OP_POW);break;
  case '(':k=find(CK_LPAR,0);break;case ')':k=find(CK_RPAR,0);break;case '%':k=find(CK_PCT,0);break;
  case '\n':case '=':k=find(CK_EQ,0);break;
  case 8:k=find(CK_BACK,0);break;case 27:k=find(CK_C,0);break;case 7:k=find(CK_CE,0);break;
  case 'n':case 'N':k=find(CK_NEG,0);break;case 'e':case 'E':k=find(CK_EE,0);break;
  case 's':k=find(CK_FN,calc::F_SIN);break;case 'c':k=find(CK_FN,calc::F_COS);break;case 't':k=find(CK_FN,calc::F_TAN);break;
  case 'l':k=find(CK_FN,calc::F_LN);break;case 'g':k=find(CK_FN,calc::F_LOG);break;case '!':k=find(CK_FN,calc::F_FACT);break;
  case 'q':k=find(CK_FN,calc::F_SQUARE);break;case 'r':k=find(CK_FN,calc::F_RECIP);break;case '@':k=find(CK_FN,calc::F_SQRT);break;
  case 'p':case 'P':k=find(CK_PI,0);break;
  default:break;
 }
 if(k)calc_press(*k);
#endif
}
