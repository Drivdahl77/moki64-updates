// MOKI 64 0.66.19: Bookkeeper as a program outside the kernel, the same way Wordsmith was moved (apps/user/wordsmith_app.cpp).
// It is the very same window code the kernel has (kernel/book.inc, compiled with BK_PROGRAM), so it looks and acts the same.
// This file supplies what that code asks the kernel for: a picture to draw into, the file service, the clipboard,
// printing, and the mouse and keys that arrive as events.
#define BK_PROGRAM 1
#include "ws_shim.hpp"
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(6ull<<39)+0x10000000ull,"Bookkeeper lives in slot 6: its mail page is 256 MB above 6<<39");
#endif
#include "../../include/book.hpp"
static void ws_rich_push(uint32_t){}
static void ws_rich_pull(){}
#define WS_RICH_PUSH(n) ws_rich_push(n)
#define WS_RICH_PULL() ws_rich_pull()
bool print_busy(){return sys3(SYS_PRINT_BUSY,0,0,0)!=0;}bool print_room(){return !print_busy();}
void print_sheet();
void print_start(){}   // (Wordsmith's printing; unused here)
void print_preview(){}
bool tu_update_hover_control(){return false;}
int tu_control_under_pointer(int){return -1;}   // the title-bar buttons belong to the kernel window
// The kernel's clipboard has a serial number; a program has none, so it takes a fingerprint of the clipboard text instead.
#undef clip_serial
static uint32_t bk_clip_hash(){
 clip_refresh();uint32_t h=2166136261u^clip_text_len;
 for(uint32_t i=0;i<clip_text_len;++i){h^=uint8_t(clip_text[i]);h*=16777619u;}
 return h?h:1;
}
#define clip_serial bk_clip_hash()

#include "../../kernel/tuey.inc"
#include "../../kernel/book.inc"
#include "../../kernel/ctx_book.inc"

// ---- printing: the program makes the PDF (or dots), the kernel sends it (calls 31 to 34) -----------------------
// The program has little spare memory, so printing borrows two big buffers that are idle at that moment:
// the file buffer (the PDF is made in it) and the window picture (the dots for a network printer; it is redrawn afterwards).
static_assert(book::file_buffer>=(7u<<20),"the file buffer must hold a 7 MB PDF");
static_assert(sizeof canvas_px>=printdoc::ras_w*printdoc::ras_h,"the picture must hold a page of dots");
static uint8_t* const bp_pdf=bfile;static uint8_t bp_page[256u<<10];static uint32_t bp_obj[16384];
static uint8_t* const bp_dots=reinterpret_cast<uint8_t*>(canvas_px);static printdoc::Raster bp_ras;
static char bp_text[512];
static void bp_poll(){
 for(int k=0;k<2;++k){
  const u64 kind=sys3(SYS_PRINT_POLL,(u64)bp_text,sizeof bp_text,0);
  if(kind==1)bk_note(bp_text);else if(kind==2)bk_message("Print",bp_text);else break;
 }
}
static void bp_print_now(){
 int lr,lc;bsheet.extent(lr,lc);
 if(lr<0||lc<0){bk_message("Print","There is nothing on this page to print yet.");return;}
 const u64 mode=sys3(SYS_PRINT_BEGIN,0,0,0);
 if(mode==~0ull){bp_poll();return;}
 bk_print_source.nr=uint32_t(lr+1);bk_print_source.nc=uint32_t(lc+1);
 printdoc::Buf out{bp_pdf,7u<<20},page{bp_page,sizeof bp_page};
 bp_ras.gray=bp_dots;bp_ras.fonts=&tfonts;bp_ras.pages=0;
 const uint32_t pages=mode==1?printdoc::make_sheet_pdf(bk_print_source,out,page,bp_obj,16384,printdoc::raster_sink,&bp_ras)
                             :printdoc::make_sheet_pdf(bk_print_source,out,page,bp_obj,16384);
 if(!pages){bk_note("Not printed");bk_message("Print","This page is too big to print in one go.");return;}
 char name[128];copystr(name,bk.name[0]?bk.name:"Untitled",sizeof name);
 if(bsheet.pages.count>1){append(name,sizeof name," - ");append(name,sizeof name,bsheet.pages.name[bsheet.cur]);}
 sys5(SYS_PRINT_SEND,(u64)bp_pdf,out.n,pages,(u64)name,0);
 bp_poll();
}
// ---- print preview (0.66.66) ------------------------------------------------------------------------------------
// File > Print Preview shows each page exactly as it will print, in colour, drawn straight into the window. Prev and Next
// turn the pages, Print sends the job to the print queue, Close goes back to the sheet. The pointer is a magnifying glass
// over the page: each click zooms in (100%, 150%, 200%, back to 100%) and the wheel or arrow keys move around when zoomed.
struct BpvCtx{uint32_t want,idx;printdoc::Raster* r;};
static void bpv_sink(void* c,const printdoc::Buf& content,printdoc::Buf&){
 BpvCtx& p=*static_cast<BpvCtx*>(c);
 if(p.r&&p.idx==p.want)printdoc::render_page(*p.r,content.d,content.n);
 ++p.idx;
}
static struct{bool open=false,ok=false;uint32_t page=0,pages=0;int zoom=0,sx=0,sy=0;}pv;
constexpr int pv_top=31,pv_bar=44;   // the kernel draws the title bar over the top 31 rows of a program's picture
static const int pv_pct[3]={100,150,200};
struct PvBtn{int x,w;const char* s;};
static const PvBtn pv_btn[4]={{12,90,"Prev"},{110,90,"Next"},{208,90,"Print"},{306,90,"Close"}};
struct PvGeo{int ax,ay,aw,ah,pw,ph,vw,vh,ox,oy;};
static PvGeo pv_geo(){
 PvGeo g{};g.ax=12;g.ay=pv_top+pv_bar+12;g.aw=width-24;g.ah=height-pv_top-pv_bar-24;
 if(g.aw<40)g.aw=40;if(g.ah<40)g.ah=40;
 int fw=g.aw;if(int64_t(fw)*79200/61200>g.ah)fw=int(int64_t(g.ah)*61200/79200);
 g.pw=fw*pv_pct[pv.zoom]/100;g.ph=int(int64_t(g.pw)*79200/61200);
 g.vw=g.aw<g.pw?g.aw:g.pw;g.vh=g.ah<g.ph?g.ah:g.ph;
 g.ox=g.ax+(g.aw-g.vw)/2;g.oy=g.ay;
 if(pv.sx>g.pw-g.vw)pv.sx=g.pw-g.vw;if(pv.sx<0)pv.sx=0;
 if(pv.sy>g.ph-g.vh)pv.sy=g.ph-g.vh;if(pv.sy<0)pv.sy=0;
 return g;
}
// Runs the page builder: with `r` it draws page pv.page into it; without, it only counts the pages.
static uint32_t bpv_run(printdoc::Raster* r){
 int lr,lc;bsheet.extent(lr,lc);
 if(lr<0||lc<0)return 0;
 bk_print_source.nr=uint32_t(lr+1);bk_print_source.nc=uint32_t(lc+1);
 printdoc::Buf out{bp_pdf,7u<<20},page{bp_page,sizeof bp_page};
 BpvCtx c{pv.page,0,r};
 return printdoc::make_sheet_pdf(bk_print_source,out,page,bp_obj,16384,bpv_sink,&c);
}
static void pv_count(){pv.pages=bpv_run(nullptr);pv.ok=pv.pages!=0;if(pv.ok&&pv.page>=pv.pages)pv.page=pv.pages-1;}
static bool pv_enabled(int i){return i==0?pv.ok&&pv.page>0:i==1?pv.ok&&pv.page+1<pv.pages:i==2?pv.ok:true;}
static void pv_close(){pv.open=false;}
void print_sheet(){bp_print_now();}                   // File > Print and Ctrl+P print at once
void print_preview_sheet(){
 int lr,lc;bsheet.extent(lr,lc);
 if(lr<0||lc<0){bk_message("Print","There is nothing on this page to print yet.");return;}
 pv.open=true;pv.page=0;pv.zoom=0;pv.sx=pv.sy=0;pv_count();
}
static void pv_press(int i){
 if(!pv_enabled(i))return;
 if(i==0){--pv.page;}
 else if(i==1){++pv.page;}
 else if(i==2){pv_close();bp_print_now();}
 else pv_close();
}
static bool pv_over_page(int px,int py){
 if(!pv.ok)return false;
 const PvGeo g=pv_geo();return px>=g.ox&&px<g.ox+g.vw&&py>=g.oy&&py<g.oy+g.vh;
}
static void pv_zoom_at(int px,int py){
 const PvGeo g=pv_geo();
 const int64_t fx=pv.sx+(px-g.ox),fy=pv.sy+(py-g.oy);
 pv.zoom=(pv.zoom+1)%3;
 const PvGeo h=pv_geo();
 pv.sx=int(fx*h.pw/g.pw)-(px-h.ox);pv.sy=int(fy*h.ph/g.ph)-(py-h.oy);
 pv_geo();
}
static void pv_paint(){
 box(0,0,width,height,0x2b333b);
 box(0,pv_top,width,pv_bar,0x1f262d);
 for(int i=0;i<4;++i){
  const bool on=pv_enabled(i);
  box(pv_btn[i].x,pv_top+7,pv_btn[i].w,30,on?0x354452:0x262e36);
  tu_label(pv_btn[i].x+8,pv_top+12,pv_btn[i].s,on?0xffffff:0x6f7c88,(pv_btn[i].w-12)/10);
 }
 if(pv.ok){
  char t[60];copystr(t,"Page ",sizeof t);char d[16];decimal(pv.page+1,d);append(t,sizeof t,d);append(t,sizeof t," of ");decimal(pv.pages,d);append(t,sizeof t,d);
  append(t,sizeof t,"   ");decimal(uint64_t(pv_pct[pv.zoom]),d);append(t,sizeof t,d);append(t,sizeof t,"%");
  tu_label(414,pv_top+12,t,0xe9eef2);
 }
 const PvGeo g=pv_geo();
 if(!pv.ok){tu_label(g.ax,g.ay,"This page is too big to preview.",0xe9eef2);return;}
 static printdoc::Raster r;r=printdoc::Raster{};
 printdoc::raster_fit(r,buffer+size_t(g.oy)*size_t(width)+size_t(g.ox),uint32_t(width),uint32_t(g.pw));
 r.vx=pv.sx;r.vy=pv.sy;r.vw=uint32_t(g.vw);r.vh=uint32_t(g.vh);
 if(int(r.vw)>int(r.w)-r.vx)r.vw=uint32_t(int(r.w)-r.vx);
 if(int(r.vh)>int(r.h)-r.vy)r.vh=uint32_t(int(r.h)-r.vy);
 r.fonts=&tfonts;
 box(g.ox+4,g.oy+4,g.vw,g.vh,0x161b20);          // the page's shadow
 bpv_run(&r);
}
static void pv_scroll(int dx,int dy){pv.sx+=dx;pv.sy+=dy;pv_geo();}
static void pv_key(char c){
 if(c==27)pv_press(3);
 else if(c=='\n')pv_press(2);
 else if(c==12)pv_press(0);
 else if(c==13)pv_press(1);
 else if(pv.zoom){if(c==1)pv_scroll(0,-40);else if(c==2)pv_scroll(0,40);else if(c==3)pv_scroll(-40,0);else if(c==4)pv_scroll(40,0);}
 else if(c==3||c==1)pv_press(0);
 else if(c==4||c==2)pv_press(1);
}
// While the preview is open it takes every event that is about the window's contents. Returns true when it did.
static bool pv_event(Mail* m){
 switch(m->type){
  case PE_KEY:pv_key(char(m->a));m->ret=1;return true;
  case PE_DOWN:{
   const int px=int(int64_t(m->a)),py=int(int64_t(m->b));
   bool hit=false;
   for(int i=0;i<4;++i)if(px>=pv_btn[i].x&&px<pv_btn[i].x+pv_btn[i].w&&py>=pv_top+7&&py<pv_top+37){pv_press(i);hit=true;break;}
   if(!hit&&pv.open&&pv_over_page(px,py))pv_zoom_at(px,py);
   m->ret=1;return true;}
  case PE_WHEEL:{const int t=int(int64_t(m->a));
   if(pv.zoom)pv_scroll(0,-60*t);else if(t>0)pv_press(0);else if(t<0)pv_press(1);
   m->ret=1;return true;}
  case PE_MOVE:case PE_UP:return true;
  case PE_HOVER:m->ret=pv_over_page(int(int64_t(m->a)),int(int64_t(m->b)))?4u:0u;return true;   // 4 = show the magnifying glass
  case PE_TICK:m->ret=0;return true;
  case PE_CONTEXT:ctx_answer(false);return true;
  case PE_COMMAND:m->ret=1;return true;
  case PE_OPEN:case PE_CLOSE:pv_close();return false;
  default:return false;
 }
}
// ---- events ----------------------------------------------------------------------------------------------
static bool started=false;
static void prepare(){windows[book_window]=Window{0,0,width,height,true,false,false};focus=book_window;}
static void set_pointer(u64 a,u64 b){pointer_x=int(int64_t(a));pointer_y=int(int64_t(b));}
static void set_title(){const char* t=bk_title_text();u64 n=0;while(t[n])++n;sys3(SYS_TITLE,(u64)t,n,0);}
static void paint_all(){
 if(width>canvas_max_w)width=canvas_max_w;if(height>canvas_max_h)height=canvas_max_h;
 prepare();
 tu_clip={0,0,width,height};
 for(size_t i=0;i<size_t(width)*size_t(height);++i)buffer[i]=0xff000000u;
 if(pv.open)pv_paint();else paint_book(windows[book_window]);
 UBlit b;b.x=0;b.y=0;b.w=width;b.h=height;b.stride=unsigned(width);b.flags=0;b.pixels=(u64)buffer;
 sys5(SYS_BLIT,(u64)&b,0,0,0,0);
 set_title();
}
static void start_up(){
 static uint8_t font_blob[4800000];
 const u64 n=sys3(SYS_FONT_COPY,(u64)font_blob,sizeof font_blob,0);
 if(n==~0ull){sys_log("BOOKKEEPER: the fonts could not be loaded\n");sys_exit(1);}
 tfonts.blob=font_blob;
 prepare();
 bk_reset();
}
static void after_event(){if(!windows[book_window].open){sys3(SYS_QUIT,0,0,0);}}
extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;start_up();}
 const bool pv_took=pv.open&&pv_event(m);
 if(!pv_took)switch(m->type){
  case PE_PAINT:width=int(m->a);height=int(m->b);paint_all();break;
  case PE_KEY:key_ctrl=(m->b&MOD_CTRL)!=0;key_alt=(m->b&MOD_ALT)!=0;key_shift=(m->b&MOD_SHIFT)!=0;prepare();book_key(char(m->a));after_event();break;
  case PE_DOWN:key_shift=(m->c&MOD_SHIFT)!=0;key_ctrl=(m->c&MOD_CTRL)!=0;key_alt=(m->c&MOD_ALT)!=0;set_pointer(m->a,m->b);prepare();book_click(windows[book_window]);after_event();break;
  case PE_MOVE:set_pointer(m->a,m->b);prepare();book_mouse(true);break;
  case PE_UP:set_pointer(m->a,m->b);prepare();book_mouse(false);break;
  case PE_HOVER:set_pointer(m->a,m->b);prepare();m->ret=book_hover()?1:0;break;
  case PE_WHEEL:prepare();book_wheel(int(int64_t(m->a)));break;
  case PE_OPEN:{
   prepare();
   const char* path=OPEN_PATH;
   if(path[0])bk_guard(BkAct::OpenPath,path);
   m->ret=1;break;}
  case PE_CLOSE:prepare();if(bk.editing)bk_commit();bk_guard(BkAct::Close);after_event();break;
  case PE_TICK:m->ret=0;break;
  case PE_PRINT:bp_poll();m->ret=1;break;
  case PE_CONTEXT:set_pointer(m->a,m->b);prepare();ctx_answer(book_context(windows[book_window]));break;
  case PE_COMMAND:prepare();bk_command(int(m->a));m->ret=1;after_event();break;
  case PE_CLICK:m->ret=0;break;
 }
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
