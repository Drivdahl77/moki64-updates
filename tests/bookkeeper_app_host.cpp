// Host test of the Bookkeeper program: its window is drawn into a picture, files live in memory, events are sent by hand.
#define HOST_SHIM 1
#include "../apps/user/bookkeeper_app.cpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <map>
#include <vector>
Mail host_mail;char host_path[1024];CtxWire host_ctx_wire[32];
static std::map<std::string,std::string> disk;static std::map<std::string,int> folders;
static std::vector<unsigned> pic;static int PW=900,PH=640;static int blits=0;static std::string clipboard;static std::string title_seen;static bool quit_called=false;
static std::string sent_pdf,sent_name;static unsigned sent_pages=0;static int print_mode=0;static bool print_refuse=false;static std::vector<std::string> print_notes;static uint32_t rich_len=0;static std::vector<uint8_t> rich_text;static std::vector<tuey::Style> rich_attr;static bool rich_valid=false;
static std::vector<uint8_t> fonts;static std::vector<std::string> recents;static std::string last_err;
static std::string upper(std::string s){for(auto& c:s)if(c>='a'&&c<='z')c=char(c-32);return s;}
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 (void)e;
 switch(n){
  case SYS_LOG:return 0;
  case SYS_TICKS:{static u64 t=1000;t+=7;return t;}
  case SYS_BLIT:{UBlit* q=(UBlit*)a;++blits;const unsigned* s=(const unsigned*)q->pixels;pic.assign(size_t(q->w)*size_t(q->h),0);PW=q->w;PH=q->h;
   for(int j=0;j<q->h;++j)for(int i=0;i<q->w;++i)pic[size_t(j)*size_t(q->w)+size_t(i)]=s[size_t(j)*q->stride+size_t(i)]&0xffffff;return 0;}
  case SYS_TITLE:title_seen.assign((const char*)a,size_t(b));return 0;
  case SYS_QUIT:quit_called=true;return 0;
  case SYS_FONT_COPY:{if(b<fonts.size())return ~0ull;memcpy((void*)a,fonts.data(),fonts.size());return fonts.size();}
  case SYS_CLIP_PUT:clipboard.assign((const char*)a,size_t(b));rich_valid=false;return 0;
  case SYS_CLIP_GET:{size_t k=clipboard.size()<b?clipboard.size():size_t(b);memcpy((void*)a,clipboard.data(),k);return k;}
  case SYS_FS_STAT:{std::string p=upper((const char*)a);u64* o=(u64*)b;o[0]=0;o[1]=0;
   if(folders.count(p)){o[0]=2;return 0;}if(disk.count(p)){o[0]=1;o[1]=disk[p].size();}return 0;}
  case SYS_FS_READ:{std::string p=upper((const char*)a);if(folders.count(p)){last_err="THAT IS A FOLDER, NOT A FILE.";return ~0ull;}if(!disk.count(p))return ~1ull;
   if(disk[p].size()>d&&false)return ~2ull;if(disk[p].size()>c)return ~2ull;memcpy((void*)b,disk[p].data(),disk[p].size());return disk[p].size();}
  case SYS_FS_WRITE:{std::string p=upper((const char*)a);disk[p]=std::string((const char*)b,size_t(c));return 0;}
  case SYS_FS_LIST:{std::string p=upper((const char*)a);if(!folders.count(p))return ~0ull;std::string pre=p;if(pre.back()!='\\')pre+="\\";
   FsEntry* o=(FsEntry*)b;u64 k=0;
   for(auto& f:disk)if(f.first.compare(0,pre.size(),pre)==0&&f.first.find('\\',pre.size())==std::string::npos&&k<c){memset(&o[k],0,sizeof o[k]);strcpy(o[k].name,f.first.c_str()+pre.size());o[k].size=f.second.size();++k;}
   for(auto& f:folders)if(f.first.size()>pre.size()&&f.first.compare(0,pre.size(),pre)==0&&f.first.find('\\',pre.size())==std::string::npos&&k<c){memset(&o[k],0,sizeof o[k]);strcpy(o[k].name,f.first.c_str()+pre.size());o[k].dir=1;++k;}
   return k;}
  case SYS_FS_ERR:{strncpy((char*)a,last_err.c_str(),size_t(b)-1);((char*)a)[b-1]=0;return last_err.size();}
  case SYS_PRINT_BEGIN:if(print_refuse){print_notes.push_back("Not printed");return ~0ull;}return u64(print_mode);
  case SYS_PRINT_SEND:sent_pdf.assign((const char*)a,size_t(b)>20?20:size_t(b));sent_pages=unsigned(c);sent_name=(const char*)d;print_notes.push_back("Printing...");return 0;
  case SYS_PRINT_POLL:{if(print_notes.empty())return 0;strcpy((char*)a,print_notes.front().c_str());print_notes.erase(print_notes.begin());return 1;}
  case SYS_PRINT_BUSY:return 0;
  case SYS_RICH_PUT:{rich_len=unsigned(c);rich_text.assign((uint8_t*)a,(uint8_t*)a+c);rich_attr.assign((tuey::Style*)b,(tuey::Style*)b+c);rich_valid=true;return 0;}
  case SYS_RICH_GET:{if(!rich_valid||rich_len>c)return 0;memcpy((void*)a,rich_text.data(),rich_len);memcpy((void*)b,rich_attr.data(),rich_len*sizeof(tuey::Style));return rich_len;}
  case SYS_RECENT_COUNT:return recents.size();
  case SYS_RECENT_GET:{if(b>=recents.size()){((char*)c)[0]=0;return 0;}strcpy((char*)c,recents[b].c_str());return recents[b].size();}
  case SYS_RECENT_ADD:{std::string p=(const char*)b;for(size_t i=0;i<recents.size();++i)if(recents[i]==p){recents.erase(recents.begin()+long(i));break;}recents.insert(recents.begin(),p);if(recents.size()>3)recents.pop_back();return 0;}
  case SYS_RECENT_REMOVE:{std::string p=(const char*)b;for(size_t i=0;i<recents.size();++i)if(recents[i]==p){recents.erase(recents.begin()+long(i));break;}return 0;}
 }
 return ~0ull;
}
static void ev(u64 t,u64 a=0,u64 b=0,u64 c=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;host_mail.c=c;app_event();}
static void shot(const char* name){FILE* f=fopen(name,"wb");fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(unsigned p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
static void type(const char* s,unsigned mods=0){for(;*s;++s)ev(PE_KEY,(u64)(unsigned char)*s,mods);}
static void paint(){ev(PE_PAINT,u64(PW),u64(PH));}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
int main(){
 FILE* f=fopen("assets/fonts/tuey-fonts.bin","rb");if(!f){std::printf("no fonts\n");return 1;}
 fseek(f,0,SEEK_END);fonts.resize(size_t(ftell(f)));fseek(f,0,SEEK_SET);if(fread(fonts.data(),1,fonts.size(),f)!=fonts.size())return 1;fclose(f);
 folders["C:\\"]=1;folders["C:\\DOCS"]=1;folders["B:\\"]=1;
 disk["C:\\DOCS\\NUMBERS.CSV"]="Item,Cost\nTea,3\nCoffee,4\n";
 PW=900;PH=640;
 ev(PE_OPEN);paint();CHECK(blits==1);shot("build/bk1.ppm");
 CHECK(title_seen.find("Bookkeeper")!=std::string::npos);
 auto shown=[&](int r,int c){static char b[200];b[0]=0;uint32_t n=bsheet.display(uint32_t(r),uint32_t(c),b);b[n<199?n:199]=0;return std::string(b);};
 // typing into cells: 5 Enter 7 Enter, then a formula
 type("5\n");type("7\n");type("=A1+A2\n");paint();shot("build/bk2.ppm");
 CHECK(shown(0,0)=="5");CHECK(shown(1,0)=="7");CHECK(shown(2,0)=="12");
 CHECK(bsheet.modified);CHECK(title_seen.find('*')!=std::string::npos);
 // copy a cell: the clipboard gets its text
 ev(PE_KEY,'a',MOD_CTRL);ev(PE_KEY,'c',MOD_CTRL);CHECK(clipboard.find("12")!=std::string::npos);
 // the program's own copy keeps its formatting; text from elsewhere is pasted as text
 clipboard="9\t8";ev(PE_KEY,'v',MOD_CTRL);paint();
 // save: Ctrl+S on an unnamed sheet opens the Save dialog
 ev(PE_KEY,'s',MOD_CTRL);CHECK(bk.modal==BkModal::Save);paint();shot("build/bk3.ppm");
 type("tally");ev(PE_KEY,'\n');
 CHECK(bk.modal==BkModal::None);
 std::printf("files on disk:");for(auto& d:disk)std::printf(" %s(%zu)",d.first.c_str(),d.second.size());std::printf("\n");
 CHECK(disk.size()>=2);CHECK(!recents.empty());CHECK(!bsheet.modified);
 // open the saved file again
 ev(PE_KEY,'n',MOD_CTRL);if(bk.modal==BkModal::Confirm)ev(PE_KEY,'n');
 CHECK(shown(0,0)=="");
 ev(PE_KEY,'o',MOD_CTRL);CHECK(bk.modal==BkModal::Open);paint();shot("build/bk4.ppm");
 // open a CSV by typing its path
 bk.dfield.set("C:\\DOCS\\NUMBERS.CSV");ev(PE_KEY,'\n');
 CHECK(bk.modal==BkModal::None);CHECK(shown(1,0)=="Tea");CHECK(shown(2,1)=="4");paint();shot("build/bk5.ppm");
 // the open command from the desktop (a path left in the mail page)
 strcpy(host_path,"C:\\DOCS\\NUMBERS.CSV");ev(PE_OPEN);CHECK(shown(1,0)=="Tea");
 // menus: Alt+F opens the File menu
 ev(PE_KEY,'f',MOD_ALT);CHECK(bk.menu==0);paint();shot("build/bk6.ppm");ev(PE_KEY,27);CHECK(bk.menu<0);
 // mouse: click a cell, drag a selection
 ev(PE_DOWN,200,150);ev(PE_MOVE,320,200);ev(PE_UP,320,200);paint();shot("build/bk7.ppm");
 ev(PE_HOVER,60,60);ev(PE_WHEEL,u64(int64_t(1)));paint();
 // printing: the program makes the PDF and hands it over
 ev(PE_KEY,'p',MOD_CTRL);CHECK(sent_pdf.compare(0,4,"%PDF")==0&&sent_pages>=1&&!pv.open);   // File > Print still prints at once
 print_refuse=true;sent_pdf.clear();ev(PE_KEY,'p',MOD_CTRL);CHECK(sent_pdf.empty());print_refuse=false;
 // 0.66.66: File > Print Preview shows the pages first, in colour
 bk_format([&](book::Fmt& f){f.bg=3;f.fg=2;});   // a blue fill and red text on the selected cells
 sent_pdf.clear();ev(PE_COMMAND,BC_PREVIEW);CHECK(sent_pdf.empty());CHECK(pv.open&&pv.ok&&pv.pages>=1&&pv.page==0);
 paint();shot("build/bk-preview.ppm");
 {int blue=0,red=0;for(unsigned px:pic){const int r=int(px>>16)&255,g=int(px>>8)&255,b=int(px)&255;if(b>r+15&&b>200&&g>200)++blue;if(r>150&&g<110&&b<110)++red;}
  std::printf("preview: %d bluish, %d reddish pixels\n",blue,red);CHECK(blue>50);CHECK(red>5);}
 {const PvGeo g=pv_geo();
  ev(PE_HOVER,u64(g.ox+g.vw/2),u64(g.oy+g.vh/2));CHECK(host_mail.ret==4);ev(PE_HOVER,20,pv_top+20);CHECK(host_mail.ret==0);
  ev(PE_DOWN,u64(g.ox+60),u64(g.oy+40));CHECK(pv.zoom==1);paint();shot("build/bk-preview-zoom1.ppm");
  {int blue=0;for(unsigned px:pic){const int r=int(px>>16)&255,g2=int(px>>8)&255,b=int(px)&255;if(b>r+15&&b>200&&g2>200)++blue;}CHECK(blue>50);}
  ev(PE_DOWN,u64(g.ox+60),u64(g.oy+40));CHECK(pv.zoom==2);paint();
  ev(PE_WHEEL,u64(int64_t(-1)));CHECK(pv.sy>=0);paint();
  ev(PE_DOWN,u64(g.ox+60),u64(g.oy+40));CHECK(pv.zoom==0);}
 ev(PE_KEY,27);CHECK(!pv.open&&sent_pdf.empty());
 ev(PE_COMMAND,BC_PREVIEW);ev(PE_DOWN,pv_btn[2].x+10,pv_top+20);CHECK(!pv.open&&sent_pdf.compare(0,4,"%PDF")==0&&sent_pages>=1);
 print_refuse=true;sent_pdf.clear();ev(PE_COMMAND,BC_PREVIEW);ev(PE_KEY,'\n');CHECK(sent_pdf.empty()&&!pv.open);print_refuse=false;
 ev(PE_PRINT);

 // the right-click menu of a cell
 ev(PE_CONTEXT,200,150);
 {bool cut=false,bold=false;int boldcmd=-1;for(u64 i=0;i<host_mail.ret;++i){if(std::string(host_ctx_wire[i].label)=="Cut")cut=true;if(std::string(host_ctx_wire[i].label)=="Bold"){bold=true;boldcmd=host_ctx_wire[i].cmd;}}
  std::printf("cell menu has %llu items\n",(unsigned long long)host_mail.ret);
  CHECK(host_mail.ret>=20&&cut&&bold);
  ev(PE_COMMAND,u64(boldcmd));CHECK(bsheet.modified);}
 ev(PE_CONTEXT,10,10);CHECK(host_mail.ret==0);   // the menu bar has none
 // closing a modified sheet asks first
 type("x\n");CHECK(bsheet.modified);quit_called=false;ev(PE_CLOSE);CHECK(bk.modal==BkModal::Confirm&&!quit_called);
 ev(PE_KEY,'n');CHECK(quit_called);
 std::printf(fails?"BOOKKEEPER PROGRAM TESTS FAILED\n":"Bookkeeper program tests passed\n");return fails?1:0;
}
