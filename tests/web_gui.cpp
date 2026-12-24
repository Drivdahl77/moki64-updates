// Host GUI test for the Browser (0.21.0) and My Network (0.22.0). Compiles the real kernel/web.inc (with tuey.inc
// for its drawing helpers) against a software framebuffer, a RAM-disk JoeFS and - when a
// TAP interface is named - the real network stack (lwIP + the e1000 driver on a simulated
// card) talking to Linux. Screenshots (PPM) go to argv[1].
//   build/web-gui SHOTS            pages that need no network: home, files, keys, mouse
//   build/web-gui SHOTS TAPNAME    also real pages from scripts/net_tap_test.py's web server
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
#include "html.hpp"
#include "netscan.hpp"
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
#include "net_sim.hpp"
asm(".section .rodata\n.global tuey_fonts_blob\ntuey_fonts_blob:\n.incbin \"assets/fonts/tuey-fonts.bin\"\n.global tuey_icon_48\ntuey_icon_48:\n.incbin \"assets/branding/tuey-icon-48.rgba\"\n.global tuey_icon_16\ntuey_icon_16:\n.incbin \"assets/branding/tuey-icon-16.rgba\"\n.global web_icon_48\nweb_icon_48:\n.incbin \"assets/branding/web-icon-48.rgba\"\n.global web_icon_16\nweb_icon_16:\n.incbin \"assets/branding/web-icon-16.rgba\"\n.global lan_icon_48\nlan_icon_48:\n.incbin \"assets/branding/lan-icon-48.rgba\"\n.global lan_icon_16\nlan_icon_16:\n.incbin \"assets/branding/lan-icon-16.rgba\"\n.previous");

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
uint64_t clock_now(){return 1;}
// what kernel/net_commands.inc gives My Network
scan::Scanner netscan;
uint8_t netscan_buffer[64u*1024];
uint32_t net_own_ip(){return net::has_address()?lwip_ntohl(netif_ip4_addr(&net::nif)->addr):0;}
std::string fake_lan;
// run.sh's secure-page helper: scripts/net_tap_test.py puts one on 10.0.2.2 and names its port
bool helper_on=false;   // only in the tests over TAP
uint16_t net_https_port(){const char* p=getenv("MOKI_TEST_HTTPS_HELPER");return helper_on&&p?uint16_t(atoi(p)):0;}
void net_default_lan(char* out,unsigned cap){snprintf(out,cap,"%s",fake_lan.c_str());}
unsigned double_click_limit_ms=1200;
namespace gui{
constexpr int maxw=1920,maxh=1080,panel=44;
static uint32_t buffer[maxw*maxh],screen_buffer[maxw*maxh];
limine_framebuffer canvas{},screen_fb{};limine_framebuffer* screen=nullptr;
int width=1024,height=768;bool dirty=true,menu=false;int menu_item=0;
struct Window {int x,y,w,h,rx,ry,rw,rh;bool open=false,hidden=false,max=false;};
constexpr int navigator_window=0, dialog_window=1, console_window=2, tuey_window=3, book_window=4, settings_window=5, web_window=6, lan_window=7, window_count=8;
Window windows[window_count]={{54,54,720,470,0,0,0,0},{180,145,600,190,0,0,0,0},{300,200,650,350,0,0,0,0},{90,40,760,540,0,0,0,0},{60,24,880,640,0,0,0,0},{150,50,740,560,0,0,0,0},{80,30,860,640,0,0,0,0},{120,60,760,540,0,0,0,0}};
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
int top_window=6;   // the window in front (the Browser or My Network)
int window_at_pointer(){const auto& w=windows[top_window];if(w.open&&!w.hidden&&hit(w.x,w.y,w.w,w.h))return top_window;return -1;}
void fit(Window&w){if(w.w>width-20)w.w=width-20;if(w.h>height-panel-20)w.h=height-panel-20;if(w.x+w.w>width)w.x=width-w.w;if(w.x<0)w.x=0;if(w.y<0)w.y=0;if(w.y>height-panel-w.h)w.y=height-panel-w.h;}
void restore_pointer(){}
void present_pointer(){}
#include "b_drive_stubs.inc"
#include "../kernel/clipboard.inc"
#include "../kernel/tuey.inc"
bool print_busy(){return false;}bool print_room(){return !print_busy();}void print_start(){}void print_sheet(){}   // kernel/print.inc is not part of this test
#include "../kernel/web.inc"
#include "../kernel/lan.inc"
#include "../kernel/context_menu.inc"
#include "../kernel/web_menu.inc"
int console_control_pressed=-1,control_window=2;   // kernel/desktop.inc owns these
}
using namespace gui;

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
constexpr uint32_t desk=0x3f6f8a;
static void repaint(){
 fb=&canvas;box(0,0,width,height,desk);
 if(top_window==web_window){const auto& w=windows[web_window];if(w.open&&!w.hidden){paint_web_frame(w);paint_web(w);}}
 else{const auto& w=windows[lan_window];if(w.open&&!w.hidden){paint_lan_frame(w);paint_lan(w);}}
 box(0,height-panel,width,panel,0x29353f);
 paint_ctx();
 fb=screen;dirty=false;
}
static bool outside_clean(){
 const auto& w=windows[top_window];
 for(int y=0;y<height-panel;++y)for(int x=0;x<width;++x){
  if(w.open&&!w.hidden&&x>=w.x&&x<w.x+w.w+8&&y>=w.y&&y<w.y+w.h+8)continue;
  if(buffer[y*width+x]!=desk){fprintf(stderr,"stray pixel at %d,%d\n",x,y);return false;}
 }
 return true;
}
static uint32_t pixel(int x,int y){return buffer[y*width+x]&0xffffff;}
static void click_at(int x,int y,bool quick=false){fake_time+=quick?100000:5000000;pointer_x=x;pointer_y=y;
 if(top_window==web_window){web_hover();if(window_at_pointer()==web_window)web_click(windows[web_window]);}
 else if(window_at_pointer()==lan_window)lan_click(windows[lan_window]);}
static void key(char c,bool ctrl=false,bool alt=false){key_ctrl=ctrl;key_alt=alt;web_key(c);key_ctrl=key_alt=false;}
static void type(const char* s){for(;*s;++s)key(*s);}
// The desktop loop: run the network and the Browser until the load is over.
static bool settle(uint32_t ms=30000){
 const uint32_t until=sys_now()+ms;
 while(web_loading()&&sys_now()<until){net::poll();if(tap>=0)pump(1);web_tick();}
 return !web_loading();
}
static std::string page_text(){
 std::string s;
 for(uint32_t l=0;l<web_layout.nline;++l){const html::Line& L=web_layout.lines[l];if(l)s+="\n";
  for(uint32_t k=L.first;k<L.first+L.count;++k){const html::Frag& f=web_layout.frags[k];if(!f.len)continue;if(k>L.first)s+=" ";s+=std::string(web_doc.pool+f.text,f.len);}}
 return s;
}
static bool shows(const char* s){return page_text().find(s)!=std::string::npos;}
// Screen position of the first fragment with this text (and a link, if wanted).
static bool find_on_screen(const char* text,int& x,int& y){
 const WebView v=web_view(windows[web_window]);
 for(uint32_t l=0;l<web_layout.nline;++l){const html::Line& L=web_layout.lines[l];
  for(uint32_t k=L.first;k<L.first+L.count;++k){const html::Frag& f=web_layout.frags[k];
   if(f.len==strlen(text)&&memcmp(web_doc.pool+f.text,text,f.len)==0){x=v.px+f.x+2;y=v.py+L.y-web.scroll+L.base-4;return y>=v.py&&y<v.py+v.ph;}}}
 return false;
}
static std::vector<uint8_t> disk(jfs::disk_blocks*jfs::block_size);
static bool dread(void*,uint64_t b,void*o){if(b>=jfs::disk_blocks)return false;memcpy(o,disk.data()+b*4096,4096);return true;}
static bool dwrite(void*,uint64_t b,const void*i){if(b>=jfs::disk_blocks)return false;memcpy(disk.data()+b*4096,i,4096);return true;}
static bool dflush(void*){return true;}

int main(int argc,char**argv){
 shots_dir=argc>1?argv[1]:".";
 setup_framebuffer();
 CHECK(filesystem.format_blank({nullptr,dread,dwrite,dflush}));
 // ---- 1. opening: the home page ----------------------------------------------------------------------
 web_launch();CHECK(windows[web_window].open&&focus==web_window&&logbuf.find("BROWSER: opened")!=std::string::npos);
 CHECK(!web_loading()&&std::string(web.address)=="about:home");
 CHECK(shows("Welcome to the MOKI 64 Browser")&&shows("The first web site")&&shows("FrogFind"));
 CHECK(std::string(web_title_text())=="MOKI 64 Home - Browser");
 repaint();shot("01-home");CHECK(outside_clean());
 { const WebView v=web_view(windows[web_window]);CHECK(pixel(v.px+5,v.py+5)==0xffffff);}
 // headings are bigger than body text
 { uint32_t h1=0,body=0;for(uint32_t l=0;l<web_layout.nline;++l){if(!h1)h1=web_layout.lines[l].h;else if(!body)body=web_layout.lines[l].h;}CHECK(h1>body);}
 // hovering a link shows where it goes; the link turns darker
 { int x,y;CHECK(find_on_screen("FrogFind",x,y));pointer_x=x;pointer_y=y;CHECK(web_hover());CHECK(web.hover_link);
   repaint();shot("02-hover");CHECK(std::string(web_doc.link_address(web.hover_link))=="http://frogfind.com/");}
 // ---- 2. no network: a clear page, not a hang --------------------------------------------------------
 { int x,y;CHECK(find_on_screen("example.com",x,y));click_at(x,y);}
 CHECK(!web_loading()&&shows("No network")&&std::string(web.address)=="http://example.com/");
 CHECK(web.nback==1);
 click_at(web_button_rect(web_view(windows[web_window]),WB_BACK).x+5,web_button_rect(web_view(windows[web_window]),WB_BACK).y+5);
 CHECK(std::string(web.address)=="about:home"&&web.nback==0&&web.nfwd==1);
 key(4,false,true);CHECK(std::string(web.address)=="http://example.com/"&&web.nback==1&&web.nfwd==0);
 key(8);CHECK(std::string(web.address)=="about:home");
 // ---- 3. the address bar -------------------------------------------------------------------------------
 { const TuRect a=web_address_rect(web_view(windows[web_window]));click_at(a.x+20,a.y+10);}
 CHECK(web.editing&&web.fresh);repaint();shot("03-address-selected");
 type("https://secure.example/");CHECK(std::string(web.field.text)=="https://secure.example/");     // typing replaced the old address
 key('\n');CHECK(!web.editing&&shows("Secure page")&&shows("bash run.sh"));
 key('l',true);CHECK(web.editing);key(27);CHECK(!web.editing&&std::string(web.field.text)==web.address);
 key('l',true);type("ftp://x/");key('\n');CHECK(shows("Not a web address"));
 key('l',true);type("D:\\PAGE.HTM");key('\n');CHECK(shows("Drive not available"));
 key('l',true);type("C:\\NOPE.HTM");key('\n');CHECK(shows("File not found"));
 // editing keys
 key('l',true);type("abc");key(3);key(3);key('X');key(6);key('Z');key(5);key(7);CHECK(std::string(web.field.text)=="XbcZ"&&web.field.cursor==0);
 key(8);key(6);key(8);CHECK(std::string(web.field.text)=="Xbc");key(27);
 // ---- 4. a page from drive C: ------------------------------------------------------------------------
 std::string page="<html><head><title>Local &amp; Long</title></head><body><h1>A long page</h1>";
 for(int i=1;i<=150;++i){page+="<p>Paragraph "+std::to_string(i)+" with some words to wrap across the width of the window. ";if(i==75)page+="<a href=\"OTHER.HTM\">Go to the other page</a>";page+="</p>";}
 page+="<pre>  preformatted\n    text</pre><ul><li>one<li>two<ol><li>nested</ol></ul><table><tr><th>Name<th>Size<tr><td>a.txt<td>12</table></body></html>";
 CHECK(filesystem.store_text("C:\\LONG.HTM",page.data(),page.size()));
 CHECK(filesystem.store_text("C:\\OTHER.HTM","<h2>Other</h2><p><a href=\"LONG.HTM\">back to long</a>",50));
 CHECK(filesystem.store_text("C:\\NOTES.TXT","plain\n  text file\n\x01",19));   // a stray control character too
 key('l',true);type("c:\\long.htm");key('\n');
 CHECK(shows("A long page")&&shows("Paragraph 150")&&std::string(web_title_text())=="Local & Long - Browser");
 CHECK(shows("preformatted")&&shows("nested")&&shows("Name")&&shows("a.txt"));
 repaint();shot("04-local-page");CHECK(outside_clean());
 // scrolling: keys, wheel, scroll bar
 const WebView v=web_view(windows[web_window]);
 CHECK(web_max_scroll(v)>2000&&web.scroll==0);
 key(2);CHECK(web.scroll==40);key(1);CHECK(web.scroll==0);key(1);CHECK(web.scroll==0);
 key(13);CHECK(web.scroll==v.ph-40);key(12);CHECK(web.scroll==0);
 key(6);CHECK(web.scroll==web_max_scroll(v));key(5);CHECK(web.scroll==0);
 pointer_x=v.px+100;pointer_y=v.py+100;web_wheel(-2);CHECK(web.scroll==120);web_wheel(5);CHECK(web.scroll==0);
 click_at(v.sb_x+7,v.py+v.ph-5);CHECK(web.scroll==v.ph-40);                      // below the thumb: a page down
 // drag the thumb to the bottom
 { web.scroll=0;click_at(v.sb_x+7,v.py+10);CHECK(web.thumb_drag&&web_mouse_active());pointer_y=v.py+v.ph+50;web_mouse(true);CHECK(web.scroll==web_max_scroll(v));
   repaint();shot("05-scrolled-to-end");web_mouse(false);CHECK(!web.thumb_drag);}
 CHECK(shows("nested"));
 // follow the link in the middle, then come back to the same place
 web.scroll=0;key(6);const int end_scroll=web.scroll;
 { int x,y;key(5);while(!find_on_screen("Go",x,y)&&web.scroll<web_max_scroll(v))key(13);
   CHECK(find_on_screen("Go",x,y));const int at=web.scroll;click_at(x,y);
   CHECK(std::string(web.address)=="c:\\OTHER.HTM"&&shows("Other")&&web.scroll==0);
   key(8);CHECK(std::string(web.address)=="c:\\long.htm"&&web.scroll==at);}
 (void)end_scroll;
 // the right-click menu: over a link, and on the page
 { int x,y;key(5);while(!find_on_screen("Go",x,y)&&web.scroll<web_max_scroll(v))key(13);CHECK(find_on_screen("Go",x,y));
   pointer_x=x;pointer_y=y;CHECK(web_context(windows[web_window]));
   CHECK(ctx.owner==CTX_WEB&&std::string(ctx.items[0].label)=="Open Link"&&std::string(ctx.items[1].label)=="Copy Link Address");
   repaint();shot("10-right-click-link");
   int copy=-1;for(int i=0;i<ctx.count;++i)if(std::string(ctx.items[i].label)=="Copy Link Address")copy=i;
   web_context_run(ctx.items[copy].cmd);ctx_close();CHECK(std::string(clip_text,clip_text_len)=="c:\\OTHER.HTM");
   pointer_x=v.px+v.pw-30;pointer_y=v.py+v.ph-10;CHECK(web_context(windows[web_window]));CHECK(std::string(ctx.items[0].label)=="Back");
   int text=-1;for(int i=0;i<ctx.count;++i)if(std::string(ctx.items[i].label)=="Copy Page Text")text=i;
   web_context_run(ctx.items[text].cmd);ctx_close();
   const std::string t(clip_text,clip_text_len);CHECK(t.find("A long page\nParagraph 1 with")==0&&t.find("* one\n* two\n")!=std::string::npos&&t.find("Name Size")!=std::string::npos);
   pointer_x=v.px+5;pointer_y=v.ty+10;CHECK(!web_context(windows[web_window]));}       // not on the toolbar
 key('l',true);type("C:\\NOTES.TXT");key('\n');CHECK(page_text()=="plain\n  text file");
 // resizing re-flows the page
 key('l',true);type("C:\\LONG.HTM");key('\n');
 const uint32_t lines_wide=web_layout.nline;
 windows[web_window].w=520;repaint();CHECK(web_layout.nline>lines_wide&&web.laid_width==web_view(windows[web_window]).pw);
 shot("06-narrow");CHECK(outside_clean());
 windows[web_window].w=860;repaint();CHECK(web_layout.nline==lines_wide);
 // close and open again: the page is kept
 web_request_close();CHECK(!windows[web_window].open&&logbuf.find("BROWSER: closed")!=std::string::npos);
 web_launch();CHECK(std::string(web.address)=="C:\\LONG.HTM");
 // My Network without a network: a clear note, no scan
 top_window=lan_window;lan_launch();CHECK(windows[lan_window].open);
 { const TuRect r=lan_scan_rect(lan_view(windows[lan_window]));click_at(r.x+10,r.y+10);}
 CHECK(!::netscan.running()&&std::string(lan.note).find("No network card")!=std::string::npos);
 repaint();CHECK(outside_clean());lan_request_close();top_window=web_window;
 printf("Browser and My Network GUI tests passed: %u checks\n",checks);
 if(argc<3)return 0;
 // ---- 5. real pages over the network ------------------------------------------------------------------
 const unsigned before=checks;
 tap_start(argv[2]);helper_on=true;
 key('l',true);type("moki.test:8080/page.html");key('\n');
 CHECK(web_loading());repaint();shot("07-loading");
 CHECK(settle());
 CHECK(std::string(web.address)=="http://moki.test:8080/page.html");
 CHECK(std::string(web_title_text())=="A Test Page - Browser");
 CHECK(shows("Welcome to the test page")&&shows("Cafe")&&shows("\"quoted\"")&&shows("[A photo of a cat]")&&!shows("alert"));
 CHECK(web.status==std::string("Done"));
 repaint();shot("08-network-page");CHECK(outside_clean());
 // a relative link
 { int x,y;CHECK(find_on_screen("second",x,y));click_at(x,y);CHECK(settle());CHECK(std::string(web.address)=="http://moki.test:8080/dir/second.html"&&shows("The second page"));}
 // ../ link back up
 { int x,y;CHECK(find_on_screen("Up",x,y));click_at(x,y);CHECK(settle());CHECK(std::string(web.address)=="http://moki.test:8080/page.html");}
 // a redirect
 key('l',true);type("http://moki.test:8080/old");key('\n');CHECK(settle());CHECK(std::string(web.address)=="http://moki.test:8080/hello.txt"&&shows("Hello from Linux"));
 // a redirect to https
 if(getenv("MOKI_TEST_HTTPS_GOOD")){
  const std::string good=getenv("MOKI_TEST_HTTPS_GOOD"),bad=getenv("MOKI_TEST_HTTPS_BAD");
  // a secure page through the helper, a redirect on it, a link from http to https
  key('l',true);type(("https://localhost:"+good+"/secure.html").c_str());key('\n');CHECK(settle());
  CHECK(shows("A secure test page")&&std::string(web.address)=="https://localhost:"+good+"/secure.html");
  repaint();shot("web-secure");
  key('l',true);type(("https://localhost:"+good+"/moved").c_str());key('\n');CHECK(settle());
  CHECK(shows("A secure test page")&&std::string(web.address)=="https://localhost:"+good+"/secure.html");
  // an untrusted certificate: the page is not opened, and the Browser says why
  key('l',true);type(("https://localhost:"+bad+"/").c_str());key('\n');CHECK(settle());
  CHECK(shows("Not a trusted secure site")&&!shows("A secure test page"));repaint();shot("web-untrusted");
  // a plain page that moves to https://: followed through the helper (moki.test is unknown to the computer)
  key('l',true);type("http://moki.test:8080/secure");key('\n');CHECK(settle());CHECK(shows("Server not found"));
  printf("  Browser https://: a trusted page, a redirect, an untrusted certificate refused\n");
 }else{key('l',true);type("http://moki.test:8080/secure");key('\n');CHECK(settle());CHECK(shows("bash run.sh"));}
 // plain text, a file that is not a page, 404, a server that is not there, a closed port
 key('l',true);type("http://moki.test:8080/chunked");key('\n');CHECK(settle());CHECK(shows("This reply came in three chunks."));
 key('l',true);type("http://moki.test:8080/big.bin");key('\n');CHECK(settle());CHECK(shows("Not a page")&&shows("application/octet-stream"));
 key('l',true);type("http://moki.test:8080/missing");key('\n');CHECK(settle());CHECK(std::string(web.status).find("404")!=std::string::npos);
 key('l',true);type("http://nowhere.test/");key('\n');CHECK(settle());CHECK(shows("Server not found")&&shows("nowhere.test"));
 key('l',true);type("http://10.0.2.2:9/");key('\n');CHECK(settle());CHECK(shows("Cannot connect")&&shows("refused"));
 // Stop (Esc) part way through a big download, then Reload works
 key('l',true);type("http://moki.test:8080/slow.html");key('\n');
 { const uint32_t until=sys_now()+1500;while(sys_now()<until){net::poll();pump(1);web_tick();}}
 CHECK(web_loading());repaint();shot("09-loading-slow");key(27);CHECK(!web_loading()&&std::string(web.status)=="Stopped");
 key(17);CHECK(web_loading());
 { const TuRect r=web_button_rect(web_view(windows[web_window]),WB_RELOAD);click_at(r.x+5,r.y+5);}   // the X button stops too
 CHECK(!web_loading());
 // Home button
 { const TuRect r=web_button_rect(web_view(windows[web_window]),WB_HOME);click_at(r.x+5,r.y+5);}CHECK(std::string(web.address)=="about:home");
 // the back list remembers the trip
 CHECK(web.nback>=8);
 printf("Browser tests over TAP passed: %u checks\n",checks-before);
 // ---- 6. My Network: the pretend home network (router .2, printer .30, desktop .40) ------------------
 const unsigned lan_before=checks;
 top_window=lan_window;fake_lan="10.0.2.0/24";
 lan_launch();CHECK(windows[lan_window].open&&focus==lan_window&&std::string(lan.field.text)=="10.0.2.0/24");
 repaint();shot("11-my-network-empty");CHECK(outside_clean());
 const LanView lv=lan_view(windows[lan_window]);
 { const TuRect r=lan_scan_rect(lv);click_at(r.x+10,r.y+10);}
 CHECK(::netscan.running());
 { const uint32_t until=sys_now()+120000;bool shot_mid=false;
   while(::netscan.running()&&sys_now()<until){net::poll();pump(1);web_tick();lan_tick();if(!shot_mid&&lan.n>=3){repaint();shot("12-my-network-scanning");shot_mid=true;}}}
 CHECK(!::netscan.running()&&lan.n==3);
 repaint();shot("13-my-network-found");CHECK(outside_clean());
 { const scan::Host& r=::netscan.hosts[lan.list[0]];const scan::Host& p=::netscan.hosts[lan.list[1]];const scan::Host& d=::netscan.hosts[lan.list[2]];
   CHECK(r.ip==0x0a000202&&r.kind==scan::K_ROUTER&&p.kind==scan::K_PRINTER&&d.kind==scan::K_WINDOWS);
   CHECK(std::string(p.name)=="LaserJet-Office"&&std::string(p.title)=="HP LaserJet Pro M404dn & Scanner");}
 // keys move the selection; Enter on the printer opens its web page in the Browser
 lan_key(5);CHECK(lan.sel==0);lan_key(2);CHECK(lan.sel==1);
 // a double-click on the printer row
 { const int y=lv.ly+1*lan_row+20;click_at(lv.lx+100,y);click_at(lv.lx+100,y,true);}
 CHECK(windows[web_window].open&&web_loading());CHECK(settle());
 CHECK(std::string(web.address)=="http://10.0.2.30/hp/device/info"&&shows("Status")&&std::string(web_title_text())=="HP LaserJet Pro M404dn & Scanner - Browser");
 // the desktop has no web page: a note instead
 top_window=lan_window;lan_key(6);CHECK(lan.sel==2);lan_key('\n');CHECK(std::string(lan.note)=="This device has no web page to open.");
 // right-click: copy the address, copy the list
 { pointer_x=lv.lx+100;pointer_y=lv.ly+0*lan_row+20;CHECK(lan_context(windows[lan_window]));CHECK(lan.sel==0&&ctx.owner==CTX_LAN);
   repaint();shot("14-my-network-menu");
   for(int i=0;i<ctx.count;++i)if(std::string(ctx.items[i].label)=="Copy Address"){lan_context_run(ctx.items[i].cmd);break;}
   ctx_close();CHECK(std::string(clip_text,clip_text_len)=="10.0.2.2");
   CHECK(lan_context(windows[lan_window]));for(int i=0;i<ctx.count;++i)if(std::string(ctx.items[i].label)=="Copy List"){lan_context_run(ctx.items[i].cmd);break;}
   ctx_close();const std::string t(clip_text,clip_text_len);
   CHECK(t.find("10.0.2.30\tPrinter\tLaserJet-Office\tweb page, IPP printing, raw printing\n")!=std::string::npos);}
 // the network box: typing, a bad address, Esc
 { const TuRect f=lan_field_rect(lv);click_at(f.x+10,f.y+10);CHECK(lan.editing&&lan.fresh);}
 lan_key('x');lan_key('1');lan_key('0');lan_key('.');lan_key('0');CHECK(std::string(lan.field.text)=="10.0");
 lan_key('\n');CHECK(!::netscan.running()&&std::string(lan.note).find("not a network address")!=std::string::npos);
 // Stop part way, then scan again
 { const TuRect f=lan_field_rect(lv);click_at(f.x+10,f.y+10);}for(const char* c="10.0.2.0/24";*c;++c)lan_key(*c);lan_key('\n');CHECK(::netscan.running());
 { const uint32_t until=sys_now()+500;while(sys_now()<until){net::poll();pump(1);lan_tick();}}
 lan_key(27);CHECK(!::netscan.running()&&std::string(lan.note)=="Stopped.");
 lan_key(17);CHECK(::netscan.running());lan_key(27);
 lan_request_close();CHECK(!windows[lan_window].open);
 printf("My Network tests over TAP passed: %u checks\n",checks-lan_before);
 return 0;
}
