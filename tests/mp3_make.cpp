// Host test (0.87.0): making MP3s (include/mp3_make.hpp). Everything made is read again by include/mp3.hpp: as long as before, to the moment, and close to it.
// mp3_make [OUTDIR]: also writes them, for another decoder to judge.
#include "mp3_make.hpp"
#include "mp3.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <string>
using B=std::vector<uint8_t>;using P=std::vector<int16_t>;
static B* cur;static bool get(void*,uint64_t a,uint8_t* to,unsigned n){if(a+n>cur->size())abort();memcpy(to,cur->data()+a,n);return true;}
static mp3::Song s;static mp3::Maker m;
int main(int c,char** v){
 // 0.88.1: like in the kernel, where no constructors run: everything begins as zeros
 memset((void*)&s,0,sizeof s);memset((void*)&m,0,sizeof m);s.get=get;long checks=0;srand(9);
 for(int kind=0;kind<9;++kind)for(unsigned speed:{128u,192u,256u,320u}){
  const size_t n=kind==8?1+size_t(rand())%3000:44100*4+size_t(rand())%2000;P x(n*2);double low=0;
  for(size_t i=0;i<n;++i)for(int k=0;k<2;++k){const double t=double(i)/44100;double y=0;
   switch(kind){
    case 1:y=32767*sin(6.28318*(k?997:440)*t);break;                                     // as loud as can be
    case 2:y=rand()%65536-32768;break;                                                    // nothing but noise, at full strength: the hardest there is
    case 3:y=sin(6.28318*220*t)>0?32767:-32768;break;                                     // corners
    case 4:y=i%22050==9000?32767:0;break;                                                 // clicks
    case 5:y=rand()%3-1;break;                                                            // almost nothing
    case 6:low=low*.97+(rand()%2000-1000);y=low*exp(-fmod(t,.5)*6)+4000*sin(6.28318*(300+50*t)*t);break;     // drums and a voice
    case 7:y=k?0:9000*sin(6.28318*1500*t);break;                                          // one side only
    case 8:y=5000*sin(6.28318*600*t);}
   x[i*2+size_t(k)]=int16_t(y>32767?32767:y<-32768?-32768:y);}
  B o(m.room(n,speed));m.begin(o.data(),o.size(),speed);
  int16_t part[2304];const uint32_t f=m.frames_for(n);for(uint32_t q=0;q<f;++q){for(size_t i=0;i<2304;++i){const size_t a=size_t(q)*2304+i;part[i]=a<x.size()?x[a]:int16_t(0);}m.frame(part);}
  m.end(n);const auto bad=[&](const char* e){printf("FAILED: sound %d at %u: %s\n",kind,speed,e);exit(1);};
  if(m.full)bad("no room");
  o.resize(m.size);cur=&o;if(const char* e=s.open(o.size()))bad(e);
  if(s.total!=n||s.rate!=44100||s.channels!=2)bad("not as long as before");
  P y(n*2);if(!s.read(44,reinterpret_cast<uint8_t*>(y.data()),unsigned(n*4)))bad("cannot be read");
  double e=0,l=0;for(size_t i=0;i<x.size();++i){const double d=double(x[i])-y[i];e+=d*d;l+=double(x[i])*x[i];}
  const double db=10*log10((l+1)/(e+1)),want=kind==0||kind==5?0:kind==2?(speed<200?2:5):kind==4?3:kind==8?8:15;
  if(speed==256||db<want)printf("sound %d at %u: %.1f dB\n",kind,speed,db);
  if(db<want&&e/double(x.size())>2)bad("does not sound like before");
  if(c>1){const std::string q=std::string(v[1])+"/"+std::to_string(kind)+"_"+std::to_string(speed)+".mp3";if(FILE* h=fopen(q.c_str(),"wb")){(void)!fwrite(o.data(),1,o.size(),h);fclose(h);}}
  ++checks;
  m.begin(o.data(),2000,speed);for(int q=0;q<5;++q)m.frame(part);m.end(5);if(!m.full)bad("wrote past the end");      // no room: it says so
 }
 printf("PASS making MP3s: %ld songs\n",checks);
}
