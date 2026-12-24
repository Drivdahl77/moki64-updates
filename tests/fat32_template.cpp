#include "fat32.hpp"
#include <cstdio>
#include <cassert>
#include <string>
#include <cstdint>
struct Disk {FILE*f;uint64_t sectors;static bool read(void*p,uint64_t n,void*b){auto&d=*(Disk*)p;return n<d.sectors&&!fseeko(d.f,off_t(n*512),SEEK_SET)&&fread(b,1,512,d.f)==512;}};
int main(){Disk d{fopen("release/exchange-template.img","rb"),262144};assert(d.f);fat32::Fs fs;assert(fs.mount({&d,d.sectors,Disk::read}));
 for(const char*name:{"TEST.TXT","Long filename test.txt"}){fat32::Entry e;assert(fs.resolve(name,e));std::string s;assert(fs.file(e,[&](const uint8_t*p,unsigned n){s.append((const char*)p,n);return true;}));assert(!s.empty());if(*name=='L'){assert(s.find("C:\\DOCS")!=std::string::npos);assert(s.find("A:\\DOCS")==std::string::npos);}}
 fclose(d.f);puts("PASS packaged FAT32 short/long filename reads and corrected C: import instruction");}
