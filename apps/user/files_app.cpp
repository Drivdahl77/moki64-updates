// MOKI 64 0.66.29: the Files window as a program outside the kernel. It is the window of the old built-in Files (kernel/navigator.inc):
// the drive and folder tree on the left, the address box, Back/Forward/Up/Home/Refresh/New Folder, and the list of files.
// The kernel reads the folders (calls 64 to 69) and still shows the right-click menu and the Copy/Move/Rename/Delete/Properties and
// New Folder boxes; this program tells it which folder is shown and which item is selected.
#include "sys.h"
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(10ull<<39)+0x10000000ull,"Files lives in slot 10: its mail page is 256 MB above 10<<39");
extern "C" void* memset(void* p,int v,unsigned long n){unsigned char* b=(unsigned char*)p;for(unsigned long i=0;i<n;++i)b[i]=(unsigned char)v;return p;}
extern "C" void* memcpy(void* d,const void* s,unsigned long n){unsigned char* a=(unsigned char*)d;const unsigned char* b=(const unsigned char*)s;for(unsigned long i=0;i<n;++i)a[i]=b[i];return d;}
#endif
enum {SYS_FS_ERRTEXT=28,SYS_FM_LIST=64,SYS_FM_WHERE=65,SYS_FM_SELECT=66,SYS_FM_INFO=67,SYS_FM_DO=68,SYS_FM_LABEL=69,SYS_FM_HOME=82,SYS_FM_VIEW=115,SYS_FM_ICON=116};
enum Ev{PE_PAINT=1,PE_KEY=2,PE_CLICK=3,PE_WHEEL=8,PE_OPEN=9,PE_CONTEXT=13,PE_COMMAND=14};
constexpr unsigned MOD_CTRL=1,MOD_SHIFT=4;
#ifdef HOST_SHIM
extern char host_path[1024];
#endif
constexpr int SIDEBAR=176,ROWS_Y=128,FOOTER=32,ROW_H=24;
constexpr int HISTORY=32,TREE_MAX=256,EXPAND_MAX=24,ITEM_MAX=2048,PATH_MAX=1024;

struct Entry{char name[128];unsigned dir,pad;u64 size;};
struct UIcon{int x,y,w,dir;char name[128];};
struct ULabel{int x,y;unsigned color;int limit,right;char text[256];};
static unsigned slen(const char* s){unsigned n=0;while(s[n])++n;return n;}
static void copystr(char* d,const char* s,unsigned cap){unsigned i=0;if(!cap)return;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;}
static void append(char* d,unsigned cap,const char* s){unsigned n=slen(d);copystr(d+n,s,cap>n?cap-n:0);}
static char fold(char c){return c>='a'&&c<='z'?char(c-32):c;}
static bool same(const char* a,const char* b){while(*a&&fold(*a)==fold(*b)){++a;++b;}return fold(*a)==fold(*b);}
static int name_order(const char* x,const char* y){while(*x&&fold(*x)==fold(*y)){++x;++y;}return int((unsigned char)fold(*x))-int((unsigned char)fold(*y));}
static void decimal(unsigned long v,char* out){char t[24];int n=0;do{t[n++]=char('0'+v%10);v/=10;}while(v);for(int i=0;i<n;++i)out[i]=t[n-1-i];out[n]=0;}
static void box(int x,int y,int w,int h,unsigned rgb){if(w<=0||h<=0)return;sys5(SYS_BOX,(u64)(unsigned)x,(u64)(unsigned)y,(u64)(unsigned)w,(u64)(unsigned)h,rgb);}
static void label(int x,int y,const char* s,unsigned rgb=0xe9eef2,int limit=10000,int right=-1){
 ULabel q;q.x=x;q.y=y;q.color=rgb;q.limit=limit;q.right=right;copystr(q.text,s,sizeof q.text);
 sys3(SYS_FM_LABEL,(u64)&q,0,0);
}
static int clamp_list(int v,int lo,int hi){if(hi<lo)hi=lo;return v<lo?lo:v>hi?hi:v;}

// ---- the state -------------------------------------------------------------------------------------------
static bool started=false;
static int win_w=900,win_h=600,px,py;
static bool key_ctrl=false;
static char path[PATH_MAX]="C:\\";
static char visits[HISTORY][PATH_MAX];
static int visit_count=0,visit_current=0;
static char address[PATH_MAX];
static bool editing_address=false,address_selected=false,location_readable=false,tree_truncated=false;
static int address_cursor=0,tree_top=0,top=0,selected=-1;
static unsigned count=0;
static char error_text[200];static bool has_error=false;
static char title[1100]="Moki Navigator";
static Entry items[ITEM_MAX];
static Entry fetch[ITEM_MAX];
// 0.76.0: several items at once. Ctrl+click adds or removes one, Shift+click takes everything in between, Ctrl+A all. The kernel gets the marks as bits.
static bool marked[ITEM_MAX];static int anchor=-1;static bool key_shift=false;static u64 mark_bits[ITEM_MAX/64];
static int mark_count(){int n=0;for(unsigned i=0;i<count;++i)n+=marked[i];return n;}
struct TreeRow{char location[PATH_MAX];unsigned depth;bool expanded;};
static TreeRow tree[TREE_MAX];
static char expanded[EXPAND_MAX][PATH_MAX];
static int tree_count=0;
static unsigned info=0;

static int visible_rows(){return (win_h-ROWS_Y-FOOTER)/ROW_H;}
// 0.97.0: a folder is shown as a list or as icons; the kernel remembers which. `top` counts lines: of one item in a list, of several in the icon view.
extern "C" const char files_mark[] __attribute__((used))="FILES VIEW 1";    // kernel/fmp.inc looks for this
constexpr int CELL_W=108,CELL_H=94;
static bool icons=false;
static int per_line(){const int n=(win_w-SIDEBAR-28)/CELL_W;return icons?(n<1?1:n):1;}
static int line_h(){return icons?CELL_H:ROW_H;}
static int lines(){const int p=per_line();return (int(count)+p-1)/p;}
static int lines_shown(){const int n=(win_h-ROWS_Y-FOOTER)/line_h();return n<1?1:n;}
static int item_at(int x,int y){                                          // -1: none there
 if(x<SIDEBAR+3||y<ROWS_Y||x>=win_w-20||y>=ROWS_Y+lines_shown()*line_h())return -1;
 const int l=top+(y-ROWS_Y)/line_h();int i=l;
 if(icons){const int k=(x-SIDEBAR-6)/CELL_W;if(x<SIDEBAR+6||k>=per_line())return -1;i=l*per_line()+k;}
 return i<int(count)?i:-1;}
static void set_error(const char* s){copystr(error_text,s,sizeof error_text);has_error=true;}
static void why_error(const char* fallback){char t[160];t[0]=0;sys3(SYS_FS_ERRTEXT,(u64)t,sizeof t,0);set_error(t[0]?t:fallback);}
static void send_title(){sys3(SYS_TITLE,(u64)title,slen(title),0);}
static void send_selection(){
 for(auto& w:mark_bits)w=0;for(unsigned i=0;i<count;++i)if(marked[i])mark_bits[i/64]|=1ul<<(i%64);
 sys3(SYS_FM_SELECT,u64(selected+1),(u64)mark_bits,ITEM_MAX/64);
}
static void clear_marks(){for(auto& b:marked)b=false;}
static void select_item(int i){clear_marks();selected=anchor=i;if(i>=0)marked[i]=true;send_selection();}
static void select_more(int i,bool range){
 if(range){const int from=anchor<0?i:anchor;clear_marks();for(int k=from<i?from:i;k<=(from<i?i:from);++k)marked[k]=true;selected=i;}
 else{if(anchor<0)anchor=i;marked[i]=!marked[i];anchor=i;if(marked[i])selected=i;else{selected=-1;for(unsigned k=0;k<count;++k)if(marked[k])selected=int(k);}}
 send_selection();
}

static bool child_path(char (&out)[PATH_MAX],const char* parent,const char* name){
 unsigned n=slen(parent),m=slen(name);
 if(n+m+(n>3)+1>sizeof out)return false;
 copystr(out,parent,sizeof out);if(n>3)out[n++]='\\';copystr(out+n,name,sizeof out-n);return true;
}
static void parent_path(char* v){unsigned n=slen(v);while(n>3&&v[n-1]!='\\')--n;v[n>3?n-1:3]=0;}
static bool normalize_path(const char* input,char (&target)[PATH_MAX]){
 if(!input[0])return false;
 const char drive=fold(input[0]);
 if(input[1]==':'){
  if(drive!='C'&&drive!='B'&&drive!='D'&&drive!='Z')return false;
  target[0]=drive;target[1]=':';target[2]='\\';target[3]=0;input+=2;
 }else{copystr(target,path,sizeof target);if(*input=='/'||*input=='\\')target[3]=0;}
 unsigned length=slen(target);
 while(*input){
  while(*input=='/'||*input=='\\')++input;
  const char* start=input;
  while(*input&&*input!='/'&&*input!='\\'){if(*input==':')return false;++input;}
  const unsigned part=unsigned(input-start);
  if(!part||(part==1&&start[0]=='.'))continue;
  if(part==2&&start[0]=='.'&&start[1]=='.'){parent_path(target);length=slen(target);continue;}
  if(length+part+(length>3)>=sizeof target)return false;
  if(length>3)target[length++]='\\';
  for(unsigned k=0;k<part;++k)target[length++]=start[k];
  target[length]=0;
 }
 return true;
}
// 0.66.32: a regular user has two places on C: (their own folder and C:\SHARED) and cannot go above them; the kernel enforces it, this keeps the buttons honest.
static char roots[8][PATH_MAX];static int root_count=0;static bool confined=false;
#define home roots[0]
static void query_home(){char t[720];t[0]=0;sys3(SYS_FM_HOME,(u64)t,sizeof t,0);root_count=0;
 for(const char* p=t;*p&&root_count<8;){unsigned n=0;while(*p&&*p!='\n'){if(n+1<sizeof roots[0])roots[root_count][n++]=*p;++p;}roots[root_count][n]=0;if(*p=='\n')++p;if(n)++root_count;}
 confined=root_count>0;}
static bool under(const char* p,const char* root){unsigned n=slen(root);for(unsigned i=0;i<n;++i)if(fold(p[i])!=fold(root[i]))return false;return !p[n]||p[n]=='\\';}
static bool path_ok(const char* p){if(!confined||fold(p[0])!='C')return true;for(int i=0;i<root_count;++i)if(under(p,roots[i]))return true;return false;}
static bool at_top(const char* p){if(!confined||fold(p[0])!='C')return false;for(int i=0;i<root_count;++i)if(same(p,roots[i]))return true;return false;}
// ---- the folder tree ---------------------------------------------------------------------------------------
static int expansion_slot(const char* loc){for(int i=0;i<EXPAND_MAX;++i)if(expanded[i][0]&&same(expanded[i],loc))return i;return -1;}
static bool add_tree_row(int index,const char* loc,unsigned depth){
 if(tree_count==TREE_MAX){tree_truncated=true;return false;}
 for(int i=tree_count++;i>index;--i)tree[i]=tree[i-1];
 TreeRow& r=tree[index];copystr(r.location,loc,sizeof r.location);r.depth=depth;r.expanded=expansion_slot(loc)>=0;return true;
}
static bool expand_tree_row(int index){
 char where[PATH_MAX];copystr(where,tree[index].location,sizeof where);const unsigned depth=tree[index].depth;
 const u64 n=sys5(SYS_FM_LIST,(u64)where,(u64)fetch,ITEM_MAX,0,0);
 if(n==~0ull){why_error("The folder could not be read.");return false;}
 for(unsigned i=0;i<n;++i){
  if(!fetch[i].dir)continue;
  char child[PATH_MAX];
  if(!child_path(child,where,fetch[i].name)){tree_truncated=true;continue;}
  if(!add_tree_row(++index,child,depth+1))break;
 }
 return true;
}
static void clamp_lists(){top=clamp_list(top,0,lines()-lines_shown());tree_top=clamp_list(tree_top,0,tree_count-visible_rows());}
static void rebuild_tree(){
 tree_count=0;tree_truncated=false;info=(unsigned)sys3(SYS_FM_INFO,0,0,0);
 if(confined){for(int i=0;i<root_count;++i)add_tree_row(tree_count,roots[i],0);}
 else add_tree_row(0,"C:\\",0);
 if(info&1)add_tree_row(tree_count,"B:\\",0);
 if(info&32)add_tree_row(tree_count,"D:\\",0);
 if(info&4)add_tree_row(tree_count,"Z:\\",0);
 for(int i=0;i<tree_count;++i)if(tree[i].expanded&&!expand_tree_row(i))tree[i].expanded=false;
 clamp_lists();
}
// ---- the folder on show ------------------------------------------------------------------------------------
static bool load_location(const char* target,bool preserve){
 char want[PATH_MAX];copystr(want,target,sizeof want);
 const u64 n=sys5(SYS_FM_LIST,(u64)want,(u64)fetch,ITEM_MAX,preserve?3u:1u,0);
 if(n==~0ull){why_error("The folder could not be read.");return false;}
 char where[PATH_MAX];const u64 sel=sys3(SYS_FM_WHERE,(u64)where,sizeof where,0);
 copystr(path,where,sizeof path);const bool was=icons;icons=sys3(SYS_FM_VIEW,(u64)path,0,0)==1;if(was!=icons)preserve=false;
 location_readable=true;count=(unsigned)n;
 for(unsigned i=0;i<count;++i)items[i]=fetch[i];
 selected=sel?int(sel)-1:-1;clear_marks();anchor=selected;if(selected>=0&&selected<int(count))marked[selected]=true;send_selection();
 if(!preserve)top=0;
 has_error=false;
 copystr(title,"Moki Navigator - ",sizeof title);append(title,sizeof title,path);
 clamp_lists();
 return true;
}
static void refresh(){
 query_home();if(!path_ok(path)){copystr(path,confined?home:"C:\\",sizeof path);visit_count=0;}   // a different person may have logged in since
 if(load_location(path,visit_count!=0)){
  if(!visit_count){copystr(visits[0],path,sizeof path);visit_count=1;}
 }else{location_readable=false;count=0;selected=-1;top=0;sys3(SYS_FM_SELECT,0,0,0);}
 rebuild_tree();
}
static void navigate(const char* target){
 char normalized[PATH_MAX];
 if(!normalize_path(target,normalized)){set_error("Enter a path on C:, B: or Z:.");return;}
 char previous[PATH_MAX];copystr(previous,path,sizeof previous);
 if(!load_location(normalized,same(path,normalized)))return;
 if(!visit_count){copystr(visits[0],previous,sizeof path);visit_count=1;}
 if(same(previous,path))return;
 visit_count=visit_current+1;
 if(visit_count==HISTORY){for(int i=1;i<visit_count;++i)copystr(visits[i-1],visits[i],sizeof path);--visit_count;}
 visit_current=visit_count++;
 copystr(visits[visit_current],path,sizeof path);
}
static void history_step(int delta){
 const int next=visit_current+delta;
 if(next>=0&&next<visit_count){char t[PATH_MAX];copystr(t,visits[next],sizeof t);if(load_location(t,false))visit_current=next;}
}
static void up(){if(!path[3]||at_top(path))return;char parent[PATH_MAX];copystr(parent,path,sizeof parent);parent_path(parent);navigate(parent);}
static void reveal(){
 if(selected>=0){const int l=selected/per_line();if(l<top)top=l;if(l>=top+lines_shown())top=l-lines_shown()+1;}
 clamp_lists();
}
static void set_view(bool i){icons=sys3(SYS_FM_VIEW,(u64)path,i?2:1,0)==1;top=0;reveal();}
static void cancel_address(){editing_address=false;}
static bool can_create_folder(){
 info=(unsigned)sys3(SYS_FM_INFO,0,0,0);
 if(path[0]=='D')return false;
 if(path[0]=='Z')return location_readable&&(info&4);
 if(path[0]=='B')return location_readable&&(info&1)&&(info&2);
 return location_readable&&(info&8);
}
struct NavControl{int x,w;const char* label;bool enabled;};
static void nav_controls(NavControl (&c)[6]){
 c[0]={10,58,"Back",visit_current>0};c[1]={74,86,"Forward",visit_current+1<visit_count};
 c[2]={166,42,"Up",path[3]!=0&&!at_top(path)};c[3]={214,58,"Home",!same(path,confined?home:"C:\\")};
 c[4]={278,86,"Refresh",true};c[5]={370,116,"New Folder",can_create_folder()};
}
// ---- drawing -----------------------------------------------------------------------------------------------
static void paint_file_icon(int x,int y,const Entry& item){
 if(item.dir){box(x+1,y+4,8,4,0xf8dc86);box(x,y+7,18,12,0xe4b950);box(x+1,y+8,16,2,0xf8dc86);return;}
 const char* ext="";for(const char* p=item.name;*p;++p)if(*p=='.')ext=p+1;
 if(same(ext,"EXE")){box(x,y+3,18,15,0x8fd7bb);box(x+2,y+7,14,9,0x203943);box(x+4,y+9,2,2,0xb3f0d8);box(x+7,y+12,5,1,0xb3f0d8);return;}
 const bool doc=same(ext,"TXT")||same(ext,"MD")||same(ext,"DOC")||same(ext,"DOCX")||same(ext,"TUI");
 const unsigned paper=doc?0xbadffd:0xe0e6ea;
 box(x+2,y+2,10,17,paper);box(x+12,y+6,4,13,paper);box(x+12,y+4,2,2,0x8da3af);
 if(doc){box(x+5,y+9,8,1,0x365575);box(x+5,y+12,8,1,0x365575);box(x+5,y+15,6,1,0x365575);}
}
static void paint_scrollbar(int x,int y,int total,int offset,int visible,int h){
 box(x,y,12,h,0x17242e);
 if(total<=visible)return;
 int thumb=h*visible/total;if(thumb<8)thumb=8;
 box(x+1,y+(h-thumb)*offset/(total-visible),10,thumb,0x6395ae);
}
static int scroll_click(int y,int total,int visible,int h){
 if(total<=visible)return 0;
 int thumb=h*visible/total;if(thumb<8)thumb=8;
 return clamp_list((py-y-thumb/2)*(total-visible)/(h-thumb),0,total-visible);
}
static void paint_files(){
 const int x=0,y=0,w=win_w,r=x+w,body=y+ROWS_Y;
 NavControl controls[6];nav_controls(controls);
 for(const auto& c:controls){
  const int xx=x+c.x;
  if(c.enabled){box(xx,y+37,c.w,30,0x354452);label(xx+8,y+42,c.label,0xffffff,(c.w-12)/10);}
  else{box(xx,y+37,c.w,30,0x293640);label(xx+8,y+42,c.label,0x8696a2);}
 }
 const int columns=(w-32)/10;
 const int offset=editing_address&&address_cursor>=columns?address_cursor-columns+1:0;
 box(x+10,y+74,w-20,26,editing_address?0x15232d:0x304657);
 if(editing_address&&address_selected)box(x+15,y+76,10*clamp_list(int(slen(address))-offset,0,columns),22,0x345c73);
 label(x+16,y+77,(editing_address?address:path)+offset,0xe9eef2,columns);
 if(editing_address)box(x+16+(address_cursor-offset)*10,y+96,9,1,0xffffff);
 label(x+10,y+104,"Folders",0x98b4c6);
 label(x+SIDEBAR+13,y+104,"Name",0x98b4c6);
 for(int k=0;k<2;++k){                                                    // the two buttons for the view
  const int bx=r-74+k*30,by=y+103;const bool on=icons==(k==1);const unsigned ink=on?0xffffff:0x98b4c6;box(bx,by,27,21,on?0x3f7391:0x293640);
  if(k)for(int j=0;j<4;++j)box(bx+7+(j&1)*8,by+4+(j>>1)*8,5,5,ink);
  else for(int j=0;j<3;++j){box(bx+6,by+4+j*5,3,3,ink);box(bx+11,by+5+j*5,10,1,ink);}}
 box(x+SIDEBAR-3,body-24,1,win_h-ROWS_Y-FOOTER+24,0x627685);
 const int visible=visible_rows();
 for(int n=0;n<visible&&tree_top+n<tree_count;++n){
  const TreeRow& row=tree[tree_top+n];
  const int xx=x+9+int(row.depth<5?row.depth:5)*10,yy=body+n*ROW_H;
  if(same(row.location,path))box(x+5,yy,SIDEBAR-25,ROW_H,0x345c73);
  label(xx,yy,row.expanded?"-":"+",0xb9dce8);
  const char* name=row.location;
  if(row.depth){for(const char* c=name;*c;++c)if(*c=='\\')name=c+1;}
  else name=row.location[0]=='C'&&row.location[3]?row.location+(row.location[3]=='U'||row.location[3]=='u'?9:3):row.location[0]=='C'?"C: JoeFS":row.location[0]=='Z'?"Z: Dell":row.location[0]=='D'?"D: Disc":"B: Drive";
  label(xx+15,yy,name,0xffffff,10000,x+SIDEBAR-21);
 }
 if(icons)for(int n=0;n<lines_shown()*per_line()&&top*per_line()+n<int(count);++n){
  const int i=top*per_line()+n,xx=x+SIDEBAR+6+n%per_line()*CELL_W,yy=body+n/per_line()*CELL_H;
  if(marked[i]||i==selected)box(xx+1,yy,CELL_W-2,CELL_H-3,0x345c73);
  UIcon q;q.x=xx;q.y=yy;q.w=CELL_W;q.dir=int(items[i].dir);copystr(q.name,items[i].name,sizeof q.name);sys3(SYS_FM_ICON,(u64)&q,0,0);
 }
 else for(int n=0;n<visible&&top+n<int(count);++n){
  const int i=top+n,yy=body+n*ROW_H;
  if(marked[i]||i==selected)box(x+SIDEBAR+3,yy,w-SIDEBAR-24,ROW_H,0x345c73);
  paint_file_icon(x+SIDEBAR+12,yy+2,items[i]);
  label(x+SIDEBAR+36,yy+2,items[i].name,0xffffff,10000,r-22);
 }
 if(!count)label(x+SIDEBAR+12,body,"Empty folder");
 paint_scrollbar(x+SIDEBAR-18,body,tree_count,tree_top,visible,visible*ROW_H);
 paint_scrollbar(r-17,body,lines(),top,lines_shown(),visible*ROW_H);
 char status[1150]="",number[24];
 if(has_error)copystr(status,error_text,sizeof status);
 else{
  decimal(count,number);append(status,sizeof status,number);
  append(status,sizeof status,count==1?" item":" items");
  append(status,sizeof status," | ");decimal(unsigned(mark_count()),number);append(status,sizeof status,number);append(status,sizeof status," selected | ");
  const unsigned held=unsigned(sys3(SYS_FM_INFO,0,0,0)>>8)&0xff;
  if(held){decimal(held,number);append(status,sizeof status,number);append(status,sizeof status,info&16?" to move (Ctrl+V puts them here) | ":" to paste (Ctrl+V) | ");}
  append(status,sizeof status,path);
  if(tree_truncated)append(status,sizeof status," | Tree limit");
 }
 const int bottom=y+win_h-FOOTER;
 box(x+5,bottom,w-10,1,0x627685);
 label(x+10,bottom+6,status,has_error?0xffca8b:0xb9dce8,10000,r-10);
}
// ---- the address box and the mouse and keys ----------------------------------------------------------------
static void begin_address(){editing_address=true;address_selected=false;copystr(address,path,sizeof address);address_cursor=int(slen(address));}
static void address_key(char c){
 if(key_ctrl&&(c=='a'||c=='A')){address_selected=true;return;}
 if(address_selected){
  address_selected=false;
  if(c==7||c==8||(c>=32&&c<=126)){address[0]=0;address_cursor=0;if(c==7||c==8)return;}
  else if(c==3)address_cursor=0;
 }
 const int length=int(slen(address));
 if(c==27)cancel_address();
 else if(c=='\n'){cancel_address();char t[PATH_MAX];copystr(t,address,sizeof t);navigate(t);}
 else if(c==3||c==4)address_cursor=clamp_list(address_cursor+(c==3?-1:1),0,length);
 else if(c==5||c==6)address_cursor=c==5?0:length;
 else if((c==8&&address_cursor>0)||(c==7&&address_cursor<length)){
  if(c==8)--address_cursor;
  for(int i=address_cursor;i<length;++i)address[i]=address[i+1];
 }else if(c>=32&&c<=126&&length+1<int(sizeof address)){
  for(int i=length;i>=address_cursor;--i)address[i+1]=address[i];
  address[address_cursor++]=c;
 }
}
static void toggle_tree(const char* loc){
 int slot=expansion_slot(loc);
 if(slot>=0)expanded[slot][0]=0;
 else{
  for(slot=0;slot<EXPAND_MAX&&expanded[slot][0];++slot){}
  if(slot==EXPAND_MAX){set_error("Folder tree expansion limit reached.");return;}
  copystr(expanded[slot],loc,sizeof expanded[slot]);
 }
 has_error=false;rebuild_tree();
}
static void open_selected(){
 if(selected<0||selected>=int(count))return;
 if(items[selected].dir){char t[PATH_MAX];if(child_path(t,path,items[selected].name))navigate(t);else set_error("Path is too long.");}
 else sys3(SYS_FM_DO,2,0,0);                                  // the kernel opens the file in the right program
}
static void on_click(int clicks){
 const int x=0,y=0,body=y+ROWS_Y;
 auto in=[&](int a,int b,int w,int h){return px>=a&&py>=b&&px<a+w&&py<b+h;};
 if(in(x+10,y+74,win_w-20,26)){if(!editing_address)begin_address();return;}
 cancel_address();
 NavControl controls[6];nav_controls(controls);
 for(int i=0;i<6;++i){
  const auto& c=controls[i];
  if(!in(x+c.x,y+37,c.w,30))continue;
  if(!c.enabled)return;
  switch(i){case 0:history_step(-1);break;case 1:history_step(1);break;case 2:up();break;case 3:navigate(confined?home:"C:\\");break;case 4:refresh();break;case 5:sys3(SYS_FM_DO,1,0,0);break;}
  return;
 }
 if(in(x+win_w-74,y+103,27,21)){set_view(false);return;}
 if(in(x+win_w-44,y+103,27,21)){set_view(true);return;}
 const int h=visible_rows()*ROW_H;
 if(in(x+SIDEBAR-18,body,12,h))tree_top=scroll_click(body,tree_count,visible_rows(),h);
 else if(in(x+win_w-17,body,12,h))top=scroll_click(body,lines(),lines_shown(),h);
 else if(in(x+6,body,SIDEBAR-26,h)){
  const int i=tree_top+(py-body)/ROW_H;
  if(i<tree_count){
   char loc[PATH_MAX];copystr(loc,tree[i].location,sizeof loc);
   const int toggle=x+9+int(tree[i].depth<5?tree[i].depth:5)*10;
   if(px>=toggle&&px<toggle+14)toggle_tree(loc);else navigate(loc);
  }
 }else if(in(x+SIDEBAR,body,win_w-SIDEBAR-20,h)){
  const int row=item_at(px,py);
  if(row>=0){
   if(key_ctrl||key_shift){select_more(row,key_shift);return;}
   const bool twice=row==selected&&clicks>=2;
   select_item(row);
   if(twice)open_selected();
  }else select_item(-1);
 }
}
static void on_key(char c){
 if(c==17){cancel_address();refresh();return;}
 if(key_ctrl&&(c=='l'||c=='L')){begin_address();address_selected=true;return;}
 if(editing_address){address_key(c);return;}
 if(c=='\t'){begin_address();address_selected=true;return;}
 if(key_ctrl&&(c=='a'||c=='A')){for(unsigned i=0;i<count;++i)marked[i]=true;if(count&&selected<0)selected=0;send_selection();return;}
 if(key_ctrl&&(c=='c'||c=='C')){sys3(SYS_FM_DO,4,0,0);return;}
 if(key_ctrl&&(c=='x'||c=='X')){sys3(SYS_FM_DO,5,0,0);return;}
 if(key_ctrl&&(c=='v'||c=='V')){sys3(SYS_FM_DO,6,0,0);return;}
 if(c==7){if(selected>=0)sys3(SYS_FM_DO,3,0,0);return;}         // the Delete key
 if(key_shift&&(c==1||c==2||(icons&&(c==3||c==4)))&&selected>=0&&count){const int to=clamp_list(selected+(c==1?-per_line():c==2?per_line():c==3?-1:1),0,int(count)-1);select_more(to,true);reveal();return;}
 if(c==1||c==2||c==12||c==13||(icons&&(c==3||c==4))){
  const int p=per_line(),delta=c==1?-p:c==2?p:c==3?-1:c==4?1:c==12?-lines_shown()*p:lines_shown()*p;
  if(count){const int to=selected<0?0:selected+delta;if(!(icons&&(c==1||c==2)&&(to<0||(to>=int(count)&&selected/p==(int(count)-1)/p))))select_item(clamp_list(to,0,int(count)-1));}
  reveal();
 }else if(c=='\n')open_selected();
 else if(c==8)up();
 else if(c=='r'||c=='R')refresh();
 else if(c=='c'||c=='C')navigate(confined?home:"C:\\");
 else if(c=='b'||c=='B')navigate("B:\\");
 else if(c=='z'||c=='Z'){if(sys3(SYS_FM_INFO,0,0,0)&4)navigate("Z:\\");}
 else if(c==27)has_error=false;
}
static void on_wheel(int ticks){
 const int body=ROWS_Y,h=visible_rows()*ROW_H;
 if(px>=5&&py>=body&&px<SIDEBAR&&py<body+h)tree_top-=3*ticks;
 else if(px>=SIDEBAR&&py>=body&&px<win_w-5&&py<body+h)top-=(icons?1:3)*ticks;
 else return;
 clamp_lists();
}
static void start_up(){
 if(started)return;started=true;
 query_home();if(!path_ok(path))copystr(path,home,sizeof path);
 refresh();
}
// ---- events ------------------------------------------------------------------------------------------------
extern "C" void app_event(){
 Mail* m=mail();
 u64 ret=0;
 switch(m->type){
  case PE_PAINT:win_w=int(m->a);win_h=int(m->b);start_up();clamp_lists();paint_files();break;
  case PE_KEY:key_ctrl=(m->b&MOD_CTRL)!=0;key_shift=(m->b&MOD_SHIFT)!=0;start_up();on_key(char(m->a));break;
  case PE_CLICK:px=int(long(m->a));py=int(long(m->b));key_ctrl=((m->c>>8)&MOD_CTRL)!=0;key_shift=((m->c>>8)&MOD_SHIFT)!=0;start_up();on_click(int(m->c&0xff));break;
  case PE_WHEEL:px=int(long(m->b));py=int(long(m->c));start_up();on_wheel(int(long(m->a)));break;
  case PE_OPEN:{
#ifdef HOST_SHIM
   const char* a=host_path;
#else
   const char* a=(const char*)(MAIL_ADDR+0x800);
#endif
   if(!started)start_up();
   else{query_home();if(!path_ok(path))navigate(home);else if(a[0])navigate(a);}
   break;}
  case PE_COMMAND:start_up();if(m->a==1){cancel_address();refresh();}else if(m->a==2)cancel_address();break;
  case PE_CONTEXT:{
   px=int(long(m->a));py=int(long(m->b));start_up();
   ret=0;
   const int body=ROWS_Y,h=visible_rows()*ROW_H;
   if(px>=SIDEBAR&&py>=body&&px<win_w-20&&py<body+h){
    const int row=item_at(px,py);
    if(row>=0){if(marked[row]){selected=row;send_selection();}else select_item(row);ret=1;}   // a right-click on one of several keeps them all
    else{select_item(-1);ret=2;}
   }else if(px>=6&&px<SIDEBAR-20&&py>=body&&py<body+h){                 // on the list of drives and folders: B: can be ejected
    const int i=tree_top+(py-body)/ROW_H;if(i<tree_count&&tree[i].location[0]=='B')ret=3;else if(i<tree_count&&tree[i].location[0]=='D')ret=4;
   }
   break;
  }
  default:break;
 }
 send_title();
 m->ret=m->type==PE_CONTEXT?ret:(editing_address?1:0);
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
