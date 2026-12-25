// Host test (0.86.0): MP3 songs (include/mp3.hpp) against another decoder's sound: mp3 FILE.mp3 FILE.pcm [FILE.mp3 FILE.pcm]...; then damaged files.
#include "mp3.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <chrono>
using B=std::vector<uint8_t>;static B load(const char* n){B b;if(FILE* f=fopen(n,"rb")){uint8_t t[65536];size_t k;while((k=fread(t,1,sizeof t,f))>0)b.insert(b.end(),t,t+k);fclose(f);}return b;}
static B* cur;static bool get(void*,uint64_t a,uint8_t* to,unsigned n){if(a+n>cur->size())abort();memcpy(to,cur->data()+a,n);return true;}
static mp3::Song s;static long checks=0;
int main(int c,char** v){
 // 0.88.1: like in the kernel, where no constructors run: everything begins as zeros
 memset((void*)&s,0,sizeof s);s.get=get;srand(5);
 for(int i=1;i+1<c;i+=2){
  B f=load(v[i]),want=load(v[i+1]);cur=&f;const char* e=s.open(f.size());if(e||want.empty()){printf("FAILED %s: %s\n",v[i],e?e:"nothing to compare");return 1;}
  B got(s.size());const auto t=std::chrono::steady_clock::now();
  for(size_t a=0;a<got.size();){unsigned n=1+unsigned(rand())%40000;if(n>got.size()-a)n=unsigned(got.size()-a);if(!s.read(a,&got[a],n)){printf("FAILED reading %s at %zu\n",v[i],a);return 1;}a+=n;}
  const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();
  const int16_t*g=(const int16_t*)&got[44],*w=(const int16_t*)want.data();const size_t gn=(got.size()-44)/2,wn=want.size()/2,n=gn<wn?gn:wn;
  int worst=0;double sum=0;size_t at=0;for(size_t k=0;k<n;++k){const int d=abs(int(g[k])-w[k]);if(d>worst){worst=d;at=k;}sum+=double(d)*d;}
  const double rms=sqrt(sum/double(n));const long off=long(gn)-long(wn);
  printf("%-28s %5u Hz %u: %.1f s, furthest off %d (at %zu), on average %.3f, length differs by %ld, %.0f times as fast as it plays\n",strrchr(v[i],'/')?strrchr(v[i],'/')+1:v[i],s.rate,s.channels,double(s.total)/s.rate,worst,at,rms,off,double(s.total)/s.rate*1000/ms);
  if(worst>2||rms>0.8||labs(off)>long(s.each*s.channels)){puts("FAILED");return 1;}
  B b(70000);for(int k=0;k<300;++k){const size_t a=size_t(rand())*7%got.size();unsigned m=1+unsigned(rand())%unsigned(b.size());if(m>got.size()-a)m=unsigned(got.size()-a);if(!s.read(a,b.data(),m)||memcmp(b.data(),&got[a],m)){printf("FAILED: a jump to %zu sounds different\n",a);return 1;}++checks;}
  ++checks;
  // the same song damaged, cut short, or with other things in it: no crash, no reading outside
  for(int k=0;k<60;++k){B d=f;if(d.size()>200000)d.resize(200000);
   if(k%3==0)for(int q=0;q<1+k;++q)d[size_t(rand())%d.size()]=uint8_t(rand());
   if(k%3==1)d.resize(size_t(rand())%d.size());
   if(k%3==2){const size_t p=size_t(rand())%d.size(),m=size_t(rand())%5000;B junk(m);for(auto&x:junk)x=uint8_t(rand());d.insert(d.begin()+long(p),junk.begin(),junk.end());}
   cur=&d;if(!s.open(d.size())){for(size_t a=0;a<s.size();a+=b.size())s.read(a,b.data(),unsigned(s.size()-a<b.size()?s.size()-a:b.size()));}++checks;}
 }
 for(int k=0;k<300;++k){B d(size_t(rand())%60000);for(auto&x:d)x=uint8_t(k%2?rand():(rand()%3?0xff:rand()));cur=&d;if(!s.open(d.size())){B b(s.size());s.read(0,b.data(),unsigned(b.size()));}++checks;}
 printf("PASS MP3: %ld checks\n",checks);
}
