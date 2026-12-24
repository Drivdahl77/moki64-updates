// MOKI 64 0.64.1: the Calculator as a program outside the kernel. The arithmetic is include/calc.hpp (the same file
// the built-in Calculator uses); the layout and keys are those of kernel/calc.inc. It asks the kernel to draw boxes
// and text. The kernel calls app_event(type,...) for each paint, key, click and pointer move, and the program
// answers by drawing, or by leaving a number in mail()->ret.
#include "sys.h"
#include "../../include/calc.hpp"

extern "C" void* memset(void* p,int v,unsigned long n){unsigned char* b=(unsigned char*)p;for(unsigned long i=0;i<n;++i)b[i]=(unsigned char)v;return p;}
extern "C" void* memcpy(void* d,const void* s,unsigned long n){unsigned char* a=(unsigned char*)d;const unsigned char* b=(const unsigned char*)s;for(unsigned long i=0;i<n;++i)a[i]=b[i];return d;}

enum Ev{PE_PAINT=1,PE_KEY=2,PE_CLICK=3,PE_HOVER=4,PE_UP=5};
// ---- talking to the kernel's drawing ------------------------------------------------------------------
struct UText{int x,y,size,bold;unsigned color;int maxw;char text[96];};
static void box(int x,int y,int w,int h,unsigned rgb){sys5(SYS_BOX,(u64)(unsigned)x,(u64)(unsigned)y,(u64)(unsigned)w,(u64)(unsigned)h,rgb);}
static void copy_text(char* d,const char* s,unsigned cap){unsigned i=0;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;}
static int text(int x,int base,int size,int bold,const char* s,unsigned rgb,int maxw=0){
 UText t;t.x=x;t.y=base;t.size=size;t.bold=bold;t.color=rgb;t.maxw=maxw;copy_text(t.text,s,sizeof t.text);
 return (int)sys3(SYS_TEXT,(u64)&t,0,0);}
static int text_width(int size,int bold,const char* s){UText t;t.x=t.y=0;t.size=size;t.bold=bold;t.color=0;t.maxw=0;copy_text(t.text,s,sizeof t.text);return (int)sys3(SYS_TEXTW,(u64)&t,0,0);}
static void metrics(int size,int bold,int& asc,int& desc){const u64 m=sys3(SYS_METRICS,(u64)size,(u64)bold,0);asc=(int)(m>>16);desc=(int)(m&0xffff);}
static unsigned lerp(unsigned a,unsigned b,int num,int den){
 unsigned out=0;for(int s=16;s>=0;s-=8){const int x=(int)((a>>s)&255),y=(int)((b>>s)&255);out|=(unsigned)(x+(y-x)*num/den)<<s;}return out;}

// ---- the keys (the same tables as kernel/calc.inc) ----------------------------------------------------------
enum CalcKind:unsigned char{CK_DIGIT,CK_POINT,CK_OP,CK_FN,CK_EQ,CK_C,CK_CE,CK_BACK,CK_NEG,CK_PCT,CK_LPAR,CK_RPAR,CK_PI,CK_E,CK_EE,CK_MEM};
enum CalcMem:unsigned char{CM_CLEAR,CM_RECALL,CM_ADD,CM_SUB,CM_STORE};
struct CalcKey{const char* label;CalcKind kind;unsigned char arg;const char* fn_name;};
static const CalcKey calc_basic[24]={
 {"%",CK_PCT,0,""},{"CE",CK_CE,0,""},{"C",CK_C,0,""},{"Back",CK_BACK,0,""},
 {"1/x",CK_FN,calc::F_RECIP,"1/"},{"x^2",CK_FN,calc::F_SQUARE,"sqr"},{"sqrt",CK_FN,calc::F_SQRT,"sqrt"},{"/",CK_OP,calc::OP_DIV,""},
 {"7",CK_DIGIT,'7',""},{"8",CK_DIGIT,'8',""},{"9",CK_DIGIT,'9',""},{"x",CK_OP,calc::OP_MUL,""},
 {"4",CK_DIGIT,'4',""},{"5",CK_DIGIT,'5',""},{"6",CK_DIGIT,'6',""},{"-",CK_OP,calc::OP_SUB,""},
 {"1",CK_DIGIT,'1',""},{"2",CK_DIGIT,'2',""},{"3",CK_DIGIT,'3',""},{"+",CK_OP,calc::OP_ADD,""},
 {"+/-",CK_NEG,0,""},{"0",CK_DIGIT,'0',""},{".",CK_POINT,0,""},{"=",CK_EQ,0,""}};
static const CalcKey calc_sci[18]={
 {"sin",CK_FN,calc::F_SIN,"sin"},{"cos",CK_FN,calc::F_COS,"cos"},{"tan",CK_FN,calc::F_TAN,"tan"},
 {"asin",CK_FN,calc::F_ASIN,"asin"},{"acos",CK_FN,calc::F_ACOS,"acos"},{"atan",CK_FN,calc::F_ATAN,"atan"},
 {"ln",CK_FN,calc::F_LN,"ln"},{"log",CK_FN,calc::F_LOG,"log"},{"n!",CK_FN,calc::F_FACT,"fact"},
 {"e^x",CK_FN,calc::F_EXP,"exp"},{"10^x",CK_FN,calc::F_EXP10,"10^"},{"x^y",CK_OP,calc::OP_POW,""},
 {"(",CK_LPAR,0,""},{")",CK_RPAR,0,""},{"y root",CK_OP,calc::OP_ROOT,""},
 {"pi",CK_PI,0,""},{"e",CK_E,0,""},{"EE",CK_EE,0,""}};
static const CalcKey calc_mem[5]={{"MC",CK_MEM,CM_CLEAR,""},{"MR",CK_MEM,CM_RECALL,""},{"M+",CK_MEM,CM_ADD,""},{"M-",CK_MEM,CM_SUB,""},{"MS",CK_MEM,CM_STORE,""}};

static bool scientific=false,started=false;
static int hover=-1;
static char note[80];
static calc::Calc engine;

constexpr int basic_w=380,sci_w=640,calc_bar=40,calc_disp=118,calc_memrow=34;
struct Rect{int x,y,w,h;};
struct View{int x,y,w,h,disp_y,mem_y,keys_y,keys_h,cols,rows,key_w,key_h;};
static View view(int ww,int wh){            // coordinates inside the window (its top left is 0,0)
 View v{};v.x=8;v.y=31;v.w=ww-16;v.h=wh-31-8;
 v.disp_y=v.y+calc_bar;v.mem_y=v.disp_y+calc_disp+6;v.keys_y=v.mem_y+calc_memrow+6;
 v.keys_h=wh-8-v.keys_y;if(v.keys_h<120)v.keys_h=120;
 v.cols=scientific?7:4;v.rows=6;
 v.key_w=(v.w-(v.cols-1)*4)/v.cols;v.key_h=(v.keys_h-(v.rows-1)*4)/v.rows;
 return v;
}
static Rect key_rect(const View& v,int col,int row){return {v.x+col*(v.key_w+4),v.keys_y+row*(v.key_h+4),v.key_w,v.key_h};}
static Rect tab_rect(const View& v,int i){return {v.x+i*112,v.y+6,108,28};}
static Rect angle_rect(const View& v){return {v.x+v.w-92,v.y+6,92,28};}
static Rect mem_rect(const View& v,int i){const int mw=(v.w-4*4)/5;return {v.x+i*(mw+4),v.mem_y,mw,calc_memrow};}
static bool inside(const Rect& r,int x,int y){return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
static int win_w=basic_w,win_h=600;

static int key_at(int px,int py){
 const View v=view(win_w,win_h);
 for(int i=0;i<2;++i)if(inside(tab_rect(v,i),px,py))return 300+i;
 if(scientific&&inside(angle_rect(v),px,py))return 302;
 for(int i=0;i<5;++i)if(inside(mem_rect(v,i),px,py))return 200+i;
 const int extra=scientific?3:0;
 for(int row=0;row<6;++row)for(int col=0;col<v.cols;++col){
  if(!inside(key_rect(v,col,row),px,py))continue;
  return col<extra?100+row*3+col:row*4+(col-extra);
 }
 return -1;
}
static const CalcKey* key_of(int id){
 if(id>=0&&id<24)return &calc_basic[id];
 if(id>=100&&id<118)return &calc_sci[id-100];
 if(id>=200&&id<205)return &calc_mem[id-200];
 return nullptr;
}
static void press(const CalcKey& k){
 auto& c=engine;note[0]=0;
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
}
static void set_mode(bool sci){
 if(sci==scientific)return;
 scientific=sci;win_w=sci?sci_w:basic_w;
 sys3(SYS_SET_WIDTH,(u64)win_w,0,0);
}
static void copy_result(){
 char t[64];const unsigned n=engine.display(t);
 if(engine.error)return;
 sys3(SYS_CLIP_PUT,(u64)t,n,0);copy_text(note,"Copied",sizeof note);
}
static void paste_number(){
 char raw[64];const u64 got=sys3(SYS_CLIP_GET,(u64)raw,sizeof raw-1,0);
 if(got==0||got>sizeof raw){copy_text(note,"The clipboard has no number",sizeof note);return;}
 char t[48];unsigned n=0;
 for(u64 i=0;i<got&&n+1<sizeof t;++i){
  const char ch=raw[i];
  if(ch=='\n'||ch=='\r'||ch=='\t')break;
  if(ch==','||ch==' '||ch=='$')continue;
  t[n++]=ch=='E'?'e':ch;
 }
 t[n]=0;
 calc::X val;
 if(!n||!calc::parse(t,val)){copy_text(note,"The clipboard has no number",sizeof note);return;}
 if(engine.error)engine.clear_all();
 char f[40];calc::format(val,f);
 engine.constant(val,f);copy_text(note,"Pasted",sizeof note);
}

// ---- painting ------------------------------------------------------------------------------------------------
static int down_x=-1,down_y=-1;   // 0.66.85: where the mouse button is held down (-1: not held)
static void button(const Rect& r,const char* label,unsigned bg,unsigned ink,bool hot,int size){
 const bool in=down_x>=r.x&&down_x<r.x+r.w&&down_y>=r.y&&down_y<r.y+r.h;
 const unsigned face=in?lerp(bg,0x000000,1,5):hot?lerp(bg,0xffffff,1,6):bg;
 box(r.x,r.y,r.w,r.h,face);
 if(in){box(r.x,r.y,r.w,2,lerp(face,0x000000,1,2));box(r.x,r.y,2,r.h,lerp(face,0x000000,1,2));box(r.x+2,r.y+r.h-1,r.w-2,1,lerp(face,0xffffff,1,8));}   // pressed in: dark rim on top and left
 else{box(r.x,r.y,r.w,1,lerp(face,0xffffff,1,5));box(r.x,r.y+r.h-1,r.w,1,lerp(face,0x000000,1,4));}
 const int tw=text_width(size,0,label);int asc,desc;metrics(size,0,asc,desc);
 const int base=r.y+(r.h+asc-desc)/2+(in?1:0);
 text(r.x+(r.w-tw)/2+(in?1:0),base,size,0,label,ink,r.w-4);
}
static void decimal(unsigned v,char* out){char d[12];int n=0;if(!v)d[n++]='0';while(v){d[n++]=char('0'+v%10);v/=10;}int k=0;while(n)out[k++]=d[--n];out[k]=0;}
static void paint(){
 const View v=view(win_w,win_h);
 for(int i=0;i<2;++i){
  const Rect r=tab_rect(v,i);const bool on=(i==1)==scientific;
  button(r,i?"Scientific":"Basic",on?0x3d718a:0x2f3e4a,on?0xffffff:0xc5d1d9,hover==300+i,2);
 }
 if(scientific)button(angle_rect(v),engine.degrees?"Degrees":"Radians",0x2f3e4a,0xf3d283,hover==302,2);
 box(v.x,v.disp_y,v.w,calc_disp,0x16212a);
 {
  const char* e=engine.expr;int tw=text_width(2,0,e);
  while(*e&&tw>v.w-24){++e;tw=text_width(2,0,e);}
  text(v.x+v.w-12-tw,v.disp_y+24,2,0,e,0x9fb1bd);
  char t[64];engine.display(t);
  int size=7;while(size>4&&text_width(size,0,t)>v.w-24)--size;
  const int bw=text_width(size,0,t);
  text(v.x+v.w-12-bw,v.disp_y+calc_disp-22,size,0,t,engine.error?0xf5a39a:0xffffff,v.w-24);
  int tx=v.x+10;
  if(engine.has_memory){text(tx,v.disp_y+calc_disp-8,1,1,"M",0xf3d283);tx+=20;}
  if(scientific){text(tx,v.disp_y+calc_disp-8,1,1,engine.degrees?"DEG":"RAD",0x7fb5d0);tx+=40;}
  int open=0;for(int i=0;i<engine.no;++i)if(engine.ops[i]==calc::OP_LPAREN)++open;
  if(open){char p[16];p[0]='(';p[1]=' ';decimal((unsigned)open,p+2);text(tx,v.disp_y+calc_disp-8,1,1,p,0x7fb5d0);tx+=40;}
  if(note[0])text(tx,v.disp_y+calc_disp-8,1,1,note,0x9fe3a6);
 }
 for(int i=0;i<5;++i){
  const bool off=(i==CM_CLEAR||i==CM_RECALL)&&!engine.has_memory;
  button(mem_rect(v,i),calc_mem[i].label,0x23303b,off?0x5c6973:0xd5dde3,hover==200+i&&!off,2);
 }
 const int extra=scientific?3:0;
 for(int row=0;row<6;++row)for(int col=0;col<v.cols;++col){
  const Rect r=key_rect(v,col,row);
  if(col<extra){const int id=100+row*3+col;button(r,calc_sci[id-100].label,0x2a3843,0xbcd3e0,hover==id,2);continue;}
  const int id=row*4+(col-extra);const CalcKey& k=calc_basic[id];
  unsigned bg=0x31424e,ink=0xe9eef2;
  if(k.kind==CK_DIGIT||k.kind==CK_POINT||k.kind==CK_NEG){bg=0x435966;ink=0xffffff;}
  if(k.kind==CK_EQ){bg=0x3d9ad1;ink=0xffffff;}
  if(k.kind==CK_C||k.kind==CK_CE||k.kind==CK_BACK)ink=0xf3d283;
  button(r,k.label,bg,ink,hover==id,k.kind==CK_DIGIT||k.kind==CK_OP||k.kind==CK_EQ?4:2);
 }
}
static void on_click(int x,int y){
 const int id=key_at(x,y);
 if(id==300){set_mode(false);return;}
 if(id==301){set_mode(true);return;}
 if(id==302){engine.degrees=!engine.degrees;return;}
 if(const CalcKey* k=key_of(id))press(*k);
}
static const CalcKey* find(CalcKind k,unsigned char arg){
 for(const auto& x:calc_basic)if(x.kind==k&&x.arg==arg)return &x;
 for(const auto& x:calc_sci)if(x.kind==k&&x.arg==arg)return &x;
 return nullptr;
}
static void on_key(char c,bool ctrl){
 const CalcKey* k=nullptr;
 if(ctrl){const char l=c>='A'&&c<='Z'?char(c+32):c;if(l=='c')copy_result();else if(l=='v')paste_number();return;}
 if(c>='0'&&c<='9')k=find(CK_DIGIT,(unsigned char)c);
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
 if(k)press(*k);
}

extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;engine.clear_all();note[0]=0;}
 switch(m->type){
  case PE_PAINT:win_w=(int)m->a;win_h=(int)m->b;paint();break;
  case PE_KEY:on_key((char)m->a,m->b!=0);break;
  case PE_CLICK:down_x=(int)(long)m->a;down_y=(int)(long)m->b;m->ret=1;on_click((int)(long)m->a,(int)(long)m->b);break;
  case PE_UP:down_x=down_y=-1;break;
  case PE_HOVER:{const int now=(long)m->a<0?-1:key_at((int)(long)m->a,(int)(long)m->b);m->ret=now!=hover;hover=now;break;}
 }
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
}
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
