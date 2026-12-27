// MOKI 64 0.66.26: the Player as a program outside the kernel. It is the window, the folder list and the playlist of the old
// built-in Player (kernel/player.inc). The sound chip stays in the kernel; the program starts, pauses and stops songs with
// calls 38 to 42 and asks how far the song has got. It draws with the kernel's box and text calls (3 and 4).
// The kernel keeps this program loaded after the window is closed while a song is playing, and calls it with a tick.
#include "sys.h"
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(7ull<<39)+0x10000000ull,"the Player lives in slot 7: its mail page is 256 MB above 7<<39");
#endif
#ifndef HOST_SHIM
extern "C" void* memset(void* p,int v,unsigned long n){unsigned char* b=(unsigned char*)p;for(unsigned long i=0;i<n;++i)b[i]=(unsigned char)v;return p;}
extern "C" void* memcpy(void* d,const void* s,unsigned long n){unsigned char* a=(unsigned char*)d;const unsigned char* b=(const unsigned char*)s;for(unsigned long i=0;i<n;++i)a[i]=b[i];return d;}
#endif

enum {SYS_SND_PLAY=38,SYS_SND_CTL=39,SYS_SND_STATUS=40,SYS_SND_FORMAT=41,SYS_MUSIC_ROOT=42,SYS_SET_CLIP=43,SYS_EQ_SET=117,SYS_EQ_METERS=118};
enum Ev{PE_PAINT=1,PE_KEY=2,PE_CLICK=3,PE_HOVER=4,PE_DRAG=6,PE_RELEASE=7,PE_WHEEL=8,PE_OPEN=9,PE_TICK=11};
// ---- drawing -------------------------------------------------------------------------------------------
struct UText{int x,y,size,bold;unsigned color;int maxw;char text[96];};
static void copy_text(char* d,const char* s,unsigned cap){unsigned i=0;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;if(!cap)return;}
static unsigned slen(const char* s){unsigned n=0;while(s[n])++n;return n;}
static void append(char* d,unsigned cap,const char* s){unsigned n=slen(d);copy_text(d+n,s,cap>n?cap-n:0);}
static char fold(char c){return c>='a'&&c<='z'?char(c-32):c;}
static bool same(const char* a,const char* b){unsigned i=0;for(;a[i]&&b[i];++i)if(fold(a[i])!=fold(b[i]))return false;return a[i]==b[i];}
static void box(int x,int y,int w,int h,unsigned rgb){if(w<=0||h<=0)return;sys5(SYS_BOX,(u64)(unsigned)x,(u64)(unsigned)y,(u64)(unsigned)w,(u64)(unsigned)h,rgb);}
static int text(int x,int base,int size,int bold,const char* s,unsigned rgb,int maxw=0){
 UText t;t.x=x;t.y=base;t.size=size;t.bold=bold;t.color=rgb;t.maxw=maxw;copy_text(t.text,s,sizeof t.text);
 return (int)sys3(SYS_TEXT,(u64)&t,0,0);}
static int text_width(int size,int bold,const char* s){UText t;t.x=t.y=0;t.size=size;t.bold=bold;t.color=0;t.maxw=0;copy_text(t.text,s,sizeof t.text);return (int)sys3(SYS_TEXTW,(u64)&t,0,0);}
static void metrics(int size,int bold,int& asc,int& desc){const u64 m=sys3(SYS_METRICS,(u64)size,(u64)bold,0);asc=(int)(m>>16);desc=(int)(m&0xffff);}
static void set_clip(int x,int y,int w,int h){sys5(SYS_SET_CLIP,(u64)(unsigned)x,(u64)(unsigned)y,(u64)(unsigned)w,(u64)(unsigned)h,0);}
static unsigned lerp(unsigned a,unsigned b,int num,int den){
 unsigned out=0;for(int s=16;s>=0;s-=8){const int x=(int)((a>>s)&255),y=(int)((b>>s)&255);out|=(unsigned)(x+(y-x)*num/den)<<s;}return out;}
struct Rect{int x,y,w,h;};
static bool inside(const Rect& r,int x,int y){return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
static void button(const Rect& r,const char* label,unsigned bg,unsigned ink,bool hot,int size){
 const unsigned face=hot?lerp(bg,0xffffff,1,6):bg;
 box(r.x,r.y,r.w,r.h,face);box(r.x,r.y,r.w,1,lerp(face,0xffffff,1,5));box(r.x,r.y+r.h-1,r.w,1,lerp(face,0,1,4));
 int asc,desc;metrics(size,0,asc,desc);
 const int tw=text_width(size,0,label);
 text(r.x+(r.w-tw)/2,r.y+(r.h+asc-desc)/2,size,0,label,ink,r.w-4);
}
static void decimal(unsigned long v,char* out){char t[24];int n=0;do{t[n++]=char('0'+v%10);v/=10;}while(v);for(int i=0;i<n;++i)out[i]=t[n-1-i];out[n]=0;}

// ---- the Player's state -------------------------------------------------------------------------------
constexpr int pl_row=30,pl_sb=14,pl_panel=120,pl_max=96,pl_name=64,pl_path=200;
struct Entry{char name[128];unsigned dir,pad;u64 size;};            // what call 21 gives for each item (include/progfs.hpp)
struct Item{char name[pl_name];bool dir;unsigned size;};
static bool started=false;
static int tab,n,sel,top,hover,win_w=760,win_h=560;
static char folder[pl_path],root[pl_path],note[120],qfolder[pl_path],playing[pl_name];
static char qnames[pl_max][pl_name];
static int qn,qat,output,last_click;
static Item items[pl_max];
static Entry entries[1024];
static unsigned st_state,st_volume,st_sec,st_len,st_prog;static bool st_held;
static unsigned shown_second,shown_state;
static unsigned fmt_ch,fmt_rate,fmt_bits;

static bool is_wav(const char* s){const unsigned k=slen(s);return k>4&&s[k-4]=='.'&&((fold(s[k-3])=='W'&&fold(s[k-2])=='A'&&fold(s[k-1])=='V')||(fold(s[k-3])=='M'&&fold(s[k-2])=='P'&&s[k-1]=='3'));}     // 0.86.0: MP3 songs too
static void join(const char* f,const char* name,char* out,unsigned cap){
 copy_text(out,f,cap);const unsigned k=slen(out);if(k&&out[k-1]!='\\')append(out,cap,"\\");append(out,cap,name);}
static bool is_b(){return folder[0]=='B'||folder[0]=='b';}
static bool is_d(){return folder[0]=='D'||folder[0]=='d';}
static bool st_disc,shown_disc;                                         // is there a disc in D:?
static bool st_drive,shown_drive;                                       // is there a thumb drive in B:?
static bool is_z(){return folder[0]=='Z'||folder[0]=='z';}
static bool at_root(){return slen(folder)<=slen(root);}
// ---- the kernel's sound ---------------------------------------------------------------------------------
static u64 pending;                                                    // finished (8) and broken (16) come once from the kernel: keep them until a tick uses them
static void status(){
 const u64 v=sys3(SYS_SND_STATUS,0,0,0);
 st_state=(unsigned)(v&3);st_held=(v>>2)&1;st_volume=(unsigned)((v>>8)&127);st_drive=(v>>5)&1;st_disc=(v>>6)&1;
 st_sec=(unsigned)((v>>16)&0xfffff);st_len=(unsigned)((v>>36)&0xfffff);st_prog=(unsigned)(v>>56);
 pending|=v&0x18;
}
// ---- the folder list ------------------------------------------------------------------------------------
static void load(){
 n=0;sel=-1;top=0;note[0]=0;
 char err[160];
 const u64 c=sys3(21,(u64)folder,(u64)entries,1024);
 if(c==~0ull){
  if(is_z())copy_text(note,"Z: is not connected. In the Console, type SMB MOUNT Z: to connect to the Dell.",sizeof note);
  else if(is_d())copy_text(note,"Put a disc in the drive to see its songs here.",sizeof note);
  else if(is_b())copy_text(note,"Plug in a thumb drive to see its songs here.",sizeof note);
  else{sys3(28,(u64)err,sizeof err,0);copy_text(note,"That folder is not there yet. Make it in Files and put songs in it.",sizeof note);}
 }else for(u64 i=0;i<c&&n<pl_max;++i){
  const Entry& e=entries[i];
  if(e.name[0]=='.')continue;
  if(!e.dir&&!is_wav(e.name))continue;
  Item& it=items[n++];copy_text(it.name,e.name,sizeof it.name);it.dir=e.dir!=0;it.size=e.size>0xffffffffull?0xffffffffu:(unsigned)e.size;
 }
 for(int i=1;i<n;++i){
  Item t=items[i];int j=i-1;
  auto before=[&](const Item& a,const Item& b){
   if(a.dir!=b.dir)return a.dir;
   for(unsigned k=0;;++k){const char x=fold(a.name[k]),y=fold(b.name[k]);if(x!=y)return x<y;if(!x)return false;}
  };
  while(j>=0&&before(t,items[j])){items[j+1]=items[j];--j;}
  items[j+1]=t;
 }
}
static void tab_root(int t,char* out,unsigned cap){
 if(t==0){if(sys3(SYS_MUSIC_ROOT,(u64)out,cap,0)==~0ull)copy_text(out,"C:\\MUSIC",cap);}
 else if(t==1)copy_text(out,"C:\\SHARED\\MUSIC",cap);
 else if(t==2)copy_text(out,"Z:\\",cap);
 else if(t==3)copy_text(out,"B:\\",cap);
 else copy_text(out,"D:\\",cap);
}
static void select_tab(int t){tab=t;tab_root(t,root,sizeof root);copy_text(folder,root,sizeof folder);load();}
static void go_up(){
 if(at_root())return;
 unsigned k=slen(folder);
 while(k&&folder[k-1]=='\\')--k;
 while(k&&folder[k-1]!='\\')--k;
 if(k&&folder[k-1]=='\\'&&k>3)--k;
 folder[k]=0;
 if(slen(folder)<slen(root))copy_text(folder,root,sizeof folder);
 load();
}
static void enter(int k){
 if(k<0||k>=n||!items[k].dir)return;
 char p[pl_path+pl_name];join(folder,items[k].name,p,sizeof p);
 if(slen(p)+1>=sizeof folder)return;
 copy_text(folder,p,sizeof folder);load();
}
// ---- playing --------------------------------------------------------------------------------------------
static bool play_queue(int i){
 if(i<0||i>=qn){sys3(SYS_SND_CTL,0,0,0);playing[0]=0;qat=-1;return false;}
 char p[pl_path+pl_name];join(qfolder,qnames[i],p,sizeof p);
 const bool ok=sys3(SYS_SND_PLAY,(u64)p,(u64)output,0)==0;
 if(ok){qat=i;copy_text(playing,qnames[i],sizeof playing);note[0]=0;}
 else{
  qat=-1;playing[0]=0;char why[120];why[0]=0;sys3(28,(u64)why,sizeof why,0);
  copy_text(note,why[0]?why:"That song could not be played.",sizeof note);
 }
 shown_second=0xffffffffu;return ok;
}
static void play_row(int k){
 if(k<0||k>=n||items[k].dir)return;
 qn=0;int at=-1;copy_text(qfolder,folder,sizeof qfolder);
 for(int i=0;i<n;++i){if(items[i].dir)continue;if(i==k)at=qn;copy_text(qnames[qn++],items[i].name,pl_name);}
 play_queue(at);
}
static void toggle(){
 status();
 if(st_state==1){sys3(SYS_SND_CTL,1,0,0);return;}
 if(st_state==2){sys3(SYS_SND_CTL,2,0,0);return;}
 int k=sel;
 if(k<0||k>=n||items[k].dir){k=-1;for(int i=0;i<n;++i)if(!items[i].dir){k=i;break;}}
 if(k<0){copy_text(note,"There are no songs in this folder.",sizeof note);return;}
 sel=k;play_row(k);
}
static void stop_button(){sys3(SYS_SND_CTL,0,0,0);playing[0]=0;qat=-1;}
static void step(int dir){
 status();
 if(st_state==0||qat<0)return;
 if(dir<0&&st_sec>=3){play_queue(qat);return;}      // like a CD player: a few seconds in, Previous restarts
 const int to=qat+dir;
 if(to<0)play_queue(qat);else play_queue(to);
}
static void volume(int delta){
 status();int v=(int)st_volume+delta;if(v<0)v=0;if(v>100)v=100;sys3(SYS_SND_CTL,3,(u64)v,0);
}
static void activate(int k){if(k<0||k>=n)return;if(items[k].dir)enter(k);else play_row(k);}

// ---- the equalizer (0.100.0) --------------------------------------------------------------------------------
// Six sliders for what comes out of the speaker; the songs' files are never changed. Settings have names (one for each speaker,
// or for headphones) and are kept in PLAYEREQ.TXT in the person's folder. The kernel does the work (include/player_eq.hpp).
constexpr int eq_bands=6,eq_max=5,eq_most=12,eq_name=16;
struct EqSet{char name[eq_name];signed char db[eq_bands];};
static EqSet eqs[eq_max];static int eq_n,eq_use,eq_band,eq_drag;static bool eq_on,eq_open,eq_keys,eq_unsaved;
static int eq_naming;                                                  // 0 no, 1 the name of a new setting, 2 a new name for this one
static char eq_typed[eq_name];
static int eq_level[eq_bands],eq_hx,eq_hy;                             // what the meters show, 0 to 132; where the pointer is
static const char eq_mark[]="# PLAYER EQ 1";                           // the kernel looks for these words in PLAYER.APP: a copy without them is from before the equalizer
static void eq_send(){
 u64 v=eq_on?1ul<<48:0;for(int b=0;b<eq_bands;++b)v|=(u64)(unsigned char)eqs[eq_use].db[b]<<(8*b);
 sys3(SYS_EQ_SET,v,0,0);
}
static void eq_path(char* out,unsigned cap){
 char t[pl_path];tab_root(0,t,sizeof t);unsigned k=slen(t);while(k&&t[k-1]!='\\')--k;
 t[k]=0;copy_text(out,k>3?t:"C:\\SYSTEM\\",cap);append(out,cap,"PLAYEREQ.TXT");
}
static void eq_defaults(){
 static const signed char pill[eq_bands]={-4,-2,0,0,0,0};
 eq_n=2;eq_use=0;eq_on=true;eqs[0]=eqs[1]=EqSet{};
 copy_text(eqs[0].name,"Headphones",eq_name);copy_text(eqs[1].name,"Beats Pill",eq_name);
 for(int b=0;b<eq_bands;++b)eqs[1].db[b]=pill[b];
}
static void eq_save(){
 if(!eq_unsaved)return;
 eq_unsaved=false;
 char t[1024],path[pl_path+16];copy_text(t,eq_mark,sizeof t);
 append(t,sizeof t," (on or off, the one in use, then each setting: 80, 200, 500, 1250, 3150 and 8000 Hz in dB, and its name)\r\n");
 append(t,sizeof t,eq_on?"ON\r\nUSE ":"OFF\r\nUSE ");char nn[12];decimal((unsigned long)eq_use+1,nn);append(t,sizeof t,nn);append(t,sizeof t,"\r\n");
 for(int i=0;i<eq_n;++i){
  append(t,sizeof t,"SET");
  for(int b=0;b<eq_bands;++b){const int g=eqs[i].db[b];append(t,sizeof t,g<0?" -":" ");decimal((unsigned long)(g<0?-g:g),nn);append(t,sizeof t,nn);}
  append(t,sizeof t," ");append(t,sizeof t,eqs[i].name);append(t,sizeof t,"\r\n");
 }
 eq_path(path,sizeof path);
 if(sys3(SYS_FS_WRITE,(u64)path,(u64)t,slen(t))!=0)copy_text(note,"The equalizer settings could not be saved.",sizeof note);
}
static void eq_load(){
 static char t[4096];char path[pl_path+16];eq_defaults();eq_path(path,sizeof path);
 const u64 got=sys3(SYS_FS_READ,(u64)path,(u64)t,sizeof t-1);
 if(got<sizeof t){
  t[got]=0;int c=0,use=0;bool on=true;static EqSet in[eq_max];const char* s=t;
  auto word=[&](const char* w){unsigned i=0;for(;w[i];++i)if(fold(s[i])!=w[i])return false;if(s[i]>' ')return false;s+=i;return true;};
  auto whole=[&](int& v){while(*s==' ')++s;bool minus=false;if(*s=='-'||*s=='+')minus=*s++=='-';if(*s<'0'||*s>'9')return false;v=0;while(*s>='0'&&*s<='9'){if(v<1000)v=v*10+(*s-'0');++s;}if(minus)v=-v;return true;};
  while(*s){
   if(word("ON"))on=true;
   else if(word("OFF"))on=false;
   else if(word("USE")){int v;if(whole(v))use=v-1;}
   else if(c<eq_max&&word("SET")){
    EqSet e{};bool ok=true;
    for(int b=0;b<eq_bands&&ok;++b){int v=0;ok=whole(v);if(v>eq_most)v=eq_most;if(v<-eq_most)v=-eq_most;e.db[b]=(signed char)v;}
    while(*s==' ')++s;
    unsigned k=0;while((unsigned char)*s>=' '){if(k+1<(unsigned)eq_name)e.name[k++]=*s;++s;}
    while(k&&e.name[k-1]==' ')e.name[--k]=0;
    if(ok&&k)in[c++]=e;
   }
   while(*s&&*s!='\n')++s;
   if(*s)++s;
  }
  if(c){eq_n=c;for(int i=0;i<c;++i)eqs[i]=in[i];eq_use=use<0||use>=c?0:use;eq_on=on;}
 }
 eq_unsaved=false;eq_send();
}
static void eq_changed(){eq_unsaved=true;eq_send();}
static void eq_put(int b,int g){
 g=g>eq_most?eq_most:g<-eq_most?-eq_most:g;
 eq_band=b;eq_on=true;if(eqs[eq_use].db[b]==g)return;                   // moving a slider switches the equalizer on: otherwise nothing would be heard
 eqs[eq_use].db[b]=(signed char)g;eq_changed();
}
static void eq_pick(int i){if(i<0||i>=eq_n)return;eq_use=i;eq_changed();}
static void eq_switch(){eq_on=!eq_on;eq_changed();}
static void eq_name_done(){
 hover=-1;
 unsigned k=slen(eq_typed);while(k&&eq_typed[k-1]==' ')eq_typed[--k]=0;
 if(k){
  if(eq_naming==1&&eq_n<eq_max){eqs[eq_n]=eqs[eq_use];eq_use=eq_n++;}   // a new one starts as a copy of the one in use
  copy_text(eqs[eq_use].name,eq_typed,eq_name);eq_changed();eq_save();
 }
 eq_naming=0;
}
static void eq_name_start(int what){if(what==1&&eq_n>=eq_max)return;eq_naming=what;eq_typed[0]=0;if(what==2)copy_text(eq_typed,eqs[eq_use].name,eq_name);}
static void eq_delete(){
 if(eq_n<2)return;
 for(int i=eq_use;i+1<eq_n;++i)eqs[i]=eqs[i+1];
 --eq_n;if(eq_use>=eq_n)eq_use=eq_n-1;
 eq_changed();eq_save();
}
// A new look at the meters: up at once, down slowly.
static bool eq_listen(){
 const u64 v=sys3(SYS_EQ_METERS,0,0,0);bool news=false;
 for(int b=0;b<eq_bands;++b){
  int h=v==~0ull?0:(int)((v>>(8*b))&255);if(h>132)h=132;if(h<eq_level[b]-5)h=eq_level[b]-5;
  if(h!=eq_level[b]){eq_level[b]=h;news=true;}
 }
 return news;
}

// ---- layout (the same as the built-in Player; coordinates are inside the window) -------------------------
constexpr int eq_h=216;                                                // the equalizer, between the list and the panel; in a low window it takes the whole place of the list
struct View{int x,y,w,tabs_y,path_y,lx,ly,lw,lh,sb_x,py,ey;};
static View view(){
 View v{};v.x=8;v.y=31;v.w=win_w-16;
 v.tabs_y=v.y+6;v.path_y=v.tabs_y+28+6;
 v.lx=v.x;v.ly=v.path_y+26+4;v.py=win_h-8-pl_panel;
 v.lw=v.w-pl_sb;v.lh=v.py-6-v.ly;if(v.lh<pl_row)v.lh=pl_row;
 v.ey=v.py-6-eq_h;if(v.ey<v.ly)v.ey=v.ly;
 if(eq_open){v.lh=v.ey-6-v.ly;if(v.lh<2*pl_row)v.lh=0;}
 v.sb_x=v.lx+v.lw;return v;
}
static int rows_of(const View& v){const int r=v.lh/pl_row;return r<1?1:r;}
constexpr int tabs_n=5;                                                // 0.84.2: the fourth is the thumb drive, the fifth the disc
static Rect tab_rect(const View& v,int i){int s=v.w/tabs_n;if(s>158)s=158;return {v.x+i*s,v.tabs_y,s-4,28};}
static Rect up_rect(const View& v){return {v.x,v.path_y,64,26};}
static Rect btn_rect(const View& v,int i){static const int xs[4]={0,84,202,294},ws[4]={76,110,84,76};return {v.x+xs[i],v.py+62,ws[i],44};}
static Rect vol_rect(const View& v){const int x=v.x+390;int w=v.x+v.w-x;if(w<80)w=80;return {x,v.py+88,w,18};}
static Rect out_rect(const View& v){return {v.x+v.w-170,v.path_y,170,26};}
static Rect eq_rect(const View& v){return {v.x+v.w-170-166,v.path_y,162,26};}
// Inside the equalizer: the names along the top, the six sliders, and four buttons at the right.
static Rect eq_chip(const View& v,int i){int s=(v.w-16)/eq_max;if(s>140)s=140;return {v.x+8+i*s,v.ey+8,s-6,26};}
static Rect eq_side(const View& v,int i){return {v.x+v.w-8-100,v.ey+44+i*32,100,26};}      // 0 on/off, 1 Flat, 2 Rename, 3 Delete
static Rect eq_track(const View& v,int b){const int s=(v.w-16-112)/eq_bands;return {v.x+8+b*s+s/2-15,v.ey+62,30,108};}
static Rect eq_column(const View& v,int b){const int s=(v.w-16-112)/eq_bands;return {v.x+8+b*s,v.ey+42,s,eq_h-46};}
static int eq_gain_at(const View& v,int y){const Rect r=eq_track(v,0);const int d=r.y+r.h/2-y;return (d*eq_most*2+(d<0?-(r.h-8)/2:(r.h-8)/2))/(r.h-8);}
static int eq_y(const View& v,int g){const Rect r=eq_track(v,0);return r.y+r.h/2-g*(r.h-8)/(2*eq_most);}
static Rect bar_rect(const View& v){return {v.x,v.py+48,v.w,10};}
static int control_at(int px,int py){
 const View v=view();
 for(int i=0;i<tabs_n;++i)if(inside(tab_rect(v,i),px,py))return 300+i;
 if(inside(up_rect(v),px,py))return 310;
 for(int i=0;i<4;++i)if(inside(btn_rect(v,i),px,py))return 320+i;
 {const Rect r=vol_rect(v);if(inside({r.x,r.y-8,r.w,r.h+16},px,py))return 330;}
 if(inside(out_rect(v),px,py))return 340;
 if(inside(eq_rect(v),px,py))return 350;
 if(eq_open){
  for(int i=0;i<=eq_n&&i<eq_max;++i)if(inside(eq_chip(v,i),px,py))return i<eq_n?360+i:370;
  for(int i=0;i<4;++i)if(inside(eq_side(v,i),px,py))return 380+i;
  for(int b=0;b<eq_bands;++b)if(inside(eq_column(v,b),px,py))return 390+b;
 }
 return -1;
}
static void time_text(unsigned s,char* out,unsigned cap){
 char a[12],b[12];decimal(s/60,a);decimal(s%60,b);
 copy_text(out,a,cap);append(out,cap,":");if(s%60<10)append(out,cap,"0");append(out,cap,b);
}
static void paint_eq(const View& v){
 box(v.x,v.ey,v.w,eq_h,0x23303b);
 for(int i=0;i<=eq_n&&i<eq_max;++i){
  const Rect r=eq_chip(v,i);const bool typing=(eq_naming==1&&i==eq_n)||(eq_naming==2&&i==eq_use);
  if(typing){
   box(r.x,r.y,r.w,r.h,0xf4f6f8);const int tw=text(r.x+6,r.y+18,2,0,eq_typed,0x1b1f23,r.w-14);box(r.x+7+(eq_typed[0]?tw:0),r.y+5,2,16,0x7e5bd0);
  }else if(i<eq_n)button(r,eqs[i].name,i==eq_use?0x7e5bd0:0x31424e,i==eq_use?0xffffff:0xc5d1d9,hover==360+i,2);
  else button(r,"+ New",0x2a3843,0x9fb1bd,hover==370,2);
 }
 static const char* hz[eq_bands]={"80","200","500","1.2k","3.1k","8k"};
 static const char* say[eq_bands]={"Deep bass","Bass","Low mids","Mids","Clarity","Treble"};
 const EqSet& e=eqs[eq_use];
 for(int b=0;b<eq_bands;++b){
  const Rect r=eq_track(v,b),c=eq_column(v,b);const int g=e.db[b],mid=r.y+r.h/2,y=eq_y(v,g);const bool hot=hover==390+b||eq_drag==b;
  char t[12],nn[12];copy_text(t,g>0?"+":g<0?"-":"",sizeof t);decimal((unsigned long)(g<0?-g:g),nn);append(t,sizeof t,nn);
  const unsigned ink=eq_on?0xffffff:0x7b8993;
  text(c.x+(c.w-text_width(2,0,t))/2,v.ey+57,2,0,t,ink);
  box(r.x,r.y,r.w,r.h,0x0f171d);
  const int up=eq_level[b]*r.h/132;
  if(up>0){                                                             // the meter: green, yellow near the top, red at the very top
   const int hi=r.h*120/132,md=r.h*102/132;
   box(r.x+2,r.y+r.h-(up<md?up:md),r.w-4,up<md?up:md,0x2f8f4e);
   if(up>md)box(r.x+2,r.y+r.h-(up<hi?up:hi),r.w-4,(up<hi?up:hi)-md,0xc9a83a);
   if(up>hi)box(r.x+2,r.y+r.h-up,r.w-4,up-hi,0xc8503c);
  }
  box(r.x-4,mid,r.w+8,1,0x6b7f8c);                                      // no change
  box(r.x-6,y-5,r.w+12,10,hot?0xffffff:eq_on?0xd5dde3:0x7b8993);box(r.x-6,y,r.w+12,1,0x23303b);
  if(eq_keys&&b==eq_band)box(r.x-6,y+7,r.w+12,2,0x8e6fe0);
  text(c.x+(c.w-text_width(2,0,hz[b]))/2,v.ey+187,2,0,hz[b],0xc9d6df);
  text(c.x+(c.w-text_width(1,0,say[b]))/2,v.ey+205,1,0,say[b],0x9fb1bd,c.w);
 }
 button(eq_side(v,0),eq_on?"EQ is on":"EQ is off",eq_on?0x2f8f4e:0x31424e,0xffffff,hover==380,2);
 button(eq_side(v,1),"Flat",0x31424e,0xffffff,hover==381,2);
 button(eq_side(v,2),"Rename",0x31424e,0xffffff,hover==382,2);
 button(eq_side(v,3),"Delete",0x31424e,eq_n<2?0x5c6973:0xffffff,hover==383&&eq_n>1,2);
}
static void paint(){
 status();
 const View v=view();
 static const char* tab_names[tabs_n]={"My Music","Shared Music","The Dell (Z:)","Thumb Drive","Disc"};
 for(int i=0;i<tabs_n;++i)button(tab_rect(v,i),tab_names[i],i==tab?0x3d718a:0x2f3e4a,i==tab?0xffffff:0xc5d1d9,hover==300+i,2);
 button(up_rect(v),"Up",0x2f3e4a,at_root()?0x5c6973:0xd5dde3,hover==310&&!at_root(),2);
 text(v.x+76,v.path_y+19,3,0,folder,0xc9d6df,v.w-80-176-166);
 {char t[32];copy_text(t,"EQ: ",sizeof t);append(t,sizeof t,eq_on?eqs[eq_use].name:"Off");button(eq_rect(v),t,eq_open?0x7e5bd0:0x2f3e4a,eq_open?0xffffff:0xf3d283,hover==350,2);}
 button(out_rect(v),output==1?"Sound: Speaker":output==2?"Sound: Headphones":"Sound: Auto",0x2f3e4a,0xf3d283,hover==340,2);
 if(eq_open)paint_eq(v);
 // the list
 if(v.lh){
 box(v.lx,v.ly,v.lw,v.lh,0xf4f6f8);
 set_clip(v.lx,v.ly,v.lw,v.lh);
 if(!n){const char* a=note[0]?note:"No songs in this folder.";text(v.lx+16,v.ly+v.lh/2,3,0,a,0x3d5566,v.lw-32);}
 for(int k=top;k<n;++k){
  const int y=v.ly+(k-top)*pl_row;if(y>=v.ly+v.lh)break;
  const Item& it=items[k];const bool s=k==sel;
  const bool now=!it.dir&&st_held&&playing[0]&&same(it.name,playing)&&same(folder,qfolder);
  box(v.lx,y,v.lw,pl_row-1,s?0x3d718a:(k&1)?0xffffff:0xf4f6f8);
  box(v.lx,y+pl_row-1,v.lw,1,0xdde3e8);
  if(it.dir){box(v.lx+12,y+9,22,14,0xe0b858);box(v.lx+12,y+6,10,4,0xf3d283);}
  else{box(v.lx+12,y+6,18,18,0x7e5bd0);box(v.lx+19,y+11,6,8,0xffffff);}
  text(v.lx+44,y+21,4,0,it.name,s?0xffffff:0x1b1f23,v.lw-44-110);
  char info[24];info[0]=0;
  if(now)copy_text(info,st_state==2?"Paused":"Playing",sizeof info);
  else if(!it.dir){char a[12],t[4];decimal(it.size/1048576u,a);decimal((it.size%1048576u)*10u/1048576u,t);copy_text(info,a,sizeof info);append(info,sizeof info,".");append(info,sizeof info,t);append(info,sizeof info," MB");}
  else copy_text(info,"folder",sizeof info);
  text(v.lx+v.lw-100,y+20,2,0,info,now?(s?0xffffff:0x2f8f4e):(s?0xd5e6ee:0x6b7680));
 }
 set_clip(1,31,win_w-2,win_h-32);
 box(v.sb_x,v.ly,pl_sb,v.lh,0xe4e9ed);
 {const int rows=rows_of(v);
  if(n>rows){int th=v.lh*rows/n;if(th<20)th=20;const int ty=v.ly+(v.lh-th)*top/(n-rows);box(v.sb_x+3,ty+2,pl_sb-6,th-4,0x9aabb6);}}
 }
 // the panel: what is playing, the bar, the buttons, the volume
 box(v.x,v.py,v.w,pl_panel,0x23303b);
 {
  const bool on=st_held&&playing[0];
  text(v.x+10,v.py+26,4,1,on?playing:(note[0]&&n?note:"Nothing is playing"),on?0xffffff:0x9fb1bd,v.w-150);
  if(on){
   char a[16],b[16],t[40];time_text(st_sec,a,sizeof a);time_text(st_len,b,sizeof b);
   copy_text(t,a,sizeof t);append(t,sizeof t," / ");append(t,sizeof t,b);
   text(v.x+v.w-10-text_width(2,0,t)-4,v.py+24,2,0,t,0xc9d6df);
   const u64 f=sys3(SYS_SND_FORMAT,0,0,0);
   if(f){
    char s[48],nn[12];fmt_ch=(unsigned)(f&255);fmt_rate=(unsigned)((f>>8)&0xffffffffu);fmt_bits=(unsigned)(f>>40);
    copy_text(s,fmt_ch==1?"Mono":fmt_ch==2?"Stereo":"Surround",sizeof s);append(s,sizeof s,", ");decimal(fmt_rate,nn);append(s,sizeof s,nn);append(s,sizeof s," Hz, ");decimal(fmt_bits,nn);append(s,sizeof s,nn);append(s,sizeof s,"-bit");
    text(v.x+10,v.py+42,2,0,s,0x9fb1bd);
   }
  }
  const Rect bar=bar_rect(v);
  box(bar.x+10,bar.y,bar.w-20,bar.h,0x0f171d);
  if(on)box(bar.x+10,bar.y,(bar.w-20)*(int)st_prog/255,bar.h,0x8e6fe0);
 }
 {static const char* names[4]={"Prev","Play","Stop","Next"};
  for(int i=0;i<4;++i){
   const char* label=names[i];if(i==1)label=st_state==1?"Pause":"Play";
   const bool dim=(i!=1)&&st_state==0;
   button(btn_rect(v,i),label,i==1?0x7e5bd0:0x31424e,dim?0x5c6973:0xffffff,hover==320+i,3);
  }}
 {const Rect r=vol_rect(v);
  char t[24],nn[12];copy_text(t,"Volume ",sizeof t);decimal(st_volume,nn);append(t,sizeof t,nn);append(t,sizeof t,"%");
  text(r.x,v.py+82,2,0,t,0xc9d6df);
  box(r.x,r.y+6,r.w,6,0x0f171d);box(r.x,r.y+6,(int)((long)r.w*st_volume/100),6,0x8e6fe0);
  const int kx=r.x+(int)((long)(r.w-8)*st_volume/100);
  box(kx,r.y,8,r.h,hover==330?0xffffff:0xd5dde3);
 }
 shown_second=st_sec;shown_state=st_state;
}
// ---- events ---------------------------------------------------------------------------------------------
static void reveal(const View& v){const int rows=rows_of(v);if(sel<top)top=sel;if(sel>=top+rows)top=sel-rows+1;if(top<0)top=0;}
static void on_click(int px,int py,int clicks){
 const View v=view();
 const int id=control_at(px,py);
 eq_keys=false;
 if(eq_naming){eq_name_done();if(id==370||id==382)return;}
 if(id==350){eq_open=!eq_open;eq_drag=-1;for(int& l:eq_level)l=0;return;}
 if(id>=360&&id<360+eq_n){eq_pick(id-360);eq_save();if(clicks>=2)eq_name_start(2);return;}
 if(id==370){eq_name_start(1);return;}
 if(id==380){eq_switch();eq_save();return;}
 if(id==381){for(int b=0;b<eq_bands;++b)eqs[eq_use].db[b]=0;eq_changed();eq_save();return;}
 if(id==382){eq_name_start(2);return;}
 if(id==383){eq_delete();return;}
 if(id>=390&&id<390+eq_bands){
  eq_keys=true;eq_band=id-390;eq_drag=eq_band;                          // a double click puts it back to 0
  if(clicks>=2){eq_drag=-1;eq_put(eq_band,0);eq_save();}else eq_put(eq_band,eq_gain_at(v,py));
  return;
 }
 if(eq_open&&py>=v.ey&&py<v.ey+eq_h)return;
 if(id>=300&&id<300+tabs_n){select_tab(id-300);return;}
 if(id==310){go_up();return;}
 if(id==320){step(-1);return;}
 if(id==321){toggle();return;}
 if(id==322){stop_button();return;}
 if(id==323){step(1);return;}
 if(id==340){output=(output+1)%3;status();if(st_state!=0&&qat>=0)play_queue(qat);return;}   // a song that is playing starts again on the new output
 if(id==330){const Rect r=vol_rect(v);int p=(px-r.x)*100/(r.w>0?r.w:1);if(p<0)p=0;if(p>100)p=100;sys3(SYS_SND_CTL,3,(u64)p,0);return;}
 if(inside({v.sb_x,v.ly,pl_sb,v.lh},px,py)){const int rows=rows_of(v);top+=py<v.ly+v.lh/2?-rows:rows;if(top>n-rows)top=n-rows;if(top<0)top=0;return;}
 if(!inside({v.lx,v.ly,v.lw,v.lh},px,py))return;
 const int k=top+(py-v.ly)/pl_row;
 if(k<0||k>=n){sel=-1;return;}
 const bool again=k==sel;
 sel=k;
 if(clicks>=2&&again)activate(k);
}
static void on_key(char c){
 const View v=view();
 if(eq_naming){
  const unsigned k=slen(eq_typed);
  if(c=='\n')eq_name_done();
  else if(c==27)eq_naming=0;
  else if(c==8){if(k)eq_typed[k-1]=0;}
  else if(c>=' '&&c<127&&k+1<(unsigned)eq_name){eq_typed[k]=c;eq_typed[k+1]=0;}
  return;
 }
 if(eq_open&&eq_keys){                                                  // a slider was clicked: the arrow keys are for the sliders until something else is
  if(c==1){eq_put(eq_band,eqs[eq_use].db[eq_band]+1);return;}
  if(c==2){eq_put(eq_band,eqs[eq_use].db[eq_band]-1);return;}
  if(c==3){if(eq_band)--eq_band;return;}
  if(c==4){if(eq_band+1<eq_bands)++eq_band;return;}
  if(c==27){eq_keys=false;return;}
 }
 if(c=='e'||c=='E'){eq_switch();eq_save();return;}
 switch(c){
  case 1:if(sel>0)--sel;else if(n)sel=0;reveal(v);break;
  case 2:if(sel+1<n)++sel;reveal(v);break;
  case 5:if(n){sel=0;reveal(v);}break;
  case 6:if(n){sel=n-1;reveal(v);}break;
  case '\n':activate(sel);break;
  case ' ':toggle();break;
  case 8:go_up();break;
  case 's':case 'S':stop_button();break;
  case 'n':case 'N':step(1);break;
  case 'p':case 'P':step(-1);break;
  case '+':case '=':volume(10);break;
  case '-':case '_':volume(-10);break;
  case 17:load();break;
  default:break;
 }
}
// A song (a path) was opened from Files: show its folder and play it. An empty path only shows the Player.
static void on_open(const char* full){
 if(!full[0]){if(!folder[0])select_tab(0);return;}
 if(fold(full[0])=='D'&&full[1]==':'&&full[2]=='\\'&&!full[3]){status();shown_disc=st_disc;if(st_state==0)select_tab(4);return;}    // a music CD went in: show it (but leave a song that is playing alone)
 unsigned len=slen(full),cut=len;
 while(cut&&full[cut-1]!='\\')--cut;
 if(!cut||len-cut==0||len-cut>=(unsigned)pl_name){copy_text(note,"That file name could not be played.",sizeof note);return;}
 char name[pl_name];copy_text(name,full+cut,sizeof name);
 char f[pl_path];if(cut>=sizeof f){copy_text(note,"That folder name is too long.",sizeof note);return;}
 for(unsigned i=0;i<cut;++i)f[i]=full[i];
 f[cut]=0;
 if(cut>3)f[cut-1]=0;                                 // "C:\MUSIC\" -> "C:\MUSIC", but keep "C:\"
 const char d=full[0]&&full[1]==':'?fold(full[0]):0;
 status();shown_drive=st_drive;shown_disc=st_disc;
 tab=d=='Z'?2:d=='B'?3:d=='D'?4:0;
 copy_text(root,d=='Z'?"Z:\\":d=='B'?"B:\\":d=='D'?"D:\\":"C:\\",sizeof root);
 copy_text(folder,f,sizeof folder);
 load();
 int k=-1;
 for(int i=0;i<n&&k<0;++i)if(!items[i].dir&&same(items[i].name,name))k=i;
 if(k>=0){sel=k;top=k>2?k-2:0;play_row(k);}
 else{qn=1;copy_text(qfolder,folder,sizeof qfolder);copy_text(qnames[0],name,pl_name);play_queue(0);}   // not in the list (a long folder): play just this song
}
// The kernel calls this about ten times a second, window open or not: the next song, a song that stopped answering, the clock.
static void on_tick(Mail* m){
 if(m->a==1){eq_save();return;}                                         // the window closes, and the program may be put away
 status();
 if(eq_unsaved&&eq_drag<0)eq_save();
 const u64 flags=pending;pending=0;
 bool news=false;
 if(st_drive!=shown_drive){                                             // a thumb drive came or went
  shown_drive=st_drive;
  if(!st_drive&&qfolder[0]=='B'){playing[0]=0;qat=-1;}
  if(is_b()){copy_text(folder,root,sizeof folder);load();news=true;}
 }
 if(flags&8){if(qat+1<qn)play_queue(qat+1);else{playing[0]=0;qat=-1;}status();}
 if(flags&16){playing[0]=0;qat=-1;copy_text(note,"The song stopped answering, so the Player stopped.",sizeof note);}
 if(st_disc!=shown_disc){
  shown_disc=st_disc;
  if(!st_disc&&qfolder[0]=='D'){playing[0]=0;qat=-1;}
  if(is_d()){copy_text(folder,root,sizeof folder);load();news=true;}
 }
 if(eq_open&&eq_listen())news=true;
 m->ret=(eq_open?2:0)|((news||flags||st_sec!=shown_second||st_state!=shown_state)?1:0);
}

#ifdef HOST_SHIM
extern char host_path[];static const char* mail_path(){return host_path;}
#else
static const char* mail_path(){return (const char*)(MAIL_ADDR+0x800);}
#endif
extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;output=0;qat=-1;sel=-1;pending=0;hover=-1;shown_second=0xffffffffu;shown_state=9;tab=0;folder[0]=0;root[0]=0;note[0]=0;playing[0]=0;qn=0;last_click=-1;eq_drag=-1;eq_load();select_tab(0);status();shown_drive=st_drive;shown_disc=st_disc;}
 switch(m->type){
  case PE_PAINT:win_w=(int)m->a;win_h=(int)m->b;paint();break;
  case PE_KEY:on_key((char)m->a);break;
  case PE_CLICK:on_click((int)(long)m->a,(int)(long)m->b,(int)m->c);break;
  case PE_DRAG:if(eq_drag>=0){const int was=eqs[eq_use].db[eq_drag];eq_put(eq_drag,eq_gain_at(view(),(int)(long)m->b));m->ret=was!=eqs[eq_use].db[eq_drag];}break;
  case PE_RELEASE:if(eq_drag>=0){eq_drag=-1;eq_save();m->ret=1;}break;
  case PE_HOVER:{eq_hx=(int)(long)m->a;eq_hy=(int)(long)m->b;const int now=(long)m->a<0?-1:control_at((int)(long)m->a,(int)(long)m->b);m->ret=now!=hover;hover=now;break;}
  case PE_WHEEL:{const View v=view();const int over=control_at(eq_hx,eq_hy);if(over>=390){eq_put(over-390,eqs[eq_use].db[over-390]+(int)(long)m->a);break;}const int rows=rows_of(v);top-=(int)(long)m->a;if(top>n-rows)top=n-rows;if(top<0)top=0;break;}
  case PE_OPEN:on_open(mail_path());break;
  case PE_TICK:on_tick(m);break;
 }
 #ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
 #endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
