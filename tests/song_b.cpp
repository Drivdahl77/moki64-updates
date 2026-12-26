// Host test (0.84.2): reading a song from drive B: at any place in it (src_read_b in kernel/hda.inc), also when it lies scattered over the drive.
#include "bdrive.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <vector>
#include <string>
static BDrive exchange;static bool runs=true;static long reads=0;
struct Src{uint64_t size=0;exfat::Pos pos{};uint64_t valid=0;};
#include "../build/song_b_part.inc"
struct Disk{FILE*f;uint64_t n;
 static bool rr(void*p,uint64_t a,unsigned k,void*b){auto&d=*(Disk*)p;++reads;return a+k<=d.n&&!fseek(d.f,long(a*512),SEEK_SET)&&fread(b,512,k,d.f)==k;}
 static bool wr(void*p,uint64_t a,unsigned k,const void*b){auto&d=*(Disk*)p;return a+k<=d.n&&!fseek(d.f,long(a*512),SEEK_SET)&&fwrite(b,512,k,d.f)==k;}
 static bool r(void*p,uint64_t a,void*b){return rr(p,a,1,b);}static bool w(void*p,uint64_t a,const void*b){return wr(p,a,1,b);}static bool fl(void*){return true;}};
int main(int c,char**v){
 Disk d{fopen(v[1],"r+b"),0};fseek(d.f,0,SEEK_END);d.n=uint64_t(ftell(d.f))/512;long checks=0;srand(3);
 Disk x{c>2?fopen(v[2],"r+b"):nullptr,0};if(x.f){fseek(x.f,0,SEEK_END);x.n=uint64_t(ftell(x.f))/512;}
 for(int with=0;with<(x.f?4:2);++with){                                // 2 and 3: an exFAT drive, the song in pieces and in one piece
  fat32::Device dev{&d,d.n,Disk::r,Disk::w,Disk::fl,with?Disk::rr:nullptr,with?Disk::wr:nullptr};fat32::Device dex{&x,x.n,Disk::r,Disk::w,Disk::fl,Disk::rr,Disk::wr};if(!(with<2?exchange.mount(dev):exchange.mount_ex(dex))){puts(exchange.error);return 1;}
  // holes: many small files, every other one taken away, so that the song has to lie in pieces
  const int many=with==2?20000:400;if(!with||with==2){std::vector<uint8_t> s(1500,7);for(int i=0;i<many;++i){char n[32];snprintf(n,32,"\\F%d.BIN",i);if(!exchange.write_file(n,s.data(),1500)){if(with==2)break;puts(exchange.error);return 1;}}
   for(int i=0;i<many;i+=2){char n[32];snprintf(n,32,"\\F%d.BIN",i);exchange.remove(n);}exchange.fat.next_free=2;}
  if(with==3)for(int i=1;i<20000;i+=2){char n[32];snprintf(n,32,"\\F%d.BIN",i);exchange.remove(n);}
  std::vector<uint8_t> song(with==3?80000:1234567);for(auto&x:song)x=uint8_t(rand());
  if(!exchange.write_file("\\SONG.WAV",song.data(),uint32_t(song.size()))){puts(exchange.error);return 1;}
  fat32::Entry e;exchange.resolve("\\SONG.WAV",e);unsigned jumps=0;if(with>1){for(uint32_t a=uint32_t(e.cluster),n;!(e.cluster>>32)&&exchange.ex.next(a,n)&&n;a=n)jumps+=n!=a+1;}else for(uint32_t a=uint32_t(e.cluster),n;exchange.fat.next(a,n)&&n;a=n)jumps+=n!=a+1;
  Src s;s.size=e.size;s.pos={e.cluster,0,0};s.valid=e.size;src_window_n=0;std::vector<uint8_t> b(200000);
  const auto one=[&](uint64_t off,unsigned n){if(off+n>s.size)n=unsigned(s.size-off);++checks;if(!src_read_b(s,off,b.data(),n)||memcmp(b.data(),&song[off],n)){printf("FAILED at %lu, %u bytes\n",(unsigned long)off,n);exit(1);}};
  for(uint64_t at=0;at<s.size;at+=4410)one(at,4410);                      // as it is played
  for(int i=0;i<4000;++i)one(uint64_t(rand())%s.size,1+unsigned(rand())%(i%50?9000:190000));     // and all over the place
  if(with>1){s.valid=song.size()/2+77;std::fill(song.begin()+long(s.valid),song.end(),0);for(int i=0;i<2000;++i)one(uint64_t(rand())%s.size,1+unsigned(rand())%90000);}      // the end was never written: zeros
  printf("the song lies in %u pieces: read right\n",jumps+1);
  if((with==2&&jumps<10)||(with==3&&!(e.cluster>>32))){puts("FAILED: in pieces or not");return 1;}
  exchange.mounted=false;++checks;if(src_read_b(s,0,b.data(),10)){puts("FAILED: read without a drive");return 1;}
 }
 printf("PASS songs on B: %ld checks\n",checks);
}
