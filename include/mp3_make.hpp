// Making MP3 songs (0.87.0): MPEG-1 Layer III, 44100 times a second, two sides, always the same number of bits a second. In whole numbers like the decoder.
// How it goes: 32 bands (a filter 512 long), each split into 18 (long blocks only), then for every group of lines a guess how much noise the ear will not notice
// beside the sound, and one search for the finest steps that fit into the bits there are. Quiet places save bits for loud ones (the "reservoir").
// The Huffman codes are the decoder's own tables (include/mp3_core.hpp), turned around. tests/mp3_make.cpp measures it with other decoders.
#pragma once
#include "mp3_core.hpp"
namespace mp3{
using mp3core::Fx;
consteval double cosine(double x){                                       // only while MOKI is being built
 constexpr double pi=3.14159265358979323846;while(x>pi)x-=2*pi;while(x<-pi)x+=2*pi;double t=1,s=1;for(int i=1;i<20;++i){t*=-x*x/((2*i-1)*(2*i));s+=t;}return s;}
struct Waves{int32_t band[32][64]{},line[18][36]{};                       // with 30 bits behind the point
 consteval Waves(){constexpr double pi=3.14159265358979323846;const auto r=[](double x){x*=1073741824.0;return int32_t(x+(x<0?-0.5:0.5));};
  for(int k=0;k<32;++k)for(int n=0;n<64;++n)band[k][n]=r(cosine((2*k+1)*(n-16)*pi/64)*0.99999999);
  for(int k=0;k<18;++k)for(int n=0;n<36;++n)line[k][n]=r(cosine(pi/36*(n+0.5)-pi/2)*cosine(pi/72*((2*n+1+18)*(2*k+1)%144)));}};
inline constexpr Waves waves{};
inline constexpr int32_t filter[257]={
  0,-1,-1,-1,-1,-1,-1,-2,-2,-2,-2,-3,-3,-4,-4,-5,-5,-6,-7,-7,-8,-9,-10,-11,
  -13,-14,-16,-17,-19,-21,-24,-26,-29,-31,-35,-38,-41,-45,-49,-53,-58,-63,-68,-73,-79,-85,-91,-97,
  -104,-111,-117,-125,-132,-139,-147,-154,-161,-169,-176,-183,-190,-196,-202,-208,-213,-218,-222,-225,-227,-228,-228,-227,
  -224,-221,-215,-208,-200,-189,-177,-163,-146,-127,-106,-83,-57,-29,2,36,72,111,153,197,244,294,347,401,
  459,519,581,645,711,779,848,919,991,1064,1137,1210,1283,1356,1428,1498,1567,1634,1698,1759,1817,1870,1919,1962,
  2001,2032,2057,2075,2085,2087,2080,2063,2037,2000,1952,1893,1822,1739,1644,1535,1414,1280,1131,970,794,605,402,185,
  -45,-288,-545,-814,-1095,-1388,-1692,-2006,-2330,-2663,-3004,-3351,-3705,-4063,-4425,-4788,-5153,-5517,-5879,-6237,-6589,-6935,-7271,-7597,
  -7910,-8209,-8491,-8755,-8998,-9219,-9416,-9585,-9727,-9838,-9916,-9959,-9966,-9935,-9863,-9750,-9592,-9389,-9139,-8840,-8492,-8092,-7640,-7134,
  -6574,-5959,-5288,-4561,-3776,-2935,-2037,-1082,-70,998,2122,3300,4533,5818,7154,8540,9975,11455,12980,14548,16155,17799,19478,21189,
  22929,24694,26482,28289,30112,31947,33791,35640,37489,39336,41176,43006,44821,46617,48390,50137,51853,53534,55178,56778,58333,59838,61289,62684,
  64019,65290,66494,67629,68692,69679,70590,71420,72169,72835,73415,73908,74313,74630,74856,74992,75038
};
inline uint64_t root(uint64_t x){uint64_t r=0,b=1ull<<62;while(b>x)b>>=2;while(b){if(x>=r+b){x-=r+b;r=(r>>1)+b;}else r>>=1;b>>=2;}return r;}
// 16 times the logarithm (base 2) of x, about
inline int log16(uint64_t x){if(!x)return -1000;const int n=63-__builtin_clzll(x);const unsigned f=unsigned(n>=8?x>>(n-8):x<<(8-n))&255;return n*16+int((f*23-(f*f*7>>8))>>8);}
struct Codes{uint16_t code[16][16][16];uint8_t len[16][16][16],most[16];uint8_t four[2][16],four_len[2][16];bool ready=false;
 void walk(int t,const int16_t* cb,unsigned base_index,unsigned w,uint32_t before,unsigned have,bool top){
  for(unsigned v=0;v<(1u<<w);++v){
   const int leaf=top?cb[v]:cb[int(v)+int(base_index)];
   if(leaf<0){walk(t,cb,unsigned(-(leaf>>3)),unsigned(leaf&7),before<<w|v,have+w,false);continue;}
   const unsigned l=unsigned(leaf>>8),x=unsigned(leaf&15),y=unsigned(leaf>>4)&15;
   if(!l||l>w)continue;
   code[t][x][y]=uint16_t(before<<l|v>>(w-l));len[t][x][y]=uint8_t(have+l);if(x>most[t])most[t]=uint8_t(x);
  }}
 void make(){
  if(ready)return;
  __builtin_memset(this,0,sizeof *this);
  static constexpr uint8_t from[16]={0,1,2,3,16,5,6,7,8,9,10,11,12,13,24,15};     // 4 and 14 do not exist: their places hold tables 16 and 24
  for(int t=1;t<16;++t)walk(t,mp3core::tabs+mp3core::tabindex[from[t]],0,5,0,0,true);
  for(int c=0;c<2;++c){const uint8_t* cb=c?mp3core::tab33:mp3core::tab32;for(unsigned v=0;v<256;++v){int leaf=cb[v>>4];if(!(leaf&8)){const unsigned more=unsigned(leaf&3);leaf=cb[unsigned(leaf>>3)+((v&15)>>(4-more))];}
   const unsigned l=unsigned(leaf&7),f=unsigned(leaf>>4);four_len[c][f]=uint8_t(l);four[c][f]=uint8_t(v>>(8-l));}}
  ready=true;}
};
struct Maker{
 static constexpr unsigned rate=44100,moments=1152,reserve_most=511;
 Codes codes;unsigned kbps=256;
 int16_t old[2][480+32];int64_t band[2][3][18][32];                       // the last sound put in; the bands: the half kept from before, and two new ones
 int64_t xr[576];uint64_t p34[576];int ix[576];
 struct Side{unsigned bits=0,big=0,gain=0,sfc=0,scale=0,count1=0,table[3]={},r0=0,r1=0,part2=0;uint8_t sf[22]={};};Side side[2][2];int kept[2][2][576];
 // the way out: frames lie at known places, the sound's bits fill the gaps between the headers
 uint8_t* out=nullptr;uint64_t size=0,cap=0;uint32_t frames=0;unsigned pad=0;uint64_t slot_at=0;unsigned slot_left=0;struct Slot{uint64_t at;unsigned n;};Slot slot[32];unsigned slots=0;unsigned reserve=0;
 uint8_t bits[8192];unsigned bit=0;uint64_t moments_in=0;bool full=false;int past[2][22];
 static constexpr uint8_t width[22]={4,4,4,4,4,4,6,6,8,8,10,12,16,20,24,28,34,42,50,54,76,158};
 static constexpr uint8_t slen[16][2]={{0,0},{0,1},{0,2},{0,3},{3,0},{1,1},{1,2},{1,3},{2,1},{2,2},{2,3},{3,1},{3,2},{3,3},{4,2},{4,3}};
 static uint64_t room(uint64_t n,unsigned kbps){return (n/moments+4)*(kbps*144000ull/rate+1)+4096;}      // the most an MP3 of n moments can take
 void put(uint32_t v,unsigned n){for(unsigned i=n;i-->0;++bit)if((v>>i)&1)bits[bit/8]=uint8_t(bits[bit/8]|(128>>(bit&7)));}
 void header(uint8_t* h,unsigned padding){
  static constexpr unsigned speeds[15]={0,32,40,48,56,64,80,96,112,128,160,192,224,256,320};unsigned i=1;while(i<14&&speeds[i]!=kbps)++i;
  h[0]=0xff;h[1]=0xfb;h[2]=uint8_t(i<<4|padding<<1);h[3]=0;}
 unsigned next_length(){const unsigned whole=kbps*144000/rate,rest=kbps*144000%rate;pad+=rest;unsigned p=0;if(pad>=rate){pad-=rate;p=1;}return whole<<1|p;}
 void begin(uint8_t* to,uint64_t most,unsigned speed){
  codes.make();kbps=speed;out=to;cap=most;size=0;frames=0;pad=0;slots=0;reserve=0;moments_in=0;full=false;
  __builtin_memset(old,0,sizeof old);__builtin_memset(band,0,sizeof band);for(auto& a:past)for(auto& x:a)x=-1000;
  const unsigned l=next_length()>>1;if(cap<l){full=true;return;}__builtin_memset(out,0,l);size=l;}       // the first frame: only notes, written at the end
 // ---- the sound becomes lines ----
 void split(int c,const int16_t* pcm,int part){                         // 576 moments, every second value -> 18 times 32 bands
  for(int s=0;s<18;++s){
   int16_t* o=old[c];__builtin_memmove(o,o+32,480*2);for(int i=0;i<32;++i)o[480+i]=pcm[(s*32+i)*2];
   int64_t y[64];                                                      // x going back in time from the newest one
   for(int i=0;i<64;++i){int64_t a=0;for(int j=0;j<8;++j){const int n=i+64*j;const int64_t v=int64_t(filter[n<=256?n:512-n])*o[511-n];a+=j&1?-v:v;}y[i]=a;}    // 2^15 * 2^17
   for(int k=0;k<32;++k){int64_t a=0;for(int i=0;i<64;++i)a+=(y[i]>>4)*waves.band[k][i]>>18;band[c][part][s][k]=(k&1)&&(s&1)?-a:a;}
  }}
 void lines(int c,int part){                                            // the MDCT and the butterflies between the bands: xr, 1.0 = 2^40
  const auto& a=band[c][part-1];const auto& b=band[c][part];
  for(int k=0;k<32;++k)for(int m=0;m<18;++m){__int128 s=0;for(int n=0;n<18;++n)s+=__int128(a[n][k])*waves.line[m][n]+__int128(b[n][k])*waves.line[m][18+n];xr[k*18+m]=int64_t(s>>34)/9;}
  static constexpr Fx cs[8]={0.85749293,0.88174200,0.94962865,0.98331459,0.99551782,0.99916056,0.99989920,0.99999316},ca[8]={0.51449576,0.47173197,0.31337745,0.18191320,0.09457419,0.04096558,0.01419856,0.00369997};
  const auto mul=[](int64_t x,Fx f){return int64_t(__int128(x)*f.v>>44);};
  for(int k=1;k<32;++k)for(int i=0;i<8;++i){int64_t &d=xr[k*18-1-i],&u=xr[k*18+i];const int64_t d0=d,u0=u;d=mul(d0,cs[i])-mul(u0,ca[i]);u=mul(u0,cs[i])+mul(d0,ca[i]);}
 }
 // ---- how fine? One number for each group: its step, in quarters of a factor of two ----
 void wanted(int c,int* step){
  int e[22];unsigned at=0;for(int b=0;b<22;++b){uint64_t s=0;for(unsigned i=0;i<width[b];++i){const int64_t v=xr[at+i]>>16;s+=uint64_t(v*v)>>8;}at+=width[b];e[b]=log16(s/width[b]+1);}      // the loudness: 2^40 = full
  for(int b=0;b<22;++b){
   int m=-1000;                                                         // what the neighbours hide: a loud group covers the ones above it better than those below
   for(int k=0;k<22;++k){const int d=b-k,v=e[k]-(d>=0?d*32:-d*60);if(v>m)m=v;}
   int allow=m-(b<6?104:b<12?96:b<17?84:b<20?72:56);                      // 16 is a factor of two, 3 decibels
   if(allow>past[c][b]+48&&past[c][b]>-900)allow=past[c][b]+48;            // something sudden: its noise would be heard before it
   past[c][b]=m-(b<6?104:b<12?96:b<17?84:b<20?72:56);
   const int least=log16(1)+HEAR;if(allow<least)allow=least;
   step[b]=(allow+44-3*e[b]/16)*16/13-640;}                              // the step whose noise is that loud (steps grow with the sound: its share of 3/16)
 }
 static constexpr int HEAR=64,FINER=12;static constexpr unsigned DELAY=528;
 // ---- counting and choosing ----
 unsigned pair_bits(int t,const int* v,unsigned n,unsigned linbits)const{const int k=t<16?t:t<24?4:14;unsigned s=0;const auto& l=codes.len[k];for(unsigned i=0;i<n;i+=2){int x=v[i]<0?-v[i]:v[i],y=v[i+1]<0?-v[i+1]:v[i+1];if(x)++s;if(y)++s;if(x>14&&linbits){x=15;s+=linbits;}if(y>14&&linbits){y=15;s+=linbits;}s+=l[x][y];}return s;}
 unsigned choose(const int* v,unsigned n,unsigned& bits_)const{          // the table that takes the fewest bits
  int m=0;for(unsigned i=0;i<n;++i){const int a=v[i]<0?-v[i]:v[i];if(a>m)m=a;}
  bits_=0;if(!m)return 0;
  if(m<=15){static constexpr uint8_t first[16]={0,1,2,5,7,7,10,10,13,13,13,13,13,13,13,13},last[16]={0,3,6,9,9,9,12,12,15,15,15,15,15,15,15,15};
   unsigned best=0;bits_=~0u;for(int t=first[m];t<=last[m];++t){if(t==4||t==14||codes.most[t]<m)continue;const unsigned b=pair_bits(t,v,n,0);if(b<bits_){bits_=b;best=unsigned(t);}}
   return best;}
  unsigned a=16,b=24;while(a<23&&(15+(1<<mp3core::g_linbits[a])-1)<m)++a;while(b<31&&(15+(1<<mp3core::g_linbits[b])-1)<m)++b;
  const unsigned x=pair_bits(int(a),v,n,mp3core::g_linbits[a]),y=pair_bits(int(b),v,n,mp3core::g_linbits[b]);bits_=x<y?x:y;return x<y?a:b;}
 static constexpr uint32_t part16[16]={2147483648u,2242560872u,2341847524u,2445529972u,2553802834u,2666869345u,2784941738u,2908241642u,3037000500u,3171459999u,3311872529u,3458501653u,3611622603u,3771522796u,3938502376u,4112874773u};                          // 2^(i/16), 31 bits behind the point
 // Steps for all groups `up` quarters coarser than wanted: rounds, codes and counts. ~0: does not work.
 unsigned attempt(const int* step,int up,Side& s){
  // the common gain is the coarsest group's; the others are made finer by their scale factors
  int q[22],top=-100000;for(int b=0;b<22;++b){q[b]=(step[b]+up*8)>>3;if(q[b]>top)top=q[b];}
  if(q[21]<top){}                                                        // the last group has no factor of its own: it takes the common gain
  s=Side{};int most=0;for(int b=0;b<21;++b){const int d=top-q[b];if(d>most)most=d;}
  s.scale=most>30?1:0;const int unit=s.scale?4:2;unsigned a=0,z=0;
  for(int b=0;b<21;++b){int f=(top-q[b]+unit/2)/unit;const int lim=b<11?15:7;if(f>lim)f=lim;s.sf[b]=uint8_t(f);if(b<11){if(unsigned(f)>a)a=unsigned(f);}else if(unsigned(f)>z)z=unsigned(f);}
  unsigned sb=~0u;for(unsigned k=0;k<16;++k)if(a<(1u<<slen[k][0])&&z<(1u<<slen[k][1])){const unsigned n=11u*slen[k][0]+10u*slen[k][1];if(n<sb){sb=n;s.sfc=k;}}
  s.part2=sb;
  const int g=210+top;if(g<0||g>255)return g<0?~0u:~0u-1;s.gain=unsigned(g);
  unsigned at=0;for(int b=0;b<22;++b){const int e=210-g+unit*s.sf[b];                 // the step is 2^(-e/4)
   const int w=3*e;const int whole=w>>4;const uint64_t f=part16[w&15];const int down=62-whole;
   for(unsigned i=0;i<width[b];++i,++at){uint64_t v;
    if(down>=64)v=0;else if(down<32)v=100000;else{const unsigned __int128 t=(unsigned __int128)p34[at]*f+((unsigned __int128)(1741179700u)<<(down-32));v=uint64_t(t>>down);}
    if(v>8206)return ~0u;
    ix[at]=xr[at]<0?-int(v):int(v);}}
  unsigned n=576;while(n&&!ix[n-1]&&!ix[n-2])n-=2;
  unsigned big=n;while(big>=4&&ix[big-1]>=-1&&ix[big-1]<=1&&ix[big-2]>=-1&&ix[big-2]<=1&&ix[big-3]>=-1&&ix[big-3]<=1&&ix[big-4]>=-1&&ix[big-4]<=1)big-=4;
  if(n-big&&(n-big)%4)n+=2;                                             // cannot happen, but the end must be a multiple of four from big
  s.big=big/2;s.count1=(n-big)/4;
  unsigned ones[2]={0,0};for(unsigned i=big;i<n;i+=4){unsigned f=0,m=0;for(unsigned k=0;k<4;++k)if(ix[i+k]){f|=8u>>k;++m;}ones[0]+=codes.four_len[0][f]+m;ones[1]+=codes.four_len[1][f]+m;}
  const unsigned c1=ones[1]<ones[0]?1:0;s.count1=s.count1<<1|c1;
  // three regions: where to cut?
  unsigned edge[23];edge[0]=0;for(int b=0;b<22;++b)edge[b+1]=edge[b]+width[b];
  unsigned bands=0;while(bands<22&&edge[bands]<big)++bands;
  unsigned best=~0u;
  if(!big)best=0;
  static constexpr uint8_t cut[23][2]={{0,0},{0,0},{0,0},{0,0},{0,0},{0,1},{1,1},{1,1},{1,2},{2,2},{2,3},{2,3},{3,4},{3,4},{3,4},{4,5},{4,5},{4,6},{5,6},{5,6},{5,7},{6,7},{6,7}};
  for(int more=0;big&&more<(fine?9:1);++more){
   int r0=cut[bands][0]+(more%3-(more?1:0)),r1=cut[bands][1]+(more/3-(more?1:0));if(r0<0||r1<0||r0>15||r1>7||r0+r1+2>22)continue;
   unsigned x=edge[r0+1],y=edge[r0+r1+2];if(x>big)x=big;if(y>big)y=big;unsigned b0,b1,b2;const unsigned t0=choose(ix,x,b0),t1=choose(ix+x,y-x,b1),t2=choose(ix+y,big-y,b2);
   if(b0+b1+b2<best){best=b0+b1+b2;s.table[0]=t0;s.table[1]=t1;s.table[2]=t2;s.r0=unsigned(r0);s.r1=unsigned(r1);}}
  s.bits=sb+best+ones[c1];return s.bits;}
 bool fine=false;
 void code(const Side& s,const int* v){
  for(int b=0;b<21;++b)put(s.sf[b],slen[s.sfc][b<11?0:1]);
  unsigned edge[24]={0};for(int b=0;b<22;++b)edge[b+1]=edge[b]+width[b];
  const unsigned big=s.big*2;unsigned at=0;const unsigned ends[3]={edge[s.r0+1]<big?edge[s.r0+1]:big,edge[s.r0+s.r1+2]<big?edge[s.r0+s.r1+2]:big,big};
  for(int r=0;r<3;++r)for(;at<ends[r];at+=2){const unsigned t=s.table[r];if(!t)continue;const unsigned k=t<16?t:t<24?4:14,lin=mp3core::g_linbits[t];
   const unsigned x=unsigned(v[at]<0?-v[at]:v[at]),y=unsigned(v[at+1]<0?-v[at+1]:v[at+1]),a=lin&&x>14?15:x,b=lin&&y>14?15:y;
   put(codes.code[k][a][b],codes.len[k][a][b]);if(lin&&x>14)put(x-15,lin);if(x)put(v[at]<0,1);if(lin&&y>14)put(y-15,lin);if(y)put(v[at+1]<0,1);}
  const unsigned c=s.count1&1;for(unsigned i=0;i<s.count1>>1;++i,at+=4){unsigned f=0;for(unsigned k=0;k<4;++k)if(v[at+k])f|=8u>>k;put(codes.four[c][f],codes.four_len[c][f]);for(unsigned k=0;k<4;++k)if(v[at+k])put(v[at+k]<0,1);}
 }
 // 1152 moments more, left and right in turn
 void frame(const int16_t* pcm){
  if(full)return;
  const unsigned lp=next_length(),length=lp>>1,whole=length+(lp&1),gap=whole-36;
  if(size+whole>cap){full=true;return;}
  __builtin_memset(bits,0,sizeof bits);bit=0;
  for(int c=0;c<2;++c){__builtin_memcpy(band[c][0],band[c][2],sizeof band[c][0]);split(c,pcm+c,1);split(c,pcm+1152+c,2);}
  const unsigned back=reserve;unsigned left=(back+gap)*8;                                 // all the bits there are
  const unsigned mean=gap*8/4;
  for(int g=0;g<2;++g)for(int c=0;c<2;++c){
   const unsigned rest=unsigned((1-g)*2+(1-c));                                           // how many still come after this one
   unsigned most=left-rest*mean;const unsigned extra=most>mean?most-mean:0;most=mean+extra*(rest?6:10)/10;if(most>4090)most=4090;if(most>left)most=left;
   lines(c,g+1);bool any=false;
   for(int i=0;i<576;++i){const uint64_t a=uint64_t(xr[i]<0?-xr[i]:xr[i]);any=any||a>64;const uint64_t r1=root(a<<22),r2=root(r1<<31);p34[i]=r1*r2>>31;}    // the power of 3/4, 31 bits behind the point
   Side& s=side[g][c];int step[22];wanted(c,step);
   if(!any){s=Side{};s.gain=210;__builtin_memset(kept[g][c],0,sizeof kept[0][0]);continue;}
   fine=false;int lo=-FINER,hi=200;                                         // the finest that fits: attempt() needs fewer bits the coarser it is
   while(lo<hi){const int m=(lo+hi)>>1;const unsigned b=attempt(step,m,s);if(b!=~0u&&b!=~0u-1&&b<=most)hi=m;else if(b==~0u-1)hi=m-1<lo?lo:m-1;else lo=m+1;}
   fine=true;attempt(step,lo,s);__builtin_memcpy(kept[g][c],ix,sizeof ix);
   left-=s.bits;
  }
  // no more than 511 bytes may be left over for later: the rest is filled up with nothing
  for(int g=0;g<2;++g)for(int c=0;c<2;++c)code(side[g][c],kept[g][c]);
  unsigned used=(bit+7)/8;if(used>back+gap){full=true;return;}
  if(back+gap-used>reserve_most)used=back+gap-reserve_most;
  uint8_t* h=out+size;header(h,lp&1);
  {uint8_t hold[64];const unsigned was=bit;__builtin_memcpy(hold,bits,64);__builtin_memset(bits,0,64);bit=0;
   put(back,9);put(0,3);put(0,8);
   for(int g=0;g<2;++g)for(int c=0;c<2;++c){const Side& s=side[g][c];put(s.bits,12);put(s.big,9);put(s.gain,8);put(s.sfc,4);put(0,1);for(int r=0;r<3;++r)put(s.table[r],5);put(s.r0,4);put(s.r1,3);put(0,1);put(s.scale,1);put(s.count1&1,1);}
   __builtin_memcpy(h+4,bits,32);__builtin_memcpy(bits,hold,64);bit=was;}
  __builtin_memset(h+36,0,gap);
  if(slots==32){for(unsigned i=1;i<32;++i)slot[i-1]=slot[i];--slots;}
  slot[slots++]={size+36,gap};
  for(unsigned i=0;i<used;){Slot& t=slot[0];unsigned n=t.n;if(n>used-i)n=used-i;for(unsigned k=0;k<n;++k)out[t.at+k]=i+k<sizeof bits?bits[i+k]:uint8_t(0);t.at+=n;t.n-=n;i+=n;if(!t.n){for(unsigned k=1;k<slots;++k)slot[k-1]=slot[k];--slots;}}
  reserve=back+gap-used;size+=whole;++frames;}
 // The notes in the first frame: how many frames, how long the file, and how much silence to leave out (so that songs join without a gap)
 void end(uint64_t moments_of_song){
  if(full)return;
  uint8_t* h=out;header(h,0);const auto w=[&](unsigned o,uint32_t v){for(int i=0;i<4;++i)h[o+unsigned(i)]=uint8_t(v>>(24-8*i));};
  const char* t="Info";for(int i=0;i<4;++i)h[36+i]=uint8_t(t[i]);
  w(40,7);w(44,frames);w(48,uint32_t(size));for(unsigned i=0;i<100;++i)h[52+i]=uint8_t(i*256/100);
  const char* n="MOKI 0.87";for(int i=0;i<9;++i)h[152+i]=uint8_t(n[i]);
  const uint64_t all=uint64_t(frames)*1152;const unsigned d=DELAY;uint64_t p=all>d+moments_of_song?all-d-moments_of_song:0;if(p>4095)p=4095;
  h[152+21]=uint8_t(d>>4);h[152+22]=uint8_t((d&15)<<4|p>>8);h[152+23]=uint8_t(p);}
 static uint32_t frames_for(uint64_t n){return uint32_t((n+DELAY+529+1151)/1152);}
};
}
