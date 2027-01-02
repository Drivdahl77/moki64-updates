#include "no_battery.hpp"
// Host GUI test for the desktop clipboard and right-click menus (0.19.0). It compiles the real
// kernel/clipboard.inc, context_menu.inc and context_actions.inc with TUEY 64, Bookkeeper and
// the Control Panel against a
// software framebuffer and a RAM-disk JoeFS, then drives it with the same key
// codes and mouse calls the desktop sends. Screenshots go to the directory
// given as argv[1] (PPM). It does NOT test PS/2, the taskbar launcher or the
// window manager; those are covered by the QEMU guest test.
// Build: g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Iinclude tests/context_gui.cpp -o build/context-gui
#include <stdint.h>
#include <stddef.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <memory>
#include "joefs64.hpp"
#include "console_font.hpp"
#include "tuey.hpp"
#include "tuey_outline.hpp"
#include "tuey_font.hpp"
#include "book.hpp"
#include "clock.hpp"
// The kernel embeds the rich-text fonts in arch/x86_64/logo.S; the test does the same.
asm(".section .rodata\n.global tuey_fonts_blob\ntuey_fonts_blob:\n.incbin \"assets/fonts/tuey-fonts.bin\"\n.global tuey_icon_48\ntuey_icon_48:\n.incbin \"assets/branding/tuey-icon-48.rgba\"\n.global tuey_icon_16\ntuey_icon_16:\n.incbin \"assets/branding/tuey-icon-16.rgba\"\n.global book_icon_48\nbook_icon_48:\n.incbin \"assets/branding/book-icon-48.rgba\"\n.global book_icon_16\nbook_icon_16:\n.incbin \"assets/branding/book-icon-16.rgba\"\n.global settings_icon_48\nsettings_icon_48:\n.incbin \"assets/branding/settings-icon-48.rgba\"\n.global settings_icon_16\nsettings_icon_16:\n.incbin \"assets/branding/settings-icon-16.rgba\"\n.global web_icon_16\nweb_icon_16:\n.incbin \"assets/branding/web-icon-16.rgba\"\n.global lan_icon_16\nlan_icon_16:\n.incbin \"assets/branding/lan-icon-16.rgba\"\n.global calc_icon_16\ncalc_icon_16:\n.incbin \"assets/branding/calc-icon-16.rgba\"\n.previous");
extern "C" const uint8_t web_icon_16[],lan_icon_16[],calc_icon_16[];

struct limine_framebuffer{void* address;uint64_t pitch,width,height;uint8_t red_mask_shift,green_mask_shift,blue_mask_shift;};
static std::string logbuf;
void log(const char* s){logbuf+=s;}
limine_framebuffer* fb=nullptr;
uint32_t color(uint32_t rgb){return ((rgb>>16)&255)<<fb->red_mask_shift | ((rgb>>8)&255)<<fb->green_mask_shift | (rgb&255)<<fb->blue_mask_shift;}
void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint32_t rgb){uint32_t c=color(rgb);
 for(unsigned yy=y;yy<y+h&&yy<fb->height;++yy){auto row=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(fb->address)+yy*fb->pitch);
  for(unsigned xx=x;xx<x+w&&xx<fb->width;++xx)row[xx]=c;}}
int pointer_x=0,pointer_y=0;bool key_ctrl=false,key_alt=false,key_shift=false;
jfs::Fs filesystem;

uint64_t fake_second=1;
uint64_t clock_now(){return fake_second;}
unsigned double_click_limit_ms=1200;
int pointer_speed_halves=2;bool pointer_reverse_wheel=false;
uint64_t total_usable=2040ull<<20;
static const char* fake_network="10.0.2.15 (Intel e1000)";
void net_summary(char* out,unsigned cap){unsigned i=0;for(;fake_network[i]&&i+1<cap;++i)out[i]=fake_network[i];out[i]=0;}
struct{bool mounted=false;} exchange;
namespace gui{
constexpr int maxw=1920,maxh=1080,panel=44;
static uint32_t buffer[maxw*maxh],screen_buffer[maxw*maxh];
limine_framebuffer canvas{},screen_fb{};limine_framebuffer* screen=nullptr;
int width=1024,height=768;bool dirty=true,menu=false;int menu_item=0;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, book_window=4, settings_window=5, web_window=6, lan_window=7, studio_window=8, web2_window=9, remote_window=10, window_count=11;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0},{60,24,880,640,0,0,0,0},{150,50,740,560,0,0,0,0},{80,30,860,640,0,0,0,0},{120,60,760,540,0,0,0,0},{60,20,1000,660,0,0,0,0},{120,60,860,640,0,0,0,0}};
int order[window_count]={0,1,2,3,4,5,6,7,8,9};
int focus=settings_window,drag=-1;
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
void multiline(int x,int y,const char* s,int right,int bottom,int skip=0){
 int visible_y=y;y-=skip*24;int start=x;for(;*s&&y+20<=bottom;++s){if(*s=='\n'){x=start;y+=24;continue;}if(x+10>right){x=start;y+=24;}if(y+20>bottom)break;char b[2]={*s,0};if(y>=visible_y)label(x,y,b);x+=10;}
}
void decimal(uint64_t v,char* out){char b[24];unsigned n=0;do{b[n++]=char('0'+v%10);v/=10;}while(v);unsigned i=0;while(n)out[i++]=b[--n];out[i]=0;}
void copystr(char* d,const char*s,unsigned cap){unsigned i=0;while(s[i]&&i+1<cap){d[i]=s[i];++i;}d[i]=0;}
void append(char* out,unsigned cap,const char* value){unsigned n=unsigned(jfs::length(out));copystr(out+n,value,cap-n);}
int name_order(const char* x,const char* y){
 while(*x&&jfs::fold(*x)==jfs::fold(*y)){++x;++y;}
 return int(uint8_t(jfs::fold(*x)))-int(uint8_t(jfs::fold(*y)));
}
void button(int x,int y,int w,const char*s,bool hot=false){box(x,y,w,30,hot?0x466e83:0x354452);label(x+8,y+5,s,0xffffff,(w-12)/10);}
unsigned refreshes=0;
void refresh(){++refreshes;}
void focus_visible_window(){focus=0;dirty=true;}
void focus_window(int id){focus=id;windows[id].hidden=false;dirty=true;}
void fit(Window&){}
int window_at_pointer(){for(int id:{settings_window,book_window,tuey_window,console_window}){const auto& w=windows[id];if(w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h))return id;}return -1;}
std::vector<int> launched;
void launch(int id){launched.push_back(id);menu=false;}
void rw_launch(){}void tm_launch(){}const uint8_t* taskman_icon(){static uint8_t p[1024];return p;}bool remote_context(){return false;}
void my_programs(){}bool code_open(const char*){return true;}
void web_launch(){}
bool spp_use(){return false;}bool spp_page(){return false;}void spp_open(){}void spp_paint(const Window&){}void spp_click(const Window&){}void spp_key(char){}void spp_wheel(int){}
void lan_launch(){}
void calc_launch(){}
void calc_launch_program(){calc_launch();}void pw_launch(){}
void solitaire_launch(){}void blackjack_launch(){}void bowling_launch(){}void hearts_launch(){}void flight_launch(){}
void restore_pointer(){}
void present_pointer(){}
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
bool print_busy(){return false;}bool print_room(){return !print_busy();}void print_start(){}void print_sheet(){}   // kernel/print.inc is not part of this test
#include "ruth.hpp"
#include "../kernel/book.inc"
#include "../kernel/settings.inc"
#include "../kernel/start_menu.inc"
void desktop_power(bool){}void desktop_logout(){}
std::string console_typed;
void conp_key(char c){console_typed+=c;}
const char* const navigator_title="Files";
#include "../kernel/context_menu.inc"
void studio_right_click(){}
inline void navigate(const char*){}
inline void eject_drive(){}
inline void format_ask(){}
inline bool drive_can_eject(){return true;}
namespace optical{inline bool eject(){return true;}}
#include "../kernel/context_actions.inc"
bool web_context(const Window&){return false;}   // the Browser has its own test (tests/web_gui.cpp)
void web_context_run(int){}
bool lan_context(const Window&){return false;}
void lan_context_run(int){}
int console_control_pressed=-1,control_window=2;   // kernel/desktop.inc owns these
}
using namespace gui;
// ---------------------------------------------------------------------------
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
static std::string shots_dir;
static void shot(const char* name){
 std::string path=shots_dir+"/"+name+".ppm";FILE* f=fopen(path.c_str(),"wb");
 fprintf(f,"P6\n%d %d\n255\n",width,height);
 for(int i=0;i<width*height;++i){uint32_t p=buffer[i];fputc((p>>16)&255,f);fputc((p>>8)&255,f);fputc(p&255,f);}
 fclose(f);
}
static void setup_framebuffer(){
 canvas.address=buffer;canvas.pitch=uint64_t(width)*4;canvas.width=uint64_t(width);canvas.height=uint64_t(height);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;
 screen_fb=canvas;screen_fb.address=screen_buffer;screen=&screen_fb;fb=screen;
}
static void repaint(){
 fb=&canvas;box(0,0,width,height,desktop_color());
 for(int id:{tuey_window,book_window}){const auto& w=windows[id];if(!w.open||w.hidden||focus==id)continue;if(id==tuey_window){paint_tuey_frame(w);paint_tuey(w);}else{paint_book_frame(w);paint_book(w);}}
 { const auto& w=windows[focus];if(w.open&&!w.hidden){if(focus==tuey_window){paint_tuey_frame(w);paint_tuey(w);}else if(focus==book_window){paint_book_frame(w);paint_book(w);}}}
 box(0,height-panel,width,panel,0x29353f);
 paint_ctx();fb=screen;dirty=false;
}
static std::string doc(){return std::string(reinterpret_cast<const char*>(tdoc.text),tdoc.len);}
static std::string cell(int r,int c){char b[400];const uint32_t n=bsheet.display(uint32_t(r),uint32_t(c),b);return std::string(b,n);}
static std::string cell_in(int r,int c){const book::Cell* x=bsheet.at(uint32_t(r),uint32_t(c));return x?std::string(x->in,x->in_len):"";}
static void tkey(char c,bool ctrl=false,bool shift=false){key_ctrl=ctrl;key_shift=shift;tuey_key(c);key_ctrl=key_shift=false;}
static void ttype(const std::string& s){for(char c:s)tkey(c);}
static void bkey(char c,bool ctrl=false,bool shift=false){key_ctrl=ctrl;key_shift=shift;book_key(c);key_ctrl=key_shift=false;}
static void btype(const std::string& s){for(char c:s)bkey(c);}
static void cell_xy(int r,int c,int& x,int& y){const BkView v=bk_view(windows[book_window]);x=bk_col_x(v,c)+6;y=bk_row_y(v,r)+6;}
static int item_index(const char* label){for(int i=0;i<ctx.count;++i)if(std::string(ctx.items[i].label)==label)return i;return -1;}
static void click_item(const char* label){const int i=item_index(label);CHECK(i>=0);pointer_x=ctx.x+30;pointer_y=ctx.y+ctx_item_y(i)+10;CHECK(ctx_item_at()==i);ctx_run(i);}
static bool on_screen(){return ctx.x>=0&&ctx.y>=0&&ctx.x+ctx.w<=width&&ctx.y+ctx.h<=height-panel;}
static std::vector<uint8_t> disk(jfs::disk_blocks*jfs::block_size);
static bool dread(void*,uint64_t b,void*o){if(b>=jfs::disk_blocks)return false;memcpy(o,disk.data()+b*4096,4096);return true;}
static bool dwrite(void*,uint64_t b,const void*i){if(b>=jfs::disk_blocks)return false;memcpy(disk.data()+b*4096,i,4096);return true;}
static bool dflush(void*){return true;}

int main(int argc,char**argv){
 shots_dir=argc>1?argv[1]:".";
 setup_framebuffer();
 CHECK(filesystem.format_blank({nullptr,dread,dwrite,dflush}));
 fake_second=1790000000;
 windows[tuey_window]={20,20,640,460,0,0,0,0};windows[book_window]={360,200,640,500,0,0,0,0};
 tuey_launch();CHECK(windows[tuey_window].open&&focus==tuey_window);
 // ---- TUEY 64 to Bookkeeper -----------------------------------------------------------------------------
 ttype("Rent\t1200\nFood\t$350.25\nTax rate\t7.5%\n");
 tkey('a',true);tkey('c',true);
 CHECK(clip_owner==tuey_window&&std::string(clip_text,clip_text_len)=="Rent\t1200\nFood\t$350.25\nTax rate\t7.5%\n");
 book_launch();CHECK(focus==book_window);
 bkey('v',true);
 CHECK(cell(0,0)=="Rent"&&cell(0,1)=="1200"&&cell(1,1)=="$350.25"&&cell(2,0)=="Tax rate"&&cell(2,1)=="7.5%"&&cell_in(2,1)=="0.075");
 CHECK(bk.ar==0&&bk.ac==0&&bk.er==2&&bk.ec==1);                             // the pasted block is selected
 bkey('z',true);CHECK(cell(0,0)=="");bkey('z',true);                         // one undo step
 bkey('v',true);
 // ---- Bookkeeper to TUEY 64: values, as tab-separated lines ------------------------------------------------
 { int x,y;cell_xy(3,1,x,y);(void)x;(void)y;}
 bk.ar=bk.er=3;bk.ac=bk.ec=1;btype("=SUM(B1:B2)\n");CHECK(cell(3,1)=="1550.25");
 bk.ar=0;bk.ac=0;bk.er=3;bk.ec=1;bkey('c',true);
 CHECK(clip_owner==book_window&&std::string(clip_text,clip_text_len)=="Rent\t1200\nFood\t$350.25\nTax rate\t7.5%\n\t1550.25\n");
 // inside Bookkeeper its own copy still pastes formulas
 bk.ar=bk.er=10;bk.ac=bk.ec=0;bkey('v',true);CHECK(cell_in(13,1)=="=SUM(B11:B12)"&&cell(13,1)=="1550.25");
 tuey_launch();tkey(6,true);                                                // Ctrl+End
 const uint32_t before=tdoc.len;tkey('v',true);
 CHECK(doc().substr(before)=="Rent\t1200\nFood\t$350.25\nTax rate\t7.5%\n\t1550.25\n");
 // TUEY's own copy keeps its styles; after another program copies, TUEY pastes plain text
 tkey(5,true);tkey(4,false,true);tkey(4,false,true);tkey(4,false,true);tkey(4,false,true);tkey('b',true);  // bold "Rent"
 CHECK(tdoc.attr[0]&tuey::st_bold);
 tkey('c',true);tkey(6,true);tkey('v',true);CHECK((tdoc.attr[tdoc.len-1]&tuey::st_bold)&&doc().substr(doc().size()-4)=="Rent");
 book_launch();bk.ar=bk.er=0;bk.ac=bk.ec=0;bkey('c',true);
 tuey_launch();tkey(6,true);tkey('v',true);CHECK(doc().substr(doc().size()-9)=="RentRent\n");   // the text Bookkeeper copied, in the style at the caret
 // Ctrl+V while typing in a cell takes the first line, tabs as spaces
 {const char* t="two words\tand more\nsecond";clip_put(-1,t,uint32_t(strlen(t)));}
 book_launch();bk.ar=bk.er=20;bk.ac=bk.ec=0;btype("x ");bkey('v',true);bkey('\n');CHECK(cell(20,0)=="x two words and more");
 // a paste from outside gives a note, and Paste is offered when only the desktop has text
 CHECK(bk_enabled(BC_PASTE));
 // ---- right-click menus ----------------------------------------------------------------------------------------
 // Bookkeeper: on a cell outside the selection, it selects that cell first
 bk.ar=bk.er=0;bk.ac=bk.ec=0;bk.top=bk.left=0;
 { int x,y;cell_xy(2,1,x,y);pointer_x=x;pointer_y=y;}
 CHECK(open_context_menu()&&ctx.owner==CTX_BOOK&&focus==book_window&&bk.ar==2&&bk.ac==1&&bk.er==2&&bk.ec==1);
 CHECK(on_screen()&&ctx.items[item_index("Paste")].enabled&&!ctx.items[item_index("Bar Chart of Selection")].enabled);
 ctx.hot=item_index("Copy");repaint();shot("01-bookkeeper-menu");
 click_item("Copy");CHECK(!ctx_open()&&std::string(clip_text,clip_text_len)=="7.5%\n");
 // inside a larger selection it keeps the selection
 bk.ar=0;bk.ac=0;bk.er=2;bk.ec=1;{int x,y;cell_xy(1,1,x,y);pointer_x=x;pointer_y=y;}
 CHECK(open_context_menu()&&bk.er==2&&bk.ec==1&&ctx.items[item_index("Bar Chart of Selection")].enabled);
 click_item("Bold");CHECK(bsheet.fmt_at(1,1).flags&book::FL_BOLD);
 // a column header selects the column
 { const BkView v=bk_view(windows[book_window]);pointer_x=bk_col_x(v,3)+10;pointer_y=v.gy+6;}
 CHECK(open_context_menu()&&bk.ac==3&&bk.ar==0&&bk.er==int(book::max_rows)-1);ctx_key(27);CHECK(!ctx_open());
 // 0.28.0: right-click a column header, then Column Width...: type the width
 { const BkView v=bk_view(windows[book_window]);pointer_x=bk_col_x(v,5)+10;pointer_y=v.gy+6;}
 CHECK(open_context_menu()&&bk.ac==5&&item_index("Column Width...")>=0&&item_index("AutoFit Column Width")>=0&&item_index("Copy Format")>=0);
 CHECK(!ctx.items[item_index("Paste Format")].enabled||bk_fmt_rows>0);
 repaint();shot("05-header-menu");CHECK(on_screen());
 click_item("Column Width...");CHECK(bk.modal==BkModal::ColWidth&&bk.width_c1==5&&bk.width_c2==5);
 bkey('1');bkey('3');bkey('0');bkey('\n');CHECK(bk.modal==BkModal::None&&bsheet.width[5]==130&&bsheet.width[4]==book::default_width);
 // Copy Format from the menu, then Paste Format on another cell
 { int x,y;cell_xy(1,1,x,y);pointer_x=x;pointer_y=y;}CHECK(open_context_menu());click_item("Copy Format");CHECK(bk.painting);bkey(27);
 { int x,y;cell_xy(6,2,x,y);pointer_x=x;pointer_y=y;}CHECK(open_context_menu());CHECK(item_index("Paste Format")>=0&&ctx.items[item_index("Paste Format")].enabled);
 click_item("Paste Format");CHECK(bsheet.fmt_at(6,2).flags&book::FL_BOLD);
 // the keys: down skips separators and greyed items, Enter runs
 { int x,y;cell_xy(5,5,x,y);pointer_x=x;pointer_y=y;}
 CHECK(open_context_menu());ctx_key(2);CHECK(ctx.hot==item_index("Cut"));ctx_key(2);ctx_key(2);ctx_key(2);CHECK(ctx.hot==item_index("Clear Contents"));
 ctx_key(2);CHECK(ctx.hot==item_index("Insert Function..."));ctx_key('\n');CHECK(!ctx_open()&&bk.modal==BkModal::Function);bkey(27);
 // a page tab
 bk_page_command(BC_PAGE_NEW);bk_show_page(0);
 { const BkTabs t=bk_tabs_geometry(windows[book_window]);int x=t.first_x;x+=bk_tab_w(0)+2+10;pointer_x=x;pointer_y=t.y+10;}
 CHECK(open_context_menu()&&bsheet.cur==1&&item_index("Rename Page...")>=0);
 repaint();shot("02-page-tab-menu");CHECK(on_screen());
 click_item("Move Page Left");CHECK(bsheet.cur==0&&std::string(bsheet.pages.name[0])=="Page2");
 // a chart
 bk_show_page(1);bk.ar=0;bk.ac=0;bk.er=1;bk.ec=1;bk_command(BC_BAR);CHECK(bk.chart_sel>=0);
 { const BkView v=bk_view(windows[book_window]);const TuRect cr=bk_chart_rect(v,bsheet.charts[bk.chart_sel]);pointer_x=cr.x+20;pointer_y=cr.y+20;}
 bk.chart_sel=-1;CHECK(open_context_menu()&&bk.chart_sel>=0&&item_index("Delete Chart")>=0&&item_index("Cut")<0);
 click_item("Line Chart");CHECK(bsheet.charts[bk.chart_sel].type==book::CHART_LINE);
 { const BkView v=bk_view(windows[book_window]);const TuRect cr=bk_chart_rect(v,bsheet.charts[bk.chart_sel]);pointer_x=cr.x+20;pointer_y=cr.y+20;}
 CHECK(open_context_menu());click_item("Delete Chart");int used=0;for(auto& c:bsheet.charts)used+=c.used;CHECK(used==0);
 // TUEY 64: outside the selection the caret moves there; Paste works from the menu
 tuey_launch();tkey(5,true);tkey(4,false,true);tkey(4,false,true);                    // "Re" selected
 { const TuView v=tu_view_of(windows[tuey_window]);pointer_x=v.paper_x+40;pointer_y=v.paper_y+60;}
 CHECK(open_context_menu()&&ctx.owner==CTX_TUEY);
 CHECK(!tdoc.has_selection()&&!ctx.items[item_index("Copy")].enabled&&ctx.items[item_index("Paste")].enabled);
 ctx.hot=item_index("Paste");repaint();shot("03-tuey-menu");CHECK(on_screen());
 const uint32_t n0=tdoc.len;click_item("Paste");CHECK(tdoc.len==n0+5);
 tkey(5,true);tkey(4,false,true);tkey(4,false,true);
 { const TuView v=tu_view_of(windows[tuey_window]);pointer_x=v.paper_x+6;pointer_y=v.paper_y+16;}   // on the selection
 CHECK(open_context_menu()&&tdoc.has_selection()&&ctx.items[item_index("Copy")].enabled);
 click_item("Copy");CHECK(std::string(clip_text,clip_text_len)=="Re");
 { const TuView v=tu_view_of(windows[tuey_window]);pointer_x=v.paper_x+6;pointer_y=v.paper_y+16;}
 CHECK(open_context_menu());click_item("Select All");CHECK(tdoc.lo()==0&&tdoc.hi()==tdoc.len);
 // 0.28.3: Find, Replace, Undo and Redo are in the menu, and clicking Find opens the Find bar
 { const TuView v=tu_view_of(windows[tuey_window]);pointer_x=v.paper_x+6;pointer_y=v.paper_y+16;}
 CHECK(open_context_menu()&&item_index("Find...")>=0&&item_index("Replace...")>=0&&item_index("Undo")>=0&&item_index("Redo")>=0);
 tf=TuFind{};click_item("Find...");CHECK(tf.open&&!tf.replace_row&&tf.focus==1);
 { const TuView v=tu_view_of(windows[tuey_window]);pointer_x=v.paper_x+6;pointer_y=v.paper_y+16;}
 CHECK(open_context_menu());click_item("Replace...");CHECK(tf.open&&tf.replace_row);tf=TuFind{};
 // the title bar has no menu; the desktop has one
 pointer_x=windows[tuey_window].x+100;pointer_y=windows[tuey_window].y+10;CHECK(!open_context_menu());
 pointer_x=width-10;pointer_y=100;CHECK(open_context_menu()&&ctx.owner==CTX_DESKTOP);
 repaint();shot("04-desktop-menu");CHECK(on_screen()&&ctx.x+ctx.w<=width);         // kept on the screen at the edge
 click_item("Desktop Background...");CHECK(windows[settings_window].open&&cp.page==CP_DESKTOP);
 pointer_x=width-10;pointer_y=100;CHECK(open_context_menu());launched.clear();click_item("Files");CHECK(launched.size()==1&&launched[0]==0);
 // the Console: Paste types the first line of the clipboard
 windows[console_window]={100,100,500,300,0,0,0,0,true,false,false};windows[tuey_window].open=false;windows[book_window].open=false;windows[settings_window].open=false;
 {const char* t="DIR /W\tC:\\\nsecond line";clip_put(-1,t,uint32_t(strlen(t)));}pointer_x=300;pointer_y=250;
 CHECK(open_context_menu()&&ctx.owner==CTX_CONSOLE);click_item("Paste");CHECK(console_typed=="DIR /W C:\\");
 clip_text_len=0;pointer_x=300;pointer_y=250;CHECK(open_context_menu()&&!ctx.items[0].enabled);click_item("Paste");CHECK(console_typed=="DIR /W C:\\");
 // a right-click on the taskbar offers the Task Manager (0.101.0)
 pointer_y=height-10;CHECK(open_context_menu()&&ctx_open()&&ctx.items[0].cmd==DC_TASKS);
 printf("Clipboard and right-click tests passed: %u checks\n",checks);
 return 0;
}
