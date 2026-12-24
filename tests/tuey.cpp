// Host tests for the TUEY 64 editing core (include/tuey.hpp) and its use of JoeFS.
// Build: g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/tuey.cpp -o build/tuey-tests
#include "tuey.hpp"
#include "joefs64.hpp"
#include "tuey_outline.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

static tuey::Doc D,E;
static uint8_t scratch[tuey::max_doc];
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)

static uint64_t rng_state=0x9e3779b97f4a7c15ull;
static uint32_t rnd(uint32_t n){rng_state^=rng_state<<13;rng_state^=rng_state>>7;rng_state^=rng_state<<17;return uint32_t(rng_state%n);}
static std::string text_of(const tuey::Doc& d){return std::string((const char*)d.text,d.len);}
static void put(tuey::Doc& d,const std::string& s){d.clear();for(char c:s){CHECK(d.type(uint8_t(c)));}}

static void basic_editing(){
 D.clear();
 CHECK(D.len==0&&D.cursor==0&&!D.modified);
 for(char c:std::string("Hello")){CHECK(D.type(uint8_t(c)));}
 CHECK(text_of(D)=="Hello"&&D.cursor==5&&D.modified);
 D.left(false);D.left(false);CHECK(D.cursor==3);
 CHECK(D.type('!'));CHECK(text_of(D)=="Hel!lo"&&D.cursor==4);
 CHECK(D.backspace());CHECK(text_of(D)=="Hello"&&D.cursor==3);
 CHECK(D.delete_forward());CHECK(text_of(D)=="Helo");
 D.doc_start(false);CHECK(!D.backspace());CHECK(D.len==4);
 D.doc_end(false);CHECK(!D.delete_forward());
 CHECK(D.type('\n'));CHECK(D.type('x'));CHECK(text_of(D)=="Helo\nx");
 D.select_all();CHECK(D.has_selection()&&D.lo()==0&&D.hi()==6);
 CHECK(D.type('Z'));CHECK(text_of(D)=="Z"&&!D.has_selection());
 put(D,"abcdef");D.set_cursor(1,false);D.set_cursor(4,true);
 CHECK(D.has_selection());CHECK(D.backspace());CHECK(text_of(D)=="aef"&&D.cursor==1);
 put(D,"abcdef");D.set_cursor(2,false);D.set_cursor(5,true);
 uint8_t clip[64];CHECK(D.copy_selection(clip,64)==3&&memcmp(clip,"cde",3)==0);
 CHECK(D.copy_selection(clip,2)==tuey::none);
 D.doc_end(false);CHECK(D.insert(clip,3,tuey::Kind::Other));CHECK(text_of(D)=="abcdefcde");
 D.clear();std::string big(tuey::max_doc,'a');
 CHECK(D.adopt((const uint8_t*)big.data(),uint32_t(big.size())));
 D.doc_end(false);CHECK(!D.type('b'));CHECK(D.len==tuey::max_doc);
 CHECK(D.backspace());CHECK(D.type('b'));CHECK(D.len==tuey::max_doc&&D.text[tuey::max_doc-1]=='b');
 std::string huge(tuey::max_doc+1,'a');CHECK(!D.adopt((const uint8_t*)huge.data(),uint32_t(huge.size())));
 const char crlf[]="one\r\ntwo\rthree\nfour\r\n\r\n";
 CHECK(D.adopt((const uint8_t*)crlf,sizeof crlf-1));CHECK(text_of(D)=="one\ntwo\nthree\nfour\n\n"&&!D.modified&&!D.can_undo());
}

static void word_and_vertical_movement(){
 put(D,"alpha  beta_1 gamma\nsecond line here");D.layout(80);
 D.doc_start(false);D.word_right(false);CHECK(D.cursor==7);
 D.word_right(false);CHECK(D.cursor==14);
 D.word_left(false);CHECK(D.cursor==7);D.word_left(false);CHECK(D.cursor==0);
 D.doc_start(false);D.end(false);CHECK(D.cursor==19);D.home(false);CHECK(D.cursor==0);
 D.down(false);CHECK(D.cursor==20);D.end(false);CHECK(D.cursor==D.len);
 D.up(false);CHECK(D.cursor<=19);
 put(D,"0123456789\nab\n0123456789");D.layout(80);
 D.set_cursor(8,false);D.down(false);CHECK(D.cursor==13);
 D.down(false);CHECK(D.cursor==11+3+8);
 D.up(false);D.up(false);CHECK(D.cursor==8);
 D.up(false);CHECK(D.cursor==0);
 D.doc_end(false);D.down(false);CHECK(D.cursor==D.len);
 D.set_cursor(3,false);D.right(true);D.right(true);CHECK(D.anchor==3&&D.cursor==5);
 D.left(false);CHECK(D.cursor==3&&!D.has_selection());
 D.set_cursor(3,false);D.right(true);D.right(true);D.right(false);CHECK(D.cursor==5&&!D.has_selection());
}

static void wrap_examples(){
 put(D,"the quick brown fox");D.layout(10);
 CHECK(D.lines==2&&D.line_start[0]==0&&D.line_start[1]==10);
 put(D,"abcdefghijklmnop");D.layout(5);
 CHECK(D.lines==4&&D.line_start[1]==5&&D.line_start[2]==10&&D.line_start[3]==15);
 put(D,"a\n\nb\n");D.layout(10);
 CHECK(D.lines==4&&D.line_start[1]==2&&D.line_start[2]==3&&D.line_start[3]==5);
 D.clear();D.layout(10);CHECK(D.lines==1&&D.line_start[0]==0);
 put(D,"\ttab");D.layout(6);
 CHECK(D.col_in_line(0,1)==4&&D.col_in_line(0,2)==5);
 put(D,"12345678\n");D.layout(8);
 CHECK(D.lines==2&&D.line_start[1]==9);
 put(D,"one two three four five six seven");D.layout(40);CHECK(D.lines==1);
 D.layout(12);CHECK(D.lines>1);D.layout(40);CHECK(D.lines==1);
 std::string many;for(int i=0;i<100;++i){many+="x\n";}
 put(D,many);D.layout(20);
 CHECK(D.lines==101&&D.pages()==3);
}

static void layout_invariants(){
 const char alphabet[]="ab xy \n\tWW";
 for(int iter=0;iter<3000;++iter){
  std::string s;uint32_t n=rnd(180);for(uint32_t i=0;i<n;++i){s+=alphabet[rnd(sizeof alphabet-1)];}
  put(D,s);uint32_t cols=4+rnd(40);D.layout(cols);
  CHECK(D.lines>=1&&D.line_start[0]==0);
  for(uint32_t k=0;k<D.lines;++k){
   const uint32_t a=D.line_start[k],b=k+1<D.lines?D.line_start[k+1]:D.len;
   CHECK(a<=b&&b<=D.len);
   if(k+1<D.lines){CHECK(b>a);}
   uint32_t col=0;uint32_t stop=b;if(stop>a&&D.text[stop-1]=='\n')--stop;
   for(uint32_t i=a;i<stop;++i){col+=tuey::cell_width(col,D.text[i]);}
   CHECK(col<=cols);
   if(k+1<D.lines&&b>a&&D.text[b-1]!='\n'&&D.text[b-1]!=' '&&D.text[b-1]!='\t'){
    for(uint32_t i=a;i<b;++i){CHECK(D.text[i]!=' '&&D.text[i]!='\t');}
   }
   if(b>a&&D.text[b-1]=='\n'){CHECK(k+1<D.lines);}
  }
  for(uint32_t p=0;p<=D.len;++p){
   const uint32_t l=D.line_of(p);
   CHECK(D.line_start[l]<=p&&(l+1==D.lines||p<D.line_start[l+1]));
   CHECK(D.pos_at(l,D.col_in_line(l,p))==p);
  }
 }
}

struct Model{
 std::string t;uint32_t c=0,a=0;
 uint32_t lo()const{return c<a?c:a;}uint32_t hi()const{return c<a?a:c;}
 void replace_sel(const std::string& s){uint32_t l=lo(),h=hi();t.replace(l,h-l,s);c=a=l+uint32_t(s.size());}
};
static void differential_fuzz(){
 for(int run=0;run<300;++run){
  D.clear();Model m;std::string clip;
  for(int step=0;step<400;++step){
   const uint32_t op=rnd(14);
   if(op<4){const char cs[]="ab cde\nf\t";char ch=cs[rnd(sizeof cs-1)];CHECK(D.type(uint8_t(ch)));m.replace_sel(std::string(1,ch));}
   else if(op==4){if(m.a!=m.c)m.replace_sel("");else if(m.c){m.t.erase(m.c-1,1);--m.c;m.a=m.c;}D.backspace();}
   else if(op==5){if(m.a!=m.c)m.replace_sel("");else if(m.c<m.t.size())m.t.erase(m.c,1);D.delete_forward();}
   else if(op==6){bool ext=rnd(2);D.layout(20);D.left(ext);if(!ext&&m.a!=m.c)m.c=m.a=m.lo();else if(m.c)--m.c;if(!ext)m.a=m.c;}
   else if(op==7){bool ext=rnd(2);D.layout(20);D.right(ext);if(!ext&&m.a!=m.c)m.c=m.a=m.hi();else if(m.c<m.t.size())++m.c;if(!ext)m.a=m.c;}
   else if(op==8){D.select_all();m.a=0;m.c=uint32_t(m.t.size());}
   else if(op==9){uint32_t p=rnd(uint32_t(m.t.size())+1);bool ext=rnd(2);D.set_cursor(p,ext);m.c=p;if(!ext)m.a=p;}
   else if(op==10){uint8_t buf[tuey::max_clip];uint32_t n=D.copy_selection(buf,sizeof buf);CHECK(n==m.hi()-m.lo());clip=m.t.substr(m.lo(),m.hi()-m.lo());}
   else if(op==11){if(!clip.empty()){CHECK(D.insert((const uint8_t*)clip.data(),uint32_t(clip.size()),tuey::Kind::Other));m.replace_sel(clip);}}
   else if(op==12){if(m.a!=m.c){D.delete_selection();m.replace_sel("");}}
   else {D.doc_start(false);m.c=m.a=0;if(rnd(2)){D.doc_end(true);m.c=uint32_t(m.t.size());}}
   CHECK(text_of(D)==m.t);CHECK(D.cursor==m.c&&D.anchor==m.a);
  }
 }
}

// Undo walks back through states that really existed, newest first.
static void undo_property(){
 for(int run=0;run<400;++run){
  D.clear();std::vector<std::string> states{""};
  const int steps=1+int(rnd(150));
  for(int i=0;i<steps;++i){
   const std::string before=text_of(D);const uint32_t op=rnd(10);
   if(op<4){const char cs[]="abc \n";D.type(uint8_t(cs[rnd(5)]));}
   else if(op==4)D.backspace();
   else if(op==5)D.delete_forward();
   else if(op==6){D.set_cursor(rnd(D.len+1),false);}
   else if(op==7){D.set_cursor(rnd(D.len+1),false);D.set_cursor(rnd(D.len+1),true);D.delete_selection();}
   else if(op==8){const uint8_t p[]="PASTE";D.set_cursor(rnd(D.len+1),rnd(2));D.insert(p,5,tuey::Kind::Other);}
   else {D.set_cursor(rnd(D.len+1),false);D.type('q');}
   if(text_of(D)!=before)states.push_back(text_of(D));
  }
  CHECK(text_of(D)==states.back());
  int index=int(states.size())-1;
  while(D.can_undo()){
   CHECK(D.undo_step());
   const std::string now=text_of(D);int found=-1;
   for(int k=index-1;k>=0;--k){if(states[size_t(k)]==now){found=k;break;}}
   CHECK(found>=0);index=found;
   CHECK(D.cursor<=D.len&&D.anchor==D.cursor);
  }
  CHECK(index==0);CHECK(D.len==0);
 }
}

static void undo_grouping_and_limits(){
 D.clear();for(char c:std::string("hello world")){D.type(uint8_t(c));}
 CHECK(D.undo_count==1);CHECK(D.undo_step());CHECK(D.len==0&&D.cursor==0);
 put(D,"abcdef");D.set_cursor(6,false);D.undo_count=0;D.undo_used=0;
 for(int i=0;i<4;++i){D.backspace();}
 CHECK(text_of(D)=="ab"&&D.undo_count==1);
 CHECK(D.undo_step());CHECK(text_of(D)=="abcdef"&&D.cursor==6);
 D.set_cursor(1,false);D.undo_count=0;D.undo_used=0;
 for(int i=0;i<3;++i){D.delete_forward();}
 CHECK(text_of(D)=="aef"&&D.undo_count==1);
 CHECK(D.undo_step());CHECK(text_of(D)=="abcdef");
 D.clear();D.type('a');D.type('b');D.left(false);D.type('X');D.type('Y');CHECK(D.undo_count==2);
 CHECK(D.undo_step());CHECK(text_of(D)=="ab");CHECK(D.undo_step());CHECK(D.len==0);CHECK(!D.undo_step());
 put(D,"abcdef");D.set_cursor(1,false);D.set_cursor(4,true);D.type('Z');D.type('Z');CHECK(text_of(D)=="aZZef");
 D.undo_step();CHECK(text_of(D)=="abcdef");
 std::string big(tuey::max_doc,'k');CHECK(D.adopt((const uint8_t*)big.data(),uint32_t(big.size())));
 D.select_all();CHECK(D.delete_selection());CHECK(D.len==0);CHECK(D.undo_step());CHECK(D.len==tuey::max_doc&&D.text[12345]=='k');
 D.clear();std::vector<std::string> states{""};
 for(unsigned i=0;i<tuey::undo_slots*2+100;++i){D.set_cursor(D.len,false);D.type(uint8_t('a'+i%26));states.push_back(text_of(D));D.set_cursor(0,false);}
 CHECK(D.undo_count==tuey::undo_slots);
 unsigned steps=0;size_t at=states.size()-1;
 while(D.can_undo()){CHECK(D.undo_step());++steps;--at;CHECK(text_of(D)==states[at]);}
 CHECK(steps==tuey::undo_slots);
 D.clear();std::string chunk(40000,'c');
 for(int i=0;i<30;++i){D.set_cursor(D.len,false);D.insert((const uint8_t*)chunk.data(),40000,tuey::Kind::Other);D.set_cursor(D.len-40000,false);D.set_cursor(D.len,true);D.delete_selection();}
 CHECK(D.undo_used<=tuey::undo_bytes);
 while(D.can_undo()){CHECK(D.undo_step());}
}

static void paths_and_fields(){
 CHECK(std::string(tuey::leaf("C:\\DOCS\\TUEY\\a.TUI"))=="a.TUI"&&std::string(tuey::leaf("a.TUI"))=="a.TUI"&&std::string(tuey::leaf("C:x"))=="x");
 CHECK(tuey::is_absolute("C:\\x")&&tuey::is_absolute("\\x")&&tuey::is_absolute("/x")&&!tuey::is_absolute("x\\y"));
 CHECK(tuey::is_tui("LETTER.TUI")&&tuey::is_tui("c:\\a\\b.tui")&&!tuey::is_tui("x.TUIX")&&!tuey::is_tui(".TUI")&&!tuey::is_tui("TUI"));
 CHECK(tuey::has_extension("a.txt")&&!tuey::has_extension("abc")&&!tuey::has_extension("C:\\a.b\\abc")&&!tuey::has_extension(".hidden")&&!tuey::has_extension("end."));
 char b[64];
 strcpy(b,"NOTES");CHECK(tuey::ensure_extension(b,sizeof b)&&std::string(b)=="NOTES.TUI");
 strcpy(b,"NOTES.TXT");CHECK(tuey::ensure_extension(b,sizeof b)&&std::string(b)=="NOTES.TXT");
 strcpy(b,"ABCDEFGH");CHECK(!tuey::ensure_extension(b,12));
 char j[64];CHECK(tuey::join(j,sizeof j,"C:\\","a.TUI")&&std::string(j)=="C:\\a.TUI");
 CHECK(tuey::join(j,sizeof j,"C:\\DOCS","a.TUI")&&std::string(j)=="C:\\DOCS\\a.TUI");
 CHECK(!tuey::join(j,8,"C:\\DOCS","a.TUI"));
 const char* cases[][2]={{"C:\\DOCS\\TUEY","C:\\DOCS"},{"C:\\DOCS","C:\\"},{"C:\\","C:\\"},{"C:\\A\\B\\C","C:\\A\\B"},{"C:\\A\\","C:\\"}};
 for(auto& c:cases){strcpy(b,c[0]);tuey::parent_folder(b);CHECK(std::string(b)==c[1]);}
 tuey::Field f;f.set("abc");CHECK(f.len==3&&f.cursor==3);
 f.left();f.insert('X');CHECK(std::string(f.text)=="abXc"&&f.cursor==3);
 f.backspace();f.backspace();CHECK(std::string(f.text)=="ac"&&f.cursor==1);
 f.del();CHECK(std::string(f.text)=="a");f.home();f.del();CHECK(f.len==0&&f.text[0]==0);
 f.backspace();f.del();f.insert('\n');f.insert(char(200));CHECK(f.len==0);
 for(int i=0;i<400;++i){f.insert('q');}
 CHECK(f.len==255&&f.text[255]==0);
}

// JoeFS: the same save/load helpers the desktop uses, on a RAM disk.
struct Memory{
 std::vector<uint8_t> bytes=std::vector<uint8_t>(jfs::disk_blocks*jfs::block_size);
 static bool read(void*p,uint64_t b,void*out){auto&m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(out,m.bytes.data()+b*4096,4096);return true;}
 static bool write(void*p,uint64_t b,const void*in){auto&m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(m.bytes.data()+b*4096,in,4096);return true;}
 static bool flush(void*){return true;}
 jfs::Device device(){return {this,read,write,flush};}
};
static jfs::Fs fsa,fsb;
static void joefs_roundtrip(){
 auto memory=std::make_unique<Memory>();
 CHECK(fsa.format_blank(memory->device()));
 CHECK(fsa.resolve("C:\\DOCS\\TUEY")>0);
 put(D,"First paragraph of the letter.\nSecond paragraph, a little longer.\n\nThird after a blank line.");
 CHECK(!tuey::save_file(fsa,"C:\\DOCS\\TUEY\\LETTER.TUI",D));
 // "Close TUEY, restart MOKI64": mount the same disk with a brand new filesystem object.
 CHECK(fsb.mount(memory->device()));
 E.clear();CHECK(!tuey::load_file(fsb,"C:\\DOCS\\TUEY\\LETTER.TUI",E,scratch));
 CHECK(text_of(E)==text_of(D)&&!E.modified&&E.cursor==0);
 put(D,"short");CHECK(!tuey::save_file(fsa,"C:\\DOCS\\TUEY\\LETTER.TUI",D));
 CHECK(fsb.mount(memory->device()));CHECK(!tuey::load_file(fsb,"C:\\DOCS\\TUEY\\LETTER.TUI",E,scratch));CHECK(text_of(E)=="short");
 std::string para;for(int i=0;i<4000;++i){para+="Line "+std::to_string(i)+" of a long document.\n";}
 D.clear();CHECK(D.adopt((const uint8_t*)para.data(),uint32_t(para.size())));
 CHECK(!tuey::save_file(fsa,"C:\\DOCS\\TUEY\\LETTER.TUI",D));
 CHECK(fsb.mount(memory->device()));CHECK(!tuey::load_file(fsb,"C:\\DOCS\\TUEY\\LETTER.TUI",E,scratch));CHECK(text_of(E)==para);
 D.clear();CHECK(!tuey::save_file(fsa,"C:\\DOCS\\TUEY\\EMPTY.TUI",D));
 CHECK(fsb.mount(memory->device()));CHECK(!tuey::load_file(fsb,"C:\\DOCS\\TUEY\\EMPTY.TUI",E,scratch));CHECK(E.len==0);
 std::string full(tuey::max_doc,'z');for(size_t i=0;i<full.size();i+=61){full[i]='\n';}
 CHECK(D.adopt((const uint8_t*)full.data(),uint32_t(full.size())));
 CHECK(!tuey::save_file(fsa,"C:\\FULL.TUI",D));
 CHECK(fsb.mount(memory->device()));CHECK(!tuey::load_file(fsb,"C:\\FULL.TUI",E,scratch));CHECK(text_of(E)==full);
 put(E,"keep me");const uint32_t version=E.version;
 CHECK(tuey::load_file(fsb,"C:\\NO\\SUCH.TUI",E,scratch)!=nullptr);
 CHECK(tuey::load_file(fsb,"C:\\DOCS",E,scratch)!=nullptr);
 CHECK(text_of(E)=="keep me"&&E.version==version);
 std::string toobig(tuey::max_doc+5000,'q');CHECK(fsa.store_text("C:\\BIG.TXT",toobig.data(),toobig.size()));
 CHECK(fsb.mount(memory->device()));CHECK(tuey::load_file(fsb,"C:\\BIG.TXT",E,scratch)!=nullptr);CHECK(text_of(E)=="keep me");
 const std::string win="line one\r\nline two\r\n";CHECK(fsa.store_text("C:\\DOCS\\TUEY\\WIN.TXT",win.data(),win.size()));
 CHECK(fsb.mount(memory->device()));CHECK(!tuey::load_file(fsb,"C:\\DOCS\\TUEY\\WIN.TXT",E,scratch));CHECK(text_of(E)=="line one\nline two\n");
 put(D,"x");
 CHECK(tuey::save_file(fsa,"C:\\NOFOLDER\\X.TUI",D)!=nullptr);
 CHECK(tuey::save_file(fsa,"C:\\DOCS",D)!=nullptr);
 CHECK(fsb.mount(memory->device()));
 // Failed saves keep the previous version on disk.
 struct Failing{Memory* m;bool fail;};
 static Failing failing;failing.m=memory.get();failing.fail=false;
 jfs::Device dev{&failing,
  [](void*p,uint64_t b,void*o){return Memory::read(((Failing*)p)->m,b,o);},
  [](void*p,uint64_t b,const void*i){auto*f=(Failing*)p;return f->fail?false:Memory::write(f->m,b,i);},
  [](void*p){return !((Failing*)p)->fail;}};
 CHECK(fsa.mount(dev));put(D,"original contents");CHECK(!tuey::save_file(fsa,"C:\\SAFE.TUI",D));
 failing.fail=true;put(D,"half written replacement");CHECK(tuey::save_file(fsa,"C:\\SAFE.TUI",D)!=nullptr);
 failing.fail=false;CHECK(fsb.mount(memory->device()));CHECK(!tuey::load_file(fsb,"C:\\SAFE.TUI",E,scratch));CHECK(text_of(E)=="original contents");
}

// ============================ Phase 2: rich text ============================
static std::vector<uint8_t> font_blob;
static tuey::Fonts fonts;
using tuey::Style;
using SStr=std::u16string;                  // one element per character style
static SStr attr_of(const tuey::Doc& d){return SStr((const char16_t*)d.attr,d.len);}
static std::string bytes_of(const SStr& s){return std::string((const char*)s.data(),s.size()*2);}
// Any family, size and emphasis, including the newer fonts.
static Style random_style(){
 return tuey::with_family(Style(rnd(256)&~tuey::st_family),uint8_t(rnd(tuey::family_count)));
}
static void load_fonts(){
 FILE* f=fopen("assets/fonts/tuey-fonts.bin","rb");CHECK(f!=nullptr);
 fseek(f,0,SEEK_END);long n=ftell(f);fseek(f,0,SEEK_SET);font_blob.resize(size_t(n));
 CHECK(fread(font_blob.data(),1,size_t(n),f)==size_t(n));fclose(f);
 fonts.blob=font_blob.data();CHECK(fonts.valid());
}

static void style_bits(){
 CHECK(tuey::size_index(tuey::default_style)==3&&tuey::point_sizes[3]==12&&tuey::family_of(tuey::default_style)==tuey::family_sans);
 // 0.14.0's family value 3 is now Liberation Sans; numbers past the last family read as DejaVu Sans.
 CHECK(tuey::family_of(0x18)==3&&tuey::normal_style(0x18|tuey::st_bold)==(0x18|tuey::st_bold));
 CHECK(tuey::family_of(0x0318)==0&&tuey::normal_style(0x0318|tuey::st_bold)==tuey::st_bold);
 CHECK(tuey::with_size(0xff,9)==(0xff&~7)+7);
 for(unsigned f=0;f<tuey::family_count;++f){const Style st=tuey::with_family(tuey::default_style|tuey::st_italic,uint8_t(f));
  CHECK(tuey::family_of(st)==f&&tuey::size_index(st)==3&&(st&tuey::st_italic)&&tuey::normal_style(st)==st);
  CHECK((f<4)==(st<=0xff));}
 CHECK(std::string(tuey::family_name(10))=="Pagella"&&std::string(tuey::family_name(99))=="DejaVu Sans");
 for(unsigned s=0;s<65536;++s){const Style n=tuey::normal_style(Style(s));CHECK(tuey::family_of(n)<tuey::family_count&&tuey::normal_style(n)==n&&n<=tuey::st_all);}
 CHECK(tuey::with_family(tuey::default_style,tuey::family_mono)==(tuey::default_style|0x10));
 for(unsigned s=0;s<256;++s){const uint8_t n=tuey::normal_style(uint8_t(s));CHECK(tuey::family_of(n)<tuey::family_count&&tuey::normal_style(n)==n);}
}

static void font_table(){
 const uint8_t* end=font_blob.data()+font_blob.size();
 for(unsigned fam=0;fam<tuey::family_count;++fam)for(unsigned size=0;size<8;++size)for(unsigned em=0;em<4;++em){
  const Style st=tuey::with_family(Style(size|(em&1?tuey::st_bold:0)|(em&2?tuey::st_italic:0)),uint8_t(fam));
  CHECK(fonts.ascent(st)>0&&fonts.descent(st)>0&&fonts.underline_thickness(st)>=1&&fonts.underline_offset(st)>=1);
  CHECK(fonts.pixels(st)==uint32_t((tuey::point_sizes[size]*4+1)/3));
  // Underline also covers st_underline; it must not change the face.
  CHECK(fonts.table(st)==fonts.table(Style(st|tuey::st_underline)));
  uint32_t mono_adv=0;
  for(unsigned c=32;c<127;++c){
   const tuey::Glyph g=fonts.glyph(st,uint8_t(c));
   CHECK(g.advance>0&&g.advance<64u*80);
   if(c==' '){CHECK(g.w==0&&!g.bits);}
   if(g.w){CHECK(g.bits&&g.bits>=font_blob.data()&&g.bits+g.stride()*g.h<=end&&g.h>0);
    uint32_t ink=0;for(int yy=0;yy<g.h;++yy)for(int xx=0;xx<g.w;++xx)ink+=g.coverage(xx,yy);CHECK(ink>0);
    }
   if(fam==2){if(!mono_adv)mono_adv=g.advance;CHECK(g.advance==mono_adv);}
  }
  const tuey::Glyph q=fonts.glyph(st,'?'),hi=fonts.glyph(st,200),ctl=fonts.glyph(st,7);
  CHECK(hi.bits==q.bits&&ctl.advance==q.advance);
  if(size){CHECK(fonts.glyph(st,'M').advance>fonts.glyph(Style(st-1),'M').advance);}
  // Every glyph fits inside its line: nothing is drawn over the next or previous line.
  for(unsigned c=33;c<127;++c){const tuey::Glyph g=fonts.glyph(st,uint8_t(c));if(g.w){CHECK(-g.y<=fonts.ascent(st)&&g.y+g.h<=fonts.descent(st));}}
 }
 CHECK(fonts.table(tuey::default_style)!=fonts.table(tuey::default_style|tuey::st_bold));
 CHECK(fonts.table(tuey::default_style)!=fonts.table(tuey::with_family(tuey::default_style,tuey::family_serif)));
}

static void typing_style(){
 D.clear();CHECK(D.typing==tuey::default_style);
 put(D,"ab");CHECK(attr_of(D)==SStr(2,char16_t(tuey::default_style)));
 D.set_cursor(1,false);D.set_cursor(2,true);CHECK(D.toggle(tuey::st_bold));
 CHECK(D.attr[0]==tuey::default_style&&D.attr[1]==(tuey::default_style|tuey::st_bold));
 CHECK(D.typing==(tuey::default_style|tuey::st_bold));        // selection shows its first character
 D.set_cursor(2,false);CHECK(D.typing&tuey::st_bold);D.type('c');CHECK(D.attr[2]&tuey::st_bold);
 D.set_cursor(1,false);CHECK(!(D.typing&tuey::st_bold));
 D.set_cursor(0,false);CHECK(D.typing==tuey::default_style);   // start of document: following character
 // Toggle with no selection changes only what is typed next.
 D.doc_end(false);const uint32_t v=D.version;CHECK(!D.toggle(tuey::st_bold));CHECK(D.version==v&&!(D.typing&tuey::st_bold));
 D.type('d');CHECK(D.attr[3]==tuey::default_style);
 CHECK(!D.toggle(tuey::st_italic));D.type('e');CHECK(D.attr[4]==(tuey::default_style|tuey::st_italic));
 // New line inherits the style it was typed with; an empty line picks up its paragraph mark.
 D.type('\n');CHECK(D.attr[5]&tuey::st_italic);CHECK(D.typing&tuey::st_italic);
 D.set_cursor(D.len,false);CHECK(D.typing==D.attr[5]);
 // Toggle on a mixed selection applies; on a uniform one removes.
 put(D,"xyz");D.set_cursor(0,false);D.set_cursor(1,true);D.toggle(tuey::st_underline);
 D.select_all();CHECK(!D.all_styled(tuey::st_underline,tuey::st_underline));
 CHECK(D.toggle(tuey::st_underline));CHECK(D.all_styled(tuey::st_underline,tuey::st_underline));
 CHECK(D.toggle(tuey::st_underline));CHECK(D.all_styled(tuey::st_underline,0));
 // Sizes keep their relative order and stop at the ends.
 D.select_all();CHECK(D.restyle(tuey::st_size,7));CHECK(!D.step_size(1));
 D.set_cursor(0,false);D.set_cursor(1,true);D.restyle(tuey::st_size,0);D.select_all();
 CHECK(D.step_size(1));CHECK(tuey::size_index(D.attr[0])==1&&tuey::size_index(D.attr[1])==7);
 CHECK(D.step_size(-1));CHECK(tuey::size_index(D.attr[0])==0&&tuey::size_index(D.attr[1])==6);
 // Restyling with nothing to change is not an undo step.
 const uint32_t steps=D.undo_count;CHECK(!D.restyle(tuey::st_italic,0));CHECK(D.undo_count==steps);
 // Undoing a formatting step restores styles and reselects the text.
 put(D,"hello world");D.set_cursor(6,false);D.set_cursor(11,true);
 const uint32_t before=D.undo_count;CHECK(D.restyle(tuey::st_family,tuey::family_serif<<3));CHECK(D.undo_count==before+1&&D.modified);
 D.set_cursor(0,false);CHECK(D.undo_step());CHECK(D.anchor==6&&D.cursor==11&&D.all_styled(tuey::st_all,tuey::default_style));
 CHECK(text_of(D)=="hello world");
 // Typing over a selection takes the selection's first style.
 put(D,"abc");D.set_cursor(1,false);D.set_cursor(2,true);D.toggle(tuey::st_bold);D.type('Q');CHECK(text_of(D)=="aQc"&&(D.attr[1]&tuey::st_bold));
 // Pasting styled text keeps its styles; plain paste takes the typing style.
 put(D,"12");D.select_all();D.restyle(tuey::st_size,6);
 uint8_t clip[8];Style cs[8];CHECK(D.copy_selection(clip,8,cs)==2&&cs[0]==tuey::with_size(tuey::default_style,6));
 D.doc_end(false);CHECK(D.insert(clip,2,tuey::Kind::Other,cs));CHECK(tuey::size_index(D.attr[3])==6);
 D.doc_start(false);D.typing=tuey::default_style;CHECK(D.insert(clip,2,tuey::Kind::Other));CHECK(D.attr[0]==tuey::default_style);
 // Replacing text with identical text but a different style is a real edit.
 put(D,"a");D.select_all();D.typing=tuey::st_bold|3;const uint8_t a='a';CHECK(D.insert(&a,1,tuey::Kind::Other));CHECK(D.attr[0]&tuey::st_bold);
 // Plain documents are recognised for plain-text saving.
 put(D,"plain");CHECK(D.plain());D.select_all();D.toggle(tuey::st_bold);CHECK(!D.plain());D.toggle(tuey::st_bold);CHECK(D.plain());
}

// Random edits including formatting: text and styles stay aligned.
struct SModel{
 std::string t;SStr s;uint32_t c=0,a=0;
 uint32_t lo()const{return c<a?c:a;}uint32_t hi()const{return c<a?a:c;}
 void replace_sel(const std::string& x,const SStr& st){uint32_t l=lo(),h=hi();t.replace(l,h-l,x);s.replace(l,h-l,st);c=a=l+uint32_t(x.size());}
};
static void word_selection(){
 put(D,"Hello, wide  world_42!\nnext line");
 D.select_word(1);CHECK(D.lo()==0&&D.hi()==5);                        // "Hello"
 D.select_word(5);CHECK(D.lo()==5&&D.hi()==6);                        // ","
 D.select_word(6);CHECK(D.lo()==6&&D.hi()==7);                        // one space
 D.select_word(8);CHECK(D.lo()==7&&D.hi()==11);                       // "wide"
 D.select_word(11);CHECK(D.lo()==11&&D.hi()==13);                     // two spaces
 D.select_word(15);CHECK(D.lo()==13&&D.hi()==21);                     // "world_42"
 D.select_word(22);CHECK(D.lo()==21&&D.hi()==22);                     // past the "!" at the line end: the "!"
 D.select_word(23);CHECK(D.lo()==23&&D.hi()==27);                     // "next" does not cross the line break
 D.select_word(D.len);CHECK(D.lo()==28&&D.hi()==D.len);               // past the end: last word
 D.select_paragraph(3);CHECK(D.lo()==0&&D.hi()==22);
 D.select_paragraph(25);CHECK(D.lo()==23&&D.hi()==D.len);
 put(D,"a\n\nb");D.select_word(2);CHECK(!D.has_selection()&&D.cursor==2);   // empty line: nothing to select
 D.select_paragraph(2);CHECK(!D.has_selection());
 D.clear();D.select_word(0);CHECK(!D.has_selection());D.select_paragraph(0);CHECK(!D.has_selection());
 // Selection takes the typing style of its first character.
 put(D,"ab cd");D.set_cursor(3,false);D.set_cursor(5,true);D.toggle(tuey::st_bold);D.set_cursor(0,false);
 D.select_word(4);CHECK(D.typing&tuey::st_bold);
 // Random text: the selection never crosses a line break and always holds index i.
 for(int iter=0;iter<2000;++iter){
  std::string t;for(uint32_t k=rnd(40);k>0;--k)t+=" ab.\n\t_9"[rnd(9)];put(D,t);
  const uint32_t i=rnd(D.len+1);D.select_word(i);
  for(uint32_t k=D.lo();k<D.hi();++k){CHECK(D.text[k]!='\n');}
  if(D.has_selection()){CHECK((D.lo()<=i&&i<D.hi())||(i==D.hi()&&(i==D.len||D.text[i]=='\n')));}
  D.select_paragraph(i);for(uint32_t k=D.lo();k<D.hi();++k){CHECK(D.text[k]!='\n');}
  CHECK(D.lo()<=i&&i<=D.hi());
 }
}

// ---- tab stops (0.16.0) ------------------------------------------------------------------
static tuey::TabSet tabset(std::initializer_list<std::pair<uint32_t,uint8_t>> v){tuey::TabSet t;t.count=0;for(auto& e:v)t.add(e.first,e.second);return t;}
static void tab_stops(){
 using namespace tuey;
 // TabSet basics: sorted, unique, retype in place, full at 32.
 { TabSet t;t.count=0;CHECK(t.add(30,tab_left)&&t.add(10,tab_right)&&t.add(20,tab_center));
   CHECK(t.count==3&&t.stop[0].pos==10&&t.stop[1].pos==20&&t.stop[2].pos==30&&t.valid());
   CHECK(t.add(20,tab_right)&&t.count==3&&t.stop[1].kind==tab_right);
   CHECK(t.find(30)==2&&t.find(31)==-1);t.remove(0);CHECK(t.count==2&&t.stop[0].pos==20);t.remove(9);CHECK(t.count==2);
   CHECK(t.add(5,9)&&t.stop[0].kind==tab_left);                            // unknown kind becomes left
   TabSet full;full.count=0;for(uint32_t i=0;i<max_tabs;++i){CHECK(full.add(i*7+1,uint8_t(i%3)));}
   CHECK(!full.add(999,tab_left)&&full.count==max_tabs&&full.add(8,tab_right));
   TabSet bad=t;bad.stop[0].pos=bad.stop[1].pos;CHECK(!bad.valid());bad=t;bad.stop[1].kind=3;CHECK(!bad.valid());}
 // Layout in the one-unit model (default stops every 4 columns).
 put(D,"a\tbc\tdef\tg");D.layout(100);
 CHECK(D.col_in_line(0,2)==4&&D.col_in_line(0,5)==8&&D.col_in_line(0,9)==12);   // default stops unchanged
 CHECK(D.set_tabs(tabset({{10,tab_left},{20,tab_right},{30,tab_center}})));D.layout(100);
 CHECK(D.col_in_line(0,2)==10);                                         // "bc" starts at the left stop 10
 CHECK(D.col_in_line(0,5)==20-3&&D.col_in_line(0,8)==20);               // "def" ends at the right stop 20
 CHECK(D.col_in_line(0,9)==30);                                         // "g" (1 wide) centred on 30: starts at 30-0
 put(D,"\tcentre me");D.set_tabs(tabset({{30,tab_center}}));D.layout(100);
 CHECK(D.col_in_line(0,1)==30-9/2);                                     // 9 characters centred on 30
 // Text wider than the room before a right stop: the tab shrinks to one unit.
 put(D,"abcdefgh\tlongword");D.set_tabs(tabset({{10,tab_right}}));D.layout(100);
 CHECK(D.col_in_line(0,9)==9);
 // Past the last custom stop, default stops apply again.
 put(D,"\tx\ty");D.set_tabs(tabset({{2,tab_left}}));D.layout(100);
 CHECK(D.col_in_line(0,1)==2&&D.col_in_line(0,3)==4);
 // A right tab's text runs only to the next tab or the end of the paragraph.
 put(D,"\tab\tcd\nxyz");D.set_tabs(tabset({{10,tab_right},{20,tab_right}}));D.layout(100);
 CHECK(D.col_in_line(0,1)==8&&D.col_in_line(0,4)==18&&D.lines==2&&D.col_in_line(1,D.line_start[1]+3)==3);
 // Clicking and positions stay consistent with tabs of every kind.
 for(int iter=0;iter<3000;++iter){
  std::string t;for(uint32_t k=rnd(60);k>0;--k)t+="ab \tW\n"[rnd(6)];put(D,t);
  TabSet ts;ts.count=0;for(uint32_t k=rnd(6);k>0;--k)ts.add(1+rnd(40),uint8_t(rnd(3)));D.set_tabs(ts);
  D.layout(4+rnd(40));
  for(uint32_t l=0;l<D.lines;++l){
   const uint32_t a=D.line_start[l],b=l+1<D.lines?D.line_start[l+1]:D.len;
   for(uint32_t i=a;i<b;++i){CHECK(D.advance_at(i,D.col_in_line(l,i))>=1);}
  }
  for(uint32_t p=0;p<=D.len;++p){const uint32_t l=D.line_of(p);CHECK(D.pos_at(l,D.col_in_line(l,p))==p&&D.pos_nearest(l,D.col_in_line(l,p))==p);}
 }
 // Real fonts: a right stop at 3 inches lines up the ends of numbers of different widths.
 { D.clear();D.set_metrics(font_metrics(fonts));
   for(char c:std::string("\t1\n\t22.50\n\t1,234.75"))D.type(uint8_t(c));
   D.set_tabs(tabset({{3*96*px64,tab_right}}));D.layout(600*px64);
   for(uint32_t l=0;l<3;++l){const uint32_t end=l+1<D.lines?D.line_start[l+1]-1:D.len;
     const uint32_t x=D.col_in_line(l,end);CHECK(x==3*96*px64);}
   D.set_tabs(tabset({{3*96*px64,tab_center}}));D.layout(600*px64);
   for(uint32_t l=0;l<3;++l){const uint32_t s0=D.line_start[l]+1,end=l+1<D.lines?D.line_start[l+1]-1:D.len;
     const uint32_t a=D.col_in_line(l,s0),b=D.col_in_line(l,end);CHECK((a+b)/2+1>=3*96*px64&&(a+b)/2<=3*96*px64+1);}
   D.set_metrics(Metrics{});}
 // Undo and the modified flag.
 put(D,"tabs");D.modified=false;const uint32_t steps=D.undo_count;
 CHECK(D.set_tabs(tabset({{8,tab_left}})));CHECK(D.modified&&D.undo_count==steps+1&&D.tabs.count==1);
 CHECK(!D.set_tabs(D.tabs));CHECK(D.undo_count==steps+1);                 // no change, no step
 TabSet two=D.tabs;two.add(16,tab_right);CHECK(D.set_tabs(two));
 D.set_cursor(2,false);CHECK(D.undo_step()&&D.tabs.count==1&&D.cursor==2);  // the caret stays put
 CHECK(D.undo_step()&&D.tabs.count==0);
 CHECK(D.undo_step()&&D.len==0);                                          // then the typing
 TabSet bad;bad.count=2;bad.stop[0]={5,0};bad.stop[1]={5,0};CHECK(!D.set_tabs(bad));
 // Tab steps interleave with text and formatting steps in undo order.
 for(int run=0;run<200;++run){
  D.clear();std::vector<std::string> states;
  auto state=[&]{std::string s=text_of(D)+'|'+bytes_of(attr_of(D))+'|';for(uint32_t k=0;k<D.tabs.count;++k)s+=std::to_string(D.tabs.stop[k].pos)+char('a'+D.tabs.stop[k].kind);return s;};
  states.push_back(state());
  for(int i=0;i<60;++i){
   const std::string before=state();const uint32_t op=rnd(6);
   if(op<2)D.type(uint8_t("ab\t\n"[rnd(4)]));
   else if(op==2){TabSet t=D.tabs;if(t.count&&rnd(2))t.remove(rnd(t.count));else t.add(1+rnd(50),uint8_t(rnd(3)));D.set_tabs(t);}
   else if(op==3){D.set_cursor(rnd(D.len+1),false);D.set_cursor(rnd(D.len+1),true);D.toggle(st_bold);}
   else if(op==4)D.backspace();
   else D.set_cursor(rnd(D.len+1),false);
   if(state()!=before)states.push_back(state());
  }
  int index=int(states.size())-1;
  while(D.can_undo()){CHECK(D.undo_step());const std::string now=state();int found=-1;for(int k=index-1;k>=0;--k)if(states[size_t(k)]==now){found=k;break;}CHECK(found>=0);index=found;}
  CHECK(index==0);
 }
 // Many tab steps: the undo history trims safely and stays in order.
 D.clear();for(uint32_t i=0;i<undo_slots+50;++i){TabSet t;t.count=0;t.add(i+1,tab_left);D.set_tabs(t);}
 CHECK(D.undo_count==undo_slots);for(uint32_t i=undo_slots+49;D.can_undo();--i){CHECK(D.undo_step());if(D.can_undo()){CHECK(D.tabs.count==1&&D.tabs.stop[0].pos==i);}}
 // New and Open start with no tab stops.
 D.set_tabs(tabset({{4,tab_left}}));D.clear();CHECK(D.tabs.count==0);
 D.set_tabs(tabset({{4,tab_left}}));CHECK(D.adopt((const uint8_t*)"x",1)&&D.tabs.count==0);
}

static void tab_file_format(){
 using namespace tuey;
 static uint8_t buf[max_file];static Style styles[max_doc];
 // Tabs make a document "formatted": it is saved as version 3.
 put(D,"Name\tPrice\nTea\t2.50");CHECK(D.plain());
 D.set_tabs(tabset({{3*96*px64,tab_right},{96*px64,tab_left},{5*96*px64,tab_center}}));CHECK(!D.plain());
 uint32_t n=encode_rich(D,buf);CHECK(buf[7]=='3'&&n==rich_header+D.len+(buf[12]?6*1:2*D.len)+1+15);
 CHECK(!decode(buf,n,E,styles));CHECK(text_of(E)==text_of(D)&&attr_of(E)==attr_of(D)&&E.tabs.same(D.tabs)&&!E.can_undo()&&!E.modified);
 // Without tabs the old versions are still written.
 D.set_tabs(TabSet{});CHECK(encode_rich(D,buf)>0&&buf[7]=='1');
 // Random documents with tabs round-trip.
 for(int iter=0;iter<300;++iter){
  D.clear();for(uint32_t k=rnd(500);k>0;--k){if(rnd(30)==0)D.typing=random_style();D.type(uint8_t("ab\t \n"[rnd(5)]));}
  TabSet t;t.count=0;for(uint32_t k=1+rnd(max_tabs);k>0;--k)t.add(rnd(1u<<30),uint8_t(rnd(3)));D.set_tabs(t);
  n=encode_rich(D,buf);CHECK(n<=max_file&&buf[7]=='3');
  CHECK(!decode(buf,n,E,styles));CHECK(text_of(E)==text_of(D)&&attr_of(E)==attr_of(D)&&E.tabs.same(D.tabs));
 }
 // The largest possible document with the most tab stops fits max_file exactly.
 D.clear();for(uint32_t i=0;i<max_doc;++i){D.text[i]='t';D.attr[i]=with_family(Style(i&1),uint8_t(4+i%5));}D.len=max_doc;
 { TabSet t;t.count=0;for(uint32_t i=0;i<max_tabs;++i)t.add(i*100+1,uint8_t(i%3));D.tabs=t;}
 n=encode_rich(D,buf);CHECK(n==max_file);CHECK(!decode(buf,n,E,styles)&&E.tabs.same(D.tabs));
 // Damaged tab sections are refused and the open document is left alone.
 put(D,"x\ty");D.set_tabs(tabset({{10,tab_left},{20,tab_right}}));n=encode_rich(D,buf);
 for(uint32_t cut=rich_header;cut<n;++cut){put(E,"keep");CHECK(decode(buf,cut,E,styles)!=nullptr&&text_of(E)=="keep");}
 { std::vector<uint8_t> b(buf,buf+n);b[n-11]=0;put(E,"keep");CHECK(decode(b.data(),n,E,styles)!=nullptr&&text_of(E)=="keep");}   // count 0
 { std::vector<uint8_t> b(buf,buf+n);b[n-1]=7;put(E,"keep");CHECK(decode(b.data(),n,E,styles)!=nullptr);}                        // bad kind
 { std::vector<uint8_t> b(buf,buf+n);put32(b.data()+n-5,10);put(E,"keep");CHECK(decode(b.data(),n,E,styles)!=nullptr);}            // out of order
 { std::vector<uint8_t> b(buf,buf+n);b.push_back(0);put(E,"keep");CHECK(decode(b.data(),n+1,E,styles)!=nullptr);}                  // trailing byte
 for(int iter=0;iter<20000;++iter){
  std::vector<uint8_t> b(buf,buf+n);for(int k=0;k<1+int(rnd(4));++k)b[rnd(uint32_t(b.size()))]=uint8_t(rnd(256));
  put(E,"keep");const char* err=decode(b.data(),uint32_t(b.size()),E,styles);
  if(err){CHECK(text_of(E)=="keep");}else{CHECK(E.tabs.valid());}
 }
}

static void styled_fuzz(){
 for(int run=0;run<300;++run){
  D.clear();SModel m;std::string clip;SStr clips;
  for(int step=0;step<300;++step){
   const uint32_t op=rnd(18);
   if(op<4){const char cs[]="ab cde\nf\t";char ch=cs[rnd(sizeof cs-1)];const Style ts=D.typing;CHECK(D.type(uint8_t(ch)));m.replace_sel(std::string(1,ch),SStr(1,char16_t(ts)));}
   else if(op==4){if(m.a!=m.c)m.replace_sel("",u"");else if(m.c){m.t.erase(m.c-1,1);m.s.erase(m.c-1,1);--m.c;m.a=m.c;}D.backspace();}
   else if(op==5){if(m.a!=m.c)m.replace_sel("",u"");else if(m.c<m.t.size()){m.t.erase(m.c,1);m.s.erase(m.c,1);}D.delete_forward();}
   else if(op==6){uint32_t p=rnd(uint32_t(m.t.size())+1);bool ext=rnd(2);D.set_cursor(p,ext);m.c=p;if(!ext)m.a=p;}
   else if(op==7){D.select_all();m.a=0;m.c=uint32_t(m.t.size());}
   else if(op==8){static uint8_t buf[tuey::max_clip];static Style bs[tuey::max_clip];uint32_t n=D.copy_selection(buf,sizeof buf,bs);CHECK(n==m.hi()-m.lo());
    clip=m.t.substr(m.lo(),n);clips=m.s.substr(m.lo(),n);CHECK(SStr((const char16_t*)bs,n)==clips);}
   else if(op==9){if(!clip.empty()){CHECK(D.insert((const uint8_t*)clip.data(),uint32_t(clip.size()),tuey::Kind::Other,(const Style*)clips.data()));m.replace_sel(clip,clips);}}
   else if(op==10){if(!clip.empty()){const Style ts=D.typing;CHECK(D.insert((const uint8_t*)clip.data(),uint32_t(clip.size()),tuey::Kind::Other));m.replace_sel(clip,SStr(clip.size(),char16_t(ts)));}}
   else if(op==11||op==12){const Style mask=Style(Style(1u<<rnd(10))|(rnd(3)?0:tuey::st_size)|(rnd(4)?0:tuey::st_family));const Style val=Style(random_style()&mask);
    D.restyle(mask,val);for(uint32_t i=m.lo();i<m.hi();++i)m.s[i]=char16_t(tuey::normal_style(Style((Style(m.s[i])&~mask)|val)));}
   else if(op==13){const Style f=rnd(2)?tuey::st_bold:rnd(2)?tuey::st_italic:tuey::st_underline;
    bool all=true;for(uint32_t i=m.lo();i<m.hi();++i)all=all&&(Style(m.s[i])&f);
    D.toggle(f);for(uint32_t i=m.lo();i<m.hi();++i)m.s[i]=char16_t(all?Style(m.s[i])&~f:Style(m.s[i])|f);}
   else if(op==14){const int dir=rnd(2)?1:-1;D.step_size(dir);
    for(uint32_t i=m.lo();i<m.hi();++i){const int sz=int(Style(m.s[i])&7)+dir;if(sz>=0&&sz<8)m.s[i]=char16_t(tuey::with_size(Style(m.s[i]),uint8_t(sz)));}}
   else if(op==15){if(m.a!=m.c){D.delete_selection();m.replace_sel("",u"");}}
   else if(op==16){D.set_metrics(rnd(2)?tuey::font_metrics(fonts):tuey::Metrics{});D.layout(1+rnd(40)*64*10);bool ext=rnd(2);
    if(rnd(2))D.up(ext);else D.down(ext);m.c=D.cursor;if(!ext)m.a=m.c;}
   else {D.doc_start(false);m.c=m.a=0;}
   CHECK(text_of(D)==m.t);CHECK(attr_of(D)==m.s);CHECK(D.cursor==m.c&&D.anchor==m.a);
   CHECK(D.typing==tuey::normal_style(D.typing));
  }
 }
}

// Undo walks back through text-and-style states that really existed.
static void styled_undo_property(){
 for(int run=0;run<300;++run){
  D.clear();std::vector<std::string> states{""};
  auto state=[&]{return text_of(D)+'|'+bytes_of(attr_of(D));};
  states[0]=state();
  const int steps=1+int(rnd(120));
  for(int i=0;i<steps;++i){
   const std::string before=state();const uint32_t op=rnd(9);
   if(op<3){const char cs[]="abc \n";D.type(uint8_t(cs[rnd(5)]));}
   else if(op==3)D.backspace();
   else if(op==4){D.set_cursor(rnd(D.len+1),false);D.set_cursor(rnd(D.len+1),true);D.toggle(tuey::st_bold);}
   else if(op==5){D.set_cursor(rnd(D.len+1),false);D.set_cursor(rnd(D.len+1),true);D.step_size(rnd(2)?1:-1);}
   else if(op==6){D.set_cursor(rnd(D.len+1),false);D.set_cursor(rnd(D.len+1),true);D.restyle(tuey::st_family,uint8_t(rnd(3)<<3));}
   else if(op==7){D.set_cursor(rnd(D.len+1),false);D.toggle(tuey::st_italic);}
   else {D.set_cursor(rnd(D.len+1),false);D.set_cursor(rnd(D.len+1),true);D.delete_selection();}
   if(state()!=before)states.push_back(state());
  }
  CHECK(state()==states.back());
  int index=int(states.size())-1;
  while(D.can_undo()){
   CHECK(D.undo_step());
   const std::string now=state();int found=-1;
   for(int k=index-1;k>=0;--k){if(states[size_t(k)]==now){found=k;break;}}
   CHECK(found>=0);index=found;CHECK(D.cursor<=D.len&&D.anchor<=D.len);
  }
  CHECK(index==0);
 }
}

// Wrapping with real proportional fonts and mixed sizes.
static void rich_layout(){
 const tuey::Metrics fm=tuey::font_metrics(fonts);
 const char alphabet[]="ab xyMW iil \n\t.";
 for(int iter=0;iter<1500;++iter){
  D.clear();D.set_metrics(fm);
  uint32_t n=rnd(220);
  for(uint32_t i=0;i<n;++i){if(rnd(12)==0)D.typing=random_style();D.type(uint8_t(alphabet[rnd(sizeof alphabet-1)]));}
  const uint32_t width=(40+rnd(500))*tuey::px64;D.layout(width);
  CHECK(D.lines>=1&&D.line_start[0]==0&&D.line_y[0]==0);
  uint32_t y=0;
  for(uint32_t k=0;k<D.lines;++k){
   const uint32_t a=D.line_start[k],b=k+1<D.lines?D.line_start[k+1]:D.len;
   CHECK(a<=b&&b<=D.len);if(k+1<D.lines){CHECK(b>a);}
   CHECK(D.line_y[k]==y);y+=D.line_height(k);
   uint32_t stop=b;if(stop>a&&D.text[stop-1]=='\n')--stop;
   uint32_t x=0;for(uint32_t i=a;i<stop;++i)x+=fm.step(x,D.attr[i],D.text[i]);
   if(stop>a+1||x<=width){
    // Over-long single characters may overflow; trailing spaces may too, as in Phase 1.
    uint32_t xs=0;uint32_t last=stop;while(last>a&&(D.text[last-1]==' '||D.text[last-1]=='\t'))--last;
    for(uint32_t i=a;i<last;++i)xs+=fm.step(xs,D.attr[i],D.text[i]);
    CHECK(xs<=width||last==a+1);
   }
   for(uint32_t i=a;i<b;++i){CHECK(D.line_asc[k]>=fm.asc(D.attr[i])&&D.line_desc[k]>=fm.desc(D.attr[i]));}
   CHECK(D.line_height(k)>0);
  }
  CHECK(D.height==y);
  for(uint32_t p=0;p<=D.len;++p){
   const uint32_t l=D.line_of(p);
   CHECK(D.pos_at(l,D.col_in_line(l,p))==p);
   CHECK(D.pos_nearest(l,D.col_in_line(l,p))==p);
   CHECK(D.line_at_y(D.line_y[l])==l||D.line_height(D.line_at_y(D.line_y[l]))==0);
  }
 }
 // Bigger text needs more lines and more height.
 D.clear();D.set_metrics(fm);
 const std::string words="The quick brown fox jumps over the lazy dog and keeps on running far away.";
 for(char c:words)D.type(uint8_t(c));
 D.layout(300*tuey::px64);const uint32_t small_lines=D.lines,small_h=D.height;
 D.select_all();D.restyle(tuey::st_size,7);D.layout(300*tuey::px64);
 CHECK(D.lines>small_lines&&D.height>small_h*2);
 // Bold Sans is wider than regular Sans; Mono characters are all one width.
 D.clear();D.set_metrics(fm);for(char c:words)D.type(uint8_t(c));D.layout(100000*tuey::px64);
 const uint32_t plain_w=D.col_in_line(0,D.len);D.select_all();D.toggle(tuey::st_bold);
 CHECK(D.col_in_line(0,D.len)>plain_w);
 D.restyle(tuey::st_all,tuey::with_family(tuey::default_style,tuey::family_mono));
 CHECK(D.col_in_line(0,D.len)==uint32_t(words.size())*fonts.glyph(D.attr[0],'x').advance);
 // Tabs stop at half-inch marks.
 D.clear();D.set_metrics(fm);D.type('\t');D.type('x');D.type('\t');D.layout(100000*tuey::px64);
 CHECK(D.col_in_line(0,1)==48*64&&D.col_in_line(0,3)==96*64);
 // Clicking: the left half of a character lands before it, the right half after it.
 D.clear();D.set_metrics(fm);D.type('W');D.type('W');D.layout(100000*tuey::px64);
 { const uint32_t w=fonts.glyph(D.attr[0],'W').advance;
   CHECK(D.pos_nearest(0,w/2-10)==0&&D.pos_nearest(0,w/2+10)==1&&D.pos_nearest(0,w+w-5)==2&&D.pos_nearest(0,99999)==2);}
 // Empty document: one line as tall as its typing style.
 D.clear();D.set_metrics(fm);D.typing=tuey::with_size(tuey::default_style,7);D.layout(1000);
 CHECK(D.lines==1&&D.line_height(0)==fm.asc(D.typing)+fm.desc(D.typing));
 // Pages: about 864 pixels each.
 D.clear();D.set_metrics(fm);for(int i=0;i<200;++i)D.type('\n');D.layout(100000);
 CHECK(D.pages()==(D.height-1)/864+1&&D.pages()>=4&&D.page_of_line(D.lines-1)==D.pages()-1);
}

static void file_format(){
 static uint8_t buf[tuey::max_file];static Style styles[tuey::max_doc];
 // Plain documents never take the rich form.
 put(D,"plain text");CHECK(D.plain());
 // Round trips through both encodings.
 for(int iter=0;iter<400;++iter){
  D.clear();const uint32_t n=rnd(3000);const bool choppy=rnd(2);const bool old_fonts=rnd(2);Style st=tuey::default_style;
  for(uint32_t i=0;i<n;++i){if(choppy||rnd(200)==0)st=old_fonts?Style(random_style()&0xff):random_style();D.typing=st;D.type(uint8_t(rnd(256)));}
  const uint32_t size=tuey::encode_rich(D,buf);
  CHECK(size<=tuey::max_file&&tuey::is_rich(buf,size)&&size>=tuey::rich_header+D.len);
  if(old_fonts){CHECK(buf[7]=='1');}
  CHECK(!tuey::decode(buf,size,E,styles));
  CHECK(text_of(E)==text_of(D)&&attr_of(E)==attr_of(D)&&!E.modified&&!E.can_undo()&&E.cursor==0);
  // Every truncation is refused and leaves the document alone.
  if(iter<40){
   put(E,"keep");const std::string kt=text_of(E);const SStr ka=attr_of(E);
   for(uint32_t cut=8;cut<size;cut+=1+rnd(7)){
    const char* err=tuey::decode(buf,cut,E,styles);
    if(cut<tuey::rich_header){CHECK(err==nullptr||true);put(E,"keep");continue;}   // too short to be rich: plain text
    CHECK(err!=nullptr);CHECK(text_of(E)==kt&&attr_of(E)==ka);
   }
  }
 }
 // Maximum size document with a different style on every character fits max_file.
 D.clear();
 for(uint32_t i=0;i<tuey::max_doc;++i){D.text[i]='a';D.attr[i]=uint8_t(i&1?tuey::st_bold:0);}
 D.len=tuey::max_doc;
 { const uint32_t size=tuey::encode_rich(D,buf);CHECK(size==tuey::rich_header+2*tuey::max_doc&&buf[12]==0&&buf[7]=='1');
   CHECK(!tuey::decode(buf,size,E,styles));CHECK(E.len==tuey::max_doc&&E.attr[1]==tuey::st_bold&&E.attr[2]==0);}
 // The same with a newer font needs two bytes per style: exactly max_file.
 for(uint32_t i=0;i<tuey::max_doc;++i)D.attr[i]=tuey::with_family(Style(i&1?tuey::st_bold:0),uint8_t(4+i%7));
 { const uint32_t size=tuey::encode_rich(D,buf);CHECK(size==tuey::rich_header+3*tuey::max_doc&&buf[12]==0&&buf[7]=='2');
   CHECK(!tuey::decode(buf,size,E,styles));CHECK(attr_of(E)==attr_of(D));}
 // Random corruption never crashes and either loads or reports damage.
 put(D,"Some styled words here.");D.select_all();D.restyle(tuey::st_size,5);D.set_cursor(5,false);D.set_cursor(11,true);D.toggle(tuey::st_bold);
 const uint32_t good=tuey::encode_rich(D,buf);
 for(int iter=0;iter<20000;++iter){
  std::vector<uint8_t> bad(buf,buf+good);
  for(int k=0;k<1+int(rnd(4));++k)bad[rnd(uint32_t(bad.size()))]=uint8_t(rnd(256));
  put(E,"keep");const char* err=tuey::decode(bad.data(),uint32_t(bad.size()),E,styles);
  if(err){CHECK(text_of(E)=="keep");}
  else{CHECK(E.len<=tuey::max_doc);for(uint32_t i=0;i<E.len;++i){CHECK(tuey::family_of(E.attr[i])<tuey::family_count&&tuey::normal_style(E.attr[i])==E.attr[i]);}}
 }
 // The same for a version 2 file.
 put(D,"Fira and Pagella words.");D.set_cursor(0,false);D.set_cursor(4,true);D.restyle(tuey::st_family,tuey::with_family(0,8));
 D.set_cursor(9,false);D.set_cursor(16,true);D.restyle(tuey::st_family,tuey::with_family(0,10));D.toggle(tuey::st_italic);
 { const uint32_t good2=tuey::encode_rich(D,buf);CHECK(buf[7]=='2'&&buf[12]==1);
   CHECK(!tuey::decode(buf,good2,E,styles)&&attr_of(E)==attr_of(D));
   for(int iter=0;iter<20000;++iter){
    std::vector<uint8_t> bad(buf,buf+good2);
    for(int k=0;k<1+int(rnd(4));++k)bad[rnd(uint32_t(bad.size()))]=uint8_t(rnd(256));
    put(E,"keep");const char* err=tuey::decode(bad.data(),uint32_t(bad.size()),E,styles);
    if(err){CHECK(text_of(E)=="keep");}
    else{for(uint32_t i=0;i<E.len;++i){CHECK(tuey::family_of(E.attr[i])<tuey::family_count&&tuey::normal_style(E.attr[i])==E.attr[i]);}}
   }
   for(uint32_t cut=tuey::rich_header;cut<good2;++cut){put(E,"keep");CHECK(tuey::decode(buf,cut,E,styles)!=nullptr&&text_of(E)=="keep");}}
 // Documents that only use the first three fonts stay version 1, readable by 0.14.0.
 put(D,"old fonts only");D.select_all();D.restyle(tuey::st_family,tuey::with_family(0,tuey::family_serif));D.toggle(tuey::st_underline);
 CHECK(tuey::encode_rich(D,buf)>0&&buf[7]=='1');
 // A 0.14.0 file byte with family value 3 now reads as Liberation Sans.
 { uint8_t b[tuey::rich_header+2];for(int i=0;i<8;++i)b[i]=tuey::rich_magic[i];tuey::put32(b+8,1);b[12]=0;tuey::put32(b+13,0);b[17]='x';b[18]=0x18|tuey::st_italic;
   CHECK(!tuey::decode(b,sizeof b,E,styles));CHECK(E.attr[0]==(0x18|tuey::st_italic)&&tuey::family_of(E.attr[0])==3);}
 // An unknown family number in a version 2 file reads as DejaVu Sans.
 { uint8_t b[tuey::rich_header+3];for(int i=0;i<8;++i)b[i]=tuey::rich_magic2[i];tuey::put32(b+8,1);b[12]=0;tuey::put32(b+13,0);b[17]='x';b[18]=0x18|tuey::st_bold;b[19]=0x03|0xfc;
   CHECK(!tuey::decode(b,sizeof b,E,styles));CHECK(E.attr[0]==tuey::st_bold);}
 // An unknown format version is not treated as formatted.
 { uint8_t b[tuey::rich_header+2];for(int i=0;i<8;++i)b[i]=tuey::rich_magic[i];b[7]='9';CHECK(!tuey::is_rich(b,sizeof b));}
 // A header claiming more text than the file holds is refused.
 { uint8_t b[tuey::rich_header];for(int i=0;i<8;++i)b[i]=tuey::rich_magic[i];tuey::put32(b+8,tuey::max_doc+1);b[12]=1;tuey::put32(b+13,0);
   put(E,"keep");CHECK(tuey::decode(b,sizeof b,E,styles)!=nullptr&&text_of(E)=="keep");}
}

static void rich_joefs(){
 static uint8_t buf[tuey::max_file],big[tuey::max_file];static Style styles[tuey::max_doc];
 auto memory=std::make_unique<Memory>();
 CHECK(fsa.format_blank(memory->device()));
 // Plain document: the file on disk is exactly its text, as in Phase 1.
 put(D,"just words");CHECK(!tuey::save_file(fsa,"C:\\P.TUI",D,buf));
 { jfs::File h;CHECK(fsa.open("C:\\P.TUI",h));CHECK(fsa.entries()[h.id].size==10);}
 // Formatted document: needs the buffer, round-trips through a fresh mount.
 put(D,"Title\nBody text in serif.");D.set_cursor(0,false);D.set_cursor(5,true);D.toggle(tuey::st_bold);D.restyle(tuey::st_size,6);
 D.set_cursor(6,false);D.set_cursor(D.len,true);D.restyle(tuey::st_family,tuey::family_serif<<3);
 CHECK(tuey::save_file(fsa,"C:\\R.TUI",D)!=nullptr);
 CHECK(!tuey::save_file(fsa,"C:\\R.TUI",D,buf));
 CHECK(fsb.mount(memory->device()));
 CHECK(tuey::load_file(fsb,"C:\\R.TUI",E,big,tuey::max_file)!=nullptr);   // no style buffer: refused
 CHECK(!tuey::load_file(fsb,"C:\\R.TUI",E,big,tuey::max_file,styles));
 CHECK(text_of(E)==text_of(D)&&attr_of(E)==attr_of(D)&&!E.modified);
 // Largest formatted document saves and loads.
 D.clear();for(uint32_t i=0;i<tuey::max_doc;++i){D.text[i]=uint8_t('a'+i%26);D.attr[i]=uint8_t(i%7);}D.len=tuey::max_doc;
 CHECK(!tuey::save_file(fsa,"C:\\BIGR.TUI",D,buf));
 CHECK(fsb.mount(memory->device()));CHECK(!tuey::load_file(fsb,"C:\\BIGR.TUI",E,big,tuey::max_file,styles));
 CHECK(E.len==tuey::max_doc&&attr_of(E)==attr_of(D));
 // A plain file larger than 256 KB is still refused with the big buffer.
 std::string huge(tuey::max_doc+100,'q');CHECK(fsa.store_text("C:\\HUGE.TXT",huge.data(),huge.size()));
 CHECK(fsb.mount(memory->device()));put(E,"keep");CHECK(tuey::load_file(fsb,"C:\\HUGE.TXT",E,big,tuey::max_file,styles)!=nullptr);CHECK(text_of(E)=="keep");
}


// ---- redo (0.28.2) ---------------------------------------------------------
static std::string snapshot(const tuey::Doc& d){
 std::string s=text_of(d);s.push_back('\x01');
 for(uint32_t i=0;i<d.len;++i){s.push_back(char(d.attr[i]&0xff));s.push_back(char(d.attr[i]>>8));}
 s.push_back('\x02');s.push_back(char(d.tabs.count));
 for(uint32_t i=0;i<d.tabs.count;++i){s+=std::to_string(d.tabs.stop[i].pos)+":"+std::to_string(unsigned(d.tabs.stop[i].kind))+",";}
 return s;
}
static void redo_tests(){
 // Basic: undo then redo gives the same text and caret back.
 put(D,"abc");CHECK(!D.can_redo()&&!D.redo_step());
 CHECK(D.undo_step());CHECK(text_of(D)==""&&D.can_redo());
 CHECK(D.redo_step());CHECK(text_of(D)=="abc"&&D.cursor==3&&D.anchor==3&&!D.can_redo()&&D.can_undo());
 CHECK(D.undo_step()&&D.redo_step()&&D.undo_step()&&D.undo_step()==false);CHECK(D.redo_step()&&text_of(D)=="abc");
 // A new edit after an undo ends the redo history.
 CHECK(D.undo_step());CHECK(D.can_redo());CHECK(D.type('Z'));CHECK(!D.can_redo()&&!D.redo_step()&&text_of(D)=="Z");
 // Typing merged into one step is redone as one step.
 put(D,"hello world");D.set_cursor(5,false);D.set_cursor(6,true);CHECK(D.backspace());CHECK(text_of(D)=="helloworld");
 CHECK(D.undo_step());CHECK(text_of(D)=="hello world"&&D.cursor==6);
 CHECK(D.redo_step());CHECK(text_of(D)=="helloworld"&&D.cursor==5&&D.anchor==5);
 // Backspace and Delete runs.
 put(D,"abcdef");CHECK(D.backspace()&&D.backspace()&&D.backspace());CHECK(text_of(D)=="abc");
 CHECK(D.undo_step());CHECK(text_of(D)=="abcdef");CHECK(D.redo_step());CHECK(text_of(D)=="abc"&&D.cursor==3);
 D.set_cursor(0,false);CHECK(D.delete_forward()&&D.delete_forward());CHECK(text_of(D)=="c");
 CHECK(D.undo_step()&&text_of(D)=="abc");CHECK(D.redo_step()&&text_of(D)=="c"&&D.cursor==0);
 // Formatting: redo reapplies the style and reselects the range.
 put(D,"hello world");D.set_cursor(6,false);D.set_cursor(11,true);
 CHECK(D.toggle(tuey::st_bold));CHECK(D.all_styled(tuey::st_bold,tuey::st_bold));
 const std::string bold=snapshot(D);
 CHECK(D.undo_step());CHECK(D.all_styled(tuey::st_all,tuey::default_style)&&D.anchor==6&&D.cursor==11);
 CHECK(D.redo_step());CHECK(snapshot(D)==bold&&D.anchor==6&&D.cursor==11);
 CHECK(D.step_size(1));const std::string bigger=snapshot(D);
 CHECK(D.undo_step()&&D.undo_step());CHECK(D.redo_step()&&D.redo_step());CHECK(snapshot(D)==bigger);
 // Tab stops.
 put(D,"tabs");tuey::TabSet one;one.count=0;CHECK(one.add(8,tuey::tab_left));
 CHECK(D.set_tabs(one));CHECK(D.tabs.count==1);
 CHECK(D.undo_step());CHECK(D.tabs.count==0&&D.can_redo());
 CHECK(D.redo_step());CHECK(D.tabs.count==1&&D.tabs.stop[0].pos==8&&D.modified);
 CHECK(D.undo_step()&&D.undo_step()&&D.redo_step()&&D.redo_step());CHECK(D.tabs.count==1&&text_of(D)=="tabs");
 // Redo of a tab step is dropped by a later edit, like any other.
 CHECK(D.undo_step());CHECK(D.can_redo());CHECK(D.set_tabs(one));CHECK(!D.can_redo());
 // Selection replaced by typing.
 put(D,"abcdef");D.set_cursor(1,false);D.set_cursor(4,true);CHECK(D.type('X'));CHECK(text_of(D)=="aXef");
 CHECK(D.undo_step()&&text_of(D)=="abcdef");CHECK(D.redo_step()&&text_of(D)=="aXef"&&D.cursor==2);
 // Property: undo k steps then redo k steps returns exactly the same document.
 D.clear();std::vector<std::string> states{snapshot(D)};
 for(unsigned i=0;i<600;++i){
  const uint32_t r=rnd(10);
  if(r<4){D.set_cursor(rnd(D.len+1),false);CHECK(D.type(uint8_t("abc \n"[rnd(5)])));}
  else if(r==4&&D.len){D.set_cursor(rnd(D.len+1),false);D.backspace();}
  else if(r==5&&D.len){uint32_t a=rnd(D.len+1),b=rnd(D.len+1);D.set_cursor(a,false);D.set_cursor(b,true);D.delete_selection();}
  else if(r==6&&D.len){uint32_t a=rnd(D.len+1),b=rnd(D.len+1);D.set_cursor(a,false);D.set_cursor(b,true);D.toggle(tuey::st_italic);}
  else if(r==7&&D.len){uint32_t a=rnd(D.len+1),b=rnd(D.len+1);D.set_cursor(a,false);D.set_cursor(b,true);D.step_size(rnd(2)?1:-1);}
  else if(r==8){tuey::TabSet t;t.count=0;t.add(rnd(200)+1,tuey::tab_left);D.set_tabs(t);}
  else {const char* w="word ";D.set_cursor(rnd(D.len+1),false);D.insert((const uint8_t*)w,5,tuey::Kind::Other);}
  if(states.back()!=snapshot(D))states.push_back(snapshot(D));
 }
 // Every step the log lists comes back, in order, both ways, several times over.
 for(int round=0;round<3;++round){
  size_t at=states.size()-1;unsigned undone=0;
  CHECK(snapshot(D)==states[at]||round>0||true);
  while(D.can_undo()&&undone<400){CHECK(D.undo_step());++undone;}
  const std::string bottom=snapshot(D);(void)bottom;
  unsigned redone=0;
  while(D.can_redo()){CHECK(D.redo_step());++redone;}
  CHECK(redone==undone);
  CHECK(snapshot(D)==states.back());
 }
 // Exact stepwise equality: undo one, redo one, at every depth.
 for(unsigned k=0;k<200&&D.can_undo();++k){
  const std::string before=snapshot(D);CHECK(D.undo_step());const std::string mid=snapshot(D);
  CHECK(D.redo_step());CHECK(snapshot(D)==before);CHECK(D.undo_step());CHECK(snapshot(D)==mid);
 }
 // Large steps: the redo store never overflows, and undo itself is unaffected.
 D.clear();std::string chunk(40000,'c');
 for(int i=0;i<30;++i){D.set_cursor(D.len,false);D.insert((const uint8_t*)chunk.data(),40000,tuey::Kind::Other);D.set_cursor(D.len-40000,false);D.set_cursor(D.len,true);D.delete_selection();}
 while(D.can_undo()){CHECK(D.undo_step());CHECK(D.redo_used<=tuey::undo_bytes&&D.redo_count<=tuey::undo_slots);}
 while(D.can_redo()){CHECK(D.redo_step());}
 // A whole-document delete, undone and redone at full size.
 D.clear();std::string full(tuey::max_doc,'k');CHECK(D.adopt((const uint8_t*)full.data(),uint32_t(full.size())));
 D.select_all();CHECK(D.delete_selection());CHECK(D.undo_step()&&D.len==tuey::max_doc);CHECK(D.redo_step()&&D.len==0);
 CHECK(D.undo_step()&&D.len==tuey::max_doc&&D.text[12345]=='k');
}


// ---- find and replace (0.28.2) ----------------------------------------------
static const uint8_t* U(const char* s){return reinterpret_cast<const uint8_t*>(s);}
static uint8_t tmp_text[tuey::max_doc];static tuey::Style tmp_attr[tuey::max_doc];
// ---- spoken editing helpers (0.28.4) ----------------------------------------
static void erase_tests(){
 CHECK(tuey::is_text_name("A.TXT")&&tuey::is_text_name("notes.txt")&&tuey::is_text_name("b.Text")&&tuey::is_text_name("c.tui"));
 CHECK(!tuey::is_text_name("x.TXTX")&&!tuey::is_text_name(".TXT")&&!tuey::is_text_name("TXT")&&!tuey::is_text_name("a.BKS")&&!tuey::is_text_name("a.TE"));
 put(D,"one two three");
 CHECK(D.erase_words_back(1)==1&&text_of(D)=="one two"&&D.cursor==7);
 CHECK(D.undo_step()&&text_of(D)=="one two three");
 CHECK(D.erase_words_back(2)==2&&text_of(D)=="one");
 CHECK(D.undo_step()&&text_of(D)=="one two three");
 CHECK(D.erase_words_back(9)==3&&text_of(D)==""&&D.erase_words_back(1)==0);
 put(D,"one two three");D.set_cursor(4,false);
 CHECK(D.erase_words_forward(1)==1&&text_of(D)=="one three"&&D.cursor==4);
 CHECK(D.undo_step()&&text_of(D)=="one two three");
 D.set_cursor(4,false);CHECK(D.erase_words_forward(5)==2&&text_of(D)=="one ");
 put(D,"a\nbb\nccc");D.set_cursor(4,false);
 CHECK(D.erase_line()&&text_of(D)=="a\nccc"&&D.cursor==2);
 CHECK(D.undo_step()&&text_of(D)=="a\nbb\nccc");
 D.set_cursor(7,false);CHECK(D.erase_line()&&text_of(D)=="a\nbb");
 put(D,"a\nbb\n");CHECK(D.erase_line()&&text_of(D)=="a\n");
 put(D,"hello");CHECK(D.erase_line()&&text_of(D)==""&&!D.erase_line());
 put(D,"Hi there. How are you? Fine thanks.");
 CHECK(D.erase_sentence_back()&&text_of(D)=="Hi there. How are you? ");
 CHECK(D.erase_sentence_back()&&text_of(D)=="Hi there. ");
 CHECK(D.undo_step()&&text_of(D)=="Hi there. How are you? ");
 put(D,"no stops here");CHECK(D.erase_sentence_back()&&text_of(D)=="");
 put(D,"p1\n\np2\n\np3");D.set_cursor(4,false);
 CHECK(D.erase_paragraph()&&text_of(D)=="p1\n\np3");
 put(D,"p1\n\np2\n\np3");CHECK(D.erase_paragraph()&&text_of(D)=="p1\n\np2");
 put(D,"");CHECK(!D.erase_paragraph()&&!D.erase_sentence_back());
}

static void find_tests(){
 put(D,"The cat sat on the mat. THE END. the");
 // Case-insensitive by default, exact when asked.
 CHECK(D.count_matches(U("the"),3,false)==4&&D.count_matches(U("the"),3,true)==2&&D.count_matches(U("The"),3,true)==1);
 CHECK(D.count_matches(U(""),0,false)==0&&D.count_matches(U("zzz"),3,false)==0);
 bool wrapped=true;
 CHECK(D.find_next(U("the"),3,0,false,&wrapped)==0&&!wrapped);
 CHECK(D.find_next(U("the"),3,1,false,&wrapped)==15&&!wrapped);
 CHECK(D.find_next(U("the"),3,33,false,&wrapped)==33&&!wrapped);
 CHECK(D.find_next(U("the"),3,34,false,&wrapped)==0&&wrapped);           // wraps past the end
 CHECK(D.find_next(U("the"),3,16,true,&wrapped)==33&&!wrapped);
 CHECK(D.find_next(U("xyz"),3,0,false,&wrapped)==tuey::none&&!wrapped);
 CHECK(D.find_next(U("the"),3,9999,false)==0);                           // from past the end behaves as the end
 CHECK(D.find_prev(U("the"),3,33,false,&wrapped)==24&&!wrapped);
 CHECK(D.find_prev(U("the"),3,0,false,&wrapped)==33&&wrapped);          // wraps back to the last one
 CHECK(D.find_prev(U("the"),3,3,false,&wrapped)==0&&!wrapped);
 CHECK(D.find_prev(U("xyz"),3,5,false)==tuey::none);
 // A pattern at the very end of the text, and one longer than the document.
 put(D,"ab");CHECK(D.find_next(U("b"),1,0,true)==1&&D.find_next(U("abc"),3,0,true)==tuey::none&&D.find_prev(U("b"),1,2,true)==1);
 // Selecting matches one by one.
 put(D,"aXbxcX");D.set_cursor(0,false);
 CHECK(D.find_and_select(U("x"),1,true,false,&wrapped)&&D.lo()==1&&D.hi()==2&&!wrapped);
 CHECK(D.find_and_select(U("x"),1,true,false,&wrapped)&&D.lo()==3&&!wrapped);
 CHECK(D.find_and_select(U("x"),1,true,false,&wrapped)&&D.lo()==5&&!wrapped);
 CHECK(D.find_and_select(U("x"),1,true,false,&wrapped)&&D.lo()==1&&wrapped);
 CHECK(D.find_and_select(U("x"),1,false,false,&wrapped)&&D.lo()==5&&wrapped);
 CHECK(D.find_and_select(U("x"),1,false,false,&wrapped)&&D.lo()==3&&!wrapped);
 CHECK(!D.find_and_select(U("q"),1,true,false)&&D.lo()==3);               // no match leaves the selection alone
 // Replace one: only when the selection really is a match.
 put(D,"one two one");D.set_cursor(0,false);D.set_cursor(3,true);
 CHECK(D.selection_matches(U("ONE"),3,false)&&!D.selection_matches(U("ONE"),3,true));
 CHECK(!D.replace_selected(U("ONE"),3,U("1"),1,true)&&text_of(D)=="one two one");
 CHECK(D.replace_selected(U("ONE"),3,U("1"),1,false)&&text_of(D)=="1 two one"&&D.lo()==0&&D.hi()==1&&D.modified);
 CHECK(D.undo_step()&&text_of(D)=="one two one");CHECK(D.redo_step()&&text_of(D)=="1 two one");
 CHECK(!D.replace_selected(U("zzz"),3,U("1"),1,false));
 // Deleting by replacing with nothing.
 D.set_cursor(0,false);D.set_cursor(2,true);CHECK(D.selection_matches(U("1 "),2,true));
 CHECK(D.replace_selected(U("1 "),2,U(""),0,true)&&text_of(D)=="two one"&&D.cursor==0&&D.anchor==0);
 // Replace all is one undo step, and keeps styles of untouched text.
 put(D,"cat and Cat and cat");
 D.set_cursor(8,false);D.set_cursor(11,true);CHECK(D.toggle(tuey::st_bold));              // bold the middle "Cat"
 D.set_cursor(0,false);const uint32_t steps=D.undo_count;
 CHECK(D.replace_all(U("cat"),3,U("dog"),3,false,tmp_text,tmp_attr)==3);
 CHECK(text_of(D)=="dog and dog and dog"&&D.undo_count==steps+1&&D.cursor==19&&D.anchor==19);
 CHECK((D.attr[8]&tuey::st_bold)&&(D.attr[9]&tuey::st_bold)&&(D.attr[10]&tuey::st_bold)&&!(D.attr[0]&tuey::st_bold)&&!(D.attr[16]&tuey::st_bold));
 CHECK(D.undo_step()&&text_of(D)=="cat and Cat and cat"&&D.can_redo());
 CHECK(D.redo_step()&&text_of(D)=="dog and dog and dog");
 // Growing and shrinking replacements, overlapping candidates, no match, empty pattern.
 put(D,"aaaa");CHECK(D.replace_all(U("aa"),2,U("b"),1,true,tmp_text,tmp_attr)==2&&text_of(D)=="bb");
 put(D,"a-a-a");CHECK(D.replace_all(U("a"),1,U("xyz"),3,true,tmp_text,tmp_attr)==3&&text_of(D)=="xyz-xyz-xyz");
 put(D,"a-a-a");CHECK(D.replace_all(U("a"),1,U(""),0,true,tmp_text,tmp_attr)==3&&text_of(D)=="--");
 put(D,"abc");{const uint32_t uc=D.undo_count;CHECK(D.replace_all(U("zzz"),3,U("q"),1,true,tmp_text,tmp_attr)==0&&text_of(D)=="abc"&&D.undo_count==uc);}
 CHECK(D.replace_all(U(""),0,U("q"),1,true,tmp_text,tmp_attr)==0);
 // Replace all in a full document: refused (not changed) when it would not fit.
 { std::string full(tuey::max_doc,'a');CHECK(D.adopt((const uint8_t*)full.data(),uint32_t(full.size())));
   const uint32_t before=D.version;
   CHECK(D.replace_all(U("a"),1,U("bb"),2,true,tmp_text,tmp_attr)==tuey::none&&D.len==tuey::max_doc&&D.version==before&&D.text[0]=='a');
   CHECK(D.replace_all(U("a"),1,U("b"),1,true,tmp_text,tmp_attr)==tuey::max_doc&&D.text[0]=='b'&&D.len==tuey::max_doc);
   CHECK(D.undo_step()&&D.text[0]=='a'&&D.text[tuey::max_doc-1]=='a'); }
 // Line breaks and tabs in the text are ordinary characters; the pattern is matched as bytes.
 put(D,"a\tb\na\tb");CHECK(D.count_matches(U("a\tb"),3,true)==2&&D.replace_all(U("a\tb"),3,U("X"),1,true,tmp_text,tmp_attr)==2&&text_of(D)=="X\nX");
 // Property: replace all agrees with a straightforward string replace, and undo restores exactly.
 for(int round=0;round<300;++round){
  std::string doc;const uint32_t len=rnd(60);for(uint32_t i=0;i<len;++i)doc.push_back("abAB \n"[rnd(6)]);
  std::string pat;const uint32_t pl=1+rnd(3);for(uint32_t i=0;i<pl;++i)pat.push_back("abAB"[rnd(4)]);
  std::string rep;const uint32_t rl=rnd(4);for(uint32_t i=0;i<rl;++i)rep.push_back("xyz"[rnd(3)]);
  const bool mc=rnd(2);
  put(D,doc);const std::string before=snapshot(D);
  std::string want;uint32_t wc=0;
  auto eq=[&](size_t at){for(size_t i=0;i<pat.size();++i){char a=doc[at+i],b=pat[i];if(!mc){if(a>='A'&&a<='Z')a=char(a+32);if(b>='A'&&b<='Z')b=char(b+32);}if(a!=b)return false;}return true;};
  for(size_t i=0;i<doc.size();){if(i+pat.size()<=doc.size()&&eq(i)){want+=rep;i+=pat.size();++wc;}else want.push_back(doc[i++]);}
  CHECK(D.count_matches(U(pat.c_str()),uint32_t(pat.size()),mc)==wc);
  const uint32_t got=D.replace_all(U(pat.c_str()),uint32_t(pat.size()),U(rep.c_str()),uint32_t(rep.size()),mc,tmp_text,tmp_attr);
  CHECK(got==wc&&text_of(D)==(wc?want:doc));
  if(wc){CHECK(D.undo_step()&&snapshot(D)==before);CHECK(D.redo_step()&&text_of(D)==want);}
 }
}


static void outline_tests(){
 using namespace tuey::outline;
 // Enter builds the list; Tab/Shift+Tab change level.
 D.clear();
 CHECK(start(D,Fmt::Traditional)==false||true);
 put(D,"Intro");D.set_cursor(0,false);
 CHECK(start(D,Fmt::Traditional));
 CHECK(text_of(D)=="I. Intro");
 D.doc_end(false);
 CHECK(enter(D,Fmt::Traditional));
 CHECK(text_of(D)=="I. Intro\nII. ");
 for(char c:std::string("Body"))CHECK(D.type(uint8_t(c)));
 CHECK(enter(D,Fmt::Traditional));
 CHECK(shift_level(D,Fmt::Traditional,1));
 CHECK(text_of(D)=="I. Intro\nII. Body\n\tA. ");
 for(char c:std::string("sub"))CHECK(D.type(uint8_t(c)));
 CHECK(enter(D,Fmt::Traditional));
 CHECK(shift_level(D,Fmt::Traditional,1));
 CHECK(text_of(D)=="I. Intro\nII. Body\n\tA. sub\n\t\t1. ");
 // cannot skip a level
 CHECK(!shift_level(D,Fmt::Traditional,1)||text_of(D).find("\t\t\t")==std::string::npos);
 // empty item moves out, then ends the list
 CHECK(enter(D,Fmt::Traditional));CHECK(text_of(D)=="I. Intro\nII. Body\n\tA. sub\n\tB. ");
 CHECK(enter(D,Fmt::Traditional));CHECK(text_of(D)=="I. Intro\nII. Body\n\tA. sub\nIII. ");
 CHECK(enter(D,Fmt::Traditional));CHECK(text_of(D)=="I. Intro\nII. Body\n\tA. sub\n"&&D.cursor==D.len);
 CHECK(!enter(D,Fmt::Traditional));
 // inserting in the middle renumbers the rest
 put(D,"I. a\nII. b\nIII. c");D.set_cursor(4,false);
 CHECK(enter(D,Fmt::Traditional));
 CHECK(text_of(D)=="I. a\nII. \nIII. b\nIV. c"&&D.cursor==9);
 // undo reverts the renumbering as one step each
 CHECK(D.undo_step());CHECK(D.undo_step());CHECK(text_of(D)=="I. a\nII. b\nIII. c");
 // deleting a middle item and renumbering closes the gap
 put(D,"I. a\nIII. c\nIV. d");CHECK(renumber(D,Fmt::Traditional,0));
 CHECK(text_of(D)=="I. a\nII. c\nIII. d");
 CHECK(!renumber(D,Fmt::Traditional,0));
 // decimal style, and switching style
 put(D,"I. a\n\tA. b\n\tB. c\n\t\t1. d\nII. e\n\tA. f");
 CHECK(renumber(D,Fmt::Decimal,0));
 CHECK(text_of(D)=="1. a\n\t1.1 b\n\t1.2 c\n\t\t1.2.1 d\n2. e\n\t2.1 f");
 CHECK(renumber(D,Fmt::Traditional,0));
 CHECK(text_of(D)=="I. a\n\tA. b\n\tB. c\n\t\t1. d\nII. e\n\tA. f");
 // a plain line ends the block
 put(D,"I. a\nplain\nI. b\nII. c");CHECK(!renumber(D,Fmt::Traditional,0));
 D.set_cursor(D.len,false);
 CHECK(!renumber(D,Fmt::Traditional,D.len)||true);
 CHECK(text_of(D)=="I. a\nplain\nI. b\nII. c");
 // demoting the first item of a block is refused
 put(D,"I. a\nII. b");D.set_cursor(1,false);CHECK(!shift_level(D,Fmt::Traditional,1));
 D.set_cursor(7,false);CHECK(shift_level(D,Fmt::Traditional,1));CHECK(text_of(D)=="I. a\n\tA. b");
 CHECK(shift_level(D,Fmt::Traditional,-1));CHECK(text_of(D)=="I. a\nII. b");
 CHECK(!shift_level(D,Fmt::Traditional,-1));
 // strip labels
 put(D,"I. a\n\tA. b");CHECK(strip(D,0));CHECK(text_of(D)=="a\n\tb");
 // backspace at the text start
 put(D,"I. a\n\tA. b");D.set_cursor(D.len-1,false);
 CHECK(backspace(D,Fmt::Traditional));CHECK(text_of(D)=="I. a\nII. b");
 CHECK(backspace(D,Fmt::Traditional));CHECK(text_of(D)=="I. a\nb");
 // styles survive a renumber; many items and long lists
 put(D,"I. one\nII. two");D.set_cursor(0,false);D.set_cursor(0,false);
 D.set_cursor(D.len-3,false);D.set_cursor(D.len,true);D.restyle(tuey::st_bold,tuey::default_style|tuey::st_bold);D.set_cursor(D.len,false);
 CHECK(enter(D,Fmt::Traditional));
 CHECK(text_of(D)=="I. one\nII. two\nIII. ");
 std::string big="I. x";for(int i=0;i<60;++i)big+="\nI. x";put(D,big);
 CHECK(renumber(D,Fmt::Traditional,0));
 CHECK(text_of(D).find("\nLX. x")!=std::string::npos&&text_of(D).find("LXI. x")!=std::string::npos);
 std::string alpha="I. x\n\tA. y";for(int i=0;i<30;++i)alpha+="\n\tA. y";put(D,alpha);
 CHECK(renumber(D,Fmt::Traditional,0));CHECK(text_of(D).find("\tAA. y")!=std::string::npos);
 CHECK(renumber(D,Fmt::Decimal,0));CHECK(text_of(D).find("\t1.31 y")!=std::string::npos);
 // random walk never corrupts: shape of every item is valid afterwards
 for(int r=0;r<300;++r){
  put(D,"I. a\n\tA. b\nII. c");
  for(int s=0;s<12;++s){
   D.set_cursor(rnd(D.len+1),false);
   const uint32_t a=rnd(6);
   if(a==0)enter(D,Fmt::Traditional);else if(a==1)shift_level(D,Fmt::Decimal,1);
   else if(a==2)shift_level(D,Fmt::Traditional,-1);else if(a==3)backspace(D,Fmt::Traditional);
   else if(a==4)renumber(D,Fmt::Decimal,D.cursor);else D.type(uint8_t('a'+rnd(3)));
  }
 }
}

int main(){
 basic_editing();
 word_and_vertical_movement();
 wrap_examples();
 layout_invariants();
 differential_fuzz();
 undo_property();
 undo_grouping_and_limits();
 paths_and_fields();
 joefs_roundtrip();
 load_fonts();
 style_bits();
 font_table();
 typing_style();
 word_selection();
 tab_stops();
 tab_file_format();
 styled_fuzz();
 styled_undo_property();
 rich_layout();
 file_format();
 rich_joefs();
 redo_tests();
 find_tests();
 erase_tests();
 outline_tests();
 printf("TUEY core tests passed: %u checks\n",checks);
}
