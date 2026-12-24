// Randomized FAT32 writing (0.27.0): thousands of writes, replaces, renames, moves, folders and
// deletes, checked against a model after every step; then tests/fat32_check.py checks the disk.
// Usage: fat32-stress IMAGE [SEED]
#include "fat32.hpp"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>
struct Disk{FILE*f;uint64_t sectors;
 static bool read(void*p,uint64_t n,void*b){auto&d=*(Disk*)p;return n<d.sectors&&!fseek(d.f,long(n*512),SEEK_SET)&&fread(b,1,512,d.f)==512;}
 static bool write(void*p,uint64_t n,const void*b){auto&d=*(Disk*)p;return n<d.sectors&&!fseek(d.f,long(n*512),SEEK_SET)&&fwrite(b,1,512,d.f)==512;}
 static bool flush(void*p){return !fflush(((Disk*)p)->f);}};
static std::string up(std::string s){for(auto&c:s)if(c>='a'&&c<='z')c=char(c-32);return s;}
int main(int argc,char**argv){
 Disk d{fopen(argv[1],"r+b"),0};assert(d.f);fseek(d.f,0,SEEK_END);d.sectors=uint64_t(ftell(d.f))/512;
 fat32::Fs fs;assert(fs.mount({&d,d.sectors,Disk::read,Disk::write,Disk::flush}));
 std::mt19937 rng(argc>2?unsigned(atoi(argv[2])):12345);
 auto rnd=[&](unsigned n){return unsigned(rng()%n);};
 std::vector<std::string> dirs={"B:"};std::map<std::string,std::string> files;   // key: upper-case path
 std::map<std::string,std::string> real;   // upper -> path as written
 const char* stems[]={"Letter","Budget 2026","notes","A","Report for the board of directors","x","Photo list","README"};
 const char* exts[]={".txt",".TUI",".bks","",".csv"};
 unsigned ops=0;
 for(unsigned step=0;step<3000;++step){
  const unsigned op=rnd(100);
  if(op<45||files.empty()){   // write a file (new or replace)
   std::string dir=dirs[rnd(unsigned(dirs.size()))];std::string name=std::string(stems[rnd(8)])+std::to_string(rnd(40))+exts[rnd(5)];
   std::string path=dir+"\\"+name;std::string body;unsigned n=rnd(5)==0?rnd(20000):rnd(900);for(unsigned i=0;i<n;++i)body+=char('a'+rnd(26));
   bool clash=false;for(auto&dd:dirs)if(up(dd)==up(path))clash=true;
   bool ok=fs.write_file(path.c_str(),body.data(),uint32_t(body.size()));
   if(clash){assert(!ok);continue;}
   if(!ok){fprintf(stderr,"write %s: %s\n",path.c_str(),fs.error);return 1;}
   files[up(path)]=body;real[up(path)]=path;++ops;
  }else if(op<60){             // delete a file
   auto it=files.begin();std::advance(it,rnd(unsigned(files.size())));
   if(!fs.remove(real[it->first].c_str())){fprintf(stderr,"remove: %s\n",fs.error);return 1;}
   real.erase(it->first);files.erase(it);++ops;
  }else if(op<75){             // rename or move a file
   auto it=files.begin();std::advance(it,rnd(unsigned(files.size())));
   std::string dir=dirs[rnd(unsigned(dirs.size()))];std::string to=dir+"\\"+std::string(stems[rnd(8)])+" moved "+std::to_string(rnd(50))+exts[rnd(5)];
   bool taken=files.count(up(to))&&up(to)!=it->first;for(auto&dd:dirs)if(up(dd)==up(to))taken=true;
   bool ok=fs.move(real[it->first].c_str(),to.c_str());
   if(taken){assert(!ok);continue;}
   if(!ok){fprintf(stderr,"move %s -> %s: %s\n",real[it->first].c_str(),to.c_str(),fs.error);return 1;}
   std::string body=it->second;real.erase(it->first);files.erase(it);files[up(to)]=body;real[up(to)]=to;++ops;
  }else if(op<82&&dirs.size()<12){   // a folder
   std::string p=dirs[rnd(unsigned(dirs.size()))]+"\\Folder "+std::to_string(rnd(30));
   bool exists=files.count(up(p));for(auto&dd:dirs)if(up(dd)==up(p))exists=true;
   bool ok=fs.make_dir(p.c_str());
   if(exists){assert(!ok);continue;}
   if(!ok){fprintf(stderr,"md %s: %s\n",p.c_str(),fs.error);return 1;}
   dirs.push_back(p);++ops;
  }else if(op<86&&dirs.size()>1){    // remove an empty folder (and only an empty one)
   unsigned k=1+rnd(unsigned(dirs.size()-1));std::string p=dirs[k];bool empty=true;
   for(auto&f:files)if(f.first.rfind(up(p)+"\\",0)==0)empty=false;
   for(auto&dd:dirs)if(up(dd).rfind(up(p)+"\\",0)==0)empty=false;
   bool ok=fs.remove(p.c_str());
   if(!empty){assert(!ok);continue;}
   if(!ok){fprintf(stderr,"rd %s: %s\n",p.c_str(),fs.error);return 1;}
   dirs.erase(dirs.begin()+k);++ops;
  }else{                       // read some files back
   for(unsigned k=0;k<3&&!files.empty();++k){auto it=files.begin();std::advance(it,rnd(unsigned(files.size())));
    fat32::Entry e;if(!fs.resolve(real[it->first].c_str(),e)){fprintf(stderr,"lost %s\n",real[it->first].c_str());return 1;}
    std::string got;assert(fs.file(e,[&](const uint8_t*p,unsigned n){got.append((const char*)p,n);return true;}));
    if(got!=it->second){fprintf(stderr,"wrong contents %s\n",real[it->first].c_str());return 1;}}
  }
 }
 // everything, at the end, from a fresh read-only mount
 fat32::Fs ro;assert(ro.mount({&d,d.sectors,Disk::read}));
 for(auto&f:files){fat32::Entry e;if(!ro.resolve(real[f.first].c_str(),e)){fprintf(stderr,"lost %s\n",real[f.first].c_str());return 1;}
  std::string got;assert(ro.file(e,[&](const uint8_t*p,unsigned n){got.append((const char*)p,n);return true;}));if(got!=f.second){fprintf(stderr,"wrong %s\n",real[f.first].c_str());return 1;}}
 printf("PASS fat32 stress: %u operations, %zu files, %zu folders\n",ops,files.size(),dirs.size()-1);
 fclose(d.f);return 0;
}
