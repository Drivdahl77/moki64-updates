#include "joefs64.hpp"
#include <vector>
#include <string>
#include <cstdio>
#include <cassert>
#include <cstring>
#include <functional>
#include <memory>
struct Memory {
 std::vector<uint8_t> bytes=std::vector<uint8_t>(jfs::disk_blocks*jfs::block_size);
 int boundary=-1,calls=0;bool torn=false;bool read_error=false;
 static bool read(void* p,uint64_t b,void* out){auto& m=*(Memory*)p;if(m.read_error||b>=jfs::disk_blocks)return false;memcpy(out,m.bytes.data()+b*4096,4096);return true;}
 static bool write(void* p,uint64_t b,const void* in){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;if(m.calls++==m.boundary){if(m.torn)memcpy(m.bytes.data()+b*4096,in,512);return false;}memcpy(m.bytes.data()+b*4096,in,4096);return true;}
 static bool flush(void* p){auto& m=*(Memory*)p;return m.calls++!=m.boundary;}
 jfs::Device device(){return {this,read,write,flush};}
};
static jfs::Fs fs,remount;
std::string contents(jfs::Fs& f,const char* path){jfs::File h;assert(f.open(path,h));std::string s(f.entries()[h.id].size,'\0');assert(f.read_file(h,s.data(),s.size()));f.close(h);return s;}
void write_text(const char* path,const std::string& s){jfs::File h;assert(fs.open(path,h,true));assert(fs.write_file(h,s.data(),s.size()));fs.close(h);}
int main(){
 auto memory=std::make_unique<Memory>();auto& m=*memory;
 assert(!fs.mount(m.device()));assert(fs.format_blank(m.device()));assert(fs.resolve("C:\\DOCS\\TUEY")>0);assert(fs.resolve("/DOCS/BUBBA")>0);
 assert(!fs.format_blank(m.device()));assert(fs.mount(m.device()));
 assert(fs.create("/DOCS/One",true));assert(fs.create("/DOCS/One/Two",true));assert(fs.chdir("/docs/one/two"));
 char path[1024];assert(fs.path(fs.cwd,path,sizeof path));assert(std::string(path)=="C:\\DOCS\\One\\Two");
 assert(fs.resolve(".././Two")==int(fs.cwd));assert(fs.create("This is a long filename beyond eight characters.txt"));
 std::string payload;for(unsigned i=0;i<17013;++i)payload+=char(i*17%256);
 write_text("This is a long filename beyond eight characters.txt",payload);
 assert(contents(fs,"This is a long filename beyond eight characters.txt")==payload);
 assert(fs.copy_file("This is a long filename beyond eight characters.txt","/BASIC/copy.bin"));assert(contents(fs,"/BASIC/copy.bin")==payload);
 assert(fs.rename("/BASIC/copy.bin","/GAMES/moved.bin"));assert(fs.rename("/GAMES/moved.bin","/GAMES/renamed.bin",false,true));
 assert(!fs.rename("/GAMES/renamed.bin","/BASIC/no.bin",false,true));
 assert(fs.create("/GAMES/existing"));assert(!fs.copy_file("/GAMES/renamed.bin","/GAMES/existing"));assert(fs.copy_file("/GAMES/renamed.bin","/GAMES/existing",true));
 assert(!fs.remove("/DOCS/One",true));assert(!fs.rename("/DOCS/One","/DOCS/One/Two/loop"));assert(!fs.remove("C:\\",true));
 assert(!fs.create("bad:name"));assert(!fs.create("bad*name"));assert(!fs.create("trailing."));assert(!fs.create("/absent/file"));
 assert(!fs.create(std::string(128,'a').c_str()));assert(fs.create(std::string(127,'a').c_str()));assert(!fs.create(std::string(127,'A').c_str()));
 assert(fs.create("caf\xc3\xa9.txt"));assert(!fs.create("\xc0\xaf"));assert(!fs.create("\xed\xa0\x80"));assert(!fs.create("\xf4\x90\x80\x80"));
 jfs::File file;assert(fs.open("/GAMES/existing",file,true));assert(fs.append(file,"TAIL",4));assert(contents(fs,"/GAMES/existing")==payload+"TAIL");
 assert(fs.truncate(file,9001));assert(contents(fs,"/GAMES/existing")==payload.substr(0,9001));assert(fs.truncate(file,20000));assert(contents(fs,"/GAMES/existing")==payload.substr(0,9001)+std::string(10999,0));
 file.position=5000;assert(fs.write_file(file,"PATCH",5));assert(contents(fs,"/GAMES/existing").substr(5000,5)=="PATCH");fs.close(file);assert(!fs.read_file(file,path,1));
 assert(fs.open("/GAMES/existing",file,true));assert(fs.create("/TEMP/new"));assert(!fs.write_file(file,"X",1));
 assert(remount.mount(m.device()));assert(contents(remount,"/GAMES/renamed.bin")==payload);
 assert(fs.remove("/TEMP/new",false));assert(fs.remove("caf\xc3\xa9.txt",false));assert(fs.resolve("/GAMES/renamed.bin/child")<0);
 assert(fs.create("/TEMP/Deep",true));assert(fs.chdir("/TEMP/Deep"));
 std::string segment(120,'d');for(unsigned depth=0;depth<8;++depth){assert(fs.create(segment.c_str(),true));assert(fs.chdir(segment.c_str()));}
 assert(!fs.create(segment.c_str(),true));assert(fs.path(fs.cwd,path,sizeof path));std::string destination=std::string(path)+"/DOCS";
 assert(!fs.rename("/DOCS",destination.c_str()));assert(fs.resolve("/DOCS/One/Two")>0);assert(fs.chdir("/DOCS/One/Two"));
 puts("PASS file API: nested paths, UTF-8, long names, read/write/append/truncate/close, binary copy/move/rename/overwrite, errors, reboot");
 // A failed mount or refused format must leave every byte untouched.
 auto baseline=m.bytes;assert(!fs.format_blank(m.device()));assert(m.bytes==baseline);
 m.read_error=true;assert(!fs.mount(m.device()));m.read_error=false;assert(m.bytes==baseline);assert(fs.mount(m.device()));
 auto backup=m.bytes;for(unsigned bank=0;bank<2;++bank){m.bytes=backup;m.bytes[(2+16*bank)*4096+10]^=1;assert(remount.mount(m.device()));assert(contents(remount,"/GAMES/renamed.bin")==payload);}
 m.bytes=backup;m.bytes[2*4096+10]^=1;m.bytes[18*4096+10]^=1;assert(!remount.mount(m.device()));m.bytes=backup;
 // Checksum-valid corrupt metadata is also rejected (overlap, cycles, duplicates).
 for(unsigned corruption=0;corruption<4;++corruption){m.bytes=backup;for(unsigned bank=0;bank<2;++bank){auto b=(jfs::SmallBank*)(m.bytes.data()+(2+bank*16)*4096);if(corruption==0)b->entries[1].parent=1;if(corruption==1)b->entries[1].parent=999;if(corruption==2){b->entries[2]=b->entries[1];}if(corruption==3){b->entries[1].kind=1;b->entries[1].size=4096;b->entries[1].blocks=1;b->entries[1].start=2;}b->checksum=0;b->checksum=jfs::crc(b,sizeof *b);}assert(!remount.mount(m.device()));}
 m.bytes=backup;assert(fs.mount(m.device()));
 jfs::File broken;assert(fs.open("/GAMES/renamed.bin",broken));m.read_error=true;assert(!fs.read_file(broken,path,1));assert(!fs.mounted);m.read_error=false;assert(fs.mount(m.device()));
 puts("PASS read faults, nonblank-format refusal, checksum fallback, dual-corruption refusal, structurally corrupt snapshots");
 // Interrupt every write/flush boundary, including torn blocks. Either complete old or complete new state is required.
 assert(fs.create("/TEMP/atomic"));write_text("/TEMP/atomic","OLD");baseline=m.bytes;
 unsigned scenarios=0;
 for(unsigned op=0;op<6;++op)for(unsigned torn=0;torn<2;++torn){
  m.bytes=baseline;m.boundary=-1;m.calls=0;assert(fs.mount(m.device()));
  auto operation=[&](){switch(op){case 0:return fs.create("/TEMP/created");case 1:{jfs::File h;assert(fs.open("/TEMP/atomic",h,true));return fs.truncate(h,9000);}case 2:return fs.rename("/TEMP/atomic","/BASIC/atomic");case 3:return fs.remove("/TEMP/atomic",false);case 4:return fs.copy_file("/TEMP/atomic","/TEMP/copied");default:{jfs::File h;assert(fs.open("/TEMP/atomic",h,true));return fs.write_file(h,"NEW",3);}}};
  assert(operation());int boundaries=m.calls;
  for(int boundary=0;boundary<boundaries;++boundary){m.bytes=baseline;m.calls=0;m.boundary=boundary;m.torn=torn;assert(fs.mount(m.device()));assert(!operation());assert(!fs.mounted);m.boundary=-1;assert(remount.mount(m.device()));
   int old=remount.resolve("/TEMP/atomic"),moved=remount.resolve("/BASIC/atomic");
   if(op==2){assert((old>=0)!=(moved>=0));assert(contents(remount,old>=0?"/TEMP/atomic":"/BASIC/atomic")=="OLD");}
   else if(op==3){if(old>=0)assert(contents(remount,"/TEMP/atomic")=="OLD");}
   else if(op==1){auto s=contents(remount,"/TEMP/atomic");assert(s=="OLD"||s=="OLD"+std::string(8997,0));}
   else if(op==5){auto s=contents(remount,"/TEMP/atomic");assert(s=="OLD"||s=="NEW");}
   else {assert(contents(remount,"/TEMP/atomic")=="OLD");if(op==4&&remount.resolve("/TEMP/copied")>=0)assert(contents(remount,"/TEMP/copied")=="OLD");}
   ++scenarios;
  }
 }
 m.boundary=-1;m.bytes=baseline;assert(fs.mount(m.device()));printf("PASS %u interrupted-write/flush and torn-block cases across create/truncate/move/delete/copy/overwrite\n",scenarios);
 // Fill almost the disk; COW must refuse overwrite without damaging existing data.
 assert(fs.create("/TEMP/large"));jfs::File large;assert(fs.open("/TEMP/large",large,true));fs.mark();uint64_t longest=0,run=0;for(uint64_t bi=0;bi<fs.nb;++bi){const auto bit=fs.used[bi];run=bit?0:run+1;if(run>longest)longest=run;}assert(longest>16000);assert(fs.truncate(large,(longest-1)*4096));auto before=m.bytes;assert(!fs.append(large,"x",1));assert(m.bytes==before);assert(fs.mounted);
 assert(!fs.create("/TEMP/large"));puts("PASS disk exhaustion preserves existing files");
 m.bytes=baseline;assert(fs.mount(m.device()));unsigned count=0;while(fs.create(("/TEMP/f"+std::to_string(count)).c_str()))++count;assert(count>200);assert(std::string(fs.error).find("CATALOG FULL")!=std::string::npos);assert(remount.mount(m.device()));puts("PASS catalog exhaustion without metadata damage");
 puts("ALL STORAGE TESTS PASSED");return 0;
}
