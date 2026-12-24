// Host test (0.84.2): fat32_format IMAGE KEEP     formats a (sparse) image that was full of something else, then MOKI's own code uses it.
#include "fat32_format.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
struct Disk{FILE*f;uint64_t n;long left=-1;
 static bool rr(void*p,uint64_t a,unsigned k,void*b){auto&d=*(Disk*)p;return a+k<=d.n&&!fseek(d.f,long(a*512),SEEK_SET)&&fread(b,512,k,d.f)==k;}
 static bool wr(void*p,uint64_t a,unsigned k,const void*b){auto&d=*(Disk*)p;if(d.left==0)return false;if(d.left>0)--d.left;return a+k<=d.n&&!fseek(d.f,long(a*512),SEEK_SET)&&fwrite(b,512,k,d.f)==k;}
 static bool r(void*p,uint64_t a,void*b){return rr(p,a,1,b);}static bool w(void*p,uint64_t a,const void*b){return wr(p,a,1,b);}static bool fl(void*p){return !fflush(((Disk*)p)->f);}};
#define CHECK(x) do{if(!(x)){printf("FAILED line %d: %s (%s, %s)\n",__LINE__,#x,f.error,fs.error);return 1;}}while(0)
int main(int c,char**v){
 (void)c;Disk d{fopen(v[1],"r+b"),0};fseek(d.f,0,SEEK_END);d.n=uint64_t(ftell(d.f))/512;static fat32::Fs fs;static fat32::Formatter f;
 {std::vector<uint8_t> junk(512,0xa5);for(uint64_t a:{0ull,1ull,2ull,40ull,2048ull,2050ull,3000ull,(unsigned long long)d.n-1,(unsigned long long)d.n-33})d.w(&d,a,junk.data());}
 fat32::Device dev{&d,d.n,Disk::r,Disk::w,Disk::fl,Disk::rr,Disk::wr};
 // pulled out half way: never something that looks like a drive
 for(long cut:{0L,1L,5L,20L}){d.left=cut;CHECK(f.begin(dev,"x",1,0));while(f.step());CHECK(!f.done&&f.error[0]);d.left=-1;CHECK(cut==0||!fs.mount(dev));}
 CHECK(f.begin(dev,"joe's Music!!",0x1234abcd,0x5d980000));CHECK(!strcmp(f.label,"JOES MUSIC "));
 unsigned steps=0,last=0;while(f.step()){++steps;CHECK(f.percent()>=last&&f.percent()<100);last=f.percent();}
 CHECK(f.done&&!f.error[0]&&f.percent()==100);
 CHECK(fs.mount(dev));uint64_t room;CHECK(fs.free_bytes(room)&&fs.free_count==f.clusters-1);
 unsigned items=0;CHECK(fs.list(fs.root,[&](const fat32::Entry&){++items;return true;})&&!items);
 std::vector<uint8_t> s(3000000);for(auto&x:s)x=uint8_t(rand());CHECK(fs.write_file("\\Song number one.wav",s.data(),uint32_t(s.size())));CHECK(fs.make_dir("\\Photos"));CHECK(fs.write_file("\\Photos\\a.jpg",s.data(),70000));
 fat32::Entry e;CHECK(fs.resolve("\\Song number one.wav",e)&&e.size==s.size());size_t at=0;bool ok=true;CHECK(fs.file(e,[&](const uint8_t*p,unsigned n){if(memcmp(p,&s[at],n))ok=false;at+=n;return true;})&&ok&&at==s.size());
 printf("PASS format: %llu MB, pieces of %u bytes, %u of them, %u steps\n",(unsigned long long)d.n/2048,f.spc*512,f.clusters,steps);fclose(d.f);
}
