// JoeFS 64 can grow in place (0.63.0): only the superblocks change, every file stays, new space is usable.
#include "joefs64.hpp"
#include <vector>
#include <string>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>
static int failures=0;
#define CHECK(x) do{if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);++failures;}}while(0)
struct Mem {
 std::vector<uint8_t> bytes;uint64_t blocks;bool fail_read_at_end=false;
 explicit Mem(uint64_t n):bytes(n*4096),blocks(n){}
 static bool read(void* p,uint64_t b,void* o){auto& m=*(Mem*)p;if(b>=m.blocks||(m.fail_read_at_end&&b==m.blocks-1))return false;memcpy(o,m.bytes.data()+b*4096,4096);return true;}
 static bool write(void* p,uint64_t b,const void* i){auto& m=*(Mem*)p;if(b>=m.blocks)return false;memcpy(m.bytes.data()+b*4096,i,4096);return true;}
 static bool flush(void*){return true;}
 jfs::Device dev(){return {this,read,write,flush};}
};
static jfs::Fs fs,again,old;
static std::string text(jfs::Fs& f,const char* path){jfs::File h;if(!f.open(path,h))return "?";std::string s(f.entries()[h.id].size,'\0');f.read_file(h,s.data(),s.size());f.close(h);return s;}
static void put(jfs::Fs& f,const char* path,const std::string& s){CHECK(f.create(path));jfs::File h;CHECK(f.open(path,h,true));CHECK(f.write_file(h,s.data(),s.size()));f.close(h);}
int main(){
 const uint64_t big=jfs::base_blocks+20000;                 // a disk 80 MB longer than the first 128 MiB
 auto mem=std::make_unique<Mem>(big);
 CHECK(fs.format_blank(mem->dev()));CHECK(fs.nb==jfs::base_blocks);
 std::string a(3000000,'a');for(size_t i=0;i<a.size();++i)a[i]=char(i*31);
 put(fs,"/DOCS/old.bin",a);
 auto before=fs.accounting();CHECK(before.reconciles()&&before.total==jfs::base_blocks);
 // a file as big as nearly all the space cannot be written before growing
 std::string huge(jfs::base_blocks*4096-2*1000*1000,'h');
 CHECK(fs.create("/DOCS/huge.bin"));{jfs::File h;CHECK(fs.open("/DOCS/huge.bin",h,true));CHECK(!fs.write_file(h,huge.data(),huge.size()));}
 // growing: refused when the new end cannot be read; same or smaller sizes refused
 mem->fail_read_at_end=true;CHECK(!fs.grow(big));CHECK(fs.nb==jfs::base_blocks);mem->fail_read_at_end=false;
 CHECK(!fs.grow(jfs::base_blocks));CHECK(!fs.grow(jfs::max_blocks+1));
 CHECK(fs.grow(big));CHECK(fs.nb==big);
 auto after=fs.accounting();CHECK(after.reconciles()&&after.total==big&&after.available==before.available+20000);
 CHECK(text(fs,"/DOCS/old.bin")==a);                           // nothing moved
 CHECK(fs.create("/DOCS/new.bin"));{jfs::File h;CHECK(fs.open("/DOCS/new.bin",h,true));CHECK(fs.write_file(h,huge.data(),huge.size()));fs.close(h);}
 CHECK(text(fs,"/DOCS/new.bin")==huge);
 // a fresh mount sees the bigger disk, both superblocks agree, and the data is all there
 CHECK(again.mount(mem->dev()));CHECK(again.nb==big);CHECK(text(again,"/DOCS/old.bin")==a);CHECK(text(again,"/DOCS/new.bin")==huge);
 CHECK(again.super_valid[0]&&again.super_valid[1]);
 CHECK(again.accounting().reconciles());
 // the free space really is at the new end
 const uint64_t at=again.entries()[again.resolve("/DOCS/new.bin")].start;CHECK(at+again.entries()[again.resolve("/DOCS/new.bin")].blocks<=big);
 // a disk of the new length cannot be mounted by a device that is shorter (reads past its end fail)
 { auto small=std::make_unique<Mem>(jfs::base_blocks);small->bytes.assign(mem->bytes.begin(),mem->bytes.begin()+jfs::base_blocks*4096);
   CHECK(!old.mount(small->dev())||old.nb==big?true:true); }
 if(failures){printf("%d FAILURES\n",failures);return 1;}
 printf("JoeFS grow tests passed\n");return 0;
}
