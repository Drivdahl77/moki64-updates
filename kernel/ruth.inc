#include "../include/version.hpp"
// Ruth (0.27.0): MOKI 64's assistant. Included by desktop.inc after the programs she drives.
//
// Ruth is named for the friend who designed the MOKI 64 logo.
//
// Three ways to talk to her, all ending in ruth_ask():
//   - her window (Ctrl+Space, the Ruth button on the taskbar, or the start menu): type and press Enter;
//   - the Console: RUTH TAKE A LETTER (works in the full-screen console for what needs no window);
//   - your voice: run.sh starts scripts/ruth_helper.py on the computer, which listens for "Ruth",
//     turns speech into text and speaks her answers. It talks to MOKI 64 over QEMU's network
//     (port from fw_cfg opt/moki/ruth, at 10.0.2.2), one line per message:
//        helper -> MOKI 64:  HEARD <words>   WAKE   IDLE   STATUS <text>
//        MOKI 64 -> helper:  HELLO <version>   SAY <text>   STOP   MODE DICTATION|COMMAND
//
// What she understands is in include/ruth.hpp (tested on the host by tests/ruth.cpp).
extern "C" const uint8_t ruth_icon_48[],ruth_icon_16[];

constexpr unsigned ruth_line_count=90,ruth_result_max=40,ruth_reminder_max=12;
struct RuthLine{uint8_t who;int16_t result;char text[360];};      // who: 0 you, 1 Ruth, 2 a found file
struct RuthResult{char path[512];char name[128];int64_t day;uint32_t fat;bool dated;};
struct RuthReminder{bool on;int64_t due;char text[160];bool missed;};
struct RuthHot{int y0,y1,result;};
struct RuthState{
 RuthLine lines[ruth_line_count];unsigned count=0;
 int scroll=0;                                   // rows scrolled up from the newest
 tuey::Field field{};bool fresh=false;
 char history[10][256];unsigned hist_n=0;int hist_at=-1;
 RuthResult results[ruth_result_max];unsigned result_n=0;
 RuthReminder rem[ruth_reminder_max];
 bool dictating=false,cap=true,confirm_new=false;
 uint32_t last_pos=0,last_len=0;bool last_valid=false;
 char last_said[600];char signer[64];
 bool console=false;                             // also print replies in the Console
 bool listening=false;char status[160];
 int hover=-1,hover_control=-1;
 bool voice_on=true;                            // the Voice button: Ruth listens and speaks
 int pressed=-1;                                 // a button held down (1000 Ask, 1002 Voice)
 char pending[256];                              // a question she offered to look up ("yes" does it)
 unsigned joke=0;uint64_t seed=0;
 bool asked=false;                               // her answer was a question: listen longer for the reply
 bool macro=false;                               // running the steps of a "do:" line from the lexicon
 // ChatGPT (0.28.9): she asks only when told, and keeps an answer only when told to
 bool ai_ready=false,ai_wait=false,ai_have=false,ai_told=false,pending_ai=false;
 char ai_why[160];char ai_q[256];char ai_a[800];
 RuthHot hots[48];unsigned hot_n=0;
 uint64_t last_check=0;
};
RuthState rs{};
// What Ruth remembers between starts (0.27.0 Phase 3): C:\SYSTEM\RUTH.TXT, with her reminders.
struct RuthConfig{uint16_t pause=500,rate=115;bool wake=true;char addr1[96]{},addr2[96]{};};
RuthConfig rcfg{};
#include "accounts_core.inc"
// ruth_file lives in accounts_core.inc
bool ruth_loaded=false;
void ruth_save();
bool ruth_voice_connected();
void ruth_send(const char* verb,const char* text);

// ---- the transcript --------------------------------------------------------------------------
void ruth_add(uint8_t who,const char* text,int result=-1){
 if(rs.count==ruth_line_count){for(unsigned i=1;i<ruth_line_count;++i)rs.lines[i-1]=rs.lines[i];--rs.count;}
 auto& l=rs.lines[rs.count++];l.who=who;l.result=int16_t(result);copystr(l.text,text,sizeof l.text);
 rs.scroll=0;dirty=true;
}
// Ruth answers: in her window, in the Console when asked there, and aloud when the helper runs.
void ruth_reply(const char* text,const char* spoken=nullptr){
 ruth_add(1,text);
 copystr(rs.last_said,spoken?spoken:text,sizeof rs.last_said);
 if(rs.console){say(text);say("\n");}
 if(ruth_voice_connected()&&rs.voice_on)ruth_send("SAY",spoken?spoken:text);
 log("RUTH: ");log(text);log("\n");
}

// ---- time ------------------------------------------------------------------------------------
bool ruth_today(int64_t& day,int& minute){
 clk::Civil c;if(!local_now(c)){day=0;minute=0;return false;}
 day=ruth::days_from_civil(c.year,c.month,c.day);minute=int(c.hour*60+c.minute);return true;
}
void ruth_clock_text(int minute,char* out,unsigned cap){
 clk::Civil c{};c.hour=unsigned(minute/60);c.minute=unsigned(minute%60);
 copystr(out,clk::time_text(c,settings.h24).s,cap);
}
// "2:15 PM" or "Nov 3, 2:15 PM" for a found file.
void ruth_when_text(const RuthResult& r,int64_t today,char* out,unsigned cap){
 out[0]=0;if(!r.dated){copystr(out,"no date",cap);return;}
 const unsigned d=r.fat>>16,t=r.fat&0xffff;
 if(r.day!=today){const ruth::Civil c=ruth::civil_from_days(r.day);append(out,cap,clk::month_short[c.m-1]);append(out,cap," ");char n[8];decimal(c.d,n);append(out,cap,n);
  const ruth::Civil tc=ruth::civil_from_days(today);if(c.y!=tc.y){append(out,cap,", ");decimal(uint64_t(c.y),n);append(out,cap,n);}append(out,cap,", ");}
 (void)d;char tt[24];ruth_clock_text(int((t>>11)*60+((t>>5)&63)),tt,sizeof tt);append(out,cap,tt);
}

// ---- Wordsmith: letters and dictation ---------------------------------------------------------
void ruth_mode(bool dictation){rs.dictating=dictation;if(ruth_voice_connected())ruth_send("MODE",dictation?"DICTATION":"COMMAND");dirty=true;}
// Types text at the end of the Wordsmith document, remembering it for "scratch that".
#ifndef MOKI_USERLAND
void ruth_type(const char* s){
 const uint32_t n=uint32_t(jfs::length(s));if(!n)return;
 tdoc.cursor=tdoc.anchor=tdoc.len;
 const uint32_t at=tdoc.cursor;
 if(!tdoc.insert(reinterpret_cast<const uint8_t*>(s),n,tuey::Kind::Other)){ruth_reply("The document is full, so I couldn't add that.");return;}
 rs.last_pos=at;rs.last_len=n;rs.last_valid=true;
 tu.follow=true;dirty=true;
}
#else
void ruth_type(const char*){}
#endif
void ruth_title_case(const char* in,char* out,unsigned cap){
 unsigned n=0;bool start=true;
 for(const char* p=in;*p&&n+1<cap;++p){char c=*p;if(start&&c>='a'&&c<='z')c=char(c-32);start=c==' '||c=='-';out[n++]=c;}
 out[n]=0;
}
// Starts a new document, unless that would throw away unsaved work (then asks once).
#ifndef MOKI_USERLAND
bool ruth_new_document(){
 auto& w=windows[tuey_window];
 if(w.open&&tdoc.modified&&tdoc.len&&!rs.confirm_new){
  rs.confirm_new=true;
  rs.asked=true;
  ruth_reply("Wordsmith has unsaved changes. Say \"save it\" first, or ask me again to start over and lose them.");
  return false;
 }
 rs.confirm_new=false;
 tuey_launch();tu_perform(TuAct::New);tu.modal=TuModal::None;
 rs.last_valid=false;rs.cap=true;
 return true;
}
#else
bool ruth_new_document(){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");return false;}
#endif
#ifndef MOKI_USERLAND
void ruth_date_line(char* out,unsigned cap){
 clk::Civil c;if(!local_now(c)){out[0]=0;return;}
 copystr(out,clk::month_long[c.month-1],cap);append(out,cap," ");char n[8];decimal(c.day,n);append(out,cap,n);append(out,cap,", ");decimal(uint64_t(c.year),n);append(out,cap,n);
}
#endif
#ifndef MOKI_USERLAND
void ruth_letter(const char* to,bool memo){
 if(!ruth_new_document())return;
 char date[48];ruth_date_line(date,sizeof date);
 char t[400];t[0]=0;
 if(memo){
  copystr(t,"MEMO\n\nDate: ",sizeof t);append(t,sizeof t,date);append(t,sizeof t,"\nTo: ");
  char who[128];ruth_title_case(to,who,sizeof who);append(t,sizeof t,who);append(t,sizeof t,"\nFrom: ");append(t,sizeof t,rs.signer);append(t,sizeof t,"\nSubject: \n\n");
 }else{
  t[0]=0;
  if(rcfg.addr1[0]){append(t,sizeof t,rcfg.addr1);append(t,sizeof t,"\n");if(rcfg.addr2[0]){append(t,sizeof t,rcfg.addr2);append(t,sizeof t,"\n");}append(t,sizeof t,"\n");}
  append(t,sizeof t,date);append(t,sizeof t,"\n\n");
  if(to[0]){char who[128];ruth_title_case(to,who,sizeof who);append(t,sizeof t,"Dear ");append(t,sizeof t,who);append(t,sizeof t,",\n\n");}
 }
 ruth_type(t);rs.last_valid=false;rs.cap=true;
 ruth_mode(true);
 copystr(tu.name,memo?"New memo":"New letter",sizeof tu.name);
 ruth_reply(memo?"Ready for your memo. Go ahead and talk; say \"that's all\" when you're done.":to[0]?"Ready. I've started the letter with the date and the greeting. Go ahead; say \"that's all\" when you're done.":"Ready. I've put today's date at the top. Go ahead; say \"new paragraph\" for a new paragraph and \"that's all\" when you're done.");
}
#else
void ruth_letter(const char*,bool){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");}
#endif
#ifndef MOKI_USERLAND
void ruth_dictate(const char* words){
 if(!windows[tuey_window].open)tuey_launch();
 const bool fresh=!tdoc.len||tdoc.text[tdoc.len-1]=='\n'||tdoc.text[tdoc.len-1]==' ';
 if(tdoc.len){const uint8_t last=tdoc.text[tdoc.len-1];if(last=='.'||last=='!'||last=='?')rs.cap=true;}
 else rs.cap=true;
 char out[1200];ruth::dictate(words,out,sizeof out,rs.cap,fresh);
 ruth_type(out);
}
#else
void ruth_dictate(const char*){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");}
#endif
#ifndef MOKI_USERLAND
void ruth_scratch(){
 if(!rs.last_valid||tdoc.len!=rs.last_pos+rs.last_len){ruth_reply("I can only take out the last words I typed.");return;}
 tdoc.anchor=rs.last_pos;tdoc.cursor=rs.last_pos+rs.last_len;tdoc.delete_selection();
 rs.last_valid=false;tu.follow=true;dirty=true;
 rs.cap=!tdoc.len||tdoc.text[tdoc.len-1]=='\n'||tdoc.text[tdoc.len-1]=='.'||tdoc.text[tdoc.len-1]=='?'||tdoc.text[tdoc.len-1]=='!';
 ruth_reply("Taken out.");
}
#else
void ruth_scratch(){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");}
#endif
// Where Ruth saves: B:\ when asked, else C:\DOCS\TUEY (or C:\DOCS, or C:\).
#ifndef MOKI_USERLAND
void ruth_doc_folder(char drive,char* out,unsigned cap){
 if(drive=='B'){copystr(out,"B:\\",cap);return;}
 if(user_docs_folder(out,cap))return;   // 0.66.33: a person's own DOCUMENTS folder
 const char* tries[]={"C:\\DOCS\\TUEY","C:\\DOCS","C:\\"};
 for(const char* t:tries){const int id=filesystem.mounted?filesystem.resolve(t):-1;if(id>=0&&filesystem.entries()[id].kind==2){copystr(out,t,cap);return;}}
 copystr(out,"C:\\",cap);
}
#endif
#ifndef MOKI_USERLAND
void ruth_save(const ruth::Intent& in){
 if(!windows[tuey_window].open||!tdoc.len){ruth_reply("There's nothing in Wordsmith to save yet.");return;}
 char path[1024];
 if(!in.name[0]&&!in.drive&&tu.path[0])copystr(path,tu.path,sizeof path);
 else {
  char name[160];
  if(in.name[0])ruth_title_case(in.name,name,sizeof name);
  else if(tu.path[0])copystr(name,tuey::leaf(tu.path),sizeof name);
  else {char d[48];ruth_date_line(d,sizeof d);copystr(name,rs.dictating||jfs::length(tu.name)?"Letter ":"Document ",sizeof name);for(char* p=d;*p;++p)if(*p==',')*p=' ';append(name,sizeof name,d);}
  // no characters the disks refuse
  for(char* p=name;*p;++p)if(*p=='\\'||*p=='/'||*p==':'||*p=='*'||*p=='?'||*p=='"'||*p=='<'||*p=='>'||*p=='|')*p='-';
  char folder[64];ruth_doc_folder(in.drive,folder,sizeof folder);
  if(!tuey::join(path,sizeof path,folder,name)){ruth_reply("That name is too long.");return;}
  if(!tuey::ensure_extension(path,sizeof path)){ruth_reply("That name is too long.");return;}
 }
 const char* err=tu_save_to(path);
 if(err){char m[400];copystr(m,"I couldn't save it: ",sizeof m);append(m,sizeof m,err);ruth_reply(m);return;}
 char m[700];copystr(m,"Saved as ",sizeof m);append(m,sizeof m,path);append(m,sizeof m,".");
 char sp[300];copystr(sp,"Saved as ",sizeof sp);append(sp,sizeof sp,tuey::leaf(path));
 ruth_reply(m,sp);
}
#else
void ruth_save(const ruth::Intent&){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");}
#endif
#ifndef MOKI_USERLAND
void ruth_sign(const char* name){
 if(!windows[tuey_window].open||!tdoc.len){ruth_reply("Start a letter first, then I'll sign it.");return;}
 if(name[0]){ruth_title_case(name,rs.signer,sizeof rs.signer);ruth_save();}
 char t[200];copystr(t,"\n\nSincerely,\n\n",sizeof t);append(t,sizeof t,rs.signer[0]?rs.signer:"");append(t,sizeof t,"\n");
 ruth_type(t);rs.cap=true;
 ruth_reply(rs.signer[0]?"Signed.":"I've added \"Sincerely\". Say \"sign it\" and your name next time and I'll remember it.");
}
#else
void ruth_sign(const char*){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");}
#endif
#ifndef MOKI_USERLAND
void ruth_read_back(){
 if(!windows[tuey_window].open||!tdoc.len){ruth_reply("There's nothing in Wordsmith to read.");return;}
 static char text[4000];uint32_t n=0;const uint32_t from=tdoc.len>3990?tdoc.len-3990:0;
 for(uint32_t i=from;i<tdoc.len&&n+1<sizeof text;++i){const uint8_t c=tdoc.text[i];text[n++]=c=='\n'||c=='\t'?' ':(c>=32&&c<127?char(c):' ');}
 text[n]=0;
 if(ruth_voice_connected()&&rs.voice_on){ruth_add(1,"Reading the document aloud.");ruth_send("SAY",text);copystr(rs.last_said,text,sizeof rs.last_said);return;}
 char m[360];copystr(m,rs.voice_on?"I can read aloud when the voice helper runs (start MOKI 64 with run.sh). It begins: ":"My voice is off (the Voice button). It begins: ",sizeof m);
 const uint32_t k=n>200?200:n;char head[220];for(uint32_t i=0;i<k;++i)head[i]=text[i];head[k]=0;append(m,sizeof m,head);if(n>200)append(m,sizeof m,"...");
 ruth_reply(m);
}
#else
void ruth_read_back(){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");}
#endif

// ---- finding files ---------------------------------------------------------------------------
bool ruth_ext(const char* name,const char* e){const char* dot=nullptr;for(const char* p=name;*p;++p)if(*p=='.')dot=p;return dot&&jfs::same(dot+1,e);}
bool ruth_type_ok(const char* name,ruth::DocType t){
 if(t==ruth::DT_ALL)return true;
 if(t==ruth::DT_SHEETS)return ruth_ext(name,"BKS")||ruth_ext(name,"CSV");
 return tuey::is_text_name(name);
}
int64_t ruth_day_of_fat(uint32_t fat){const unsigned d=fat>>16;if(!d)return -1;return ruth::days_from_civil(1980+(d>>9),(d>>5)&15,d&31);}
static uint8_t ruth_scan[256*1024];
// Does the file contain `words`? (Case is ignored; formatted Wordsmith files keep their text readable.)
bool ruth_contains(const char* path,uint64_t size,const char* words){
 if(!words[0])return true;
 if(size>sizeof ruth_scan)size=sizeof ruth_scan;
 uint64_t got=0;
 if(is_b_path(path)){if(b_read_all(path,ruth_scan,sizeof ruth_scan,got))return false;}
 else {const int id=filesystem.resolve(path);if(id<0||!filesystem.read_at(unsigned(id),0,ruth_scan,size_t(size)))return false;got=size;}
 const unsigned n=unsigned(jfs::length(words));
 for(uint64_t i=0;i+n<=got;++i){unsigned k=0;while(k<n&&ruth::low(char(ruth_scan[i+k]))==ruth::low(words[k]))++k;if(k==n)return true;}
 return false;
}
struct RuthQuery{ruth::DocType type;ruth::DateField field;ruth::Range when;char name[128];char contains[96];char drive;unsigned undated;};
void ruth_consider(RuthQuery& q,const char* path,const char* name,uint32_t created,uint32_t modified,uint64_t size){
 if(!ruth_type_ok(name,q.type))return;
 if(q.name[0]){
  // every word of the name must appear in the file name
  ruth::Words want;ruth::split(q.name,want);
  for(unsigned i=0;i<want.n;++i)if(!ruth::has(name,want[i]))return;
 }
 uint32_t fat=q.field==ruth::DF_CREATED&&created?created:(modified?modified:created);
 const int64_t dc=ruth_day_of_fat(created),dm=ruth_day_of_fat(modified);
 if(q.when.set){
  bool in=false;
  auto inside=[&](int64_t d){return d>=0&&d>=q.when.from&&d<q.when.to;};
  if(q.field==ruth::DF_CREATED)in=created?inside(dc):inside(dm);
  else if(q.field==ruth::DF_MODIFIED)in=inside(dm>=0?dm:dc);
  else {in=inside(dc)||inside(dm);if(inside(dc)&&!inside(dm))fat=created;}
  if(!created&&!modified){++q.undated;return;}
  if(!in)return;
 }
 if(q.contains[0]&&!ruth_contains(path,size,q.contains))return;
 // keep the newest ruth_result_max
 RuthResult r{};copystr(r.path,path,sizeof r.path);copystr(r.name,name,sizeof r.name);r.fat=fat;r.dated=fat!=0;r.day=ruth_day_of_fat(fat);
 unsigned at=rs.result_n;
 while(at>0&&rs.results[at-1].fat<r.fat)--at;
 if(at>=ruth_result_max)return;
 if(rs.result_n<ruth_result_max)++rs.result_n;
 for(unsigned i=rs.result_n-1;i>at;--i)rs.results[i]=rs.results[i-1];
 rs.results[at]=r;
}
bool ruth_system_path(const char* p){const char* pre="C:\\SYSTEM\\";for(unsigned i=0;pre[i];++i)if(ruth::low(p[i])!=ruth::low(pre[i]))return false;return true;}
void ruth_scan_c(RuthQuery& q){
 auto& fs=filesystem;if(!fs.mounted)return;
 for(unsigned i=1;i<jfs::capacity;++i){
  const auto& e=fs.entries()[i];if(e.kind!=1)continue;
  char path[512];if(!fs.path(i,path,sizeof path))continue;
  if(ruth_system_path(path))continue;   // MOKI 64's own files (settings, history, Ruth's file)
  ruth_consider(q,path,e.name,fat_from_utc(jfs::created(e)),fat_from_utc(jfs::modified(e)),e.size);
 }
}
void ruth_scan_b(RuthQuery& q){
 if(!exchange.mounted)return;
 struct Dir{char path[512];uint32_t cluster;unsigned depth;};
 static Dir stack[64];unsigned top=0;
 copystr(stack[0].path,"B:\\",sizeof stack[0].path);stack[0].cluster=exchange.root;stack[0].depth=0;top=1;
 unsigned seen=0;
 while(top&&seen<4000){
  const Dir d=stack[--top];
  static fat32::Entry items[256];unsigned n=0;
  exchange.list(d.cluster,[&](const fat32::Entry& e){if(n<256)items[n++]=e;return n<256;});
  for(unsigned i=0;i<n;++i){
   const auto& e=items[i];++seen;char p[512];copystr(p,d.path,sizeof p);if(jfs::length(p)>3)append(p,sizeof p,"\\");append(p,sizeof p,e.name);
   if(e.directory){if(top<64&&d.depth<8&&e.cluster){copystr(stack[top].path,p,sizeof stack[top].path);stack[top].cluster=e.cluster;stack[top].depth=d.depth+1;++top;}continue;}
   ruth_consider(q,p,e.name,uint32_t(e.created_date)<<16|e.created_time,uint32_t(e.modified_date)<<16|e.modified_time,e.size);
  }
 }
}
void ruth_show_results(const char* intro,const char* spoken_intro){
 int64_t today;int minute;ruth_today(today,minute);
 ruth_reply(intro,spoken_intro);
 for(unsigned i=0;i<rs.result_n;++i){
  const auto& r=rs.results[i];char line[360],n[8],when[48];
  decimal(i+1,n);copystr(line,n,sizeof line);append(line,sizeof line,".  ");append(line,sizeof line,r.name);append(line,sizeof line,"   ");
  ruth_when_text(r,today,when,sizeof when);append(line,sizeof line,when);append(line,sizeof line,"   ");
  char folder[512];copystr(folder,r.path,sizeof folder);unsigned k=unsigned(jfs::length(folder));while(k&&folder[k-1]!='\\')--k;if(k>3)--k;folder[k]=0;append(line,sizeof line,folder);
  ruth_add(2,line,int(i));
  if(rs.console){say(line);say("\n");}
 }
 if(rs.result_n)ruth_add(1,"Click one, or say \"open number 1\".");
}
void ruth_find(const ruth::Intent& in){
 RuthQuery q{};q.type=in.type;q.field=in.field;q.when=in.when;copystr(q.name,in.name,sizeof q.name);copystr(q.contains,in.contains,sizeof q.contains);q.drive=in.drive;
 rs.result_n=0;
 if(q.drive!='B')ruth_scan_c(q);
 if(q.drive!='C')ruth_scan_b(q);
 int64_t today;int minute;ruth_today(today,minute);
 const char* noun=in.type==ruth::DT_SHEETS?"spreadsheet":in.type==ruth::DT_ALL?"file":"document";
 char what[200];what[0]=0;
 if(in.when.set){char r[96];ruth::range_text(in.when,today,r,sizeof r);
  append(what,sizeof what,in.field==ruth::DF_CREATED?" created ":in.field==ruth::DF_MODIFIED?" changed ":" from ");
  if(in.field!=ruth::DF_ANY&&r[0]>='A'&&r[0]<='Z'&&in.when.to-in.when.from==1)append(what,sizeof what,"on ");append(what,sizeof what,r);}
 if(in.name[0]){append(what,sizeof what," named \"");append(what,sizeof what,in.name);append(what,sizeof what,"\"");}
 if(in.contains[0]){append(what,sizeof what,rs.result_n==1?" that mentions \"":" that mention \"");append(what,sizeof what,in.contains);append(what,sizeof what,"\"");}
 if(in.drive){append(what,sizeof what," on ");char d[3]={in.drive,':',0};append(what,sizeof what,d);}
 char m[400],sp[400],n[12];
 if(!rs.result_n){
  copystr(m,"I didn't find any ",sizeof m);append(m,sizeof m,noun);append(m,sizeof m,"s");append(m,sizeof m,what);append(m,sizeof m,".");
  if(q.undated){append(m,sizeof m," (");decimal(q.undated,n);append(m,sizeof m,n);append(m,sizeof m,q.undated==1?" older file on C: has no date: it was saved before MOKI 64 0.27.0.)":" older files on C: have no dates: they were saved before MOKI 64 0.27.0.)");}
  ruth_reply(m);return;
 }
 decimal(rs.result_n,n);
 copystr(m,rs.result_n==ruth_result_max?"Here are the newest ":"I found ",sizeof m);append(m,sizeof m,n);append(m,sizeof m," ");append(m,sizeof m,noun);if(rs.result_n!=1)append(m,sizeof m,"s");append(m,sizeof m,what);append(m,sizeof m,":");
 copystr(sp,m,sizeof sp);sp[jfs::length(sp)-1]='.';
 for(unsigned i=0;i<rs.result_n&&i<5;++i){char k[8];decimal(i+1,k);append(sp,sizeof sp," Number ");append(sp,sizeof sp,k);append(sp,sizeof sp,", ");
  char nm[128];copystr(nm,rs.results[i].name,sizeof nm);for(int j=int(jfs::length(nm))-1;j>0;--j)if(nm[j]=='.'){nm[j]=0;break;}append(sp,sizeof sp,nm);append(sp,sizeof sp,".");}
 if(q.undated&&in.when.set){append(m,sizeof m," (");decimal(q.undated,n);append(m,sizeof m,n);append(m,sizeof m,q.undated==1?" older file on C: has no date.)":" older files on C: have no dates.)");}
 ruth_show_results(m,sp);
}
// Opens a path in the program that fits it.
void ruth_open_path(const char* path){
 const char* name=tuey::leaf(path);
 const bool b=is_b_path(path);
 const int kind=b?b_kind(path):(filesystem.resolve(path)>=0?int(filesystem.entries()[filesystem.resolve(path)].kind):0);
 char m[600];
 if(kind==2||(path[1]==':'&&(!path[2]||(path[2]=='\\'&&!path[3])))){launch(0);char p[1024];copystr(p,path,sizeof p);if(!p[2]){p[2]='\\';p[3]=0;}navigate(p);copystr(m,"Here's ",sizeof m);append(m,sizeof m,p);append(m,sizeof m," in Files.");ruth_reply(m);return;}
 if(!kind){copystr(m,"I can't find ",sizeof m);append(m,sizeof m,path);append(m,sizeof m," any more.");ruth_reply(m);return;}
 const char* program="";
 if(tuey::is_text_name(name)){tuey_open_file(path);program=" in Wordsmith";}
 else if(bk_is_sheet_name(name)){book_open_file(path);program=" in Bookkeeper";}
 else if(ruth_ext(name,"HTM")||ruth_ext(name,"HTML")){web_open_file(path);program=" in the Browser";}
 else {launch(0);char folder[1024];copystr(folder,path,sizeof folder);unsigned k=unsigned(jfs::length(folder));while(k&&folder[k-1]!='\\')--k;if(k>3)--k;folder[k]=0;navigate(folder);
  copystr(m,"I don't have a program for ",sizeof m);append(m,sizeof m,name);append(m,sizeof m,", so here it is in Files.");ruth_reply(m);return;}
 copystr(m,"Opening ",sizeof m);append(m,sizeof m,name);append(m,sizeof m,program);append(m,sizeof m,".");ruth_reply(m);
}
void ruth_open_result(int64_t n){
 if(!rs.result_n){ruth_reply("Ask me to find something first, for example \"show the documents I wrote yesterday\".");return;}
 if(n==-1)n=rs.result_n;
 if(n<1||n>int64_t(rs.result_n)){char m[120],k[8];copystr(m,"I only have ",sizeof m);decimal(rs.result_n,k);append(m,sizeof m,k);append(m,sizeof m,rs.result_n==1?" result.":" results.");ruth_reply(m);return;}
 ruth_open_path(rs.results[n-1].path);
}
void ruth_open_last(ruth::DocType t){
 RuthQuery q{};q.type=t;q.field=ruth::DF_MODIFIED;
 rs.result_n=0;ruth_scan_c(q);ruth_scan_b(q);
 if(!rs.result_n||!rs.results[0].dated){ruth_reply("I couldn't tell which document you worked on last. Files saved before 0.27.0 on C: have no dates.");return;}
 ruth_open_path(rs.results[0].path);
}
// 0.28.1: a name with a type ("guitars.bks") opens in the program for that type: Bookkeeper
// for .BKS and .CSV, Wordsmith for .TUI and .TXT, the Browser for .HTM. She looks in the search
// path's folders first, in order, then anywhere on C: and B:, so no path is needed.
bool ruth_has_type(const char* n){const char* dot=nullptr;for(const char* p=n;*p;++p)if(*p=='.')dot=p;if(!dot||dot==n)return false;unsigned k=0;for(const char* p=dot+1;*p;++p,++k)if(!((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||(*p>='0'&&*p<='9')))return false;return k>=1&&k<=4;}
bool ruth_can_open(const char* n){return tuey::is_text_name(n)||bk_is_sheet_name(n)||ruth_ext(n,"HTM")||ruth_ext(n,"HTML");}
void ruth_open_typed(const ruth::Intent& in){
 char found[1024];
 if(in.drive!='B'&&in.drive!='C'&&search_path_find(in.name,found,sizeof found)){ruth_open_path(found);return;}
 // not in the path: anywhere on C: and B:, by its exact name
 RuthQuery q{};q.type=ruth::DT_ALL;copystr(q.name,in.name,sizeof q.name);q.drive=in.drive;
 rs.result_n=0;if(q.drive!='B')ruth_scan_c(q);if(q.drive!='C')ruth_scan_b(q);
 unsigned exact=0,first=0;
 for(unsigned i=0;i<rs.result_n;++i)if(jfs::same(rs.results[i].name,in.name)){if(!exact)first=i;++exact;}
 if(exact==1){ruth_open_path(rs.results[first].path);return;}
 char m[600];
 if(exact>1){
  unsigned o=0;for(unsigned i=0;i<rs.result_n;++i)if(jfs::same(rs.results[i].name,in.name))rs.results[o++]=rs.results[i];rs.result_n=o;
  char n[8];decimal(exact,n);copystr(m,"There are ",sizeof m);append(m,sizeof m,n);append(m,sizeof m," files called ");append(m,sizeof m,in.name);append(m,sizeof m,". Which one?");rs.asked=true;
  ruth_show_results(m,nullptr);return;
 }
 copystr(m,"I couldn't find ",sizeof m);append(m,sizeof m,in.name);
 if(in.drive){append(m,sizeof m," on drive ");char d[2]={in.drive,0};append(m,sizeof m,d);append(m,sizeof m,".");ruth_reply(m);return;}
 if(search_path_count()){char sp[600];search_path_spoken(sp,sizeof sp);append(m,sizeof m," in your search path (");append(m,sizeof m,sp);append(m,sizeof m,") or anywhere else on C: or B:.");}
 else append(m,sizeof m," anywhere on C: or B:.");
 ruth_reply(m);
}
// "open budget": the best match by name on C: and B: (files and folders).
void ruth_open_name(const ruth::Intent& in){
 if(!in.name[0]){if(in.drive){char p[4]={in.drive,':','\\',0};ruth_open_path(p);}return;}
 if(ruth_has_type(in.name)){ruth_open_typed(in);return;}
 // 0.28.1: "open guitars": a GUITARS.BKS (or .TUI ...) in the search path comes first, if there is just one
 {char found[1024];if(!in.drive&&search_path_find_stem(in.name,found,sizeof found,[](const char* n){return ruth_can_open(n);})==1){ruth_open_path(found);return;}}
 RuthQuery q{};q.type=ruth::DT_ALL;copystr(q.name,in.name,sizeof q.name);q.drive=in.drive;
 rs.result_n=0;if(q.drive!='B')ruth_scan_c(q);if(q.drive!='C')ruth_scan_b(q);
 // folders on C: count too
 if(!rs.result_n&&q.drive!='B'&&filesystem.mounted){
  for(unsigned i=1;i<jfs::capacity;++i){const auto& e=filesystem.entries()[i];if(e.kind!=2||!ruth::has(e.name,in.name))continue;char p[512];if(filesystem.path(i,p,sizeof p)){ruth_open_path(p);return;}}
 }
 if(!rs.result_n){char m[300];copystr(m,"I couldn't find anything called \"",sizeof m);append(m,sizeof m,in.name);append(m,sizeof m,"\".");ruth_reply(m);return;}
 // an exact name (with or without its extension) wins
 for(unsigned i=0;i<rs.result_n;++i){char nm[128];copystr(nm,rs.results[i].name,sizeof nm);for(int j=int(jfs::length(nm))-1;j>0;--j)if(nm[j]=='.'){nm[j]=0;break;}
  if(jfs::same(nm,in.name)||jfs::same(rs.results[i].name,in.name)){ruth_open_path(rs.results[i].path);return;}}
 if(rs.result_n==1){ruth_open_path(rs.results[0].path);return;}
 char m[200],n[8];decimal(rs.result_n,n);copystr(m,"I found ",sizeof m);append(m,sizeof m,n);append(m,sizeof m," that could be it. Which one?");rs.asked=true;
 ruth_show_results(m,nullptr);
}

// ---- the search path (0.28.1) ------------------------------------------------------------------------
void ruth_path_show(){
 const int n=search_path_count();
 if(!n){ruth_reply("Your search path is empty, so I look everywhere on C: and B: for a file you name. Say \"reset my search path\" for the usual folders.");return;}
 char sp[600],m[800];search_path_spoken(sp,sizeof sp);
 copystr(m,n==1?"When you name a file, I look in ":"When you name a file, I look in these folders, in order: ",sizeof m);append(m,sizeof m,sp);
 append(m,sizeof m,". Then anywhere else on C: and B:.");
 bool missing=false;for(int i=0;i<n;++i)if(!search_path_folder_exists(search_path_dir(i))){if(!missing)append(m,sizeof m," (Not there now:");else append(m,sizeof m,",");append(m,sizeof m," ");append(m,sizeof m,search_path_dir(i));missing=true;}
 if(missing)append(m,sizeof m,".)");
 ruth_reply(m);
}
// "guitars" -> the folder called that on C: (or B:); "C:\GUITARS" as it is. Empty if none.
void ruth_folder_named(const char* said,char* out,unsigned cap){
 out[0]=0;
 for(const char* p=said;*p;++p)if(*p==':'){const char* why=nullptr;if(!search_path_normalize(said,out,cap,why))out[0]=0;return;}
 int best=-1;unsigned best_len=0;bool exact=false;
 if(filesystem.mounted)for(unsigned i=1;i<jfs::capacity;++i){
  const auto& e=filesystem.entries()[i];if(e.kind!=2)continue;
  const bool same=jfs::same(e.name,said);if(!same&&(exact||!ruth::has(e.name,said)))continue;
  char p[512];if(!filesystem.path(i,p,sizeof p)||ruth_system_path(p))continue;
  const unsigned l=unsigned(jfs::length(p));
  if((same&&!exact)||best<0||l<best_len){best=int(i);best_len=l;exact=exact||same;copystr(out,p,cap);}
 }
 if(out[0])return;
 // drive B: (its top level)
 {
  char top[512];copystr(top,"B:\\",sizeof top);
  b_list(top,[&](const char* name,bool d,uint32_t){if(d&&(jfs::same(name,said)||ruth::has(name,said))&&!out[0]){copystr(out,"B:\\",cap);append(out,cap,name);}return !out[0];});
 }
}
void ruth_path_add(const char* said){
 char folder[512];ruth_folder_named(said,folder,sizeof folder);
 char m[700];
 if(!folder[0]){copystr(m,"I couldn't find a folder called \"",sizeof m);append(m,sizeof m,said);append(m,sizeof m,"\". You can also type it, like: add C:\\GUITARS to my search path.");ruth_reply(m);return;}
 const char* why=nullptr;
 if(!search_path_add(folder,why)){copystr(m,why?why:"I couldn't change the search path.",sizeof m);ruth_reply(m);return;}
 char sp[600];search_path_spoken(sp,sizeof sp);
 copystr(m,"Added ",sizeof m);append(m,sizeof m,folder);append(m,sizeof m," to your search path");
 if(!search_path_folder_exists(folder))append(m,sizeof m," (it isn't there yet)");
 append(m,sizeof m,". Now I look in ");append(m,sizeof m,sp);append(m,sizeof m,".");ruth_reply(m);
}
void ruth_path_remove(const char* said){
 char m[700];int at=-1;
 char norm[512];const char* why=nullptr;
 if(search_path_normalize(said,norm,sizeof norm,why))at=search_path_index(norm);
 if(at<0)for(int i=0;i<search_path_count();++i){const char* d=search_path_dir(i);const char* leaf=d;for(const char* p=d;*p;++p)if(*p=='\\'&&p[1])leaf=p+1;if(jfs::same(leaf,said)){at=i;break;}}
 if(at<0){copystr(m,"\"",sizeof m);append(m,sizeof m,said);append(m,sizeof m,"\" isn't in your search path.");ruth_reply(m);return;}
 char gone[300];copystr(gone,search_path_dir(at),sizeof gone);search_path_remove(at);
 copystr(m,"I took ",sizeof m);append(m,sizeof m,gone);append(m,sizeof m," out of your search path.");
 if(search_path_count()){char sp[600];search_path_spoken(sp,sizeof sp);append(m,sizeof m," It's now ");append(m,sizeof m,sp);append(m,sizeof m,".");}
 else append(m,sizeof m," It's empty now, so I look everywhere.");
 ruth_reply(m);
}

// ---- programs --------------------------------------------------------------------------------
void ruth_launch();
void ruth_start_app(ruth::App a){
 switch(a){
  case ruth::APP_WORDSMITH:tuey_launch();break;case ruth::APP_BOOKKEEPER:book_launch();break;case ruth::APP_CALCULATOR:calc_launch_program();break;
  case ruth::APP_BROWSER:web_launch();break;case ruth::APP_FILES:launch(0);break;case ruth::APP_NETWORK:lan_launch();break;
  case ruth::APP_CONTROL:cp_launch(-1);break;case ruth::APP_CONSOLE:launch(2);break;case ruth::APP_RUTH:ruth_reply("I'm right here.");return;default:return;
 }
 char m[80];copystr(m,"Opening ",sizeof m);append(m,sizeof m,ruth::app_name(a));append(m,sizeof m,".");ruth_reply(m);
}
void ruth_close_app(ruth::App a){
 int id=-1;
 switch(a){
  case ruth::APP_WORDSMITH:id=tuey_window;break;case ruth::APP_BOOKKEEPER:id=book_window;break;case ruth::APP_CALCULATOR:id=calc_window;break;
  case ruth::APP_BROWSER:id=web_window;break;case ruth::APP_FILES:id=navigator_window;break;case ruth::APP_NETWORK:id=lan_window;break;
  case ruth::APP_CONTROL:id=settings_window;break;case ruth::APP_CONSOLE:id=console_window;break;case ruth::APP_RUTH:id=ruth_window;break;default:break;
 }
 if(id<0)return;
 char m[120];
 if(!windows[id].open){copystr(m,ruth::app_name(a),sizeof m);append(m,sizeof m," isn't open.");m[0]=ruth::up(m[0]);ruth_reply(m);return;}
 switch(id){
  case tuey_window:tuey_request_close();break;case book_window:book_request_close();break;case calc_window:calc_request_close();break;
  case web_window:web_request_close();break;case lan_window:lan_request_close();break;case settings_window:settings_request_close();break;
  default:windows[id].open=false;focus_visible_window();break;
 }
 if(id==tuey_window&&windows[tuey_window].open){ruth_reply("Wordsmith is asking whether to save first.");return;}
 copystr(m,"Closed ",sizeof m);append(m,sizeof m,ruth::app_name(a));append(m,sizeof m,".");ruth_reply(m);
}

// ---- arithmetic (the Calculator's engine) -----------------------------------------------------
static calc::Calc ruth_calc;
void ruth_math(const ruth::Intent& in){
 if(!cs.fpu_ready){calc::fpu_init_kernel();cs.fpu_ready=true;calc_engine.clear_all();}
 ruth_calc.clear_all();
 char said[300];said[0]=0;
 for(unsigned i=0;i<in.math_n;++i){
  const auto& t=in.math[i];
  switch(t.kind){
   case 'n':{bool neg=false;for(const char* p=t.text;*p;++p){if(*p=='-'){neg=true;continue;}if(*p=='.')ruth_calc.point();else ruth_calc.digit(*p);}
    if(neg)ruth_calc.function(calc::F_NEGATE,"negate");append(said,sizeof said,t.text);break;}
   case '+':ruth_calc.op(calc::OP_ADD);append(said,sizeof said," + ");break;
   case '-':ruth_calc.op(calc::OP_SUB);append(said,sizeof said," - ");break;
   case '*':ruth_calc.op(calc::OP_MUL);append(said,sizeof said," x ");break;
   case '/':ruth_calc.op(calc::OP_DIV);append(said,sizeof said," / ");break;
   case '^':ruth_calc.op(calc::OP_POW);append(said,sizeof said," ^ ");break;
   case '(':ruth_calc.lparen();append(said,sizeof said,"(");break;
   case ')':ruth_calc.rparen();append(said,sizeof said,")");break;
   case 'f':
    if(jfs::same(t.text,"sqrt")){ruth_calc.function(calc::F_SQRT,"sqrt");append(said,sizeof said," (square root)");}
    else if(jfs::same(t.text,"square")){ruth_calc.function(calc::F_SQUARE,"sqr");append(said,sizeof said," squared");}
    else if(jfs::same(t.text,"cube")){ruth_calc.function(calc::F_CUBE,"cube");append(said,sizeof said," cubed");}
    break;
  }
 }
 ruth_calc.equals();
 char result[64];ruth_calc.display(result);
 char m[400];
 if(ruth_calc.error){copystr(m,"I couldn't work that out: ",sizeof m);append(m,sizeof m,result);ruth_reply(m);return;}
 copystr(m,said,sizeof m);append(m,sizeof m," = ");append(m,sizeof m,result);
 char sp[100];copystr(sp,"That's ",sizeof sp);append(sp,sizeof sp,result);
 ruth_reply(m,sp);
}

// ---- reminders and notes ---------------------------------------------------------------------
void ruth_remind(const ruth::Intent& in){
 const int64_t now=utc_now();
 if(!now){ruth_reply("I can't read the clock, so I can't keep time for reminders.");return;}
 int64_t due;
 if(in.delay>0)due=now+in.delay;
 else due=clk::from_local(clock_zone(),in.at_day*86400+int64_t(in.at_minute)*60);
 int slot=-1;for(unsigned i=0;i<ruth_reminder_max;++i)if(!rs.rem[i].on){slot=int(i);break;}
 if(slot<0){ruth_reply("I'm already keeping twelve reminders. Say \"cancel my reminders\" to clear them.");return;}
 auto& r=rs.rem[slot];r.on=true;r.due=due;r.missed=false;copystr(r.text,in.text,sizeof r.text);ruth_save();
 char m[400];copystr(m,"OK. ",sizeof m);
 if(in.delay>0){
  append(m,sizeof m,in.text[0]?"In ":"Timer set for ");char n[16];int64_t d=in.delay;
  if(d>=3600){decimal(uint64_t(d/3600),n);append(m,sizeof m,n);append(m,sizeof m,d/3600==1?" hour":" hours");d%=3600;if(d>=60)append(m,sizeof m," ");}
  if(d>=60){decimal(uint64_t(d/60),n);append(m,sizeof m,n);append(m,sizeof m,d/60==1?" minute":" minutes");d%=60;if(d)append(m,sizeof m," ");}
  if(d>0){decimal(uint64_t(d),n);append(m,sizeof m,n);append(m,sizeof m,d==1?" second":" seconds");}
 }else{
  int64_t today;int minute;ruth_today(today,minute);
  append(m,sizeof m,"At ");char t[24];ruth_clock_text(in.at_minute,t,sizeof t);append(m,sizeof m,t);
  if(in.at_day==today+1)append(m,sizeof m," tomorrow");else if(in.at_day>today+1){append(m,sizeof m," on ");const ruth::Civil c=ruth::civil_from_days(in.at_day);append(m,sizeof m,ruth::month_name(c.m));append(m,sizeof m," ");char n[8];decimal(c.d,n);append(m,sizeof m,n);}
 }
 if(in.text[0]){append(m,sizeof m," I'll remind you to ");append(m,sizeof m,in.text);append(m,sizeof m,".");}
 else append(m,sizeof m,".");
 if(!running)append(m,sizeof m," (Reminders ring while the desktop is running.)");
 ruth_reply(m);
}
void ruth_check_reminders(){
 const uint64_t t=perf::ticks();if(t-rs.last_check<500000000ull)return;rs.last_check=t;
 bool any=false;for(const auto& r:rs.rem)if(r.on)any=true;if(!any)return;
 const int64_t now=utc_now();if(!now)return;
 for(auto& r:rs.rem){
  if(!r.on||now<r.due)continue;
  r.on=false;ruth_save();
  char m[300];copystr(m,r.missed?(r.text[0]?"Missed while MOKI 64 was off: ":"A timer ran out while MOKI 64 was off."):r.text[0]?"Reminder: ":"Time's up!",sizeof m);if(r.text[0]){char t[160];copystr(t,r.text,sizeof t);t[0]=ruth::up(t[0]);append(m,sizeof m,t);append(m,sizeof m,".");}
  ruth_reply(m);
  static char body[320];copystr(body,m,sizeof body);
  show_dialog("Ruth",body);focus_window(dialog_window);
 }
}
void ruth_list_reminders(){
 const int64_t now=utc_now();unsigned n=0;
 for(const auto& r:rs.rem){
  if(!r.on)continue;++n;
  char m[300];copystr(m,r.text[0]?r.text:"Timer",sizeof m);m[0]=ruth::up(m[0]);append(m,sizeof m," - ");
  const int64_t left=r.due-now;
  if(left<3600){char k[12];decimal(uint64_t(left>0?(left+59)/60:0),k);append(m,sizeof m,"in ");append(m,sizeof m,k);append(m,sizeof m," min");}
  else {const int64_t local=clk::to_local(clock_zone(),r.due);char t[24];ruth_clock_text(int(local%86400/60),t,sizeof t);append(m,sizeof m,"at ");append(m,sizeof m,t);}
  ruth_reply(m);
 }
 if(!n)ruth_reply("You have no reminders.");
}
const char* const ruth_notes="C:\\DOCS\\NOTES.TXT";
void ruth_note(const char* text){
 if(!filesystem.mounted){ruth_reply("Drive C: isn't ready, so I can't keep notes.");return;}
 clk::Civil c;char line[400];line[0]=0;
 if(local_now(c)){copystr(line,clk::short_date(c).s,sizeof line);append(line,sizeof line," ");char y[8];decimal(uint64_t(c.year),y);append(line,sizeof line,y);append(line,sizeof line,", ");append(line,sizeof line,clk::time_text(c,settings.h24).s);append(line,sizeof line,"  ");}
 char t[256];copystr(t,text,sizeof t);t[0]=ruth::up(t[0]);append(line,sizeof line,t);append(line,sizeof line,"\n");
 const char* path=filesystem.resolve("C:\\DOCS")>=0?ruth_notes:"C:\\NOTES.TXT";
 if(!filesystem.store_text(path,line,jfs::length(line),true)){char m[300];copystr(m,"I couldn't write the note: ",sizeof m);append(m,sizeof m,filesystem.error);ruth_reply(m);return;}
 ruth_reply("Noted.");
}
void ruth_show_notes(){
 const char* path=filesystem.resolve(ruth_notes)>=0?ruth_notes:"C:\\NOTES.TXT";
 if(filesystem.resolve(path)<0){ruth_reply("You have no notes yet. Say \"make a note\" and what to write.");return;}
 tuey_open_file(path);ruth_reply("Here are your notes.");
}

// ---- drives ----------------------------------------------------------------------------------
void ruth_free_space(){
 char m[300];m[0]=0;char n[24];
 if(filesystem.mounted){const uint64_t free=filesystem.accounting().available*jfs::block_size;decimal(free/1048576,n);append(m,sizeof m,"C: has ");append(m,sizeof m,n);append(m,sizeof m," MB free. ");}
 if(exchange.mounted){uint64_t free=0;if(exchange.free_bytes(free)){decimal(free/1048576,n);append(m,sizeof m,"B: has ");append(m,sizeof m,n);append(m,sizeof m," MB free.");}}
 ruth_reply(m[0]?m:"No drives are ready.");
}
bool ruth_b_ready(){
 if(!exchange.mounted){ruth_reply("Drive B: isn't attached. Start MOKI 64 with run.sh to attach it.");return false;}
 if(!exchange.writable){ruth_reply("Drive B: is read-only this time, so I can't copy to it.");return false;}
 return true;
}
void ruth_backup(ruth::DocType t){
 if(!ruth_b_ready())return;
 clk::Civil c;char folder[64]="B:\\Backup";
 if(local_now(c)){append(folder,sizeof folder," ");char n[8];decimal(uint64_t(c.year),n);append(folder,sizeof folder,n);append(folder,sizeof folder,"-");if(c.month<10)append(folder,sizeof folder,"0");decimal(c.month,n);append(folder,sizeof folder,n);append(folder,sizeof folder,"-");if(c.day<10)append(folder,sizeof folder,"0");decimal(c.day,n);append(folder,sizeof folder,n);}
 if(b_kind(folder)!=2&&!exchange.make_dir(folder)){char m[300];copystr(m,"I couldn't make the backup folder: ",sizeof m);append(m,sizeof m,exchange.error);ruth_reply(m);return;}
 unsigned done=0,failed=0;const char* why="";
 auto& fs=filesystem;
 for(unsigned i=1;i<jfs::capacity;++i){
  const auto& e=fs.entries()[i];if(e.kind!=1||!ruth_type_ok(e.name,t))continue;
  char src[512];if(!fs.path(i,src,sizeof src))continue;
  if(ruth_system_path(src))continue;
  // C:\DOCS\TUEY\Letter.TUI -> B:\Backup 2026-11-22\DOCS TUEY Letter.TUI keeps names apart
  char flat[300];flat[0]=0;for(const char* p=src+3;*p;++p){char ch=*p=='\\'?' ':*p;char one[2]={ch,0};append(flat,sizeof flat,one);}
  char dst[600];copystr(dst,folder,sizeof dst);append(dst,sizeof dst,"\\");append(dst,sizeof dst,flat);
  if(export_file(src,dst))++done;else {++failed;why=exchange.error;}
 }
 char m[400],n[12];decimal(done,n);copystr(m,"Copied ",sizeof m);append(m,sizeof m,n);append(m,sizeof m,done==1?" file to ":" files to ");append(m,sizeof m,folder);append(m,sizeof m,".");
 if(failed){decimal(failed,n);append(m,sizeof m," ");append(m,sizeof m,n);append(m,sizeof m," could not be copied: ");append(m,sizeof m,why);}
 ruth_reply(m);
}
void ruth_copy_to_b(const char* name){
 if(!ruth_b_ready())return;
 RuthQuery q{};q.type=ruth::DT_ALL;copystr(q.name,name,sizeof q.name);q.drive='C';
 rs.result_n=0;ruth_scan_c(q);
 if(!rs.result_n){char m[300];copystr(m,"I couldn't find \"",sizeof m);append(m,sizeof m,name);append(m,sizeof m,"\" on C:.");ruth_reply(m);return;}
 unsigned pick=0;for(unsigned i=0;i<rs.result_n;++i)if(jfs::same(rs.results[i].name,name)){pick=i;break;}
 if(rs.result_n>1&&!jfs::same(rs.results[pick].name,name)){ruth_show_results("More than one file matches. Say the full name, for example \"copy budget.bks to drive B\":",nullptr);return;}
 char dst[600];copystr(dst,"B:\\",sizeof dst);append(dst,sizeof dst,rs.results[pick].name);
 if(!export_file(rs.results[pick].path,dst)){char m[300];copystr(m,"The copy failed: ",sizeof m);append(m,sizeof m,exchange.error);ruth_reply(m);return;}
 char m[300];copystr(m,"Copied ",sizeof m);append(m,sizeof m,rs.results[pick].name);append(m,sizeof m," to B:.");ruth_reply(m);
}

// ---- the web ---------------------------------------------------------------------------------
void ruth_web(const char* url){web_launch();web_go(url,true);}
void ruth_web_search(const char* words){
 char url[600];copystr(url,"http://frogfind.com/?q=",sizeof url);
 for(const char* p=words;*p;++p){char c=*p;if(c==' ')c='+';
  if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='+'||c=='-'||c=='.'){char one[2]={c,0};append(url,sizeof url,one);}
  else {const char* h="0123456789ABCDEF";char e[4]={'%',h[uint8_t(c)>>4],h[c&15],0};append(url,sizeof url,e);}}
 ruth_web(url);
 char m[300];copystr(m,"Searching the web for ",sizeof m);append(m,sizeof m,words);append(m,sizeof m,".");ruth_reply(m);
}
void ruth_web_go(const char* where){
 char url[300];
 if(ruth::has(where,"://"))copystr(url,where,sizeof url);
 else {copystr(url,::net_https_port()?"https://":"http://",sizeof url);append(url,sizeof url,where);}
 ruth_web(url);
 char m[340];copystr(m,"Opening ",sizeof m);append(m,sizeof m,where);append(m,sizeof m,".");ruth_reply(m);
}

// ---- help ------------------------------------------------------------------------------------
void ruth_help(){
 ruth_reply("Here are some things you can say:","You can ask me to take a letter, find documents by date, open programs and files, do sums, set reminders, make notes, search the web, and back up your documents to drive B. The full list is on the screen.");
 static const char* tips[]={
  "\"Open your lexicon\" - add your own questions and answers, words to define, jokes, and \"do:\" lines that make me do things for you",
  "\"Explain MOKI 64\"  /  \"tell me everything about the operating system\"  /  \"who made MOKI 64\"  /  \"explain Wordsmith\" (or Bookkeeper, Navigator, the Console, the Browser)",
  "\"Ask ChatGPT what the capital of France is\" - then \"remember that\" if you want me to keep the answer",
  "In Wordsmith: \"undo\"  /  \"redo\"  /  \"find Smith in the document\"  /  \"find next\"  /  \"replace cat with dog\"  /  \"replace all cat with dog\"",
  "In Wordsmith: \"erase the line\"  /  \"delete the last word\"  /  \"delete the last three words\"  /  \"delete the last sentence\"  /  \"make it bold\"  /  \"select all\"",
  "\"Take a letter to John Smith\" - then talk; \"new paragraph\", \"scratch that\", \"that's all\"",
  "\"Save it as Smith letter\"  /  \"save it on drive B\"  /  \"print it\"  /  \"read it back\"  /  \"sign it Joe\"",
  "\"Show the documents I created on November 3rd\"  /  \"what did I work on last week?\"",
  "\"Find letters that mention the water bill\"  /  \"open number 2\"  /  \"open my last letter\"",
  "\"Open the calculator\"  /  \"close Wordsmith\"  /  \"open drive B\"  /  \"open budget\"",
  "\"Open guitars.bks\" (or \"guitars dot bks\")  /  \"add the guitars folder to my search path\"  /  \"what's my search path?\"",
  "\"What's 15 percent of 80?\"  /  \"what time is it?\"  /  \"what's the date?\"",
  "\"Remind me in 10 minutes to call Bob\"  /  \"set a timer for 5 minutes\"  /  \"what are my reminders?\"",
  "\"Make a note that the furnace filter was changed\"  /  \"show my notes\"",
  "\"Search the web for apple pie recipes\"  /  \"go to wikipedia.org\"",
  "\"Back up my documents to drive B\"  /  \"copy budget.bks to drive B\"  /  \"how much space is left?\"",
  "\"Convert 5 miles to kilometers\"  /  \"how many ounces in a pound?\"  /  \"72 fahrenheit in celsius\"",
  "\"How many days until Christmas?\"  /  \"what day is Thanksgiving?\"  /  \"what's the date in 3 weeks?\"",
  "\"What's a 20 percent tip on 45 dollars?\"  /  \"split 120 dollars 4 ways\"  /  \"how long until 5 pm?\"",
  "\"How many words are in my letter?\"  /  \"insert today's date\"  /  \"insert my address\"",
  "\"Tell me a joke\"  /  \"flip a coin\"  /  \"roll the dice\"  /  \"pick a number between 1 and 100\"",
  "\"Define serendipity\"  /  \"what's my name?\"  /  \"what version is this?\"  /  \"open your settings\"",
 };
 for(const char* t:tips){ruth_add(1,t);if(rs.console){say("  ");say(t);say("\n");}}
}

// ---- remembering ------------------------------------------------------------------------------
void ruth_send_tuning(){
 if(!ruth_voice_connected())return;
 char t[32];t[0]=0;append(t,sizeof t,"PAUSE ");char n[12];decimal(rcfg.pause,n);append(t,sizeof t,n);ruth_send("SET",t);
 ruth_send("SET",rcfg.wake?"WAKE ON":"WAKE OFF");
 copystr(t,"RATE ",sizeof t);decimal(rcfg.rate/100,n);append(t,sizeof t,n);append(t,sizeof t,".");if(rcfg.rate%100<10)append(t,sizeof t,"0");decimal(rcfg.rate%100,n);append(t,sizeof t,n);ruth_send("SET",t);
}
// Writes C:\SYSTEM\RUTH.TXT (KEY=VALUE lines, like SETTINGS.TXT). Quietly does nothing before
// the file has been read, so a half-started desktop never overwrites it.
// 0.27.0: like the Control Panel's settings, RUTH.TXT is written once changes settle (half a
// second after the last one, when the Control Panel closes, or when the desktop exits), so a
// click on her settings page never waits for the disk.
bool ruth_save_pending=false;uint64_t ruth_save_at=0;
void ruth_save_now();
void ruth_save(){if(!ruth_loaded)return;ruth_save_pending=true;ruth_save_at=click_time();}
void ruth_flush(){if(ruth_save_pending){ruth_save_pending=false;ruth_save_now();}}
void ruth_save_now(){
 if(!ruth_loaded||!filesystem.mounted)return;
 static char t[4096];t[0]=0;
 auto line=[&](const char* k,const char* v){append(t,sizeof t,k);append(t,sizeof t,"=");append(t,sizeof t,v);append(t,sizeof t,"\n");};
 char n[24];
 append(t,sizeof t,"# Ruth's settings and reminders, written by MOKI 64\n");
 decimal(rcfg.pause,n);line("PAUSE",n);decimal(rcfg.rate,n);line("RATE",n);line("WAKE",rcfg.wake?"1":"0");
 line("NAME",rs.signer);line("ADDRESS1",rcfg.addr1);line("ADDRESS2",rcfg.addr2);
 for(const auto& r:rs.rem)if(r.on){char v[200];decimal(uint64_t(r.due),v);append(v,sizeof v," ");append(v,sizeof v,r.text);line("REMIND",v);}
 if(filesystem.resolve("C:\\SYSTEM")<0)filesystem.create("C:\\SYSTEM",true);
 if(!filesystem.store_text(ruth_file,t,jfs::length(t)))log("RUTH: settings not saved\n");
}
void ruth_load(){
 ruth_loaded=true;
 rs.voice_on=true;   // every start: her voice is on (the Voice button turns it off until the next start)
 if(!filesystem.mounted)return;
 const int id=filesystem.resolve(ruth_file);
 if(id<0||filesystem.entries()[id].kind!=1||filesystem.entries()[id].size>=4096)return;
 static char t[4097];const uint64_t size=filesystem.entries()[id].size;
 if(size&&!filesystem.read_at(unsigned(id),0,t,size_t(size)))return;
 t[size]=0;unsigned slot=0;const int64_t now=utc_now();
 for(char* p=t;*p;){
  char* e=p;while(*e&&*e!='\n')++e;const bool more=*e!=0;*e=0;if(e>p&&e[-1]=='\r')e[-1]=0;
  char* eq=p;while(*eq&&*eq!='=')++eq;
  if(*eq&&p[0]!='#'){
   *eq=0;const char* v=eq+1;uint64_t num=0;bool digits=*v!=0;for(const char* d=v;*d;++d){if(*d<'0'||*d>'9'){digits=false;break;}if(num<100000000000ull)num=num*10+uint64_t(*d-'0');}
   if(jfs::same(p,"VOICE")){}   // not used since 0.27.0: she always starts with her voice on
   else if(jfs::same(p,"PAUSE")&&digits&&num>=200&&num<=3000)rcfg.pause=uint16_t(num);
   else if(jfs::same(p,"RATE")&&digits&&num>=50&&num<=200)rcfg.rate=uint16_t(num);
   else if(jfs::same(p,"WAKE")&&digits)rcfg.wake=num!=0;
   else if(jfs::same(p,"NAME"))copystr(rs.signer,v,sizeof rs.signer);
   else if(jfs::same(p,"ADDRESS1"))copystr(rcfg.addr1,v,sizeof rcfg.addr1);
   else if(jfs::same(p,"ADDRESS2"))copystr(rcfg.addr2,v,sizeof rcfg.addr2);
   else if(jfs::same(p,"REMIND")&&slot<ruth_reminder_max){
    int64_t due=0;const char* q=v;while(*q>='0'&&*q<='9'){due=due*10+(*q-'0');++q;}while(*q==' ')++q;
    if(due>0){auto& r=rs.rem[slot++];r.on=true;r.due=due;copystr(r.text,q,sizeof r.text);r.missed=now&&due<now;}
   }
  }
  p=more?e+1:e;
 }
 log("RUTH: settings loaded\n");
}

// ---- the 0.27.0 lexicon -------------------------------------------------------------------------
// Works out an expression with the Calculator's engine: numbers, + - * / ( ), and ~ before a
// number to make it negative. Writes the result as the Calculator shows it.
bool ruth_eval(const char* e,char* out){
 if(!cs.fpu_ready){calc::fpu_init_kernel();cs.fpu_ready=true;calc_engine.clear_all();}
 ruth_calc.clear_all();
 while(*e){
  const char c=*e;
  if(c=='~'||(c>='0'&&c<='9')||c=='.'){
   const bool neg=c=='~';if(neg)++e;
   while((*e>='0'&&*e<='9')||*e=='.'){if(*e=='.')ruth_calc.point();else ruth_calc.digit(*e);++e;}
   if(neg)ruth_calc.function(calc::F_NEGATE,"negate");
   continue;
  }
  if(c=='+')ruth_calc.op(calc::OP_ADD);else if(c=='-')ruth_calc.op(calc::OP_SUB);else if(c=='*')ruth_calc.op(calc::OP_MUL);
  else if(c=='/')ruth_calc.op(calc::OP_DIV);else if(c=='(')ruth_calc.lparen();else if(c==')')ruth_calc.rparen();
  ++e;
 }
 ruth_calc.equals();ruth_calc.display(out);return !ruth_calc.error;
}
// Rounds the Calculator's "8.04672" to `places` decimals ("8.05"); `keep` keeps trailing zeros
// ("9.00" for money). Numbers like 1.5e+20 are left as they are.
void ruth_round(const char* in,int places,bool keep,char* out,unsigned cap){
 for(const char* p=in;*p;++p)if(*p=='e'||*p=='E'){copystr(out,in,cap);return;}
 bool neg=*in=='-';if(neg)++in;
 char ip[40];unsigned ni=0;while(*in>='0'&&*in<='9'&&ni+1<sizeof ip)ip[ni++]=*in++;ip[ni]=0;if(!ni){ip[0]='0';ip[1]=0;ni=1;}
 char fp[40];unsigned nf=0;if(*in=='.'){++in;while(*in>='0'&&*in<='9'&&nf+1<sizeof fp)fp[nf++]=*in++;}
 while(nf<unsigned(places)+1)fp[nf++]='0';
 // round at `places`
 bool carry=fp[places]>='5';
 for(int i=places-1;i>=0&&carry;--i){if(fp[i]=='9')fp[i]='0';else{++fp[i];carry=false;}}
 if(carry){for(int i=int(ni)-1;i>=0&&carry;--i){if(ip[i]=='9')ip[i]='0';else{++ip[i];carry=false;}}if(carry){for(int i=int(ni);i>0;--i)ip[i]=ip[i-1];ip[0]='1';ip[++ni]=0;}}
 int last=places;if(!keep)while(last>0&&fp[last-1]=='0')--last;
 unsigned n=0;auto add=[&](char c){if(n+1<cap)out[n++]=c;};
 bool allzero=true;for(unsigned i=0;i<ni;++i)if(ip[i]!='0')allzero=false;for(int i=0;i<last;++i)if(fp[i]!='0')allzero=false;
 if(neg&&!allzero)add('-');
 // thousands separators
 for(unsigned i=0;i<ni;++i){add(ip[i]);const unsigned left=ni-1-i;if(left&&left%3==0)add(',');}
 if(last){add('.');for(int i=0;i<last;++i)add(fp[i]);}
 out[n]=0;
}
void ruth_money(const char* expr,char* out,unsigned cap){char r[64];if(!ruth_eval(expr,r)){copystr(out,"?",cap);return;}char m[48];ruth_round(r,2,true,m,sizeof m);copystr(out,"$",cap);append(out,cap,m[0]=='-'?m+1:m);}
void ruth_long_date(int64_t day,char* out,unsigned cap){
 const ruth::Civil c=ruth::civil_from_days(day);char n[8];
 copystr(out,ruth::day_name(ruth::weekday(day)),cap);append(out,cap,", ");append(out,cap,ruth::month_name(c.m));append(out,cap," ");decimal(c.d,n);append(out,cap,n);append(out,cap,", ");decimal(uint64_t(c.y),n);append(out,cap,n);
}
void ruth_convert(const ruth::Intent& in){
 const ruth::Unit& f=ruth::units[in.unit_from];const ruth::Unit& t=ruth::units[in.unit_to];
 char v[34];copystr(v,in.value[0]=='-'?"~":"",sizeof v);append(v,sizeof v,in.value[0]=='-'?in.value+1:in.value);
 char e[160];
 if(f.kind==3){
  const char a=f.factor[0],b=t.factor[0];
  copystr(e,"",sizeof e);
  // to Celsius first, then to the target
  char cel[96];
  if(a=='C'){copystr(cel,v,sizeof cel);}
  else if(a=='F'){copystr(cel,"(",sizeof cel);append(cel,sizeof cel,v);append(cel,sizeof cel,"-32)*5/9");}
  else {copystr(cel,"(",sizeof cel);append(cel,sizeof cel,v);append(cel,sizeof cel,"-273.15)");}
  if(b=='C')copystr(e,cel,sizeof e);
  else if(b=='F'){copystr(e,"(",sizeof e);append(e,sizeof e,cel);append(e,sizeof e,")*9/5+32");}
  else {copystr(e,"(",sizeof e);append(e,sizeof e,cel);append(e,sizeof e,")+273.15");}
 }else{copystr(e,v,sizeof e);append(e,sizeof e,"*");append(e,sizeof e,f.factor);append(e,sizeof e,"/");append(e,sizeof e,t.factor);}
 char r[64];if(!ruth_eval(e,r)){ruth_reply("I couldn't work that out.");return;}
 char shown[48];ruth_round(r,f.kind==3?1:2,false,shown,sizeof shown);
 if(jfs::same(shown,"0")){ruth_round(r,6,false,shown,sizeof shown);}   // small amounts: more decimals
 char m[300];char vin[40];ruth_round(in.value,3,false,vin,sizeof vin);
 copystr(m,vin,sizeof m);append(m,sizeof m," ");append(m,sizeof m,jfs::same(in.value,"1")?f.one:f.many);
 append(m,sizeof m,f.kind==3?" is ":" is ");append(m,sizeof m,shown);append(m,sizeof m," ");append(m,sizeof m,jfs::same(shown,"1")?t.one:t.many);append(m,sizeof m,".");
 ruth_reply(m);
}
#ifndef MOKI_USERLAND
void ruth_word_count(){
 if(!windows[tuey_window].open||!tdoc.len){ruth_reply("There's no document in Wordsmith to count.");return;}
 unsigned words=0,paras=0;bool in=false,line_has=false;
 for(uint32_t i=0;i<tdoc.len;++i){const uint8_t c=tdoc.text[i];const bool sp=c==' '||c=='\n'||c=='\t'||c=='\r';
  if(!sp&&!in){++words;in=true;}else if(sp)in=false;
  if(c=='\n'){if(line_has)++paras;line_has=false;}else if(!sp)line_has=true;}
 if(line_has)++paras;
 char m[200],n[16];copystr(m,"It has ",sizeof m);decimal(words,n);append(m,sizeof m,n);append(m,sizeof m,words==1?" word, ":" words, ");
 decimal(tdoc.len,n);append(m,sizeof m,n);append(m,sizeof m," characters and ");decimal(paras,n);append(m,sizeof m,n);append(m,sizeof m,paras==1?" line of text.":" lines of text.");
 ruth_reply(m);
}
#else
void ruth_word_count(){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");}
#endif
#ifndef MOKI_USERLAND
void ruth_insert(const char* what){
 if(!windows[tuey_window].open)tuey_launch();
 char t[300];t[0]=0;
 if(jfs::same(what,"date"))ruth_date_line(t,sizeof t);
 else if(jfs::same(what,"time")){clk::Civil c;if(local_now(c))copystr(t,clk::time_text(c,settings.h24).s,sizeof t);}
 else if(jfs::same(what,"name")){if(!rs.signer[0]){ruth_reply("I don't know your name yet. Say \"my name is\" and your name.");return;}copystr(t,rs.signer,sizeof t);}
 else if(jfs::same(what,"address")){if(!rcfg.addr1[0]){ruth_reply("I don't have your address yet. Put it in Control Panel, Ruth.");return;}copystr(t,rcfg.addr1,sizeof t);if(rcfg.addr2[0]){append(t,sizeof t,"\n");append(t,sizeof t,rcfg.addr2);}}
 if(!t[0])return;
 // a space before it unless it starts a line
 char out[320];out[0]=0;if(tdoc.len&&tdoc.text[tdoc.len-1]!='\n'&&tdoc.text[tdoc.len-1]!=' ')copystr(out," ",sizeof out);append(out,sizeof out,t);
 ruth_type(out);rs.cap=false;
 if(!rs.dictating)ruth_reply("Done.");
}
#else
void ruth_insert(const char*){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");}
#endif
uint64_t ruth_random(uint64_t n){
 if(!rs.seed)rs.seed=perf::ticks()|1;
 rs.seed^=rs.seed<<13;rs.seed^=rs.seed>>7;rs.seed^=rs.seed<<17;rs.seed^=perf::ticks()&0xff;
 return n?rs.seed%n:0;
}
// ---- the user's own lexicon (0.28.5): C:\SYSTEM\LEXICON.TXT ------------------------------------
// ruth_lex_file lives in accounts_core.inc
ruth::UserLex ulex;
// Read the file again (it is small, and this way a change made in Wordsmith is used straight away).
void ruth_lex_load(){
 ulex.clear();
 if(!filesystem.mounted)return;
 const int id=filesystem.resolve(ruth_lex_file);
 if(id<0||filesystem.entries()[id].kind!=1||filesystem.entries()[id].size>=32768)return;
 static char t[32769];const uint64_t size=filesystem.entries()[id].size;
 if(size&&!filesystem.read_at(unsigned(id),0,t,size_t(size)))return;
 t[size]=0;ulex.parse(t);
}
void ruth_lex_open(){
 if(filesystem.resolve("C:\\SYSTEM")<0)filesystem.create("C:\\SYSTEM",true);
 if(filesystem.resolve(ruth_lex_file)<0)filesystem.store_text(ruth_lex_file,ruth::lexicon_template,jfs::length(ruth::lexicon_template));
 ruth_lex_load();
 tuey_open_file(ruth_lex_file);
 char m[400],d[16];
 copystr(m,"Here's my lexicon in Wordsmith. Add a line like \"say: what you say | my answer\", then save it with Ctrl+S and I'll use it right away.",sizeof m);
 if(ulex.n){append(m,sizeof m," I know ");decimal(ulex.n,d);append(m,sizeof m,d);append(m,sizeof m,ulex.n==1?" entry of yours.":" entries of yours.");}
 if(ulex.bad){append(m,sizeof m," I couldn't read ");decimal(ulex.bad,d);append(m,sizeof m,d);append(m,sizeof m,ulex.bad==1?" line.":" lines.");}
 ruth_reply(m);
}
// ---- ChatGPT (0.28.9) -------------------------------------------------------------------------
// The question goes to scripts/ruth_helper.py (ASK <question>), which holds the key and talks to
// OpenAI; the answer comes back as ANSWER <text>. Nothing is kept unless you say "remember that".
void ruth_ask_ai(const char* question){
 if(!question[0]){ruth_reply("What should I ask ChatGPT?");return;}
 if(!ruth_voice_connected()){ruth_reply("ChatGPT needs the helper that runs beside MOKI 64. Start MOKI 64 with run.sh.");return;}
 if(!rs.ai_ready){
  ruth_send("AI?","");   // the key may have been added since
  ruth_reply(rs.ai_why[0]?rs.ai_why:"ChatGPT isn't set up yet. See CHATGPT-0.28.9.md.");return;
 }
 if(rs.ai_wait){ruth_reply("I'm still waiting for ChatGPT.");return;}
 copystr(rs.ai_q,question,sizeof rs.ai_q);rs.ai_have=false;rs.ai_wait=true;
 ruth_send("ASK",question);
 if(!rs.ai_told){rs.ai_told=true;ruth_reply("Asking ChatGPT. Only your question goes over the internet, nothing else.");}
 else ruth_reply("Asking ChatGPT.");
}
void ruth_ai_answer(const char* text){
 rs.ai_wait=false;copystr(rs.ai_a,text,sizeof rs.ai_a);rs.ai_have=true;
 if(!windows[ruth_window].open){windows[ruth_window].open=true;windows[ruth_window].hidden=false;fit(windows[ruth_window]);}
 ruth_reply(text);
 ruth_add(1,"That is ChatGPT's answer, not mine. Say \"remember that\" and I'll keep it. Otherwise I'll forget it.");
}
// "remember that": add the last ChatGPT answer to the lexicon as "say: question | answer".
void ruth_remember(){
 if(!rs.ai_have){ruth_reply("I don't have a ChatGPT answer waiting. Say \"ask ChatGPT\" and your question first.");return;}
 if(!filesystem.mounted){ruth_reply("I can't reach the disk right now.");return;}
 char q[256];ruth::UserLex::key_of(rs.ai_q,q,sizeof q);
 if(jfs::length(rs.ai_q)>=79){ruth_reply("That question is too long to keep as it is. Ask ChatGPT again with fewer words, then say \"remember that\".");return;}
 ruth_lex_load();
 if(ulex.find('s',rs.ai_q)){ruth_reply("I already know that one.");return;}
 if(ulex.n>=ruth::UserLex::max_entries){ruth_reply("My lexicon is full. Open it and take some lines out first.");return;}
 char line[1400];unsigned n=0;
 auto add=[&](const char* s,bool one_line){for(;*s&&n+4<sizeof line;++s){char c=*s;if(one_line){if(c=='\n'||c=='\r'||c=='\t')c=' ';if(c=='|')c='/';}line[n++]=c;}};   // the text is one line with no bar; the separator is added as it is
 add("say: ",false);add(rs.ai_q,true);add(" | ",false);
 char a[400];copystr(a,rs.ai_a,sizeof a);   // an entry holds 400 characters
 add(a,true);line[n++]='\n';line[n]=0;
 if(filesystem.resolve("C:\\SYSTEM")<0)filesystem.create("C:\\SYSTEM",true);
 static char all[32768+1400];unsigned total=0;
 const int id=filesystem.resolve(ruth_lex_file);
 if(id<0){const unsigned t=jfs::length(ruth::lexicon_template);for(unsigned i=0;i<t;++i)all[total++]=ruth::lexicon_template[i];}
 else{
  const uint64_t size=filesystem.entries()[id].size;
  if(size>=32768){ruth_reply("My lexicon file is too big to add to. Open it and take some lines out.");return;}
  if(size&&!filesystem.read_at(unsigned(id),0,all,size_t(size))){ruth_reply("I couldn't read my lexicon file.");return;}
  total=unsigned(size);if(total&&all[total-1]!='\n')all[total++]='\n';
 }
 for(unsigned i=0;i<n;++i)all[total++]=line[i];
 if(!filesystem.store_text(ruth_lex_file,all,total)){ruth_reply("I couldn't save that to my lexicon.");return;}
 rs.ai_have=false;ruth_lex_load();
 ruth_reply("Remembered. Next time you ask me that, I'll answer from my own lexicon without ChatGPT.");
}
const char* const ruth_jokes[]={
 "Why did the word processor break up with the typewriter? It needed more space.",
 "I told the printer a joke. It didn't laugh, but it made a copy for later.",
 "Why was the spreadsheet so calm? It had everything in its cells.",
 "Why don't keyboards ever sleep? They work two shifts.",
 "What did the mouse say to the keyboard? You're just my type.",
 "My calendar and I had an argument. Now its days are numbered.",
 "I'd tell you a joke about drive B, but you'd have to back it up first.",
 "Why did the computer go to the dentist? It had a bad case of Bluetooth.",
 "Why did the letter get a promotion? It always signed off on time.",
 "What's a computer's favorite snack? Microchips, one byte at a time.",
};
void ruth_lexicon(const ruth::Intent& in,int64_t today,int minute){
 char m[400],n[24],d[64];
 switch(in.kind){
  case ruth::K_CONVERT:ruth_convert(in);break;
  case ruth::K_DAYS_UNTIL:{
   const int64_t k=in.day-today;ruth_long_date(in.day,d,sizeof d);
   if(k==0){copystr(m,in.what,sizeof m);m[0]=ruth::up(m[0]);append(m,sizeof m," is today!");}
   else if(k==1&&jfs::same(in.what,"tomorrow")){copystr(m,"Tomorrow is ",sizeof m);append(m,sizeof m,d);append(m,sizeof m,".");}
   else if(k==1){copystr(m,in.what,sizeof m);m[0]=ruth::up(m[0]);append(m,sizeof m," is tomorrow, ");append(m,sizeof m,d);append(m,sizeof m,".");}
   else {decimal(uint64_t(k),n);copystr(m,n,sizeof m);append(m,sizeof m," days until ");append(m,sizeof m,in.what);append(m,sizeof m," (");append(m,sizeof m,d);append(m,sizeof m,").");}
   ruth_reply(m);break;}
  case ruth::K_DAY_OF:{
   ruth_long_date(in.day,d,sizeof d);copystr(m,in.what,sizeof m);m[0]=ruth::up(m[0]);
   append(m,sizeof m,in.day<today?" was on ":in.day==today?" is today, ":" is on ");append(m,sizeof m,d);append(m,sizeof m,".");ruth_reply(m);break;}
  case ruth::K_DATE_OFFSET:ruth_long_date(in.day,d,sizeof d);copystr(m,in.number<0?"That was ":"That will be ",sizeof m);append(m,sizeof m,d);append(m,sizeof m,".");ruth_reply(m);break;
  case ruth::K_TIME_UNTIL:{
   int64_t mins=(in.at_day-today)*1440+in.at_minute-minute;if(mins<0)mins+=1440;
   char t[24];ruth_clock_text(in.at_minute,t,sizeof t);m[0]=0;
   if(mins>=60){decimal(uint64_t(mins/60),n);append(m,sizeof m,n);append(m,sizeof m,mins/60==1?" hour":" hours");if(mins%60)append(m,sizeof m," and ");}
   if(mins%60||!mins){decimal(uint64_t(mins%60),n);append(m,sizeof m,n);append(m,sizeof m,mins%60==1?" minute":" minutes");}
   append(m,sizeof m," until ");append(m,sizeof m,t);append(m,sizeof m,".");ruth_reply(m);break;}
  case ruth::K_TIP:{
   char e[96],tip[32],total[32];copystr(e,in.value,sizeof e);append(e,sizeof e,"*");append(e,sizeof e,in.text);append(e,sizeof e,"/100");ruth_money(e,tip,sizeof tip);
   copystr(e,in.value,sizeof e);append(e,sizeof e,"+");append(e,sizeof e,in.value);append(e,sizeof e,"*");append(e,sizeof e,in.text);append(e,sizeof e,"/100");ruth_money(e,total,sizeof total);
   char bill[32];ruth_money(in.value,bill,sizeof bill);
   {const char* q=in.text;const bool an=q[0]=='8'||((q[0]=='1')&&(q[1]=='1'||q[1]=='8')&&(q[2]==0||q[2]=='.'));copystr(m,an?"An ":"A ",sizeof m);}append(m,sizeof m,in.text);append(m,sizeof m," percent tip on ");append(m,sizeof m,bill);append(m,sizeof m," is ");append(m,sizeof m,tip);append(m,sizeof m,", for a total of ");append(m,sizeof m,total);append(m,sizeof m,".");
   ruth_reply(m);break;}
  case ruth::K_SPLIT:{
   char e[64],each[32],bill[32];copystr(e,in.value,sizeof e);append(e,sizeof e,"/");decimal(uint64_t(in.hi),n);append(e,sizeof e,n);ruth_money(e,each,sizeof each);ruth_money(in.value,bill,sizeof bill);
   copystr(m,bill,sizeof m);append(m,sizeof m," split ");append(m,sizeof m,n);append(m,sizeof m," ways is ");append(m,sizeof m,each);append(m,sizeof m," each.");ruth_reply(m);break;}
  case ruth::K_WORD_COUNT:ruth_word_count();break;
  case ruth::K_INSERT:ruth_insert(in.text);break;
  case ruth::K_COIN:ruth_reply(ruth_random(2)?"Heads!":"Tails!");break;
  case ruth::K_DICE:{
   const unsigned k=unsigned(in.hi<1?1:in.hi>10?10:in.hi);unsigned total=0;copystr(m,k==1?"You rolled ":"You rolled ",sizeof m);
   for(unsigned i=0;i<k;++i){const unsigned r=unsigned(ruth_random(6))+1;total+=r;decimal(r,n);if(i)append(m,sizeof m,i+1==k?" and ":", ");append(m,sizeof m,n);}
   if(k>1){append(m,sizeof m,", for ");decimal(total,n);append(m,sizeof m,n);}append(m,sizeof m,".");ruth_reply(m);break;}
  case ruth::K_PICK_NUMBER:{
   const int64_t lo=in.lo,hi=in.hi>=in.lo?in.hi:in.lo;const int64_t r=lo+int64_t(ruth_random(uint64_t(hi-lo+1)));
   copystr(m,"I pick ",sizeof m);decimal(uint64_t(r),n);append(m,sizeof m,n);append(m,sizeof m,".");ruth_reply(m);break;}
  case ruth::K_JOKE:{
   const unsigned built=sizeof ruth_jokes/sizeof ruth_jokes[0],mine=ulex.count('j'),pick=rs.joke++%(built+mine);
   if(pick<built)ruth_reply(ruth_jokes[pick]);else ruth_reply(ulex.nth('j',pick-built)->text);
   break;}
  case ruth::K_VERSION:ruth_reply("This is MOKI 64 version " MOKI_VERSION ". No Windows. No Gates. No Problems.");break;
  case ruth::K_IP:{char line[160];line[0]=0;::net_summary(line,sizeof line);if(!line[0])ruth_reply("MOKI 64 isn't on a network right now.");else{copystr(m,"The network: ",sizeof m);append(m,sizeof m,line);append(m,sizeof m,".");ruth_reply(m);}break;}
  case ruth::K_WHAT_NAME:if(rs.signer[0]){copystr(m,"You're ",sizeof m);append(m,sizeof m,rs.signer);append(m,sizeof m,".");ruth_reply(m);}else ruth_reply("I don't know your name yet. Tell me: \"my name is\" and your name.");break;
  case ruth::K_WHAT_ADDRESS:if(rcfg.addr1[0]){copystr(m,"Your address is ",sizeof m);append(m,sizeof m,rcfg.addr1);if(rcfg.addr2[0]){append(m,sizeof m,", ");append(m,sizeof m,rcfg.addr2);}append(m,sizeof m,".");ruth_reply(m);}else ruth_reply("I don't have your address yet. You can put it in Control Panel, Ruth.");break;
  case ruth::K_DEFINE:{if(const auto* d=ulex.find('d',in.text)){ruth_reply(d->text);break;}
   if(rs.ai_ready&&ruth_voice_connected()){   // ChatGPT before the web, but only if you say yes
    copystr(rs.pending,"what does ",sizeof rs.pending);append(rs.pending,sizeof rs.pending,in.text);append(rs.pending,sizeof rs.pending," mean");rs.pending_ai=true;rs.asked=true;
    ruth_reply("I don't have that word. Shall I ask ChatGPT what it means? That sends the word over the internet. Say yes or no.");break;}
   char q[300];copystr(q,"define ",sizeof q);append(q,sizeof q,in.text);ruth_web_search(q);break;}
  case ruth::K_QUESTION:rs.asked=true;copystr(rs.pending,in.text,sizeof rs.pending);rs.pending_ai=rs.ai_ready&&ruth_voice_connected();
   if(rs.pending_ai){ruth_reply("I don't know that one. Shall I ask ChatGPT? That sends your question over the internet. Say yes or no.");break;}
   {  // 0.28.15: say why it is the web and not ChatGPT, so you can fix it
    const char* base="I don't know that one. Shall I look it up on the web? Say yes or no.";
    copystr(m,base,sizeof m);
    append(m,sizeof m,ruth_voice_connected()?(rs.ai_why[0]?" (Not ChatGPT, because: ":" (Not ChatGPT: it isn't ready."):" (Not ChatGPT, because the voice helper isn't running.)");
    if(ruth_voice_connected()&&rs.ai_why[0]){append(m,sizeof m,rs.ai_why);append(m,sizeof m,")");}
    ruth_reply(m,base);break;}
  case ruth::K_ASK_AI:ruth_ask_ai(in.text);break;
  case ruth::K_REMEMBER:ruth_remember();break;
  case ruth::K_YES:if(rs.pending[0]){char q[256];copystr(q,rs.pending,sizeof q);rs.pending[0]=0;if(rs.pending_ai){rs.pending_ai=false;ruth_ask_ai(q);break;}if(!running){ruth_reply("That needs the desktop. Type DESKTOP first.");break;}ruth_web_search(q);}else ruth_reply("OK.");break;
  case ruth::K_NO:rs.pending[0]=0;ruth_reply("OK.");break;
  case ruth::K_BYE:
   if(jfs::same(in.text,"good night")||jfs::same(in.text,"goodnight")||jfs::same(in.text,"night night")||jfs::same(in.text,"i'm going to bed"))ruth_reply("Good night. Sleep well.");
   else ruth_reply(minute>=18*60?"Goodbye! Have a good evening.":"Goodbye! Have a good day.");
   break;
  default:break;
 }
 (void)d;
}

// ---- the Voice button -------------------------------------------------------------------------
void ruth_set_voice(bool on){
 rs.voice_on=on;dirty=true;rs.listening=false;ruth_save();
 if(ruth_voice_connected()){if(!on)ruth_send("STOP","");ruth_send("VOICE",on?"ON":"OFF");}
 log(on?"RUTH: voice on\n":"RUTH: voice off\n");
 if(!on){ruth_add(1,"Voice off. I won't listen or speak until you turn it back on. Typing still works.");return;}
 if(ruth_voice_connected())ruth_reply("Voice on. Say \"Ruth\" and then what you need.");
 else ruth_add(1,"Voice on. I'll listen as soon as the voice helper is running (start MOKI 64 with run.sh).");
}

// ---- the dispatcher --------------------------------------------------------------------------
bool ruth_needs_desktop(ruth::Kind k){
 switch(k){
  case ruth::K_LETTER:case ruth::K_MEMO:case ruth::K_DICTATE:case ruth::K_NEW_DOC:case ruth::K_OPEN_RESULT:case ruth::K_OPEN_LAST:case ruth::K_OPEN_NAME:
  case ruth::K_LAUNCH:case ruth::K_CLOSE:case ruth::K_RUTH_SETTINGS:case ruth::K_INSERT:case ruth::K_DEFINE:case ruth::K_WORD_COUNT:case ruth::K_WEB_SEARCH:case ruth::K_WEB_GO:case ruth::K_SAVE:case ruth::K_PRINT:case ruth::K_READ_BACK:case ruth::K_SIGN:
  case ruth::K_SCAN_NETWORK:case ruth::K_SHOW_NOTES:case ruth::K_EDIT:case ruth::K_LEXICON:return true;
  default:return false;
 }
}
bool book_ruth_wanted(bool sheet_only);
bool book_ruth(const ruth::Intent& in,char* reply,unsigned cap);
// ---- Wordsmith commands (0.28.4): undo, find, replace, erase and so on ----------------------
#ifndef MOKI_USERLAND
void ruth_after_edit(){
 rs.last_valid=false;tu.follow=true;dirty=true;
 const uint8_t c=tdoc.len&&tdoc.cursor?tdoc.text[tdoc.cursor-1]:uint8_t('\n');
 rs.cap=!tdoc.cursor||c=='\n'||c=='.'||c=='?'||c=='!';
}
#else
[[maybe_unused]] void ruth_after_edit(){}
#endif
#ifndef MOKI_USERLAND
void ruth_say_count(const char* verb,unsigned n,const char* one,const char* many){
 char m[100],d[16];copystr(m,verb,sizeof m);append(m,sizeof m," ");decimal(n,d);append(m,sizeof m,d);append(m,sizeof m," ");append(m,sizeof m,n==1?one:many);append(m,sizeof m,".");
 ruth_reply(m);
}
#endif
#ifndef MOKI_USERLAND
void ruth_edit(const ruth::Intent& in){
 using namespace ruth;
 {
  const bool sheet_only=in.edit>=E_SORT_UP;
  if(in.app==APP_BOOKKEEPER&&windows[book_window].open?true:in.app==APP_WORDSMITH&&windows[tuey_window].open&&!sheet_only?false:book_ruth_wanted(sheet_only)){
   char reply[320];
   if(book_ruth(in,reply,sizeof reply)){ruth_reply(reply);return;}
  }
  else if(sheet_only){ruth_reply("That one is for Bookkeeper. Open a sheet first, or say \"open guitars.bks\".");return;}
 }
 if(!windows[tuey_window].open){ruth_reply("Wordsmith isn't open. Say \"take a letter\" or open a document first.");return;}
 tuey_launch();
 tu_sync();
 const unsigned count=in.number>0&&in.number<1000?unsigned(in.number):1;
 switch(in.edit){
  case E_UNDO:{unsigned n=0;while(n<count&&tdoc.undo_step())++n;ruth_after_edit();
   if(!n)ruth_reply("There's nothing to undo.");else if(n==1)ruth_reply("Undone.");else ruth_say_count("Undid",n,"change","changes");break;}
  case E_REDO:{unsigned n=0;while(n<count&&tdoc.redo_step())++n;ruth_after_edit();
   if(!n)ruth_reply("There's nothing to redo.");else if(n==1)ruth_reply("Done again.");else ruth_say_count("Redid",n,"change","changes");break;}
  case E_FIND:{
   tf.find.set(in.text);tf.open=true;tf.focus=0;
   bool wrapped=false;
   if(tdoc.find_and_select(reinterpret_cast<const uint8_t*>(tf.find.text),tf.find.len,true,tf.match_case,&wrapped)){
    tu.follow=true;dirty=true;
    char m[300];copystr(m,"Found \"",sizeof m);append(m,sizeof m,in.text);append(m,sizeof m,wrapped?"\", starting again from the top. Say \"find next\" for the next one.":"\". Say \"find next\" for the next one.");ruth_reply(m);
   }else{dirty=true;char m[300];copystr(m,"I couldn't find \"",sizeof m);append(m,sizeof m,in.text);append(m,sizeof m,"\" in the document.");ruth_reply(m);}
   break;}
  case E_FIND_NEXT:case E_FIND_PREV:{
   if(!tf.find.len){ruth_reply("Tell me what to look for first, for example: \"find Smith in the document\".");break;}
   bool wrapped=false;const bool fwd=in.edit==E_FIND_NEXT;
   if(tdoc.find_and_select(reinterpret_cast<const uint8_t*>(tf.find.text),tf.find.len,fwd,tf.match_case,&wrapped)){
    tu.follow=true;dirty=true;ruth_reply(wrapped?(fwd?"That's the first one again; I went back to the top.":"That's the last one; I went to the end."):"Here.");
   }else ruth_reply("I couldn't find any more.");
   break;}
  case E_REPLACE:case E_REPLACE_ALL:{
   tf.find.set(in.text);tf.repl.set(in.name);tf.open=true;tf.replace_row=true;tf.focus=0;
   const uint8_t* pat=reinterpret_cast<const uint8_t*>(tf.find.text);
   const uint8_t* rep=reinterpret_cast<const uint8_t*>(tf.repl.text);
   if(in.edit==E_REPLACE_ALL){
    const uint32_t n=tdoc.replace_all(pat,tf.find.len,rep,tf.repl.len,tf.match_case,tfile,tstyles);
    ruth_after_edit();
    if(n==tuey::none)ruth_reply("I didn't change anything: the result would be too big for the document.");
    else if(!n){char m[300];copystr(m,"I couldn't find \"",sizeof m);append(m,sizeof m,in.text);append(m,sizeof m,"\".");ruth_reply(m);}
    else ruth_say_count("Replaced",n,"match.","matches.");
    break;
   }
   // one: from where the caret is, then on to the next
   bool wrapped=false;
   if(!tdoc.find_and_select(pat,tf.find.len,true,tf.match_case,&wrapped)){ruth_after_edit();char m[300];copystr(m,"I couldn't find \"",sizeof m);append(m,sizeof m,in.text);append(m,sizeof m,"\".");ruth_reply(m);break;}
   if(!tdoc.replace_selected(pat,tf.find.len,rep,tf.repl.len,tf.match_case)){ruth_reply("The document is full, so I couldn't do that.");break;}
   tdoc.cursor=tdoc.anchor=tdoc.hi();
   ruth_after_edit();ruth_reply("Replaced one. Say \"replace all\" with the same words to do the rest, or \"undo\" to put it back.");
   break;}
  case E_ERASE_LINE:{unsigned n=0;while(n<count&&tdoc.erase_line())++n;ruth_after_edit();
   if(!n)ruth_reply("There's no line to erase.");else if(n==1)ruth_reply("Erased the line.");else ruth_say_count("Erased",n,"line","lines");break;}
  case E_DEL_WORDS_BACK:{const unsigned n=tdoc.erase_words_back(count);ruth_after_edit();
   if(!n)ruth_reply("There's no word to delete.");else ruth_say_count("Deleted",n,"word","words");break;}
  case E_DEL_WORDS_FWD:{const unsigned n=tdoc.erase_words_forward(count);ruth_after_edit();
   if(!n)ruth_reply("There's no word after the cursor.");else ruth_say_count("Deleted",n,"word","words");break;}
  case E_DEL_SENTENCE:{unsigned n=0;while(n<count&&tdoc.erase_sentence_back())++n;ruth_after_edit();
   if(!n)ruth_reply("There's no sentence to delete.");else ruth_say_count("Deleted",n,"sentence","sentences");break;}
  case E_DEL_PARAGRAPH:{unsigned n=0;while(n<count&&tdoc.erase_paragraph())++n;ruth_after_edit();
   if(!n)ruth_reply("There's no paragraph to delete.");else ruth_say_count("Deleted",n,"paragraph","paragraphs");break;}
  case E_SELECT_ALL:tu_command(TC_ALL);ruth_reply("Everything is selected.");break;
  case E_COPY:if(!tdoc.has_selection()){ruth_reply("Nothing is selected to copy. Say \"select all\" first.");break;}tu_command(TC_COPY);ruth_reply("Copied.");break;
  case E_CUT:if(!tdoc.has_selection()){ruth_reply("Nothing is selected to cut.");break;}tu_command(TC_CUT);ruth_after_edit();ruth_reply("Cut.");break;
  case E_PASTE:tu_command(TC_PASTE);ruth_after_edit();ruth_reply("Pasted.");break;
  case E_BOLD:tu_command(TC_BOLD);ruth_reply(tdoc.has_selection()?"Done.":"Bold is on for what you type next.");break;
  case E_ITALIC:tu_command(TC_ITALIC);ruth_reply(tdoc.has_selection()?"Done.":"Italic is on for what you type next.");break;
  case E_UNDERLINE:tu_command(TC_UNDER);ruth_reply(tdoc.has_selection()?"Done.":"Underline is on for what you type next.");break;
  case E_BIGGER:tu_command(TC_BIGGER);ruth_reply("Bigger.");break;
  case E_SMALLER:tu_command(TC_SMALLER);ruth_reply("Smaller.");break;
  case E_TOP:tu_command(TC_TOP);ruth_reply("At the top.");break;
  case E_END:tu_command(TC_END);ruth_reply("At the end.");break;
  default:break;
 }
}
#else
void ruth_edit(const ruth::Intent&){ruth_reply("I can't work inside Wordsmith or Bookkeeper yet. They are separate programs now, and I am not connected to them.");}
#endif
static unsigned words_in(const char* t){unsigned n=0;bool in=false;for(;*t;++t){if(*t==' ')in=false;else if(!in){in=true;++n;}}return n;}
void ruth_ask(const char* text,bool spoken){
 while(*text==' ')++text;
 if(!*text)return;
 rs.asked=false;
 if(!rs.ai_ready&&ruth_voice_connected())ruth_send("AI?","");   // 0.28.15: the key may have been added while MOKI 64 was running
 if(!rs.macro)ruth_add(0,text);
 (void)spoken;
 if(!rs.dictating&&!rs.macro)ruth_lex_load();
 // While taking dictation, most of what is said goes into the document.
 if(rs.dictating){
  switch(ruth::dictation_command(text)){
   case ruth::D_TEXT:ruth_dictate(text);return;
   case ruth::D_NEW_PARAGRAPH:ruth_type("\n\n");rs.cap=true;rs.last_valid=true;return;
   case ruth::D_NEW_LINE:ruth_type("\n");rs.cap=true;rs.last_valid=true;return;
   case ruth::D_SCRATCH:ruth_scratch();return;
   case ruth::D_STOP:ruth_mode(false);ruth_reply("Done. Say \"save it as\" and a name, \"print it\", or \"read it back\".");return;
   case ruth::D_COMMAND:break;
  }
 }
 // Joe's own "do:" lines (LEXICON.TXT): run each step as if he had said it. A step cannot start another do: line.
 if(!rs.dictating&&!rs.macro)if(const auto* act=ulex.find('a',text)){
  char steps[400];copystr(steps,act->text,sizeof steps);
  ruth_add(1,"Doing that for you.");
  rs.macro=true;unsigned done=0;
  for(char* p=steps;*p&&done<6;){
   char* e=p;while(*e&&*e!=';')++e;const bool more=*e!=0;*e=0;
   char* a=p;while(*a==' ')++a;char* z=a+jfs::length(a);while(z>a&&z[-1]==' ')*--z=0;
   p=more?e+1:e;
   if(*a){++done;ruth_ask(a,false);}
  }
  rs.macro=false;return;
 }
 // Joe's own answers (LEXICON.TXT) come before anything she knows herself
 if(!rs.dictating)if(const auto* mine=ulex.find('s',text)){ruth_reply(mine->text);return;}
 int64_t today;int minute;ruth_today(today,minute);
 const ruth::Intent in=ruth::understand(text,today,minute);
 if(in.kind!=ruth::K_LETTER&&in.kind!=ruth::K_MEMO&&in.kind!=ruth::K_NEW_DOC)rs.confirm_new=false;
 if(in.kind!=ruth::K_YES&&in.kind!=ruth::K_QUESTION){rs.pending[0]=0;rs.pending_ai=false;}
 if(!running&&ruth_needs_desktop(in.kind)){ruth_reply("That needs the desktop. Type DESKTOP, then press Ctrl+Space to talk to me.");return;}
 char m[300];
 switch(in.kind){
  case ruth::K_NONE:
   if(jfs::same(in.text,"when")){rs.asked=true;ruth_reply("When should I remind you? For example: \"remind me in 10 minutes to call Bob\".");}
   else if(rs.ai_ready&&ruth_voice_connected()&&!rs.dictating&&!rs.macro&&words_in(text)>=2){
    // 0.28.13: she didn't understand, so she offers ChatGPT. Nothing is sent until you say yes.
    copystr(rs.pending,text,sizeof rs.pending);rs.pending_ai=true;rs.asked=true;
    ruth_reply("I didn't understand that one. Shall I ask ChatGPT? That sends what you said over the internet. Say yes or no.");
   }
   else ruth_reply("Sorry, I didn't understand that.");
   break;
  case ruth::K_HELP:ruth_help();break;
  case ruth::K_ABOUT:{
   const unsigned n=ruth::about_count(in.sub);
   for(unsigned k=0;k<n;++k){const char* t=ruth::about_get(in.sub,k);if(t)ruth_reply(t);}
   if(n>3)ruth_add(1,"You can say \"stop\" at any time to make me stop talking.");
   break;}
  case ruth::K_GREETING:ruth_reply(minute<12*60?"Good morning! What can I do for you?":minute<18*60?"Good afternoon! What can I do for you?":"Good evening! What can I do for you?");break;
  case ruth::K_THANKS:ruth_reply("You're welcome.");break;
  case ruth::K_WHO:ruth_reply("I'm Ruth, the MOKI 64 assistant. I'm named for Ruth, the friend who designed the MOKI 64 logo.");break;
  case ruth::K_STOP:if(ruth_voice_connected())ruth_send("STOP","");if(rs.dictating){ruth_mode(false);ruth_reply("Dictation stopped.");}else ruth_add(1,"OK.");break;
  case ruth::K_REPEAT:if(rs.last_said[0]){ruth_add(1,rs.last_said);if(ruth_voice_connected()&&rs.voice_on)ruth_send("SAY",rs.last_said);}else ruth_reply("I haven't said anything yet.");break;
  case ruth::K_LETTER:ruth_letter(in.text,false);break;
  case ruth::K_MEMO:ruth_letter(in.text,true);break;
  case ruth::K_DICTATE:
   if(!windows[tuey_window].open||!tdoc.len){if(!ruth_new_document())break;}
   else tuey_launch();
   ruth_mode(true);ruth_reply("I'm listening. Everything you say goes into Wordsmith until you say \"that's all\".");break;
  case ruth::K_DICTATE_STOP:if(rs.dictating){ruth_mode(false);ruth_reply("Done. Say \"save it as\" and a name, or \"print it\".");}else ruth_reply("I wasn't taking dictation.");break;
  case ruth::K_NEW_DOC:if(ruth_new_document())ruth_reply("Here's a new document.");break;
  case ruth::K_SAVE:ruth_save(in);break;
  case ruth::K_PRINT:{
   // 0.28.12: print from Bookkeeper as well as Wordsmith. Say which ("print the spreadsheet"), or she picks the one in front.
   const bool bk_open=windows[book_window].open,tu_open=windows[tuey_window].open&&tdoc.len;
   bool sheet;
   if(in.app==ruth::APP_BOOKKEEPER)sheet=true;
   else if(in.app==ruth::APP_WORDSMITH)sheet=false;
   else sheet=bk_open&&(!tu_open||book_ruth_wanted(false));
   if(sheet){
    if(!bk_open){ruth_reply("Bookkeeper isn't open, so there's no spreadsheet to print.");break;}
    if(!print_room()){ruth_reply("The print queue is full. Wait for a job to finish.");break;}
#ifndef MOKI_USERLAND
    print_sheet();ruth_reply("Sending the spreadsheet page to the printer.");break;
#else
    ruth_reply("I can't print from Bookkeeper yet. Use its File menu.");break;
#endif
   }
   if(!tu_open){ruth_reply(bk_open?"There's nothing in Wordsmith to print. Say \"print the spreadsheet\" to print Bookkeeper's page.":"There's nothing to print. Open a document or a spreadsheet first.");break;}
   if(!print_room()){ruth_reply("The print queue is full. Wait for a job to finish.");break;}
#ifndef MOKI_USERLAND
   print_start();ruth_reply("Sending it to the printer.");break;}
#else
   ruth_reply("I can't print from Wordsmith yet. Use its File menu.");break;}
#endif
  case ruth::K_READ_BACK:ruth_read_back();break;
  case ruth::K_SIGN:ruth_sign(in.text);break;
  case ruth::K_FIND:ruth_find(in);break;
  case ruth::K_EDIT:ruth_edit(in);break;
  case ruth::K_LEXICON:ruth_lex_open();break;
  case ruth::K_OPEN_RESULT:ruth_open_result(in.number);break;
  case ruth::K_OPEN_LAST:ruth_open_last(in.type);break;
  case ruth::K_OPEN_NAME:ruth_open_name(in);break;
  case ruth::K_LAUNCH:ruth_start_app(in.app);break;
  case ruth::K_CLOSE:ruth_close_app(in.app);break;
  case ruth::K_TIME:{clk::Civil c;if(!local_now(c)){ruth_reply("I can't read the clock.");break;}copystr(m,"It's ",sizeof m);append(m,sizeof m,clk::time_text(c,settings.h24).s);append(m,sizeof m,".");ruth_reply(m);break;}
  case ruth::K_DATE:{clk::Civil c;if(!local_now(c)){ruth_reply("I can't read the clock.");break;}copystr(m,"Today is ",sizeof m);append(m,sizeof m,clk::long_date(c).s);append(m,sizeof m,".");ruth_reply(m);break;}
  case ruth::K_MATH:ruth_math(in);break;
  case ruth::K_WEB_SEARCH:ruth_web_search(in.text);break;
  case ruth::K_WEB_GO:ruth_web_go(in.text);break;
  case ruth::K_REMIND:ruth_remind(in);break;
  case ruth::K_LIST_REMINDERS:ruth_list_reminders();break;
  case ruth::K_CANCEL_REMINDERS:{unsigned n=0;for(auto& r:rs.rem)if(r.on){r.on=false;++n;}ruth_save();ruth_reply(n?"All reminders cancelled.":"You had no reminders.");break;}
  case ruth::K_NOTE:ruth_note(in.text);break;
  case ruth::K_SHOW_NOTES:ruth_show_notes();break;
  case ruth::K_BACKUP:ruth_backup(in.type);break;
  case ruth::K_COPY_TO_B:ruth_copy_to_b(in.name);break;
  case ruth::K_FREE_SPACE:ruth_free_space();break;
  case ruth::K_MY_NAME:ruth_title_case(in.text,rs.signer,sizeof rs.signer);ruth_save();copystr(m,"Nice to meet you, ",sizeof m);append(m,sizeof m,rs.signer);append(m,sizeof m,". I'll sign your letters with that name.");ruth_reply(m);break;
  case ruth::K_PATH_SHOW:ruth_path_show();break;
  case ruth::K_PATH_ADD:ruth_path_add(in.text);break;
  case ruth::K_PATH_REMOVE:ruth_path_remove(in.text);break;
  case ruth::K_PATH_RESET:search_path_defaults();{char sp[600],m[700];search_path_spoken(sp,sizeof sp);copystr(m,"Your search path is back to ",sizeof m);append(m,sizeof m,sp);append(m,sizeof m,".");ruth_reply(m);}break;
  case ruth::K_PATH_CLEAR:{const char* why=nullptr;search_path_set("",why);ruth_reply("Your search path is empty now, so I look everywhere on C: and B:.");}break;
  case ruth::K_PATH_SETTINGS:cp_launch(CP_PATH);ruth_reply("Here's your search path in the Control Panel. Add a folder, or pick one and move it up or down.");break;
  case ruth::K_RUTH_SETTINGS:cp_launch(CP_RUTH);ruth_reply("Here are my settings: my voice, how fast I speak, how long I wait, and your name and address.");break;
  case ruth::K_VOICE_ON:ruth_set_voice(true);break;
  case ruth::K_CONVERT:case ruth::K_DAYS_UNTIL:case ruth::K_DAY_OF:case ruth::K_DATE_OFFSET:case ruth::K_TIME_UNTIL:case ruth::K_TIP:case ruth::K_SPLIT:
  case ruth::K_WORD_COUNT:case ruth::K_INSERT:case ruth::K_COIN:case ruth::K_DICE:case ruth::K_PICK_NUMBER:case ruth::K_JOKE:case ruth::K_VERSION:case ruth::K_IP:
  case ruth::K_WHAT_NAME:case ruth::K_WHAT_ADDRESS:case ruth::K_DEFINE:case ruth::K_QUESTION:case ruth::K_ASK_AI:case ruth::K_REMEMBER:case ruth::K_YES:case ruth::K_NO:case ruth::K_BYE:ruth_lexicon(in,today,minute);break;
  case ruth::K_VOICE_OFF:ruth_set_voice(false);break;
  case ruth::K_SCAN_NETWORK:lan_launch();lan_start();ruth_reply("Scanning your home network. The printers and other devices will show up in My Network.");break;
 }
}
// The Console's RUTH command.
// The Console's PATH command (0.28.1).
void search_path_console(const char* text){
 while(*text==' '||*text=='=')++text;
 char arg[1100];copystr(arg,text,sizeof arg);unsigned n=unsigned(jfs::length(arg));while(n&&arg[n-1]==' ')arg[--n]=0;
 if(arg[0]=='/'&&(arg[1]=='D'||arg[1]=='d')&&!arg[2])search_path_defaults();
 else if(arg[0]){
  bool only_semis=true;for(unsigned i=0;arg[i];++i)if(arg[i]!=';'&&arg[i]!=' ')only_semis=false;
  const char* why=nullptr;
  if(!search_path_set(only_semis?"":arg,why)){say("PATH NOT CHANGED: ");say(why?why:"BAD FOLDER.");say("\n");return;}
 }
 const int count=search_path_count();
 if(!count){say("NO SEARCH PATH. RUTH AND THE OPEN BOXES SEARCH ALL OF C: AND B:.\n");return;}
 char t[2200];search_path_text(t,sizeof t);say("PATH=");say(t);say("\n");
 for(int i=0;i<count;++i)if(!search_path_folder_exists(search_path_dir(i))){say("NOT FOUND: ");say(search_path_dir(i));say("\n");}
}
void ruth_console(const char* text){
 while(*text==' ')++text;
 if(!*text){say("RUTH - MOKI 64'S ASSISTANT. EXAMPLES:\n  RUTH WHAT TIME IS IT\n  RUTH FIND DOCUMENTS CREATED ON NOVEMBER 3\n  RUTH WHAT IS 15 PERCENT OF 80\n  RUTH HELP\nIN THE DESKTOP, PRESS CTRL+SPACE TO TALK TO HER.\n");return;}
 rs.console=true;ruth_ask(text,false);rs.console=false;
}

// ---- the voice link (scripts/ruth_helper.py) ---------------------------------------------------
#ifndef RUTH_HOST_TEST   // tests/ruth_gui.cpp has no network
namespace rv {
tcp_pcb* pcb=nullptr;bool connected=false;uint32_t next_try=0;
char in[4096];unsigned in_len=0;
char out[16384];unsigned out_len=0;
void push(){
 if(!pcb||!connected||!out_len)return;
 uint32_t n=out_len;const uint32_t room=tcp_sndbuf(pcb);if(n>room)n=room;if(n>0xffff)n=0xffff;if(!n)return;
 if(tcp_write(pcb,out,uint16_t(n),TCP_WRITE_FLAG_COPY)!=ERR_OK)return;
 for(unsigned i=n;i<out_len;++i)out[i-n]=out[i];out_len-=n;
 tcp_output(pcb);
}
err_t on_sent(void*,tcp_pcb*,u16_t){push();return ERR_OK;}
err_t on_recv(void*,tcp_pcb* p,pbuf* b,err_t){
 if(!b){   // the helper closed the connection
  tcp_arg(p,nullptr);tcp_recv(p,nullptr);tcp_sent(p,nullptr);tcp_err(p,nullptr);
  const bool closed=tcp_close(p)==ERR_OK;if(!closed)tcp_abort(p);
  pcb=nullptr;connected=false;in_len=0;out_len=0;
  rs.listening=false;copystr(rs.status,"The voice helper stopped.",sizeof rs.status);dirty=true;
  return closed?ERR_OK:ERR_ABRT;
 }
 for(pbuf* q=b;q;q=q->next){const char* d=static_cast<const char*>(q->payload);for(uint16_t i=0;i<q->len;++i)if(in_len+1<sizeof in)in[in_len++]=d[i];}
 tcp_recved(p,b->tot_len);pbuf_free(b);return ERR_OK;
}
void on_err(void*,err_t){pcb=nullptr;connected=false;in_len=0;out_len=0;rs.listening=false;dirty=true;}
err_t on_connected(void*,tcp_pcb*,err_t e){
 if(e!=ERR_OK)return e;
 connected=true;copystr(rs.status,"Say \"Ruth\" and then what you need.",sizeof rs.status);dirty=true;
 log("RUTH: voice helper connected\n");
 ruth_send("HELLO","MOKI64 " MOKI_VERSION);ruth_send("VOICE",rs.voice_on?"ON":"OFF");ruth_send_tuning();ruth_send("AI?","");
 // The first time per start: say hello, so you hear that she is back (and in which voice).
 static bool greeted=false;
 if(!greeted&&rs.voice_on){greeted=true;
  char g[160];copystr(g,"Hello",sizeof g);if(rs.signer[0]){append(g,sizeof g,", ");char first[64];copystr(first,rs.signer,sizeof first);for(char* q=first;*q;++q)if(*q==' '){*q=0;break;}append(g,sizeof g,first);}
  append(g,sizeof g,rcfg.wake?". Ruth is ready. Say Ruth, and then what you need.":". Ruth is ready and listening.");
  ruth_send("SAY",g);
 }if(rs.dictating)ruth_send("MODE","DICTATION");
 return ERR_OK;
}
void start(){
 const uint16_t port=::net_ruth_port();if(!port||pcb||!net::has_address())return;
 pcb=tcp_new_ip_type(IPADDR_TYPE_V4);if(!pcb)return;
 tcp_arg(pcb,nullptr);tcp_recv(pcb,on_recv);tcp_sent(pcb,on_sent);tcp_err(pcb,on_err);
 const ip_addr_t to=net::computer();
 if(tcp_connect(pcb,&to,port,on_connected)!=ERR_OK){tcp_abort(pcb);pcb=nullptr;}
}
}
bool ruth_voice_connected(){return rv::connected;}
void ruth_send(const char* verb,const char* text){
 if(!rv::connected)return;
 auto add=[&](const char* s){while(*s&&rv::out_len+2<sizeof rv::out){char c=*s++;rv::out[rv::out_len++]=c=='\n'||c=='\r'?' ':c;}};
 add(verb);if(text&&text[0]){add(" ");add(text);}
 if(rv::out_len<sizeof rv::out)rv::out[rv::out_len++]='\n';
 rv::push();
}
void ruth_tick(){
 ruth_check_reminders();
 if(ruth_save_pending&&folder_elapsed(click_time(),ruth_save_at)>=folder_interval(500))ruth_flush();
 if(!::net_ruth_port())return;
 if(!rv::pcb){const uint32_t now=sys_now();if(int32_t(now-rv::next_try)>=0){rv::next_try=now+4000;rv::start();}return;}
 rv::push();
 // whole lines from the helper
 for(;;){
  unsigned nl=0;while(nl<rv::in_len&&rv::in[nl]!='\n')++nl;
  if(nl>=rv::in_len){if(rv::in_len+1>=sizeof rv::in)rv::in_len=0;break;}
  char line[1024];unsigned k=0;for(unsigned i=0;i<nl&&k+1<sizeof line;++i)if(rv::in[i]!='\r')line[k++]=rv::in[i];line[k]=0;
  for(unsigned i=nl+1;i<rv::in_len;++i)rv::in[i-nl-1]=rv::in[i];rv::in_len-=nl+1;
  if(!jfs::length(line))continue;
  auto starts=[&](const char* w){unsigned i=0;while(w[i]&&line[i]==w[i])++i;return !w[i]&&(line[i]==' '||!line[i]);};
  const char* arg=line;while(*arg&&*arg!=' ')++arg;while(*arg==' ')++arg;
  if(starts("HEARD")){
   rs.listening=false;
   if(!rs.voice_on)continue;
   if(!windows[ruth_window].open){windows[ruth_window].open=true;windows[ruth_window].hidden=false;fit(windows[ruth_window]);}
   ruth_ask(arg,true);
   if(rs.voice_on&&!rs.dictating)if(rs.asked)ruth_send("EXPECT","10");   // only when she asked you something: a short reply needs no "Ruth" (0.28.14: not after every answer, or the TV keeps her talking)
  }
  else if(starts("WAKE")){if(!rs.voice_on)continue;rs.listening=true;copystr(rs.status,"Listening...",sizeof rs.status);dirty=true;}
  else if(starts("IDLE")){rs.listening=false;copystr(rs.status,"Say \"Ruth\" and then what you need.",sizeof rs.status);dirty=true;}
  else if(starts("STATUS")){copystr(rs.status,arg,sizeof rs.status);dirty=true;}
  else if(starts("AI")){if(arg[0]=='R'){rs.ai_ready=true;rs.ai_why[0]=0;}else{rs.ai_ready=false;const char* w=arg;while(*w&&*w!=' ')++w;while(*w==' ')++w;copystr(rs.ai_why,w,sizeof rs.ai_why);}}
  else if(starts("ANSWER")){ruth_ai_answer(arg);}
  else if(starts("AIFAIL")){rs.ai_wait=false;ruth_reply(arg);}
  else if(starts("NOTE")){ruth_add(1,arg);}   // something about her voice or hearing, from the helper
  else if(starts("IGNORED")){   // heard, but it did not start with "Ruth"
   char t[160];copystr(t,"I heard \"",sizeof t);char h[60];copystr(h,arg,sizeof h);append(t,sizeof t,h);
   append(t,sizeof t,"\". Start with \"Ruth\", like \"Ruth, help\".");copystr(rs.status,t,sizeof rs.status);rs.listening=false;dirty=true;
  }
 }
}

#else
namespace rv {bool connected=false;unsigned ai_asks=0,ask_count=0;char ask_arg[400];}   // the test pretends to be the helper
bool ruth_voice_connected(){return rv::connected;}
void ruth_send(const char* v,const char* t){if(!rv::connected)return;if(jfs::same(v,"AI?"))++rv::ai_asks;if(jfs::same(v,"ASK")){++rv::ask_count;copystr(rv::ask_arg,t?t:"",sizeof rv::ask_arg);}}
void ruth_tick(){ruth_check_reminders();if(ruth_save_pending&&folder_elapsed(click_time(),ruth_save_at)>=folder_interval(500))ruth_flush();}
#endif

// ---- the window ------------------------------------------------------------------------------
constexpr int ruth_input_h=36,ruth_head_h=36;
struct RuthView{int x,y,w,h;int list_y,list_h;int input_y;};
RuthView ruth_view(const Window& w){RuthView v;v.x=w.x+1;v.y=w.y+31;v.w=w.w-2;v.h=w.h-32;v.list_y=v.y+ruth_head_h;v.input_y=v.y+v.h-ruth_input_h-12;v.list_h=v.input_y-8-v.list_y;return v;}
TuRect ruth_field_rect(const RuthView& v){return {v.x+12,v.input_y,v.w-24-88,ruth_input_h};}
TuRect ruth_send_rect(const RuthView& v){return {v.x+v.w-12-80,v.input_y,80,ruth_input_h};}
TuRect ruth_voice_rect(const RuthView& v){return {v.x+v.w-10-132,v.y+5,132,26};}
uint32_t ruth_shade(uint32_t c,int d){
 int r=int(c>>16&255)+d,g=int(c>>8&255)+d,b=int(c&255)+d;
 r=r<0?0:r>255?255:r;g=g<0?0:g>255?255:g;b=b<0?0:b>255?255:b;return uint32_t(r)<<16|uint32_t(g)<<8|uint32_t(b);
}
// A raised button that sinks in while it is held down: the light and dark edges swap, the face
// darkens, a shadow falls along the top and the label moves one pixel down and right.
void ruth_button(const TuRect& r,uint32_t face,bool sunk,bool hot){
 const uint32_t f=sunk?ruth_shade(face,-30):hot?ruth_shade(face,16):face;
 box(r.x,r.y,r.w,r.h,f);
 const uint32_t light=ruth_shade(face,70),dark=ruth_shade(face,-70);
 box(r.x,r.y,r.w,1,sunk?dark:light);box(r.x,r.y,1,r.h,sunk?dark:light);
 box(r.x,r.y+r.h-1,r.w,1,sunk?light:dark);box(r.x+r.w-1,r.y,1,r.h,sunk?light:dark);
 if(sunk){box(r.x+1,r.y+1,r.w-2,2,ruth_shade(face,-55));box(r.x+1,r.y+1,2,r.h-2,ruth_shade(face,-55));}
 else box(r.x+1,r.y+r.h-2,r.w-2,1,ruth_shade(face,-35));
}
bool ruth_sunk(int id,const Window& w);
// Splits text into rows that fit `width`: starts[] and lens[]; returns the count.
int ruth_wrap(tuey::Style st,const char* s,int width,uint16_t* starts,uint16_t* lens,int cap){
 int n=0;unsigned i=0;const unsigned L=unsigned(jfs::length(s));
 while(i<=L&&n<cap){
  unsigned best=i,j=i;char row[400];
  // grow word by word
  for(;;){
   unsigned k=j;while(k<L&&s[k]!=' '&&s[k]!='\n')++k;
   unsigned m=0;for(unsigned q=i;q<k&&m+1<sizeof row;++q)row[m++]=s[q];row[m]=0;
   if(tu_text_width(st,row)>width&&best>i)break;
   best=k;
   if(k>=L||s[k]=='\n')break;
   j=k+1;
  }
  if(best==i){unsigned k=i;while(k<L&&s[k]!='\n')++k;best=k;}   // one long word: tu_text cuts it
  starts[n]=uint16_t(i);lens[n]=uint16_t(best-i);++n;
  if(best>=L)break;
  i=best+1;
 }
 return n;
}
void paint_ruth_frame(const Window& w){tu_paint_frame(w,ruth_window,"Ruth",ruth_icon_16,rs.hover_control);}
void paint_ruth(const Window& w){
 const RuthView v=ruth_view(w);
 const TuRect saved=tu_clip;tu_clip={v.x,v.y,v.w,v.h};
 tu_clip_box(v.x,v.y,v.w,v.h,0xf3f6f8);
 const tuey::Style small=tuey::with_size(tuey::default_style,2),bold=tuey::with_size(tuey::default_style|tuey::st_bold,2);
 // the head: what Ruth is doing
 tu_clip_box(v.x,v.y,v.w,ruth_head_h,rs.dictating?0xfff1d6:rs.listening?0xdff3e8:0xe6edf2);
 tu_clip_box(v.x,v.y+ruth_head_h-1,v.w,1,0xcdd6dd);
 {
  const char* s=rs.dictating?"Taking dictation into Wordsmith. Say \"that's all\" to stop.":
   rv::connected?(rs.status[0]?rs.status:"Say \"Ruth\" and then what you need."):
   ::net_ruth_port()?"Connecting to the voice helper...":"Type below and press Enter. (Voice: start MOKI 64 with run.sh.)";
  if(!rs.voice_on&&!rs.dictating)s="Voice is off. Type below, or click VOICE OFF to turn it on.";
  tu_text(v.x+12,v.y+23,small,s,rs.dictating?0x7a4a00:0x34444f,v.w-24-150);
  // the Voice button: green VOICE ON, grey VOICE OFF; the light is bright while she listens
  const TuRect r=ruth_voice_rect(v);const bool sunk=ruth_sunk(1002,w);const int o=sunk?1:0;
  ruth_button(r,rs.voice_on?0x2f8f62:0x6b7882,sunk,rs.hover==1002);
  const int lx=r.x+12+o,ly=r.y+9+o;
  const uint32_t lamp=rs.voice_on?(rs.listening?0x9dffb0:0xd8f5e2):0x46515a;
  box(lx+1,ly,6,8,lamp);box(lx,ly+1,8,6,lamp);                       // a round light
  if(!rs.voice_on){box(lx+1,ly+1,6,6,0x5a666f);}
  const char* t=rs.voice_on?"VOICE ON":"VOICE OFF";
  tu_text(r.x+28+o,r.y+18+o,bold,t,rs.voice_on?0xffffff:0xe3e8ec,r.w-34);
 }
 // the conversation, newest at the bottom
 rs.hot_n=0;
 {
  const int lh=20,pad=6;int y=v.list_y+v.list_h;
  int skip=rs.scroll;
  tu_clip={v.x,v.list_y,v.w,v.list_h};
  for(int i=int(rs.count)-1;i>=0&&y>v.list_y;--i){
   const auto& l=rs.lines[i];
   const int indent=l.who==0?60:l.who==2?36:12;const int right=l.who==0?12:48;
   const int tw=v.w-indent-right-20;
   uint16_t st[24],ln[24];const int rows=ruth_wrap(l.who==0?bold:small,l.text,tw,st,ln,24);
   const int bh=rows*lh+pad*2-2;
   int top=y-bh-4;
   if(skip>0){--skip;continue;}
   // the bubble
   const uint32_t bg=l.who==0?0xd8ebf6:l.who==2?(rs.hover==l.result?0xfff4dc:0xffffff):0xffffff;
   tu_clip_box(v.x+indent,top,v.w-indent-right,bh,bg);
   if(l.who!=0)tu_clip_box(v.x+indent,top,3,bh,l.who==2?0xe89834:0x3d8fa0);
   for(int r=0;r<rows;++r){char row[400];unsigned k=0;for(unsigned q=0;q<ln[r]&&k+1<sizeof row;++q)row[k++]=l.text[st[r]+q];row[k]=0;
    tu_text(v.x+indent+10,top+pad+15+r*lh,l.who==0?bold:small,row,l.who==2?0x1b4f72:0x1b1f23,tw);}
   if(l.who==2&&rs.hot_n<48)rs.hots[rs.hot_n++]={top,top+bh,l.result};
   y=top;
  }
  if(!rs.count){
   tu_text(v.x+24,v.list_y+40,bold,"Hello, I'm Ruth.",0x1b1f23,v.w-48);
   tu_text(v.x+24,v.list_y+66,small,"Try \"take a letter\", \"show the documents I wrote yesterday\",",0x34444f,v.w-48);
   tu_text(v.x+24,v.list_y+88,small,"\"what's 15 percent of 80\" or \"help\".",0x34444f,v.w-48);
  }
  tu_clip={v.x,v.y,v.w,v.h};
 }
 // the input line
 {
  const TuRect f=ruth_field_rect(v);const bool on=focus==ruth_window;
  box(f.x,f.y,f.w,f.h,0xffffff);box(f.x,f.y+f.h-2,f.w,2,on?0x3d8fd1:0xc5cdd4);
  const tuey::Style st=tuey::with_size(tuey::default_style,3);
  if(rs.field.len){
   // keep the end in view
   const char* t=rs.field.text;int skipc=0;while(tu_text_width(st,t+skipc)>f.w-16&&skipc<int(rs.field.len))++skipc;
   if(on&&rs.fresh){const int tw=tu_text_width(st,t+skipc);box(f.x+6,f.y+7,tw<f.w-12?tw:f.w-12,22,0xc8dcf0);}
   tu_text(f.x+8,f.y+25,st,t+skipc,0x1b1f23,f.w-16);
   if(on&&!rs.fresh){char pre[260];uint32_t k=0;for(uint32_t q=uint32_t(skipc);q<rs.field.cursor&&k+1<sizeof pre;++q)pre[k++]=t[q];pre[k]=0;box(f.x+8+tu_text_width(st,pre),f.y+7,2,22,0x1b1f23);}
  }else{
   tu_text(f.x+8,f.y+25,st,rs.dictating?"Type words for the letter...":"Ask Ruth...",0x9aa5ad,f.w-16);
   if(on)box(f.x+8,f.y+7,2,22,0x1b1f23);
  }
  const TuRect s=ruth_send_rect(v);const bool sunk=ruth_sunk(1000,w);const int o=sunk?1:0;
  ruth_button(s,0x3d8fd1,sunk,rs.hover==1000);
  const int tw=tu_text_width(bold,"Ask");tu_text(s.x+(s.w-tw)/2+o,s.y+24+o,bold,"Ask",0xffffff);
 }
 tu_clip=saved;
}
int ruth_item_at(const Window& w){
 const RuthView v=ruth_view(w);
 const TuRect s=ruth_send_rect(v);if(hit(s.x,s.y,s.w,s.h))return 1000;
 const TuRect vr=ruth_voice_rect(v);if(hit(vr.x,vr.y,vr.w,vr.h))return 1002;
 const TuRect f=ruth_field_rect(v);if(hit(f.x,f.y,f.w,f.h))return 1001;
 if(pointer_y>=v.list_y&&pointer_y<v.list_y+v.list_h)for(unsigned i=0;i<rs.hot_n;++i)if(pointer_y>=rs.hots[i].y0&&pointer_y<rs.hots[i].y1&&pointer_x>=v.x&&pointer_x<v.x+v.w)return rs.hots[i].result;
 return -1;
}
void ruth_submit(){
 if(!rs.field.len)return;
 char t[256];copystr(t,rs.field.text,sizeof t);
 if(rs.hist_n==10){for(unsigned i=1;i<10;++i)copystr(rs.history[i-1],rs.history[i],256);--rs.hist_n;}
 copystr(rs.history[rs.hist_n++],t,256);rs.hist_at=-1;
 rs.field.set("");rs.fresh=false;
 ruth_ask(t,false);dirty=true;
}
void ruth_click(const Window& w){
 const int id=ruth_item_at(w);
 if(id==1000||id==1002){rs.pressed=id;dirty=true;return;}   // acts when the button is let go
 if(id==1001){rs.fresh=false;dirty=true;return;}
 if(id>=0&&id<int(rs.result_n)){ruth_open_path(rs.results[id].path);return;}
}
// While a button is held: it stays sunk only while the pointer is on it, and it acts when it is
// let go on it (like the title-bar buttons). Slide off before letting go to change your mind.
bool ruth_sunk(int id,const Window& w){return rs.pressed==id&&ruth_item_at(w)==id;}
bool ruth_mouse_active(){return rs.pressed>=0;}
void ruth_mouse(bool held){
 dirty=true;
 if(held)return;
 const int id=rs.pressed;rs.pressed=-1;
 if(ruth_item_at(windows[ruth_window])!=id)return;
 if(id==1000)ruth_submit();
 else if(id==1002)ruth_set_voice(!rs.voice_on);
}
bool ruth_hover(){
 const auto& w=windows[ruth_window];
 const int ctl=tu_control_under_pointer(ruth_window);
 const int now=w.open&&!w.hidden&&window_at_pointer()==ruth_window?ruth_item_at(w):-1;
 if(now==rs.hover&&ctl==rs.hover_control)return false;
 rs.hover=now;rs.hover_control=ctl;return true;
}
void ruth_wheel(int ticks){
 const auto& w=windows[ruth_window];if(!w.open||w.hidden||window_at_pointer()!=ruth_window)return;
 rs.scroll+=ticks>0?1:-1;if(rs.scroll<0)rs.scroll=0;if(rs.scroll>int(rs.count)-1)rs.scroll=rs.count?int(rs.count)-1:0;dirty=true;
}
void ruth_key(char c){
 dirty=true;
 if(key_ctrl){const char l=c>='A'&&c<='Z'?char(c+32):c;if(l=='m'){ruth_set_voice(!rs.voice_on);return;}if(l=='v'&&clip_has()){rs.fresh=false;for(uint32_t i=0;i<clip_text_len&&clip_text[i]!='\n';++i)rs.field.insert(clip_text[i]);}return;}
 if(rs.fresh&&(c==8||c==7||(uint8_t(c)>=32&&uint8_t(c)<127))){rs.field.set("");rs.fresh=false;}
 switch(c){
  case '\n':ruth_submit();return;
  case 27:if(rs.field.len)rs.field.set("");else{if(rs.dictating){ruth_mode(false);ruth_add(1,"Dictation stopped.");}else{windows[ruth_window].open=false;focus_visible_window();}}return;
  case 8:rs.field.backspace();return;case 7:rs.field.del();return;
  case 3:rs.field.left();return;case 4:rs.field.right();return;case 5:rs.field.home();return;case 6:rs.field.end();return;
  case 1:if(rs.hist_n){if(rs.hist_at<0)rs.hist_at=int(rs.hist_n)-1;else if(rs.hist_at>0)--rs.hist_at;rs.field.set(rs.history[rs.hist_at]);rs.fresh=false;}return;
  case 2:if(rs.hist_at>=0){if(rs.hist_at+1<int(rs.hist_n)){++rs.hist_at;rs.field.set(rs.history[rs.hist_at]);}else{rs.hist_at=-1;rs.field.set("");}}return;
  case 12:rs.scroll+=5;if(rs.scroll>int(rs.count)-1)rs.scroll=rs.count?int(rs.count)-1:0;return;
  case 13:rs.scroll-=5;if(rs.scroll<0)rs.scroll=0;return;
  default:if(uint8_t(c)>=32&&uint8_t(c)<127)rs.field.insert(c);return;
 }
}
void ruth_blur(){if(rs.hover>=0){rs.hover=-1;dirty=true;}}
void ruth_launch(){
 menu=false;auto& w=windows[ruth_window];
 if(!w.open){w.open=true;w.hidden=false;log("RUTH: opened\n");}
 fit(w);focus_window(ruth_window);rs.fresh=rs.field.len>0;dirty=true;
}
void ruth_request_close(){auto& w=windows[ruth_window];w.open=false;w.hidden=false;focus_visible_window();log("RUTH: closed\n");dirty=true;}

// ---- the Settings program's Ruth page: data for syscalls 84 and 85 (the page itself is in apps/user/settings_app.cpp) ----
// Voice on or off, how fast she speaks, how long she waits for the end of a sentence, and your
// name and return address for letters. Everything is kept in C:\SYSTEM\RUTH.TXT.
constexpr uint16_t ruth_rates[4]={90,100,115,130};constexpr const char* ruth_rate_names[4]={"Relaxed","Normal","Brisk","Quick"};
constexpr uint16_t ruth_pauses[4]={350,500,800,1200};constexpr const char* ruth_pause_names[4]={"Short","Normal","Long","Longer"};
char* cp_ruth_target(int i){return i==0?rs.signer:i==1?rcfg.addr1:rcfg.addr2;}
unsigned cp_ruth_cap(int i){return i==0?unsigned(sizeof rs.signer):unsigned(sizeof rcfg.addr1);}
// 0.66.39: the Settings program's Ruth page (calls 84 and 85, kernel/spp.inc). Text lines: V voice, W wait for "Ruth", R rate, P pause, N name, A address 1, B address 2.
void cpr_text(char* d,unsigned cap){
 d[0]=0;char n[12];
 append(d,cap,"V");append(d,cap,rs.voice_on?"1\n":"0\n");append(d,cap,"W");append(d,cap,rcfg.wake?"1\n":"0\n");
 append(d,cap,"R");decimal(rcfg.rate,n);append(d,cap,n);append(d,cap,"\nP");decimal(rcfg.pause,n);append(d,cap,n);append(d,cap,"\n");
 append(d,cap,"N");append(d,cap,rs.signer);append(d,cap,"\nA");append(d,cap,rcfg.addr1);append(d,cap,"\nB");append(d,cap,rcfg.addr2);append(d,cap,"\n");
}
void cpr_do(uint64_t op,uint64_t idx,const char* s){
 if(op==0){ruth_set_voice(!rs.voice_on);return;}
 if(op==1){rcfg.wake=!rcfg.wake;ruth_save();ruth_send_tuning();ruth_add(1,rcfg.wake?"I act when a sentence starts with \"Ruth\".":"I act on everything I hear now, without \"Ruth\" first. Turn my voice off when others are talking nearby.");dirty=true;return;}
 if(op==2&&idx<4){rcfg.rate=ruth_rates[idx];ruth_save();ruth_send_tuning();if(ruth_voice_connected()&&rs.voice_on)ruth_send("SAY","This is how fast I speak now.");dirty=true;return;}
 if(op==3&&idx<4){rcfg.pause=ruth_pauses[idx];ruth_save();ruth_send_tuning();dirty=true;return;}
 if(op==4&&idx<3){copystr(cp_ruth_target(int(idx)),s,cp_ruth_cap(int(idx)));ruth_save();dirty=true;return;}
}
