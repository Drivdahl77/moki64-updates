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
 // 0.89.0: 24 and 32 bits
 {long n24=0;const unsigned n=48000*6;
  for(int src=0;src<3;++src)for(unsigned bits:{24u,32u}){                    // the song itself: 16 bits, 24 bits, float
   B a=wav(48000,n,.5,0),w=a;const int16_t* x=(const int16_t*)&a[44];std::vector<int32_t> fine(n*2);
   for(size_t i=0;i<fine.size();++i)fine[i]=x[i]*256+(src?(rand()&255):0);
   if(src){const unsigned by=src==1?3:4;w.resize(44+n*2*by);const uint32_t sz=n*2*by;memcpy(&w[40],&sz,4);w[20]=src==2?3:1;w[32]=uint8_t(2*by);w[34]=uint8_t(8*by);
    for(size_t i=0;i<fine.size();++i){if(src==1)memcpy(&w[44+3*i],&fine[i],3);else{const float q=float(fine[i])/8388608.f;memcpy(&w[44+4*i],&q,4);}}}
   cur=&w;song.want=48000;if(const char* e=song.open(files,w.size()))bad(e,src);
   song.fine=true;std::vector<int32_t> got(n*2);for(unsigned i=0;i<n;i+=256)song.make24(i,n-i<256?n-i:256,&got[2*i]);
   if(got!=fine)bad("24 bits are not read exactly",src);++checks;
   B o(album::Master::bytes(song,bits)+16,0xEE);m.begin(song,o.data(),1,3,bits);while(m.step()){}
   for(int i=0;i<16;++i)if(o[o.size()-1-size_t(i)]!=0xEE)bad("written past the end",src);
   const unsigned by=bits/8;if(o[34]!=bits||o[32]!=2*by||*(uint32_t*)&o[40]!=n*2*by||*(uint32_t*)&o[28]!=48000*2*by||*(uint32_t*)&o[4]!=n*2*by+36)bad("the header",int(bits));
   if(m.loudness-m.target>5||m.loudness-m.target<-10)bad("loudness at 24 bits",m.loudness);
   long low=0,peak=0;for(size_t i=0;i<size_t(n)*2;++i){const uint8_t* q=&o[44+i*by];if(by==4&&q[0])bad("the empty bits",0);if(by==4)++q;const int32_t v=int32_t(uint32_t(q[0])<<8|uint32_t(q[1])<<16|uint32_t(q[2])<<24)>>8;if(v&255)++low;if(labs(v)>peak)peak=labs(v);}
   if(low<long(n))bad("the fine bits are empty",src);if(peak>7476500)bad("over the ceiling",int(peak>>8));++checks;++n24;
   if(!src){                                                             // Studio's Mix down at the same number of bits
    st.mem={nullptr,page,give};st.reset();for(int c=0;c<2;++c){for(uint32_t i=0;i<n;++i)if(x[2*i+unsigned(c)]&&!st.put(unsigned(c),i,x[2*i+unsigned(c)]))bad("no memory",0);st.track[c].length=n;st.track[c].pan=c?studio::pan_range:-studio::pan_range;}
    st.mst.set.on=true;mx::apply_preset(st.mst.set,1);st.mst.set.target=3;st.mst.changed=true;int32_t g=st.measure_song();int passes=0;while(passes<4&&st.match_step(mx::targets[3],g)){++passes;g=st.measure_song();}
    B q(st.mix_wav_size(n,int(bits)));st.mix_wav(q.data(),n,nullptr,int(bits));if(memcmp(q.data(),o.data(),44))bad("another header than Studio's",0);
    int worst=0;for(size_t i=0;i<size_t(n)*2;++i){int32_t u=0,v=0;memcpy((uint8_t*)&u+4-by,&o[44+i*by],by);memcpy((uint8_t*)&v+4-by,&q[44+i*by],by);const int d=abs((u>>8)-(v>>8));if(d>worst)worst=d;}
    printf(" %u bits beside Studio's Mix down: furthest off %d of 8388608\n",bits,worst);if(worst>1024)bad("Studio makes something else",worst);++checks;}
  }
  printf("24 and 32 bits: %ld songs\n",n24);}
 B w=wav(44100,44100,0,3);cur=&w;song.want=44100;song.open(files,w.size());B o(album::Master::bytes(song));m.begin(song,o.data(),1,3);while(m.step()){}if(!m.silent||!m.done)bad("silence",0);++checks;
 printf("PASS mastering songs: %ld checks\n",checks);
}
