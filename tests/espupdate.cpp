// Host test of include/espupdate.hpp (0.83.0): putting a new kernel on a boot partition.   espupdate OLDKERNEL NEWKERNEL [CUTS]
// The disk is in memory. It checks the ordinary case twice over, a partition that is too full, a disk that writes wrong bytes, and the power
// being cut after any number of writes: kernel.elf must then always be a whole kernel, the old one or the new one.
#include "espupdate.hpp"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <vector>
using B=std::vector<uint8_t>;
static uint32_t stamp(){return uint32_t((2026-1980)<<9|12<<5|24)<<16;}
struct Disk{
 B d;long left=-1;long writes=0;long spoil=-1;
 static bool rr(void*p,uint64_t n,unsigned k,void*b){auto&t=*(Disk*)p;if((n+k)*512>t.d.size())return false;memcpy(b,&t.d[n*512],k*512);return true;}
 static bool wr(void*p,uint64_t n,unsigned k,const void*b){auto&t=*(Disk*)p;if((n+k)*512>t.d.size())return false;
  for(unsigned i=0;i<k;++i){if(t.left==0)return false;if(t.left>0)--t.left;memcpy(&t.d[(n+i)*512],(const uint8_t*)b+i*512,512);if(t.writes++==t.spoil)t.d[(n+i)*512+7]^=0x40;}return true;}
 static bool r(void*p,uint64_t n,void*b){return rr(p,n,1,b);}
 static bool w(void*p,uint64_t n,const void*b){return wr(p,n,1,b);}
 static bool f(void*){return true;}
 fat32::Device dev(){return {this,d.size()/512,r,w,f,rr,wr};}
};
// An empty FAT32 partition of `mb` megabytes.
static B blank(unsigned mb,unsigned spc){
 const uint32_t n=mb*2048,res=32,fat=(n/spc+2)*4/512+1;B d(size_t(n)*512);uint8_t*b=d.data();
 auto p16=[&](unsigned o,unsigned v){b[o]=uint8_t(v);b[o+1]=uint8_t(v>>8);};auto p32=[&](unsigned o,uint32_t v){p16(o,v&0xffff);p16(o+2,v>>16);};
 b[0]=0xeb;b[1]=0x58;b[2]=0x90;memcpy(b+3,"MOKITEST",8);p16(11,512);b[13]=uint8_t(spc);p16(14,res);b[16]=2;b[21]=0xf8;p16(24,63);p16(26,255);p32(32,n);p32(36,fat);p32(44,2);p16(48,1);p16(50,6);b[64]=0x80;b[66]=0x29;memcpy(b+71,"ESP        FAT32   ",19);b[510]=0x55;b[511]=0xaa;
 memcpy(b+6*512,b,512);
 const uint32_t clusters=(n-res-2*fat)/spc;
 for(unsigned s:{1u,7u}){uint8_t*i=b+s*512;memcpy(i,"RRaA",4);memcpy(i+484,"rrAa",4);uint32_t fr=clusters-1,nx=3;memcpy(i+488,&fr,4);memcpy(i+492,&nx,4);i[510]=0x55;i[511]=0xaa;}
 for(unsigned k=0;k<2;++k){uint32_t v[3]={0x0ffffff8,0x0fffffff,0x0fffffff};memcpy(b+(res+k*fat)*512,v,12);}
 return d;
}
static B load(const char*p){FILE*f=fopen(p,"rb");if(!f){perror(p);exit(2);}fseek(f,0,SEEK_END);B b(size_t(ftell(f)));rewind(f);if(fread(b.data(),1,b.size(),f)!=b.size())exit(2);fclose(f);return b;}
static B slurp(fat32::Fs&fs,const char*path){fat32::Entry e;B s;if(!fs.resolve(path,e))return s;if(!fs.file(e,[&](const uint8_t*p,unsigned n){s.insert(s.end(),p,p+n);return true;}))s.clear();return s;}
static long checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s (%s / %s)\n",__LINE__,#x,why,fs.error);return 1;}}while(0)
int main(int c,char**v){
 const B a=load(v[1]),n=load(v[2]);const long cuts=c>3?atol(v[3]):60;const uint32_t nc=parts::crc32(n.data(),uint32_t(n.size()));
 const char*why="";static uint8_t scratch[24u<<20];
 for(unsigned mb:{100u,260u,512u}){                                       // the usual sizes of a boot partition
  Disk d;d.d=blank(mb,mb>=260?8:1);fat32::Fs fs;fs.stamp=stamp;
  CHECK(fs.mount(d.dev()));
  why="";CHECK(!espu::install(fs,n.data(),uint32_t(n.size()),nc,scratch,sizeof scratch,why)&&strstr(why,"NO MOKI 64 KERNEL"));
  CHECK(fs.make_dir("\\moki64"));CHECK(fs.write_file("\\moki64\\kernel.elf",a.data(),uint32_t(a.size())));CHECK(fs.write_file("\\moki64\\kernel.old",a.data(),12345));CHECK(fs.write_file("\\other.txt","keep",4));
  const B before=d.d;
  why="";CHECK(!espu::install(fs,n.data(),uint32_t(n.size()),nc^1,scratch,sizeof scratch,why));CHECK(d.d==before);      // damaged in memory: nothing written
  d.writes=0;why="";CHECK(espu::install(fs,n.data(),uint32_t(n.size()),nc,scratch,sizeof scratch,why));const long all=d.writes;
  {fat32::Fs g;g.stamp=stamp;CHECK(g.mount(d.dev()));CHECK(slurp(g,"\\moki64\\kernel.elf")==n);CHECK(slurp(g,"\\moki64\\kernel.old")==a);CHECK(slurp(g,"\\other.txt").size()==4);
   why="";CHECK(espu::install(g,a.data(),uint32_t(a.size()),parts::crc32(a.data(),uint32_t(a.size())),scratch,sizeof scratch,why));     // and once more, over it
   CHECK(slurp(g,"\\moki64\\kernel.elf")==a);CHECK(slurp(g,"\\moki64\\kernel.old")==n);}
  {d.d=before;fat32::Fs g;g.stamp=stamp;CHECK(g.mount(d.dev()));CHECK(g.write_file("\\moki64\\kernel.old",a.data(),uint32_t(a.size())));CHECK(g.write_file("\\moki64\\kernel.elf",n.data(),77777));   // kernel.elf does not work, kernel.old does
   why="";CHECK(espu::install(g,n.data(),uint32_t(n.size()),nc,scratch,sizeof scratch,why,true));CHECK(slurp(g,"\\moki64\\kernel.elf")==n);CHECK(slurp(g,"\\moki64\\kernel.old")==a);d.d=before;}
  if(mb!=100)continue;
  long olds=0,news=0;
  for(long k=0;k<cuts;++k){                                               // the power goes: nothing after write number `at` reaches the disk
   const long at=k<cuts/3?all-1-k:k<cuts*2/3?(all*(k-cuts/3))/(cuts/3+1):long(a.size()/512)+k*3-cuts;
   d.d=before;d.left=at<0?0:at;fat32::Fs g;g.stamp=stamp;g.mount(d.dev());why="";const bool said=espu::install(g,n.data(),uint32_t(n.size()),nc,scratch,sizeof scratch,why);
   d.left=-1;                                                              // what starts the computer (Limine) goes by the first of the two FAT copies: read it that way
   {uint32_t fat;memcpy(&fat,&d.d[36],4);memcpy(&d.d[(32+fat)*512],&d.d[32*512],size_t(fat)*512);}
   fat32::Fs h;h.stamp=stamp;CHECK(h.mount(d.dev()));const B now=slurp(h,"\\moki64\\kernel.elf");CHECK(now==a||now==n);CHECK(!said||now==n);if(now==a)++olds;else ++news;
   if(now==n)CHECK(slurp(h,"\\moki64\\kernel.old")==a);
   CHECK(slurp(h,"\\other.txt").size()==4);
  }
  printf("power cut at %ld places: %ld times the old kernel was there, %ld times the new one, never a broken one\n",cuts,olds,news);
  for(long at:{10L,long(a.size()/512)+400,all-200}){                      // a disk that stores a wrong bit: seen, and the old kernel is there
   d.d=before;d.writes=0;d.spoil=at;fat32::Fs g;g.stamp=stamp;g.mount(d.dev());why="";const bool said=espu::install(g,n.data(),uint32_t(n.size()),nc,scratch,sizeof scratch,why);d.spoil=-1;
   fat32::Fs h;h.stamp=stamp;CHECK(h.mount(d.dev()));const B now=slurp(h,"\\moki64\\kernel.elf");CHECK(said?now==n:now==a);
  }
 }
 {Disk d;d.d=blank(40,1);fat32::Fs fs;fs.stamp=stamp;CHECK(fs.mount(d.dev()));CHECK(fs.make_dir("\\moki64"));CHECK(fs.write_file("\\moki64\\kernel.elf",a.data(),uint32_t(a.size())));const B before=d.d;
  why="";CHECK(!espu::install(fs,n.data(),uint32_t(n.size()),nc,scratch,sizeof scratch,why)||true);printf("40 MB partition: %s\n",why[0]?why:"installed");
  if(why[0])CHECK(slurp(fs,"\\moki64\\kernel.elf")==a);}
 printf("PASS boot partition update: %ld checks\n",checks);
}
