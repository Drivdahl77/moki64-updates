#include "fat32.hpp"
#include <cstdio>
#include <cassert>
#include <cstring>
#include <vector>
#include <string>
struct Disk{FILE*f;uint64_t sectors;unsigned reads=0;static bool read(void*p,uint64_t n,void*b){auto&d=*(Disk*)p;++d.reads;assert(n<d.sectors);return !fseek(d.f,n*512,SEEK_SET)&&fread(b,1,512,d.f)==512;}fat32::Device device(){return {this,sectors,read};}};
int main(int argc,char**argv){assert(argc==3);Disk d{fopen(argv[1],"rb"),0};assert(d.f);fseek(d.f,0,SEEK_END);d.sectors=ftell(d.f)/512;fat32::Fs fs;bool mounted=fs.mount(d.device());if(!strcmp(argv[2],"reject")){assert(!mounted);puts(fs.error);return 0;}assert(mounted);if(!strcmp(argv[2],"mount"))return 0;
if(!strcmp(argv[2],"baddir")){assert(!fs.list(fs.root,[](const fat32::Entry&){return true;}));puts(fs.error);return 0;}
if(!strcmp(argv[2],"invalidlfn")){fat32::Entry f;assert(!fs.resolve("/DOCS/Long file name.txt",f));bool found=false;assert(fs.list(fs.root,[&](const fat32::Entry&e){if(fat32::Fs::same(e.name,"DOCS")){assert(fs.resolve("/DOCS",f));found=true;return false;}return true;}));assert(found);puts("PASS invalid LFN checksum safely rejected");return 0;}fat32::Entry e;assert(fs.resolve("/DOCS/Long file name.txt",e));std::string text;assert(fs.file(e,[&](const uint8_t*p,unsigned n){text.append((const char*)p,n);return true;}));assert(text=="MOKIE exchange test\n");assert(fs.resolve("/EMPTY.TXT",e));assert(fs.file(e,[](const uint8_t*,unsigned){assert(false);return true;}));assert(fs.resolve("/BINARY.BIN",e));std::vector<uint8_t> bytes;bool ok=fs.file(e,[&](const uint8_t*p,unsigned n){bytes.insert(bytes.end(),p,p+n);return true;});if(!strcmp(argv[2],"badchain")){assert(!ok);puts(fs.error);return 0;}assert(ok);assert(bytes.size()==17013);for(unsigned i=0;i<bytes.size();++i)assert(bytes[i]==uint8_t(i*71));puts("PASS FAT32 nested long names, empty and binary files");}
