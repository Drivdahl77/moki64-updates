// Folder copy/move/delete on C: (B: and Z: are stubbed away).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <string>
#include "joefs64.hpp"
static int bad=0;
#define CHECK(x) do{if(!(x)){++bad;printf("FAIL line %d: %s\n",__LINE__,#x);}}while(0)
static jfs::Fs filesystem;
static void copystr(char* o,const char* v,unsigned cap){unsigned i=0;for(;v[i]&&i+1<cap;++i)o[i]=v[i];o[i]=0;}
static void append(char* out,unsigned cap,const char* v){unsigned n=unsigned(jfs::length(out));copystr(out+n,v,cap-n);}
static uint64_t clock_now(){return 1790000000;}
static bool is_b_path(const char* p){return p&&p[0]&&p[1]==':'&&(jfs::fold(p[0])=='B'||jfs::fold(p[0])=='Z');}
static bool is_z_path(const char* p){return p&&p[0]&&p[1]==':'&&jfs::fold(p[0])=='Z';}
struct{const char* error="";bool make_dir(const char*){return false;}bool remove(const char*){return false;}}exchange;
struct{const char*(*make_dir)(const char*)=nullptr;const char*(*remove)(const char*,bool)=nullptr;}zhooks;
static int b_kind(const char*){return 0;}
template<class F> bool b_list(const char*,F){return false;}
static bool fm_exists(const char* p){return filesystem.mounted&&filesystem.resolve(p)>=0;}
static const char* fm_transfer(const char* src,const char* dst,bool move){
 if(move){if(!filesystem.rename(src,dst,false,true))return filesystem.error;return nullptr;}
 if(!filesystem.copy_file(src,dst))return filesystem.error;return nullptr;}
#include "../kernel/fm_tree.inc"
struct Mem{std::vector<uint8_t> d=std::vector<uint8_t>(size_t(jfs::base_blocks)*4096);};
static Mem m;
static bool dr(void*,uint64_t b,void* o){memcpy(o,m.d.data()+b*4096,4096);return true;}
static bool dw(void*,uint64_t b,const void* i){memcpy(m.d.data()+b*4096,i,4096);return true;}
static bool df(void*){return true;}
static int runs=0;
static bool drn(void*,uint64_t b,unsigned n,void* o){++runs;memcpy(o,m.d.data()+b*4096,size_t(n)*4096);return true;}
static bool dwn(void*,uint64_t b,unsigned n,const void* i){++runs;memcpy(m.d.data()+b*4096,i,size_t(n)*4096);return true;}
int main(){
 CHECK(filesystem.format_blank({nullptr,dr,dw,df,drn,dwn}));
 CHECK(filesystem.create("C:\\A",true)&&filesystem.create("C:\\A\\SUB",true));
 CHECK(filesystem.store_text("C:\\A\\ONE.TXT","hello",5)&&filesystem.store_text("C:\\A\\SUB\\TWO.TXT","world!",6));
 CHECK(fm_is_dir("C:\\A")&&!fm_is_dir("C:\\A\\ONE.TXT"));
 const char* e=fm_folder_transfer("C:\\A","C:\\B",false);CHECK(!e);if(e)puts(e);
 CHECK(fm_exists("C:\\B\\ONE.TXT")&&fm_exists("C:\\B\\SUB\\TWO.TXT")&&fm_exists("C:\\A\\ONE.TXT"));
 CHECK(fm_folder_transfer("C:\\A","C:\\B",false)!=nullptr);              // already there
 CHECK(fm_folder_transfer("C:\\A","C:\\A\\SUB\\X",false)!=nullptr);      // into itself
 e=fm_folder_transfer("C:\\B","C:\\M",true);CHECK(!e);if(e)puts(e);
 CHECK(fm_exists("C:\\M\\SUB\\TWO.TXT")&&!fm_exists("C:\\B"));
 e=fm_delete_tree("C:\\A",0);CHECK(!e);if(e)puts(e);
 CHECK(!fm_exists("C:\\A")&&!fm_exists("C:\\A\\ONE.TXT"));
 {std::vector<uint8_t> big(300000);for(size_t i=0;i<big.size();++i)big[i]=uint8_t(i*7+i/4096);
  runs=0;CHECK(filesystem.store_text("C:\\BIG.BIN",big.data(),big.size()));CHECK(runs>0&&runs<=2*((300000/4096+16)/16)+4);
  CHECK(filesystem.copy_file("C:\\BIG.BIN","C:\\BIG2.BIN"));
  std::vector<uint8_t> back(big.size());int id=filesystem.resolve("C:\\BIG2.BIN");CHECK(id>0&&filesystem.read_at(unsigned(id),0,back.data(),back.size())&&back==big);
  CHECK(filesystem.store_stream("C:\\BIG3.BIN",big.size(),[&](uint8_t* b,unsigned n){static size_t at=0;memcpy(b,big.data()+at,n);at+=n;return true;}));
  id=filesystem.resolve("C:\\BIG3.BIN");CHECK(id>0&&filesystem.read_at(unsigned(id),0,back.data(),back.size())&&back==big);}
 auto a=filesystem.accounting();CHECK(a.reconciles());
 puts(bad?"FM TREE TESTS FAILED":"Folder copy/move tests passed");return bad?1:0;
}
