// Host tests for FAT32 writing (0.27.0). Usage: fat32-write IMAGE OUTDIR
// Works on a copy of the image; afterwards tests/fat32_check.py checks the disk independently.
#include "fat32.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
struct Disk{
 FILE*f;uint64_t sectors;unsigned writes=0,flushes=0;
 static bool read(void*p,uint64_t n,void*b){auto&d=*(Disk*)p;return n<d.sectors&&!fseek(d.f,long(n*512),SEEK_SET)&&fread(b,1,512,d.f)==512;}
 static bool write(void*p,uint64_t n,const void*b){auto&d=*(Disk*)p;++d.writes;return n<d.sectors&&!fseek(d.f,long(n*512),SEEK_SET)&&fwrite(b,1,512,d.f)==512;}
 static bool flush(void*p){auto&d=*(Disk*)p;++d.flushes;return !fflush(d.f);}
 // 0.29.5: whole clusters at a time; counted so the test can see they are used
 unsigned runs=0;
 static bool read_run(void*p,uint64_t n,unsigned k,void*b){auto&d=*(Disk*)p;++d.runs;return n+k<=d.sectors&&!fseek(d.f,long(n*512),SEEK_SET)&&fread(b,512,k,d.f)==k;}
 static bool write_run(void*p,uint64_t n,unsigned k,const void*b){auto&d=*(Disk*)p;++d.runs;return n+k<=d.sectors&&!fseek(d.f,long(n*512),SEEK_SET)&&fwrite(b,512,k,d.f)==k;}
};
static std::string slurp(fat32::Fs&fs,const char*path){
 fat32::Entry e;if(!fs.resolve(path,e)){fprintf(stderr,"resolve %s: %s\n",path,fs.error);assert(false);}
 std::string s;assert(fs.file(e,[&](const uint8_t*p,unsigned n){s.append((const char*)p,n);return true;}));return s;
}
static bool exists(fat32::Fs&fs,const char*path){fat32::Entry e;return fs.resolve(path,e);}
static std::vector<std::string> names(fat32::Fs&fs,const char*path){
 fat32::Entry d;assert(fs.resolve(path,d));std::vector<std::string> v;
 assert(fs.list(d.cluster?d.cluster:fs.root,[&](const fat32::Entry&e){v.push_back(e.name);return true;}));return v;
}
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAILED %s:%d %s (error: %s)\n",__FILE__,__LINE__,#x,fs.error);return 1;}}while(0)
uint32_t fixed_stamp(){return uint32_t((2026-1980)<<9|11<<5|22)<<16|uint32_t(11<<11|47<<5|0);}
int main(int argc,char**argv){
 assert(argc==3||argc==4);
 const bool runs=argc==4;   // 0.29.5: "runs": the same tests with cluster-at-a-time reads and writes
 Disk d{fopen(argv[1],"r+b"),0};assert(d.f);fseek(d.f,0,SEEK_END);d.sectors=uint64_t(ftell(d.f))/512;
 fat32::Fs fs;fs.stamp=fixed_stamp;
 // Without a write function the disk stays read-only, as before.
 CHECK(fs.mount({&d,d.sectors,Disk::read}));CHECK(!strcmp(fs.error,"FAT32 B: MOUNTED READ-ONLY."));
 CHECK(!fs.write_file("B:\\NO.TXT","x",1));CHECK(strstr(fs.error,"READ-ONLY"));CHECK(d.writes==0);
 if(runs)CHECK(fs.mount({&d,d.sectors,Disk::read,Disk::write,Disk::flush,Disk::read_run,Disk::write_run}));
 else CHECK(fs.mount({&d,d.sectors,Disk::read,Disk::write,Disk::flush}));
 CHECK(!strcmp(fs.error,"FAT32 B: MOUNTED."));
 uint64_t free0;CHECK(fs.free_bytes(free0));
 // Short upper-case name, long mixed-case name, empty file, multi-cluster file.
 CHECK(fs.write_file("B:\\HELLO.TXT","Hello from MOKI 64\n",19));
 CHECK(slurp(fs,"B:\\HELLO.TXT")=="Hello from MOKI 64\n");
 const char*longname="B:\\Letter to Ruth's family, November 2026.tui";
 std::string body;for(int i=0;i<3000;++i)body+="Line "+std::to_string(i)+" of a long letter.\n";
 CHECK(fs.write_file(longname,body.data(),uint32_t(body.size())));
 CHECK(slurp(fs,longname)==body);
 CHECK(slurp(fs,"B:\\letter to ruth's family, november 2026.TUI")==body);   // names are not case-sensitive
 CHECK(fs.write_file("B:\\empty.txt","",0));CHECK(slurp(fs,"B:\\EMPTY.TXT").empty());
 // Replacing keeps one entry and frees the old clusters.
 uint64_t before;CHECK(fs.free_bytes(before));
 CHECK(fs.write_file(longname,"short now",9));CHECK(slurp(fs,longname)=="short now");
 uint64_t after;CHECK(fs.free_bytes(after));CHECK(after>before);
 int count=0;for(auto&n:names(fs,"B:\\"))if(n=="Letter to Ruth's family, November 2026.tui")++count;CHECK(count==1);
 // Folders, nesting, a folder that has to grow past one cluster.
 CHECK(fs.make_dir("B:\\Letters"));CHECK(!fs.make_dir("B:\\LETTERS"));
 CHECK(fs.make_dir("B:\\Letters\\2026"));
 for(int i=0;i<60;++i){std::string p="B:\\Letters\\2026\\Dictated letter number "+std::to_string(i)+".tui";std::string t="letter "+std::to_string(i);CHECK(fs.write_file(p.c_str(),t.data(),uint32_t(t.size())));}
 CHECK(names(fs,"B:\\Letters\\2026").size()==60);
 CHECK(slurp(fs,"B:\\Letters\\2026\\Dictated letter number 42.tui")=="letter 42");
 // Short names stay unique: eight long names with the same start.
 for(int i=0;i<8;++i){std::string p="B:\\Letters\\Smith letter "+std::to_string(i)+".txt";CHECK(fs.write_file(p.c_str(),"s",1));}
 // Rename, case-only rename, move between folders, refuse a folder into itself.
 CHECK(fs.move("B:\\HELLO.TXT","B:\\Greeting.txt"));CHECK(!exists(fs,"B:\\HELLO.TXT"));CHECK(slurp(fs,"B:\\Greeting.txt")=="Hello from MOKI 64\n");
 CHECK(fs.move("B:\\Greeting.txt","B:\\GREETING.TXT"));CHECK(slurp(fs,"B:\\GREETING.TXT")=="Hello from MOKI 64\n");
 CHECK(fs.move("B:\\GREETING.TXT","B:\\Letters\\Greeting.txt"));CHECK(slurp(fs,"B:\\Letters\\Greeting.txt").size()==19);
 CHECK(fs.move("B:\\Letters\\2026","B:\\Archive 2026"));CHECK(slurp(fs,"B:\\Archive 2026\\Dictated letter number 7.tui")=="letter 7");
 CHECK(fs.make_dir("B:\\Archive 2026\\Inner"));
 CHECK(!fs.move("B:\\Archive 2026","B:\\Archive 2026\\Inner\\Loop"));CHECK(strstr(fs.error,"INSIDE ITSELF"));
 CHECK(fs.move("B:\\Archive 2026\\Inner","B:\\Letters\\Inner"));
 CHECK(!fs.move("B:\\Letters\\Greeting.txt","B:\\empty.txt"));   // name taken
 // Bad names, deleting, non-empty folders.
 CHECK(!fs.write_file("B:\\what?.txt","x",1));CHECK(!fs.write_file("B:\\a:b","x",1));CHECK(!fs.write_file("B:\\Nowhere\\x.txt","x",1));
 CHECK(!fs.remove("B:\\Letters"));CHECK(strstr(fs.error,"NOT EMPTY"));
 CHECK(fs.remove("B:\\empty.txt"));CHECK(!exists(fs,"B:\\empty.txt"));
 CHECK(fs.remove("B:\\Letters\\Inner"));
 // A file written from a stream (as COPY C: -> B: does), bigger than one FAT sector of clusters.
 uint32_t big=200*1024;uint32_t at=0;
 CHECK(fs.write_stream("B:\\Big stream.bin",big,[&](uint8_t*b,unsigned n){for(unsigned i=0;i<n;++i)b[i]=uint8_t((at+i)*7);at+=n;return true;}));
 std::string got=slurp(fs,"B:\\Big stream.bin");CHECK(got.size()==big);for(uint32_t i=0;i<big;++i)if(uint8_t(got[i])!=uint8_t(i*7)){CHECK(false);}
 // A failing source leaves nothing behind.
 uint64_t pre;CHECK(fs.free_bytes(pre));
 CHECK(!fs.write_stream("B:\\Broken.bin",5000,[&](uint8_t*,unsigned){return false;}));CHECK(!exists(fs,"B:\\Broken.bin"));
 uint64_t post;CHECK(fs.free_bytes(post));CHECK(pre==post);
 // Remount: everything is still there, and the old reader agrees.
 fat32::Fs again;CHECK(again.mount({&d,d.sectors,Disk::read}));
 { auto&fs=again;CHECK(slurp(fs,"B:\\Archive 2026\\Dictated letter number 59.tui")=="letter 59");CHECK(slurp(fs,longname)=="short now"); }
 fat32::Entry e;CHECK(fs.resolve(longname,e));CHECK(e.modified_date==uint16_t(fixed_stamp()>>16));
 CHECK(d.flushes>0);
 if(runs)CHECK(d.runs>40);                                     // the big file went a cluster at a time
 // 0.29.5: a file that cannot fit is refused at once, nothing written, nothing lost
 {uint64_t room;CHECK(fs.free_bytes(room));const unsigned w0=d.writes,r0=d.runs;
  CHECK(!fs.write_stream("B:\\Too big.bin",uint32_t(room+1),[&](uint8_t*,unsigned){return true;}));CHECK(!strcmp(fs.error,"B: IS FULL."));
  CHECK(!exists(fs,"B:\\Too big.bin"));uint64_t room2;CHECK(fs.free_bytes(room2));CHECK(room2==room&&d.runs==r0&&d.writes-w0<=4);
  // a wrong (too small) free-space hint on the disk does not stop a file that fits
  fs.free_count=0;CHECK(fs.write_file("B:\\Fits.txt","still fits",10));CHECK(slurp(fs,"B:\\Fits.txt")=="still fits");CHECK(fs.remove("B:\\Fits.txt"));}
 printf("PASS fat32 write: %u sector writes, %llu bytes free before, %llu after\n",d.writes,(unsigned long long)free0,(unsigned long long)post);
 fclose(d.f);
 return 0;
}
