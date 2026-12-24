// Host checks for include/print.hpp (Wordsmith printing, 0.23.0).
// Writes build/print-test.pdf (a styled two-page document) for test-print.sh to check
// with qpdf and pdftotext, and checks the IPP messages byte by byte.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include "print.hpp"

static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){std::printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);++failures;}}while(0)

static tuey::Fonts fonts;
static tuey::Doc doc;
static std::vector<uint8_t> blob;

static void add(const char* s,tuey::Style st){
 const uint32_t n=uint32_t(std::strlen(s));std::vector<tuey::Style> a(n,st);
 doc.insert(reinterpret_cast<const uint8_t*>(s),n,tuey::Kind::Other,a.data());
}

int main(){
 FILE* f=std::fopen("assets/fonts/tuey-fonts.bin","rb");CHECK(f!=nullptr);if(!f)return 1;
 std::fseek(f,0,SEEK_END);blob.resize(size_t(std::ftell(f)));std::fseek(f,0,SEEK_SET);
 CHECK(std::fread(blob.data(),1,blob.size(),f)==blob.size());std::fclose(f);
 fonts=tuey::Fonts{blob.data()};
 doc.clear();doc.set_metrics(tuey::font_metrics(fonts));

 const tuey::Style plain=tuey::default_style;
 const tuey::Style head=tuey::Style(tuey::with_size(tuey::with_family(0,tuey::family_serif),6)|tuey::st_bold);
 add("Printing from Wordsmith (test)\n",head);
 add("Plain text, then ",plain);add("bold",plain|tuey::st_bold);add(", ",plain);
 add("italic",plain|tuey::st_italic);add(" and ",plain);add("underlined words",plain|tuey::st_underline);add(".\n",plain);
 add("Name\tAmount\n",plain);
 add("Mono line: a\\b (c)\n",tuey::with_family(plain,tuey::family_mono));
 for(int i=1;i<=60;++i){char line[120];std::snprintf(line,sizeof line,"Line %d of a long document that should run onto a second page.\n",i);add(line,plain);}
 add("THE END",plain);

 static uint8_t out_d[1u<<20],page_d[256u<<10];static uint32_t off[4096];
 printdoc::Buf out{out_d,sizeof out_d},page{page_d,sizeof page_d};
 const uint32_t pages=printdoc::make_pdf(doc,out,page,off,4096);
 CHECK(pages==2);
 CHECK(!doc.layout_valid);
 FILE* o=std::fopen("build/print-test.pdf","wb");CHECK(o!=nullptr);
 if(o){std::fwrite(out.d,1,out.n,o);std::fclose(o);}

 // too small a buffer: 0 pages, no overrun
 static uint8_t small_d[600];printdoc::Buf small{small_d,sizeof small_d};
 page.n=0;CHECK(printdoc::make_pdf(doc,small,page,off,4096)==0);CHECK(small.full&&small.n==sizeof small_d);

 // a sheet: 12 columns of 88 pixels (two pages across), 60 rows of 22 (two pages down)
 struct FakeSheet{
  uint32_t rows(){return 60;}uint32_t cols(){return 12;}
  uint32_t width(uint32_t c){return c==0?140:88;}uint32_t height(uint32_t r){return r==0?32:22;}
  bool has_text(uint32_t r,uint32_t c){return !(r==1&&c>0&&c<4)&&!(r>=2&&c>=4&&c!=5);}
  bool cell(uint32_t r,uint32_t c,printdoc::SheetCell& x){
   x.fill=r==0?0xd6eaf8:0xffffff;x.ink=0x1b1f23;x.number=false;x.align=0;x.style=tuey::with_size(tuey::default_style,3);x.len=0;
   if(!has_text(r,c))return false;
   if(r==0){x.style=tuey::Style(tuey::with_size(0,5)|tuey::st_bold);std::snprintf(x.text,sizeof x.text,c==0?"Budget (test)":"Month %u",c);}
   else if(r==1&&c==0)std::snprintf(x.text,sizeof x.text,"A long note that runs on over the empty cells to its right");
   else if(c==0)std::snprintf(x.text,sizeof x.text,"Item %u",r);
   else{x.number=true;x.align=2;std::snprintf(x.text,sizeof x.text,"$%u.%02u",r*c*7,(r+c)%100);if(c==2)x.ink=0xc0392b;if(c==3)x.style|=tuey::st_underline;}
   x.len=uint32_t(std::strlen(x.text));return true;
  }
 } sheet;
 out.n=0;out.full=false;
 const uint32_t spages=printdoc::make_sheet_pdf(sheet,out,page,off,4096);
 CHECK(spages==4);
 FILE* so=std::fopen("build/print-sheet.pdf","wb");CHECK(so!=nullptr);
 if(so){std::fwrite(out.d,1,out.n,so);std::fclose(so);}

 // IPP Print-Job
 static uint8_t ipp_d[1024];printdoc::Buf ipp{ipp_d,sizeof ipp_d};
 printdoc::ipp_begin(ipp,printdoc::op_print_job,7);
 printdoc::ipp_attr(ipp,0x45,"printer-uri","ipp://localhost/printers/HomePrinter");
 printdoc::ipp_end(ipp);
 CHECK(ipp_d[0]==1&&ipp_d[1]==1&&ipp_d[2]==0&&ipp_d[3]==2&&ipp_d[7]==7&&ipp_d[8]==1);
 CHECK(ipp_d[9]==0x47&&ipp_d[10]==0&&ipp_d[11]==18&&std::memcmp(ipp_d+12,"attributes-charset",18)==0);
 CHECK(ipp_d[ipp.n-1]==3);

 // reading a response: CUPS-Get-Default answering printer-name
 static uint8_t r_d[512];printdoc::Buf r{r_d,sizeof r_d};
 r.ch(1);r.ch(1);r.u16(0);r.u16(0);r.u16(1);r.ch(1);
 printdoc::ipp_attr(r,0x47,"attributes-charset","utf-8");
 r.ch(4);printdoc::ipp_attr(r,0x45,"printer-uri-supported","ipp://localhost/printers/HomePrinter");
 printdoc::ipp_attr(r,0x42,"printer-name","HomePrinter");r.ch(3);
 char name[64];
 CHECK(printdoc::ipp_status(r_d,r.n)==0);
 CHECK(printdoc::ipp_text(r_d,r.n,"printer-name",name,sizeof name)&&std::strcmp(name,"HomePrinter")==0);
 CHECK(!printdoc::ipp_text(r_d,r.n,"printer-nam",name,sizeof name));
 CHECK(!printdoc::ipp_text(r_d,r.n-20,"printer-name",name,sizeof name));   // cut short
 CHECK(printdoc::ipp_status(r_d,5)==0xffff);
 CHECK(printdoc::printer_name_ok("HomePrinter")&&printdoc::printer_name_ok("Brother_MFC-J895DW"));
 CHECK(!printdoc::printer_name_ok("")&&!printdoc::printer_name_ok("a b")&&!printdoc::printer_name_ok("../x"));

 static uint8_t h_d[300];printdoc::Buf h{h_d,sizeof h_d};printdoc::http_head(h,"/printers/HomePrinter",1234);
 CHECK(std::strstr(reinterpret_cast<char*>(h_d),"Content-Length: 1234\r\n")!=nullptr);

 if(failures)std::printf("print tests: %d FAILED\n",failures);else std::printf("Print tests passed: %d checks\n",checks);
 return failures?1:0;
}
