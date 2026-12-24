// Host checks for include/printraster.hpp (0.33.1): pages drawn as dots and written as PWG raster.
// Writes build/raster-page1.pgm and build/raster-sheet.pgm so the drawing can be looked at.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "printraster.hpp"
static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){std::printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);++failures;}}while(0)
using namespace printdoc;
static tuey::Fonts fonts;static tuey::Doc doc;static std::vector<uint8_t> blob;
static void add(const char* s,tuey::Style st){
 const uint32_t n=uint32_t(std::strlen(s));std::vector<tuey::Style> a(n,st);
 doc.insert(reinterpret_cast<const uint8_t*>(s),n,tuey::Kind::Other,a.data());
}
static uint32_t be(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
// Decodes one raster page at p (after its header); returns the bytes used or 0 on error.
static size_t decode(const uint8_t* p,size_t n,std::vector<uint8_t>& gray){
 if(n<1796)return 0;
 CHECK(std::memcmp(p,"PwgRaster",10)==0);
 CHECK(be(p+372)==ras_w&&be(p+376)==ras_h&&be(p+384)==8&&be(p+388)==8&&be(p+392)==ras_w&&be(p+400)==18);
 CHECK(be(p+276)==300&&be(p+280)==300&&be(p+352)==612&&be(p+356)==792);
 CHECK(std::memcmp(p+1732,"na_letter_8.5x11in",19)==0);
 size_t at=1796;gray.assign(size_t(ras_w)*ras_h,0);uint32_t y=0;
 while(y<ras_h){
  if(at>=n)return 0;
  const uint32_t reps=uint32_t(p[at++])+1;
  std::vector<uint8_t> row;
  while(row.size()<ras_w){
   if(at>=n)return 0;
   const uint8_t c=p[at++];
   if(c<=127){if(at>=n)return 0;for(uint32_t k=0;k<=c;++k)row.push_back(p[at]);++at;}
   else if(c==128){while(row.size()<ras_w)row.push_back(255);}
   else{const uint32_t cnt=257-c;if(at+cnt>n)return 0;for(uint32_t k=0;k<cnt;++k)row.push_back(p[at+k]);at+=cnt;}
  }
  if(row.size()!=ras_w)return 0;
  for(uint32_t k=0;k<reps&&y<ras_h;++k,++y)std::memcpy(&gray[size_t(y)*ras_w],row.data(),ras_w);
 }
 return at;
}
static void pgm(const char* name,const uint8_t* g){
 FILE* f=std::fopen(name,"wb");if(!f)return;std::fprintf(f,"P5\n%u %u\n255\n",ras_w,ras_h);std::fwrite(g,1,size_t(ras_w)*ras_h,f);std::fclose(f);
}
struct Src{
 uint32_t rows(){return 4;}uint32_t cols(){return 3;}
 uint32_t width(uint32_t){return 150;}uint32_t height(uint32_t){return 24;}
 bool has_text(uint32_t r,uint32_t c){return r<3&&c<3;}
 bool cell(uint32_t r,uint32_t c,SheetCell& x){
  x.fill=(r==0)?0xc8dcf0:0xffffff;x.ink=0x000000;x.style=tuey::default_style;x.align=c==2?2:0;x.number=c==2;x.len=0;x.text[0]=0;
  if(r>=3)return false;
  const char* t=r==0?"Item":c==0?"Coffee":c==1?"Beans":"1,234.50";std::strcpy(x.text,t);x.len=uint32_t(std::strlen(t));return true;
 }
};
int main(){
 FILE* f=std::fopen("assets/fonts/tuey-fonts.bin","rb");CHECK(f!=nullptr);if(!f)return 1;
 std::fseek(f,0,SEEK_END);blob.resize(size_t(std::ftell(f)));std::fseek(f,0,SEEK_SET);
 CHECK(std::fread(blob.data(),1,blob.size(),f)==blob.size());std::fclose(f);
 fonts=tuey::Fonts{blob.data()};doc.clear();doc.set_metrics(tuey::font_metrics(fonts));
 const tuey::Style plain=tuey::default_style;
 add("A raster test page\n",tuey::Style(tuey::with_size(tuey::with_family(0,tuey::family_serif),6)|tuey::st_bold));
 add("Plain, ",plain);add("bold",plain|tuey::st_bold);add(", ",plain);add("italic",plain|tuey::st_italic);add(" and ",plain);add("underlined",plain|tuey::st_underline);add(".\n",plain);
 for(int i=1;i<=60;++i){char l[120];std::snprintf(l,sizeof l,"Line %d of a long document that should run onto a second page.\n",i);add(l,plain);}
 static std::vector<uint8_t> gray(size_t(ras_w)*ras_h);
 Raster ras;ras.gray=gray.data();ras.fonts=&fonts;
 static uint8_t out_d[8u<<20],page_d[256u<<10];static uint32_t off[4096];
 // the same document as a PDF, to compare the page count
 Buf pdf{new uint8_t[1u<<20],1u<<20},pg{page_d,sizeof page_d};
 const uint32_t pdf_pages=make_pdf(doc,pdf,pg,off,4096);
 Buf out{out_d,sizeof out_d};pg.n=0;pg.full=false;
 const uint32_t pages=make_pdf(doc,out,pg,off,4096,raster_sink,&ras);
 CHECK(pages==pdf_pages&&pages==2&&ras.pages==2&&!out.full);
 CHECK(std::memcmp(out.d,"RaS2",4)==0);
 std::vector<uint8_t> p1,p2;
 const size_t used1=decode(out.d+4,out.n-4,p1);CHECK(used1>0);
 const size_t used2=decode(out.d+4+used1,out.n-4-used1,p2);CHECK(used2>0&&4+used1+used2==out.n);
 CHECK(p2==gray);                                                  // the last page drawn is the second page
 // page 1: dark text inside the margins, margins white
 uint32_t dark=0,margin_dark=0,top_dark=0;
 for(uint32_t y=0;y<ras_h;++y)for(uint32_t x=0;x<ras_w;++x){
  if(p1[size_t(y)*ras_w+x]<128){++dark;if(x<290||x>2260||y<290||y>3010)++margin_dark;if(y<400&&x>=290)++top_dark;}
 }
 std::printf("page 1: %u dark dots, %u in margins, %u in the first lines\n",dark,margin_dark,top_dark);
 CHECK(dark>20000&&margin_dark==0&&top_dark>1000);
 // a sheet
 Src src;pg.n=0;pg.full=false;Buf sheet{new uint8_t[1u<<20],1u<<20};
 const uint32_t sp=make_sheet_pdf(src,sheet,pg,off,4096,raster_sink,&ras);CHECK(sp==1);
 std::vector<uint8_t> s1;CHECK(decode(sheet.d+4,sheet.n-4,s1)>0&&s1==gray);
 // header row fill (0xc8dcf0 -> light grey) inside the first cell, below the text; white elsewhere; a grid line
 auto at=[&](int x,int y){return s1[size_t(y)*ras_w+size_t(x)];};
 const int cx=3600/24+10,cy=(79200-75600)/24+5;    // 10 dots into the first cell, 5 below the top edge
 CHECK(at(cx,cy)>180&&at(cx,cy)<235);
 CHECK(at(cx,cy+24*3125/1000+90)==255);                // below the header row, inside row 1: white
 uint32_t grid=0;for(int y=0;y<int(ras_h);++y)if(at(cx+70,y)<230&&at(cx+70,y)>150)++grid;CHECK(grid>0);
 pgm("build/raster-page1.pgm",p1.data());pgm("build/raster-sheet.pgm",s1.data());
 // pwg_row round trip on awkward rows
 for(int t=0;t<200;++t){
  std::vector<uint8_t> row(ras_w);uint32_t seed=uint32_t(t)*2654435761u+1;
  for(uint32_t x=0;x<ras_w;++x){seed=seed*1664525u+1013904223u;row[x]=(t%3==0)?uint8_t(seed>>24):(t%3==1)?uint8_t((seed>>28)*17):uint8_t(x/(7+uint32_t(t)%50)*9);}
  static uint8_t buf[8192];Buf b{buf,sizeof buf};pwg_row(b,row.data(),ras_w);
  std::vector<uint8_t> back;size_t a=0;
  while(back.size()<ras_w){const uint8_t c=buf[a++];if(c<=127){for(uint32_t k=0;k<=c;++k)back.push_back(buf[a]);++a;}else{for(uint32_t k=0;k<257u-c;++k)back.push_back(buf[a+k]);a+=257u-c;}}
  CHECK(back==row&&a==b.n);
 }
 std::printf("print raster: %d checks, %d failures\n",checks,failures);
 return failures?1:0;
}
