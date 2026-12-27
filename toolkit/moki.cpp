// The MOKI 64 toolkit: windows, buttons, fields, lists, questions, files (toolkit/include/moki.h). It talks to kernel/myprog.inc with int 0x80.
// The kernel calls the program for one event at a time (the numbers are in the mail page) and paints it afterwards. For an event app_draw runs once
// without drawing, with the key or click at hand, so that the buttons and fields can answer; then the kernel asks for a picture and app_draw draws.
#include "moki.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
typedef unsigned long u64;
extern "C" __attribute__((weak)) void app_tick(int){}                      // a program that has its own gets its own
extern "C" __attribute__((weak)) int app_close(void){return 1;}
extern "C" __attribute__((weak)) void app_open(const char*){}
extern "C" __attribute__((weak)) void app_crash(unsigned long){}          // only Moki Code: the program it started crashed; only Moki Code: a file was double-clicked in Files
static u64 call(u64 n,u64 a=0,u64 b=0,u64 c=0,u64 d=0,u64 e=0){register u64 r10 __asm__("r10")=d;register u64 r8 __asm__("r8")=e;u64 r;__asm__ volatile("int $0x80":"=a"(r):"a"(n),"D"(a),"S"(b),"d"(c),"r"(r10),"r"(r8):"memory");return r;}
struct Mail{u64 type,a,b,c,d,ret;};static Mail* const mail=reinterpret_cast<Mail*>(MAIL_ADDR);
enum{E_PAINT=1,E_KEY=2,E_HOVER=4,E_DOWN=5,E_MOVE=6,E_UP=7,E_WHEEL=8,E_START=9,E_CLOSE=10,E_TICK=11,E_OPEN=12,E_CRASH=13};
enum{C_EXIT=0,C_LOG=1,C_RETURN=2,C_BOX=3,C_TEXT=4,C_WIDTH=5,C_METRICS=6,C_COPY=7,C_PASTE=8,C_MS=10,C_MONO=15,C_QUIT=13,C_TITLE=14,C_BLIT=17,C_PRESS=18,C_LIST=21,C_READ=22,C_WRITE=23,C_WHY=28,C_DOCS=83,C_TIME=105,C_EVERY=109,C_SIZE=110,C_DATE=111,C_WHICH=113};
struct Text{int32_t x,y,size,bold;uint32_t color;int32_t maxw;char text[96];};
constexpr int ox=1,oy=31;                                                // the inside begins here in the window
static bool painting,quitting;static int win_w=400,win_h=300;
static unsigned bg=0x23303b,color;static int size_,bold_;
// what happened (only while app_draw runs for an event)
static struct{bool down,held,twice;int x,y,wheel,key,mods;}in;static int mouse_x=-1,mouse_y=-1;static bool button_down;
static struct{bool open,answered;int id,which,focus;char q[400],yes[40],no[40],other[40];}ask;
static char* focus;static int caret,field_from;
static int hot,hot_before;                              // hot: which button the mouse is over, counted from 1
static int nth;
extern "C" {
static bool free_input(){return !painting&&!ask.open;}
static bool inside(int px,int py,int x,int y,int w,int h){return px>=x&&py>=y&&px<x+w&&py<y+h;}
static bool clicked(int x,int y,int w,int h){return free_input()&&in.down&&inside(in.x,in.y,x,y,w,h);}
// ---- the window ----
void mk_title(const char* t){call(C_TITLE,u64(t),strlen(t));}
void mk_window(const char* t,int w,int h){mk_title(t);call(C_SIZE,u64(w+2),u64(h+32));win_w=w;win_h=h;}
int mk_width(void){return win_w;}
int mk_height(void){return win_h;}
void mk_background(unsigned c){bg=c;}
void mk_quit(void){quitting=true;}
void mk_every(int ms){call(C_EVERY,u64(ms<=0?0:ms<20?20:ms));}
void mk_log(const char* t){while(*t){size_t n=strcspn(t,"\n");if(n>190)n=190;if(n)call(C_LOG,u64(t),n);t+=n;if(*t=='\n')++t;}}
void exit(int c){call(C_EXIT,u64(c));for(;;){}}
void abort(void){mk_log("abort");exit(1);}
// ---- drawing ----
void mk_color(unsigned c){color=c;}
void mk_size(int s){size_=s<0?0:s>7?7:s;}
void mk_bold(int on){bold_=on?1:0;}
static int up(){return int(call(C_METRICS,u64(size_),u64(bold_))>>16);}
int mk_text_height(void){const u64 m=call(C_METRICS,u64(size_),u64(bold_));return int(m>>16)+int(m&0xffff);}
static int width_n(const char* s,size_t n){Text t;t.x=t.y=0;t.size=size_;t.bold=bold_;t.color=0;t.maxw=0;int w=0;while(n){const size_t k=n<95?n:95;memcpy(t.text,s,k);t.text[k]=0;w+=int(call(C_WIDTH,u64(&t)));s+=k;n-=k;}return w;}
int mk_text_width(const char* s){return width_n(s,strlen(s));}
static void draw_n(int x,int y,const char* s,size_t n,unsigned c,int most=0){
 if(!painting||!n)return;Text t;t.x=x+ox;t.y=y+oy+up();t.size=size_;t.bold=bold_;t.color=c;t.maxw=0;
 if(most>0&&n>95&&width_n(s,n)>most)n=95;                                 // it is cut anyway
 while(n){const size_t k=n<95?n:95;memcpy(t.text,s,k);t.text[k]=0;t.maxw=most>0?(most-(t.x-x-ox)>1?most-(t.x-x-ox):1):0;call(C_TEXT,u64(&t));s+=k;n-=k;if(n){t.maxw=0;t.x+=int(call(C_WIDTH,u64(&t)));}}}
static char put[1200];
#define FORMAT va_list a;va_start(a,f);vsnprintf(put,sizeof put,f,a);va_end(a)
void mk_text(int x,int y,const char* f,...){if(!painting)return;FORMAT;const int h=mk_text_height();for(char* p=put;;){const size_t n=strcspn(p,"\n");draw_n(x,y,p,n,color);if(!p[n])break;p+=n+1;y+=h;}}
void mk_text_right(int x,int y,const char* f,...){if(!painting)return;FORMAT;draw_n(x-mk_text_width(put),y,put,strlen(put),color);}
void mk_text_center(int x,int y,int w,const char* f,...){if(!painting)return;FORMAT;draw_n(x+(w-mk_text_width(put))/2,y,put,strlen(put),color);}
void mk_mono(int x,int y,const char* t,int n,unsigned c){                      // the text stays inside the window
 if(!painting)return;struct{int32_t x,y;uint32_t color;int32_t len;char text[200];}m;if(n<0)n=int(strlen(t));
 while(n>0){const int k=n<199?n:199;m.x=x+ox;m.y=y+oy;m.color=c;m.len=k;memcpy(m.text,t,size_t(k));m.text[k]=0;call(C_MONO,u64(&m));t+=k;n-=k;x+=10*k;}}
void mk_assert(const char* what,const char* file,int line){char t[200];snprintf(t,sizeof t,"assert: %s, %s line %d",what,file,line);mk_log(t);__builtin_trap();}
void mk_box(int x,int y,int w,int h,unsigned c){
 if(!painting)return;if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}if(x+w>win_w)w=win_w-x;if(y+h>win_h)h=win_h-y;if(w>0&&h>0)call(C_BOX,u64(x+ox),u64(y+oy),u64(w),u64(h),c);}
void mk_frame(int x,int y,int w,int h,unsigned c){mk_box(x,y,w,1,c);mk_box(x,y+h-1,w,1,c);mk_box(x,y+1,1,h-2,c);mk_box(x+w-1,y+1,1,h-2,c);}
void mk_line(int x1,int y1,int x2,int y2,unsigned c){
 if(!painting)return;const int dx=abs(x2-x1),dy=abs(y2-y1),sx=x1<x2?1:-1,sy=y1<y2?1:-1;
 if(!dx||!dy){mk_box(x1<x2?x1:x2,y1<y2?y1:y2,dx+1,dy+1,c);return;}
 int e=dx-dy;for(int x=x1,y=y1,from=x1;;){                              // pieces of a row in one go
  const int e2=2*e;if(x==x2&&y==y2){mk_box(from<x?from:x,y,abs(x-from)+1,1,c);return;}
  if(e2<dx){mk_box(from<x?from:x,y,abs(x-from)+1,1,c);if(e2>-dy){e-=dy;x+=sx;}e+=dx;y+=sy;from=x;}else{e-=dy;x+=sx;}}}
void mk_circle(int x,int y,int r,unsigned c){for(int i=-r,w=0;i<=r;++i){const int left=r*r+r-i*i;w=0;while((w+1)*(w+1)<=left)++w;mk_box(x-w,y+i,2*w+1,1,c);}}
void mk_picture(int x,int y,int w,int h,const unsigned* p){if(!painting)return;struct{int x,y,w,h;unsigned stride,flags;u64 pixels;}q={x+ox,y+oy,w,h,unsigned(w),0,u64(p)};call(C_BLIT,u64(&q));}
// ---- buttons ----
static void face(int x,int y,int w,int h,const char* t,bool strong,bool live){
 const bool sunk=live&&call(C_PRESS,u64(x+ox),u64(y+oy),u64(w),u64(h))==1,over=live&&inside(mouse_x,mouse_y,x,y,w,h);
 if(sunk){mk_box(x,y,w,h,0x0e171e);mk_box(x+3,y+3,w-4,h-4,0x1f2c37);mk_box(x+1,y+h-1,w-1,1,0x6a8396);mk_box(x+w-1,y+1,1,h-1,0x6a8396);}
 else{mk_box(x,y,w,h,0x101820);mk_box(x,y,w-1,h-1,over?0x5d88a0:strong?0x5a90aa:0x4b606d);mk_box(x+1,y+1,w-2,h-2,over?0x426f87:strong?0x3d718a:0x34454f);}
 const int s=size_,b=bold_;size_=MK_NORMAL;bold_=0;const int tw=mk_text_width(t);draw_n(x+(tw<w-8?(w-tw)/2:4)+(sunk?1:0),y+(h-mk_text_height())/2+(sunk?1:0),t,strlen(t),MK_WHITE,w-8);size_=s;bold_=b;}
static bool button(int x,int y,int w,int h,const char* t,bool strong,bool live){
 ++nth;if(live&&inside(mouse_x,mouse_y,x,y,w,h))hot=nth;if(painting){face(x,y,w,h,t,strong,live);return false;}
 return live&&in.down&&inside(in.x,in.y,x,y,w,h);}
int mk_button(int x,int y,int w,const char* t){if(button(x,y,w,30,t,false,!ask.open)){in.down=false;return 1;}return 0;}
int mk_check(int x,int y,const char* t,int* on){
 const int s=size_,b=bold_;size_=MK_NORMAL;bold_=0;const int w=28+mk_text_width(t);int r=0;
 if(clicked(x,y,w,24)){*on=!*on;in.down=false;r=MK_CHANGED;}
 mk_box(x,y+3,18,18,MK_LINE);mk_box(x+1,y+4,16,16,MK_DARK);if(*on)for(int i=0;i<3;++i){mk_line(x+4,y+10+i,x+7,y+13+i,MK_YELLOW);mk_line(x+7,y+13+i,x+13,y+7+i,MK_YELLOW);}
 draw_n(x+28,y+3,t,strlen(t),color);size_=s;bold_=b;return r;}
// ---- a line of text ----
static char* fields[32];static int fields_n;static char* tab_to;
static int char_at(const char* t,int from,int px){const int n=int(strlen(t));int i=from;while(i<n){const int a=width_n(t+from,size_t(i-from)),z=width_n(t+from,size_t(i+1-from));if(px<(a+z)/2)break;++i;}return i;}
void mk_focus(char* t){focus=t;caret=t?int(strlen(t)):0;field_from=0;}
int mk_field(int x,int y,int w,char* t,int room){
 if(fields_n<32)fields[fields_n++]=t;const int s=size_,b=bold_;size_=MK_NORMAL;bold_=0;int r=0,n=int(strlen(t));
 if(free_input()&&in.down){
  if(inside(in.x,in.y,x,y,w,28)){if(focus!=t)mk_focus(t),field_from=0;caret=char_at(t,field_from,in.x-x-7);in.down=false;}
  else if(focus==t)focus=nullptr;}
 if(focus==t){
  if(caret>n)caret=n;
  if(free_input()&&in.key){
   const int k=in.key;bool used=true;
   if((in.mods&1)&&!(in.mods&2)){
    if(k=='c'||k=='C'||k==3)mk_copy(t);else if(k=='x'||k=='X'||k==24){mk_copy(t);t[0]=0;caret=0;r=MK_CHANGED;}
    else if(k=='v'||k=='V'||k==22){static char c[4096];int m=mk_paste(c,sizeof c);for(int i=0;i<m&&n+1<room;++i){const unsigned char q=static_cast<unsigned char>(c[i]);if(q=='\n'||q=='\r')break;if(q<32)continue;memmove(t+caret+1,t+caret,size_t(n-caret)+1);t[caret++]=char(q);++n;}r=MK_CHANGED;}
    else used=false;}
   else if(k==MK_LEFT){if(caret)--caret;}else if(k==MK_RIGHT){if(caret<n)++caret;}else if(k==MK_HOME)caret=0;else if(k==MK_END)caret=n;
   else if(k==MK_BACKSPACE){if(caret){memmove(t+caret-1,t+caret,size_t(n-caret)+1);--caret;r=MK_CHANGED;}}
   else if(k==MK_DELETE){if(caret<n){memmove(t+caret,t+caret+1,size_t(n-caret));r=MK_CHANGED;}}
   else if(k==9)tab_to=t;
   else if(k=='\n')r=MK_ENTER;
   else if(k>=32&&k<256&&k!=127){if(n+1<room){memmove(t+caret+1,t+caret,size_t(n-caret)+1);t[caret++]=char(k);r=MK_CHANGED;}}
   else used=false;
   if(used)in.key=0;}}
 if(painting){
  const bool on=focus==t&&!ask.open;int from=0;n=int(strlen(t));if(focus==t){if(caret>n)caret=n;if(field_from>caret)field_from=caret;while(field_from<caret&&width_n(t+field_from,size_t(caret-field_from))>w-16)++field_from;from=field_from;}
  mk_box(x,y,w,28,on?MK_BLUE:MK_LINE);mk_box(x+1,y+1,w-2,26,MK_DARK);int k=n-from;while(k>0&&width_n(t+from,size_t(k))>w-14)--k;
  draw_n(x+7,y+(28-mk_text_height())/2,t+from,size_t(k),MK_WHITE);if(on)mk_box(x+7+width_n(t+from,size_t(caret-from)),y+5,2,18,MK_YELLOW);}
 size_=s;bold_=b;return r;}
// ---- a list ----
static struct{int* who;int top;}lists[8];static int lists_n;static u64 click_ms;static int click_row=-1;static int* click_list;
int mk_list(int x,int y,int w,int h,int count,const char*(*row)(int),int* chosen){
 int me=0;while(me<lists_n&&lists[me].who!=chosen)++me;if(me==lists_n){if(lists_n<8)++lists_n;else me=0;lists[me]={chosen,0};}
 int& top=lists[me].top;const int rh=26,rows=(h-4)/rh>0?(h-4)/rh:1,last=count>rows?count-rows:0;int r=0;const bool bar=count>rows;
 if(*chosen>=count)*chosen=count-1;if(top>last)top=last;if(top<0)top=0;
 if(free_input()){
  if(in.wheel&&inside(mouse_x,mouse_y,x,y,w,h)){top+=in.wheel*3;top=top<0?0:top>last?last:top;in.wheel=0;}
  if(in.down&&inside(in.x,in.y,x,y,w,h)){
   in.down=false;
   if(bar&&in.x>=x+w-16){top+=in.y<y+2+(h-4)*(2*top+rows)/(2*count)?-rows:rows;top=top<0?0:top>last?last:top;}
   else{const int i=top+(in.y-y-2)/rh;const u64 now=u64(mk_ms());if(i<count&&in.y<y+2+rows*rh){if(click_list==chosen&&click_row==i&&now-click_ms<600){r=MK_ENTER;click_row=-1;}else{if(*chosen!=i)r=MK_CHANGED;click_row=i;click_list=chosen;click_ms=now;}*chosen=i;}}}
  if(in.key&&count){const int k=in.key,was=*chosen;int to=was;
   if(k==MK_UP)to=was>0?was-1:0;else if(k==MK_DOWN)to=was+1<count?was+1:count-1;else if(!focus&&k==MK_HOME)to=0;else if(!focus&&k==MK_END)to=count-1;else if(!focus&&k=='\n'&&was>=0){r=MK_ENTER;in.key=0;}else to=-2;
   if(to>=0){in.key=0;*chosen=to;if(to!=was)r=MK_CHANGED;if(to<top)top=to;if(to>=top+rows)top=to-rows+1;}}}
 if(painting){
  const int s=size_,b=bold_;size_=MK_NORMAL;bold_=0;mk_box(x,y,w,h,MK_LINE);mk_box(x+1,y+1,w-2,h-2,MK_DARK);const int iw=w-4-(bar?14:0);
  for(int i=top;i<count&&i<top+rows;++i){const int ry=y+2+(i-top)*rh;const char* t=row(i);if(!t)t="";if(i==*chosen)mk_box(x+2,ry,iw,rh,0x426f87);
   const int ty=ry+(rh-mk_text_height())/2;const char* tab=strchr(t,'\t');int room=iw-16;if(tab){const int tw=mk_text_width(tab+1);draw_n(x+iw-6-tw,ty,tab+1,strlen(tab+1),i==*chosen?MK_WHITE:MK_GRAY);room-=tw+12;}
   draw_n(x+10,ty,t,tab?size_t(tab-t):strlen(t),MK_LIGHT,room);}
  if(bar){const int bh=h-4,th=bh*rows/count<24?24:bh*rows/count;mk_box(x+w-15,y+2,13,bh,0x1b2832);mk_box(x+w-14,y+2+(last?(bh-th)*top/last:0),11,th,0x5a7484);}
  size_=s;bold_=b;}
 return r;}
// ---- questions ----
void mk_ask(int id,const char* q,const char* yes,const char* no){ask.open=true;ask.answered=false;ask.id=id;strlcpy(ask.q,q,sizeof ask.q);strlcpy(ask.yes,yes&&*yes?yes:"OK",sizeof ask.yes);strlcpy(ask.no,no?no:"",sizeof ask.no);ask.other[0]=0;}
void mk_ask3(int id,const char* q,const char* yes,const char* no,const char* other){mk_ask(id,q,yes,no);strlcpy(ask.other,other,sizeof ask.other);}
void mk_say(const char* m){mk_ask(-1,m,"OK",nullptr);}
int mk_answer(int id){if(!ask.answered||ask.id!=id||painting)return 0;ask.answered=false;return ask.which;}
static void ask_box(){                                                      // after app_draw: over everything else
 if(!ask.open)return;const int s=size_,b=bold_;size_=MK_NORMAL;bold_=0;const int lh=mk_text_height()+3;int w=win_w-40<420?win_w-40:420;if(w<200)w=win_w;
 // break the question into lines
 static char line[12][200];int n=0;for(const char* p=ask.q;*p&&n<12;){size_t fit=0,end=strcspn(p,"\n");for(size_t k=1;k<=end&&k<199;++k)if(k==end||p[k]==' '){if(width_n(p,k)>w-40&&fit)break;fit=k;if(width_n(p,k)>w-40)break;}while(fit>1&&width_n(p,fit)>w-40)--fit;memcpy(line[n],p,fit);line[n++][fit]=0;p+=fit;if(*p=='\n'||*p==' ')++p;}
 const int h=n*lh+82,x=(win_w-w)/2,y=(win_h-h)/2>0?(win_h-h)/2:0;const int yw=mk_text_width(ask.yes)+32<90?90:mk_text_width(ask.yes)+32,nw=mk_text_width(ask.no)+32<90?90:mk_text_width(ask.no)+32,ow=mk_text_width(ask.other)+32<90?90:mk_text_width(ask.other)+32;
 mk_box(x+4,y+4,w,h,0x0c1218);mk_box(x,y,w,h,0x5a7484);mk_box(x+1,y+1,w-2,h-2,MK_PANEL);for(int i=0;i<n;++i)draw_n(x+20,y+18+i*lh,line[i],strlen(line[i]),MK_WHITE);
 int which=0;const int by=y+h-46;int bx=x+w-20;if(*ask.other){bx-=ow;if(button(bx,by,ow,30,ask.other,false,true))which=3;bx-=10;}if(*ask.no){bx-=nw;if(button(bx,by,nw,30,ask.no,false,true))which=2;bx-=10;}if(button(bx-yw,by,yw,30,ask.yes,true,true))which=1;
 if(!painting){if(in.key=='\n')which=1;else if(in.key==MK_ESC)which=*ask.other?3:*ask.no?2:1;if(which){ask.open=false;ask.which=which;ask.answered=ask.id!=-1;}in.key=0;in.down=false;}
 size_=s;bold_=b;}
// ---- mouse and keys ----
int mk_key(void){if(!free_input())return 0;const int k=in.key;in.key=0;return k;}
int mk_wheel(void){if(!free_input())return 0;const int w=in.wheel;in.wheel=0;return w;}
int mk_ctrl(void){return in.mods&1;}
int mk_shift(void){return in.mods>>2&1;}
int mk_mouse_x(void){return mouse_x;}
int mk_mouse_y(void){return mouse_y;}
int mk_pressed(int x,int y,int w,int h){if(!clicked(x,y,w,h))return 0;in.down=false;return 1;}
int mk_held(void){return button_down&&!ask.open;}
// ---- files, time, clipboard ----
static char why[200];
void mk_documents(char* to,int room){char t[512]="";call(C_DOCS,u64(t),400);strlcpy(to,!t[0]||t[0]==char(0xff)?"C:":t,size_t(room));}
static void full(const char* name,char (&to)[512]){
 if(strchr(name,':')||strchr(name,'\\')){strlcpy(to,name,sizeof to);return;}
 to[0]=0;call(C_DOCS,u64(to),400);if(!to[0]||to[0]==char(0xff))strlcpy(to,"C:",sizeof to);if(*name){strlcat(to,"\\",sizeof to);strlcat(to,name,sizeof to);}}
static void ask_why(const char* other){why[0]=0;const u64 n=call(C_WHY,u64(why),sizeof why);if(n==0||n>=sizeof why||!why[0])strlcpy(why,other,sizeof why);}
const char* mk_error(void){return why;}
long mk_load(const char* name,void* to,long room){
 char p[512];full(name,p);why[0]=0;const u64 n=call(C_READ,u64(p),u64(to),u64(room));if(n==~1ul){strlcpy(why,"There is no such file.",sizeof why);return -1;}if(n==~2ul){strlcpy(why,"The file is too large.",sizeof why);return -2;}if(n==~0ul){ask_why("The file could not be read.");return -3;}return long(n);}
int mk_save(const char* name,const void* from,long n){char p[512];full(name,p);why[0]=0;if(call(C_WRITE,u64(p),u64(n?from:mail),u64(n))==0)return 1;ask_why("The file could not be saved.");return 0;}
int mk_files(const char* folder,mk_file* to,int room){
 struct Entry{char name[128];uint32_t dir,pad;uint64_t size;};char p[512];full(folder,p);if(room>1024)room=1024;if(room<=0)return 0;
 Entry* e=static_cast<Entry*>(malloc(size_t(room)*sizeof(Entry)));if(!e){strlcpy(why,"There is not enough memory.",sizeof why);return -1;}
 const u64 n=call(C_LIST,u64(p),u64(e),u64(room));if(n==~0ul){free(e);ask_why("The folder could not be read.");return -1;}
 for(u64 i=0;i<n;++i){memcpy(to[i].name,e[i].name,128);to[i].folder=e[i].dir!=0;to[i].size=long(e[i].size);}free(e);return int(n);}
long mk_ms(void){return long(call(C_MS));}
int mk_time(int* h,int* m,int* s){const u64 t=call(C_TIME);if(t==~0ul)return 0;const unsigned v=unsigned(t%1000000);if(h)*h=int(v/10000);if(m)*m=int(v/100%100);if(s)*s=int(v%100);return 1;}
int mk_date(int* y,int* m,int* d){const u64 t=call(C_DATE);if(t==~0ul)return 0;if(y)*y=int(t/10000);if(m)*m=int(t/100%100);if(d)*d=int(t%100);return 1;}
void mk_copy(const char* t){call(C_COPY,u64(t),strlen(t));}
int mk_paste(char* to,int room){if(room<1)return 0;const u64 n=call(C_PASTE,u64(to),u64(room-1));const int k=n>u64(room)?0:int(n);to[k]=0;return k;}

// ---- one event ----
static void run(){nth=0;hot=0;fields_n=0;color=MK_LIGHT;size_=MK_NORMAL;bold_=0;app_draw();ask_box();}
static void handle(){
 run();
 if(tab_to){int i=0;while(i<fields_n&&fields[i]!=tab_to)++i;if(fields_n)mk_focus(fields[(i+(in.mods&4?fields_n-1:1))%fields_n]);tab_to=nullptr;}
 in={};if(ask.answered)run();}                                           // a question was answered: tell the program at once
extern void (*init_from[])(void);extern void (*init_to[])(void);
void mk_main(void){
 const u64 type=mail->type,a=mail->a,b=mail->b,c=mail->c,d=mail->d;mail->ret=0;const int x=int(int64_t(a))-ox,y=int(int64_t(b))-oy;
 if(d){win_w=int(uint32_t(d))-2;win_h=int(d>>32)-32;}
 switch(type){
  case E_START:for(auto f=init_from;f<init_to;++f)(*f)();app_start();break;
  case E_PAINT:painting=true;mk_box(0,0,win_w,win_h,bg);run();painting=false;break;
  case E_KEY:in.key=int(uint8_t(a));in.mods=int(b);handle();break;
  case E_DOWN:mouse_x=in.x=x;mouse_y=in.y=y;in.down=true;button_down=true;in.mods=int(c);handle();break;
  case E_MOVE:mouse_x=x;mouse_y=y;handle();break;
  case E_UP:button_down=false;if(x!=mouse_x||y!=mouse_y){mouse_x=x;mouse_y=y;}handle();break;
  case E_HOVER:{mouse_x=int64_t(a)<0?-1:x;mouse_y=int64_t(a)<0?-1:y;hot_before=hot;handle();mail->ret=hot!=hot_before;break;}
  case E_WHEEL:in.wheel=int(int64_t(a));handle();break;
  case E_CLOSE:if(app_close())quitting=true;break;
  case E_OPEN:{static char p[512];if(call(C_WHICH,u64(p),sizeof p))app_open(p);break;}
  case E_CRASH:app_crash(a);break;
  case E_TICK:app_tick(int(a));break;
  default:break;}
 if(quitting)call(C_QUIT);call(C_RETURN);}
__asm__(".globl _start\n_start:\n and $-16,%rsp\n xor %ebp,%ebp\n call mk_main\n ud2\n");
}
