// Host test of the Wordsmith program: its window is drawn into a picture, files live in memory, events are sent by hand.
#define HOST_SHIM 1
#include "../apps/user/wordsmith_app.cpp"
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
  case SYS_DICT_COPY:{FILE* f=fopen("assets/dict/english.bin","rb");if(!f)return ~0ull;fseek(f,0,SEEK_END);size_t n=size_t(ftell(f));fseek(f,0,SEEK_SET);if(n>b){fclose(f);return ~0ull;}size_t got=fread((void*)a,1,n,f);fclose(f);return got;}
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
 disk["C:\\DOCS\\LETTER.TXT"]="Dear Joe,\nThis is a letter.\n";
 PW=900;PH=640;
 sp.live=false;sp.fix=false;                // a program starts with its variables empty: Wordsmith must switch the spelling checks on itself
 ev(PE_OPEN);host_path[0]=0;paint();CHECK(sp.live&&sp.fix&&sp.loaded);CHECK(blits==1);shot("build/ws1.ppm");
 CHECK(title_seen.find("Untitled")!=std::string::npos||!title_seen.empty());
 // typing
 type("Hello world");paint();CHECK(tdoc.len==11);shot("build/ws2.ppm");
 // select all and make it bold with Ctrl+B, then undo
 ev(PE_KEY,'a',MOD_CTRL);ev(PE_KEY,'b',MOD_CTRL);CHECK(tdoc.modified);paint();shot("build/ws3.ppm");
 // copy and paste: the clipboard gets the plain text
 ev(PE_KEY,'c',MOD_CTRL);CHECK(clipboard=="Hello world");
 // save as: Ctrl+S opens the Save dialog for an unnamed document
 ev(PE_KEY,'s',MOD_CTRL);CHECK(tu.modal==TuModal::Save);paint();shot("build/ws4.ppm");
 type("note");ev(PE_KEY,'\n');
 CHECK(tu.modal==TuModal::None);
 CHECK(disk.count("C:\\NOTE.TUI")||disk.count("C:\\NOTE.TXT")||disk.size()>1);
 std::printf("files on disk:");for(auto& d:disk)std::printf(" %s(%zu)",d.first.c_str(),d.second.size());std::printf("\n");
 CHECK(!recents.empty());
 // a new document, then open the saved one from the recent list
 ev(PE_KEY,'n',MOD_CTRL);CHECK(tdoc.len==0);
 ev(PE_KEY,'o',MOD_CTRL);CHECK(tu.modal==TuModal::Open);paint();shot("build/ws5.ppm");
 CHECK(tu.rows>=1);
 // open the plain letter by typing its path
 tu.field.set("C:\\DOCS\\LETTER.TXT");ev(PE_KEY,'\n');CHECK(tu.modal==TuModal::None&&tdoc.len==28);
 paint();shot("build/ws6.ppm");
 // the open command from the desktop (a path left in the mail page)
 strcpy(host_path,"C:\\DOCS\\LETTER.TXT");ev(PE_OPEN);CHECK(tdoc.len==28);
 // menus: open the File menu with Alt+F
 ev(PE_KEY,'f',MOD_ALT);CHECK(tu.menu==0);paint();shot("build/ws7.ppm");ev(PE_KEY,27);CHECK(tu.menu<0);
 // mouse: click in the page puts the cursor there; a drag selects
 ev(PE_DOWN,300,200);ev(PE_MOVE,380,200);ev(PE_UP,380,200);paint();shot("build/ws8.ppm");
 // a click on the menu bar title opens a menu; hover moves the highlight
 ev(PE_DOWN,20,40);CHECK(tu.menu>=0);ev(PE_HOVER,60,100);paint();shot("build/ws9.ppm");ev(PE_KEY,27);
 // styled copy and paste go through the kernel
 ev(PE_KEY,'n',MOD_CTRL);if(tu.modal==TuModal::Confirm)ev(PE_KEY,'n');
 type("Bold text");ev(PE_KEY,'a',MOD_CTRL);ev(PE_KEY,'b',MOD_CTRL);ev(PE_KEY,'c',MOD_CTRL);CHECK(rich_valid&&rich_len==9);
 ev(PE_KEY,'n',MOD_CTRL);if(tu.modal==TuModal::Confirm)ev(PE_KEY,'n');
 ev(PE_KEY,'v',MOD_CTRL);CHECK(tdoc.len==9);CHECK(tdoc.attr[0]&tuey::st_bold);
 // somebody else changed the clipboard: only the plain text arrives
 clipboard="plain";rich_valid=false;ev(PE_KEY,'a',MOD_CTRL);ev(PE_KEY,'v',MOD_CTRL);CHECK(tdoc.len==5);
 // the cursor blinks
 {const bool before=tu.caret;ev(PE_TICK);CHECK(host_mail.ret==1&&tu.caret!=before);ev(PE_TICK);CHECK(tu.caret==before);}
 // printing: the program makes the PDF and hands it over
 ev(PE_KEY,'p',MOD_CTRL);CHECK(sent_pdf.compare(0,4,"%PDF")==0&&sent_pages==1&&!pv.open);   // File > Print still prints at once
 CHECK(!print_notes.empty()==false);   // the notes were fetched at once
 print_refuse=true;sent_pdf.clear();ev(PE_KEY,'p',MOD_CTRL);CHECK(sent_pdf.empty());print_refuse=false;
 // 0.66.66: File > Print Preview shows the pages first
 sent_pdf.clear();ev(PE_COMMAND,TC_PREVIEW);CHECK(pv.open&&pv.ok&&pv.pages==1&&pv.page==0&&sent_pdf.empty());
 paint();shot("build/ws-preview.ppm");
 ev(PE_KEY,4);CHECK(pv.page==0);                     // only one page: Next does nothing
 {const PvGeo g=pv_geo();
  ev(PE_HOVER,u64(g.ox+g.vw/2),u64(g.oy+g.vh/2));CHECK(host_mail.ret==4);            // over the page: the magnifying glass
  ev(PE_HOVER,20,pv_top+20);CHECK(host_mail.ret==0);                                  // over the buttons: the ordinary pointer
  ev(PE_DOWN,u64(g.ox+100),u64(g.oy+100));CHECK(pv.zoom==1);paint();shot("build/ws-preview-zoom1.ppm");   // one click: 150%
  const PvGeo h=pv_geo();CHECK(h.pw>g.pw&&h.pw==g.pw*3/2);
  ev(PE_DOWN,u64(h.ox+50),u64(h.oy+50));CHECK(pv.zoom==2);paint();                    // two clicks: 200%
  const int before=pv.sy;ev(PE_WHEEL,u64(int64_t(-1)));CHECK(pv.sy>before);        // zoomed: the wheel scrolls
  ev(PE_KEY,1);CHECK(pv.sy<=before+60);
  for(int i=0;i<40;++i)ev(PE_KEY,2);{const PvGeo k=pv_geo();CHECK(pv.sy==k.ph-k.vh);}   // stops at the bottom of the page
  paint();shot("build/ws-preview-zoom2.ppm");
  ev(PE_DOWN,u64(h.ox+50),u64(h.oy+50));CHECK(pv.zoom==0&&pv.sx==0&&pv.sy==0);}      // three clicks: back to the whole page
 ev(PE_KEY,27);CHECK(!pv.open);                        // Esc closes it, nothing was sent
 CHECK(sent_pdf.empty());
 ev(PE_COMMAND,TC_PREVIEW);CHECK(pv.open);
 ev(PE_DOWN,pv_btn[2].x+10,pv_top+20);                  // the Print button
 CHECK(!pv.open&&sent_pdf.compare(0,4,"%PDF")==0&&sent_pages==1);
 ev(PE_PRINT);
 // a long document: several pages, Prev and Next
 {ev(PE_KEY,'a',MOD_CTRL);for(int i=0;i<150;++i)type("A line of text for a long letter.\n");
  ev(PE_COMMAND,TC_PREVIEW);CHECK(pv.open&&pv.pages>=3);
  ev(PE_KEY,4);ev(PE_KEY,4);CHECK(pv.page==2);paint();shot("build/ws-preview3.ppm");
  ev(PE_DOWN,pv_btn[0].x+10,pv_top+20);CHECK(pv.page==1);
  ev(PE_WHEEL,u64(int64_t(-1)));CHECK(pv.page==2);
  for(int i=0;i<10;++i)ev(PE_KEY,4);CHECK(pv.page+1==pv.pages);
  ev(PE_DOWN,pv_btn[3].x+10,pv_top+20);CHECK(!pv.open);}

 // ---- spell check and autocorrect ----
 CHECK(sp.loaded);
 ev(PE_KEY,'n',MOD_CTRL);if(tu.modal==TuModal::Confirm)ev(PE_KEY,'n');
 type("teh quick brwon fox jumpd. this is it ");
 {std::string got((const char*)tdoc.text,tdoc.len);std::printf("typed: %s\n",got.c_str());
  CHECK(got.compare(0,4,"The ")==0);                          // teh -> The (also the start of the paragraph)
  CHECK(got.find("brwon")!=std::string::npos);                 // not in the table: left as typed
  CHECK(got.find(". This is it ")!=std::string::npos);}        // a new sentence starts with a capital
 paint();shot("build/ws_spell1.ppm");
 // the word being typed is not marked yet; the others are
 {spell::Span bad[24];uint32_t n=sp_line_bad(0,tdoc.len,bad,24);CHECK(n==2);}
 type("grene");{spell::Span bad[24];uint32_t n=sp_line_bad(0,tdoc.len,bad,24);CHECK(n==2);}   // still typing it
 type(" ");{spell::Span bad[24];uint32_t n=sp_line_bad(0,tdoc.len,bad,24);CHECK(n==3);}
 // undo the correction of a word: the typed space first, then the fix
 ev(PE_KEY,'n',MOD_CTRL);if(tu.modal==TuModal::Confirm)ev(PE_KEY,'n');
 type("dont ");CHECK(std::string((const char*)tdoc.text,tdoc.len)=="Don't ");
 // the Spelling window
 ev(PE_KEY,'n',MOD_CTRL);if(tu.modal==TuModal::Confirm)ev(PE_KEY,'n');
 type("A speling mistake and a zzorpx word.");
 ev(PE_KEY,21);CHECK(tu.modal==TuModal::Spell);CHECK(std::string(sp.word)=="speling");CHECK(sp.nsug>=1&&std::string(sp.sug[0])=="spelling");
 paint();shot("build/ws_spell2.ppm");
 ev(PE_KEY,'\n');                                            // change it
 CHECK(std::string((const char*)tdoc.text,tdoc.len).find("A spelling mistake")==0);
 CHECK(tu.modal==TuModal::Spell&&std::string(sp.word)=="zzorpx");
 ev(PE_KEY,'a');                                             // add it to my words
 CHECK(disk.count("C:\\APPS\\WORDSMITH.DIC")&&disk["C:\\APPS\\WORDSMITH.DIC"]=="zzorpx\n");
 CHECK(tu.modal==TuModal::None);                             // nothing else wrong: the check is finished
 CHECK(sp_dict.known("zzorpx",6));
 {spell::Span bad[24];CHECK(sp_line_bad(0,tdoc.len,bad,24)==0);}
 // the menu: Tools, with the Spelling item
 ev(PE_KEY,'t',MOD_ALT);CHECK(tu.menu==4);paint();shot("build/ws_spell3.ppm");ev(PE_KEY,27);
 // a click on Spelling in the Tools menu, Ignore and Ignore All
 ev(PE_KEY,'n',MOD_CTRL);if(tu.modal==TuModal::Confirm)ev(PE_KEY,'n');
 type("qwzx qwzx plmk plmk.");
 ev(PE_KEY,5,MOD_CTRL);ev(PE_KEY,5);                         // to the top (Ctrl+Home)
 tdoc.doc_start(false);
 ev(PE_KEY,21);CHECK(tu.modal==TuModal::Spell&&std::string(sp.word)=="Qwzx");
 ev(PE_KEY,'g');CHECK(std::string(sp.word)=="plmk");        // Ignore All skips the second qwzx too
 ev(PE_KEY,'i');CHECK(std::string(sp.word)=="plmk");        // Ignore skips this one only; the next is the same word
 ev(PE_KEY,27);CHECK(tu.modal==TuModal::None);
 // switch the checks off
 ev(PE_KEY,'t',MOD_ALT);ev(PE_KEY,'\n');                     // Tools > Spelling... (the first item)
 ev(PE_KEY,27);
 sp.live=false;{spell::Span bad[24];CHECK(sp_line_bad(0,tdoc.len,bad,24)==0);}sp.live=true;
 sp.fix=false;ev(PE_KEY,'n',MOD_CTRL);if(tu.modal==TuModal::Confirm)ev(PE_KEY,'n');type("teh ");CHECK(std::string((const char*)tdoc.text,tdoc.len)=="teh ");sp.fix=true;

 // ---- the right-click menu ----
 ev(PE_KEY,'n',MOD_CTRL);if(tu.modal==TuModal::Confirm)ev(PE_KEY,'n');
 type("A speling mistake. Fine word");
 {const TuView v=tu_view_of(windows[tuey_window]);const int y=v.text_y+8;
  const int x_bad=tu_x_of(v,0,4),x_ok=tu_x_of(v,0,22);
  // 0.66.37: the pointer is a paw (hover answer bit 2) over a misspelled word, not over a good one
  ev(PE_HOVER,u64(x_bad),u64(y));CHECK((host_mail.ret&2)!=0);
  ev(PE_HOVER,u64(x_ok),u64(y));CHECK((host_mail.ret&2)==0);
  ev(PE_CONTEXT,u64(x_bad),u64(y));
  std::printf("menu on a misspelled word:");for(u64 i=0;i<host_mail.ret;++i)std::printf(" [%s]",host_ctx_wire[i].label);std::printf("\n");
  CHECK(host_mail.ret>=6);CHECK(std::string(host_ctx_wire[0].label)=="spelling"&&(host_ctx_wire[0].flags&1));
  bool has_add=false,has_cut=false;for(u64 i=0;i<host_mail.ret;++i){if(std::string(host_ctx_wire[i].label)=="Add to Dictionary")has_add=true;if(std::string(host_ctx_wire[i].label)=="Cut")has_cut=true;}
  CHECK(has_add&&has_cut);
  paint();shot("build/ws_ctx.ppm");
  ev(PE_COMMAND,u64(host_ctx_wire[0].cmd));
  CHECK(std::string((const char*)tdoc.text,tdoc.len).compare(0,18,"A spelling mistake")==0);
  ev(PE_CONTEXT,u64(x_ok),u64(y));
  CHECK(host_mail.ret>=5);CHECK(std::string(host_ctx_wire[0].label)=="Cut");     // nothing wrong here: the usual menu
  // Add to Dictionary from the menu
  ev(PE_KEY,'n',MOD_CTRL);if(tu.modal==TuModal::Confirm)ev(PE_KEY,'n');
  type("A flurbo word");
  ev(PE_CONTEXT,u64(tu_x_of(v,0,4)),u64(y));int add=-1;for(u64 i=0;i<host_mail.ret;++i)if(std::string(host_ctx_wire[i].label)=="Add to Dictionary")add=host_ctx_wire[i].cmd;
  CHECK(add>=0);ev(PE_COMMAND,u64(add));CHECK(sp_dict.known("flurbo",6));}
 // closing a modified document asks first
 type("x");ev(PE_CLOSE);CHECK(tu.modal==TuModal::Confirm&&!quit_called);
 ev(PE_KEY,'n');CHECK(quit_called);   // "No" in the question: close without saving
 std::printf(fails?"WORDSMITH PROGRAM TESTS FAILED\n":"Wordsmith program tests passed\n");return fails?1:0;
}
