// MOKI 64 0.66.14: Wordsmith as a program outside the kernel (stage 2 of moving it out).
// It is the very same window code the kernel has (kernel/tuey.inc, compiled with WS_PROGRAM), so it looks and acts the same.
// This file supplies what that code asks the kernel for: a picture to draw into (copied into the window with the
// canvas call), the file service (calls 20 to 30), the clipboard and the mouse and keys that arrive as events.
// Not yet in this stage: printing, the clipboard keeping its styles between programs (it keeps them inside Wordsmith).
#include "ws_shim.hpp"
#ifndef HOST_SHIM
static_assert(MAIL_ADDR==(5ull<<39)+0x10000000ull,"Wordsmith lives in slot 5: its mail page is 256 MB above 5<<39");   // 0.66.16: 0.66.14 had a digit missing here
#endif
static void ws_rich_push(uint32_t n);static void ws_rich_pull();
#define WS_RICH_PUSH(n) ws_rich_push(n)
#define WS_RICH_PULL() ws_rich_pull()
// ---- printing: the program makes the PDF, the kernel sends it (calls 31 to 34) -------------------------------
bool print_busy(){return sys3(SYS_PRINT_BUSY,0,0,0)!=0;}bool print_room(){return !print_busy();}
static void print_start();
bool tu_update_hover_control(){return false;}

#include "../../kernel/tuey.inc"
#include "../../kernel/ctx_tuey.inc"

// ---- the styled clipboard, printing ------------------------------------------------------------------------
static void ws_rich_push(uint32_t n){sys3(SYS_RICH_PUT,(u64)tclip,(u64)tclip_attr,n);}
static void ws_rich_pull(){
 const u64 n=sys3(SYS_RICH_GET,(u64)tclip,(u64)tclip_attr,tuey::max_clip);
 if(n&&n<=tuey::max_clip){tclip_len=uint32_t(n);tclip_serial=clip_serial_v;}   // still what is on the clipboard: paste it with its styles
 else tclip_serial=clip_serial_v+1;                                            // someone else copied since: paste the plain text
}
static uint8_t ws_pdf[7u<<20];static uint8_t ws_pdf_page[256u<<10];static uint32_t ws_pdf_obj[16384];
static uint8_t ws_dots[printdoc::ras_w*printdoc::ras_h];static printdoc::Raster ws_ras;
static char ws_print_text[512];
// The kernel's answers (sent, or why not) arrive as a note and a message.
static void ws_print_poll(){
 for(int k=0;k<2;++k){
  const u64 kind=sys3(SYS_PRINT_POLL,(u64)ws_print_text,sizeof ws_print_text,0);
  if(kind==1)tu_note(ws_print_text);else if(kind==2)tu_message("Print",ws_print_text);else break;
 }
}
static void ws_print_now(){
 if(!tdoc.len){tu_message("Print","There is nothing to print yet.");return;}
 const u64 mode=sys3(SYS_PRINT_BEGIN,0,0,0);
 if(mode==~0ull){ws_print_poll();return;}
 printdoc::Buf out{ws_pdf,sizeof ws_pdf},page{ws_pdf_page,sizeof ws_pdf_page};
 ws_ras.gray=ws_dots;ws_ras.fonts=&tfonts;ws_ras.pages=0;
 const uint32_t pages=mode==1?printdoc::make_pdf(tdoc,out,page,ws_pdf_obj,16384,printdoc::raster_sink,&ws_ras)
                             :printdoc::make_pdf(tdoc,out,page,ws_pdf_obj,16384);
 tu.follow=true;
 if(!pages){tu_note("Not printed");tu_message("Print","This document is too big to print in one go.");return;}
 sys5(SYS_PRINT_SEND,(u64)ws_pdf,out.n,pages,(u64)tu.name,0);
 ws_print_poll();
}

// ---- print preview (0.66.66) -------------------------------------------------------------------------------------
// File > Print Preview shows each page exactly as it will print, one page at a time. Prev and Next turn the pages, Print
// sends the job to the print queue, Close goes back to the document. The pointer is a magnifying glass over the page:
// each click zooms in (100%, 150%, 200%, back to 100%) and the wheel or arrow keys move around when zoomed.
struct PvCtx{uint32_t want,idx;printdoc::Raster* r;};
static void pv_sink(void* c,const printdoc::Buf& content,printdoc::Buf&){
 PvCtx& p=*static_cast<PvCtx*>(c);
 if(p.idx==p.want)printdoc::render_page(*p.r,content.d,content.n);
 ++p.idx;
}
static struct PvState{bool open=false,ok=false,valid=false;uint32_t page=0,pages=0;int zoom=0,sx=0,sy=0;}pv;
static uint8_t pv_img[canvas_max_w*canvas_max_h];            // the visible part of the page, shrunk or stretched to the window (grey)
constexpr int pv_top=31,pv_bar=44;   // the kernel draws the title bar over the top 31 rows of a program's picture
static const int pv_pct[3]={100,150,200};
struct PvBtn{int x,w;const char* s;};
static const PvBtn pv_btn[4]={{12,90,"Prev"},{110,90,"Next"},{208,90,"Print"},{306,90,"Close"}};
struct PvGeo{int ax,ay,aw,ah,pw,ph,vw,vh,ox,oy;};
// Where the page sits in the window, at the current zoom. Keeps the scroll position inside the page.
static PvGeo pv_geo(){
 PvGeo g{};g.ax=12;g.ay=pv_top+pv_bar+12;g.aw=width-24;g.ah=height-pv_top-pv_bar-24;
 if(g.aw<40||g.ah<40){g.aw=g.aw<40?40:g.aw;g.ah=g.ah<40?40:g.ah;}
 int fw=g.aw;if(int64_t(fw)*79200/61200>g.ah)fw=int(int64_t(g.ah)*61200/79200);
 g.pw=fw*pv_pct[pv.zoom]/100;g.ph=int(int64_t(g.pw)*79200/61200);
 g.vw=g.aw<g.pw?g.aw:g.pw;g.vh=g.ah<g.ph?g.ah:g.ph;
 if(g.vw>canvas_max_w)g.vw=canvas_max_w;if(g.vh>canvas_max_h)g.vh=canvas_max_h;
 g.ox=g.ax+(g.aw-g.vw)/2;g.oy=g.ay;
 if(pv.sx>g.pw-g.vw)pv.sx=g.pw-g.vw;if(pv.sx<0)pv.sx=0;
 if(pv.sy>g.ph-g.vh)pv.sy=g.ph-g.vh;if(pv.sy<0)pv.sy=0;
 return g;
}
// Make page pv.page (and count the pages).
static void pv_make(){
 printdoc::Buf out{ws_pdf,sizeof ws_pdf},page{ws_pdf_page,sizeof ws_pdf_page};
 ws_ras.gray=ws_dots;ws_ras.fonts=&tfonts;ws_ras.pages=0;
 PvCtx c{pv.page,0,&ws_ras};
 pv.pages=printdoc::make_pdf(tdoc,out,page,ws_pdf_obj,16384,pv_sink,&c);
 tu.follow=true;                                    // the screen layout is rebuilt on the next paint
 pv.ok=pv.pages!=0;
 if(pv.ok&&pv.page>=pv.pages){pv.page=pv.pages-1;PvCtx d{pv.page,0,&ws_ras};pv.pages=printdoc::make_pdf(tdoc,out,page,ws_pdf_obj,16384,pv_sink,&d);}
 pv.valid=false;
}
static bool pv_enabled(int i){return i==0?pv.ok&&pv.page>0:i==1?pv.ok&&pv.page+1<pv.pages:i==2?pv.ok:true;}
static void pv_close(){pv.open=false;pv.valid=false;}
void print_preview(){
 if(!tdoc.len){tu_message("Print","There is nothing to print yet.");return;}
 pv.open=true;pv.page=0;pv.zoom=0;pv.sx=pv.sy=0;pv_make();
}
void print_start(){ws_print_now();}                  // File > Print and Ctrl+P print at once
static void pv_press(int i){
 if(!pv_enabled(i))return;
 if(i==0){--pv.page;pv_make();}
 else if(i==1){++pv.page;pv_make();}
 else if(i==2){pv_close();ws_print_now();}
 else pv_close();
}
static bool pv_over_page(int px,int py){
 if(!pv.ok)return false;
 const PvGeo g=pv_geo();return px>=g.ox&&px<g.ox+g.vw&&py>=g.oy&&py<g.oy+g.vh;
}
// A click on the page: the next zoom level, keeping the spot that was clicked under the pointer.
static void pv_zoom_at(int px,int py){
 const PvGeo g=pv_geo();
 const int64_t fx=pv.sx+(px-g.ox),fy=pv.sy+(py-g.oy);
 pv.zoom=(pv.zoom+1)%3;
 const PvGeo h=pv_geo();
 pv.sx=int(fx*h.pw/g.pw)-(px-h.ox);pv.sy=int(fy*h.ph/g.ph)-(py-h.oy);
 pv_geo();pv.valid=false;
}
// The visible part of the page, from the full-size dots (2550 x 3300) down or up to the window.
static void pv_scale(const PvGeo& g){
 for(int y=0;y<g.vh;++y){
  const uint32_t y0=uint32_t(int64_t(pv.sy+y)*printdoc::ras_h/g.ph);uint32_t y1=uint32_t(int64_t(pv.sy+y+1)*printdoc::ras_h/g.ph);if(y1<=y0)y1=y0+1;if(y1>printdoc::ras_h)y1=printdoc::ras_h;
  for(int x=0;x<g.vw;++x){
   const uint32_t x0=uint32_t(int64_t(pv.sx+x)*printdoc::ras_w/g.pw);uint32_t x1=uint32_t(int64_t(pv.sx+x+1)*printdoc::ras_w/g.pw);if(x1<=x0)x1=x0+1;if(x1>printdoc::ras_w)x1=printdoc::ras_w;
   uint32_t sum=0;
   for(uint32_t yy=y0;yy<y1;++yy)for(uint32_t xx=x0;xx<x1;++xx)sum+=ws_dots[yy*printdoc::ras_w+xx];
   pv_img[y*g.vw+x]=uint8_t(sum/((x1-x0)*(y1-y0)));
  }
 }
 pv.valid=true;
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
 if(!pv.ok){tu_label(g.ax,g.ay,"This document is too big to preview.",0xe9eef2);return;}
 box(g.ox+4,g.oy+4,g.vw,g.vh,0x161b20);
 if(!pv.valid)pv_scale(g);
 for(int y=0;y<g.vh;++y){
  if(g.oy+y>=height)break;
  for(int x=0;x<g.vw;++x){
   if(g.ox+x>=width)break;
   const uint32_t v=pv_img[y*g.vw+x];
   buffer[size_t(g.oy+y)*size_t(width)+size_t(g.ox+x)]=0xff000000u|v<<16|v<<8|v;
  }
 }
}
static void pv_scroll(int dx,int dy){pv.sx+=dx;pv.sy+=dy;pv_geo();pv.valid=false;}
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
static void tuey_window_prepare(){windows[tuey_window]=Window{0,0,width,height,true,false,false};}
static void set_pointer(u64 a,u64 b){pointer_x=int(int64_t(a));pointer_y=int(int64_t(b));}
static void set_title(){const char* t=tu_title_text();u64 n=0;while(t[n])++n;sys3(SYS_TITLE,(u64)t,n,0);}
static void paint_all(){
 if(width>canvas_max_w)width=canvas_max_w;if(height>canvas_max_h)height=canvas_max_h;
 tuey_window_prepare();
 tu_clip={0,0,width,height};
 for(size_t i=0;i<size_t(width)*size_t(height);++i)buffer[i]=0xff000000u;
 if(pv.open)pv_paint();else paint_tuey(windows[tuey_window]);
 UBlit b;b.x=0;b.y=0;b.w=width;b.h=height;b.stride=unsigned(width);b.flags=0;b.pixels=(u64)buffer;
 sys5(SYS_BLIT,(u64)&b,0,0,0,0);
 set_title();
}
static void start_up(){
 static uint8_t font_blob[4800000];
 const u64 n=sys3(SYS_FONT_COPY,(u64)font_blob,sizeof font_blob,0);
 if(n==~0ull){sys_log("WORDSMITH: the fonts could not be loaded\n");sys_exit(1);}
 tfonts.blob=font_blob;
 sp_start();                                       // the word list for spell check
 tuey_window_prepare();
 tu_reset();
}
static void after_event(){if(!windows[tuey_window].open){sys3(SYS_QUIT,0,0,0);}}
extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;start_up();}
 key_ctrl=(m->type==PE_KEY)?(m->b&MOD_CTRL)!=0:key_ctrl;
 const bool pv_took=pv.open&&pv_event(m);
 if(!pv_took)switch(m->type){
  case PE_PAINT:width=int(m->a);height=int(m->b);paint_all();break;
  case PE_KEY:key_ctrl=(m->b&MOD_CTRL)!=0;key_alt=(m->b&MOD_ALT)!=0;key_shift=(m->b&MOD_SHIFT)!=0;tuey_window_prepare();tuey_key(char(m->a));after_event();break;
  case PE_DOWN:key_shift=(m->c&MOD_SHIFT)!=0;key_ctrl=(m->c&MOD_CTRL)!=0;key_alt=(m->c&MOD_ALT)!=0;set_pointer(m->a,m->b);tuey_window_prepare();tuey_click(windows[tuey_window]);after_event();break;
  case PE_MOVE:set_pointer(m->a,m->b);tuey_window_prepare();tuey_mouse(true);break;
  case PE_UP:set_pointer(m->a,m->b);tuey_window_prepare();tuey_mouse(false);break;
  case PE_HOVER:set_pointer(m->a,m->b);tuey_window_prepare();m->ret=(tuey_hover()?1u:0u)|(sp_over_misspelled(windows[tuey_window])?2u:0u);break;
  case PE_WHEEL:tuey_window_prepare();tuey_wheel(int(int64_t(m->a)));break;
  case PE_OPEN:{
   tuey_window_prepare();
   const char* path=OPEN_PATH;
   if(path[0])tu_guard(TuAct::OpenPath,path);
   m->ret=1;break;}
  case PE_CLOSE:tuey_window_prepare();tu_guard(TuAct::Close);after_event();break;
  case PE_TICK:{m->ret=0;tuey_window_prepare();
   if(tu_caret_active()&&!menu&&!file_menu){tu.caret=!tu.caret;m->ret=1;}
   break;}
  case PE_PRINT:ws_print_poll();m->ret=1;break;
  case PE_CONTEXT:set_pointer(m->a,m->b);tuey_window_prepare();tu.caret=true;ctx_answer(tuey_context(windows[tuey_window]));break;
  case PE_COMMAND:tuey_window_prepare();tu_command(int(m->a));m->ret=1;after_event();break;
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
