// MOKI 64 0.66.1: Edit, the text editor, as a program outside the kernel (C:\APPS\EDIT.APP).
// The text and its undo history are include/editbuf.hpp (the same file the host tests check). This program draws
// through the kernel's box and text calls, reads and saves files with two more calls, and is told about keys and
// the mouse by events in its mail page.
#define EDT_CAP 131072u
#define EDT_LOG 131072u
#define EDT_OPS 4096u
#include "sys.h"
#include "../../include/editbuf.hpp"

#ifndef HOST_SHIM
extern "C" void* memset(void* p,int v,unsigned long n){unsigned char* b=(unsigned char*)p;for(unsigned long i=0;i<n;++i)b[i]=(unsigned char)v;return p;}
extern "C" void* memcpy(void* d,const void* s,unsigned long n){unsigned char* a=(unsigned char*)d;const unsigned char* b=(const unsigned char*)s;for(unsigned long i=0;i<n;++i)a[i]=b[i];return d;}
#endif

enum Ev{PE_PAINT=1,PE_KEY=2,PE_CLICK=3,PE_HOVER=4,PE_DOWN=5,PE_MOVE=6,PE_UP=7,PE_WHEEL=8,PE_OPEN=9,PE_CLOSE=10};
constexpr u64 PATH_AT_OFFSET=0x800;           // the kernel leaves the file to open here, inside the mail page
#ifdef HOST_SHIM
extern char host_path[1024];
#define OPEN_PATH ((const char*)host_path)
#else
#define OPEN_PATH ((const char*)(MAIL_ADDR+PATH_AT_OFFSET))
#endif
struct UText{int x,y,size,bold;unsigned color;int maxw;char text[96];};
struct UMono{int x,y;unsigned color;int len;char text[200];};
static void box(int x,int y,int w,int h,unsigned rgb){if(w>0&&h>0)sys5(SYS_BOX,(u64)(unsigned)x,(u64)(unsigned)y,(u64)(unsigned)w,(u64)(unsigned)h,rgb);}
static unsigned slen(const char* s){unsigned n=0;while(s[n])++n;return n;}
static void scopy(char* d,const char* s,unsigned cap){unsigned i=0;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;}
static void scat(char* d,const char* s,unsigned cap){unsigned n=slen(d);scopy(d+n,s,cap-n);}
static void ncat(char* d,unsigned v,unsigned cap){char t[12];int n=0;if(!v)t[n++]='0';while(v&&n<11){t[n++]=(char)('0'+v%10);v/=10;}char o[12];int k=0;while(n)o[k++]=t[--n];o[k]=0;scat(d,o,cap);}
static void label(int x,int base,const char* s,unsigned rgb,int maxw){
 UText t;t.x=x;t.y=base;t.size=2;t.bold=0;t.color=rgb;t.maxw=maxw;scopy(t.text,s,sizeof t.text);sys3(SYS_TEXT,(u64)&t,0,0);}
static void mono(int x,int y,const char* s,unsigned len,unsigned rgb){   // 10 x 20 cells
 UMono m;if(len>sizeof m.text-1)len=sizeof m.text-1;for(unsigned i=0;i<len;++i)m.text[i]=s[i];m.text[len]=0;m.x=x;m.y=y;m.color=rgb;m.len=(int)len;sys3(SYS_MONO,(u64)&m,0,0);}

static edt::Buf edb;
static char ed_out[edt::cap*2+16];
struct EditState{
 bool modified,crlf,has_name,capture,insert_mode;
 unsigned cur,anchor,top,left,want;
 char path[512];char name[96];
 int mode;                                  // 0 text, 1 find, 2 go to, 3 save as, 4 open, 5 close
 char field[300];unsigned field_n;
 char find_text[120];unsigned find_n;
 char note[120];
};
enum{M_TEXT=0,M_FIND,M_GOTO,M_SAVEAS,M_OPEN,M_CLOSE};
static EditState ed;
static bool started=false;
static int win_w=800,win_h=600;
constexpr int ed_gutter=64,ed_status=26;
constexpr unsigned MOD_CTRL=1,MOD_ALT=2,MOD_SHIFT=4;
static bool k_ctrl,k_alt,k_shift;

static void note(const char* s){scopy(ed.note,s,sizeof ed.note);}
static void set_title(){
 char t[160];scopy(t,ed.name,sizeof t);scat(t,ed.modified?" * - Edit":" - Edit",sizeof t);sys3(SYS_TITLE,(u64)t,slen(t),0);}
static const char* leaf(const char* p){const char* l=p;for(const char* q=p;*q;++q)if(*q=='\\'||*q=='/'||*q==':')l=q+1;return l;}
static void rows_cols(int& rows,int& cols){rows=(win_h-32-ed_status)/20;if(rows<1)rows=1;cols=(win_w-2-ed_gutter-8)/10;if(cols<1)cols=1;}
static void show_caret(){
 int rows,cols;rows_cols(rows,cols);
 const unsigned line=edb.line_of(ed.cur),col=edb.column_of(ed.cur);
 if(line<ed.top)ed.top=line;
 if(line>=ed.top+(unsigned)rows)ed.top=line-(unsigned)rows+1;
 if(col<ed.left)ed.left=col;
 if(col>=ed.left+(unsigned)cols)ed.left=col-(unsigned)cols+1;
}
static void move_to(unsigned to,bool extend,bool keep_want=false){
 if(to>edb.len)to=edb.len;
 ed.cur=to;if(!extend)ed.anchor=to;
 if(!keep_want)ed.want=edb.column_of(to);
 edb.end_group();show_caret();
}
static bool has_sel(){return ed.anchor!=ed.cur;}
static void sel_range(unsigned& a,unsigned& b){a=ed.anchor<ed.cur?ed.anchor:ed.cur;b=ed.anchor<ed.cur?ed.cur:ed.anchor;if(b>edb.len)b=edb.len;if(a>b)a=b;}
static void changed(){ed.modified=true;show_caret();set_title();}
static bool delete_selection(){
 if(!has_sel())return false;
 unsigned a,b;sel_range(a,b);edb.erase(a,b-a,4);ed.cur=ed.anchor=a;ed.want=edb.column_of(a);changed();return true;
}
static void insert_text(const char* s,unsigned n,unsigned kind){
 delete_selection();
 if(!edb.insert(ed.cur,s,n,kind)){note("The file is full (128 KB is the limit).");return;}
 ed.cur+=n;ed.anchor=ed.cur;ed.want=edb.column_of(ed.cur);changed();
}
static void copy_sel(bool cut){
 if(!has_sel()){note("Select some text first.");return;}
 unsigned a,b;sel_range(a,b);
 unsigned n=b-a;if(n>32768)n=32768;
 sys3(SYS_CLIP_PUT,(u64)(edb.text+a),n,0);
 if(cut)delete_selection();
 note(cut?"Cut.":"Copied.");
}
static char clip_buf[32768];
static void paste(){
 const u64 got=sys3(SYS_CLIP_GET,(u64)clip_buf,sizeof clip_buf,0);
 if(got==0||got==~0ul){note("Nothing to paste.");return;}
 unsigned n=0;for(u64 i=0;i<got;++i)if(clip_buf[i]!='\r')clip_buf[n++]=clip_buf[i];
 delete_selection();edb.begin(4);
 if(!edb.insert(ed.cur,clip_buf,n,1)){note("The file is full (128 KB is the limit).");return;}
 ed.cur+=n;ed.anchor=ed.cur;ed.want=edb.column_of(ed.cur);changed();note("Pasted.");
}
static bool is_word(char c){return (c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';}
static unsigned word_left(unsigned p){while(p>0&&!is_word(edb.text[p-1]))--p;while(p>0&&is_word(edb.text[p-1]))--p;return p;}
static unsigned word_right(unsigned p){while(p<edb.len&&!is_word(edb.text[p]))++p;while(p<edb.len&&is_word(edb.text[p]))++p;return p;}
static void new_buffer(){edb.clear();ed.cur=ed.anchor=ed.top=ed.left=ed.want=0;ed.modified=false;ed.crlf=false;ed.has_name=false;ed.path[0]=0;scopy(ed.name,"Untitled",sizeof ed.name);set_title();}
static void full_name_note(const char* why){char e[120];e[0]=0;sys3(SYS_ERRTEXT,(u64)e,sizeof e,0);e[sizeof e-1]=0;if(e[0])note(e);else note(why);}
// Loads a file. One that does not exist yet starts empty and is made on the first save.
static char pbuf[512];
static bool load(const char* typed){
 scopy(pbuf,typed,sizeof pbuf);
 edb.clear();ed.cur=ed.anchor=ed.top=ed.left=ed.want=0;ed.modified=false;ed.crlf=false;
 const u64 r=sys5(SYS_FILE_READ,(u64)pbuf,(u64)edb.text,edt::cap,0,0);          // the kernel writes the full path back into pbuf
 scopy(ed.path,pbuf,sizeof ed.path);scopy(ed.name,leaf(pbuf),sizeof ed.name);ed.has_name=true;
 if(r==~1ul){set_title();note("New file. Ctrl+S saves it.");return true;}
 if(r==~2ul){new_buffer();note("That file is bigger than 128 KB.");return false;}
 if(r>edt::cap){full_name_note("Could not open it.");new_buffer();return false;}
 unsigned n=(unsigned)r;
 for(unsigned i=0;i<n;++i)if(edb.text[i]==0){new_buffer();note("That does not look like a text file.");return false;}
 unsigned crs=0,lfs=0;for(unsigned i=0;i<n;++i)if(edb.text[i]=='\n'){++lfs;if(i&&edb.text[i-1]=='\r')++crs;}
 if(lfs&&crs==lfs){unsigned o=0;for(unsigned i=0;i<n;++i)if(!(edb.text[i]=='\r'&&i+1<n&&edb.text[i+1]=='\n'))edb.text[o++]=edb.text[i];n=o;ed.crlf=true;}
 edb.len=n;set_title();note("Opened.");return true;
}
static bool save_to(const char* typed){
 scopy(pbuf,typed,sizeof pbuf);
 const char* data=edb.text;unsigned long count=edb.len;
 if(ed.crlf){unsigned long o=0;for(unsigned i=0;i<edb.len;++i){if(edb.text[i]=='\n')ed_out[o++]='\r';ed_out[o++]=edb.text[i];}data=ed_out;count=o;}
 if(sys3(SYS_FILE_WRITE,(u64)pbuf,(u64)data,count)!=0){full_name_note("Could not save.");return false;}
 scopy(ed.path,pbuf,sizeof ed.path);scopy(ed.name,leaf(pbuf),sizeof ed.name);ed.has_name=true;ed.modified=false;set_title();
 char m[160];scopy(m,"Saved ",sizeof m);scat(m,ed.name,sizeof m);note(m);return true;
}
// Makes a name from a typed path: the kernel resolves relative names against the folder the Console is in.
static void ask(int m,const char* initial){ed.mode=m;scopy(ed.field,initial,sizeof ed.field);ed.field_n=slen(ed.field);}
static bool save(){if(!ed.has_name){ask(M_SAVEAS,"");return false;}return save_to(ed.path);}
static void quit_now(){sys3(SYS_QUIT,0,0,0);}
static void request_close(){if(ed.modified){ed.mode=M_CLOSE;return;}quit_now();}
static void find_next(bool forward){
 if(!ed.find_n){ask(M_FIND,"");return;}
 unsigned a,b;sel_range(a,b);unsigned at=0;
 const unsigned from=forward?(has_sel()?b:ed.cur):(has_sel()?a:ed.cur);
 if(edb.find(ed.find_text,ed.find_n,from,forward,at)){ed.anchor=at;ed.cur=at+ed.find_n;ed.want=edb.column_of(ed.cur);edb.end_group();show_caret();note("Found.");}
 else note("Not found.");
}
static void prompt_key(char c){
 if(c==27){ed.mode=M_TEXT;return;}
 if(ed.mode==M_CLOSE){
  if(c=='y'||c=='Y'){if(ed.has_name){if(save_to(ed.path))quit_now();else ed.mode=M_TEXT;}else ask(M_SAVEAS,"");}
  else if(c=='n'||c=='N')quit_now();
  return;
 }
 if(c=='\n'){
  const int m=ed.mode;ed.mode=M_TEXT;
  if(m==M_FIND){scopy(ed.find_text,ed.field,sizeof ed.find_text);ed.find_n=slen(ed.find_text);find_next(true);}
  else if(m==M_GOTO){
   unsigned n=0;for(unsigned i=0;i<ed.field_n;++i)if(ed.field[i]>='0'&&ed.field[i]<='9'&&n<10000000)n=n*10+(unsigned)(ed.field[i]-'0');
   if(n==0)n=1;
   const unsigned lines=edb.line_count();
   if(n>lines)n=lines;
   move_to(edb.start_of_line(n-1),false);
  }
  else if(m==M_SAVEAS){if(ed.field_n)save_to(ed.field);}
  else if(m==M_OPEN){if(ed.field_n){if(ed.modified)note("Save first (Ctrl+S), then open the other file.");else load(ed.field);}}
  return;
 }
 if(c=='\b'){if(ed.field_n)ed.field[--ed.field_n]=0;}
 else if(c>=32&&c<=126&&ed.field_n+1<sizeof ed.field&&!k_ctrl&&!k_alt){ed.field[ed.field_n++]=c;ed.field[ed.field_n]=0;}
}
static void on_key(char c){
 if(ed.mode!=M_TEXT){prompt_key(c);return;}
 const bool shift=k_shift;
 if(k_ctrl&&!k_alt){
  const char l=c>='A'&&c<='Z'?(char)(c+32):c;
  if(c==3||c==4||c==5||c==6){
   if(c==3)move_to(word_left(ed.cur),shift);else if(c==4)move_to(word_right(ed.cur),shift);
   else if(c==5)move_to(0,shift);else move_to(edb.len,shift);
   return;
  }
  if(l=='s'){save();return;}
  if(l=='q'){request_close();return;}
  if(l=='z'||l=='y'){
   const unsigned w=l=='z'?edb.undo():edb.redo();
   if(w!=0xffffffffu){ed.cur=ed.anchor=w;ed.modified=true;ed.want=edb.column_of(w);show_caret();set_title();}
   else note(l=='z'?"Nothing to undo.":"Nothing to redo.");
   return;
  }
  if(l=='x'){copy_sel(true);return;}
  if(l=='c'){copy_sel(false);return;}
  if(l=='v'){paste();return;}
  if(l=='a'){ed.anchor=0;ed.cur=edb.len;edb.end_group();return;}
  if(l=='f'){ask(M_FIND,ed.find_text);return;}
  if(l=='g'){ask(M_GOTO,"");return;}
  if(l=='w'){ask(M_SAVEAS,ed.has_name?ed.path:"");return;}
  if(l=='o'){ask(M_OPEN,"");return;}
  if(l=='n'){if(ed.modified)note("Save first (Ctrl+S), then start a new file.");else{new_buffer();note("New file.");}return;}
  return;
 }
 int rows,cols;rows_cols(rows,cols);
 switch(c){
  case 1:case 2:{
   const unsigned line=edb.line_of(ed.cur),lines=edb.line_count();
   if(c==1){if(line==0){move_to(0,shift,true);return;}move_to(edb.pos_at_column(edb.start_of_line(line-1),ed.want),shift,true);}
   else{if(line+1>=lines){move_to(edb.len,shift,true);return;}move_to(edb.pos_at_column(edb.start_of_line(line+1),ed.want),shift,true);}
   return;}
  case 3:if(!shift&&has_sel()){unsigned a,b;sel_range(a,b);move_to(a,false);}else if(ed.cur)move_to(ed.cur-1,shift);return;
  case 4:if(!shift&&has_sel()){unsigned a,b;sel_range(a,b);move_to(b,false);}else if(ed.cur<edb.len)move_to(ed.cur+1,shift);return;
  case 5:{const unsigned s=edb.line_start(ed.cur);unsigned t=s;while(t<edb.len&&(edb.text[t]==' '||edb.text[t]=='\t'))++t;move_to(ed.cur==t?s:t,shift);return;}
  case 6:move_to(edb.line_end(ed.cur),shift);return;
  case 12:case 13:{
   const unsigned line=edb.line_of(ed.cur),lines=edb.line_count(),step=(unsigned)(rows>1?rows-1:1);
   const unsigned to=c==12?(line>step?line-step:0):(line+step<lines?line+step:lines-1);
   if(c==12)ed.top=ed.top>step?ed.top-step:0;else if(ed.top+step<lines)ed.top+=step;
   move_to(edb.pos_at_column(edb.start_of_line(to),ed.want),shift,true);return;}
  case 7:if(!delete_selection()&&ed.cur<edb.len){edb.erase(ed.cur,1,3);changed();}return;
  case '\b':if(!delete_selection()&&ed.cur>0){edb.erase(ed.cur-1,1,2);--ed.cur;ed.anchor=ed.cur;ed.want=edb.column_of(ed.cur);changed();}return;
  case 11:ed.insert_mode=!ed.insert_mode;return;
  case 19:find_next(!shift);return;
  case 27:ed.anchor=ed.cur;return;
  case '\n':{
   char buf[96];unsigned n=0;buf[n++]='\n';
   const unsigned s=edb.line_start(ed.cur);for(unsigned i=s;i<ed.cur&&n<sizeof buf-1&&(edb.text[i]==' '||edb.text[i]=='\t');++i)buf[n++]=edb.text[i];
   insert_text(buf,n,4);return;}
  case '\t':{const unsigned col=edb.column_of(ed.cur);const unsigned n=edt::tab_width-col%edt::tab_width;char sp[8];for(unsigned i=0;i<n;++i)sp[i]=' ';insert_text(sp,n,1);return;}
  default:break;
 }
 if((unsigned char)c>=32&&(unsigned char)c<=126){
  if(!ed.insert_mode&&!has_sel()&&ed.cur<edb.len&&edb.text[ed.cur]!='\n')edb.erase(ed.cur,1,1);
  insert_text(&c,1,1);
 }
}
// ---- the mouse ----
static unsigned pos_at(int px,int py){
 const int tx=1+ed_gutter,ty=32;
 int row=py-ty;if(row<0)row=0;row/=20;
 int col=px-tx;col=col<0?0:(col+5)/10;
 const unsigned lines=edb.line_count();unsigned line=ed.top+(unsigned)row;if(line>=lines)line=lines-1;
 return edb.pos_at_column(edb.start_of_line(line),ed.left+(unsigned)col);
}
static void on_down(int x,int y){
 if(ed.mode!=M_TEXT||y<32||y>=win_h-ed_status)return;
 ed.capture=true;move_to(pos_at(x,y),k_shift);
}
static void on_move(int x,int y){
 if(!ed.capture)return;
 const unsigned p=pos_at(x,y);
 if(y<32&&ed.top>0)--ed.top;else if(y>=win_h-ed_status&&ed.top+1<edb.line_count())++ed.top;
 if(p!=ed.cur){ed.cur=p;ed.want=edb.column_of(p);}
 show_caret();
}
static void on_up(int,int){ed.capture=false;}
static void on_wheel(int ticks){
 const int lines=(int)edb.line_count();int t=(int)ed.top-3*ticks;if(t>lines-1)t=lines-1;if(t<0)t=0;ed.top=(unsigned)t;
}
// ---- painting ----
static void paint(){
 constexpr unsigned bg=0x12171c,fg=0xe3e8ee,gut=0x1a2128,gnum=0x66788a,curline=0x19222b,sel=0x2f5d8c,bar=0x222c35,faint=0x8fa0b0;
 const int x0=1,y0=31,cw=win_w-2,ch=win_h-32;
 int rows,cols;rows_cols(rows,cols);
 const int ty=32,tx=x0+ed_gutter;
 box(x0,y0,cw,ch,bg);box(x0,y0,ed_gutter-4,ch-ed_status,gut);
 const unsigned cur_line=edb.line_of(ed.cur);
 unsigned sa,sb;sel_range(sa,sb);
 unsigned p=edb.start_of_line(ed.top);
 const unsigned lines=edb.line_count();
 for(int r=0;r<rows;++r){
  const unsigned line=ed.top+(unsigned)r;if(line>=lines)break;
  const int y=ty+r*20;
  if(line==cur_line&&sa==sb)box(tx,y,cw-ed_gutter-1,20,curline);
  {char num[12];num[0]=0;ncat(num,line+1,sizeof num);const int k=(int)slen(num);mono(x0+ed_gutter-10-k*10,y,num,(unsigned)k,line==cur_line?0xffd166:gnum);}
  // the visible part of the line is drawn as one run of cells; tabs become spaces
  char run[200];unsigned rn=0;unsigned col=0,i=p;int run_x=tx;
  while(true){
   const bool end=i>=edb.len||edb.text[i]=='\n';
   const char c=end?' ':edb.text[i];
   const unsigned next=c=='\t'?(col/edt::tab_width+1)*edt::tab_width:col+1;
   if(next>ed.left&&col<ed.left+(unsigned)cols+1){
    const int px=tx+((int)col-(int)ed.left)*10;
    if(i>=sa&&i<sb){const int bx=px<tx?tx:px;int bw=(int)(next-col)*10+(px<tx?px-tx:0);if(bx+bw>x0+cw-1)bw=x0+cw-1-bx;box(bx,y,bw,20,sel);}
    if(!end&&c!='\t'&&c!=' '){if(px>=tx&&rn+1<sizeof run&&px+10<=x0+cw){
      if(rn==0)run_x=px;
      // flush when this cell is not right after the last one in the run
      if(rn&&run_x+(int)rn*10!=px){mono(run_x,y,run,rn,fg);rn=0;run_x=px;}
      run[rn++]=c;}}
    else if(rn){mono(run_x,y,run,rn,fg);rn=0;}
   }
   if(end){p=i<edb.len?i+1:edb.len;break;}
   col=next;++i;
   if(col>ed.left+(unsigned)cols+2)i=edb.line_end(i);
  }
  if(rn)mono(run_x,y,run,rn,fg);
  if(line==cur_line&&ed.mode==M_TEXT){
   const int cx=tx+((int)edb.column_of(ed.cur)-(int)ed.left)*10;
   if(cx>=tx&&cx<tx+cols*10+10){if(ed.insert_mode)box(cx,y+1,2,18,0xffd166);else box(cx,y+17,10,3,0xffd166);}
  }
 }
 const int by=win_h-ed_status;
 box(x0,by,cw,ed_status-1,bar);
 const int base=by+18;
 if(ed.mode==M_TEXT){
  char s[200];scopy(s,"Line ",sizeof s);ncat(s,cur_line+1,sizeof s);scat(s,"  Col ",sizeof s);ncat(s,edb.column_of(ed.cur)+1,sizeof s);
  scat(s,"   ",sizeof s);ncat(s,edb.len,sizeof s);scat(s," bytes",sizeof s);if(!ed.insert_mode)scat(s,"   OVR",sizeof s);
  label(x0+10,base,s,faint,320);
  if(ed.note[0])label(x0+340,base,ed.note,0xffd166,cw-350);
  else label(x0+340,base,"Ctrl+S save  Ctrl+F find  Ctrl+G go to  Ctrl+Z undo  Ctrl+Q quit",gnum,cw-350);
 }else{
  char s[400];s[0]=0;
  const char* askt=ed.mode==M_FIND?"Find: ":ed.mode==M_GOTO?"Go to line: ":ed.mode==M_SAVEAS?"Save as: ":ed.mode==M_OPEN?"Open file: ":"";
  if(ed.mode==M_CLOSE)scopy(s,"Save changes before closing?   Y = save   N = don't save   Esc = keep editing",sizeof s);
  else{scopy(s,askt,sizeof s);scat(s,ed.field,sizeof s);scat(s,"_",sizeof s);}
  label(x0+10,base,s,0xffffff,cw-20);
 }
}
extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;ed.insert_mode=true;new_buffer();}
 switch(m->type){
  case PE_PAINT:win_w=(int)m->a;win_h=(int)m->b;paint();break;
  case PE_KEY:k_ctrl=(m->b&MOD_CTRL)!=0;k_alt=(m->b&MOD_ALT)!=0;k_shift=(m->b&MOD_SHIFT)!=0;ed.note[0]=0;on_key((char)m->a);break;
  case PE_DOWN:k_shift=(m->c&MOD_SHIFT)!=0;on_down((int)(long)m->a,(int)(long)m->b);break;
  case PE_MOVE:on_move((int)(long)m->a,(int)(long)m->b);break;
  case PE_UP:on_up((int)(long)m->a,(int)(long)m->b);break;
  case PE_WHEEL:on_wheel((int)(long)m->a);break;
  case PE_OPEN:{
   const char* path=OPEN_PATH;
   if(ed.modified){note("Save first (Ctrl+S), then open the other file.");m->ret=0;break;}
   ed.mode=M_TEXT;
   if(path[0])load(path);else{new_buffer();note("New file.");}
   m->ret=1;break;}
  case PE_CLOSE:request_close();break;
  case PE_CLICK:case PE_HOVER:m->ret=0;break;
 }
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
