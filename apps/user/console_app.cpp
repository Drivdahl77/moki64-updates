// MOKI 64 0.66.48: the Console window as a program outside the kernel (installed as C:\APPS\CONSOLE.APP; the fourteenth program slot).
// It draws the window, edits the command line (cursor keys, Insert, Delete, Home, End, history with Up and Down) and scrolls (PgUp, PgDn,
// the wheel). The words of the commands live in the kernel's scrolling text; a command line is handed to the kernel with call 97 and the
// kernel runs it after this program has returned. See kernel/conp.inc for the calls (97 to 101).
#include "sys.h"
#include <stdint.h>
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(14ull<<39)+0x10000000ull,"The Console lives in slot 14: its mail page is 256 MB above 14<<39");
extern "C" void* memset(void* p,int v,unsigned long n){unsigned char* b=(unsigned char*)p;for(unsigned long i=0;i<n;++i)b[i]=(unsigned char)v;return p;}
extern "C" void* memcpy(void* d,const void* s,unsigned long n){unsigned char* a=(unsigned char*)d;const unsigned char* b=(const unsigned char*)s;for(unsigned long i=0;i<n;++i)a[i]=b[i];return d;}
#endif
enum {SYS_CON_SUBMIT=97,SYS_CON_FETCH=98,SYS_CON_INFO=99,SYS_CON_ROW=100,SYS_CON_HISTORY=101};
enum Ev{PE_PAINT=1,PE_KEY=2,PE_WHEEL=8,PE_OPEN=9};
constexpr unsigned input_max=1023;
constexpr unsigned line_cap=256;                 // the kernel keeps at most 240 characters on a line
// ---- what this program remembers ---------------------------------------------------------------------------
static char in[input_max+2],draft[input_max+2];
static unsigned n=0,pos=0;
static bool insert_mode=true,overflow=false,dirty=false,focused=false;
static int scroll=0,win_h=500;
static unsigned history_index=0;
static uint8_t lc[512];                          // a line from the kernel: characters, then colours at +256
static uint8_t row_c[line_cap+input_max+8],row_t[line_cap+input_max+8];
static uint32_t info[4];
static unsigned slen(const char* s){unsigned k=0;while(s[k])++k;return k;}
static void box(int x,int y,int w,int h,uint32_t rgb){sys5(SYS_BOX,u64(int64_t(x)),u64(int64_t(y)),u64(int64_t(w)),u64(int64_t(h)),rgb);}
static void get_info(){sys3(SYS_CON_INFO,(u64)info,0,0);}
// The k-th line from the bottom as it shows: for the last one, what is typed so far is on the end and there is room for the cursor.
// Returns the length, or -1 past the top. `base_len` is the length of the kernel's part.
static int get_line(unsigned k,unsigned& base_len,bool busy){
 const u64 r=sys3(SYS_CON_FETCH,k,(u64)lc,0);
 if(r==~0ul)return -1;
 unsigned len=unsigned(r);base_len=len;
 for(unsigned i=0;i<len;++i){row_c[i]=lc[i];row_t[i]=lc[256+i];}
 if(k==0&&!busy){
  for(unsigned i=0;i<n;++i){row_c[len+i]=uint8_t(in[i]);row_t[len+i]=0;}
  len+=n;row_c[len]=' ';row_t[len]=0;++len;
 }
 return int(len);
}
static void paint(int w,int h){
 win_h=h;
 const int x0=4,y0=34,bw=w-8,bh=h-38;
 box(x0,y0,bw,bh,0x000000);
 const int cols=(bw-8)/10,rows=(bh-8)/20;
 if(cols<8||rows<2||cols>int(line_cap))return;
 const int px=x0+4,py=y0+4;
 get_info();const unsigned count=info[0];const bool busy=info[1]!=0;
 for(int pass=0;pass<2;++pass){
  int g=0;bool ran_out=true;
  for(unsigned k=0;k<count;++k){
   if(g-scroll>=rows){ran_out=false;break;}
   unsigned base=0;const int len=get_line(k,base,busy);if(len<0)break;
   const int segs=len?(len+cols-1)/cols:1;
   const unsigned cursor_at=base+pos;
   for(int seg=segs-1;seg>=0;--seg,++g){
    const int srow=rows-1-(g-scroll);
    if(srow<0||srow>=rows)continue;
    const int from=seg*cols;int cnt=len-from;if(cnt>cols)cnt=cols;
    if(cnt>0)sys5(SYS_CON_ROW,u64(int64_t(px)),u64(int64_t(py+srow*20)),(u64)(row_c+from),(u64)(row_t+from),u64(cnt));
    if(k==0&&!busy&&scroll==0&&focused&&int(cursor_at)/cols==seg)box(px+int(cursor_at)%cols*10,py+srow*20+17,10,2,0xe8ecf0);
   }
  }
  // scrolled further than there is text: pull back and draw again
  if(pass==0&&ran_out&&scroll>0&&g-scroll<rows){scroll=g>rows?g-rows:0;box(x0,y0,bw,bh,0x000000);continue;}
  break;
 }
}
static void submit(){
 sys3(SYS_CON_SUBMIT,(u64)in,n,overflow?1:0);
 n=pos=0;in[0]=draft[0]=0;overflow=false;scroll=0;
 history_index=~0u;                      // past the end: the next key puts it at the end of the history, which the kernel has added to by then
}
static void recall(unsigned idx,unsigned count){
 if(idx<count){char t[input_max+2];sys3(SYS_CON_HISTORY,idx,(u64)t,sizeof t);unsigned l=slen(t);for(unsigned i=0;i<=l;++i)in[i]=t[i];n=pos=l;}
 else{unsigned l=slen(draft);for(unsigned i=0;i<=l;++i)in[i]=draft[i];n=pos=l;}
 overflow=false;
}
static void key(char c){
 const int page=(win_h-46)/20-1;
 if(c==12){scroll+=page>1?page:1;dirty=true;return;}
 if(c==13){scroll-=page>1?page:1;if(scroll<0)scroll=0;dirty=true;return;}
 if(c==17||c==14||c==15||c==16)return;
 scroll=0;dirty=true;
 get_info();const unsigned count=info[2];
 if(history_index>count)history_index=count;
 if(c=='\n'){submit();return;}
 if(c==1||c==2){
  if(history_index==count){for(unsigned i=0;i<=n;++i)draft[i]=in[i];}
  if(c==1&&history_index)--history_index;else if(c==2&&history_index<count)++history_index;
  recall(history_index,count);
 }
 else if(c==3){if(pos)--pos;}
 else if(c==4){if(pos<n)++pos;}
 else if(c==5)pos=0;
 else if(c==6)pos=n;
 else if(c==11)insert_mode=!insert_mode;
 else if(c==27){n=pos=0;in[0]=0;overflow=false;history_index=count;draft[0]=0;}
 else if(c=='\b'){if(pos){--pos;for(unsigned i=pos;i<n;++i)in[i]=in[i+1];--n;overflow=false;}}
 else if(c==7){if(pos<n){for(unsigned i=pos;i<n;++i)in[i]=in[i+1];--n;overflow=false;}}
 else if(c>=32&&c<=126){
  if(!insert_mode&&pos<n)in[pos++]=c;
  else if(n<input_max){for(unsigned i=n+1;i>pos;--i)in[i]=in[i-1];in[pos++]=c;++n;}
  else overflow=true;
 }
 in[n]=0;
}
extern "C" void app_event(){
 Mail* m=mail();
 switch(m->type){
  case PE_PAINT:focused=m->c!=0;paint(int(m->a),int(m->b));break;
  case PE_KEY:key(char(m->a));break;
  case PE_WHEEL:scroll+=3*int(int64_t(m->a));if(scroll<0)scroll=0;dirty=true;break;
  case PE_OPEN:dirty=true;break;
  default:break;
 }
 m->ret=dirty?1u:0u;dirty=false;
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
