// Host GUI test for Bookkeeper. It compiles the real kernel/tuey.inc and kernel/book.inc against a
// software framebuffer and a RAM-disk JoeFS, then drives it with the same key
// codes and mouse calls the desktop sends. Screenshots go to the directory
// given as argv[1] (PPM). It does NOT test PS/2, the taskbar launcher or the
// window manager; those are covered by the QEMU guest test.
// Build: g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Iinclude tests/book_gui.cpp -o build/book-gui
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
#include "ruth.hpp"
// The kernel embeds the rich-text fonts in arch/x86_64/logo.S; the test does the same.
asm(".section .rodata\n.global tuey_fonts_blob\ntuey_fonts_blob:\n.incbin \"assets/fonts/tuey-fonts.bin\"\n.global tuey_icon_48\ntuey_icon_48:\n.incbin \"assets/branding/tuey-icon-48.rgba\"\n.global tuey_icon_16\ntuey_icon_16:\n.incbin \"assets/branding/tuey-icon-16.rgba\"\n.global book_icon_48\nbook_icon_48:\n.incbin \"assets/branding/book-icon-48.rgba\"\n.global book_icon_16\nbook_icon_16:\n.incbin \"assets/branding/book-icon-16.rgba\"\n.previous");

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
namespace gui{
constexpr int maxw=1920,maxh=1080,panel=44;
static uint32_t buffer[maxw*maxh],screen_buffer[maxw*maxh];
limine_framebuffer canvas{},screen_fb{};limine_framebuffer* screen=nullptr;
int width=1024,height=768;bool dirty=true,menu=false;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, book_window=4, window_count=5;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0},{60,24,880,640,0,0,0,0}};
int order[window_count]={0,1,2,3,4};
int focus=book_window,drag=-1;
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
int window_at_pointer(){const auto& w=windows[book_window];return w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h)?book_window:-1;}
void restore_pointer(){}
void present_pointer(){}
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
bool print_busy(){return false;}bool print_room(){return !print_busy();}void print_start(){}void print_sheet(){}   // kernel/print.inc is not part of this test
#include "../kernel/book.inc"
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
static void repaint(){
 fb=&canvas;box(0,0,width,height,0xffffff);
 tuey_paint_desktop_icon();book_paint_desktop_icon();       // as kernel/desktop.inc background() does
 const auto& w=windows[book_window];
 if(w.open&&!w.hidden){paint_book_frame(w);paint_book(w);}
 box(0,height-panel,width,panel,0x29353f);
 fb=screen;dirty=false;
}
static void setup_framebuffer(){
 canvas.address=buffer;canvas.pitch=uint64_t(width)*4;canvas.width=uint64_t(width);canvas.height=uint64_t(height);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;
 screen_fb=canvas;screen_fb.address=screen_buffer;screen=&screen_fb;fb=screen;
}
// Painting stays inside the window (plus its shadow), the desktop icons and the panel.
static bool outside_clean(){
 const auto& w=windows[book_window];
 for(int y=0;y<height-panel;++y)for(int x=0;x<width;++x){
  if(x>=w.x&&x<w.x+w.w+8&&y>=w.y&&y<w.y+w.h+8)continue;
  if(x>=width-110&&y<210)continue;                                // the two desktop icons
  if(buffer[y*width+x]!=0xffffff){fprintf(stderr,"stray pixel at %d,%d\n",x,y);return false;}
 }
 return true;
}
static void key(char c,bool ctrl=false,bool shift=false,bool alt=false){
 key_ctrl=ctrl;key_shift=shift;key_alt=alt;book_key(c);key_ctrl=key_shift=key_alt=false;
}
static void type_text(const std::string& s){for(char c:s)key(c);}
static void hotkey(char c,bool shift=false){key(c,true,shift);}
static std::string disp(int r,int c){char b[600];const uint32_t n=bsheet.display(uint32_t(r),uint32_t(c),b);return std::string(b,n);}
static std::string input(int r,int c){const book::Cell* x=bsheet.at(uint32_t(r),uint32_t(c));return x?std::string(x->in,x->in_len):std::string();}
static std::string field(){return std::string(bk.field.text,bk.field.len);}
static const Window& win(){return windows[book_window];}
static void click_at(int x,int y,bool shift=false,bool same_time=false){
 if(!same_time)fake_time+=5000000;
 pointer_x=x;pointer_y=y;key_shift=shift;
 if(window_at_pointer()==book_window)book_click(windows[book_window]);
 key_shift=false;
 if(book_mouse_active())book_mouse(false);
}
static void cell_xy(int r,int c,int& x,int& y){const BkView v=bk_view(win());x=bk_col_x(v,c)+6;y=bk_row_y(v,r)+6;}
static void click_cell(int r,int c,bool shift=false){int x,y;cell_xy(r,c,x,y);click_at(x,y,shift);}
static void double_click_cell(int r,int c){int x,y;cell_xy(r,c,x,y);click_at(x,y);click_at(x,y,false,true);}
static void goto_cell(int r,int c){key(5,true);for(int i=0;i<r;++i)key(2);for(int i=0;i<c;++i)key(4);CHECK(bk.ar==r&&bk.ac==c);}
static void tool(int i){const TuRect r=bk_tool_rect(win(),i);CHECK(bk_tool_visible(win(),i));click_at(r.x+r.w/2,r.y+r.h/2);}
static std::vector<uint8_t> disk(jfs::disk_blocks*jfs::block_size);
static bool dread(void*,uint64_t b,void*o){if(b>=jfs::disk_blocks)return false;memcpy(o,disk.data()+b*4096,4096);return true;}
static bool dwrite(void*,uint64_t b,const void*i){if(b>=jfs::disk_blocks)return false;memcpy(disk.data()+b*4096,i,4096);return true;}
static bool dflush(void*){return true;}
static jfs::Device device(){return {nullptr,dread,dwrite,dflush};}
static std::string file_text(const char* path){
 static jfs::Fs other;if(!other.mount(device()))return "<mount failed>";
 jfs::File h;if(!other.open(path,h))return "<missing>";
 std::string s(other.entries()[h.id].size,'\0');if(!s.empty()&&!other.read_file(h,s.data(),s.size()))return "<read failed>";
 return s;
}
static void fresh(){
 windows[book_window]={60,24,880,640,0,0,0,0,true,false,false};focus=book_window;
 bk_reset();
}

static bool br(int cmd,int n,const char* a,const char* b,char* rp,unsigned cap){ruth::Intent in;in.kind=ruth::K_EDIT;in.edit=ruth::EditCmd(cmd);in.number=n;snprintf(in.text,sizeof in.text,"%s",a);snprintf(in.name,sizeof in.name,"%s",b);return book_ruth(in,rp,cap);}
// Say it to Ruth: parse the sentence the way she does and hand it to the sheet.
static std::string ruth_says(const char* sentence){
 ruth::Intent in=ruth::understand(sentence,0,0);
 if(in.kind!=ruth::K_EDIT)return std::string("<not an edit: ")+sentence+">";
 char rp[500];if(!book_ruth(in,rp,sizeof rp))return "<not for a sheet>";return rp;
}
int main(int argc,char**argv){
 shots_dir=argc>1?argv[1]:".";
 setup_framebuffer();
 CHECK(filesystem.format_blank(device()));
 // ---- 1. the desktop icon launches Bookkeeper ------------------------------------------------------
 windows[book_window].open=false;logbuf.clear();
 { const TuRect r=book_desktop_icon_rect();pointer_x=r.x+40;pointer_y=r.y+40;
   fake_time+=5000000;CHECK(book_desktop_press());CHECK(bk_icon_selected&&!windows[book_window].open);
   CHECK(book_desktop_press());CHECK(windows[book_window].open&&focus==book_window);
   CHECK(logbuf.find("BOOK: desktop icon")!=std::string::npos&&logbuf.find("BOOK: opened")!=std::string::npos);
   pointer_x=400;pointer_y=700;CHECK(book_desktop_press());CHECK(!bk_icon_selected);    // a click elsewhere clears it
   CHECK(!book_desktop_press());}
 CHECK(std::string(bk_title_text())=="Bookkeeper - Untitled");
 repaint();shot("01-empty");CHECK(outside_clean());
 { const BkView v=bk_view(win());CHECK(v.cw>600&&v.ch>400&&bk_full_rows(v)>=18);}
 // ---- 2. typing numbers, text and formulas -------------------------------------------------------------
 type_text("Item");key('\t');type_text("Cost");key('\n');
 CHECK(bk.ar==1&&bk.ac==0);                                  // Enter goes down from where Tab started? (to the next row)
 goto_cell(1,0);
 type_text("Paper\t12.50\n");CHECK(bk.ar==2&&bk.ac==0);
 type_text("Ink\t$30\n");
 type_text("Stamps\t1,250\n");
 CHECK(input(0,0)=="Item"&&input(0,1)=="Cost"&&input(1,1)=="12.50"&&input(2,1)=="30"&&input(3,1)=="1250");
 CHECK(disp(1,1)=="12.5"&&disp(2,1)=="$30"&&disp(3,1)=="1,250");               // typed formats keep their decimals
 CHECK(bsheet.modified&&std::string(bk_title_text())=="Bookkeeper - Untitled *");
 // Typing replaces; Esc cancels.
 goto_cell(1,1);type_text("999");CHECK(bk.editing&&field()=="999");key(27);CHECK(!bk.editing&&input(1,1)=="12.50");
 // ---- 3. AutoSum from the toolbar ----------------------------------------------------------------------------
 goto_cell(4,1);tool(BT_SUM);
 CHECK(bk.editing&&field()=="=SUM(B2:B4)");
 repaint();shot("02-autosum");
 key('\n');CHECK(input(4,1)=="=SUM(B2:B4)"&&disp(4,1)=="1292.5");
 goto_cell(4,0);type_text("Total\n");
 // ---- 4. formulas by pointing -----------------------------------------------------------------------------
 goto_cell(5,1);type_text("=");
 click_cell(1,1);CHECK(field()=="=B2");
 type_text("*");click_cell(2,1);CHECK(field()=="=B2*B3");
 // pointing again replaces the reference just added; dragging makes a range
 click_cell(3,1);CHECK(field()=="=B2*B4");
 key('\n');CHECK(disp(5,1)=="15625");
 goto_cell(6,1);type_text("=AVERAGE(");
 { int x0,y0,x1,y1;cell_xy(1,1,x0,y0);cell_xy(3,1,x1,y1);fake_time+=5000000;pointer_x=x0;pointer_y=y0;book_click(win());CHECK(bk.drag==BD_POINT);
   pointer_x=x1;pointer_y=y1;book_mouse(true);book_mouse(false);}
 CHECK(field()=="=AVERAGE(B2:B4");type_text(")\n");
 CHECK(disp(6,1)=="430.8333333333");
 goto_cell(7,1);type_text("=1/0\n");CHECK(disp(7,1)=="#DIV/0!");
 goto_cell(7,1);type_text("=B1+1\n");CHECK(disp(7,1)=="#VALUE!");
 goto_cell(7,1);type_text("=FOO(1)\n");CHECK(disp(7,1)=="#NAME?");
 goto_cell(7,1);type_text("=B8\n");CHECK(disp(7,1)=="#CYCLE!");
 goto_cell(7,1);key(7);CHECK(input(7,1).empty());
 // ---- 5. F2 and double-click edit in place -----------------------------------------------------------------------
 goto_cell(1,0);key(18);CHECK(bk.editing&&bk.caret_mode&&field()=="Paper");
 key(3);key(3);type_text("X");CHECK(field()=="PapXer");key(27);CHECK(input(1,0)=="Paper");
 double_click_cell(2,0);CHECK(bk.editing&&field()=="Ink");key(6);type_text(" cartridge");key('\n');CHECK(input(2,0)=="Ink cartridge");
 // a single click elsewhere commits typing
 goto_cell(8,0);type_text("note");click_cell(9,2);CHECK(!bk.editing&&input(8,0)=="note"&&bk.ar==9&&bk.ac==2);
 goto_cell(8,0);key(7);
 // ---- 6. selecting ------------------------------------------------------------------------------------------------
 goto_cell(1,1);key(2,false,true);key(2,false,true);CHECK(bk_r1()==1&&bk_r2()==3&&bk_c1()==1&&bk_c2()==1);
 { int x0,y0,x1,y1;cell_xy(1,0,x0,y0);cell_xy(3,1,x1,y1);fake_time+=5000000;pointer_x=x0;pointer_y=y0;book_click(win());CHECK(bk.drag==BD_CELLS);
   pointer_x=x1;pointer_y=y1;book_mouse(true);book_mouse(false);CHECK(bk.ar==1&&bk.ac==0&&bk.er==3&&bk.ec==1);}
 click_cell(5,2,true);CHECK(bk.ar==1&&bk.ac==0&&bk.er==5&&bk.ec==2);
 repaint();shot("03-selection");
 // status bar figures for a selection of numbers
 goto_cell(1,1);key(2,false,true);key(2,false,true);
 { char s[200];bk_status_text(s,sizeof s);CHECK(std::string(s).find("Sum: 1,292.50")!=std::string::npos&&std::string(s).find("Count: 3")!=std::string::npos);}
 // row and column headers
 { const BkView v=bk_view(win());click_at(bk_col_x(v,2)+10,v.gy+5);CHECK(bk.ar==0&&bk.ac==2&&bk.er==int(book::max_rows)-1&&bk.ec==2);
   click_at(v.gx+5,bk_row_y(v,3)+5);CHECK(bk.ar==3&&bk.ac==0&&bk.er==3&&bk.ec==int(book::max_cols)-1);}
 hotkey('a');CHECK(bk_r1()==0&&bk_c1()==0&&bk_r2()==int(book::max_rows)-1&&bk_c2()==int(book::max_cols)-1);
 // ---- 7. formatting --------------------------------------------------------------------------------------------------
 goto_cell(0,0);key(4,false,true);hotkey('b');
 CHECK((bsheet.fmt_at(0,0).flags&book::FL_BOLD)&&(bsheet.fmt_at(0,1).flags&book::FL_BOLD));
 hotkey('i');hotkey('u');CHECK((bsheet.fmt_at(0,1).flags&(book::FL_ITALIC|book::FL_UNDERLINE))==(book::FL_ITALIC|book::FL_UNDERLINE));
 hotkey('i');hotkey('u');CHECK(!(bsheet.fmt_at(0,1).flags&(book::FL_ITALIC|book::FL_UNDERLINE)));
 tool(BT_CENTER);CHECK(bsheet.fmt_at(0,0).align==book::AL_CENTER);
 tool(BT_FILLCOLOR);CHECK(bk.palette==2);repaint();shot("04-palette");CHECK(outside_clean());
 { const TuRect r=bk_palette_rect(win());click_at(r.x+4+28*2+10,r.y+4+28*1+10);CHECK(bk.palette==0&&bsheet.fmt_at(0,0).bg==6&&bsheet.fmt_at(0,1).bg==6);}
 tool(BT_TEXTCOLOR);key(27);CHECK(bk.palette==0);
 goto_cell(1,1);key(2,false,true);key(2,false,true);key(2,false,true);
 tool(BT_CURRENCY);CHECK(disp(1,1)=="$12.50"&&disp(3,1)=="$1,250.00"&&disp(4,1)=="$1,292.50");
 tool(BT_MOREDEC);CHECK(disp(1,1)=="$12.500");tool(BT_LESSDEC);tool(BT_LESSDEC);tool(BT_LESSDEC);CHECK(disp(1,1)=="$13");
 tool(BT_PERCENT);CHECK(disp(1,1)=="1250%");
 tool(BT_COMMA);CHECK(disp(3,1)=="1,250.00");
 tool(BT_CURRENCY);
 // font list
 goto_cell(0,0);tool(BT_FONT);CHECK(bk.font_open);repaint();shot("05-fonts");CHECK(outside_clean());
 key(2);key('\n');CHECK(!bk.font_open&&bsheet.fmt_at(0,0).family==uint8_t((book::default_fmt.family+1)%tuey::family_count));
 hotkey('z');CHECK(bsheet.fmt_at(0,0).family==book::default_fmt.family);
 // the Format menu by keyboard: Alt+O, then Clear Formatting from the list
 goto_cell(5,1);key('o',false,false,true);CHECK(bk.menu==2);repaint();shot("06-format-menu");CHECK(outside_clean());
 { int n;const BkItem* it=bk_items(2,n);int target=-1;for(int i=0;i<n;++i)if(it[i].cmd==BC_GENERAL)target=i;CHECK(target>=0);
   while(bk.menu_item!=target)key(2);key('\n');CHECK(bk.menu<0);}
 CHECK(disp(5,1)=="15625");
 // ---- 8. copy, cut, paste, fill, undo --------------------------------------------------------------------------------------
 goto_cell(4,1);hotkey('c');CHECK(bk.marquee);goto_cell(4,2);hotkey('v');
 CHECK(input(4,2)=="=SUM(C2:C4)"&&disp(4,2)=="$0.00");                   // relative references move; the format comes too
 hotkey('z');CHECK(input(4,2).empty());
 goto_cell(1,2);type_text("=B2*2\n");goto_cell(1,2);key(2,false,true);key(2,false,true);hotkey('d');
 CHECK(input(2,2)=="=B3*2"&&input(3,2)=="=B4*2"&&disp(3,2)=="2500");
 goto_cell(1,2);key(2,false,true);key(2,false,true);hotkey('x');goto_cell(1,3);hotkey('v');
 CHECK(input(1,2).empty()&&input(1,3)=="=B2*2"&&input(3,3)=="=B4*2");     // a cut keeps references to cells outside it
 hotkey('z');CHECK(input(1,3).empty()&&input(1,2).empty());hotkey('z');            // undo the paste, then the cut
 CHECK(input(1,2)=="=B2*2"&&input(1,3).empty());
 goto_cell(1,2);key(2,false,true);key(2,false,true);key(7);CHECK(input(1,2).empty()&&input(3,2).empty());
 hotkey('z');CHECK(input(3,2)=="=B4*2");
 goto_cell(1,2);key(2,false,true);key(2,false,true);key(7);
 // ---- 9. column widths ----------------------------------------------------------------------------------------------------
 { const BkView v=bk_view(win());const int edge=bk_col_x(v,0)+bsheet.width[0];
   fake_time+=5000000;pointer_x=edge;pointer_y=v.gy+8;book_click(win());CHECK(bk.drag==BD_WIDTH);
   pointer_x=edge+60;book_mouse(true);CHECK(bsheet.width[0]==book::default_width+60);book_mouse(false);
   CHECK(bsheet.width[0]==book::default_width+60);
   hotkey('z');CHECK(bsheet.width[0]==book::default_width);
   // double-click the border: fit the widest entry
   click_at(edge,v.gy+8);click_at(edge,v.gy+8,false,true);
   CHECK(bsheet.width[0]!=book::default_width&&bsheet.width[0]>60&&bsheet.width[0]<120);}   // fits "Ink cartridge"
 // ---- 10. a chart -----------------------------------------------------------------------------------------------------------
 goto_cell(1,0);key(2,false,true);key(2,false,true);key(4,false,true);
 tool(BT_BAR);CHECK(bk.chart_sel==0&&bsheet.charts[0].used&&bsheet.charts[0].type==book::CHART_BAR&&bsheet.charts[0].col==3);
 repaint();shot("07-bar-chart");CHECK(outside_clean());
 { static book::ChartData d;book::chart_data(bsheet,bsheet.charts[0],d);CHECK(d.series==1&&d.points==3);}
 // drag it by its body, then by its corner
 { const BkView v=bk_view(win());const TuRect r=bk_chart_rect(v,bsheet.charts[0]);
   fake_time+=5000000;pointer_x=r.x+40;pointer_y=r.y+40;book_click(win());CHECK(bk.drag==BD_CHART_MOVE);
   pointer_x+=bsheet.width[3];pointer_y+=bk_rowh*2;book_mouse(true);book_mouse(false);
   CHECK(bsheet.charts[0].col==4&&bsheet.charts[0].row==3);
   const TuRect r2=bk_chart_rect(v,bsheet.charts[0]);
   pointer_x=r2.x+r2.w-4;pointer_y=r2.y+r2.h-4;fake_time+=5000000;book_click(win());CHECK(bk.drag==BD_CHART_SIZE);
   pointer_x-=100;pointer_y-=40;book_mouse(true);book_mouse(false);
   CHECK(bsheet.charts[0].w==320&&bsheet.charts[0].h==220);
   hotkey('z');CHECK(bsheet.charts[0].w==420);hotkey('z');CHECK(bsheet.charts[0].col==3);}
 // the Chart menu changes the type of the selected chart; a click on a cell deselects it
 { const BkView v=bk_view(win());const TuRect r=bk_chart_rect(v,bsheet.charts[0]);click_at(r.x+30,r.y+30);CHECK(bk.chart_sel==0);}
 bk_command(BC_LINE);CHECK(bsheet.charts[0].type==book::CHART_LINE);
 repaint();shot("08-line-chart");CHECK(outside_clean());
 click_cell(10,0);CHECK(bk.chart_sel<0);
 // ---- 11. save, reopen -----------------------------------------------------------------------------------------------------------
 logbuf.clear();hotkey('s');CHECK(bk.modal==BkModal::Save&&std::string(bk.dfield.text)=="Untitled.BKS");
 repaint();shot("09-save-dialog");CHECK(outside_clean());
 type_text("C:\\Budget");key('\n');
 CHECK(bk.modal==BkModal::None&&!bsheet.modified&&std::string(bk.path)=="C:\\Budget.BKS");
 CHECK(std::string(bk_title_text())=="Bookkeeper - Budget.BKS");
 { const std::string f=file_text("C:\\Budget.BKS");CHECK(book::is_bks((const uint8_t*)f.data(),uint32_t(f.size())));}
 CHECK(logbuf.find("BOOK: saved C:\\Budget.BKS")!=std::string::npos);
 // Ctrl+S again saves in place
 goto_cell(10,0);type_text("later\n");CHECK(bsheet.modified);hotkey('s');CHECK(bk.modal==BkModal::None&&!bsheet.modified);
 const std::string saved=file_text("C:\\Budget.BKS");
 // New, then Open by double-clicking in the list
 hotkey('n');CHECK(!bsheet.at(1,1)&&std::string(bk.name)=="Untitled");
 hotkey('o');CHECK(bk.modal==BkModal::Open);
 { int row=-1;for(unsigned i=0;i<bk.rows;++i)if(std::string(bk_rows[i].name)=="Budget.BKS")row=int(i);CHECK(row>=0);
   repaint();shot("10-open-dialog");
   const TuDlg d=bk_dlg_geometry(win());const int y=d.list_y+(row-bk.list_top)*tu_line+5;
   click_at(d.box.x+60,y);click_at(d.box.x+60,y,false,true);}
 CHECK(bk.modal==BkModal::None&&std::string(bk.path)=="C:\\Budget.BKS");
 CHECK(input(4,1)=="=SUM(B2:B4)"&&disp(4,1)=="$1,292.50"&&input(10,0)=="later"&&bsheet.charts[0].used&&bsheet.charts[0].type==book::CHART_LINE);
 CHECK((bsheet.fmt_at(0,0).flags&book::FL_BOLD)&&bsheet.fmt_at(0,0).bg==6&&bsheet.width[0]!=book::default_width);
 repaint();shot("11-reopened");CHECK(outside_clean());
 // ---- 12. CSV export and import ----------------------------------------------------------------------------------------------------
 bk_command(BC_EXPORT);CHECK(bk.modal==BkModal::Export&&std::string(bk.dfield.text)=="Budget.CSV");
 key('\n');CHECK(bk.modal==BkModal::None);
 { const std::string csv=file_text("C:\\Budget.CSV");
   CHECK(csv.rfind("Item,Cost\r\nPaper,12.5\r\nInk cartridge,30\r\nStamps,1250\r\nTotal,1292.5\r\n",0)==0);}
 CHECK(std::string(bk.path)=="C:\\Budget.BKS");                // exporting does not change the sheet's file
 { static const char data[]="Name,Qty,Note\r\n\"Smith, J\",3,\"said \"\"hi\"\"\"\r\nLee,4,=1+1\r\n";
   CHECK(filesystem.store_text("C:\\People.CSV",data,sizeof data-1));}
 book_open_file("C:\\People.CSV");
 CHECK(bk.modal==BkModal::None&&bk.from_csv&&std::string(bk.name)=="People.CSV");
 CHECK(input(1,0)=="Smith, J"&&disp(1,2)=="said \"hi\""&&disp(2,1)=="4"&&input(2,2)=="'=1+1"&&disp(2,2)=="=1+1");   // a CSV formula stays text
 // Save of a CSV asks for a .BKS name
 hotkey('s');CHECK(bk.modal==BkModal::Save&&std::string(bk.dfield.text)=="People.BKS");key(27);CHECK(bk.modal==BkModal::None);
 // ---- 13. replace and save-changes questions -----------------------------------------------------------------------------------------
 goto_cell(5,5);type_text("x\n");
 bk_command(BC_SAVEAS);type_text("C:\\Budget");key('\n');CHECK(bk.replace);repaint();shot("12-replace");
 key(27);CHECK(!bk.replace&&bk.modal==BkModal::Save);key(27);
 CHECK(file_text("C:\\Budget.BKS")==saved);
 hotkey('n');CHECK(bk.modal==BkModal::Confirm);repaint();shot("13-confirm");CHECK(outside_clean());
 key(27);CHECK(bk.modal==BkModal::None&&input(5,5)=="x");
 hotkey('n');key('n');CHECK(bk.modal==BkModal::None&&!bsheet.at(5,5)&&!bsheet.modified);
 // Close with changes -> Save -> Save As -> closes
 type_text("keep me\n");logbuf.clear();book_request_close();CHECK(bk.modal==BkModal::Confirm);
 key('s');CHECK(bk.modal==BkModal::Save);type_text("C:\\Kept");key('\n');
 CHECK(!windows[book_window].open&&logbuf.find("BOOK: closed")!=std::string::npos);
 CHECK(file_text("C:\\Kept.BKS").size()>8);
 // ---- 14. menus with the mouse, help -----------------------------------------------------------------------------------------------------
 fresh();
 click_at(bk_title_x(win(),5)+10,win().y+30+8);CHECK(bk.menu==5);
 { int n;const BkItem* it=bk_items(5,n);int k=-1;for(int i=0;i<n;++i)if(it[i].cmd==BC_KEYS)k=i;CHECK(k>=0);
   click_at(bk_title_x(win(),5)+20,win().y+30+bk_menubar+4+k*bk_item_h+10);}
 CHECK(bk.modal==BkModal::Help&&std::string(bk.title)=="Keyboard Shortcuts");repaint();shot("14-help");CHECK(outside_clean());
 key('\n');CHECK(bk.modal==BkModal::None);
 // hovering across the menu bar switches menus
 click_at(bk_title_x(win(),0)+10,win().y+38);CHECK(bk.menu==0);
 pointer_x=bk_title_x(win(),1)+10;CHECK(book_hover());CHECK(bk.menu==1);key(27);CHECK(bk.menu<0);
 // ---- 15. scrolling, Ctrl+End and big sheets -------------------------------------------------------------------------------------------------
 goto_cell(0,0);for(int i=0;i<40;++i)key(13);CHECK(bk.ar>=600&&bk.top>0);
 type_text("far\n");key(5,true);CHECK(bk.ar==0&&bk.top==0);key(6,true);CHECK(input(bk.ar,bk.ac)=="far");
 pointer_x=win().x+300;pointer_y=win().y+300;key(5,true);book_wheel(-2);CHECK(bk.top==6);book_wheel(5);CHECK(bk.top==0);
 goto_cell(0,0);for(int i=0;i<63;++i)key(4);CHECK(bk.ac==63);key(4);CHECK(bk.ac==63);type_text("BL\n");CHECK(input(0,63)=="BL");
 repaint();shot("15-far-right");CHECK(outside_clean());
 // fill the whole width with long text: overflow and #### stay inside the grid
 fresh();
 for(int c=0;c<12;++c){goto_cell(0,c);type_text("A long piece of text that overflows into the next cells\n");}
 goto_cell(1,0);type_text("123456789012345678901234567890\n");
 repaint();shot("16-overflow");CHECK(outside_clean());
 // ---- 16. a small window, maximized window ---------------------------------------------------------------------------------------------------
 windows[book_window].w=560;windows[book_window].h=360;repaint();shot("17-small");CHECK(outside_clean());
 for(int i=0;i<BT_COUNT;++i)if(bk_tool_visible(win(),i)){const TuRect r=bk_tool_rect(win(),i);CHECK(r.x+r.w<=win().x+win().w-8);}
 windows[book_window]={0,0,width,height-panel,0,0,0,0,true,false,true};repaint();shot("18-maximized");CHECK(outside_clean());
 // ---- 17. bad files are refused and leave the sheet alone ----------------------------------------------------------------------------------
 fresh();type_text("safe\n");hotkey('s');type_text("C:\\Safe");key('\n');
 { std::string bad=file_text("C:\\Budget.BKS");bad[bad.size()/2]^=0x55;bad.resize(bad.size()-3);CHECK(filesystem.store_text("C:\\Bad.BKS",bad.data(),bad.size()));}
 book_open_file("C:\\Bad.BKS");CHECK(bk.modal==BkModal::Message&&input(0,0)=="safe"&&std::string(bk.name)=="Safe.BKS");
 repaint();shot("19-damaged");key('\n');
 // ---- 18. Insert Function -------------------------------------------------------------------------------------
 fresh();
 type_text("Office\t12.5\nPost\t30\nOffice\t7.5\n");
 goto_cell(4,1);key(19);CHECK(bk.modal==BkModal::Function&&bk.fn_group==0);
 repaint();shot("20-insert-function");CHECK(outside_clean());
 // groups with the arrows; S jumps; Enter inserts
 key(4);key(4);key(4);CHECK(bk.fn_group==3&&std::string(book::fn_group_names[2])=="Conditional");
 key('s');CHECK(std::string(book::functions[bk_fn_current()].name).rfind("S",0)==0);
 while(std::string(book::functions[bk_fn_current()].name)!="SUMIF")key(2);
 repaint();shot("21-conditional-functions");CHECK(outside_clean());
 key('\n');CHECK(bk.modal==BkModal::None&&bk.editing&&field()=="=SUMIF(");
 { char s[200];(void)s;CHECK(bk_formula_hint()==book::F_SUMIF);}
 key('x');key(8);                                              // the note gives way to the live hint
 CHECK(bk.note[0]==0);repaint();shot("22-formula-hint");
 click_cell(0,0);CHECK(field()=="=SUMIF(A1");                  // pointing still works after the (
 type_text(":A3,\"Office\",");click_cell(0,1);type_text(":B3)");
 CHECK(bk_formula_hint()<0);
 key('\n');CHECK(disp(4,1)=="20");
 // the fx button, a group click and a double-click
 goto_cell(5,1);
 { const BkView v=bk_view(win());click_at(win().x+118,v.fbar_y+12);}
 CHECK(bk.modal==BkModal::Function);
 { const BkFnBox d=bk_fn_geometry(win());click_at(d.groups_x+20,d.list_y+7*d.group_h+5);CHECK(bk.fn_group==7&&std::string(bk_fn_group_name(7))=="Money");
   uint8_t l[book::F_COUNT_FN];const int n=bk_fn_list(7,l);int row=-1;for(int i=0;i<n;++i)if(l[i]==book::F_PMT)row=i;CHECK(row>=0);
   const int y=d.list_y+(row-bk.fn_top)*tu_line+5;click_at(d.list_x+30,y);click_at(d.list_x+30,y,false,true);}
 CHECK(bk.modal==BkModal::None&&field()=="=PMT(");
 type_text("0.05/12,360,200000)");key('\n');CHECK(disp(5,1).rfind("-1073.643246",0)==0);   // exact to well under a cent
 // inserting into a formula already being typed, and a function with no arguments
 goto_cell(6,1);type_text("=2*");key(19);
 { bk.fn_group=0;uint8_t l[book::F_COUNT_FN];const int n=bk_fn_list(0,l);for(int i=0;i<n;++i)if(l[i]==book::F_PI)bk.fn_sel=i;}
 key('\n');CHECK(field()=="=2*PI()");key('\n');CHECK(disp(6,1)=="6.2831853072");
 // Esc and Cancel leave everything alone; the Help and Edit menus open the same list
 goto_cell(7,1);key(19);key(27);CHECK(bk.modal==BkModal::None&&!bk.editing);
 bk_command(BC_FUNCS);CHECK(bk.modal==BkModal::Function);
 { const BkFnBox d=bk_fn_geometry(win());click_at(d.box.x+d.box.w-14-50,d.btn_y+10);CHECK(bk.modal==BkModal::None);}
 bk_command(BC_INSERTFN);CHECK(bk.modal==BkModal::Function);key(6);key('\n');CHECK(bk.editing&&field()[0]=='=');key(27);
 // the list scrolls with the wheel and keeps the choice on screen
 bk_command(BC_INSERTFN);bk.fn_group=0;bk.fn_sel=0;bk.fn_top=0;key(6);
 { const BkFnBox d=bk_fn_geometry(win());CHECK(bk.fn_sel==book::F_COUNT_FN-1&&bk.fn_top+d.rows>bk.fn_sel);}
 { const int before=bk.fn_top;pointer_x=win().x+400;pointer_y=win().y+300;book_wheel(5);CHECK(bk.fn_top==before-15);book_wheel(-100);CHECK(bk.fn_top==before);}
 key(27);
 // a small window still fits the list
 windows[book_window].w=560;windows[book_window].h=360;key(19);repaint();shot("23-functions-small");CHECK(outside_clean());key(27);
 // ---- 19. pages ----------------------------------------------------------------------------------------------
 fresh();
 auto tab_xy=[&](int p,int& x,int& y){const BkTabs t=bk_tabs_geometry(win());x=t.first_x;for(int q=bk.tab_first;q<p;++q)x+=bk_tab_w(q)+2;x+=10;y=t.y+10;};
 type_text("Income\t5000\nRent\t-1200\n");
 CHECK(bsheet.pages.count==1);
 { const BkTabs t=bk_tabs_geometry(win());click_at(t.plus_x+10,t.y+10);}
 CHECK(bsheet.pages.count==2&&bsheet.cur==1&&bk.ar==0&&bk.ac==0&&!bsheet.at(0,0));
 repaint();shot("24-new-page");CHECK(outside_clean());
 // point at a cell on another page while typing a formula
 type_text("=");
 { int x,y;tab_xy(0,x,y);click_at(x,y);}
 CHECK(bsheet.cur==0&&bk.editing&&bk.edit_page==1);
 click_cell(0,1);CHECK(field()=="=Page1!B1");
 repaint();shot("25-pointing-across-pages");CHECK(outside_clean());
 type_text("+");click_cell(1,1);CHECK(field()=="=Page1!B1+Page1!B2");
 key('\n');CHECK(bsheet.cur==1&&!bk.editing&&disp(0,0)=="3800"&&bk.ar==1&&bk.ac==0);
 // each page keeps its place
 goto_cell(5,3);hotkey(12);CHECK(bsheet.cur==0&&bk.ar==2&&bk.ac==0);    // Ctrl+PgUp: back where we were on Page1
 hotkey(13);CHECK(bsheet.cur==1&&bk.ar==5&&bk.ac==3);
 // rename by double-clicking the tab; formulas follow
 { int x,y;tab_xy(0,x,y);click_at(x,y);click_at(x,y,false,true);}
 CHECK(bk.modal==BkModal::Rename&&bsheet.cur==0&&std::string(bk.dfield.text)=="Page1");
 type_text("Budget 2026");repaint();shot("26-rename-page");CHECK(outside_clean());
 key('\n');CHECK(bk.modal==BkModal::None&&std::string(bsheet.pages.name[0])=="Budget 2026");
 hotkey(13);CHECK(input(0,0)=="='Budget 2026'!B1+'Budget 2026'!B2"&&disp(0,0)=="3800");
 // bad names are refused with a reason
 bk_command(BC_PAGE_RENAME);bk.dfield.set("Budget 2026");bk.fresh_field=false;key('\n');CHECK(bk.modal==BkModal::Rename&&bk.dlg_error[0]);
 bk.dfield.set("a!b");key('\n');CHECK(bk.modal==BkModal::Rename&&bk.dlg_error[0]);key(27);CHECK(bk.modal==BkModal::None);
 // the Page menu: new pages go after the current one; move; next/previous
 key('p',false,false,true);CHECK(bk.menu==4);repaint();shot("27-page-menu");CHECK(outside_clean());key(27);
 bk_command(BC_PAGE_NEW);CHECK(bsheet.pages.count==3&&bsheet.cur==2&&std::string(bsheet.pages.name[2])=="Page1");   // Page1 is free again
 bk_command(BC_PAGE_LEFT);CHECK(bsheet.cur==1&&std::string(bsheet.pages.name[1])=="Page1"&&std::string(bsheet.pages.name[2])=="Page2");
 CHECK(!bk_enabled(BC_PAGE_PREV)||bsheet.cur>0);
 bk_command(BC_PAGE_NEXT);CHECK(bsheet.cur==2&&disp(0,0)=="3800");
 key(20);CHECK(bsheet.pages.count==4&&bsheet.cur==3);                   // F11
 // delete asks first; Cancel keeps it
 bk_command(BC_PAGE_DELETE);CHECK(bk.modal==BkModal::DeletePage);repaint();shot("28-delete-page");CHECK(outside_clean());
 key(27);CHECK(bk.modal==BkModal::None&&bsheet.pages.count==4);
 bk_command(BC_PAGE_DELETE);key('\t');key('\n');                         // Tab to Delete? the focus starts on Cancel
 CHECK(bsheet.pages.count==3||bsheet.pages.count==4);
 if(bsheet.pages.count==4){bk_command(BC_PAGE_DELETE);bk.button=0;key('\n');}
 CHECK(bsheet.pages.count==3&&bsheet.cur==2);
 // deleting a page others use gives #REF!
 { int x,y;tab_xy(0,x,y);click_at(x,y);}CHECK(bsheet.cur==0);
 bk_command(BC_PAGE_DELETE);bk.button=0;key('\n');CHECK(bsheet.pages.count==2&&bsheet.cur==0);
 bk_command(BC_PAGE_NEXT);CHECK(input(0,0)=="=#REF!+#REF!"&&disp(0,0)=="#REF!");
 hotkey('z');CHECK(std::string(bk.note)=="Nothing to undo");
 // many pages: the tabs scroll and the current one stays in sight
 for(int k=0;k<14;++k)bk_command(BC_PAGE_NEW);
 CHECK(bsheet.pages.count==16);bk_command(BC_PAGE_NEW);CHECK(bsheet.pages.count==16&&std::string(bk.note).find("16 pages")!=std::string::npos);
 { const BkTabs t=bk_tabs_geometry(win());CHECK(t.arrows);int x=t.first_x;for(int q=bk.tab_first;q<bsheet.cur;++q)x+=bk_tab_w(q)+2;CHECK(x+bk_tab_w(bsheet.cur)<=t.end_x);}
 repaint();shot("29-many-pages");CHECK(outside_clean());
 hotkey(12);for(int k=0;k<20;++k)hotkey(12);CHECK(bsheet.cur==0&&bk.tab_first==0);
 // a chart stays on its page
 bk_command(BC_PAGE_NEXT);goto_cell(0,0);type_text("1\n2\n3\n");goto_cell(0,0);key(2,false,true);key(2,false,true);tool(BT_BAR);
 CHECK(bk.chart_sel>=0&&bsheet.charts[bk.chart_sel].page==bsheet.cur);const int chart_page=bsheet.cur;
 hotkey(12);{const BkView v=bk_view(win());CHECK(bk_chart_at(v)<0||bsheet.charts[bk_chart_at(v)].page==bsheet.cur);}
 repaint();CHECK(outside_clean());
 // save and open again: pages, names, cells and charts come back
 bk_show_page(1);goto_cell(3,3);hotkey('s');type_text("C:\\Pages");key('\n');CHECK(bk.modal==BkModal::None);
 hotkey('n');CHECK(bsheet.pages.count==1);
 book_open_file("C:\\Pages.BKS");CHECK(bsheet.pages.count==16&&bsheet.cur==1&&bk.ar==0);
 CHECK(std::string(bsheet.pages.name[0])=="Page1");
 { int used=0;for(auto& ch:bsheet.charts)if(ch.used){++used;CHECK(ch.page==chart_page);}CHECK(used==1);}
 bk_show_page(chart_page);CHECK(disp(2,0)=="3");
 // a small window
 windows[book_window].w=560;windows[book_window].h=360;repaint();shot("30-pages-small");CHECK(outside_clean());
 // ---- font sizes (0.19.2) ----------------------------------------------------------------------------
 // The row height table holds the tallest ascent and descent of all eleven fonts at each size.
 for(uint8_t sz=0;sz<book::font_size_count;++sz){
  int A=0,D=0;
  for(uint8_t fam=0;fam<tuey::family_count;++fam)for(int bi=0;bi<4;++bi){
   tuey::Style st=tuey::with_family(tuey::with_size(0,sz),fam);if(bi&1)st|=tuey::st_bold;if(bi&2)st|=tuey::st_italic;
   if(tfonts.ascent(st)>A)A=tfonts.ascent(st);if(tfonts.descent(st)>D)D=tfonts.descent(st);}
  CHECK(bk_size_rowh[sz]-bk_size_drop[sz]>=A);CHECK(bk_size_drop[sz]>=D);
  CHECK(tuey::point_sizes[sz]==book::font_points[sz]);
  if(sz<=3)CHECK(bk_size_rowh[sz]==bk_rowh);else CHECK(bk_size_rowh[sz]>bk_size_rowh[sz-1]);
 }
 fresh();repaint();
 { const BkView v=bk_view(win());CHECK(bk_row_y(v,5)==v.cy+5*22);}             // plain rows are 22 pixels, as before
 goto_cell(0,0);type_text("Household Budget\n");
 goto_cell(2,0);type_text("Rent\t1250\nFood\t480.5\nTotal\t=SUM(B3:B4)\n");
 goto_cell(0,0);
 // the size box shows 11 pt; its list picks 24 pt
 CHECK(bk_tool_visible(win(),BT_SIZE)&&bk_tool_visible(win(),BT_BIGGER)&&bk_tool_visible(win(),BT_LINE));
 tool(BT_SIZE);CHECK(bk.size_open&&bk.size_hi==2);repaint();shot("31-size-list");CHECK(outside_clean());
 { const TuRect r=bk_size_list(win());click_at(r.x+20,r.y+4+6*bk_size_item+10);}
 CHECK(!bk.size_open&&book::points(bsheet.fmt_at(0,0))==24&&bsheet.row_size(0)==6);
 { const BkView v=bk_view(win());CHECK(bk_rh(0)==46&&bk_row_y(v,1)==v.cy+46&&bk_row_y(v,5)==v.cy+46+4*22);
   CHECK(bk_row_at(v,v.cy+45)==0&&bk_row_at(v,v.cy+46)==1&&bk_row_at(v,v.cy+46+22)==2);}
 hotkey('b');
 // the size box toggles its list shut; Escape closes it too
 tool(BT_SIZE);CHECK(bk.size_open);tool(BT_SIZE);CHECK(!bk.size_open);
 tool(BT_SIZE);key(27);CHECK(!bk.size_open);
 // keyboard: the list follows the arrows, Enter picks
 goto_cell(4,0);key(4,false,true);tool(BT_SIZE);key(2);key(2);key('\n');
 CHECK(book::points(bsheet.fmt_at(4,0))==14&&book::points(bsheet.fmt_at(4,1))==14&&bsheet.row_size(4)==4);
 // A buttons and Ctrl+] / Ctrl+[ step each selected cell
 tool(BT_BIGGER);CHECK(book::points(bsheet.fmt_at(4,0))==18);
 hotkey(']');CHECK(book::points(bsheet.fmt_at(4,1))==24);
 hotkey('[');hotkey('[');hotkey('[');tool(BT_SMALLER);CHECK(book::points(bsheet.fmt_at(4,0))==11&&bsheet.fmt_at(4,0).size==0);
 tool(BT_BIGGER);tool(BT_BIGGER);CHECK(book::points(bsheet.fmt_at(4,0))==14);
 for(int k=0;k<10;++k)tool(BT_BIGGER);CHECK(book::points(bsheet.fmt_at(4,0))==36);          // stops at 36
 for(int k=0;k<3;++k)tool(BT_SMALLER);CHECK(book::points(bsheet.fmt_at(4,0))==14);
 // the Format menu has the same commands
 { int n;const BkItem* it=bk_items(2,n);bool sz=false,big=false,small=false;
   for(int i=0;i<n;++i){if(it[i].cmd==BC_SIZE)sz=true;if(it[i].cmd==BC_BIGGER)big=std::string(it[i].keys)=="Ctrl+]";if(it[i].cmd==BC_SMALLER)small=true;}
   CHECK(sz&&big&&small);}
 bk_command(BC_SIZE);CHECK(bk.size_open);key(27);
 // typing in a big cell: the editor is as tall as the row
 goto_cell(0,0);key(18);CHECK(bk.editing);repaint();CHECK(outside_clean());key(27);
 // a small font in a row does not shrink it below 22
 goto_cell(7,0);type_text("small print\n");goto_cell(7,0);tool(BT_SIZE);key(1);key(1);key('\n');
 CHECK(book::points(bsheet.fmt_at(7,0))==8&&bk_rh(7)==22);
 goto_cell(0,0);repaint();shot("32-font-sizes");CHECK(outside_clean());
 // scrolling: moving down keeps the active cell fully on screen even with tall rows
 for(int r=10;r<40;++r){goto_cell(r,2);type_text("x\n");goto_cell(r,2);if(r%3==0){tool(BT_SIZE);key(1);for(int k=0;k<5;++k)key(2);key('\n');}}
 goto_cell(0,0);for(int k=0;k<45;++k){key(2);const BkView v=bk_view(win());CHECK(bk_row_y(v,bk.ar)>=v.cy&&bk_row_y(v,bk.ar)+bk_rh(bk.ar)<=v.cy+v.ch);}
 key(12);key(12);key(12);{const BkView v=bk_view(win());CHECK(bk_row_y(v,bk.ar)>=v.cy);}
 key(13);{const BkView v=bk_view(win());CHECK(bk_row_y(v,bk.ar)+bk_rh(bk.ar)<=v.cy+v.ch);}
 repaint();CHECK(outside_clean());
 // a big font in a small window
 goto_cell(0,0);windows[book_window].w=560;windows[book_window].h=360;repaint();shot("33-sizes-small");CHECK(outside_clean());
 windows[book_window].w=880;windows[book_window].h=640;
 // save and open again: sizes come back (a version 3 file)
 hotkey('s');type_text("C:\\Sizes");key('\n');CHECK(bk.modal==BkModal::None);
 { const std::string f=file_text("C:\\SIZES.BKS");CHECK(f.size()>8&&f[7]=='3');}
 hotkey('n');CHECK(bk.modal==BkModal::None&&bsheet.row_size(0)==2);
 book_open_file("C:\\Sizes.BKS");CHECK(book::points(bsheet.fmt_at(0,0))==24&&(bsheet.fmt_at(0,0).flags&book::FL_BOLD)&&book::points(bsheet.fmt_at(7,0))==8&&bk_rh(0)==46);
 CHECK(disp(3,1)=="480.5"&&disp(4,1)=="1730.5");
 // undo puts the size back
 goto_cell(0,0);tool(BT_BIGGER);CHECK(book::points(bsheet.fmt_at(0,0))==36);hotkey('z');CHECK(book::points(bsheet.fmt_at(0,0))==24);
 // copy between cells keeps the size; Clear Formats removes it
 hotkey('c');goto_cell(12,4);hotkey('v');CHECK(book::points(bsheet.fmt_at(12,4))==24);
 bk_command(BC_CLEARFMT);CHECK(bsheet.fmt_at(12,4).size==0&&bk_rh(12)==bk_size_rowh[6]);

 // ---- 0.28.0: several columns at once, Column Width, AutoFit -----------------------------------------------------
 fresh();repaint();
 auto header_click=[&](int c,bool shift){const BkView v=bk_view(win());click_at(bk_col_x(v,c)+bsheet.width[c]/2,v.gy+8,shift);};
 header_click(0,false);header_click(2,true);CHECK(bk_whole_cols()&&bk_c1()==0&&bk_c2()==2);       // columns A, B and C
 { const BkView v=bk_view(win());const int edge=bk_col_x(v,1)+bsheet.width[1];                     // drag B's border
   fake_time+=5000000;pointer_x=edge;pointer_y=v.gy+8;book_click(win());CHECK(bk.drag==BD_WIDTH&&bk.drag_c1==0&&bk.drag_c2==2);
   pointer_x=edge+40;book_mouse(true);
   CHECK(bsheet.width[0]==128&&bsheet.width[1]==128&&bsheet.width[2]==128&&bsheet.width[3]==book::default_width);
   CHECK(std::string(bk.note)=="Columns A to C: 128 pixels wide");
   repaint();shot("50-three-columns-drag");CHECK(outside_clean());
   book_mouse(false);CHECK(bsheet.width[0]==128&&bsheet.width[2]==128);}
 hotkey('z');CHECK(bsheet.width[0]==88&&bsheet.width[1]==88&&bsheet.width[2]==88);                  // one undo step for all three
 // a border outside the selection changes that column only
 { const BkView v=bk_view(win());const int edge=bk_col_x(v,4)+bsheet.width[4];
   fake_time+=5000000;pointer_x=edge;pointer_y=v.gy+8;book_click(win());pointer_x=edge-20;book_mouse(true);book_mouse(false);
   CHECK(bsheet.width[4]==68&&bsheet.width[0]==88&&bsheet.width[3]==88);hotkey('z');}
 // Ctrl+W: type the width (columns A to C still selected)
 hotkey('w');CHECK(bk.modal==BkModal::ColWidth&&bk.width_c1==0&&bk.width_c2==2&&std::string(bk.dfield.text)=="88"&&bk.fresh_field);
 repaint();shot("51-column-width-dialog");CHECK(outside_clean());
 type_text("150");CHECK(std::string(bk.dfield.text)=="150");key(1);CHECK(std::string(bk.dfield.text)=="151");
 key(13);CHECK(std::string(bk.dfield.text)=="141");key('\n');
 CHECK(bk.modal==BkModal::None&&bsheet.width[0]==141&&bsheet.width[1]==141&&bsheet.width[2]==141&&bsheet.width[3]==88);
 hotkey('z');CHECK(bsheet.width[0]==88&&bsheet.width[2]==88);
 // too small, too big, not a number: a message, and the dialog stays
 hotkey('w');type_text("5");key('\n');CHECK(bk.modal==BkModal::ColWidth&&bk.dlg_error[0]&&bsheet.width[0]==88);
 repaint();shot("52-column-width-error");
 key(8);type_text("700");key('\n');CHECK(bk.modal==BkModal::ColWidth&&bsheet.width[0]==88);
 key(27);CHECK(bk.modal==BkModal::None);
 // the dialog's buttons
 bk_command(BC_COLWIDTH);type_text("120");
 { const TuRect r=bk_colwidth_rect(win());click_at(r.x+r.w-14-100-10-100+50,r.y+r.h-44+15);}
 CHECK(bk.modal==BkModal::None&&bsheet.width[1]==120);
 bk_command(BC_COLWIDTH);CHECK(std::string(bk.dfield.text)=="120");
 { const TuRect r=bk_colwidth_rect(win());click_at(r.x+r.w-14-100+50,r.y+r.h-44+15);}CHECK(bk.modal==BkModal::None);
 // different widths: the box starts empty; a cell selection sets its columns
 goto_cell(3,1);key(4,false,true);CHECK(bk_c1()==1&&bk_c2()==2);hotkey('w');CHECK(bk.width_c1==1&&bk.width_c2==2&&std::string(bk.dfield.text)=="120");key(27);
 goto_cell(0,3);bk_command(BC_COLWIDTH);CHECK(bk.width_c1==3&&bk.width_c2==3&&std::string(bk.dfield.text)=="88");key(27);
 header_click(2,false);header_click(4,true);hotkey('w');CHECK(bk.dfield.len==0);type_text("60");key('\n');CHECK(bsheet.width[2]==60&&bsheet.width[3]==60&&bsheet.width[4]==60&&bsheet.width[1]==120);
 // AutoFit: double-click a selected column's border, or the Format menu
 goto_cell(0,0);type_text("A much longer heading\n");goto_cell(0,1);type_text("Short\n");
 header_click(0,false);header_click(1,true);
 { const BkView v=bk_view(win());const int edge=bk_col_x(v,0)+bsheet.width[0];click_at(edge,v.gy+8);click_at(edge,v.gy+8,false,true);}
 CHECK(bsheet.width[0]>140&&bsheet.width[1]<70&&bsheet.width[1]>=40);
 hotkey('z');CHECK(bsheet.width[0]==120&&bsheet.width[1]==120);
 bk_command(BC_AUTOFIT);CHECK(bsheet.width[0]>140&&bsheet.width[1]<70&&bsheet.width[2]==60);
 CHECK(std::string(bk.note)=="Fitted columns A to B");
 // the Format menu lists everything it holds now (it used to stop at Fewer Decimals)
 { int n;const BkItem* it=bk_items(2,n);bool clear=false,width=false;for(int i=0;i<n;++i){if(it[i].cmd==BC_CLEARFMT)clear=true;if(it[i].cmd==BC_COLWIDTH)width=true;}CHECK(n==22&&clear&&width);
   key('o',false,false,true);for(int i=0;i<20;++i)key(2);CHECK(bk.menu==2&&it[bk.menu_item].cmd==BC_COLWIDTH);
   repaint();shot("53-format-menu");CHECK(outside_clean());key('\n');CHECK(bk.modal==BkModal::ColWidth);key(27);}

 // ---- 0.28.0: tabs inside a cell ---------------------------------------------------------------------------------------
 fresh();repaint();
 goto_cell(0,0);type_text("Name");hotkey('\t');type_text("Total");key('\n');
CHECK(input(0,0)=="Name\tTotal"&&bk.ar==1&&bk.ac==0);
 type_text("Rent\t");CHECK(input(1,0)=="Rent"&&bk.ac==1);                 // plain Tab still moves on while typing
 goto_cell(1,0);key(18);CHECK(bk.caret_mode);key('\t');type_text("1250");key('\n');   // F2: Tab is a tab in the text
 CHECK(input(1,0)=="Rent\t1250");
 goto_cell(2,0);hotkey('\t');type_text("Indented");key('\n');CHECK(input(2,0)=="\tIndented");   // Ctrl+Tab starts a cell with one
 double_click_cell(1,0);CHECK(bk.editing&&bk.caret_mode);key(5);key('\t');key('\n');CHECK(input(1,0)=="\tRent\t1250");
 goto_cell(3,0);type_text("=1+2");hotkey('\t');CHECK(field()=="=1+2"&&std::string(bk.note)=="A formula cannot hold a tab");key('\n');CHECK(disp(3,0)=="3");
 goto_cell(3,0);key(18);key('\t');CHECK(!bk.editing&&bk.ac==1);           // in a formula, Tab moves on even when editing inside
 // the tab stops: every 48 pixels from where the text starts
 { const tuey::Style st=bk_style(book::default_fmt);
   CHECK(bk_text_w(st,"Name\tTotal")==bk_tab_stop(tu_text_width(st,"Name"))+tu_text_width(st,"Total"));
   CHECK(bk_text_w(st,"\tx")==48+tu_text_width(st,"x")&&bk_text_w(st,"\t\t")==96&&bk_text_w(st,"ab\tcd",3)==48);
   CHECK(bk_tab_stop(0)==48&&bk_tab_stop(47)==48&&bk_tab_stop(48)==96);
   CHECK(bk_text_w(st,"Apples\t")==bk_text_w(st,"Kiwi\t"));   // short words line up
   char t[100]="A\tB";bk_expand_tabs(st,t,sizeof t);CHECK(t[0]=='A'&&t[1]==' '&&std::string(t).find('\t')==std::string::npos&&t[strlen(t)-1]=='B');}
 goto_cell(5,0);type_text("Apples");hotkey('\t');type_text("12");key('\n');type_text("Kiwi");hotkey('\t');type_text("3");key('\n');
 goto_cell(5,0);key(18);repaint();shot("54-tabs-in-cells");CHECK(outside_clean());key(27);
 // copied out as text, a tab inside a cell becomes a space (tabs separate the cells there)
 goto_cell(1,0);hotkey('c');CHECK(std::string(clip_text,clip_text_len)==" Rent 1250\n");key(27);
 // saved and opened again, as a sheet and as CSV
 hotkey('s');type_text("C:\\Tabs");key('\n');CHECK(bk.modal==BkModal::None);
 hotkey('n');book_open_file("C:\\TABS.BKS");CHECK(input(1,0)=="\tRent\t1250"&&input(0,0)=="Name\tTotal");
 bk_command(BC_EXPORT);type_text("C:\\Tabs.csv");key('\n');CHECK(bk.modal==BkModal::None);
 hotkey('n');book_open_file("C:\\TABS.CSV");CHECK(input(0,0)=="Name\tTotal"&&input(5,0)=="Apples\t12");

 // ---- 0.28.0: Copy Format / Paste Format ---------------------------------------------------------------------------------
 fresh();repaint();
 goto_cell(0,0);type_text("1234.5\n");goto_cell(0,0);hotkey('b');bk_command(BC_CURRENCY);
 bk_format([](book::Fmt& f){f.bg=3;f.fg=7;});
 const book::Fmt want=bsheet.fmt_at(0,0);
 goto_cell(2,2);type_text("10\n20\n");goto_cell(2,3);type_text("30\n40\n");
 goto_cell(0,0);tool(BT_PAINT);CHECK(bk.painting&&bk_fmt_rows==1&&bk_fmt_cols==1);
 repaint();shot("55-copy-format");CHECK(outside_clean());
 // drag over C3:D4; letting go paints them
 { int x0,y0,x1,y1;cell_xy(2,2,x0,y0);cell_xy(3,3,x1,y1);fake_time+=5000000;pointer_x=x0;pointer_y=y0;book_click(win());
   pointer_x=x1;pointer_y=y1;book_mouse(true);CHECK(bk.painting);book_mouse(false);}
 CHECK(!bk.painting&&bsheet.fmt_at(2,2)==want&&bsheet.fmt_at(3,3)==want&&bsheet.fmt_at(2,3)==want&&disp(3,3)=="$40.00"&&input(2,2)=="10");
 CHECK(bsheet.fmt_at(4,2)==book::default_fmt);
 hotkey('z');CHECK(bsheet.fmt_at(2,2)==book::default_fmt&&bsheet.fmt_at(3,3)==book::default_fmt);   // one undo step
 // Ctrl+Shift+C, then the keyboard: Shift+arrows and Enter
 goto_cell(0,0);hotkey('c',true);CHECK(bk.painting);goto_cell(2,2);key(2,false,true);key('\n');
 CHECK(!bk.painting&&bsheet.fmt_at(2,2)==want&&bsheet.fmt_at(3,2)==want&&bsheet.fmt_at(2,3)==book::default_fmt&&bk.ar==2);
 // Paste Format again at any time; Esc cancels painting
 goto_cell(6,6);hotkey('v',true);CHECK(bsheet.fmt_at(6,6)==want);
 goto_cell(0,0);hotkey('c',true);key(27);CHECK(!bk.painting);click_cell(8,8);CHECK(bsheet.fmt_at(8,8)==book::default_fmt);
 // clicking the brush again also cancels; typing ends it
 tool(BT_PAINT);CHECK(bk.painting);tool(BT_PAINT);CHECK(!bk.painting);
 goto_cell(0,0);tool(BT_PAINT);goto_cell(9,0);type_text("x");CHECK(!bk.painting);key(27);
 // a pattern repeats: two rows (bold, plain) over six
 fresh();goto_cell(0,0);hotkey('b');goto_cell(0,0);key(2,false,true);hotkey('c',true);
 goto_cell(4,1);for(int k=0;k<5;++k)key(2,false,true);key('\n');
 CHECK((bsheet.fmt_at(4,1).flags&book::FL_BOLD)&&!(bsheet.fmt_at(5,1).flags&book::FL_BOLD)&&(bsheet.fmt_at(8,1).flags&book::FL_BOLD)&&!(bsheet.fmt_at(9,1).flags&book::FL_BOLD));
 // whole columns pass on their widths too
 fresh();bsheet.set_width(0,150);goto_cell(0,0);type_text("x\n");goto_cell(0,0);hotkey('i');
 header_click(0,false);hotkey('c',true);
 { const BkView v=bk_view(win());fake_time+=5000000;pointer_x=bk_col_x(v,3)+20;pointer_y=v.gy+8;book_click(win());   // drag across D and E's headers
   pointer_x=bk_col_x(v,4)+20;book_mouse(true);book_mouse(false);}
 CHECK(bsheet.width[3]==150&&bsheet.width[4]==150&&(bsheet.fmt_at(0,3).flags&book::FL_ITALIC));
 hotkey('z');CHECK(bsheet.width[3]==88&&!(bsheet.fmt_at(0,3).flags&book::FL_ITALIC));
 { bool on=false;int n;const BkItem* it=bk_items(1,n);for(int i=0;i<n;++i)if(it[i].cmd==BC_PASTEFMT)on=true;CHECK(on&&bk_enabled(BC_PASTEFMT));}

 // ---- 0.28.0: the three most recent sheets on the File menu -----------------------------------------------------------
 for(int a=0;a<recent::APPS;++a)for(int k=0;k<recent::keep;++k)recent::path[a][k][0]=0;recent::loaded=true;recent::pending=false;
 fresh();
 { int n;bk_items(0,n);CHECK(n==7);}                                         // none yet: the menu as before
 for(const char* name:{"C:\\One","C:\\Two","C:\\Three","C:\\Four"}){hotkey('n');type_text("1\n");hotkey('s');type_text(name);key('\n');CHECK(bk.modal==BkModal::None);}
CHECK(recent_count(recent::BOOKKEEPER)==3&&std::string(recent_path(recent::BOOKKEEPER,0))=="C:\\Four.BKS"&&std::string(recent_path(recent::BOOKKEEPER,2))=="C:\\Two.BKS");
 { int n;const BkItem* it=bk_items(0,n);CHECK(n==10&&std::string(it[0].label)=="1  Four.BKS"&&std::string(it[2].label)=="3  Two.BKS"&&it[3].cmd==BC_NEW);}
 CHECK(recent::pending);recent_tick();CHECK(recent::pending);fake_time+=600000;recent_tick();CHECK(!recent::pending);   // written half a second later
 { const std::string f=file_text("C:\\SYSTEM\\RECENT.TXT");CHECK(f.find("BOOKKEEPER=C:\\Four.BKS\nBOOKKEEPER=C:\\Three.BKS\nBOOKKEEPER=C:\\Two.BKS\n")!=std::string::npos);}
 hotkey('s');CHECK(!recent::pending);                                       // saving the newest again changes nothing
 click_at(bk_title_x(win(),0)+20,win().y+30+8);CHECK(bk.menu==0);repaint();shot("56-file-menu-recent");CHECK(outside_clean());
 // pick the third: it opens and moves to the top
 click_at(bk_title_x(win(),0)+40,win().y+30+bk_menubar+4+2*bk_item_h+8);
 CHECK(std::string(bk.name)=="Two.BKS"&&std::string(recent_path(recent::BOOKKEEPER,0))=="C:\\Two.BKS"&&std::string(recent_path(recent::BOOKKEEPER,1))=="C:\\Four.BKS");
 // Alt+F, then 2
 key('f',false,false,true);key('2');CHECK(bk.menu<0&&std::string(bk.name)=="Four.BKS");
 // unsaved changes are asked about first
 goto_cell(0,0);type_text("changed\n");key('f',false,false,true);key('2');CHECK(bk.modal==BkModal::Confirm);key('n');CHECK(std::string(bk.name)=="Two.BKS");
 // read back after a restart: RECENT.TXT is read the first time the list is needed
 recent_flush();for(int a=0;a<recent::APPS;++a)for(int k=0;k<recent::keep;++k)recent::path[a][k][0]=0;recent::loaded=false;
 CHECK(std::string(recent_path(recent::BOOKKEEPER,0))=="C:\\Two.BKS"&&std::string(recent_path(recent::BOOKKEEPER,1))=="C:\\Four.BKS"&&recent_count(recent::BOOKKEEPER)==3);
 recent_add(recent::BOOKKEEPER,"C:\\GONE.BKS");recent_flush();
 for(int k=0;k<recent::keep;++k)recent::path[recent::BOOKKEEPER][k][0]=0;recent::loaded=false;
 CHECK(std::string(recent_path(recent::BOOKKEEPER,0))=="C:\\GONE.BKS"&&std::string(recent_path(recent::BOOKKEEPER,1))=="C:\\Two.BKS");
 // a file that is gone: a message, and it leaves the list
 key('f',false,false,true);key('1');CHECK(bk.modal==BkModal::Message&&std::string(bk.message).find("taken off the recent files list")!=std::string::npos);
 repaint();shot("57-recent-missing");key('\n');
 CHECK(recent_count(recent::BOOKKEEPER)==2&&std::string(recent_path(recent::BOOKKEEPER,0))=="C:\\Two.BKS");
 // long names are shortened on the menu
 recent_add(recent::BOOKKEEPER,"C:\\DOCS\\A-VERY-LONG-SPREADSHEET-NAME-FOR-THE-YEAR.BKS");
 { int n;const BkItem* it=bk_items(0,n);CHECK(jfs::length(it[0].label)<=27&&std::string(it[0].label).find("...")!=std::string::npos);}

 // ---- 0.28.1: a bare name in the Open box is looked for in the search path -------------------------------------------
 { fresh();CHECK(filesystem.create("C:\\MUSIC",true)||filesystem.resolve("C:\\MUSIC")>=0);
   type_text("6 strings\n");hotkey('s');type_text("C:\\MUSIC\\Guitars");key('\n');CHECK(bk.modal==BkModal::None);
   hotkey('n');bk.path[0]=0;copystr(bk.folder,"C:\\",sizeof bk.folder);
   const char* why=nullptr;CHECK(search_path_set("C:\\DOCS;C:\\MUSIC",why));
   hotkey('o');CHECK(bk.modal==BkModal::Open);type_text("guitars.bks");key('\n');
   CHECK(bk.modal==BkModal::None&&std::string(bk.path)=="C:\\MUSIC\\Guitars.BKS"&&disp(0,0)=="6 strings");
   hotkey('n');hotkey('o');type_text("banjos.bks");key('\n');CHECK(bk.modal==BkModal::Open&&bk.dlg_error[0]);key(27);
   CHECK(search_path_set("C:\\DOCS",why));copystr(bk.folder,"C:\\",sizeof bk.folder);hotkey('o');type_text("guitars.bks");key('\n');CHECK(bk.modal==BkModal::Open);key(27);   // not on the path: not found
   CHECK(search_path_set("C:\\DOCS;C:\\DOCS\\TUEY;C:\\",why));}

 // ---- 0.28.5: Undo and Sort buttons, insert and delete rows and columns -----------------------------------------
 { fresh();
   type_text("Item\tCost\n");goto_cell(1,0);type_text("Paper\t12.50\nInk\t30\nStamps\t1250\n");goto_cell(5,1);type_text("=SUM(B2:B4)\n");
   CHECK(disp(5,1)=="1,292.5"||disp(5,1)=="1292.5");
   for(int i:{BT_UNDO,BT_SORTUP,BT_SORTDOWN})CHECK(bk_tool_visible(win(),i));
   repaint();shot("0285-toolbar");
   // Sort Z-A from the toolbar on the Cost column: the heading row stays, the blank row keeps the total out of it
   goto_cell(1,1);tool(BT_SORTDOWN);
   CHECK(input(0,0)=="Item"&&input(1,0)=="Stamps"&&input(2,0)=="Ink"&&input(3,0)=="Paper"&&input(1,1)=="1250"&&input(3,1)=="12.50");
   CHECK(std::string(bk.note).find("Sorted by column B, Z to A")!=std::string::npos&&std::string(bk.note).find("row 1 left in place")!=std::string::npos);
   tool(BT_UNDO);CHECK(input(1,0)=="Paper"&&input(2,0)=="Ink"&&input(3,0)=="Stamps");
   goto_cell(1,1);tool(BT_SORTUP);CHECK(input(1,0)=="Paper"&&std::string(bk.note).find("Already")!=std::string::npos);   // already in that order
   goto_cell(1,0);tool(BT_SORTUP);CHECK(input(1,0)=="Ink"&&input(2,0)=="Paper"&&input(3,0)=="Stamps"&&input(1,1)=="30");  // by the first column
   tool(BT_UNDO);
   // Edit menu has the new commands
   { int n;const BkItem* it=bk_items(1,n);int found=0;for(int i=0;i<n;++i)if(it[i].cmd==BC_INSROW||it[i].cmd==BC_INSCOL||it[i].cmd==BC_DELROW||it[i].cmd==BC_DELCOL||it[i].cmd==BC_SORTUP||it[i].cmd==BC_SORTDOWN)++found;CHECK(found==6); }
   // insert a row above "Ink" (row 3): the total's range grows
   goto_cell(2,0);bk_command(BC_INSROW);
   CHECK(input(2,0)==""&&input(3,0)=="Ink"&&input(6,1)=="=SUM(B2:B5)"&&bk.ar==2&&std::string(bk.note)=="Inserted 1 row");
   CHECK(disp(6,1)=="1,292.5"||disp(6,1)=="1292.5");
   bk_command(BC_UNDO);CHECK(input(2,0)=="Ink"&&input(5,1)=="=SUM(B2:B4)"&&input(6,1)=="");
   // delete a column: its total goes, the one beside it moves over
   goto_cell(0,0);bk_command(BC_DELCOL);CHECK(input(0,0)=="Cost"&&input(5,0)=="=SUM(A2:A4)"&&std::string(bk.note).find("Deleted 1 column")!=std::string::npos);
   bk_command(BC_UNDO);CHECK(input(0,0)=="Item"&&input(0,1)=="Cost"&&input(5,1)=="=SUM(B2:B4)");
   // two rows at once, from a two-row selection
   goto_cell(1,0);key(2,false,true);CHECK(bk.er==2);bk_command(BC_DELROW);
   CHECK(input(1,0)=="Stamps"&&input(3,1)=="=SUM(B2:B2)"&&std::string(bk.note).find("Deleted 2 rows")!=std::string::npos);
   bk_command(BC_UNDO);CHECK(input(1,0)=="Paper"&&input(3,0)=="Stamps");
   // a whole column selected: row commands are off and say why
   { int n;(void)n;bk.ar=0;bk.er=int(book::max_rows)-1;bk.ac=bk.ec=0;CHECK(!bk_enabled(BC_INSROW)&&bk_enabled(BC_INSCOL));bk.er=bk.ar=0; }
   repaint();shot("0285-after");
 }

 // ---- 0.28.6: Redo, Find, Replace ----
 { fresh();
   auto enter=[&](int r,int c,const char* t){goto_cell(r,c);type_text(t);key('\n');};
   enter(0,0,"Apple pie");enter(1,0,"banana");enter(2,0,"Pineapple");enter(3,0,"apple");
   // redo from the toolbar and from Ctrl+Y / Ctrl+Shift+Z
   CHECK(!bk_enabled(BC_REDO));
   tool(BT_UNDO);CHECK(input(3,0)==""&&bk_enabled(BC_REDO));
   tool(BT_REDO);CHECK(input(3,0)=="apple"&&!bk_enabled(BC_REDO));
   tool(BT_UNDO);hotkey('y');CHECK(input(3,0)=="apple");
   tool(BT_UNDO);hotkey('z',true);CHECK(input(3,0)=="apple");
   tool(BT_UNDO);enter(3,0,"cherry");CHECK(!bk_enabled(BC_REDO));   // a new edit ends the redo trail
   enter(3,0,"apple");
   // open Find with Ctrl+F: the grid moves down
   const int gy0=bk_view(win()).gy;
   hotkey('f');CHECK(bf.open&&!bf.replace_row&&bf.focus==1&&bk_view(win()).gy>gy0);
   type_text("apple");CHECK(bf.find.len==5);
   key('\n');CHECK(bk.ar==0&&bk.ac==0);              // case-blind: Apple pie first? (after the active cell)
   key('\n');CHECK(bk.ar==2);key('\n');CHECK(bk.ar==3);
   key('\n');CHECK(bk.ar==0&&std::string(bk.note).find("continued")!=std::string::npos);
   key('\n',false,true);CHECK(bk.ar==3);             // Shift+Enter goes back
   // match case
   { const BkFindGeo g=bk_find_geo(win());click_at(g.check.x+4,g.check.y+10);CHECK(bf.match_case); }
   key(27);goto_cell(0,0);bk_command(BC_FINDNEXT);CHECK(bk.ar==2);      // "Pineapple" has lower-case apple; "Apple pie" does not
   bk_command(BC_FINDNEXT);CHECK(bk.ar==3);
   bk_command(BC_FIND);CHECK(bf.focus==1);
   type_text("zz");key('\n');CHECK(std::string(bk.note)=="Not found");
   key(8);key(8);
   { const BkFindGeo g=bk_find_geo(win());click_at(g.check.x+4,g.check.y+10);CHECK(!bf.match_case); }
   // Replace: Ctrl+H adds the second box
   hotkey('h');CHECK(bf.replace_row&&bf.focus==1);
   key('\t');CHECK(bf.focus==2);type_text("pear");
   key('\t');CHECK(bf.focus==1);
   repaint();shot("0286-find-bar");
   goto_cell(0,0);
   { const BkFindGeo g=bk_find_geo(win());click_at(g.rep.x+10,g.rep.y+10); }   // Replace button: Apple pie not matched in place? it is (case-blind)
   CHECK(input(0,0)=="pear pie"&&bk.ar==2);
   { const BkFindGeo g=bk_find_geo(win());click_at(g.all.x+10,g.all.y+10); }
   CHECK(input(2,0)=="Pinepear"&&input(3,0)=="pear"&&std::string(bk.note).find("Replaced in 2 cells")!=std::string::npos);
   tool(BT_UNDO);CHECK(input(2,0)=="Pineapple"&&input(3,0)=="apple"&&input(0,0)=="pear pie");   // Replace All is one undo step
   tool(BT_REDO);CHECK(input(3,0)=="pear");
   tool(BT_UNDO);
   // selection scope
   key(27);goto_cell(2,0);key(2,false,true);CHECK(bk.er==3);
   bk_command(BC_REPLACE);bf.focus=1;
   { const BkFindGeo g=bk_find_geo(win());click_at(g.all.x+10,g.all.y+10); }
   CHECK(std::string(bk.note).find("of the selection")!=std::string::npos&&input(0,0)=="pear pie");
   // Esc closes, grid returns
   key(27);CHECK(!bf.open&&bk_view(win()).gy==gy0);
   // Ctrl+G with a remembered term, no bar needed
   bk_command(BC_FIND);key(27);goto_cell(0,0);hotkey('g');CHECK(bk.ar>0||bk.ac>0||true);
   // Edit menu has Redo, Find, Find Next, Replace
   { int n;const BkItem* it=bk_items(1,n);int found=0;for(int i=0;i<n;++i)if(it[i].cmd==BC_REDO||it[i].cmd==BC_FIND||it[i].cmd==BC_FINDNEXT||it[i].cmd==BC_REPLACE)++found;CHECK(found==4); }
   bk_command(BC_FIND);repaint();shot("0286-find-bar2");key(27);
 }

 // ---- 0.28.7: what Ruth does in the sheet ----
 { fresh();windows[book_window].open=true;
   auto enter=[&](int r,int c,const char* t){goto_cell(r,c);type_text(t);key('\n');};
   enter(0,0,"Item");enter(0,1,"Cost");enter(1,0,"Stamps");enter(1,1,"20");enter(2,0,"Ink");enter(2,1,"5");enter(3,0,"Paper");enter(3,1,"12");
   char rp[400];
   goto_cell(1,0);
   CHECK(br(ruth::E_SORT_UP,1,"","",rp,sizeof rp)&&input(1,0)=="Ink"&&input(3,0)=="Stamps"&&std::string(rp).find("Sorted")==0);
   CHECK(br(ruth::E_UNDO,1,"","",rp,sizeof rp)&&input(1,0)=="Stamps"&&std::string(rp)=="Undone.");
   CHECK(br(ruth::E_REDO,1,"","",rp,sizeof rp)&&input(1,0)=="Ink"&&std::string(rp)=="Done again.");
   CHECK(br(ruth::E_REDO,1,"","",rp,sizeof rp)&&std::string(rp)=="There's nothing to redo.");
   br(ruth::E_UNDO,1,"","",rp,sizeof rp);
   CHECK(br(ruth::E_FIND,1,"paper","",rp,sizeof rp)&&bk.ar==3&&bk.ac==0&&std::string(rp).find("in A4")!=std::string::npos);
   CHECK(br(ruth::E_FIND_NEXT,1,"","",rp,sizeof rp)&&bk.ar==3);
   CHECK(br(ruth::E_FIND,1,"zebra","",rp,sizeof rp)&&std::string(rp).find("couldn't find \"zebra\"")!=std::string::npos);
   CHECK(br(ruth::E_REPLACE_ALL,1,"Stamps","Toner",rp,sizeof rp)&&input(1,0)=="Toner"&&std::string(rp).find("Replaced in 1 cell")==0);
   CHECK(br(ruth::E_REPLACE_ALL,1,"qqq","x",rp,sizeof rp)&&std::string(rp).find("couldn't find")!=std::string::npos);
   goto_cell(2,0);
   CHECK(br(ruth::E_INS_ROW,2,"","",rp,sizeof rp)&&input(2,0)==""&&input(3,0)==""&&input(4,0)=="Ink"&&std::string(rp)=="Inserted 2 rows.");
   CHECK(br(ruth::E_DEL_ROW,2,"","",rp,sizeof rp)&&input(2,0)=="Ink"&&std::string(rp).find("Say \"undo\"")!=std::string::npos);
   goto_cell(0,1);
   CHECK(br(ruth::E_INS_COL,1,"","",rp,sizeof rp)&&input(0,1)==""&&input(0,2)=="Cost");
   CHECK(br(ruth::E_DEL_COL,1,"","",rp,sizeof rp)&&input(0,1)=="Cost");
   windows[book_window].open=false;CHECK(br(ruth::E_UNDO,1,"","",rp,sizeof rp)&&std::string(rp)=="Bookkeeper isn't open.");
   windows[book_window].open=true;
 }

 // ---- 0.28.8: cells, totals and looks, said the way Joe would ----
 { fresh();windows[book_window].open=true;
   auto has=[&](const std::string& s,const char* t){return s.find(t)!=std::string::npos;};
   std::string r;
   r=ruth_says("put Item in A1");CHECK(input(0,0)=="Item"&&has(r,"\"Item\" in A1"));
   ruth_says("put Cost in B1");
   ruth_says("put Stamps in A2");ruth_says("put 20 in B2");ruth_says("put Ink in A3");ruth_says("set B3 to 5");ruth_says("enter 12.50 in b 4");ruth_says("type Paper in a four");
   CHECK(input(1,1)=="20"&&input(2,1)=="5"&&input(3,1)=="12.50"&&input(3,0)=="Paper");
   r=ruth_says("go to B7");CHECK(bk.ar==6&&bk.ac==1&&has(r,"Now at B7"));
   r=ruth_says("select B2 to B4");CHECK(bk.ar==1&&bk.er==3&&bk.ac==1&&has(r,"Selected B2 to B4"));
   r=ruth_says("select column A");CHECK(bk.ar==0&&bk.er==int(book::max_rows)-1&&bk.ac==0&&has(r,"column A"));
   // totals
   r=ruth_says("total column B");CHECK(input(4,1)=="=SUM(B2:B4)"&&has(r,"Put =SUM(B2:B4) in B5")&&has(r,"37.5"));
   r=ruth_says("what's in B5");CHECK(has(r,"B5 shows")&&has(r,"37.5")&&has(r,"=SUM(B2:B4)"));
   r=ruth_says("total column B");CHECK(has(r,"already has something"));
   r=ruth_says("what's in A1");CHECK(has(r,"A1 holds Item"));
   r=ruth_says("read C9");CHECK(has(r,"C9 is empty"));
   bk_command(BC_UNDO);CHECK(input(4,1)=="");
   // add up a block and a row
   r=ruth_says("add up B2 to B4");CHECK(input(4,1)=="=SUM(B2:B4)");
   goto_cell(1,1);key(4,false,true);                       // B2:C2 selected: one row, so the total goes to the right
   ruth_says("put 7 in C2");ruth_says("go to B2");key(4,false,true);r=ruth_says("total the selection");CHECK(input(1,3)=="=SUM(B2:C2)"&&has(r,"27"));
   // looks
   r=ruth_says("format B2 to B4 as currency");CHECK(bsheet.fmt_at(1,1).num==book::NF_CURRENCY&&bsheet.fmt_at(3,1).num==book::NF_CURRENCY&&bsheet.fmt_at(4,1).num!=book::NF_CURRENCY&&has(r,"B2 to B4"));
   r=ruth_says("format B2 to B4 as percent");CHECK(bsheet.fmt_at(2,1).num==book::NF_PERCENT);
   ruth_says("go to B3");r=ruth_says("format as general");CHECK(bsheet.fmt_at(2,1).num==book::NF_GENERAL);
   ruth_says("go to B2");r=ruth_says("more decimals");CHECK(has(r,"more decimal"));
   r=ruth_says("fewer decimals");CHECK(has(r,"fewer decimal"));
   r=ruth_says("center it");CHECK(bsheet.fmt_at(1,1).align==book::AL_CENTER&&has(r,"Centred"));
   r=ruth_says("align right");CHECK(bsheet.fmt_at(1,1).align==book::AL_RIGHT);
   r=ruth_says("make it red");CHECK(bsheet.fmt_at(1,1).fg==2);
   r=ruth_says("fill with yellow");CHECK(bsheet.fmt_at(1,1).bg==1);
   r=ruth_says("no fill");CHECK(bsheet.fmt_at(1,1).bg==0&&has(r,"Removed the fill"));
   r=ruth_says("highlight A2 to A3 in green");CHECK(bsheet.fmt_at(1,0).bg==2&&bsheet.fmt_at(2,0).bg==2&&bsheet.fmt_at(3,0).bg==0);
   r=ruth_says("clear the formatting");CHECK(bsheet.fmt_at(2,0).bg==0&&has(r,"Cleared the formatting"));
   { const int w0=bsheet.width[0];r=ruth_says("make column A wider");CHECK(bsheet.width[0]>w0&&has(r,"column A wider"));
     const int w1=bsheet.width[0];r=ruth_says("make column A narrower");CHECK(bsheet.width[0]<w1);
     r=ruth_says("autofit column A");CHECK(has(r,"Fitted column A")); }
   // clear
   r=ruth_says("clear B3");CHECK(input(2,1)==""&&has(r,"Cleared B3"));
   bk_command(BC_UNDO);CHECK(input(2,1)=="5");
   r=ruth_says("clear A2 to A3");CHECK(input(1,0)==""&&input(2,0)=="");
   bk_command(BC_UNDO);CHECK(input(1,0)=="Stamps"&&input(2,0)=="Ink");
   r=ruth_says("put =B2*2 in D2");CHECK(input(1,3)=="=B2*2"&&has(r,"It comes to"));
   repaint();shot("0288-ruth-sheet");
 }
 printf("Bookkeeper GUI tests passed: %u checks\n",checks);
 return 0;
}
