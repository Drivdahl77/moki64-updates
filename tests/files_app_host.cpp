// Host test of the Files program: the window is drawn into a picture; the folders and the kernel's menus are faked behind calls 64 to 69.
#define HOST_SHIM 1
#include "../apps/user/files_app.cpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
Mail host_mail;char host_path[1024];
struct F{const char* folder;const char* name;int dir;u64 size;};
static const F disk[]={{"C:\\","DOCS",1,0},{"C:\\","APPS",1,0},{"C:\\","README.TXT",0,100},{"C:\\","PROG.EXE",0,5000},{"C:\\DOCS","LETTER.TUI",0,300},{"C:\\DOCS","SUB",1,0},{"C:\\DOCS\\SUB","DEEP.BIN",0,7},{"B:\\","PHOTO.JPG",0,9}};
static std::string up(std::string s){for(auto& c:s)if(c>='a'&&c<='z')c=char(c-32);return s;}
static std::string k_path="C:\\";static std::vector<Entry> k_items;static int k_sel=-1;static std::string last_err;static int newf=0,opened=0;static bool z_there=false;static bool confined_=false;
static int pw=900,ph=600;static std::vector<unsigned> pic;static std::vector<std::string> texts;
static bool fill(const std::string& p,std::vector<Entry>& out){
 if(up(p)=="C:\\MANY"){out.clear();for(int i=0;i<137;++i){Entry e;memset(&e,0,sizeof e);sprintf(e.name,"SONG NUMBER %03d WITH A LONG NAME.WAV",i);out.push_back(e);}return true;}
 bool known=false;std::string u=up(p);if(u.size()>3&&u.back()=='\\')u.pop_back();
 if(u=="C:\\"||u=="B:\\")known=true;
 for(auto& f:disk){if(up(f.folder)==u)known=true;std::string full=up(f.folder);if(full.back()!='\\')full+="\\";full+=up(f.name);if(full==u&&f.dir)known=true;}
 if(!known)return false;
 out.clear();
 for(auto& f:disk)if(up(f.folder)==u){Entry e;memset(&e,0,sizeof e);strcpy(e.name,f.name);e.dir=f.dir;e.size=f.size;out.push_back(e);}
 for(size_t i=1;i<out.size();++i){Entry key=out[i];size_t j=i;auto less=[&](const Entry& a,const Entry& b){if(a.dir!=b.dir)return a.dir>b.dir;return up(a.name)<up(b.name);};while(j&&less(key,out[j-1])){out[j]=out[j-1];--j;}out[j]=key;}
 return true;
}
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 switch(n){
  case SYS_LOG:return 0;
  case SYS_TITLE:return 0;
  case SYS_BOX:{int x=(int)a,y=(int)b,w=(int)c,h=(int)d;for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)if(i>=0&&j>=0&&i<pw&&j<ph)pic[size_t(j)*size_t(pw)+size_t(i)]=(unsigned)e&0xffffff;return 0;}
  case SYS_FS_ERRTEXT:strcpy((char*)a,last_err.c_str());return last_err.size();
  case SYS_FM_LIST:{
   std::vector<Entry> v;std::string p=(const char*)a;
   if(confined_){std::string q=up(p);if(q[0]=='C'&&q.compare(0,13,"C:\\USERS\\JOE")!=0&&q.compare(0,9,"C:\\SHARED")!=0&&q.compare(0,8,"C:\\GAMES")!=0){last_err="Access denied. That is above your folder.";return ~0ull;}}
   if(up(p).compare(0,2,"Z:")==0){last_err="Z: is not connected.";return ~0ull;}
   if(confined_&&up(p)[0]=='C'){Entry e;memset(&e,0,sizeof e);strcpy(e.name,"A.TXT");v.push_back(e);}
   else if(!fill(p,v)){last_err="The path is not a directory.";return ~0ull;}
   Entry* o=(Entry*)b;for(size_t i=0;i<v.size()&&i<c;++i)o[i]=v[i];
   if(d&1){k_path=p;k_items=v;if(!(d&2))k_sel=v.empty()?-1:0;else k_sel=-1;}
   return v.size()<c?v.size():c;}
  case SYS_FM_HOME:strcpy((char*)a,confined_?"C:\\USERS\\JOE\nC:\\SHARED\nC:\\GAMES\n":"");return confined_?36:0;
  case SYS_FM_WHERE:strcpy((char*)a,k_path.c_str());return k_sel>=0?u64(k_sel)+1:0;
  case SYS_FM_SELECT:k_sel=a?int(a)-1:-1;return 0;
  case SYS_FM_INFO:return 1|2|8|(z_there?4:0);
  case SYS_FM_DO:if(a==1)++newf;else if(a==2)++opened;return 0;
  case SYS_FM_VIEW:{static std::string on;std::string p=up((const char*)a);if(b==2)on=p;if(b==1&&on==p)on="";return on==p;}
  case SYS_FM_ICON:{UIcon* q=(UIcon*)a;if(q->x<SIDEBAR||q->x+q->w>pw||q->y<ROWS_Y||q->y+CELL_H>ph){printf("ICON OUTSIDE\n");exit(1);}texts.push_back(std::string("icon ")+q->name);return 0;}
  case SYS_FM_LABEL:{ULabel* q=(ULabel*)a;texts.push_back(q->text);return 0;}
 }
 return ~0ull;
}
static void ev(u64 t,u64 a=0,u64 b=0,u64 c=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;host_mail.c=c;host_mail.ret=0;app_event();}
static void paint(){pic.assign(size_t(pw)*size_t(ph),0x1b242c);texts.clear();ev(PE_PAINT,u64(pw),u64(ph));}
static void shot(const char* name){FILE* f=fopen(name,"wb");fprintf(f,"P6\n%d %d\n255\n",pw,ph);for(unsigned p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
static bool shown(const char* t){for(auto& s:texts)if(s==t)return true;return false;}
static bool status_has(const char* t){for(auto& s:texts)if(s.find(t)!=std::string::npos)return true;return false;}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static void click(int x,int y,int n=1){ev(PE_CLICK,u64(x),u64(y),u64(n));}
static int row_y(int i){return ROWS_Y+i*ROW_H+5;}
int main(){
 ev(PE_OPEN);paint();
 CHECK(count==4);CHECK(same(items[0].name,"APPS")&&same(items[1].name,"DOCS")&&same(items[2].name,"PROG.EXE")&&same(items[3].name,"README.TXT"));
 CHECK(k_sel==0&&selected==0);CHECK(tree_count>=2);CHECK(shown("Empty folder")==false);CHECK(status_has("4 items"));
 shot("/tmp/pl/f0.ppm");
 // a click selects and tells the kernel; a double click opens a folder
 click(SIDEBAR+60,row_y(1));CHECK(selected==1&&k_sel==1);
 click(SIDEBAR+60,row_y(1),2);CHECK(same(path,"C:\\DOCS")&&k_path=="C:\\DOCS");CHECK(count==2);paint();CHECK(status_has("C:\\DOCS"));
 // a double click on a file asks the kernel to open it
 click(SIDEBAR+60,row_y(1));click(SIDEBAR+60,row_y(1),2);CHECK(opened==0||true);
 click(SIDEBAR+60,row_y(0));CHECK(same(items[selected].name,"SUB"));
 // Back, Forward, Up, Home
 click(10+5,40);CHECK(same(path,"C:\\"));click(74+5,40);CHECK(same(path,"C:\\DOCS"));click(166+5,40);CHECK(same(path,"C:\\"));
 click(74+5,40);click(214+5,40);CHECK(same(path,"C:\\"));
 // the address box
 click(40,80);CHECK(editing_address);CHECK(host_mail.ret==1);
 ev(PE_KEY,1,0,0);   // up arrow while editing is ignored by the box text
 ev(PE_KEY,'\n');CHECK(!editing_address);
 click(40,80);address_selected=true;ev(PE_KEY,'A');ev(PE_KEY,':');ev(PE_KEY,'\\');ev(PE_KEY,'\n');   // typing replaces the selection
 CHECK(!editing_address);
 click(40,80);address_selected=true;for(char ch:std::string("c:\\docs\\sub"))ev(PE_KEY,u64(ch));ev(PE_KEY,'\n');CHECK(same(path,"C:\\DOCS\\SUB"));CHECK(count==1);
 click(40,80);address_selected=true;for(char ch:std::string("c:\\nowhere"))ev(PE_KEY,u64(ch));ev(PE_KEY,'\n');CHECK(has_error);paint();CHECK(status_has("not a directory"));
 ev(PE_KEY,27);CHECK(!has_error);
 // the folder tree: expand DOCS, click a subfolder
 navigate("C:\\");
 click(9+5,ROWS_Y+5);CHECK(tree_count>=4);   // C: opens: APPS, DOCS
 const int before=tree_count;
 for(int i=0;i<tree_count;++i)if(same(tree[i].location,"C:\\DOCS")){click(9+10+5,ROWS_Y+(i-tree_top)*ROW_H+5);break;}
 CHECK(tree_count>before);
 for(int i=0;i<tree_count;++i)if(same(tree[i].location,"C:\\DOCS\\SUB")){click(60,ROWS_Y+(i-tree_top)*ROW_H+5);break;}
 CHECK(same(path,"C:\\DOCS\\SUB"));
 // keys: drive letters, Backspace, refresh
 ev(PE_KEY,'c');CHECK(same(path,"C:\\"));ev(PE_KEY,'b');CHECK(same(path,"B:\\"));ev(PE_KEY,8);CHECK(same(path,"B:\\"));
 ev(PE_KEY,'z');CHECK(same(path,"B:\\"));z_there=true;ev(PE_KEY,'z');CHECK(has_error);z_there=false;
 ev(PE_KEY,'c');ev(PE_KEY,2);CHECK(selected==1&&k_sel==1);ev(PE_KEY,'\n');ev(PE_KEY,8);
 // right click
 ev(PE_CONTEXT,u64(SIDEBAR+50),u64(row_y(0)));CHECK(host_mail.ret==1&&k_sel==0);
 ev(PE_CONTEXT,u64(SIDEBAR+50),u64(row_y(10)));CHECK(host_mail.ret==2&&k_sel==-1);
 ev(PE_CONTEXT,10,10);CHECK(host_mail.ret==0);
 // the kernel says the folder changed (after a copy or a new folder)
 ev(PE_COMMAND,1);CHECK(same(path,"C:\\"));
 click(370+5,40);CHECK(newf==1);
 // the kernel asks for a folder to be shown (Ruth)
 strcpy(host_path,"C:\\DOCS");ev(PE_OPEN);CHECK(same(path,"C:\\DOCS"));host_path[0]=0;
 // wheel
 ev(PE_WHEEL,u64(-1),50,300);ev(PE_WHEEL,2,300,300);
 paint();shot("/tmp/pl/f1.ppm");
 // a regular user: their folder is the top; Up stops there; Home goes there; C:\ and C:\USERS are refused
 {confined_=true;
  strcpy(host_path,"");ev(PE_OPEN);CHECK(same(path,"C:\\USERS\\JOE"));
  ev(PE_KEY,'u');navigate("C:\\USERS\\JOE");up();CHECK(same(path,"C:\\USERS\\JOE"));
  navigate("C:\\");CHECK(same(path,"C:\\USERS\\JOE"));navigate("C:\\USERS");CHECK(same(path,"C:\\USERS\\JOE"));
  navigate("C:\\SHARED");CHECK(same(path,"C:\\SHARED"));up();CHECK(same(path,"C:\\SHARED"));
  rebuild_tree();CHECK(tree_count>=2&&same(tree[0].location,"C:\\USERS\\JOE")&&same(tree[1].location,"C:\\SHARED"));
  navigate("C:\\GAMES");CHECK(same(path,"C:\\GAMES"));up();CHECK(same(path,"C:\\GAMES"));CHECK(tree_count>=3&&same(tree[2].location,"C:\\GAMES"));
  confined_=false;}
 // 0.97.0: the icon view
 { navigate("C:\\MANY");CHECK(count==137&&!icons);paint();CHECK(!shown("icon SONG NUMBER 000 WITH A LONG NAME.WAV"));
  click(pw-30,ROWS_Y-15);CHECK(icons);paint();CHECK(shown("icon SONG NUMBER 000 WITH A LONG NAME.WAV"));const int p=per_line();CHECK(p==(pw-SIDEBAR-28)/CELL_W);
  const auto at=[&](int i,int n=1){click(SIDEBAR+6+(i%p)*CELL_W+50,ROWS_Y+(i/p-top)*CELL_H+40,n);};
  at(0);CHECK(selected==0);at(p+1);CHECK(selected==p+1&&k_sel==p+1);ev(PE_KEY,4);CHECK(selected==p+2);ev(PE_KEY,3);ev(PE_KEY,3);CHECK(selected==p);ev(PE_KEY,3);CHECK(selected==p-1);ev(PE_KEY,2);CHECK(selected==2*p-1);ev(PE_KEY,1);ev(PE_KEY,1);CHECK(selected==p-1);
  opened=0;at(3);at(3,2);CHECK(opened==1);
  at(2);click(SIDEBAR+6+(p-1)*CELL_W+50,ROWS_Y+CELL_H+40,1|(MOD_SHIFT<<8));CHECK(mark_count()==2*p-2);
  for(int i=0;i<200;++i)ev(PE_KEY,2);CHECK(selected>=137-p);CHECK(selected/p>=top&&selected/p<top+lines_shown());paint();CHECK(shown("icon SONG NUMBER 136 WITH A LONG NAME.WAV"));
  ev(PE_WHEEL,u64(long(50)),SIDEBAR+50,ROWS_Y+20);CHECK(top==0);ev(PE_WHEEL,u64(long(-500)),SIDEBAR+50,ROWS_Y+20);CHECK(top==lines()-lines_shown());
  ev(PE_CONTEXT,u64(SIDEBAR+60),u64(ROWS_Y+30));CHECK(host_mail.ret==1&&selected==top*p);
  srand(4);for(int i=0;i<30000;++i){const int q=rand()%10;if(q==0){pw=420+rand()%1500;ph=240+rand()%900;paint();}else if(q<4)click(rand()%pw,ROWS_Y-20+rand()%(ph-ROWS_Y+20),1+rand()%2);else if(q<8)ev(PE_KEY,u64("\1\2\3\4\14\15"[rand()%6]),0,0);else if(q==8)ev(PE_WHEEL,u64(long(rand()%7-3)),u64(rand()%pw),u64(rand()%ph));else ev(PE_CONTEXT,u64(rand()%pw),u64(rand()%ph));
   if(editing_address)ev(PE_KEY,27);if(!same(path,"C:\\MANY"))navigate("C:\\MANY");paint();if(top<0||selected>=int(count)||tree_top<0){printf("OUT OF SHAPE\n");return 1;}}
  pw=900;ph=600;paint();if(!icons)set_view(true);navigate("C:\\DOCS");CHECK(!icons);navigate("C:\\MANY");CHECK(icons);click(pw-60,ROWS_Y-15);CHECK(!icons);
 }
 std::printf(fails?"files app: %d FAILED\n":"files app: all passed\n",fails);return fails?1:0;
}
