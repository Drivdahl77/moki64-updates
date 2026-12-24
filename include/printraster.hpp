// MOKI 64 printing, 0.33.1: pages as dots, for printers that do not take PDF.
//
// The Brother MFC-J895DW (like most AirPrint printers) accepts image/pwg-raster, not PDF. The
// pages are still drawn by include/print.hpp (as PDF drawing commands); this file draws those
// commands onto a 300 dpi grey page and writes the page as PWG raster (PWG 5102.4):
//   "RaS2", then for each page a 1796-byte header and the rows, packed.
// Text uses the same bitmap fonts as the screen (assets/fonts/tuey-fonts.bin), scaled up with
// smooth interpolation, squeezed or stretched so each run is as wide as print.hpp worked out.
// Pure logic: no allocation, no libc, no floating point.  UNVERIFIED on real printers.
#pragma once
#include <stdint.h>
#include "print.hpp"

namespace printdoc {

constexpr uint32_t ras_w=2550,ras_h=3300;              // US Letter at 300 dpi
constexpr uint32_t ras_font_scale=800;                  // 300/96 in 1/256: bitmap fonts are 96 dpi

struct Raster{
 uint8_t* gray=nullptr;                                // ras_w*ras_h bytes, 255 = white
 const tuey::Fonts* fonts=nullptr;
 uint32_t pages=0;
 // 0.66.66, for the print preview: draw in colour, at any size, straight into a picture (0xffRRGGBB pixels).
 // When `rgb` is set it is used instead of `gray`: w x h pixels, `stride` pixels per row, q = the size of one pixel
 // in 1/16 of a hundredth of a point (384 = 300 dpi, the printer's size; the paper is 61200 x 79200 of those hundredths).
 uint32_t* rgb=nullptr;uint32_t w=ras_w,h=ras_h,stride=ras_w,q=384;
 // Only the part of the page from (vx,vy), vw x vh pixels, is drawn (it lands at the start of `rgb`): for a zoomed preview.
 int vx=0,vy=0;uint32_t vw=ras_w,vh=ras_h;
};
// Sets up `r` to draw a whole page `width` pixels wide into `pixels` (rows `stride` apart).
inline void raster_fit(Raster& r,uint32_t* pixels,uint32_t stride,uint32_t width){
 r.rgb=pixels;r.stride=stride;r.q=979200u/width;r.w=uint32_t(uint64_t(61200)*16/r.q);r.h=uint32_t(uint64_t(79200)*16/r.q);
 r.vx=0;r.vy=0;r.vw=r.w;r.vh=r.h;
}

// ---- the drawing commands print.hpp writes ----------------------------------------------------
namespace rasdetail {
struct Pen{
 int64_t fill_gray=0,stroke_gray=0,width=100;           // gray 0..255, width in 1/100 point
 uint32_t fill_rgb=0,stroke_rgb=0;              // the same in colour (0xRRGGBB)
 int cx0=0,cy0=0,cx1=int(ras_w),cy1=int(ras_h);         // clip, device pixels
};
inline uint32_t cur_q=384;                               // the size of a pixel for the page being drawn (Raster::q)
inline int dev(int64_t h){return int((h*32+int64_t(cur_q))/(2*int64_t(cur_q)));}      // 1/100 pt -> pixels, rounded
inline uint32_t pack_rgb(int64_t r100,int64_t g100,int64_t b100){
 auto c=[](int64_t v){return uint32_t(v<0?0:v>100?255:(v*255+50)/100);};
 return c(r100)<<16|c(g100)<<8|c(b100);
}
inline int dev_y(int64_t h){return dev(79200-h);}
inline void clip_box(int& x0,int& y0,int& x1,int& y1,int a,int b,int c,int d){
 if(x0<a){x0=a;}
 if(y0<b){y0=b;}
 if(x1>c){x1=c;}
 if(y1>d){y1=d;}
}
inline void fill_rect(Raster& r,const Pen& p,int x0,int y0,int x1,int y1,uint8_t g,uint32_t rgb){
 clip_box(x0,y0,x1,y1,p.cx0,p.cy0,p.cx1,p.cy1);
 if(r.rgb){for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x)r.rgb[uint32_t(y-r.vy)*r.stride+uint32_t(x-r.vx)]=0xff000000u|rgb;return;}
 for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x)r.gray[uint32_t(y)*ras_w+uint32_t(x)]=g;
}
inline void rect_h(Raster& r,const Pen& p,int64_t x,int64_t y,int64_t w,int64_t h,uint8_t g,uint32_t rgb){
 int x0=dev(x),x1=dev(x+w),y0=dev_y(y+h),y1=dev_y(y);
 if(x1<=x0){x1=x0+1;}                                   // never thinner than one dot
 if(y1<=y0){y1=y0+1;}
 fill_rect(r,p,x0,y0,x1,y1,g,rgb);
}
// One bitmap-font run: pdf_w is how wide print.hpp worked out the run to be (1/100 pt).
inline int64_t draw_run(Raster& r,const Pen& p,uint32_t font,uint32_t pt,int64_t x,int64_t y,const char* s,uint32_t n){
 // returns how far the text moved on (1/100 pt), as the width print.hpp worked out
 if(!r.fonts||!r.fonts->valid()||!n)return 0;
 uint32_t si=0;for(uint32_t k=0;k<tuey::size_count;++k)if(tuey::point_sizes[k]<=pt)si=k;
 tuey::Style st=tuey::Style(si|((font&1)?tuey::st_bold:0)|((font&2)?tuey::st_italic:0));
 st=tuey::with_family(st,uint8_t(font/4>2?0:font/4));
 int64_t pdf_w=0,bmp_w=0;
 for(uint32_t i=0;i<n;++i){const uint8_t c=uint8_t(s[i]);pdf_w+=char_h(font,pt,c);bmp_w+=int64_t(r.fonts->glyph(st,c).advance)*75/64;}
 if(bmp_w<=0)return 0;
 int64_t xs=pdf_w*1024/bmp_w;                                       // glyph width factor, 1/1024
 if(xs<512){xs=512;}
 if(xs>1536){xs=1536;}
 const int64_t fscale=int64_t(307200)/int64_t(cur_q);                 // 800 at 300 dpi
 const int64_t sx=fscale*xs/1024,sy=fscale;
 int64_t pen=x;                                                      // 1/100 pt
 const int64_t base256=(79200-y)*4096/int64_t(cur_q);                               // baseline, 1/256 dot
 for(uint32_t i=0;i<n;++i){
  const uint8_t c=uint8_t(s[i]);const tuey::Glyph g=r.fonts->glyph(st,c);
  if(g.bits&&g.w>0&&g.h>0){
   const int64_t left=pen*4096/int64_t(cur_q)+int64_t(g.x)*sx,top=base256+int64_t(g.y)*sy;
   const int dx0=int((left>>8)),dx1=int(((left+int64_t(g.w)*sx)>>8)+1);
   const int dy0=int((top>>8)),dy1=int(((top+int64_t(g.h)*sy)>>8)+1);
   for(int dy=dy0;dy<dy1;++dy){
    if(dy<p.cy0||dy>=p.cy1)continue;
    const int64_t v=((int64_t(dy)*256+128-top)*256)/sy-128;       // source row, 1/256
    const int y0=int(v>>8),y1=y0+1;const int fy=int(v&255);
    for(int dx=dx0;dx<dx1;++dx){
     if(dx<p.cx0||dx>=p.cx1)continue;
     const int64_t u=((int64_t(dx)*256+128-left)*256)/sx-128;
     const int x0=int(u>>8),x1=x0+1;const int fx=int(u&255);
     auto cov=[&](int sxp,int syp)->int{return(sxp<0||syp<0||sxp>=g.w||syp>=g.h)?0:int(g.coverage(sxp,syp));};
     const int sum=cov(x0,y0)*(256-fx)*(256-fy)+cov(x1,y0)*fx*(256-fy)+cov(x0,y1)*(256-fx)*fy+cov(x1,y1)*fx*fy;
     const int a=(sum*17)>>16;                                      // 0..255
     if(!a)continue;
     if(r.rgb){
      uint32_t& px=r.rgb[uint32_t(dy-r.vy)*r.stride+uint32_t(dx-r.vx)];
      uint32_t out=0xff000000u;
      for(int sh=16;sh>=0;sh-=8){const int old=int((px>>sh)&255),want=int((p.fill_rgb>>sh)&255);out|=uint32_t(old+((want-old)*a)/255)<<sh;}
      px=out;
     }else{
      uint8_t& px=r.gray[uint32_t(dy)*ras_w+uint32_t(dx)];
      px=uint8_t(int(px)+((int(p.fill_gray)-int(px))*a)/255);
     }
    }
   }
  }
  pen+=int64_t(g.advance)*75/64*xs/1024;
 }
 return pdf_w;
}
// A tiny reader for the commands print.hpp writes: BT ET Tf Td Tj, rg G w m l S re f W n q Q.
struct Reader{
 const uint8_t* d;uint32_t n,i=0;
 bool more()const{return i<n;}
 void skip(){while(i<n&&(d[i]==' '||d[i]=='\n'||d[i]=='\r'||d[i]=='\t'))++i;}
};
inline bool is_num_start(uint8_t c){return (c>='0'&&c<='9')||c=='-'||c=='.';}
inline int64_t parse_num(Reader& r){        // "12", "-3.5", "0.07" -> hundredths
 bool neg=false;if(r.d[r.i]=='-'){neg=true;++r.i;}
 int64_t whole=0;while(r.i<r.n&&r.d[r.i]>='0'&&r.d[r.i]<='9')whole=whole*10+(r.d[r.i++]-'0');
 int64_t frac=0;int digits=0;
 if(r.i<r.n&&r.d[r.i]=='.'){++r.i;while(r.i<r.n&&r.d[r.i]>='0'&&r.d[r.i]<='9'){if(digits<2){frac=frac*10+(r.d[r.i]-'0');++digits;}++r.i;}}
 while(digits<2){frac*=10;++digits;}
 const int64_t v=whole*100+frac;return neg?-v:v;
}
} // namespace rasdetail

inline void render_page(Raster& ras,const uint8_t* content,uint32_t n){
 using namespace rasdetail;
 cur_q=ras.q;
 Pen pen;pen.cx1=int(ras.w);pen.cy1=int(ras.h);
 if(ras.rgb){pen.cx0=ras.vx;pen.cy0=ras.vy;pen.cx1=ras.vx+int(ras.vw);pen.cy1=ras.vy+int(ras.vh);
  for(uint32_t y=0;y<ras.vh;++y)for(uint32_t x=0;x<ras.vw;++x)ras.rgb[y*ras.stride+x]=0xffffffffu;}
 else for(uint32_t i=0;i<ras_w*ras_h;++i)ras.gray[i]=255;
 Reader r{content,n};Pen saved[8];uint32_t depth=0;
 int64_t num[8]{};uint32_t nn=0;
 uint32_t font=0,pt=12;int64_t tx=0,ty=0;
 int64_t px0=0,py0=0,px1=0,py1=0;                      // the last moveto/lineto
 int64_t rect[4]{};bool have_rect=false;bool clip_next=false;
 char str[512];uint32_t slen=0;
 auto gray_of=[&](int64_t r100,int64_t g100,int64_t b100)->int64_t{
  const int64_t y=(299*r100+587*g100+114*b100)/1000;
  return y<0?0:y>100?255:(y*255+50)/100;};
 while(r.more()){
  r.skip();if(!r.more())break;
  const uint8_t c=r.d[r.i];
  if(is_num_start(c)){const int64_t v=parse_num(r);if(nn<8)num[nn++]=v;continue;}
  if(c=='/'){                                           // a name: /F3
   ++r.i;uint32_t f=0;if(r.i<r.n&&r.d[r.i]=='F')++r.i;
   while(r.i<r.n&&r.d[r.i]>='0'&&r.d[r.i]<='9')f=f*10+uint32_t(r.d[r.i++]-'0');
   font=f<font_count?f:0;continue;
  }
  if(c=='('){                                           // a string
   ++r.i;slen=0;
   while(r.i<r.n&&r.d[r.i]!=')'){
    uint8_t ch=r.d[r.i++];if(ch=='\\'&&r.i<r.n)ch=r.d[r.i++];
    if(slen<sizeof str)str[slen++]=char(ch);
   }
   if(r.i<r.n){++r.i;}
   continue;
  }
  // an operator word
  char op[4]{};uint32_t k=0;
  while(r.i<r.n&&r.d[r.i]!=' '&&r.d[r.i]!='\n'&&r.d[r.i]!='\r'&&r.d[r.i]!='/'&&r.d[r.i]!='('){if(k<3)op[k++]=char(r.d[r.i]);++r.i;}
  auto is=[&](const char* s){return op[0]==s[0]&&op[1]==s[1]&&(s[1]?op[2]==0:true);};
  if(is("BT")){}
  else if(is("ET")){}
  else if(is("Tf")){if(nn>=1)pt=uint32_t(num[nn-1]/100);}
  else if(is("Td")){if(nn>=2){tx=num[nn-2];ty=num[nn-1];}}
  else if(is("Tj")){tx+=draw_run(ras,pen,font,pt,tx,ty,str,slen);}
  else if(is("rg")){if(nn>=3){pen.fill_gray=gray_of(num[nn-3],num[nn-2],num[nn-1]);pen.fill_rgb=pack_rgb(num[nn-3],num[nn-2],num[nn-1]);}}
  else if(is("G")){if(nn>=1){pen.stroke_gray=num[nn-1]<0?0:num[nn-1]>100?255:(num[nn-1]*255+50)/100;pen.stroke_rgb=pack_rgb(num[nn-1],num[nn-1],num[nn-1]);}}
  else if(is("w")){if(nn>=1)pen.width=num[nn-1];}
  else if(is("m")){if(nn>=2){px0=num[nn-2];py0=num[nn-1];}}
  else if(is("l")){if(nn>=2){px1=num[nn-2];py1=num[nn-1];}}
  else if(is("S")){
   // a straight, horizontal or vertical line of the stroke width (at least 2 dots at 300 dpi)
   int64_t w=pen.width*1600/int64_t(cur_q);                       // 1/100 dots
   if(w<(cur_q>384?100:200)){w=cur_q>384?100:200;}
   const int t=int((w+50)/100);
   if(py0==py1){const int y=dev_y(py0);int xa=dev(px0<px1?px0:px1),xb=dev(px0<px1?px1:px0);fill_rect(ras,pen,xa,y-t/2,xb,y-t/2+t,uint8_t(pen.stroke_gray),pen.stroke_rgb);}
   else{const int x=dev(px0);int ya=dev_y(py0>py1?py0:py1),yb=dev_y(py0>py1?py1:py0);fill_rect(ras,pen,x-t/2,ya,x-t/2+t,yb,uint8_t(pen.stroke_gray),pen.stroke_rgb);}
  }
  else if(is("re")){if(nn>=4){for(int q=0;q<4;++q)rect[q]=num[nn-4+uint32_t(q)];have_rect=true;}}
  else if(is("f")){if(have_rect)rect_h(ras,pen,rect[0],rect[1],rect[2],rect[3],uint8_t(pen.fill_gray),pen.fill_rgb);have_rect=false;}
  else if(is("W")){clip_next=true;}
  else if(is("n")){
   if(clip_next&&have_rect){
    int x0=dev(rect[0]),x1=dev(rect[0]+rect[2]),y0=dev_y(rect[1]+rect[3]),y1=dev_y(rect[1]);
    clip_box(x0,y0,x1,y1,pen.cx0,pen.cy0,pen.cx1,pen.cy1);
    pen.cx0=x0;pen.cy0=y0;pen.cx1=x1;pen.cy1=y1;
   }
   clip_next=false;have_rect=false;
  }
  else if(is("q")){if(depth<8)saved[depth++]=pen;}
  else if(is("Q")){if(depth){const Pen& s=saved[--depth];pen.cx0=s.cx0;pen.cy0=s.cy0;pen.cx1=s.cx1;pen.cy1=s.cy1;}}
  nn=0;
 }
}

// ---- PWG raster output -----------------------------------------------------------------------
inline void be32(uint8_t* h,uint32_t at,uint32_t v){h[at]=uint8_t(v>>24);h[at+1]=uint8_t(v>>16);h[at+2]=uint8_t(v>>8);h[at+3]=uint8_t(v);}
inline void pwg_header(Buf& out,uint32_t total_pages){
 uint8_t h[1796]{};
 const char* sig="PwgRaster";for(uint32_t i=0;sig[i];++i)h[i]=uint8_t(sig[i]);
 const char* size="na_letter_8.5x11in";for(uint32_t i=0;size[i];++i)h[1732+i]=uint8_t(size[i]);
 be32(h,268,0);                 // CutMedia
 be32(h,272,0);                 // Duplex: off
 be32(h,276,300);be32(h,280,300);     // HWResolution
 be32(h,340,1);                 // NumCopies
 be32(h,352,612);be32(h,356,792);     // PageSize in points
 be32(h,372,ras_w);be32(h,376,ras_h);
 be32(h,384,8);be32(h,388,8);be32(h,392,ras_w);
 be32(h,396,0);                 // chunky
 be32(h,400,18);                // sGray
 be32(h,420,1);                 // colours
 be32(h,452,total_pages);       // TotalPageCount (0 if unknown)
 be32(h,456,1);be32(h,460,1);   // CrossFeedTransform, FeedTransform
 be32(h,472,ras_w);be32(h,476,ras_h);   // ImageBoxRight, ImageBoxBottom
 be32(h,480,0xffffff);          // AlternatePrimary: white
 out.bytes(h,sizeof h);
}
// One row, packed: 0..127 repeat the next pixel n+1 times; 129..255 copy 257-n pixels.
inline void pwg_row(Buf& out,const uint8_t* row,uint32_t w){
 uint32_t i=0;
 while(i<w){
  uint32_t run=1;while(i+run<w&&run<128&&row[i+run]==row[i])++run;
  if(run>=2){out.ch(char(run-1));out.ch(char(row[i]));i+=run;continue;}
  uint32_t j=i+1;
  while(j<w&&j-i<128){if(j+1<w&&row[j]==row[j+1])break;++j;}
  const uint32_t cnt=j-i;
  if(cnt==1){out.ch(0);out.ch(char(row[i]));}
  else{out.ch(char(257-cnt));out.bytes(row+i,cnt);}
  i=j;
 }
}
inline void pwg_page(Buf& out,const Raster& r){
 pwg_header(out,0);
 uint32_t y=0;
 while(y<ras_h){
  const uint8_t* row=r.gray+size_t(y)*ras_w;
  uint32_t same=1;
  while(y+same<ras_h&&same<256){
   const uint8_t* next=r.gray+size_t(y+same)*ras_w;bool eq=true;
   for(uint32_t x=0;x<ras_w;++x)if(next[x]!=row[x]){eq=false;break;}
   if(!eq)break;
   ++same;
  }
  out.ch(char(same-1));pwg_row(out,row,ras_w);
  y+=same;
 }
}
// The sink print.hpp calls for each page drawing: render it and append it as a raster page.
inline void raster_sink(void* ctx,const Buf& content,Buf& out){
 Raster& r=*static_cast<Raster*>(ctx);
 render_page(r,content.d,content.n);
 pwg_page(out,r);++r.pages;
}

} // namespace printdoc
