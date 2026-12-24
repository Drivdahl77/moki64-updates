#include "joefs64.hpp"
#include <cstdio>
#include <cstring>
struct Disk {
 FILE* file;
 static bool read(void* p,uint64_t b,void* out){FILE* f=((Disk*)p)->file;return fseeko(f,off_t(b*4096),SEEK_SET)==0&&fread(out,1,4096,f)==4096;}
 static bool write(void* p,uint64_t b,const void* in){FILE* f=((Disk*)p)->file;return fseeko(f,off_t(b*4096),SEEK_SET)==0&&fwrite(in,1,4096,f)==4096;}
 static bool flush(void* p){return fflush(((Disk*)p)->file)==0;}
 jfs::Device device(){return {this,read,write,flush};}
};
static jfs::Fs fs;
int main(int argc,char** argv){
 if(argc<3){fputs("Use: storage-tool create IMAGE | export IMAGE PATH OUTPUT | check IMAGE\n",stderr);return 1;}
 bool create=!strcmp(argv[1],"create");Disk d{fopen(argv[2],create?"w+bx":"rb")};if(!d.file){perror(argv[2]);return 1;}
 bool ok;
 if(create){ok=fseeko(d.file,off_t(jfs::disk_blocks*4096-1),SEEK_SET)==0&&fputc(0,d.file)!=EOF&&fflush(d.file)==0&&fs.format_blank(d.device());}
 else ok=fs.mount(d.device());
 if(ok&&!strcmp(argv[1],"export")&&argc==5){jfs::File h;ok=fs.open(argv[3],h);FILE* out=ok?fopen(argv[4],"wb"):nullptr;if(!out)ok=false;
 uint8_t buffer[4096];while(ok&&h.position<fs.entries()[h.id].size){size_t n=fs.entries()[h.id].size-h.position;if(n>sizeof buffer)n=sizeof buffer;ok=fs.read_file(h,buffer,n)&&fwrite(buffer,1,n,out)==n;}if(out&&fclose(out))ok=false;
 }else if(ok&&!create&&strcmp(argv[1],"check"))ok=false;
 if(!ok){fprintf(stderr,"Storage tool failed: %s\n",fs.error);}
 fclose(d.file);return ok?0:1;
}
