// Host test (0.88.0): mastering songs one after the other (include/song_master.hpp) gives what Moki Studio's own Open WAV, Match loudness and Mix down give,
// reaches the wanted loudness at 44100 and 48000 a second, and never passes the ceiling.
#include "song_master.hpp"
#include "../apps/studio/engine.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
using B=std::vector<uint8_t>;
static B* cur;static bool f_read(uint64_t a,uint8_t* to,unsigned n){if(a+n>cur->size())abort();memcpy(to,cur->data()+a,n);return true;}
static B wav(unsigned rate,unsigned n,double level,int kind){
 B b;const auto p=[&](uint32_t x,int c){for(int i=0;i<c;++i)b.push_back(uint8_t(x>>(8*i)));};const auto t=[&](const char* q){b.insert(b.end(),q,q+4);};
 t("RIFF");p(36+n*4,4);t("WAVE");t("fmt ");p(16,4);p(1,2);p(2,2);p(rate,4);p(rate*4,4);p(4,2);p(16,2);t("data");p(n*4,4);
 for(unsigned i=0;i<n;++i)for(int c=0;c<2;++c){const double s=double(i)/rate;double y=0;
  if(kind<2)y=.4*sin(6.28318*110*s)+.25*sin(6.28318*(440+c*3)*s)*(1+sin(6.28318*.7*s))/2+(rand()/double(RAND_MAX)-.5)*exp(-fmod(s,.5)*(kind?30:9))*.9;
  const double v=y*level*32767;p(uint16_t(int16_t(v>32767?32767:v<-32768?-32768:v)),2);}
 return b;}
static burn::Song song;static burn::Files files{nullptr,f_read,nullptr};static album::Master m;static studio::Studio st;
static int16_t* page(void*){return static_cast<int16_t*>(calloc(1,8192));}static void give(void*,int16_t* p){free(p);}
int main(){
 // 0.88.1: like in the kernel, where no constructors run: everything begins as zeros
 memset((void*)&song,0,sizeof song);memset((void*)&m,0,sizeof m);long checks=0;srand(4);const auto bad=[&](const char* e,int k){printf("FAILED: %s (%d)\n",e,k);exit(1);};
 namespace mx=studio::mfx;
 for(int k=0;k<14;++k){
  const unsigned rate=k&1?48000:44100;const int style=k%7,loud=k<10?3:k%7;const double level=k%3==0?.9:k%3==1?.3:.05;B w=wav(rate,rate*8+123,level,k%2);cur=&w;
  song.want=rate==48000?48000:44100;if(const char* e=song.open(files,w.size()))bad(e,k);
  B o(album::Master::bytes(song));m.begin(song,o.data(),style,loud);if(k==5||k==11)m.chain.set.dither=false;
  unsigned last=0;while(m.step()){if(m.percent()<last&&m.percent()>100)bad("percent",k);last=m.percent();}
  if(!m.done||o.size()!=w.size())bad("not as long as before",k);
  const int miss=m.loudness-m.target;int peak=0;const int16_t* s=(const int16_t*)&o[44];for(size_t i=0;i<(o.size()-44)/2;++i){const int a=abs(int(s[i]));if(a>peak)peak=a;}
  printf("%u Hz, %-18s %5.1f LUFS wanted %5.1f, peak %.2f dB\n",rate,mx::presets()[style].name,m.loudness/10.,m.target/10.,20*log10(peak/32768.));
  if(miss>5||miss<-10)bad("not the loudness that was wanted",k);
  if(peak>29206)bad("over the ceiling of -1 dB",k);                         // 29204 and the dither
  ++checks;
  if(k==5||k==11){                                                         // Studio does the same with it?
   st.mem={nullptr,page,give};st.reset();const int16_t* x=(const int16_t*)&w[44];const uint32_t n=uint32_t((w.size()-44)/4);
   for(int c=0;c<2;++c){for(uint32_t i=0;i<n;++i)if(x[2*i+unsigned(c)]&&!st.put(unsigned(c),i,x[2*i+unsigned(c)]))bad("no memory",k);st.track[c].length=n;st.track[c].pan=c?studio::pan_range:-studio::pan_range;}
   st.mst.set.on=true;mx::apply_preset(st.mst.set,style);st.mst.set.target=uint8_t(loud);st.mst.set.dither=false;st.mst.changed=true;
   int32_t got=st.measure_song();int passes=0;while(passes<4&&st.match_step(mx::targets[loud],got)){++passes;got=st.measure_song();}
   B q(44+size_t(n)*4);st.mix_wav(q.data(),n);if(got!=m.loudness)bad("Studio measures something else",got);
   int worst=0;for(size_t i=0;i<size_t(n)*2;++i){const int d=abs(int(s[i])-int(((const int16_t*)&q[44])[i]));if(d>worst)worst=d;}
   printf(" beside Studio's own: furthest off %d\n",worst);if(worst>4)bad("Studio makes something else",worst);++checks;}
 }
 B w=wav(44100,44100,0,3);cur=&w;song.want=44100;song.open(files,w.size());B o(album::Master::bytes(song));m.begin(song,o.data(),1,3);while(m.step()){}if(!m.silent||!m.done)bad("silence",0);++checks;
 printf("PASS mastering songs: %ld checks\n",checks);
}
