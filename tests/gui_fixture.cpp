#include "joefs64.hpp"
#include <cstdio>
#include <cassert>
struct Disk {FILE*f;static bool read(void*p,uint64_t b,void*out){auto f=((Disk*)p)->f;return !fseeko(f,b*4096,SEEK_SET)&&fread(out,1,4096,f)==4096;}static bool write(void*p,uint64_t b,const void*in){auto f=((Disk*)p)->f;return !fseeko(f,b*4096,SEEK_SET)&&fwrite(in,1,4096,f)==4096;}static bool flush(void*p){return !fflush(((Disk*)p)->f);}};
static jfs::Fs fs;
int main(int argc,char**argv){assert(argc==2);Disk d{fopen(argv[1],"r+b")};assert(d.f&&fs.mount({&d,Disk::read,Disk::write,Disk::flush}));
assert(fs.create("C:\\z-folder",true));assert(fs.create("C:\\a-folder",true));assert(fs.create("C:\\a-folder\\empty",true));
assert(fs.create("C:\\a very long filename with spaces that must remain fully preserved in the file details dialog and on disk.txt"));
for(int i=0;i<40;++i){char name[64];snprintf(name,sizeof name,"C:\\scroll-test-%02d.txt",i);assert(fs.create(name));}
fclose(d.f);}
