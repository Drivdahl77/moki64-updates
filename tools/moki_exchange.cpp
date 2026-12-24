// moki-exchange (0.29.2): reads and writes drive B: (exchange.img) on the computer, with the same
// FAT32 code MOKI 64 itself uses (include/fat32.hpp), so what it writes is what MOKI 64 expects.
// Used by scripts/usb_bridge.py before MOKI 64 starts and after it stops - never while it runs.
//
//   moki-exchange list IMAGE                 every file and folder: D|F <tab> size <tab> cluster <tab> date <tab> time <tab> path
//   moki-exchange free IMAGE                 free bytes
//   moki-exchange mkdir IMAGE B:\PATH        a folder, and the folders above it
//   moki-exchange put IMAGE LOCAL B:\PATH    a file from the computer onto B: (folders made as needed)
//   moki-exchange get IMAGE B:\PATH LOCAL    a file from B: onto the computer
//   moki-exchange copyall FROM TO            every folder and file of one B: disk onto another
//   moki-exchange mv IMAGE B:\OLD B:\NEW     rename (or move) a file on B: (0.29.3)
//   moki-exchange rm IMAGE B:\PATH            delete a file, or an empty folder (0.29.3)
//
// Exit status 0 on success; otherwise the reason is printed on stderr.
#include "fat32.hpp"
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

struct Disk{
 FILE* f=nullptr;uint64_t sectors=0;
 static bool read(void* p,uint64_t n,void* b){auto& d=*(Disk*)p;return n<d.sectors&&!fseeko(d.f,off_t(n*512),SEEK_SET)&&fread(b,1,512,d.f)==512;}
 static bool write(void* p,uint64_t n,const void* b){auto& d=*(Disk*)p;return n<d.sectors&&!fseeko(d.f,off_t(n*512),SEEK_SET)&&fwrite(b,1,512,d.f)==512;}
 static bool flush(void* p){auto& d=*(Disk*)p;return !fflush(d.f);}
 static bool read_run(void* p,uint64_t n,unsigned k,void* b){auto& d=*(Disk*)p;return n+k<=d.sectors&&!fseeko(d.f,off_t(n*512),SEEK_SET)&&fread(b,512,k,d.f)==k;}
 static bool write_run(void* p,uint64_t n,unsigned k,const void* b){auto& d=*(Disk*)p;return n+k<=d.sectors&&!fseeko(d.f,off_t(n*512),SEEK_SET)&&fwrite(b,512,k,d.f)==k;}
};
static uint32_t now_stamp(){
 time_t t=time(nullptr);tm l{};localtime_r(&t,&l);
 return uint32_t(((l.tm_year+1900-1980)<<9)|((l.tm_mon+1)<<5)|l.tm_mday)<<16|uint32_t((l.tm_hour<<11)|(l.tm_min<<5)|(l.tm_sec/2));
}
static int fail(const char* what,const char* why){fprintf(stderr,"moki-exchange: %s: %s\n",what,why);return 1;}
static bool open_disk(const char* path,Disk& d,fat32::Fs& fs,bool write){
 d.f=fopen(path,write?"r+b":"rb");if(!d.f){fs.error="CANNOT OPEN THE IMAGE FILE.";return false;}
 fseeko(d.f,0,SEEK_END);d.sectors=uint64_t(ftello(d.f))/512;
 fs.stamp=now_stamp;
 return write?fs.mount({&d,d.sectors,Disk::read,Disk::write,Disk::flush,Disk::read_run,Disk::write_run}):fs.mount({&d,d.sectors,Disk::read,nullptr,nullptr,Disk::read_run,nullptr});
}
// Every entry below a folder, depth first; path given with backslashes, no drive.
template<class F> static bool walk(fat32::Fs& fs,uint32_t dir,const std::string& prefix,F fn,int depth=0){
 if(depth>32)return true;
 std::vector<fat32::Entry> here;
 if(!fs.list(dir,[&](const fat32::Entry& e){here.push_back(e);return true;}))return false;
 for(const auto& e:here){
  if(e.attributes&8)continue;                                   // a volume label
  const std::string p=prefix+"\\"+e.name;
  if(!fn(e,p))return false;
  if(e.directory&&!walk(fs,e.cluster?e.cluster:fs.root,p,fn,depth+1))return false;
 }
 return true;
}
static bool make_dirs(fat32::Fs& fs,const std::string& bpath,bool include_last){
 // bpath like B:\A\B\C.WAV; makes A and B (and C when include_last)
 size_t from=bpath.find('\\');if(from==std::string::npos)return true;
 for(size_t i=from+1;i<=bpath.size();++i){
  if(i<bpath.size()&&bpath[i]!='\\')continue;
  if(i==bpath.size()&&!include_last)break;
  const std::string part=bpath.substr(0,i);
  fat32::Entry e;
  if(fs.resolve(part.c_str(),e)){if(!e.directory){fs.error="A FILE IS IN THE WAY OF A FOLDER.";return false;}continue;}
  if(!fs.make_dir(part.c_str()))return false;
 }
 return true;
}
static bool slurp(const char* path,std::vector<char>& out){
 FILE* f=fopen(path,"rb");if(!f)return false;fseeko(f,0,SEEK_END);const off_t n=ftello(f);fseeko(f,0,SEEK_SET);
 if(n<0||n>0x7fffffffL){fclose(f);return false;}
 out.resize(size_t(n));const bool ok=!n||fread(out.data(),1,size_t(n),f)==size_t(n);fclose(f);return ok;
}

int main(int argc,char** argv){
 if(argc<3){fprintf(stderr,"usage: moki-exchange list|free|mkdir|put|get|copyall IMAGE ...\n");return 2;}
 const std::string cmd=argv[1];
 static Disk d,d2;static fat32::Fs fs,fs2;
 const bool writes=cmd=="mkdir"||cmd=="put"||cmd=="mv"||cmd=="rm";
 if(cmd=="copyall"){
  if(argc!=4)return fail("copyall","FROM and TO are needed");
  if(!open_disk(argv[2],d,fs,false))return fail(argv[2],fs.error);
  if(!open_disk(argv[3],d2,fs2,true))return fail(argv[3],fs2.error);
  unsigned files=0,dirs=0;std::string bad;
  const bool ok=walk(fs,fs.root,"B:",[&](const fat32::Entry& e,const std::string& p){
   if(e.directory){if(!make_dirs(fs2,p,true)){bad=p;return false;}++dirs;return true;}
   std::string data;data.reserve(e.size);
   if(!fs.file(e,[&](const uint8_t* b,unsigned n){data.append((const char*)b,n);return true;})){bad=p;return false;}
   if(!fs2.write_file(p.c_str(),data.data(),uint32_t(data.size()))){bad=p;return false;}
   ++files;return true;});
  if(!ok)return fail(bad.c_str(),fs2.error&&strcmp(fs2.error,"FAT32 B: MOUNTED.")?fs2.error:fs.error);
  printf("%u folders, %u files\n",dirs,files);return 0;
 }
 if(!open_disk(argv[2],d,fs,writes))return fail(argv[2],fs.error);
 if(cmd=="list"){
  const bool ok=walk(fs,fs.root,"B:",[&](const fat32::Entry& e,const std::string& p){
   printf("%c\t%u\t%u\t%u\t%u\t%s\n",e.directory?'D':'F',e.size,e.cluster,unsigned(e.modified_date),unsigned(e.modified_time),p.c_str());return true;});
  return ok?0:fail("list",fs.error);
 }
 if(cmd=="free"){uint64_t n;if(!fs.free_bytes(n))return fail("free",fs.error);printf("%llu\n",(unsigned long long)n);return 0;}
 if(cmd=="mkdir"){if(argc!=4)return fail("mkdir","a B: path is needed");return make_dirs(fs,argv[3],true)?0:fail(argv[3],fs.error);}
 if(cmd=="put"){
  if(argc!=5)return fail("put","LOCAL and B: path are needed");
  std::vector<char> data;if(!slurp(argv[3],data))return fail(argv[3],"cannot read it (or it is over 2 GB)");
  if(!make_dirs(fs,argv[4],false))return fail(argv[4],fs.error);
  if(!fs.write_file(argv[4],data.data(),uint32_t(data.size())))return fail(argv[4],fs.error);
  return 0;
 }
 if(cmd=="mv"){
  if(argc!=5)return fail("mv","two B: paths are needed");
  if(!make_dirs(fs,argv[4],false))return fail(argv[4],fs.error);
  return fs.move(argv[3],argv[4])?0:fail(argv[3],fs.error);
 }
 if(cmd=="rm"){if(argc!=4)return fail("rm","a B: path is needed");return fs.remove(argv[3])?0:fail(argv[3],fs.error);}
 if(cmd=="get"){
  if(argc!=5)return fail("get","B: path and LOCAL are needed");
  fat32::Entry e;if(!fs.resolve(argv[3],e))return fail(argv[3],fs.error);
  FILE* out=fopen(argv[4],"wb");if(!out)return fail(argv[4],"cannot write it");
  const bool ok=fs.file(e,[&](const uint8_t* b,unsigned n){return fwrite(b,1,n,out)==n;});
  if(fclose(out)!=0||!ok){remove(argv[4]);return fail(argv[3],ok?"cannot finish writing":fs.error);}
  return 0;
 }
 return fail(cmd.c_str(),"unknown command");
}
