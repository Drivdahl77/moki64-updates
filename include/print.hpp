// MOKI 64 printing (0.23.0): a Wordsmith document as a PDF, and the IPP messages that hand
// it to the print service (CUPS) on the computer MOKI 64 runs on.
//
// Pure logic, like tuey.hpp: no allocation, no libc, no kernel calls. The kernel uses it in
// kernel/print.inc; tests/print.cpp checks it on the host.
//
// The PDF uses the 14 standard PDF fonts, so nothing has to be embedded: serif families print
// as Times, DejaVu Mono as Courier, the rest as Helvetica, each with bold and italic. Lines
// are broken exactly as Wordsmith breaks them for a 6.5 inch wide text column (US Letter
// with 1 inch margins), and every word starts where it does on screen, so tab stops line up.
#pragma once
#define PRINTDOC_AVAILABLE 1   // (kernel/book.inc checks this before it describes a sheet for printing)
#include <stdint.h>
#include "tuey.hpp"

namespace printdoc {

// An output buffer that never writes past its end; `full` says something did not fit.
struct Buf{
 uint8_t* d=nullptr;uint32_t cap=0,n=0;bool full=false;
 void ch(char c){if(n<cap)d[n++]=uint8_t(c);else full=true;}
 void put(const char* s){while(*s)ch(*s++);}
 void bytes(const uint8_t* s,uint32_t k){for(uint32_t i=0;i<k;++i)ch(char(s[i]));}
 void num(uint64_t v){char t[24];int k=0;do{t[k++]=char('0'+v%10);v/=10;}while(v);while(k)ch(t[--k]);}
 void num10(uint64_t v){char t[10];for(int k=9;k>=0;--k){t[k]=char('0'+v%10);v/=10;}for(char c:t)ch(c);}
 // hundredths, written as a decimal number: 1234 -> 12.34
 void fixed(int64_t h){if(h<0){ch('-');h=-h;}num(uint64_t(h/100));ch('.');ch(char('0'+h/10%10));ch(char('0'+h%10));}
 void u16(uint32_t v){ch(char((v>>8)&255));ch(char(v&255));}
};

// ---- the PDF -------------------------------------------------------------------------------
constexpr uint32_t text_width=624*tuey::px64;   // 6.5 inch at 96 pixels per inch
constexpr uint32_t page_pixels=864;             // 9 inch of text per page
constexpr uint32_t font_count=12,first_font=3,first_page=first_font+font_count;
const char* const font_names[font_count]={"Helvetica","Helvetica-Bold","Helvetica-Oblique","Helvetica-BoldOblique",
 "Times-Roman","Times-Bold","Times-Italic","Times-BoldItalic","Courier","Courier-Bold","Courier-Oblique","Courier-BoldOblique"};
inline uint32_t pdf_font(tuey::Style st){
 const uint8_t f=tuey::family_of(st);
 // 1 DejaVu Serif, 4 Liberation Serif, 6 Caladea, 9 Crimson Text, 10 Pagella; 2 DejaVu Mono
 const uint32_t base=f==2?2u:(f==1||f==4||f==6||f==9||f==10)?1u:0u;
 return base*4+((st&tuey::st_bold)?1u:0u)+((st&tuey::st_italic)?2u:0u);
}
inline uint32_t pdf_size(tuey::Style st){return tuey::point_sizes[tuey::size_index(st)];}
// Character widths of the standard fonts (1/1000 of the type size), for ' ' to '~'.
constexpr uint16_t widths[font_count][95]={
 {278,278,355,556,556,889,667,191,333,333,389,584,278,333,278,278,556,556,556,556,556,556,556,556,556,556,278,278,584,584,584,556,1015,667,667,722,722,667,611,778,722,278,500,667,556,833,722,778,667,778,722,667,611,722,667,944,667,667,611,278,278,278,469,556,333,556,556,500,556,556,278,556,556,222,222,500,222,833,556,556,556,556,333,500,278,556,500,722,500,500,500,334,260,334,584}, // Helvetica
 {278,333,474,556,556,889,722,238,333,333,389,584,278,333,278,278,556,556,556,556,556,556,556,556,556,556,333,333,584,584,584,611,975,722,722,722,722,667,611,778,722,278,556,722,611,833,722,778,667,778,722,667,611,722,667,944,667,667,611,333,278,333,584,556,333,556,611,556,611,556,333,611,611,278,278,556,278,889,611,611,611,611,389,556,333,611,556,778,556,556,500,389,280,389,584}, // Helvetica-Bold
 {278,278,355,556,556,889,667,191,333,333,389,584,278,333,278,278,556,556,556,556,556,556,556,556,556,556,278,278,584,584,584,556,1015,667,667,722,722,667,611,778,722,278,500,667,556,833,722,778,667,778,722,667,611,722,667,944,667,667,611,278,278,278,469,556,333,556,556,500,556,556,278,556,556,222,222,500,222,833,556,556,556,556,333,500,278,556,500,722,500,500,500,334,260,334,584}, // Helvetica-Oblique
 {278,333,474,556,556,889,722,238,333,333,389,584,278,333,278,278,556,556,556,556,556,556,556,556,556,556,333,333,584,584,584,611,975,722,722,722,722,667,611,778,722,278,556,722,611,833,722,778,667,778,722,667,611,722,667,944,667,667,611,333,278,333,584,556,333,556,611,556,611,556,333,611,611,278,278,556,278,889,611,611,611,611,389,556,333,611,556,778,556,556,500,389,280,389,584}, // Helvetica-BoldOblique
 {250,333,408,500,500,833,778,180,333,333,500,564,250,333,250,278,500,500,500,500,500,500,500,500,500,500,278,278,564,564,564,444,921,722,667,667,722,611,556,722,722,333,389,722,611,889,722,722,556,722,667,556,611,722,722,944,722,722,611,333,278,333,469,500,333,444,500,444,500,444,333,500,500,278,278,500,278,778,500,500,500,500,333,389,278,500,500,722,500,500,444,480,200,480,541}, // Times-Roman
 {250,333,555,500,500,1000,833,278,333,333,500,570,250,333,250,278,500,500,500,500,500,500,500,500,500,500,333,333,570,570,570,500,930,722,667,722,722,667,611,778,778,389,500,778,667,944,722,778,611,778,722,556,667,722,722,1000,722,722,667,333,278,333,581,500,333,500,556,444,556,444,333,500,556,278,333,556,278,833,556,500,556,556,444,389,333,556,500,722,500,500,444,394,220,394,520}, // Times-Bold
 {250,333,420,500,500,833,778,214,333,333,500,675,250,333,250,278,500,500,500,500,500,500,500,500,500,500,333,333,675,675,675,500,920,611,611,667,722,611,611,722,722,333,444,667,556,833,667,722,611,722,611,500,556,722,611,833,611,556,556,389,278,389,422,500,333,500,500,444,500,444,278,500,500,278,278,444,278,722,500,500,500,500,389,389,278,500,444,667,444,444,389,400,275,400,541}, // Times-Italic
 {250,389,555,500,500,833,778,278,333,333,500,570,250,333,250,278,500,500,500,500,500,500,500,500,500,500,333,333,570,570,570,500,832,667,667,667,722,667,667,722,778,389,500,667,611,889,722,722,611,722,667,556,611,722,667,889,667,611,611,333,278,333,570,500,333,500,500,444,500,444,333,500,556,278,278,500,278,778,556,500,500,500,389,389,278,556,444,667,500,444,389,348,220,348,570}, // Times-BoldItalic
 {600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600}, // Courier
 {600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600}, // Courier-Bold
 {600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600}, // Courier-Oblique
 {600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600,600}, // Courier-BoldOblique
};
// Width of character c in hundredths of a point.
inline int64_t char_h(uint32_t f,uint32_t size,uint8_t c){if(c<32||c>126)c='?';return int64_t(widths[f][c-32])*size/10;}
// Pixel distances (96 per inch) in hundredths of a point (72 per inch), and x in 1/64 pixel.
inline int64_t px_h(uint32_t px){return int64_t(px)*75;}
inline int64_t x_h(uint32_t x64){return 7200+int64_t(x64)*75/64;}

// Draws visual line k of the document with its top `y` pixels below the top margin.
// Lines break where they break on screen. Between tabs the text flows in the PDF font's own
// widths; each piece after a tab starts at its tab stop (right and center stops line up the
// piece's printed width).
inline void line_content(const tuey::Doc& d,uint32_t k,uint32_t y,Buf& p){
 const uint32_t a=d.line_start[k],b0=k+1<d.lines?d.line_start[k+1]:d.len,b=b0<d.len?b0:d.len;
 const int64_t base=79200-7200-px_h(y+d.line_asc[k]);       // the baseline, from the bottom of the page
 struct Bar{int64_t x0,x1;uint32_t size;};
 Bar bars[64];uint32_t nbars=0;
 bool ul=false;Bar cur{};
 auto end_ul=[&]{if(ul){if(nbars<64&&cur.x1>cur.x0)bars[nbars++]=cur;ul=false;}};
 auto mark=[&](bool on,int64_t x0,int64_t x1,uint32_t size){
  if(!on){end_ul();return;}
  if(!ul){ul=true;cur={x0,x1,size};}else{cur.x1=x1;if(size>cur.size)cur.size=size;}
 };
 int64_t pen=7200;uint32_t x=0,i=a;
 while(i<b&&d.text[i]!='\n'){
  int64_t start=pen;
  if(d.text[i]=='\t'){
   const tuey::TabStop s=d.next_stop(x);
   const uint32_t w=d.advance_at(i,x);
   const tuey::Style tst=d.attr[i];
   x+=w;++i;
   start=x_h(x);
   if(s.kind!=tuey::tab_left&&w>1){
    int64_t seg=0;
    for(uint32_t j=i;j<b&&d.text[j]!='\t'&&d.text[j]!='\n';++j)seg+=char_h(pdf_font(d.attr[j]),pdf_size(d.attr[j]),d.text[j]);
    start=x_h(s.pos)-(s.kind==tuey::tab_right?seg:seg/2);
   }
   if(start<pen)start=pen;
   mark((tst&tuey::st_underline)!=0,pen,start,pdf_size(tst));
   pen=start;
   continue;
  }
  // one piece: up to the next tab or the end of the line
  bool open=false;uint32_t font=99,size=0;
  for(;i<b&&d.text[i]!='\t'&&d.text[i]!='\n';++i){
   const uint8_t c=d.text[i];const tuey::Style st=d.attr[i];
   const uint32_t f=pdf_font(st),sz=pdf_size(st);
   if(!open){p.put("BT ");p.fixed(pen);p.ch(' ');p.fixed(base);p.put(" Td ");open=true;}
   if(f!=font||sz!=size){
    if(font!=99)p.put(") Tj ");
    p.put("/F");p.num(f);p.ch(' ');p.num(sz);p.put(" Tf (");font=f;size=sz;
   }
   if(c=='('||c==')'||c=='\\'){p.ch('\\');p.ch(char(c));}
   else p.ch(c>=32&&c<=126?char(c):'?');
   const int64_t w=char_h(f,sz,c);
   mark((st&tuey::st_underline)!=0,pen,pen+w,sz);
   pen+=w;x+=d.advance_at(i,x);
  }
  if(open)p.put(") Tj ET\n");
 }
 end_ul();
 // underlines: a bar about a twentieth of the type size thick, a little below the baseline
 for(uint32_t n=0;n<nbars;++n){
  p.fixed(bars[n].x0);p.ch(' ');p.fixed(base-int64_t(bars[n].size)*12);p.ch(' ');
  p.fixed(bars[n].x1-bars[n].x0);p.ch(' ');p.fixed(int64_t(bars[n].size)*5);p.put(" re f\n");
 }
}

// The parts every PDF here shares: the catalog, the 12 fonts, pages, the cross-reference table.
// Object 1 is the catalog, 2 the page list, 3-14 the fonts, then a page and its drawing each.
struct PdfWriter{
 Buf& out;uint32_t* off;uint32_t max_obj;
 uint32_t next=first_page,pages=0;bool too_big=false;
 // 0.33.1: when `sink` is set, each page's drawing goes to the sink (which appends raster pages to
 // `out`) instead of becoming PDF objects: for printers that do not take PDF.
 void (*sink)(void*,const Buf&,Buf&)=nullptr;void* sink_ctx=nullptr;
 PdfWriter(Buf& o,uint32_t* f,uint32_t m,void (*sk)(void*,const Buf&,Buf&)=nullptr,void* sc=nullptr):out(o),off(f),max_obj(m),sink(sk),sink_ctx(sc){}
 void begin(uint32_t id){off[id]=out.n;out.num(id);out.put(" 0 obj\n");}
 void start(){
  if(sink){out.put("RaS2");return;}                                // PWG raster sync word
  out.put("%PDF-1.4\n%\xE2\xE3\xCF\xD3\n");
  begin(1);out.put("<< /Type /Catalog /Pages 2 0 R >>\nendobj\n");
  for(uint32_t f=0;f<font_count;++f){
   begin(first_font+f);out.put("<< /Type /Font /Subtype /Type1 /BaseFont /");out.put(font_names[f]);
   out.put(" /Encoding /WinAnsiEncoding >>\nendobj\n");
  }
 }
 bool room()const{return next+2<max_obj;}
 // One US Letter page drawn by `content`.
 void page(const Buf& content){
  if(sink){if(content.full){too_big=true;return;}sink(sink_ctx,content,out);++pages;return;}
  if(!room()||content.full){too_big=true;return;}
  begin(next);
  out.put("<< /Type /Page /Parent 2 0 R /MediaBox [0 0 612 792] /Resources << /Font <<");
  for(uint32_t f=0;f<font_count;++f){out.put(" /F");out.num(f);out.ch(' ');out.num(first_font+f);out.put(" 0 R");}
  out.put(" >> >> /Contents ");out.num(next+1);out.put(" 0 R >>\nendobj\n");
  begin(next+1);out.put("<< /Length ");out.num(content.n);out.put(" >>\nstream\n");
  out.bytes(content.d,content.n);out.put("\nendstream\nendobj\n");
  ++pages;next+=2;
 }
 // Returns the number of pages, or 0 when something did not fit.
 uint32_t finish(){
  if(sink)return too_big||out.full||!pages?0:pages;
  begin(2);out.put("<< /Type /Pages /Count ");out.num(pages);out.put(" /Kids [");
  for(uint32_t i=0;i<pages;++i){out.ch(' ');out.num(first_page+2*i);out.put(" 0 R");}
  out.put(" ] >>\nendobj\n");
  const uint32_t xref=out.n;
  out.put("xref\n0 ");out.num(next);out.put("\n0000000000 65535 f \n");
  for(uint32_t i=1;i<next;++i){out.num10(off[i]);out.put(" 00000 n \n");}
  out.put("trailer\n<< /Size ");out.num(next);out.put(" /Root 1 0 R >>\nstartxref\n");out.num(xref);out.put("\n%%EOF\n");
  return too_big||out.full||!pages?0:pages;
 }
};

// Writes the whole document as a PDF into `out`. `page` is scratch space for one page's
// drawing; `off` has room for `max_obj` object offsets. Returns the number of pages, or 0
// when something did not fit. Lays the document out for paper: the caller lays it out for
// the screen again afterwards (layout_valid is cleared).
inline uint32_t make_pdf(tuey::Doc& d,Buf& out,Buf& page,uint32_t* off,uint32_t max_obj,void (*sink)(void*,const Buf&,Buf&)=nullptr,void* sink_ctx=nullptr){
 d.layout(text_width);
 PdfWriter w(out,off,max_obj,sink,sink_ctx);w.start();
 uint32_t k=0;
 while(k<d.lines&&!w.too_big){
  page.n=0;page.full=false;
  const uint32_t top=d.line_y[k],first=k;
  for(;k<d.lines;++k){
   if(k>first&&d.line_y[k]+d.line_height(k)-top>page_pixels)break;
   line_content(d,k,d.line_y[k]-top,page);
  }
  w.page(page);
 }
 d.layout_valid=false;
 return w.finish();
}

// ---- spreadsheets (Bookkeeper) ------------------------------------------------------------
// A sheet prints as its used range with light grid lines, on US Letter with half inch
// margins. Columns and rows keep their on-screen sizes (96 pixels to the inch). A range
// wider or taller than the paper is cut into pages: down first, then across. Column letters
// and row numbers are not printed.
constexpr uint32_t sheet_w_px=720,sheet_h_px=960;   // 7.5 x 10 inch
// What one cell looks like, as the caller reports it.
struct SheetCell{
 char text[400];uint32_t len;           // the text shown on screen (already ### when a number does not fit)
 uint8_t align;                         // 0 left, 1 center, 2 right
 bool number;                           // numbers never run on into the next cell
 tuey::Style style;                     // family, size index, bold, italic, underline
 uint32_t ink,fill;                     // 0xRRGGBB; fill 0xffffff = none
};
inline void rgb_op(Buf& p,uint32_t rgb,const char* op){
 for(int sh=16;sh>=0;sh-=8){const uint32_t v=(rgb>>sh)&255;p.fixed(int64_t(v)*100/255);p.ch(' ');}
 p.put(op);p.ch('\n');
}
// The sheet is reached through `src`, which has:
//   uint32_t rows(), cols()           the used range (rows x cols from A1)
//   uint32_t width(c), height(r)      in pixels
//   bool cell(r,c,SheetCell&)          false for an empty cell (fill is still set)
//   bool has_text(r,c)
template<class Src> inline uint32_t make_sheet_pdf(Src& src,Buf& out,Buf& page,uint32_t* off,uint32_t max_obj,void (*sink)(void*,const Buf&,Buf&)=nullptr,void* sink_ctx=nullptr){
 PdfWriter w(out,off,max_obj,sink,sink_ctx);w.start();
 const uint32_t rows=src.rows(),cols=src.cols();
 static SheetCell cell;
 uint32_t c0=0;
 while(c0<cols&&!w.too_big){
  uint32_t c1=c0,wsum=0;                                        // columns [c0,c1) fit across
  while(c1<cols&&(c1==c0||wsum+src.width(c1)<=sheet_w_px)){wsum+=src.width(c1);++c1;}
  uint32_t r0=0;
  while(r0<rows&&!w.too_big){
   uint32_t r1=r0,hsum=0;
   while(r1<rows&&(r1==r0||hsum+src.height(r1)<=sheet_h_px)){hsum+=src.height(r1);++r1;}
   page.n=0;page.full=false;
   // page coordinates in hundredths of a point: left edge 3600, top edge 79200-3600
   auto X=[&](uint32_t px){return 3600+int64_t(px)*75;};
   auto Y=[&](uint32_t px){return 75600-int64_t(px)*75;};
   // fills, then grid lines, then text
   uint32_t y=0;
   for(uint32_t r=r0;r<r1;++r){
    uint32_t x=0;const uint32_t h=src.height(r);
    for(uint32_t c=c0;c<c1;++c){
     const uint32_t cw=src.width(c);
     src.cell(r,c,cell);
     if(cell.fill!=0xffffff){rgb_op(page,cell.fill,"rg");page.fixed(X(x));page.ch(' ');page.fixed(Y(y+h));page.ch(' ');page.fixed(int64_t(cw)*75);page.ch(' ');page.fixed(int64_t(h)*75);page.put(" re f\n");}
     x+=cw;
    }
    y+=h;
   }
   page.put("0.8 G 0.4 w\n");
   y=0;for(uint32_t r=r0;r<=r1;++r){page.fixed(X(0));page.ch(' ');page.fixed(Y(y));page.put(" m ");page.fixed(X(wsum));page.ch(' ');page.fixed(Y(y));page.put(" l S\n");if(r<r1)y+=src.height(r);}
   uint32_t x=0;for(uint32_t c=c0;c<=c1;++c){page.fixed(X(x));page.ch(' ');page.fixed(Y(0));page.put(" m ");page.fixed(X(x));page.ch(' ');page.fixed(Y(hsum));page.put(" l S\n");if(c<c1)x+=src.width(c);}
   y=0;
   for(uint32_t r=r0;r<r1;++r){
    const uint32_t h=src.height(r);x=0;
    for(uint32_t c=c0;c<c1;++c){
     const uint32_t cw=src.width(c);
     if(src.cell(r,c,cell)&&cell.len){
      const uint32_t f=pdf_font(cell.style),sz=pdf_size(cell.style);
      int64_t tw=0;for(uint32_t i=0;i<cell.len;++i)tw+=char_h(f,sz,uint8_t(cell.text[i]));
      // left-aligned text runs on over empty cells to its right (on this page)
      uint32_t span=cw;
      if(cell.align==0&&!cell.number)for(uint32_t k=c+1;k<c1&&tw>int64_t(span)*75-600&&!src.has_text(r,k);++k)span+=src.width(k);
      const int64_t left=X(x),right=X(x+span),cell_right=X(x+cw);
      const int64_t tx=cell.align==2?cell_right-300-tw:cell.align==1?left+(int64_t(cw)*75-tw)/2:left+300;
      const int64_t base=Y(y+h)+300+int64_t(sz)*22;            // a little above the bottom line
      page.put("q ");page.fixed(left+40);page.ch(' ');page.fixed(Y(y+h)+40);page.ch(' ');
      page.fixed(right-left-80);page.ch(' ');page.fixed(int64_t(h)*75-80);page.put(" re W n\n");
      rgb_op(page,cell.ink,"rg");
      page.put("BT /F");page.num(f);page.ch(' ');page.num(sz);page.put(" Tf ");page.fixed(tx);page.ch(' ');page.fixed(base);page.put(" Td (");
      for(uint32_t i=0;i<cell.len;++i){const uint8_t ch=uint8_t(cell.text[i]);
       if(ch=='('||ch==')'||ch=='\\'){page.ch('\\');page.ch(char(ch));}else page.ch(ch>=32&&ch<=126?char(ch):'?');}
      page.put(") Tj ET\n");
      if(cell.style&tuey::st_underline){page.fixed(tx);page.ch(' ');page.fixed(base-int64_t(sz)*12);page.ch(' ');page.fixed(tw);page.ch(' ');page.fixed(int64_t(sz)*5);page.put(" re f\n");}
      page.put("Q\n");
     }
     x+=cw;
    }
    y+=h;
   }
   w.page(page);
   r0=r1;
  }
  c0=c1;
 }
 return w.finish();
}

// ---- IPP (the Internet Printing Protocol, RFC 8011) ----------------------------------------
constexpr uint16_t op_print_job=0x0002,op_cups_get_default=0x4001;
constexpr uint16_t ipp_not_found=0x0406;
inline void ipp_attr(Buf& b,uint8_t tag,const char* name,const char* value){
 uint32_t n=0,v=0;while(name[n])++n;while(value[v])++v;
 b.ch(char(tag));b.u16(n);b.put(name);b.u16(v);b.put(value);
}
// The start of a request: version 1.1, the operation, an id and the attributes every request carries.
inline void ipp_begin(Buf& b,uint16_t op,uint32_t id){
 b.ch(1);b.ch(1);b.u16(op);b.u16(id>>16);b.u16(id&0xffff);
 b.ch(0x01);                                                   // operation attributes
 ipp_attr(b,0x47,"attributes-charset","utf-8");
 ipp_attr(b,0x48,"attributes-natural-language","en");
}
inline void ipp_end(Buf& b){b.ch(0x03);}
// A printer name CUPS would accept (letters, digits, - _ . @); false otherwise.
inline bool printer_name_ok(const char* s){
 if(!s[0])return false;
 for(uint32_t i=0;s[i];++i){const char c=s[i];if(i>=63)return false;
  if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_'||c=='.'||c=='@'))return false;}
 return true;
}
// The HTTP POST in front of an IPP message of `length` bytes, to CUPS on the computer.
inline void http_head(Buf& b,const char* path,uint32_t length,const char* host="localhost:631"){
 b.put("POST ");b.put(path);b.put(" HTTP/1.1\r\nHost: ");b.put(host);b.put("\r\nContent-Type: application/ipp\r\nContent-Length: ");
 b.num(length);b.put("\r\nUser-Agent: MOKI64/0.27.0\r\nConnection: close\r\n\r\n");
}
// The status code of an IPP response (0x0000-0x00ff: success), or 0xffff when it is too short.
inline uint16_t ipp_status(const uint8_t* r,uint32_t n){return n<8?0xffff:uint16_t(r[2]<<8|r[3]);}
// The first value of the attribute `name` in an IPP response, as text. False if absent.
inline bool ipp_text(const uint8_t* r,uint32_t n,const char* name,char* out,uint32_t cap){
 uint32_t i=8;
 while(i<n){
  const uint8_t tag=r[i++];
  if(tag==0x03)return false;                                   // end of attributes
  if(tag<0x10)continue;                                        // the start of a group
  if(i+2>n)return false;
  const uint32_t nl=uint32_t(r[i]<<8|r[i+1]);i+=2;
  if(i+nl+2>n)return false;
  const uint8_t* nm=r+i;i+=nl;
  const uint32_t vl=uint32_t(r[i]<<8|r[i+1]);i+=2;
  if(i+vl>n)return false;
  bool same=nl>0;
  for(uint32_t k=0;k<nl&&same;++k)same=name[k]==char(nm[k]);
  if(same&&name[nl]==0){
   if(vl+1>cap)return false;
   for(uint32_t k=0;k<vl;++k)out[k]=char(r[i+k]);
   out[vl]=0;return true;
  }
  i+=vl;
 }
 return false;
}

} // namespace printdoc
