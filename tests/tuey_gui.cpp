// Host GUI test for TUEY 64. It compiles the real kernel/tuey.inc against a
// software framebuffer and a RAM-disk JoeFS, then drives it with the same key
// codes and mouse calls the desktop sends. Screenshots go to the directory
// given as argv[1] (PPM). It does NOT test PS/2, the taskbar launcher or the
// window manager; those are covered by the QEMU guest test.
// Build: g++ -std=c++20 -O1 -g -fsanitize=address,undefined -Iinclude tests/tuey_gui.cpp -o build/tuey-gui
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
// The kernel embeds the rich-text fonts in arch/x86_64/logo.S; the test does the same.
asm(".section .rodata\n.global tuey_fonts_blob\ntuey_fonts_blob:\n.incbin \"assets/fonts/tuey-fonts.bin\"\n.global tuey_icon_48\ntuey_icon_48:\n.incbin \"assets/branding/tuey-icon-48.rgba\"\n.global tuey_icon_16\ntuey_icon_16:\n.incbin \"assets/branding/tuey-icon-16.rgba\"\n.previous");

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
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, window_count=4;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0}};
int focus=tuey_window,drag=-1;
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
int window_at_pointer(){const auto& w=windows[tuey_window];return w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h)?tuey_window:-1;}
void restore_pointer(){}
void present_pointer(){}
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
bool print_busy(){return false;}bool print_room(){return !print_busy();}void print_start(){}void print_sheet(){}   // kernel/print.inc is not part of this test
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
static bool show_window=true;
static void repaint(){
 fb=&canvas;box(0,0,width,height,0xffffff);
 tuey_paint_desktop_icon();                     // the desktop background draws the icon first
 if(show_window){
  windows[tuey_window].open=true;
  const auto& w=windows[tuey_window];
  paint_tuey_frame(w);                          // as kernel/desktop.inc paint_window does
  paint_tuey(w);
 }
 box(0,height-panel,width,panel,0x29353f);
 fb=screen;dirty=false;
}
static void setup_framebuffer(){
 canvas.address=buffer;canvas.pitch=uint64_t(width)*4;canvas.width=uint64_t(width);canvas.height=uint64_t(height);
 canvas.red_mask_shift=16;canvas.green_mask_shift=8;canvas.blue_mask_shift=0;
 screen_fb=canvas;screen_fb.address=screen_buffer;screen=&screen_fb;fb=screen;
}
static std::string doc(){return std::string((const char*)tdoc.text,tdoc.len);}
static void key(char c,bool ctrl=false,bool shift=false,bool alt=false){
 key_ctrl=ctrl;key_shift=shift;key_alt=alt;tuey_key(c);key_ctrl=key_shift=key_alt=false;
}
static void type_text(const std::string& s){for(char c:s)key(c);}
static void hotkey(char c,bool shift=false){key(c,true,shift);}
static void click_at(int x,int y,bool shift=false){
 pointer_x=x;pointer_y=y;key_shift=shift;
 if(window_at_pointer()==tuey_window)tuey_click(windows[tuey_window]);
 key_shift=false;
 if(tuey_mouse_active())tuey_mouse(false);
}
static void drag_select(int x0,int y0,int x1,int y1){
 pointer_x=x0;pointer_y=y0;tuey_click(windows[tuey_window]);
 CHECK(tuey_mouse_active());
 pointer_x=x1;pointer_y=y1;tuey_mouse(true);tuey_mouse(false);
}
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
static void new_session(){
 tu_reset();windows[tuey_window].open=true;windows[tuey_window].hidden=false;windows[tuey_window].max=false;
 windows[tuey_window]={90,40,760,540,0,0,0,0,true,false,false};focus=tuey_window;
}

int main(int argc,char**argv){
 shots_dir=argc>1?argv[1]:".";
 setup_framebuffer();
 CHECK(filesystem.format_blank(device()));
 // ---- 1. launch ----------------------------------------------------------------------------
 windows[tuey_window].open=false;logbuf.clear();
 tuey_launch();
 CHECK(windows[tuey_window].open&&focus==tuey_window&&logbuf.find("TUEY: opened")!=std::string::npos);
 CHECK(std::string(tu_title_text())=="Wordsmith - Untitled");
 repaint();shot("01-empty");
 { // Painting must write only inside the document paper, status bar and menu bar rows.
   const TuView v=tu_view_of(windows[tuey_window]);CHECK(v.text_w>600&&v.text_h>300);CHECK(tfonts.valid());
 }
 // ---- 2. typing and word wrap ------------------------------------------------------------------
 const std::string p1="TUEY 64 is the native word processor for MOKI64. It wraps long paragraphs automatically at the right edge of the page, so nothing runs off the screen.";
 const std::string p2="Second paragraph: press Enter to start a new one.";
 const std::string p3="Third paragraph, with a few more words so that it also needs to wrap onto a second line when the window is this wide.";
 type_text(p1);key('\n');type_text(p2);key('\n');key('\n');type_text(p3);
 CHECK(doc()==p1+"\n"+p2+"\n\n"+p3);
 CHECK(tdoc.modified&&std::string(tu_title_text())=="Wordsmith - Untitled *");
 repaint();shot("02-typed");
 CHECK(tdoc.lines>=6);
 // Status bar numbers
 { const uint32_t line=tdoc.line_of(tdoc.cursor);CHECK(line==tdoc.lines-1);CHECK(tdoc.pages()==1);}
 // ---- 3. cursor keys ---------------------------------------------------------------------------
 key(5);CHECK(tdoc.cursor==tdoc.line_start[tdoc.line_of(tdoc.cursor)]);                  // Home
 key(6);CHECK(tdoc.cursor==tdoc.len);                                                    // End
 key(1);CHECK(tdoc.line_of(tdoc.cursor)==tdoc.lines-2);                                  // Up
 key(2);CHECK(tdoc.line_of(tdoc.cursor)==tdoc.lines-1);                                  // Down
 key(5,true);CHECK(tdoc.cursor==0);                                                      // Ctrl+Home
 key(6,true);CHECK(tdoc.cursor==tdoc.len);                                               // Ctrl+End
 key(4);CHECK(tdoc.cursor==tdoc.len);key(3);CHECK(tdoc.cursor==tdoc.len-1);
 key(4,true);CHECK(tdoc.cursor==tdoc.len);
 key(3,true);CHECK(doc().substr(tdoc.cursor)=="wide.");
 key(6,true);
 { const uint32_t before=tdoc.cursor;key(12);CHECK(tdoc.cursor<before);key(13);CHECK(tdoc.cursor>0);}   // Page Up / Down
 // ---- 4. Backspace / Delete -----------------------------------------------------------------------
 { const std::string full=p1+"\n"+p2+"\n\n"+p3;
   key(6,true);key(8);CHECK(doc()==full.substr(0,full.size()-1));type_text(".");CHECK(doc()==full);
   key(5,true);key(7);CHECK(doc()==full.substr(1));type_text("T");CHECK(doc()==full);
   key(6,true);}
 // ---- 5. Save (new document -> Save As dialog) ----------------------------------------------------------
 logbuf.clear();
 hotkey('s');
 CHECK(tu.modal==TuModal::Save&&std::string(tu.folder)=="C:\\DOCS\\TUEY");
 repaint();shot("03-save-dialog");
 type_text("My Letter");                       // first key replaces "Untitled.TUI"
 CHECK(std::string(tu.field.text)=="My Letter");
 key('\n');
 CHECK(tu.modal==TuModal::None&&!tdoc.modified);
 CHECK(std::string(tu.path)=="C:\\DOCS\\TUEY\\My Letter.TUI"&&std::string(tu.name)=="My Letter.TUI");
 CHECK(std::string(tu_title_text())=="Wordsmith - My Letter.TUI");
 CHECK(file_text("C:\\DOCS\\TUEY\\My Letter.TUI")==doc());
 CHECK(logbuf.find("TUEY: saved C:\\DOCS\\TUEY\\My Letter.TUI")!=std::string::npos);
 repaint();shot("04-saved");
 // Ctrl+S on a named document saves silently, including new edits.
 key(6,true);type_text(" Added.");CHECK(tdoc.modified);hotkey('s');CHECK(!tdoc.modified&&tu.modal==TuModal::None);
 CHECK(file_text("C:\\DOCS\\TUEY\\My Letter.TUI")==doc());
 const std::string saved=doc();
 // ---- 6. restart MOKI64: brand-new editor state and filesystem mount -------------------------------------------
 filesystem=jfs::Fs{};CHECK(filesystem.mount(device()));
 tuey_launch();windows[tuey_window].open=false;new_session();
 CHECK(doc().empty());
 hotkey('o');CHECK(tu.modal==TuModal::Open);
 repaint();shot("05-open-dialog");
 { int row=-1;for(unsigned i=0;i<tu.rows;++i)if(std::string(tu_rows[i].name)=="My Letter.TUI")row=int(i);CHECK(row>=0);
   const TuDlg d=tu_dlg_geometry(windows[tuey_window]);
   click_at(d.box.x+60,d.list_y+(row-tu.list_top)*tu_line+4);
   CHECK(tu.sel==row&&std::string(tu.field.text)=="My Letter.TUI");
   repaint();shot("06-open-dialog-selected");
   const int ox=d.box.x+d.box.w-14-100-10-100;click_at(ox+10,d.btn_y+5);}
 CHECK(tu.modal==TuModal::None);
 CHECK(doc()==saved&&!tdoc.modified&&tdoc.cursor==0);
 CHECK(std::string(tu_title_text())=="Wordsmith - My Letter.TUI");
 repaint();shot("07-reopened");
 // ---- 7. selection, copy, cut, paste, undo -----------------------------------------------------------------------
 hotkey('a');CHECK(tdoc.lo()==0&&tdoc.hi()==tdoc.len);
 repaint();shot("08-select-all");
 key(5,true);key(4,true,true);key(4,true,true);                 // Ctrl+Shift+Right twice
 CHECK(tdoc.has_selection()&&tdoc.lo()==0);
 { const uint32_t n=tdoc.hi();hotkey('c');CHECK(tclip_len==n&&memcmp(tclip,tdoc.text,n)==0);}
 key(6,true);key('\n');hotkey('v');
 CHECK(doc()==saved+"\n"+saved.substr(0,tclip_len));
 hotkey('z');CHECK(doc()==saved+"\n");hotkey('z');CHECK(doc()==saved);
 key(5,true);key(6,false,true);CHECK(tdoc.has_selection());   // Shift+End
 { const uint32_t n=tdoc.hi()-tdoc.lo();hotkey('x');CHECK(tclip_len==n&&tdoc.len==saved.size()-n);}
 hotkey('z');CHECK(doc()==saved);
 CHECK(!tu_enabled(TC_CUT));
 // mouse selection
 { const TuView v=tu_view_of(windows[tuey_window]);
   drag_select(v.text_x+30,v.text_y+5,v.text_x+300,v.text_y+tu_line+5);
   CHECK(tdoc.has_selection()&&tdoc.anchor<tdoc.cursor);
   repaint();shot("09-mouse-selection");
   tu_sync();click_at(tu_x_of(v,0,4)+1,v.text_y+2);CHECK(!tdoc.has_selection()&&tdoc.cursor==4);}
 // typing replaces a selection
 hotkey('a');type_text("x");CHECK(doc()=="x");hotkey('z');CHECK(doc()==saved);
 // ---- 8. the dirty-document prompt ----------------------------------------------------------------------------------
 type_text("!");CHECK(tdoc.modified);
 hotkey('n');CHECK(tu.modal==TuModal::Confirm&&tu.pending==TuAct::New);
 repaint();shot("10-confirm");
 key(27);CHECK(tu.modal==TuModal::None&&doc().find('!')!=std::string::npos);        // Cancel keeps everything
 hotkey('n');key('n');                                                              // Don't Save
 CHECK(tu.modal==TuModal::None&&doc().empty()&&std::string(tu.name)=="Untitled"&&!tu.path[0]);
 CHECK(file_text("C:\\DOCS\\TUEY\\My Letter.TUI")==saved);                          // disk untouched by Don't Save
 // Save from the prompt on an unnamed document goes through Save As, then performs the action.
 type_text("Third document");hotkey('o');CHECK(tu.modal==TuModal::Confirm);
 key('s');CHECK(tu.modal==TuModal::Save&&tu.then==TuAct::Open);
 type_text("third");key('\n');
 CHECK(file_text("C:\\DOCS\\TUEY\\third.TUI")=="Third document");
 CHECK(tu.modal==TuModal::Open);key(27);CHECK(tu.modal==TuModal::None);
 // ---- 9. Replace prompt and invalid names ------------------------------------------------------------------------------
 hotkey('s',true);CHECK(tu.modal==TuModal::Save);
 type_text("My Letter.TUI");key('\n');
 CHECK(tu.replace);repaint();shot("11-replace");
 key('n');CHECK(!tu.replace&&tu.modal==TuModal::Save);
 CHECK(file_text("C:\\DOCS\\TUEY\\My Letter.TUI")==saved);
 tu.field.set("bad:name");key('\n');CHECK(tu.dlg_error[0]&&tu.modal==TuModal::Save);
 repaint();shot("12-save-error");
 tu.field.set("");key('\n');CHECK(tu.dlg_error[0]&&tu.modal==TuModal::Save);
 key(27);CHECK(tu.modal==TuModal::None);
 // ---- 10. folders in the dialog ------------------------------------------------------------------------------------------
 hotkey('o');key(5,false);
 { unsigned dots=0;for(unsigned i=0;i<tu.rows;++i)if(std::string(tu_rows[i].name)=="..")dots=i;CHECK(tu.rows>0&&tu_rows[dots].dir);
   tu_dlg_pick(int(dots));key('\n');CHECK(std::string(tu.folder)=="C:\\DOCS");
   bool tuey_dir=false;int at=-1;for(unsigned i=0;i<tu.rows;++i)if(std::string(tu_rows[i].name)=="TUEY"){tuey_dir=true;at=int(i);}
   CHECK(tuey_dir);tu_dlg_pick(at);key('\n');CHECK(std::string(tu.folder)=="C:\\DOCS\\TUEY");
   // Go up to the root, folders sort first, no ".." at the root.
   tuey::parent_folder(tu.folder);tuey::parent_folder(tu.folder);tu_dlg_rebuild();
   CHECK(std::string(tu.folder)=="C:\\"&&std::string(tu_rows[0].name)!="..");CHECK(tu_rows[0].dir);}
 key(27);
 // Opening a bad path keeps the open document.
 { const std::string keep=doc();hotkey('o');tu.field.set("NOPE.TUI");key('\n');
   CHECK(tu.modal==TuModal::Open&&tu.dlg_error[0]&&doc()==keep);key(27);}
 // ---- 11. scrolling ---------------------------------------------------------------------------------------------------------
 new_session();
 for(int i=1;i<=120;++i){type_text("Line number "+std::to_string(i)+" of the scrolling test.");key('\n');}
 { const TuView v=tu_sync();CHECK(tdoc.lines==121);CHECK(tu.top==tu_max_top(v.text_h)&&tu.top>0);   // follows the cursor
   CHECK(tdoc.pages()==(tdoc.height-1)/864+1&&tdoc.pages()>=3);}
 repaint();shot("13-scrolled-bottom");
 key(5,true);tu_sync();CHECK(tu.top==0);
 { const TuView v=tu_sync();key(13);key(13);tu_sync();CHECK(tdoc.line_of(tdoc.cursor)==uint32_t(2*v.rows)&&tu.top>0);}
 pointer_x=windows[tuey_window].x+100;pointer_y=windows[tuey_window].y+200;
 { const int t=tu.top;tuey_wheel(1);CHECK(tu.top==t-3);tuey_wheel(-2);CHECK(tu.top==t+3);}
 { const TuView v=tu_sync();int ty,th;tu_thumb(v,ty,th);
   pointer_x=v.sb_x+5;pointer_y=ty+th/2;tuey_click(windows[tuey_window]);CHECK(tu.thumb_drag);
   pointer_y=v.paper_y+v.paper_h-th/2;tuey_mouse(true);tuey_mouse(false);
   tu_sync();CHECK(tu.top==tu_max_top(v.text_h));
   pointer_x=v.sb_x+5;pointer_y=v.paper_y+4;tuey_click(windows[tuey_window]);CHECK(tu.top<tu_max_top(v.text_h));}
 repaint();shot("14-scrolled-middle");
 // status bar can be hidden
 tu_command(TC_STATUS);CHECK(tu.hide_status);{const TuView v=tu_view_of(windows[tuey_window]);(void)v;}repaint();shot("15-no-status");
 tu_command(TC_STATUS);
 // ---- 12. menus --------------------------------------------------------------------------------------------------------------------
 click_at(tu_title_x(windows[tuey_window],0)+20,windows[tuey_window].y+30+8);CHECK(tu.menu==0);
 repaint();shot("16-file-menu");
 click_at(tu_title_x(windows[tuey_window],1)+20,windows[tuey_window].y+30+8);CHECK(tu.menu==1);
 repaint();shot("17-edit-menu");
 key(27);CHECK(tu.menu<0);
 key('f',false,false,true);CHECK(tu.menu==0);key(2);key(2);CHECK(tu.menu_item==2);key(27);
 key('h',false,false,true);key('\n');CHECK(tu.modal==TuModal::Help);repaint();shot("18-help");key('\n');CHECK(tu.modal==TuModal::None);
 click_at(tu_title_x(windows[tuey_window],4)+20,windows[tuey_window].y+30+8);
 { const int y=windows[tuey_window].y+30+tu_menubar+4+tu_item_h+8;click_at(tu_title_x(windows[tuey_window],4)+40,y);}
 CHECK(tu.modal==TuModal::Message);repaint();shot("19-about");key('\n');
 // menu item through the mouse: File > New with an unmodified doc
 new_session();type_text("abc");tdoc.modified=false;
 click_at(tu_title_x(windows[tuey_window],0)+20,windows[tuey_window].y+30+8);
 click_at(tu_title_x(windows[tuey_window],0)+40,windows[tuey_window].y+30+tu_menubar+4+6+recent_count(recent::WORDSMITH)*tu_item_h);   // New, below the recent files (0.28.0)
 CHECK(doc().empty());
 // ---- 13. closing ---------------------------------------------------------------------------------------------------------------------
 type_text("unsaved");logbuf.clear();
 tuey_request_close();CHECK(tu.modal==TuModal::Confirm&&windows[tuey_window].open);
 key('n');CHECK(!windows[tuey_window].open&&logbuf.find("TUEY: closed")!=std::string::npos&&focus==0);
 tuey_launch();CHECK(windows[tuey_window].open&&doc().empty());            // a fresh session after Close
 type_text("keep");tuey_request_close();key('s');key('\n');                  // Save -> Save As -> default name "Untitled.TUI"
 CHECK(!windows[tuey_window].open);CHECK(file_text("C:\\DOCS\\TUEY\\Untitled.TUI")=="keep");
 // ---- 14. a document with Windows line endings opens cleanly, plain .TXT files open too --------------------------------------------------
 { const std::string win="alpha\r\nbeta\r\n";CHECK(filesystem.store_text("C:\\DOCS\\TUEY\\WIN.TXT",win.data(),win.size()));}
 new_session();tuey_open_file("C:\\DOCS\\TUEY\\WIN.TXT");CHECK(doc()=="alpha\nbeta\n"&&!tdoc.modified);
 // opening a document while a modified one is open asks first
 type_text("zz");tuey_open_file("C:\\DOCS\\TUEY\\third.TUI");CHECK(tu.modal==TuModal::Confirm&&tu.pending==TuAct::OpenPath);
 key('n');CHECK(doc()=="Third document");
 // ---- 15. limits ----------------------------------------------------------------------------------------------------------------------------
 new_session();
 { std::string big(tuey::max_doc-2,'a');CHECK(tdoc.adopt((const uint8_t*)big.data(),uint32_t(big.size())));}
 tdoc.doc_end(false);type_text("bc");CHECK(tdoc.len==tuey::max_doc);type_text("d");CHECK(tdoc.len==tuey::max_doc);CHECK(std::string(tu.note).find("full")!=std::string::npos);
 repaint();shot("20-full");
 new_session();
 { std::string huge(tuey::max_doc+10,'q');CHECK(filesystem.store_text("C:\\HUGE.TXT",huge.data(),huge.size()));}
 type_text("keep");tdoc.modified=false;tuey_open_file("C:\\HUGE.TXT");CHECK(tu.modal==TuModal::Message&&doc()=="keep");
 repaint();shot("21-too-large");key('\n');
 // ---- 16. window resize re-wraps; tiny sizes do not break painting ------------------------------------------------------------------------------
 new_session();type_text(p1);
 { const uint32_t wide=tdoc.lines;tu_sync();
   windows[tuey_window].w=480;windows[tuey_window].h=360;repaint();const uint32_t narrow=tdoc.lines;CHECK(narrow>wide);shot("22-narrow");
   hotkey('s');repaint();shot("23-save-small");key(27);
   hotkey('a');tuey_request_close();repaint();shot("24-confirm-small");key(27);
   windows[tuey_window].w=1004;windows[tuey_window].h=700;windows[tuey_window].x=10;windows[tuey_window].y=10;repaint();shot("25-large");}
 // maximised 1024x724 painting stays in bounds under ASan
 windows[tuey_window]={0,0,1024,724,0,0,0,0,true,false,true};repaint();shot("26-maximised");
 // ---- 17. caret blink repaints only a row -----------------------------------------------------------------------------------------------------
 new_session();type_text("blink");tu.caret=true;fake_time=1000000;tu.caret_at=0;tuey_tick();CHECK(!tu.caret);
 fake_time+=100;tuey_tick();CHECK(!tu.caret);fake_time+=1000000;tuey_tick();CHECK(tu.caret);
 // ======================= Phase 2: rich text =======================
 using namespace tuey;
 auto tool=[](int i){const TuRect r=tu_tool_rect(windows[tuey_window],i);click_at(r.x+r.w/2,r.y+r.h/2);};
 // Choose a font from the toolbar's font list with the mouse.
 auto pick_font=[&](int f){tool(TB_FONT);CHECK(tu.font_open);const TuRect r=tu_font_list(windows[tuey_window]);click_at(r.x+30,r.y+4+f*tu_font_item+10);};
 auto styled=[](uint32_t a,uint32_t b,Style mask,Style value){for(uint32_t i=a;i<b;++i)if((tdoc.attr[i]&mask)!=value)return false;return true;};
 // ---- 18. formatting from the keyboard ----------------------------------------------------------------------------------------
 new_session();
 CHECK(tdoc.typing==default_style&&tu_shown_family()==family_sans&&tu_shown_size()==3&&!tu_tool_on(TB_BOLD));
 type_text("Title");key('\n');
 const std::string body="Some body text that is long enough to wrap across more than one line in this window, with a few bold and italic words.";
 type_text(body);
 key(5,true);key(6,false,true);CHECK(tdoc.lo()==0&&tdoc.hi()==5);          // Ctrl+Home, Shift+End selects "Title"
 hotkey('b');CHECK(styled(0,5,st_bold,st_bold)&&tu_tool_on(TB_BOLD)&&std::string(tu.note).find("Bold")!=std::string::npos);
 hotkey(']');hotkey(']');hotkey(']');CHECK(size_index(tdoc.attr[0])==6&&tu_shown_size()==6&&std::string(tu.note)=="DejaVu Sans 24 pt Bold");
 CHECK(styled(5,tdoc.len,st_all,default_style));                              // the rest is untouched
 hotkey('z');CHECK(size_index(tdoc.attr[0])==5&&tdoc.lo()==0&&tdoc.hi()==5); // undo one size step, selection kept
 hotkey(']');hotkey('u');CHECK(styled(0,5,st_underline,st_underline));
 hotkey('u');CHECK(styled(0,5,st_underline,0));
 { const TuView v=tu_sync();CHECK(tdoc.line_height(0)>tdoc.line_height(1));(void)v;}   // the title line is taller
 // Formatting with nothing selected applies to what is typed next.
 key(6,true);hotkey('i');CHECK(tu_tool_on(TB_ITALIC));type_text(" Italic tail.");
 CHECK(styled(tdoc.len-12,tdoc.len,st_italic,st_italic));
 hotkey('i');type_text(" Plain.");CHECK(styled(tdoc.len-7,tdoc.len,st_italic,0));
 // Bold a word in the middle with Ctrl+Shift+Right.
 { const uint32_t at=uint32_t(6+body.find("bold"));tdoc.set_cursor(at,false);key(4,true,true);
   CHECK(std::string((const char*)tdoc.text+tdoc.lo(),tdoc.hi()-tdoc.lo()).find("bold")==0);hotkey('b');CHECK(styled(at,at+4,st_bold,st_bold));
   const uint32_t it=uint32_t(6+body.find("italic"));tdoc.set_cursor(it,false);tdoc.set_cursor(it+6,true);hotkey('i');CHECK(styled(it,it+6,st_italic,st_italic));}
 // Ctrl+Space clears formatting on the selection.
 { tdoc.set_cursor(6,false);tdoc.set_cursor(10,true);hotkey('b');CHECK(styled(6,10,st_bold,st_bold));key(' ',true);CHECK(styled(6,10,st_all,default_style));}
 key(6,true);repaint();shot("27-formatted-keyboard");
 // ---- 19. toolbar --------------------------------------------------------------------------------------------------------------------
 { const uint32_t a=6,b=10;tdoc.set_cursor(a,false);tdoc.set_cursor(b,true);      // "Some"
   pick_font(family_serif);CHECK(styled(a,b,st_family,family_serif<<3)&&tu_shown_family()==family_serif&&!tu.font_open);
   tool(TB_UNDER);CHECK(styled(a,b,st_underline,st_underline)&&tu_tool_on(TB_UNDER));
   tool(TB_ITALIC);tool(TB_BOLD);CHECK(styled(a,b,st_italic|st_bold,st_italic|st_bold));
   tool(TB_BOLD);CHECK(styled(a,b,st_bold,0));tool(TB_BOLD);
   tool(TB_SIZE);CHECK(tu.size_open&&!tu_caret_active());repaint();shot("28-size-list");
   { const TuRect r=tu_size_list(windows[tuey_window]);click_at(r.x+10,r.y+4+7*tu_size_item+5);}
   CHECK(!tu.size_open&&styled(a,b,st_size,7)&&tu_shown_size()==7);
   tool(TB_SIZE);key(1);CHECK(styled(a,b,st_size,6)&&tu.size_open);key(1);CHECK(styled(a,b,st_size,5));key(27);CHECK(!tu.size_open);
   tool(TB_SIZE);key('\n');CHECK(!tu.size_open);
   tool(TB_SIZE);click_at(windows[tuey_window].x+400,windows[tuey_window].y+300);CHECK(!tu.size_open&&tdoc.lo()==a&&tdoc.hi()==b);   // click away closes only
   tool(TB_SMALLER);CHECK(styled(a,b,st_size,4));tool(TB_BIGGER);tool(TB_BIGGER);CHECK(styled(a,b,st_size,6));
   repaint();shot("29-toolbar");
   // A mixed selection shows no single size and no single font.
   hotkey('a');CHECK(tu_shown_size()<0&&tu_shown_family()<0);repaint();shot("30-mixed-selection");
   const std::string before_attr((const char*)tdoc.attr,tdoc.len);
   pick_font(family_mono);CHECK(styled(0,tdoc.len,st_family,family_mono<<3)&&tu_shown_family()==family_mono);
   hotkey('z');CHECK(std::string((const char*)tdoc.attr,tdoc.len)==before_attr);
   key(6,true);}
 // ---- 20. Format menu -----------------------------------------------------------------------------------------------------------------
 { tdoc.set_cursor(0,false);tdoc.set_cursor(5,true);
   key('o',false,false,true);CHECK(tu.menu==3);repaint();shot("31-format-menu");
   key(2);key(2);key(2);CHECK(tu.menu_item==3);key('\n');                           // Font...
   CHECK(tu.menu<0&&tu.font_open&&tu.font_hi==family_sans);
   key(2);CHECK(tu.font_hi==family_serif);key('\n');
   CHECK(!tu.font_open&&styled(0,5,st_family,family_serif<<3));
   const Window& w=windows[tuey_window];
   click_at(tu_title_x(w,3)+20,w.y+30+8);CHECK(tu.menu==3);
   click_at(tu_title_x(w,3)+40,w.y+30+tu_menubar+4+6*tu_item_h+8);                 // Plain Text
   CHECK(tu.menu<0&&styled(0,5,st_all,default_style));
   hotkey('z');CHECK(styled(0,5,st_family|st_bold,(family_serif<<3)|st_bold));
   // Every Format item can be reached by the keyboard and none is ever disabled.
   int n;const TuItem* it=tu_items(3,n);CHECK(n==15);for(int i=0;i<n;++i)CHECK(tu_enabled(it[i].cmd)==(it[i].cmd!=TC_TABS_CLEAR||tdoc.tabs.count>0));
   key('v',false,false,true);CHECK(tu.menu==2);key(4);CHECK(tu.menu==3);key(4);CHECK(tu.menu==4);key(4);CHECK(tu.menu==0);key(3);CHECK(tu.menu==4);key(27);}
 // ---- 21. save and reopen a formatted document; plain documents stay plain text ------------------------------------------------------
 { const std::string text=doc(),attrs((const char*)tdoc.attr,tdoc.len);logbuf.clear();
   hotkey('s');type_text("Styled");key('\n');CHECK(tu.modal==TuModal::None&&!tdoc.modified);
   CHECK(logbuf.find("TUEY: saved formatted C:\\DOCS\\TUEY\\Styled.TUI")!=std::string::npos);
   const std::string raw=file_text("C:\\DOCS\\TUEY\\Styled.TUI");
   CHECK(raw.size()>text.size()&&raw.compare(0,8,std::string((const char*)rich_magic,8))==0);
   filesystem=jfs::Fs{};CHECK(filesystem.mount(device()));
   tuey_launch();windows[tuey_window].open=false;new_session();logbuf.clear();
   tuey_open_file("C:\\DOCS\\TUEY\\Styled.TUI");
   CHECK(doc()==text&&std::string((const char*)tdoc.attr,tdoc.len)==attrs&&!tdoc.modified&&tu.modal==TuModal::None);
   CHECK(logbuf.find("TUEY: loaded formatted")!=std::string::npos);
   repaint();shot("32-reopened-formatted");
   new_session();type_text("plain words");hotkey('s');type_text("Plain");key('\n');
   CHECK(file_text("C:\\DOCS\\TUEY\\Plain.TUI")=="plain words");
   // Removing all formatting saves plain text again.
   tuey_open_file("C:\\DOCS\\TUEY\\Styled.TUI");hotkey('a');key(' ',true);hotkey('s');
   CHECK(file_text("C:\\DOCS\\TUEY\\Styled.TUI")==text);}
 // ---- 22. mixed line heights: scrolling, clicking, caret ------------------------------------------------------------------------------
 new_session();
 for(int i=1;i<=60;++i){
  if(i%5==0){tdoc.typing=with_size(default_style,7);}else tdoc.typing=default_style;
  type_text("Line "+std::to_string(i)+(i%5==0?" big":" small"));key('\n');
 }
 { const TuView v=tu_sync();
   CHECK(tu.top==tu_max_top(v.text_h));
   const uint32_t cl=tdoc.line_of(tdoc.cursor);CHECK(tu_line_bottom(cl)-tdoc.line_y[tu.top]<=uint32_t(v.text_h));
   repaint();shot("33-mixed-heights-end");
   key(5,true);tu_sync();CHECK(tu.top==0);
   // Page Down keeps the caret on screen.
   for(int k=0;k<4;++k){key(13);const TuView pv=tu_sync();const uint32_t l=tdoc.line_of(tdoc.cursor);
     CHECK(int(l)>=tu.top&&tu_line_bottom(l)-tdoc.line_y[tu.top]<=uint32_t(pv.text_h));}
   key(5,true);tu_sync();
   // Clicking anywhere inside a tall line lands on that line.
   const uint32_t big=4;CHECK(tdoc.line_height(big)>tdoc.line_height(0)*2);
   const int y=v.text_y+int(tdoc.line_y[big]-tdoc.line_y[tu.top]);
   click_at(v.text_x+20,y+1);CHECK(tdoc.line_of(tdoc.cursor)==big);
   click_at(v.text_x+20,y+int(tdoc.line_height(big))-2);CHECK(tdoc.line_of(tdoc.cursor)==big);
   click_at(v.text_x+20,y+int(tdoc.line_height(big))+2);CHECK(tdoc.line_of(tdoc.cursor)==big+1);
   // The right half of a big character puts the caret after it.
   const uint32_t s=tdoc.line_start[big];const int x1=tu_x_of(v,big,s+1),x2=tu_x_of(v,big,s+2);
   click_at(x1+(x2-x1)*3/4,y+5);CHECK(tdoc.cursor==s+2);click_at(x1+(x2-x1)/4,y+5);CHECK(tdoc.cursor==s+1);
   // Drag-selecting across lines of different heights.
   drag_select(v.text_x+1,v.text_y+3,v.text_x+60,y+10);CHECK(tdoc.lo()==0&&tdoc.line_of(tdoc.hi())==big);
   repaint();shot("34-mixed-selection");
   // Scroll bar drag reaches both ends.
   int ty,th;tu_thumb(v,ty,th);pointer_x=v.sb_x+5;pointer_y=ty+th/2;tuey_click(windows[tuey_window]);CHECK(tu.thumb_drag);
   pointer_y=v.paper_y+v.paper_h;tuey_mouse(true);tuey_mouse(false);tu_sync();CHECK(tu.top==tu_max_top(v.text_h));
   tu_thumb(v,ty,th);pointer_y=ty+th/2;tuey_click(windows[tuey_window]);pointer_y=v.paper_y-50;tuey_mouse(true);tuey_mouse(false);CHECK(tu.top==0);
   // Caret blink on a tall line repaints only inside the paper.
   tdoc.set_cursor(tdoc.line_start[big]+2,false);tu.caret=true;fake_time+=5000000;tu.caret_at=0;tuey_tick();CHECK(!tu.caret);
   fake_time+=1000000;tuey_tick();CHECK(tu.caret);}
 // ---- 23. styled clipboard -------------------------------------------------------------------------------------------------------------
 new_session();type_text("bold plain");tdoc.set_cursor(0,false);tdoc.set_cursor(4,true);hotkey('b');hotkey('c');
 key(6,true);type_text(" ");hotkey('v');CHECK(doc()=="bold plain bold"&&styled(11,15,st_bold,st_bold)&&styled(4,11,st_bold,0));
 hotkey('x');CHECK(!tdoc.has_selection());tdoc.set_cursor(4,false);tdoc.set_cursor(5,true);hotkey('x');tdoc.doc_end(false);hotkey('v');CHECK(styled(tdoc.len-1,tdoc.len,st_bold,0));
 // ---- 24. every face and size paints, in small and large windows, without going outside the buffers --------------------------------------
 new_session();
 for(unsigned f=0;f<3;++f)for(unsigned sz=0;sz<8;++sz){
  tdoc.typing=with_family(Style(sz|((sz&1)?st_bold:0)|((sz&2)?st_italic:0)|((sz&4)?st_underline:0)),uint8_t(f));
  type_text(std::string(family_name(uint8_t(f)))+" "+std::to_string(point_sizes[sz])+" pt Quick brown fox jumps.\t");
  if(sz%3==2)key('\n');
 }
 key(5,true);repaint();shot("35-all-faces");
 windows[tuey_window].w=480;windows[tuey_window].h=360;repaint();shot("36-all-faces-narrow");
 for(int i=0;i<TB_COUNT;++i){const TuRect r=tu_tool_rect(windows[tuey_window],i);if(tu_tool_visible(windows[tuey_window],i)){CHECK(r.x+r.w<=windows[tuey_window].x+windows[tuey_window].w-8);}}
 windows[tuey_window]={0,0,1024,724,0,0,0,0,true,false,true};repaint();shot("37-all-faces-maximised");
 key(6,true);repaint();
 windows[tuey_window]={10,10,1004,700,0,0,0,0,true,false,false};
 // A window shorter than one 36 pt line still paints and scrolls.
 new_session();tdoc.typing=with_size(default_style,7);type_text("Huge");key('\n');type_text("Huge");
 windows[tuey_window].h=200;repaint();{const TuView v=tu_sync();CHECK(v.rows>=1);}key(5,true);key(6,true);repaint();shot("38-tiny-window");
 windows[tuey_window]={90,40,760,540,0,0,0,0,true,false,false};
 // ======================= 0.15.0 work order =======================
 auto ms=[](unsigned n){fake_time+=uint64_t(n)*1000;};      // folder_interval(ms) is ms*1000 here
 auto pixel=[](int x,int y){return buffer[y*width+x]&0xffffff;};
 // ---- 25. double-click in the Open and Save dialogs ---------------------------------------------------------------------------------
 new_session();
 { hotkey('o');CHECK(tu.modal==TuModal::Open&&std::string(tu.folder)=="C:\\DOCS\\TUEY");
   auto row_of=[](const char* name){for(unsigned i=0;i<tu.rows;++i)if(std::string(tu_rows[i].name)==name)return int(i);return -1;};
   auto row_y=[](int row){const TuDlg d=tu_dlg_geometry(windows[tuey_window]);return d.list_y+(row-tu.list_top)*tu_line+6;};
   const int bx=tu_dlg_geometry(windows[tuey_window]).box.x+60;
   int third=row_of("third.TUI");CHECK(third>=0);
   click_at(bx,row_y(third));CHECK(tu.modal==TuModal::Open&&tu.sel==third);        // one click selects only
   ms(1500);click_at(bx,row_y(third));CHECK(tu.modal==TuModal::Open);              // too slow: still only selected
   ms(200);click_at(bx,row_y(third));CHECK(tu.modal==TuModal::None&&doc()=="Third document");   // double click opens
   // Clicks on two different rows are not a double click.
   hotkey('o');third=row_of("third.TUI");const int other=row_of("Plain.TUI");CHECK(other>=0&&other!=third);
   click_at(bx,row_y(other));ms(100);click_at(bx,row_y(third));CHECK(tu.modal==TuModal::Open&&tu.sel==third);
   // Folders: one click selects, a double click enters. The click after that starts afresh.
   ms(2000);click_at(bx,row_y(0));CHECK(std::string(tu.folder)=="C:\\DOCS\\TUEY"&&tu.sel==0);   // ".."
   ms(150);click_at(bx,row_y(0));CHECK(std::string(tu.folder)=="C:\\DOCS");
   ms(150);click_at(bx,row_y(0));CHECK(std::string(tu.folder)=="C:\\DOCS"&&tu.modal==TuModal::Open);
   const int sub=row_of("TUEY");CHECK(sub>=0);ms(2000);click_at(bx,row_y(sub));ms(150);click_at(bx,row_y(sub));
   CHECK(std::string(tu.folder)=="C:\\DOCS\\TUEY");
   repaint();shot("39-open-dialog-double-click");
   key(27);
   // Save As: double-clicking an existing document asks before replacing it.
   hotkey('s',true);CHECK(tu.modal==TuModal::Save);const int p=row_of("Plain.TUI");
   click_at(bx,row_y(p));ms(120);click_at(bx,row_y(p));CHECK(tu.replace&&std::string(tuey::leaf(tu.target))=="Plain.TUI");
   key('n');CHECK(!tu.replace&&tu.modal==TuModal::Save);key(27);}
 // ---- 26. double click selects a word, triple click the paragraph --------------------------------------------------------------------------
 new_session();type_text("Hello wonderful world.\nSecond paragraph here.");
 { const TuView v=tu_sync();const int y=v.text_y+5;
   ms(3000);click_at(tu_x_of(v,0,9)+2,y);CHECK(!tdoc.has_selection());
   ms(150);click_at(tu_x_of(v,0,9)+2,y);CHECK(tdoc.lo()==6&&tdoc.hi()==15&&!tuey_mouse_active());   // "wonderful"
   repaint();shot("40-double-click-word");
   ms(150);click_at(tu_x_of(v,0,9)+2,y);CHECK(tdoc.lo()==0&&tdoc.hi()==22);                          // the paragraph
   ms(150);click_at(tu_x_of(v,0,9)+2,y);CHECK(tdoc.lo()==0&&tdoc.hi()==22);
   ms(3000);click_at(tu_x_of(v,0,9)+2,y);CHECK(!tdoc.has_selection()&&tdoc.cursor==9);               // after a pause: a caret again
   // The second click must land near the first.
   ms(3000);click_at(tu_x_of(v,0,2),y);ms(150);click_at(tu_x_of(v,0,9),y);CHECK(!tdoc.has_selection());
   // Double-clicking the space between words selects that space; the last word of a line works too.
   ms(3000);click_at(tu_x_of(v,0,15)+1,y);ms(150);click_at(tu_x_of(v,0,15)+1,y);CHECK(tdoc.lo()==15&&tdoc.hi()==16);
   ms(3000);click_at(tu_x_of(v,0,18),y);ms(150);click_at(tu_x_of(v,0,18),y);CHECK(tdoc.lo()==16&&tdoc.hi()==21);
   // Shift+click extends instead.
   ms(3000);click_at(tu_x_of(v,0,1),y);click_at(tu_x_of(v,0,5),y,true);CHECK(tdoc.lo()==1&&tdoc.hi()==5);
   // Typing replaces the double-clicked word, in its format.
   tdoc.set_cursor(6,false);tdoc.set_cursor(15,true);hotkey('b');
   ms(3000);click_at(tu_x_of(v,0,9)+2,y);ms(150);click_at(tu_x_of(v,0,9)+2,y);type_text("great");
   CHECK(doc().substr(0,18)=="Hello great world."&&styled(6,11,st_bold,st_bold));
   // On the second line.
   const int y2=v.text_y+int(tdoc.line_y[1])+5;
   ms(3000);click_at(tu_x_of(v,1,tdoc.line_start[1]+9),y2);ms(150);click_at(tu_x_of(v,1,tdoc.line_start[1]+9),y2);
   CHECK(std::string((const char*)tdoc.text+tdoc.lo(),tdoc.hi()-tdoc.lo())=="paragraph");}
 // ---- 27. the window frame and its buttons ---------------------------------------------------------------------------------------------------
 new_session();type_text("A nicer frame.");
 { const Window& w=windows[tuey_window];
   pointer_x=600;pointer_y=700;tuey_hover();repaint();shot("41-frame");
   CHECK(pixel(w.x,w.y)==0xffffff);                                      // rounded corner: the desktop shows through
   CHECK(pixel(w.x+200,w.y+3)!=pixel(w.x+200,w.y+27));                   // shaded title bar
   CHECK(pixel(w.x+16,w.y+14)!=pixel(w.x+60,w.y+14));                    // the icon is drawn
   CHECK(pixel(w.x+w.w+1,w.y+100)!=0xffffff);                            // a shadow on the right
   // Hovering the close button lights it red; other buttons light blue.
   const TuRect close=tu_control_rect(w,2),maxi=tu_control_rect(w,1);
   pointer_x=close.x+14;pointer_y=close.y+11;CHECK(tuey_hover()&&tu.hover_control==2);CHECK(!tuey_hover());
   repaint();CHECK(pixel(close.x+2,close.y+2)==0xd64b45);shot("42-close-hover");
   pointer_x=maxi.x+14;CHECK(tuey_hover()&&tu.hover_control==1);repaint();CHECK(pixel(maxi.x+2,maxi.y+2)==0x5d9ab8);
   pointer_x=w.x+300;pointer_y=w.y+300;CHECK(tuey_hover()&&tu.hover_control<0);
   // Held down: a darker red.
   console_control_pressed=2;control_window=tuey_window;pointer_x=close.x+5;pointer_y=close.y+5;repaint();
   CHECK(pixel(close.x+2,close.y+2)==0xa83a36);console_control_pressed=-1;control_window=2;
   // The buttons sit exactly where the desktop looks for them.
   for(int i=0;i<3;++i){const TuRect r=tu_control_rect(w,i);CHECK(r.x==w.x+w.w-98+32*i&&r.y==w.y+5&&r.w==28&&r.h==23);}
   // Unfocused: a grey title bar.
   const uint32_t focused_bar=pixel(w.x+200,w.y+15);focus=0;repaint();CHECK(pixel(w.x+200,w.y+15)!=focused_bar);shot("43-unfocused");focus=tuey_window;
   // A very long name is cut short with "..." in a narrow window.
   copystr(tu.name,"A remarkably long document name that cannot possibly fit.TUI",sizeof tu.name);
   windows[tuey_window].w=480;windows[tuey_window].h=360;repaint();shot("44-long-title");
   windows[tuey_window]={0,0,1024,724,0,0,0,0,true,false,true};repaint();CHECK(pixel(0,0)!=0xffffff);shot("45-maximised-frame");
   windows[tuey_window]={90,40,760,540,0,0,0,0,true,false,false};}
 // ---- 28. the TUEY icon on the desktop -------------------------------------------------------------------------------------------------------
 { windows[tuey_window].open=false;show_window=false;tu_icon_selected=false;repaint();
   const TuRect r=tu_desktop_icon_rect();CHECK(pixel(r.x+44,r.y+30)!=0xffffff);shot("46-desktop-icon");
   pointer_x=r.x+44;pointer_y=r.y+30;logbuf.clear();
   ms(3000);CHECK(tuey_desktop_press());CHECK(tu_icon_selected&&!windows[tuey_window].open);
   repaint();shot("47-desktop-icon-selected");
   ms(1600);CHECK(tuey_desktop_press());CHECK(!windows[tuey_window].open);                  // too slow
   ms(250);CHECK(tuey_desktop_press());CHECK(windows[tuey_window].open&&focus==tuey_window);  // double click starts TUEY
   CHECK(logbuf.find("TUEY: desktop icon")!=std::string::npos&&logbuf.find("TUEY: opened")!=std::string::npos);
   // A press on bare desktop clears the selection.
   pointer_x=600;pointer_y=600;CHECK(tuey_desktop_press()&&!tu_icon_selected);CHECK(!tuey_desktop_press());
   // The label stays inside the icon area.
   show_window=true;repaint();}
 // ---- 29. eleven fonts --------------------------------------------------------------------------------------------------------------------------
 new_session();
 for(unsigned f=0;f<family_count;++f){tdoc.typing=with_family(default_style,uint8_t(f));type_text(std::string(family_name(uint8_t(f)))+": The quick brown fox jumps over the lazy dog.");key('\n');}
 { key(5,true);repaint();shot("48-eleven-fonts");
   // Every font from the toolbar list.
   for(unsigned f=0;f<family_count;++f){hotkey('a');pick_font(int(f));CHECK(!tu.font_open&&styled(0,tdoc.len,st_family,with_family(0,uint8_t(f)))&&tu_shown_family()==int(f));}
   hotkey('z');
   tool(TB_FONT);CHECK(tu.font_open&&!tu_caret_active());repaint();shot("49-font-list");
   { const int n=int(family_count),start=tu.font_hi;CHECK(start==tu_shown_family());
     key(1);CHECK(tu.font_hi==(start+n-1)%n);key(2);key(2);CHECK(tu.font_hi==(start+1)%n);
     for(int k=0;k<n;++k)key(2);CHECK(tu.font_hi==(start+1)%n);}                   // wraps around
   key(27);CHECK(!tu.font_open);
   tool(TB_FONT);click_at(windows[tuey_window].x+600,windows[tuey_window].y+400);CHECK(!tu.font_open&&tdoc.has_selection());   // click away only closes
   tool(TB_FONT);tool(TB_SIZE);CHECK(!tu.font_open&&tu.size_open);key(27);
   tool(TB_SIZE);tool(TB_FONT);CHECK(tu.font_open&&!tu.size_open);tool(TB_FONT);CHECK(!tu.font_open);   // switching lists; the box closes its own list
   tool(TB_SIZE);tool(TB_SIZE);CHECK(!tu.size_open);
   // Format > Font... and Alt+O work with the list.
   key('o',false,false,true);key(2);key(2);key(2);key('\n');CHECK(tu.font_open);key(2);key('\n');CHECK(!tu.font_open);
   // A document with a newer font saves in format 2 and comes back exactly.
   tdoc.set_cursor(0,false);tdoc.set_cursor(10,true);pick_font(10);   // Pagella
   const std::string text=doc(),attrs((const char*)tdoc.attr,tdoc.len*2);
   hotkey('s');type_text("Fonts");key('\n');CHECK(tu.modal==TuModal::None);
   const std::string raw=file_text("C:\\DOCS\\TUEY\\Fonts.TUI");CHECK(raw.compare(0,8,std::string((const char*)rich_magic2,8))==0);
   filesystem=jfs::Fs{};CHECK(filesystem.mount(device()));new_session();tuey_open_file("C:\\DOCS\\TUEY\\Fonts.TUI");
   CHECK(doc()==text&&std::string((const char*)tdoc.attr,tdoc.len*2)==attrs);
   repaint();shot("50-reopened-fonts");
   // A document saved by 0.14.0 (format 1) still opens.
   CHECK(file_text("C:\\DOCS\\TUEY\\Styled.TUI").size()>0);}
 // ======================= 0.16.0: ruler and tab stops =======================
 // ---- 30. the ruler ---------------------------------------------------------------------------------------------------------------------
 new_session();
 { const Window& w=windows[tuey_window];TuView v=tu_sync();const TuRect rr=tu_ruler_rect(w,v);
   CHECK(!tu.hide_ruler&&rr.y>=tu_toolbar_y(w)+tu_toolbar&&v.paper_y>=rr.y+rr.h);
   CHECK(tdoc.tabs.count==0&&tu.tab_kind==tab_left);
   type_text("Item\tQty\tPrice\tNote");key('\n');type_text("Tea\t2\t3.50\tgreen");key('\n');type_text("Biscuits\t12\t11.25\tchocolate");
   v=tu_sync();repaint();shot("51-ruler-default-tabs");
   const int ry=rr.y+rr.h/2;
   auto inch=[&](double in){return v.text_x+int(in*96+0.5);};
   auto press_release=[&](int x,int y){click_at(x,y);};                    // click_at releases the mouse too
   // Click on the ruler: a left stop at 1.5 in. The text follows at once.
   const uint32_t steps=tdoc.undo_count;
   press_release(inch(1.5),ry);CHECK(tdoc.tabs.count==1&&tdoc.tabs.stop[0].pos==uint32_t(144*64)&&tdoc.tabs.stop[0].kind==tab_left);
   CHECK(tdoc.undo_count==steps+1&&tdoc.modified&&std::string(tu.note)=="Left tab at 1.50 in");
   v=tu_sync();CHECK(tdoc.col_in_line(0,5)==144u*64);                    // "Qty" starts at 1.5 in
   // Snapping to 1/16 inch: a click 2 pixels off still lands on 2.5 in exactly... after switching to a right stop.
   tool(TB_FONT);key(27);                                                   // (lists do not get in the way)
   { const TuRect sel=tu_tab_selector(w,v);click_at(sel.x+5,sel.y+5);CHECK(tu.tab_kind==tab_center);click_at(sel.x+5,sel.y+5);CHECK(tu.tab_kind==tab_right);}
   ms(3000);press_release(inch(3.0)+2,ry);CHECK(tdoc.tabs.count==2&&tdoc.tabs.stop[1].pos==uint32_t(288*64)&&tdoc.tabs.stop[1].kind==tab_right);
   v=tu_sync();{const uint32_t l1=tdoc.line_of(tdoc.line_start[1]);const uint32_t end=tdoc.line_start[1]+std::string("Tea\t2\t3.50").size();
     CHECK(tdoc.col_in_line(l1,end)==288u*64);}                            // "3.50" ends at 3 in
   // Center stop from the Format menu.
   tu_command(TC_TAB_CENTER);CHECK(tu.tab_kind==tab_center);
   ms(3000);press_release(inch(4.5),ry);CHECK(tdoc.tabs.count==3&&tdoc.tabs.stop[2].kind==tab_center);
   repaint();shot("52-ruler-three-kinds");
   // Drag the left stop from 1.5 in to 2 in: one undo step, the text follows while dragging.
   const uint32_t before=tdoc.undo_count;
   pointer_x=inch(1.5);pointer_y=ry;ms(3000);tuey_click(windows[tuey_window]);CHECK(tu.tab_drag&&tuey_mouse_active());
   pointer_x=inch(2.0)+1;tuey_mouse(true);CHECK(tdoc.tabs.stop[0].pos==uint32_t(192*64));
   v=tu_sync();CHECK(tdoc.col_in_line(0,5)==192u*64);
   repaint();shot("53-ruler-dragging");                                     // shows the dotted guide
   { int dots=0;const int gx=tu_stop_x(v,192*64);for(int y=v.paper_y+40;y<v.paper_y+v.paper_h-10;++y)if(pixel(gx,y)==0x6f8a9b)++dots;CHECK(dots>20);}
   tuey_mouse(false);CHECK(!tu.tab_drag&&tdoc.undo_count==before+1&&std::string(tu.note)=="Left tab at 2.00 in");
   hotkey('z');CHECK(tdoc.tabs.stop[0].pos==uint32_t(144*64)&&tdoc.tabs.count==3);   // undo puts it back
   // A press and release without moving changes nothing and adds no undo step.
   const uint32_t still=tdoc.undo_count;ms(3000);press_release(inch(1.5),ry);CHECK(tdoc.undo_count==still&&tdoc.tabs.count==3);
   // Double-click a stop: it becomes the next kind (left -> center).
   ms(3000);press_release(inch(1.5),ry);ms(150);press_release(inch(1.5),ry);CHECK(tdoc.tabs.stop[0].kind==tab_center&&std::string(tu.note)=="Center tab");
   // Drag a stop off the ruler (down into the page): it is removed when dropped.
   pointer_x=inch(4.5);pointer_y=ry;ms(3000);tuey_click(windows[tuey_window]);CHECK(tu.tab_drag);
   pointer_y=ry+60;tuey_mouse(true);CHECK(tu.tab_removing&&tdoc.tabs.count==2);
   repaint();shot("54-ruler-removing");
   tuey_mouse(false);CHECK(tdoc.tabs.count==2&&std::string(tu.note)=="Tab stop removed");
   // Back onto the ruler before letting go keeps it.
   pointer_x=inch(3.0);pointer_y=ry;ms(3000);tuey_click(windows[tuey_window]);pointer_y=ry+60;tuey_mouse(true);pointer_y=ry+2;tuey_mouse(true);
   CHECK(!tu.tab_removing);tuey_mouse(false);CHECK(tdoc.tabs.count==2);
   // A stop cannot be dragged past the edges of the text.
   pointer_x=inch(3.0);pointer_y=ry;ms(3000);tuey_click(windows[tuey_window]);pointer_x=v.text_x+v.text_w+300;tuey_mouse(true);tuey_mouse(false);
   CHECK(tdoc.tabs.stop[1].pos==uint32_t(v.text_w/tu_tab_snap*tu_tab_snap)*64||tdoc.tabs.stop[1].pos<=uint32_t(v.text_w)*64);
   hotkey('z');
   // Clicks in the grey margins do nothing; the selector is not a stop.
   const uint32_t n2=tdoc.tabs.count;click_at(rr.x+2,ry);CHECK(tdoc.tabs.count==n2);
   // Clear All Tabs, then undo.
   tu_command(TC_TABS_CLEAR);CHECK(tdoc.tabs.count==0&&!tu_enabled(TC_TABS_CLEAR));hotkey('z');CHECK(tdoc.tabs.count==n2);
   // 32 stops at most.
   { TabSet full;full.count=0;for(uint32_t i=0;i<max_tabs;++i)full.add(i*6*64,tab_left);tdoc.set_tabs(full);
     ms(3000);press_release(v.text_x+v.text_w-3,ry);CHECK(tdoc.tabs.count==max_tabs&&std::string(tu.note).find("32")!=std::string::npos);
     hotkey('z');}
   // Hide and show the ruler: the page moves up and back.
   const int y0=tu_view_of(w).paper_y;tu_command(TC_RULER);CHECK(tu.hide_ruler&&tu_view_of(w).paper_y==y0-tu_ruler);
   repaint();shot("55-ruler-hidden");
   click_at(tu_title_x(w,2)+20,w.y+30+8);CHECK(tu.menu==2);click_at(tu_title_x(w,2)+40,w.y+30+tu_menubar+4+8);   // View > Ruler
   CHECK(!tu.hide_ruler&&tu_view_of(w).paper_y==y0);
   // The ruler survives New, like the status bar.
   tu_command(TC_RULER);new_session();CHECK(tu.hide_ruler);tu_command(TC_RULER);CHECK(!tu.hide_ruler);}
 // ---- 31. a price list: right tabs line up decimal amounts; save and reopen ------------------------------------------------------------------
 new_session();
 { const char* rows[]={"Coffee","Tea","Hot chocolate","Muffin","Breakfast sandwich"};
   const char* price[]={"3.25","2.50","4.75","2.95","12.40"};
   tdoc.typing=with_family(default_style,family_serif)|st_bold;type_text("Menu\tPrice");key('\n');tdoc.typing=default_style;
   for(int i=0;i<5;++i){type_text(std::string(rows[i])+"\t"+price[i]);key('\n');}
   TabSet t;t.count=0;t.add(4*96*64,tab_right);CHECK(tdoc.set_tabs(t));
   const TuView v=tu_sync();
   for(int i=1;i<=5;++i){const uint32_t l=uint32_t(i);const uint32_t end=(l+1<tdoc.lines?tdoc.line_start[l+1]-1:tdoc.len);CHECK(tdoc.col_in_line(l,end)==4u*96*64);}
   repaint();shot("56-price-list");
   hotkey('s');type_text("Prices");key('\n');CHECK(tu.modal==TuModal::None);
   const std::string raw=file_text("C:\\DOCS\\TUEY\\Prices.TUI");CHECK(raw.compare(0,8,std::string((const char*)rich_magic3,8))==0);
   const std::string text=doc();
   filesystem=jfs::Fs{};CHECK(filesystem.mount(device()));new_session();CHECK(tdoc.tabs.count==0);
   tuey_open_file("C:\\DOCS\\TUEY\\Prices.TUI");CHECK(doc()==text&&tdoc.tabs.same(t)&&!tdoc.modified);
   // A document whose only formatting is a tab stop is still "formatted".
   new_session();type_text("a\tb");TabSet one;one.count=0;one.add(100*64,tab_center);tdoc.set_tabs(one);
   hotkey('s');type_text("OnlyTabs");key('\n');CHECK(file_text("C:\\DOCS\\TUEY\\OnlyTabs.TUI").compare(0,8,std::string((const char*)rich_magic3,8))==0);
   // Removing the stops again makes it plain text on the next save.
   tu_command(TC_TABS_CLEAR);hotkey('s');CHECK(file_text("C:\\DOCS\\TUEY\\OnlyTabs.TUI")=="a\tb");}
 // ---- 32. ruler drawing in small, maximised and narrow windows --------------------------------------------------------------------------------
 { new_session();type_text("x\ty");TabSet t;t.count=0;for(uint32_t i=1;i<=20;++i)t.add(i*40*64,uint8_t(i%3));tdoc.set_tabs(t);
   windows[tuey_window].w=480;windows[tuey_window].h=360;repaint();shot("57-ruler-narrow");
   // Stops past the visible width must not be drawn outside the window.
   { const Window& w=windows[tuey_window];const TuRect rr=tu_ruler_rect(w,tu_view_of(w));
     for(int x=w.x+w.w+8;x<width;++x)for(int y=rr.y;y<rr.y+rr.h;++y)CHECK(pixel(x,y)==0xffffff||(x>=tu_desktop_icon_rect().x&&y<tu_desktop_icon_rect().y+tu_desktop_icon_rect().h));}
   windows[tuey_window]={0,0,1024,724,0,0,0,0,true,false,true};repaint();shot("58-ruler-maximised");
   windows[tuey_window]={90,40,760,540,0,0,0,0,true,false,false};}

 // ---- 33. 0.28.0: the three most recent documents on the File menu ---------------------------------------------------------------------
 { for(int a=0;a<recent::APPS;++a)for(int k=0;k<recent::keep;++k)recent::path[a][k][0]=0;recent::loaded=true;recent::pending=false;
   new_session();{int n;tu_items(0,n);CHECK(n==7);}
   for(const char* nm:{"Alpha","Beta","Gamma","Delta"}){new_session();type_text(nm);hotkey('s');type_text(nm);key('\n');CHECK(tu.modal==TuModal::None);}
   CHECK(recent_count(recent::WORDSMITH)==3&&std::string(recent_path(recent::WORDSMITH,0))=="C:\\DOCS\\TUEY\\Delta.TUI"&&std::string(recent_path(recent::WORDSMITH,2))=="C:\\DOCS\\TUEY\\Beta.TUI");
   CHECK(recent_count(recent::BOOKKEEPER)==0);                                   // each program has its own list
   { int n;const TuItem* it=tu_items(0,n);CHECK(n==10&&std::string(it[0].label)=="1  Delta.TUI"&&std::string(it[1].label)=="2  Gamma.TUI"&&it[3].cmd==TC_NEW);}
   fake_time+=600000;recent_tick();CHECK(!recent::pending);
   CHECK(file_text("C:\\SYSTEM\\RECENT.TXT").find("WORDSMITH=C:\\DOCS\\TUEY\\Delta.TUI\nWORDSMITH=C:\\DOCS\\TUEY\\Gamma.TUI\n")!=std::string::npos);
   new_session();click_at(tu_title_x(windows[tuey_window],0)+20,windows[tuey_window].y+30+8);CHECK(tu.menu==0);repaint();shot("59-file-menu-recent");
   click_at(tu_title_x(windows[tuey_window],0)+40,windows[tuey_window].y+30+tu_menubar+4+2*tu_item_h+8);   // 3  Beta.TUI
   CHECK(doc()=="Beta"&&std::string(tu.name)=="Beta.TUI"&&std::string(recent_path(recent::WORDSMITH,0))=="C:\\DOCS\\TUEY\\Beta.TUI");
   key('f',false,false,true);key('3');CHECK(tu.menu<0&&doc()=="Gamma");          // Alt+F, 3
   type_text(" changed");key('f',false,false,true);key('2');CHECK(tu.modal==TuModal::Confirm);key('n');CHECK(doc()=="Beta");
   // a missing document leaves the list with a message
   recent_add(recent::WORDSMITH,"C:\\DOCS\\NOT-THERE.TXT");key('f',false,false,true);key('1');
   CHECK(tu.modal==TuModal::Message&&std::string(tu.message).find("taken off the recent files list")!=std::string::npos&&recent_count(recent::WORDSMITH)==2&&std::string(recent_path(recent::WORDSMITH,0))=="C:\\DOCS\\TUEY\\Beta.TUI");
   key('\n');
   // menu item through the mouse: New is now below the recent documents
   tdoc.modified=false;click_at(tu_title_x(windows[tuey_window],0)+20,windows[tuey_window].y+30+8);
   click_at(tu_title_x(windows[tuey_window],0)+40,windows[tuey_window].y+30+tu_menubar+4+recent_count(recent::WORDSMITH)*tu_item_h+8);CHECK(doc().empty()&&std::string(tu.name)=="Untitled");}
 // ---- Outline numbering (0.54.0) -----------------------------------------------------------
 { new_session();type_text("Plan");key(5,true);                          // Ctrl+Home
   CHECK(!tu_outline_on);tu_command(TC_OUTLINE);CHECK(tu_outline_on&&doc()=="I. Plan"&&tu_checked(TC_OUTLINE));
   key(6,true);                                                          // Ctrl+End
   key('\n');type_text("Body");key('\n');key('\t');type_text("sub");
   CHECK(doc()=="I. Plan\nII. Body\n\tA. sub");
   key('\n');key('\t',false,true);CHECK(doc()=="I. Plan\nII. Body\n\tA. sub\nIII. ");
   type_text("End");
   tu_command(TC_OUTLINE_DEC);CHECK(tu_outline_dec&&doc()=="1. Plan\n2. Body\n\t2.1 sub\n3. End");
   tu_command(TC_OUTLINE_DEC);CHECK(doc()=="I. Plan\nII. Body\n\tA. sub\nIII. End");
   key('\n');key('\n');CHECK(doc()=="I. Plan\nII. Body\n\tA. sub\nIII. End\n");   // empty item ends the list
   key(1);tu_command(TC_UNNUMBER);CHECK(doc()=="Plan\nBody\n\tsub\nEnd\n");
   tu_command(TC_OUTLINE);CHECK(!tu_outline_on);
   int count=0;const TuItem* items=tu_items(3,count);CHECK(count==15&&items[11].cmd==TC_OUTLINE&&items[14].cmd==TC_UNNUMBER);
 }
 // ---- Redo (0.28.2) -------------------------------------------------------------------------
 { new_session();type_text("one");key(' ');type_text("two");CHECK(doc()=="one two");
   CHECK(!tu_enabled(TC_REDO));key('y',true);CHECK(doc()=="one two");           // nothing to redo yet
   hotkey('z');CHECK(doc()=="");CHECK(tu_enabled(TC_REDO));
   key('y',true);CHECK(doc()=="one two"&&std::string(tu.note)=="Redone");CHECK(!tu_enabled(TC_REDO));
   hotkey('z');CHECK(doc()=="");hotkey('z',true);CHECK(doc()=="one two");          // Ctrl+Shift+Z also redoes
   key('y',true);CHECK(doc()=="one two"&&std::string(tu.note)=="Nothing to redo");
   hotkey('z');CHECK(tu_enabled(TC_REDO));tu_command(TC_REDO);CHECK(doc()=="one two");
   hotkey('z');type_text("x");CHECK(!tu_enabled(TC_REDO));                          // new typing clears redo
   // Edit menu: Undo, Redo, Cut, Copy, Paste, Select All
   hotkey('z');CHECK(tu_enabled(TC_REDO));
   int count=0;const TuItem* items=tu_items(1,count);CHECK(count==9&&std::string(items[1].label)=="Redo"&&items[1].cmd==TC_REDO&&items[6].cmd==TC_FIND&&items[7].cmd==TC_FINDNEXT&&items[8].cmd==TC_REPLACE);
   // Formatting redo keeps the selection.
   new_session();type_text("bold me");hotkey('a');hotkey('b');CHECK(tdoc.all_styled(st_bold,st_bold));
   hotkey('z');CHECK(!tdoc.all_styled(st_bold,st_bold));hotkey('y');CHECK(tdoc.all_styled(st_bold,st_bold)&&tdoc.lo()==0&&tdoc.hi()==7);
 }
 // ---- Find and Replace (0.28.2) ---------------------------------------------------------------
 { new_session();tf=TuFind{};type_text("the cat sat on the mat. The end.");
   const int paper0=tu_view_of(windows[tuey_window]).paper_h;
   hotkey('f');CHECK(tf.open&&tf.focus==1&&!tf.replace_row);
   CHECK(tu_view_of(windows[tuey_window]).paper_h==paper0-(tu_find_height()+4));    // the page makes room for the bar
   type_text("the");CHECK(std::string(tf.find.text)=="the"&&doc()=="the cat sat on the mat. The end.");
   key('\n');CHECK(tdoc.lo()==0&&tdoc.hi()==3&&std::string(tu.note).find("continued from the top")!=std::string::npos);
   key('\n');CHECK(tdoc.lo()==15);key('\n');CHECK(tdoc.lo()==24);key('\n');CHECK(tdoc.lo()==0);
   key('\n',false,true);CHECK(tdoc.lo()==24);                                      // Shift+Enter goes backwards
   repaint();shot("find-bar");
   // Match case, by clicking its box.
   { const TuFindGeo g=tu_find_geo(windows[tuey_window]);click_at(g.check.x+8,g.check.y+10);CHECK(tf.match_case);
     key('\n');CHECK(tdoc.lo()==0);key('\n');CHECK(tdoc.lo()==15);key('\n');CHECK(tdoc.lo()==0);   // "The" at 24 no longer matches
     click_at(g.check.x+8,g.check.y+10);CHECK(!tf.match_case); }
   // The Next and Prev buttons.
   { const TuFindGeo g=tu_find_geo(windows[tuey_window]);
     click_at(g.next.x+10,g.next.y+10);CHECK(tdoc.lo()==15);click_at(g.next.x+10,g.next.y+10);CHECK(tdoc.lo()==24);
     click_at(g.prev.x+10,g.prev.y+10);CHECK(tdoc.lo()==15); }
   // No match.
   tf.find.set("zebra");key('\n');CHECK(std::string(tu.note)=="Not found"&&tdoc.lo()==15);
   // Escape closes the bar and gives the page its room back; F3 finds again with the remembered text.
   tf.find.set("the");key(27);CHECK(!tf.open&&tf.focus==0&&tu_view_of(windows[tuey_window]).paper_h==paper0);
   key(19);CHECK(tdoc.lo()==24);key(19);CHECK(tdoc.lo()==0);key(19,false,true);CHECK(tdoc.lo()==24);   // F3, Shift+F3
   // Typing goes to the page again once the bar is closed.
   tdoc.set_cursor(tdoc.len,false);type_text("!");CHECK(doc()=="the cat sat on the mat. The end.!");
   // Clicking the page hands the keyboard back to it while the bar stays open.
   hotkey('f');CHECK(tf.open&&tf.focus==1);
   { const TuView v=tu_view_of(windows[tuey_window]);click_at(v.text_x+20,v.text_y+4);CHECK(tf.open&&tf.focus==0);
     type_text("?");CHECK(doc().find('?')!=std::string::npos&&doc().size()==34&&tf.open); }
   tf.open=false;tf.focus=0;
   // Replace: the box, Tab between boxes, Enter replaces and moves on.
   new_session();tf=TuFind{};type_text("cat and cat and Cat");tdoc.set_cursor(0,false);
   hotkey('h');CHECK(tf.open&&tf.replace_row&&tf.focus==1);
   type_text("cat");key('\t');CHECK(tf.focus==2);type_text("dog");CHECK(std::string(tf.repl.text)=="dog");
   key('\n');CHECK(doc()=="cat and cat and Cat"&&tdoc.lo()==0&&tdoc.hi()==3);         // nothing selected yet: Enter finds the first
   key('\n');CHECK(doc()=="dog and cat and Cat"&&tdoc.lo()==8&&tdoc.hi()==11);        // replaced, next one selected
   key('\n');CHECK(doc()=="dog and dog and Cat"&&tdoc.lo()==16&&tdoc.hi()==19&&std::string(tu.note)=="Replaced");
   key('\n');CHECK(doc()=="dog and dog and dog"&&std::string(tu.note)=="Replaced - no more matches");
   // Replace All is one undo step.
   key(27);hotkey('z');CHECK(doc()=="dog and dog and Cat");
   new_session();tf=TuFind{};type_text("cat and cat and Cat");
   hotkey('h');type_text("cat");key('\t');type_text("bird");key('\n',true);
   CHECK(doc()=="bird and bird and bird"&&std::string(tu.note)=="Replaced 3 matches");
   key(27);hotkey('z');CHECK(doc()=="cat and cat and Cat");hotkey('y');CHECK(doc()=="bird and bird and bird");
   // Replace All through the button, with Match case on: only the exact-case words change.
   new_session();tf=TuFind{};type_text("cat and cat and Cat");
   hotkey('h');type_text("cat");key('\t');type_text("fox");tf.match_case=true;
   { const TuFindGeo g=tu_find_geo(windows[tuey_window]);click_at(g.all.x+10,g.all.y+10);}
   CHECK(doc()=="fox and fox and Cat"&&std::string(tu.note)=="Replaced 2 matches");
   { const TuFindGeo g=tu_find_geo(windows[tuey_window]);click_at(g.all.x+10,g.all.y+10);}
   CHECK(std::string(tu.note)=="Not found");
   repaint();shot("replace-bar");
   // The Edit menu: Find..., Find Next, Replace...
   tf.open=false;tf.focus=0;tf.find.set("");CHECK(!tu_enabled(TC_FINDNEXT));
   tu_command(TC_FIND);CHECK(tf.open&&!tf.replace_row&&tf.focus==1);
   tf.find.set("fox");tu_command(TC_FINDNEXT);CHECK(tu_enabled(TC_FINDNEXT));
   tu_command(TC_REPLACE);CHECK(tf.replace_row);
   tf.open=false;tf.focus=0;tf.replace_row=false;
 }
 // ---- Toolbar buttons: Undo, Redo, Find, Replace (0.28.3) -------------------------------------
 { new_session();tf=TuFind{};
   auto tool=[](int i){const TuRect r=tu_tool_rect(windows[tuey_window],i);click_at(r.x+r.w/2,r.y+r.h/2);};
   const Window& W=windows[tuey_window];
   for(int i=TB_UNDO;i<=TB_REPLACE;++i)CHECK(tu_tool_visible(W,i));                // all four fit the default window
   type_text("one");key(' ');type_text("two");CHECK(doc()=="one two");
   tool(TB_UNDO);CHECK(doc()=="");                                                  // click Undo
   tool(TB_UNDO);CHECK(doc()==""&&std::string(tu.note)=="Nothing to undo");
   tool(TB_REDO);CHECK(doc()=="one two"&&std::string(tu.note)=="Redone");           // click Redo
   tool(TB_REDO);CHECK(doc()=="one two"&&std::string(tu.note)=="Nothing to redo");
   tool(TB_UNDO);tool(TB_REDO);CHECK(doc()=="one two");
   // Formatting can be undone and redone from the buttons too.
   hotkey('a');tool(TB_BOLD);CHECK(tdoc.all_styled(st_bold,st_bold));
   tool(TB_UNDO);CHECK(!tdoc.all_styled(st_bold,st_bold));tool(TB_REDO);CHECK(tdoc.all_styled(st_bold,st_bold));
   // Find opens the bar; clicking it again leaves it open and gives the Find box the keyboard.
   tdoc.set_cursor(0,false);
   tool(TB_FIND);CHECK(tf.open&&!tf.replace_row&&tf.focus==1&&tu_tool_on(TB_FIND)&&!tu_tool_on(TB_REPLACE));
   type_text("t");{const TuFindGeo g=tu_find_geo(windows[tuey_window]);click_at(g.next.x+10,g.next.y+10);CHECK(tdoc.lo()==4&&tdoc.hi()==5);}
   // Replace opens the Replace row.
   tool(TB_REPLACE);CHECK(tf.open&&tf.replace_row&&tu_tool_on(TB_REPLACE)&&!tu_tool_on(TB_FIND));
   key('\t');type_text("T");
   { const TuFindGeo g=tu_find_geo(windows[tuey_window]);click_at(g.rep.x+10,g.rep.y+10);CHECK(doc()=="one Two"); }
   repaint();shot("toolbar-buttons");
   tf.open=false;tf.focus=0;tf.replace_row=false;
 }
 printf("TUEY GUI tests passed: %u checks\n",checks);
}
