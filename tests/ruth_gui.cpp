#include "no_battery.hpp"
// Host GUI test for Ruth (0.27.0). Compiles the real kernel/ruth.inc (with tuey.inc for Wordsmith
// and calc.inc for sums) against a software framebuffer and a real JoeFS disk in memory, talks to
// her, and checks what she does. Screenshots (PPM) go to argv[1].
#include "../include/version.hpp"
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include <chrono>
#include "joefs64.hpp"
#include "fat32.hpp"
#include "perf.hpp"
#include "console_font.hpp"
#include "tuey.hpp"
#include "tuey_outline.hpp"
#include "tuey_font.hpp"
#include "calc.hpp"
#include "clock.hpp"
#include "ruth.hpp"
#define RUTH_HOST_TEST 1
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
asm(".section .rodata\n.global tuey_fonts_blob\ntuey_fonts_blob:\n.incbin \"assets/fonts/tuey-fonts.bin\"\n.global tuey_icon_48\ntuey_icon_48:\n.incbin \"assets/branding/tuey-icon-48.rgba\"\n.global tuey_icon_16\ntuey_icon_16:\n.incbin \"assets/branding/tuey-icon-16.rgba\"\n.global calc_icon_48\ncalc_icon_48:\n.incbin \"assets/branding/calc-icon-48.rgba\"\n.global calc_icon_16\ncalc_icon_16:\n.incbin \"assets/branding/calc-icon-16.rgba\"\n.global ruth_icon_48\nruth_icon_48:\n.incbin \"assets/branding/ruth-icon-48.rgba\"\n.global ruth_icon_16\nruth_icon_16:\n.incbin \"assets/branding/ruth-icon-16.rgba\"\n.global settings_icon_48\nsettings_icon_48:\n.incbin \"assets/branding/settings-icon-48.rgba\"\n.global settings_icon_16\nsettings_icon_16:\n.incbin \"assets/branding/settings-icon-16.rgba\"\n.previous");

struct limine_framebuffer{void* address;uint64_t pitch,width,height;uint8_t red_mask_shift,green_mask_shift,blue_mask_shift;};
static std::string logbuf,console_out;
void log(const char* s){logbuf+=s;}
void say(const char* s){console_out+=s;}
limine_framebuffer* fb=nullptr;
uint32_t color(uint32_t rgb){return ((rgb>>16)&255)<<fb->red_mask_shift | ((rgb>>8)&255)<<fb->green_mask_shift | (rgb&255)<<fb->blue_mask_shift;}
void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint32_t rgb){uint32_t c=color(rgb);
 for(unsigned yy=y;yy<y+h&&yy<fb->height;++yy){auto row=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(fb->address)+yy*fb->pitch);
  for(unsigned xx=x;xx<x+w&&xx<fb->width;++xx)row[xx]=c;}}
int pointer_x=0,pointer_y=0;bool key_ctrl=false,key_alt=false,key_shift=false;
jfs::Fs filesystem;
unsigned double_click_limit_ms=1200;
uint16_t net_ruth_port(){return 0;}
uint16_t net_https_port(){return 0;}
// The clock: Sunday, November 22, 2026, 11:47 a.m. in Denver (UTC-7).
static int64_t fake_utc=ruth::days_from_civil(2026,11,22)*86400+(11*3600+47*60)+7*3600;
uint64_t clock_now(){return uint64_t(fake_utc);}   // the PC's clock, read as UTC
int pointer_speed_halves=2;bool pointer_reverse_wheel=false;uint64_t total_usable=2040ull<<20;
void net_summary(char* out,unsigned cap){if(cap)out[0]=0;}
uint32_t fat_from_utc(uint64_t utc){
 if(!utc)return 0;const int64_t t=int64_t(utc)-7*3600;const ruth::Civil c=ruth::civil_from_days(t/86400);const int64_t s=t%86400;
 return uint32_t((c.y-1980)<<9|c.m<<5|c.d)<<16|uint32_t((s/3600)<<11|(s/60%60)<<5|(s%60)/2);
}
fat32::Fs exchange;
bool export_file(const char*,const char*){return exchange.fail("NO FAT32 EXCHANGE DISK.");}
namespace gui{
constexpr int maxw=1920,maxh=1080,panel=44;
static uint32_t buffer[maxw*maxh],screen_buffer[maxw*maxh];
limine_framebuffer canvas{},screen_fb{};limine_framebuffer* screen=nullptr;
int width=1024,height=768;bool dirty=true,menu=false,running=true;int menu_item=0;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, book_window=4, settings_window=5, web_window=6, lan_window=7, calc_window=8, ruth_window=9, window_count=10;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{20,30,560,600,0,0,0,0},{60,24,880,640,0,0,0,0},{150,50,740,560,0,0,0,0},{80,30,860,640,0,0,0,0},{120,60,760,540,0,0,0,0},{200,40,380,600,0,0,0,0},{400,40,600,620,0,0,0,0}};
int focus=navigator_window,drag=-1;
enum class FileDialog { None, Details, Rename,NewFolder, Copy, Delete };
FileDialog file_dialog=FileDialog::None;bool file_menu=false;
uint64_t fake_time=0;
uint64_t click_time(){return fake_time;}
uint64_t folder_elapsed(uint64_t now,uint64_t start){return now-start;}
uint64_t folder_interval(unsigned ms){return uint64_t(ms)*1000;}
bool hit(int x,int y,int w,int h){return pointer_x>=x&&pointer_y>=y&&pointer_x<x+w&&pointer_y<y+h;}
void box(int x,int y,int w,int h,uint32_t rgb){
 if(x<0){w+=x;x=0;}if(y<0){h+=y;y=0;}
 if(x+w>width)w=width-x;if(y+h>height)h=height-y;
 if(w>0&&h>0)rect(unsigned(x),unsigned(y),unsigned(w),unsigned(h),rgb);
}
void label(int x,int y,const char* s,uint32_t rgb=0xe9eef2,int limit=10000,int right=-1){
 if(right<0||right>width)right=width;
 for(int n=0;*s&&n<limit;++s,++n,x+=10){if(x+10>right)break;unsigned code=uint8_t(*s);if(code>127)code='?';
 for(int yy=0;yy<20;++yy)for(int xx=0;xx<10;++xx)if(console_font[code][yy]&(512>>xx))box(x+xx,y+yy,1,1,rgb);}
}
void multiline(int,int,const char*,int,int,int=0){}
void decimal(uint64_t v,char* out){char b[24];unsigned n=0;do{b[n++]=char('0'+v%10);v/=10;}while(v);unsigned i=0;while(n)out[i++]=b[--n];out[i]=0;}
void copystr(char* d,const char*s,unsigned cap){unsigned i=0;while(s[i]&&i+1<cap){d[i]=s[i];++i;}d[i]=0;}
void append(char* out,unsigned cap,const char* value){unsigned n=unsigned(jfs::length(out));copystr(out+n,value,cap-n);}
int name_order(const char* x,const char* y){while(*x&&jfs::fold(*x)==jfs::fold(*y)){++x;++y;}return int(uint8_t(jfs::fold(*x)))-int(uint8_t(jfs::fold(*y)));}
void button(int x,int y,int w,const char*s,bool hot=false){box(x,y,w,30,hot?0x466e83:0x354452);label(x+8,y+5,s,0xffffff,(w-12)/10);}
void refresh(){}
void focus_visible_window(){focus=0;dirty=true;}
void focus_window(int id){focus=id;windows[id].hidden=false;dirty=true;}
int window_at_pointer(){for(int id:{ruth_window,tuey_window}){const auto& w=windows[id];if(w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h))return id;}return -1;}
void fit(Window&w){if(w.w>width-20)w.w=width-20;if(w.h>height-panel-20)w.h=height-panel-20;if(w.x+w.w>width)w.x=width-w.w;if(w.x<0)w.x=0;if(w.y<0)w.y=0;if(w.y>height-panel-w.h)w.y=height-panel-w.h;}
void restore_pointer(){}
void present_pointer(){}
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
bool print_busy(){return false;}bool print_room(){return !print_busy();}static int printed=0;void print_start(){++printed;}static int printed_sheet=0;void print_sheet(){++printed_sheet;}
#include "../kernel/calc.inc"
#include "../kernel/settings.inc"
int console_control_pressed=-1,control_window=2;
// What the rest of the desktop would do; these record the calls instead.
static std::vector<std::string> calls;
void launch(int id){calls.push_back("launch "+std::to_string(id));}
void navigate(const char* p){calls.push_back(std::string("navigate ")+p);}
void web_launch(){calls.push_back("web");}
void web_go(const char* u,bool,int=-1){calls.push_back(std::string("go ")+u);}
void web_open_file(const char* p){calls.push_back(std::string("webfile ")+p);}
void web_request_close(){}
bool spp_use(){return false;}bool spp_page(){return false;}void spp_open(){}void spp_paint(const Window&){}void spp_click(const Window&){}void spp_key(char){}void spp_wheel(int){}
void lan_launch(){calls.push_back("lan");}
void lan_start(){calls.push_back("scan");}
void lan_request_close(){}
void book_launch(){calls.push_back("book");}
void book_open_file(const char* p){calls.push_back(std::string("book ")+p);}
void book_request_close(){}
static bool stub_book_front=false;static int stub_cmd=-1,stub_n=0;static std::string stub_a,stub_b;
bool book_ruth_wanted(bool sheet_only){return windows[book_window].open&&(sheet_only||!windows[tuey_window].open||stub_book_front);}
bool book_ruth(const ruth::Intent& in,char* reply,unsigned cap){stub_cmd=in.edit;stub_n=int(in.number);stub_a=in.text;stub_b=in.name;copystr(reply,"Sheet did it.",cap);return true;}
bool bk_is_sheet_name(const char* n){const char* d=nullptr;for(const char* p=n;*p;++p)if(*p=='.')d=p;return d&&(jfs::same(d,".BKS")||jfs::same(d,".CSV"));}
static std::string dialog_body;
void show_dialog(const char*,const char* body){dialog_body=body;windows[dialog_window].open=true;}
#include "../kernel/ruth.inc"
}
using namespace gui;

struct Memory {
 std::vector<uint8_t> bytes=std::vector<uint8_t>(jfs::disk_blocks*jfs::block_size);
 static bool read(void* p,uint64_t b,void* out){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(out,m.bytes.data()+b*4096,4096);return true;}
 static bool write(void* p,uint64_t b,const void* in){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(m.bytes.data()+b*4096,in,4096);return true;}
 static bool flush(void*){return true;}
 jfs::Device device(){return {this,read,write,flush};}
};
static uint64_t disk_clock=0;
static uint64_t disk_time(){return disk_clock;}
static int64_t at(int m,int d,int h,int min){return ruth::days_from_civil(2026,unsigned(m),unsigned(d))*86400+h*3600+min*60+7*3600;}
static std::string shots_dir;
static void shot(const char* name){
 std::string path=shots_dir+"/"+name+".ppm";FILE* f=fopen(path.c_str(),"wb");
 fprintf(f,"P6\n%d %d\n255\n",width,height);
 for(int i=0;i<width*height;++i){uint32_t p=buffer[i];fputc((p>>16)&255,f);fputc((p>>8)&255,f);fputc(p&255,f);}
 fclose(f);
}
static void repaint(){
 fb=&canvas;press_frame();box(0,0,width,height,0x3f6f8a);
 for(int id:{tuey_window,ruth_window}){const auto& w=windows[id];if(!w.open||w.hidden)continue;press_window=id;if(id==tuey_window){paint_tuey_frame(w);paint_tuey(w);}else{paint_ruth_frame(w);paint_ruth(w);}}
 box(0,height-panel,width,panel,0x29353f);
 fb=screen;dirty=false;
}
static void type(const char* s){for(;*s;++s)ruth_key(*s);}
static std::string doc(){return std::string(reinterpret_cast<const char*>(tdoc.text),tdoc.len);}
static std::string last(){return rs.count?rs.lines[rs.count-1].text:"";}
static bool said(const char* t){for(unsigned i=0;i<rs.count;++i)if(strstr(rs.lines[i].text,t))return true;return false;}
static void ask(const char* s){ruth_ask(s,false);}

int main(int argc,char** argv){
 shots_dir=argc>1?argv[1]:"build/ruth-shots";
 canvas.address=buffer;canvas.pitch=uint64_t(width)*4;canvas.width=uint64_t(width);canvas.height=uint64_t(height);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;
 screen_fb=canvas;screen_fb.address=screen_buffer;screen=&screen_fb;fb=screen;
 tdoc.set_metrics(tuey::font_metrics(tfonts));
 cs.fpu_ready=true;calc_engine.clear_all();
 // A C: drive with documents from different days (dates are stored since 0.27.0).
 auto m=std::make_unique<Memory>();
 CHECK(filesystem.format_blank(m->device()));
 CHECK(filesystem.create("C:\\DOCS\\TUEY",true)||filesystem.resolve("C:\\DOCS\\TUEY")>=0);
 CHECK(filesystem.store_text("C:\\DOCS\\Old notes.TXT","from 0.26",9));          // no clock: no dates
 filesystem.clock=disk_time;
 disk_clock=uint64_t(at(11,3,14,15));CHECK(filesystem.store_text("C:\\DOCS\\TUEY\\Letter to John.TUI","Dear John, about the fence.",27));
 disk_clock=uint64_t(at(11,3,9,5));CHECK(filesystem.store_text("C:\\DOCS\\Budget 2026.BKS","budget",6));
 disk_clock=uint64_t(at(11,20,16,40));CHECK(filesystem.store_text("C:\\DOCS\\TUEY\\Denver Water.TUI","Re: the water bill for October.",31));
 disk_clock=uint64_t(at(11,21,10,0));CHECK(filesystem.store_text("C:\\DOCS\\TUEY\\Garden plan.TXT","Tomatoes, beans.",16));
 disk_clock=uint64_t(fake_utc);

 ruth_load();   // the desktop does this at start: no RUTH.TXT yet
 ruth_launch();
 CHECK(windows[ruth_window].open&&focus==ruth_window&&logbuf.find("RUTH: opened")!=std::string::npos);
 repaint();shot("01-ruth-empty");

 // Finding documents by date, typed in her box.
 type("show the documents I created on November 3rd\n");
 CHECK(rs.result_n==1&&!strcmp(rs.results[0].name,"Letter to John.TUI"));
 CHECK(said("created on Tuesday, November 3, 2026"));
 ask("find all files from November 3");CHECK(rs.result_n==2&&!strcmp(rs.results[0].name,"Letter to John.TUI")&&!strcmp(rs.results[1].name,"Budget 2026.BKS"));
 ask("what did I work on last week");CHECK(rs.result_n==2&&!strcmp(rs.results[0].name,"Garden plan.TXT")&&!strcmp(rs.results[1].name,"Denver Water.TUI"));
 ask("find letters that mention the water bill");CHECK(rs.result_n==1&&!strcmp(rs.results[0].name,"Denver Water.TUI"));
 ask("find documents from December 25");CHECK(rs.result_n==0&&said("from Thursday, December 25, 2025. (1 older file on C: has no date"));

 // 0.28.11: Ruth explains MOKI 64
 ask("Ruth, explain Moki 64");CHECK(said("64-bit multitasking operating system written by Joe Drivdahl")&&said("Wordsmith"));
 ask("who made moki 64");CHECK(said("Joe Drivdahl")&&said("Ruth"));
 ask("tell me everything about the operating system");CHECK(said("JoeFS 64")&&said("CUPS")&&said("say \"stop\""));
 ask("show the documents I wrote yesterday");CHECK(rs.result_n==1);
 repaint();shot("02-ruth-found");
 // Clicking a result opens it in Wordsmith.
 {const RuthView v=ruth_view(windows[ruth_window]);(void)v;CHECK(rs.hot_n>=1);
  pointer_x=windows[ruth_window].x+60;pointer_y=(rs.hots[0].y0+rs.hots[0].y1)/2;ruth_hover();ruth_click(windows[ruth_window]);
  CHECK(windows[tuey_window].open&&!strcmp(tu.path,"C:\\DOCS\\TUEY\\Garden plan.TXT"));}
 ask("open number 1");CHECK(!strcmp(tu.path,"C:\\DOCS\\TUEY\\Garden plan.TXT"));
 ask("open number 7");CHECK(said("I only have 1 result."));
 ask("open my last letter");CHECK(!strcmp(tu.path,"C:\\DOCS\\TUEY\\Garden plan.TXT"));
 ask("open budget");CHECK(calls.back()=="book C:\\DOCS\\Budget 2026.BKS");

 // Taking a letter.
 tdoc.modified=false;
 ask("Ruth, take a letter to John Smith");
 CHECK(rs.dictating&&windows[tuey_window].open);
 CHECK(doc()=="November 22, 2026\n\nDear John Smith,\n\n");
 ask("thank you for the photos of the new fence period");
 ask("they arrived on tuesday exclamation point");
 CHECK(doc()=="November 22, 2026\n\nDear John Smith,\n\nThank you for the photos of the new fence. They arrived on Tuesday!");
 ask("new paragraph");
 ask("i will call you next week comma once the paint is dry period");
 ask("this sentence is a mistake");ask("scratch that");
 CHECK(doc().find("mistake")==std::string::npos);
 CHECK(doc().find("\n\nI will call you next week, once the paint is dry.")!=std::string::npos);
 ask("sign it Joe");CHECK(doc().find("Sincerely,\n\nJoe\n")!=std::string::npos);   // signing works mid-dictation
 ask("that's all");CHECK(!rs.dictating);
 ask("save it as Smith letter");
 CHECK(filesystem.resolve("C:\\DOCS\\TUEY\\Smith Letter.TUI")>0&&!strcmp(tu.path,"C:\\DOCS\\TUEY\\Smith Letter.TUI"));
 CHECK(jfs::created(filesystem.entries()[filesystem.resolve("C:\\DOCS\\TUEY\\Smith Letter.TUI")])==uint64_t(fake_utc));
 ask("print it");CHECK(printed==1);
 ask("read it back");CHECK(said("It begins: November 22, 2026"));
 repaint();shot("03-letter");

 // Wordsmith commands by voice and typing (0.28.4)
 {tdoc.clear();const char* base="one two three\nsecond line\nthird line";
  tdoc.insert(reinterpret_cast<const uint8_t*>(base),uint32_t(strlen(base)),tuey::Kind::Other);tdoc.modified=false;
  ask("delete the last word");CHECK(doc()=="one two three\nsecond line\nthird"&&said("Deleted 1 word."));
  ask("undo");CHECK(doc()==base&&said("Undone."));
  ask("redo");CHECK(doc()=="one two three\nsecond line\nthird"&&said("Done again."));
  ask("undo");ask("erase the line");CHECK(doc()=="one two three\nsecond line"&&said("Erased the line."));
  ask("find second in the document");CHECK(tdoc.has_selection()&&tdoc.lo()==14&&tdoc.hi()==20&&tf.open&&said("Found \"second\""));
  ask("find next");CHECK(tdoc.lo()==14&&said("went back to the top"));   // only one, so it wraps to itself
  ask("find zebra in the document");CHECK(said("couldn't find \"zebra\""));
  ask("replace all second with 2nd");CHECK(doc()=="one two three\n2nd line"&&said("Replaced 1 match."));
  ask("undo");CHECK(doc()=="one two three\nsecond line");
  tdoc.doc_end(false);ask("delete the last three words");CHECK(doc()=="one two"&&said("Deleted 3 words."));
  ask("undo");ask("undo");CHECK(doc()==base||doc()=="one two three\nsecond line");
  // Bookkeeper: sheet-only commands go to the sheet when it is open; shared ones follow the front window
  windows[book_window].open=false;ask("sort a to z");CHECK(said("That one is for Bookkeeper"));
  windows[book_window].open=true;stub_book_front=false;
  ask("sort a to z");CHECK(stub_cmd==ruth::E_SORT_UP&&said("Sheet did it."));
  ask("insert three rows");CHECK(stub_cmd==ruth::E_INS_ROW&&stub_n==3);
  ask("find Stamps in the sheet");CHECK(stub_cmd==ruth::E_FIND&&stub_a=="Stamps");
  stub_cmd=-1;ask("find zebra in the document");CHECK(stub_cmd==-1);   // named the document: Wordsmith
  stub_cmd=-1;ask("undo");CHECK(stub_cmd==-1);                    // Wordsmith is open and in front
  stub_book_front=true;ask("undo");CHECK(stub_cmd==ruth::E_UNDO);  // Bookkeeper in front
  // 0.28.12: printing from Bookkeeper
  {int p0=printed,s0=printed_sheet;windows[tuey_window].open=true;if(!tdoc.len)tdoc.insert(reinterpret_cast<const uint8_t*>("Print me."),9,tuey::Kind::Other);
   ask("print the spreadsheet");CHECK(printed_sheet==s0+1&&printed==p0&&said("Sending the spreadsheet page"));
   ask("print it");CHECK(printed_sheet==s0+2&&printed==p0);               // Bookkeeper in front: "print it" prints the sheet
   stub_book_front=false;ask("print it");CHECK(printed==p0+1&&printed_sheet==s0+2);   // Wordsmith in front
   ask("print the sheet");CHECK(printed_sheet==s0+3);                        // asked for by name
   stub_book_front=true;ask("print the document");CHECK(printed==p0+2);       // asked for by name
   windows[book_window].open=false;ask("print the spreadsheet");CHECK(said("Bookkeeper isn't open")&&printed_sheet==s0+3);
   windows[book_window].open=true;stub_book_front=true;}
  stub_book_front=false;windows[book_window].open=false;
  tdoc.clear();tdoc.insert(reinterpret_cast<const uint8_t*>("Hi there. How are you? Fine thanks."),35,tuey::Kind::Other);
  ask("delete the last sentence");CHECK(doc()=="Hi there. How are you? ");
  ask("select all");CHECK(tdoc.has_selection()&&tdoc.lo()==0&&tdoc.hi()==tdoc.len);
  ask("make it bold");CHECK(tdoc.all_styled(tuey::st_bold,tuey::st_bold));
  ask("undo");CHECK(!tdoc.all_styled(tuey::st_bold,tuey::st_bold));
  // while taking dictation, editing commands are commands and everything else is text
  tdoc.clear();tdoc.modified=false;ask("take a letter");
  ask("hello there period");ask("delete the last word");
  CHECK(doc().size()>=5&&doc().compare(doc().size()-5,5,"Hello")==0&&rs.dictating);
  ask("how are you question mark");CHECK(doc().find("Hello how are you?")!=std::string::npos);
  ask("that's all");
  // Wordsmith closed: Ruth says so instead of guessing
  windows[tuey_window].open=false;ask("undo");CHECK(said("Wordsmith isn't open"));
  windows[tuey_window].open=true;
 tdoc.modified=false;
 }

 // Joe's own lexicon (0.28.5)
 { if(filesystem.resolve("C:\\SYSTEM")<0)CHECK(filesystem.create("C:\\SYSTEM",true));
   const char* lx="# mine\nsay: what's the wifi password | The wifi password is on the fridge.\ndefine: serendipity | A happy accident.\njoke: Why did the chicken cross the road?\nrubbish\n";
   CHECK(filesystem.store_text("C:\\SYSTEM\\LEXICON.TXT",lx,strlen(lx)));
   ask("what's the wifi password");CHECK(said("on the fridge"));
   ask("Ruth, what is the wifi password please");CHECK(said("on the fridge"));
   ask("define serendipity");CHECK(said("A happy accident."));
   bool chicken=false;for(int k=0;k<60&&!chicken;++k){ask("tell me a joke");chicken=said("chicken cross the road");}CHECK(chicken);
   tdoc.modified=false;ask("open your lexicon");
   CHECK(!strcmp(tu.path,"C:\\SYSTEM\\LEXICON.TXT")&&said("I know 3 entries of yours")&&said("couldn't read 1 line"));
   CHECK(doc().find("say: what's the wifi password")==0||doc().find("# mine")==0);
   // a change saved in Wordsmith is used on the next question
   const char* lx2="say: knock knock | Who's there?\n";
   CHECK(filesystem.store_text("C:\\SYSTEM\\LEXICON.TXT",lx2,strlen(lx2)));
   ask("knock knock");CHECK(said("Who's there?"));
   // no file: asking creates it with the instructions
   CHECK(filesystem.remove("C:\\SYSTEM\\LEXICON.TXT",false));
   tdoc.modified=false;ask("edit your lexicon");CHECK(filesystem.resolve("C:\\SYSTEM\\LEXICON.TXT")>0&&doc().find("# Ruth's own words")==0);
   CHECK(filesystem.remove("C:\\SYSTEM\\LEXICON.TXT",false));tdoc.modified=false;rs.joke=0;
 }
 // The new letter is found by date.
 ask("find documents created today");CHECK(rs.result_n==1&&!strcmp(rs.results[0].name,"Smith Letter.TUI"));
 // Unsaved work is not thrown away without asking.
 ask("take a letter");CHECK(rs.dictating);tdoc.insert(reinterpret_cast<const uint8_t*>("x"),1,tuey::Kind::Other);ask("that's all");
 ask("take a memo to the board");CHECK(said("unsaved changes")&&!rs.dictating);
 ask("take a memo to the board");CHECK(rs.dictating&&doc().find("MEMO\n\nDate: November 22, 2026\nTo: The Board\nFrom: Joe\n")==0);
 ask("that's all");

 // Sums, time, programs, the web.
 ask("what is 15 percent of 80");CHECK(last().find("= 12")!=std::string::npos);
 ask("what's 12 times 7");CHECK(last().find("= 84")!=std::string::npos);
 ask("square root of 144");CHECK(last().find("= 12")!=std::string::npos);
 ask("what time is it");CHECK(last()=="It's 11:47 AM.");
 ask("what's the date");CHECK(last()=="Today is Sunday, November 22, 2026.");
 ask("open the calculator");CHECK(windows[calc_window].open);
 ask("close the calculator");CHECK(!windows[calc_window].open);
 ask("open drive B");CHECK(calls.back()=="navigate B:\\");
 ask("search the web for apple pie recipes");CHECK(calls.back()=="go http://frogfind.com/?q=apple+pie+recipes");
 ask("go to wikipedia.org");CHECK(calls.back()=="go http://wikipedia.org");
 ask("find my printer");CHECK(calls.back()=="scan");

 // Reminders ring on time.
 ask("remind me in 10 minutes to call Bob");CHECK(rs.rem[0].on&&rs.rem[0].due==fake_utc+600);CHECK(said("In 10 minutes I'll remind you to call bob."));
 ask("remind me at 3 pm to call the doctor");CHECK(said("At 3:00 PM I'll remind you to call the doctor."));
 rs.last_check=0;ruth_tick();CHECK(rs.rem[0].on);
 fake_utc+=601;rs.last_check=0;ruth_tick();CHECK(!rs.rem[0].on&&dialog_body=="Reminder: Call bob.");
 ask("what are my reminders");CHECK(said("Call the doctor - at 3:00 PM"));
 ask("cancel my reminders");CHECK(!rs.rem[1].on);

 // Notes.
 ask("make a note that the furnace filter was changed");CHECK(last()=="Noted.");
 {const int id=filesystem.resolve("C:\\DOCS\\NOTES.TXT");CHECK(id>0);char b[200]{};CHECK(filesystem.read_at(unsigned(id),0,b,size_t(filesystem.entries()[id].size)));CHECK(strstr(b,"The furnace filter was changed\n"));}
 ask("free space");CHECK(said("MB free"));
 ask("who are you");CHECK(said("named for Ruth, the friend who designed the MOKI 64 logo"));
 ask("blah blah");CHECK(said("Sorry, I didn't understand"));

 // The Console's RUTH command (no window needed for these).
 console_out.clear();ruth_console("what is 2 plus 2");CHECK(console_out.find("2 + 2 = 4")!=std::string::npos);
 console_out.clear();running=false;ruth_console("take a letter");CHECK(console_out.find("Type DESKTOP")!=std::string::npos);running=true;
 console_out.clear();ruth_console("find documents from November 3");CHECK(console_out.find("Letter to John.TUI")!=std::string::npos);

 // The box: history with the up arrow, Esc clears.
 type("what time");ruth_key(27);CHECK(!rs.field.len);ruth_key(1);CHECK(rs.field.len>0);ruth_key(27);
 // A long conversation scrolls; the newest stays at the bottom.
 for(int i=0;i<30;++i)ask("thanks");
 repaint();shot("04-long");
 pointer_x=5;pointer_y=5;ruth_wheel(1);CHECK(rs.scroll==0);   // the pointer is not over Ruth
 pointer_x=windows[ruth_window].x+100;pointer_y=windows[ruth_window].y+200;ruth_wheel(1);CHECK(rs.scroll==1);
 // The Voice button: it sinks while held, acts when let go on it, and says VOICE ON / VOICE OFF.
 rs.scroll=0;CHECK(rs.voice_on);repaint();shot("06-voice-on");
 {const RuthView v=ruth_view(windows[ruth_window]);const TuRect r=ruth_voice_rect(v);
  pointer_x=r.x+r.w/2;pointer_y=r.y+r.h/2;ruth_hover();CHECK(ruth_item_at(windows[ruth_window])==1002);
  ruth_click(windows[ruth_window]);CHECK(ruth_mouse_active()&&ruth_sunk(1002,windows[ruth_window])&&rs.voice_on);
  repaint();shot("07-voice-pressed");
  ruth_mouse(true);CHECK(rs.voice_on);                       // still held: nothing yet
  ruth_mouse(false);CHECK(!rs.voice_on&&!ruth_mouse_active()&&said("Voice off."));
  repaint();shot("08-voice-off");
  // press, slide off, let go: no change
  ruth_click(windows[ruth_window]);pointer_x=r.x-40;CHECK(!ruth_sunk(1002,windows[ruth_window]));ruth_mouse(false);CHECK(!rs.voice_on);
  // press and let go on it again: back on
  pointer_x=r.x+r.w/2;ruth_click(windows[ruth_window]);ruth_mouse(false);CHECK(rs.voice_on);
  // Ctrl+M and "voice off" do the same
  key_ctrl=true;ruth_key('m');key_ctrl=false;CHECK(!rs.voice_on);ask("voice on");CHECK(rs.voice_on);ask("Ruth, mute");CHECK(!rs.voice_on);ask("unmute");CHECK(rs.voice_on);
  // the Ask button also works on release
  type("what time is it");{const TuRect a=ruth_send_rect(v);pointer_x=a.x+5;pointer_y=a.y+5;}
  ruth_click(windows[ruth_window]);CHECK(rs.field.len>0);ruth_mouse(false);CHECK(!rs.field.len&&last()=="It's 11:57 AM.");}   // the clock moved on with the reminder test
 // ---- ChatGPT (0.28.9): asked only when told; kept only when told ----
 {
  auto lexfile=[&]{std::string t;const int id=filesystem.resolve("C:\\SYSTEM\\LEXICON.TXT");if(id<0)return t;const size_t n=size_t(filesystem.entries()[id].size);t.assign(n,'\0');if(n)filesystem.read_at(unsigned(id),0,t.data(),n);return t;};
  filesystem.remove("C:\\SYSTEM\\LEXICON.TXT",false);
  rv::connected=false;rs.ai_ready=false;rs.ai_wait=false;rs.ai_have=false;rs.ai_told=false;rs.pending_ai=false;
  ask("ask ChatGPT what is the capital of France");CHECK(said("needs the helper"));
  rv::connected=true;rv::ai_asks=0;rv::ask_count=0;rv::ask_arg[0]=0;
  ask("ask ChatGPT what is the capital of France");CHECK(said("isn't set up")&&rv::ai_asks>=1&&!rs.ai_wait);
  rs.ai_ready=true;
  ask("ask chat g p t what is the capital of france");
  CHECK(rs.ai_wait&&rv::ask_count==1&&!strcmp(rv::ask_arg,"what is the capital of france")&&said("Only your question goes over the internet"));
  ask("ask open ai something else");CHECK(said("still waiting"));
  ruth_ai_answer("Paris is the capital of France.");
  CHECK(!rs.ai_wait&&rs.ai_have&&said("Paris is the capital of France.")&&said("Say \"remember that\""));
  CHECK(lexfile().empty());                                  // nothing is kept by itself
  ask("remember that");CHECK(said("Remembered.")&&lexfile().find("say: what is the capital of france | Paris is the capital of France.")!=std::string::npos&&lexfile().find("# Ruth's own words")==0);
  {const unsigned before=rv::ask_count;ask("what is the capital of france");CHECK(last()=="Paris is the capital of France."&&rv::ask_count==before);}   // from her own lexicon, no ChatGPT
  ask("remember that");CHECK(said("don't have a ChatGPT answer waiting"));
  // not remembered unless told: the offer, yes, the answer, and she forgets it
  ask("what is the capital of germany");CHECK(said("Shall I ask ChatGPT?")&&rs.pending_ai);
  ask("yes");CHECK(rs.ai_wait&&rv::ask_count==2&&!strcmp(rv::ask_arg,"what is the capital of germany"));
  ruth_ai_answer("Berlin is the capital of Germany.");
  ask("what time is it");
  CHECK(lexfile().find("Berlin")==std::string::npos);
  ask("what is the capital of germany");CHECK(said("Shall I ask ChatGPT?"));
  ask("no");CHECK(!rs.pending_ai);
  // 0.28.15: when she offers the web instead, she says why
  {const bool r0=rs.ai_ready;char w0[200];copystr(w0,rs.ai_why,sizeof w0);
   rs.ai_ready=false;copystr(rs.ai_why,"No ChatGPT key yet.",sizeof rs.ai_why);rv::ai_asks=0;
   ask("what is the capital of germany");CHECK(said("look it up on the web")&&said("Not ChatGPT, because: No ChatGPT key yet.")&&rv::ai_asks==1);
   ask("no");rs.ai_ready=r0;copystr(rs.ai_why,w0,sizeof rs.ai_why);}
  // 0.28.13: something she doesn't understand at all: she offers ChatGPT, and only sends it after yes
  {const unsigned before=rv::ask_count;
   ask("purple monkey dishwasher zebra");CHECK(said("I didn't understand that one. Shall I ask ChatGPT?")&&rs.pending_ai&&rv::ask_count==before);
   ask("yes");CHECK(rs.ai_wait&&rv::ask_count==before+1&&!strcmp(rv::ask_arg,"purple monkey dishwasher zebra"));rs.ai_wait=false;
   ask("purple monkey dishwasher zebra");ask("no");CHECK(!rs.pending_ai&&rv::ask_count==before+1);
   ask("hmm");CHECK(!rs.pending_ai);}   // a single word is not worth a question
  // an unfinished sentence or a bare name is not a question for ChatGPT
  {const unsigned before=rv::ask_count;ask("ask chatgpt");CHECK(rv::ask_count==before);}
  // a failure leaves her ready to try again
  ask("ask chatgpt why is the sky blue");CHECK(rs.ai_wait);rs.ai_wait=false;
  filesystem.remove("C:\\SYSTEM\\LEXICON.TXT",false);rv::connected=false;rs.ai_ready=false;rs.ai_have=false;
 }
 // ---- 0.28.10: do: lines, forgiving matching, ChatGPT before the web ----
 {
  windows[tuey_window].open=true;tuey_launch();
  const char* lx="say: what's the wifi password | On the fridge.\ndo: swap names | replace all Smith with Jones\ndo: swap back and top | replace all Jones with Smith; go to the top\ndo: loop | loop\n";
  CHECK(filesystem.store_text("C:\\SYSTEM\\LEXICON.TXT",lx,strlen(lx)));
  const char* base="Smith and Smith";tdoc.select_all();tdoc.insert(reinterpret_cast<const uint8_t*>(base),uint32_t(strlen(base)),tuey::Kind::Other);tdoc.modified=false;
  ask("what is the Wi-Fi password");CHECK(last()=="On the fridge.");
  ask("swap names");CHECK(doc()=="Jones and Jones"&&said("Doing that for you."));
  ask("swap back and top");CHECK(doc()=="Smith and Smith"&&tdoc.cursor==0);
  ask("loop");CHECK(!rs.macro&&said("Sorry, I didn't understand that."));     // a step cannot start another do: line
  CHECK(!rs.macro);
  // a word she does not have: ChatGPT is offered before the web, and only sent after yes
  filesystem.remove("C:\\SYSTEM\\LEXICON.TXT",false);
  rv::connected=true;rs.ai_ready=true;rs.ai_wait=false;{const unsigned before=rv::ask_count;
   ask("define serendipity");CHECK(said("Shall I ask ChatGPT what it means?")&&rs.pending_ai&&rv::ask_count==before);
   ask("yes");CHECK(rs.ai_wait&&rv::ask_count==before+1&&!strcmp(rv::ask_arg,"what does serendipity mean"));}
  rs.ai_wait=false;rs.ai_have=false;rv::connected=false;rs.ai_ready=false;rs.pending_ai=false;
 }
 // ---- the 0.27.0 lexicon ----
 ask("convert 5 miles to kilometers");CHECK(last()=="5 miles is 8.05 kilometers.");
 ask("how many ounces in a pound");CHECK(last()=="1 pound is 16 ounces.");
 ask("how many tablespoons are in 2 cups");CHECK(last()=="2 cups is 32 tablespoons.");
 ask("what's 72 degrees fahrenheit in celsius");CHECK(last()=="72 degrees Fahrenheit is 22.2 degrees Celsius.");
 ask("what is minus 40 celsius in fahrenheit");CHECK(last()=="-40 degrees Celsius is -40 degrees Fahrenheit.");
 ask("convert 100 celsius to kelvin");CHECK(last()=="100 degrees Celsius is 373.2 kelvin.");
 ask("convert two and a half pounds to kilograms");CHECK(last()=="2.5 pounds is 1.13 kilograms.");
 ask("convert 3 miles to feet");CHECK(last()=="3 miles is 15,840 feet.");
 ask("60 mph in kilometers per hour");CHECK(last()=="60 miles per hour is 96.56 kilometers per hour.");
 {const int64_t save=fake_utc;fake_utc=ruth::days_from_civil(2026,11,22)*86400+(11*3600+47*60)+7*3600;   // back to 11:47
 ask("how many days until Christmas");CHECK(last()=="33 days until Christmas (Friday, December 25, 2026).");
 ask("what day is Thanksgiving");CHECK(last()=="Thanksgiving is on Thursday, November 26, 2026.");
 ask("what day was July 4");CHECK(last()=="July 4 was on Saturday, July 4, 2026.");
 ask("how many days until tomorrow");CHECK(last()=="Tomorrow is Monday, November 23, 2026.");
 ask("what's the date in 3 weeks");CHECK(last()=="That will be Sunday, December 13, 2026.");
 ask("what was the date 10 days ago");CHECK(last()=="That was Thursday, November 12, 2026.");
 ask("how long until 5 pm");CHECK(last()=="5 hours and 13 minutes until 5:00 PM.");
 ask("how long until noon");CHECK(last()=="13 minutes until 12:00 PM.");
 fake_utc=save;}
 ask("what's a 20 percent tip on 45 dollars");CHECK(last()=="A 20 percent tip on $45.00 is $9.00, for a total of $54.00.");
 ask("what's an 18 percent tip on 62.50");CHECK(last()=="An 18 percent tip on $62.50 is $11.25, for a total of $73.75.");
 ask("split 100 dollars 3 ways");CHECK(last()=="$100.00 split 3 ways is $33.33 each.");
 ask("tell me a joke");CHECK(last().find("?")!=std::string::npos);{std::string j1=last();ask("tell me another joke");CHECK(last()!=j1);}
 ask("flip a coin");CHECK(last()=="Heads!"||last()=="Tails!");
 ask("roll the dice");CHECK(last().rfind("You rolled ",0)==0&&last().find(", for ")!=std::string::npos);
 for(int k=0;k<20;++k){ask("pick a number between 1 and 3");const std::string l=last();CHECK(l=="I pick 1."||l=="I pick 2."||l=="I pick 3.");}
 ask("what's my name");CHECK(last()=="You're Joe.");
 ask("what version is this");CHECK(last().find(MOKI_VERSION)!=std::string::npos);
 ask("who was the first president of the united states");CHECK(last().find("Shall I look it up")!=std::string::npos);
 ask("yes please");CHECK(calls.back()=="go http://frogfind.com/?q=who+was+the+first+president+of+the+united+states");
 ask("why is the sky blue");ask("no");CHECK(last()=="OK.");ask("yes");CHECK(last()=="OK."&&calls.back().find("sky")==std::string::npos);
 ask("define serendipity");CHECK(calls.back()=="go http://frogfind.com/?q=define+serendipity");
 ask("good night");CHECK(last()=="Good night. Sleep well.");
 // writing help: word count and inserting into a letter while dictating
 tdoc.modified=false;ask("take a letter");ask("the meeting is on");ask("insert today's date");ask("period");
 CHECK(doc().find("The meeting is on November 22, 2026.")!=std::string::npos);
 ask("insert my name");CHECK(doc().find("2026. Joe")!=std::string::npos);
 ask("how many words are in my letter");CHECK(last()=="It has 11 words, 59 characters and 2 lines of text.");
 ask("that's all");
 // ---- 0.27.0: dialog buttons press in while held ----
 {auto pixel=[](int x,int y){return buffer[y*width+x]&0xffffff;};
  windows[ruth_window].open=false;tuey_launch();tu_open_dialog(true);repaint();
  CHECK(press_drawn_n>=2);                                         // Save and Cancel were listed
  const PressRect b=press_drawn[0];CHECK(b.window==tuey_window&&b.h==30);
  CHECK(pixel(b.x+1,b.y+1)!=0x0e171e);                             // raised
  press_held=b;press_active=true;pointer_x=b.x+b.w/2;pointer_y=b.y+15;repaint();
  CHECK(pixel(b.x+1,b.y+1)==0x0e171e&&pixel(b.x+b.w/2,b.y+5)==0x1f2c37);   // pressed in
  shot("12-dialog-button-pressed");
  pointer_x=b.x-30;repaint();CHECK(pixel(b.x+1,b.y+1)!=0x0e171e);  // slid off: raised again
  press_active=false;tu.modal=TuModal::None;windows[ruth_window].open=true;}
 // ---- Phase 3: what Ruth remembers, and her Control Panel page ----
 auto file_text=[](const char* path){ruth_flush();const int id=filesystem.resolve(path);if(id<0)return std::string();std::string t(size_t(filesystem.entries()[id].size),0);filesystem.read_at(unsigned(id),0,t.data(),t.size());return t;};
 CHECK(file_text("C:\\SYSTEM\\RUTH.TXT").find("NAME=Joe\n")!=std::string::npos);      // from "sign it Joe"
 ask("my name is Joe Smith");CHECK(!strcmp(rs.signer,"Joe Smith")&&said("Nice to meet you, Joe Smith."));
 ask("open your settings");CHECK(windows[settings_window].open&&cp.page==CP_RUTH);
 // The Ruth page is the Settings program's now (tests/settings_app_host.cpp); here the kernel side it calls (syscalls 84 and 85).
 {char t[512];cpr_text(t,sizeof t);CHECK(strstr(t,"V1\n")&&strstr(t,"W1\n")&&strstr(t,"NJoe Smith\n"));
  cpr_do(4,1,"12 Aspen Lane");cpr_do(4,2,"Denver, CO 80202");CHECK(!strcmp(rcfg.addr1,"12 Aspen Lane")&&!strcmp(rcfg.addr2,"Denver, CO 80202"));
  cpr_do(2,3,"");CHECK(rcfg.rate==130);cpr_do(3,2,"");CHECK(rcfg.pause==800);
  cpr_do(0,0,"");CHECK(!rs.voice_on);cpr_do(0,0,"");CHECK(rs.voice_on);}
 {const std::string f=file_text("C:\\SYSTEM\\RUTH.TXT");
  CHECK(f.find("RATE=130\n")!=std::string::npos&&f.find("PAUSE=800\n")!=std::string::npos);
  CHECK(f.find("NAME=Joe Smith\n")!=std::string::npos&&f.find("ADDRESS1=12 Aspen Lane\n")!=std::string::npos&&f.find("ADDRESS2=Denver, CO 80202\n")!=std::string::npos);}
 // letters start with the return address
 tdoc.modified=false;ask("take a letter to Mary");
 CHECK(doc()=="12 Aspen Lane\nDenver, CO 80202\n\nNovember 22, 2026\n\nDear Mary,\n\n");
 ask("that's all");
 // reminders survive a restart; one that came due meanwhile pops up as missed
 ask("remind me in 5 minutes to check the oven");ask("remind me tomorrow at 9 am to mail the letter");
 CHECK(file_text("C:\\SYSTEM\\RUTH.TXT").find(" check the oven\n")!=std::string::npos);
 {RuthState fresh{};rs=fresh;rcfg=RuthConfig{};rs.voice_on=false;   // "restart" with the voice default changed
  fake_utc+=600;dialog_body.clear();
  ruth_load();
  CHECK(rs.voice_on&&rcfg.rate==130&&rcfg.pause==800&&!strcmp(rs.signer,"Joe Smith")&&!strcmp(rcfg.addr1,"12 Aspen Lane"));
  unsigned on=0;for(auto& r:rs.rem)if(r.on)++on;CHECK(on==2);
  rs.last_check=0;ruth_tick();
  CHECK(dialog_body=="Missed while MOKI 64 was off: Check the oven.");
  on=0;for(auto& r:rs.rem)if(r.on)++on;CHECK(on==1);
  CHECK(file_text("C:\\SYSTEM\\RUTH.TXT").find("check the oven")==std::string::npos);}
 // her voice is on at every start, even if it was off before
 rs.voice_on=false;ruth_save();{RuthState fresh{};rs=fresh;rs.voice_on=false;ruth_load();CHECK(rs.voice_on);}
 // the Control Panel option: wait for "Ruth" (saved)
 cpr_do(1,0,"");CHECK(!rcfg.wake&&said("without \"Ruth\" first"));
 CHECK(file_text("C:\\SYSTEM\\RUTH.TXT").find("WAKE=0\n")!=std::string::npos);
 cpr_do(1,0,"");CHECK(rcfg.wake);
 // "Shall I look it up?" ... "Yes, please look it up." does it
 calls.clear();ask("who painted the mona lisa");CHECK(said("Shall I look it up"));
 ask("Yes, please look it up.");CHECK(!calls.empty()&&calls.back()=="go http://frogfind.com/?q=who+painted+the+mona+lisa");
 ask("what is the tallest mountain");ask("sure, go ahead");CHECK(calls.back()=="go http://frogfind.com/?q=what+is+the+tallest+mountain");
 ask("why do cats purr");ask("nah, don't bother");CHECK(last()=="OK."&&calls.back().find("cats")==std::string::npos);
 // a damaged file is harmless
 filesystem.store_text("C:\\SYSTEM\\RUTH.TXT","VOICE=banana\nRATE=9999\nPAUSE=\nREMIND=x\n=\n\n",42);
 {RuthState fresh{};rs=fresh;rcfg=RuthConfig{};ruth_load();CHECK(rs.voice_on&&rcfg.rate==115&&rcfg.pause==500);}
 windows[settings_window].open=false;
 // Small screens.
 width=640;height=480;canvas.pitch=uint64_t(width)*4;canvas.width=640;canvas.height=480;screen_fb=canvas;screen_fb.address=screen_buffer;
 windows[ruth_window]={0,0,620,436,0,0,0,0,true,false,false};windows[tuey_window].open=false;rs.scroll=0;
 ask("help");repaint();shot("05-small-help");
 // ---- 0.28.1: "open guitars.bks" and the search path ---------------------------------------------------
 { spath::loaded=false;                                                         // no PATH.TXT yet: the usual folders
   CHECK(search_path_count()==3&&std::string(search_path_dir(0))=="C:\\DOCS"&&std::string(search_path_dir(2))=="C:\\");
   CHECK(filesystem.create("C:\\MUSIC",true));CHECK(filesystem.create("C:\\MUSIC\\GEAR",true));
   CHECK(filesystem.store_text("C:\\MUSIC\\GEAR\\GUITARS.BKS","g",1));
   // not in the path: found anywhere on C:, and Bookkeeper opens it
   calls.clear();ask("open guitars.bks");
   CHECK(!calls.empty()&&calls.back()=="book C:\\MUSIC\\GEAR\\GUITARS.BKS"&&last()=="Opening GUITARS.BKS in Bookkeeper.");
   // a copy in a folder on the path comes first
   CHECK(filesystem.store_text("C:\\DOCS\\Guitars.bks","h",1));
   calls.clear();ask("open guitars dot bks");CHECK(!calls.empty()&&calls.back()=="book C:\\DOCS\\Guitars.bks");
   calls.clear();ask("Ruth, open guitars dot b k s.");CHECK(!calls.empty()&&calls.back()=="book C:\\DOCS\\Guitars.bks");
   calls.clear();ask("open guitars");CHECK(!calls.empty()&&calls.back()=="book C:\\DOCS\\Guitars.bks");   // no type: the one in the path
   // adding a folder by its name; the order decides
   ask("add the gear folder to my search path");
   CHECK(search_path_count()==4&&std::string(search_path_dir(3))=="C:\\MUSIC\\GEAR"&&said("Added C:\\MUSIC\\GEAR to your search path."));
   CHECK(search_path_move(3,-1)&&search_path_move(2,-1)&&search_path_move(1,-1)&&std::string(search_path_dir(0))=="C:\\MUSIC\\GEAR");
   calls.clear();ask("open guitars.bks");CHECK(!calls.empty()&&calls.back()=="book C:\\MUSIC\\GEAR\\GUITARS.BKS");
   ask("add the gear folder to my search path");CHECK(last()=="That folder is already in the search path.");
   ask("what's my search path?");
   CHECK(last()=="When you name a file, I look in these folders, in order: C:\\MUSIC\\GEAR, C:\\DOCS, C:\\DOCS\\TUEY and C:\\. Then anywhere else on C: and B:.");
   // saved for next time, one folder per line
   { jfs::File h;CHECK(filesystem.open("C:\\SYSTEM\\PATH.TXT",h));std::string t(filesystem.entries()[h.id].size,'\0');CHECK(filesystem.read_file(h,t.data(),t.size()));
     CHECK(t.find("C:\\MUSIC\\GEAR\nC:\\DOCS\nC:\\DOCS\\TUEY\nC:\\\n")!=std::string::npos);}
   spath::loaded=false;spath::n=0;CHECK(search_path_count()==4&&std::string(search_path_dir(0))=="C:\\MUSIC\\GEAR");   // read back
   // typed paths; a folder that is not there yet is still added; removing by name
   ask("add c:/later/ to my search path");CHECK(std::string(search_path_dir(4))=="C:\\later"&&said("(it isn't there yet)"));
   ask("what's my search path");CHECK(said("(Not there now: C:\\later.)"));
   ask("remove later from my search path");CHECK(search_path_count()==4&&said("I took C:\\later out of your search path."));
   ask("remove banjo from my search path");CHECK(last()=="\"banjo\" isn't in your search path.");
   ask("add the sheep folder to my search path");CHECK(said("I couldn't find a folder called \"sheep\""));
   // other types go to their own programs
   CHECK(filesystem.store_text("C:\\DOCS\\TUEY\\Setlist.TUI","Wonderwall",10));
   ask("open setlist dot tui");CHECK(windows[tuey_window].open&&std::string(tu.name)=="Setlist.TUI"&&last()=="Opening Setlist.TUI in Wordsmith.");
   // the same name twice outside the path: she asks which
   ask("clear my search path");CHECK(search_path_count()==0&&said("Your search path is empty now"));
   calls.clear();ask("open guitars.bks");CHECK(calls.empty()&&said("There are 2 files called guitars.bks. Which one?")&&rs.result_n==2);
   calls.clear();ask("open number 2");CHECK(!calls.empty()&&calls.back().rfind("book C:\\",0)==0);
   ask("what's my search path");CHECK(said("Your search path is empty"));
   ask("reset my search path");CHECK(last()=="Your search path is back to C:\\DOCS, C:\\DOCS\\TUEY and C:\\.");
   ask("open banjos.bks");
   CHECK(last()=="I couldn't find banjos.bks in your search path (C:\\DOCS, C:\\DOCS\\TUEY and C:\\) or anywhere else on C: or B:.");
   ask("open banjos dot bks on drive B");CHECK(last()=="I couldn't find banjos.bks on drive B.");
   // the Console's PATH command
   console_out.clear();search_path_console("");CHECK(console_out=="PATH=C:\\DOCS;C:\\DOCS\\TUEY;C:\\\n");
   console_out.clear();search_path_console(" c:\\music ; c:\\docs\\ ");CHECK(console_out=="PATH=C:\\music;C:\\docs\n"&&search_path_count()==2);
   console_out.clear();search_path_console("=C:\\MUSIC;D:\\X");CHECK(console_out.rfind("PATH NOT CHANGED: Only drives C: and B:",0)==0&&search_path_count()==2);
   console_out.clear();search_path_console("C:\\MUSIC;C:\\NOWHERE");CHECK(console_out=="PATH=C:\\MUSIC;C:\\NOWHERE\nNOT FOUND: C:\\NOWHERE\n");
   console_out.clear();search_path_console(";");CHECK(search_path_count()==0&&console_out.find("NO SEARCH PATH")!=std::string::npos);
   console_out.clear();search_path_console(" /d");CHECK(search_path_count()==3&&console_out=="PATH=C:\\DOCS;C:\\DOCS\\TUEY;C:\\\n");
   { const char* why=nullptr;CHECK(!search_path_set("C:\\A;C:\\B;C:\\C;C:\\D;C:\\E;C:\\F;C:\\G;C:\\H;C:\\I",why)&&search_path_count()==3);   // 8 at most
     char out[64];CHECK(!search_path_normalize("DOCS",out,sizeof out,why)&&!search_path_normalize("C:DOCS",out,sizeof out,why));
     CHECK(search_path_normalize("b:",out,sizeof out,why)&&std::string(out)=="B:\\");}
   ask("open search path settings");CHECK(windows[settings_window].open&&cp.page==CP_PATH);windows[settings_window].open=false;
 }
 {// how long Ruth's window takes to draw with a full conversation (0.27.0: the Control Panel felt stuck)
  windows[ruth_window]={300,30,700,680,0,0,0,0,true,false,false};width=1024;height=768;canvas.pitch=uint64_t(width)*4;canvas.width=1024;canvas.height=768;screen_fb=canvas;screen_fb.address=screen_buffer;
  for(int i=0;i<40;++i)ask("help");
  auto t0=std::chrono::steady_clock::now();const int N=50;
  for(int k=0;k<N;++k){fb=&canvas;paint_ruth_frame(windows[ruth_window]);paint_ruth(windows[ruth_window]);fb=screen;}
  const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t0).count()/N;
  auto t1=std::chrono::steady_clock::now();
  for(int k=0;k<N;++k){fb=&canvas;paint_tuey_frame(windows[tuey_window]);paint_tuey(windows[tuey_window]);fb=screen;}
  const double tms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t1).count()/N;
  printf("PAINT: Ruth %.2f ms, Wordsmith %.2f ms per paint (this machine, sanitizers on)\n",ms,tms);}
 printf("Ruth GUI tests passed: %u checks\n",checks);
 return 0;
}
