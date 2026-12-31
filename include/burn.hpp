// Writing CDs (0.85.0): music CDs from .wav songs, and discs with files. Pure logic: the drive's commands go through disc::Drive (and `out` for the ones that
// carry data to it), files come from three callbacks. kernel/optical.inc connects it; tests/burn.cpp has a strict pretend burner.
// Everything is done in small steps, so that the screen lives on. Track at once, one session, closed at the end. The drive is told to pause its laser when data
// comes too slowly instead of ruining the disc.
// 0.111.0: a music CD with titles (include/cdtext.hpp) goes another way, "session at once": the drive gets the plan of the whole disc first (a cue sheet), then the
// lead-in with the titles in it, then every song with its two seconds of silence, without a stop. Drives differ in what they want to hear: four ways are tried, and
// as long as the drive says no to all of them nothing has been written.
#pragma once
#include "disc.hpp"
#include "cdtext.hpp"
namespace burn{
constexpr unsigned max_items=4000,max_songs=99,max_roots=64,music_run=13,file_run=16;
inline void copy(char* d,const char* s,unsigned cap){unsigned i=0;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;}
inline unsigned length(const char* s){unsigned n=0;while(s[n])++n;return n;}
struct Files{                                                         // where the songs and files come from: one is open at a time
 bool (*open)(const char* path,uint64_t& size)=nullptr;bool (*read)(uint64_t at,uint8_t* to,unsigned n)=nullptr;void (*close)()=nullptr;};

// The curve for changing how many moments a second a song has: a sine over its angle, faded out by a Kaiser window. The compiler works it out (the kernel has only whole numbers).
struct Curve{
 static constexpr int side=32,fineness=256;                             // so many moments to each side; known at so many places between two
 int32_t at[side*fineness+2]{};
 consteval Curve(){
  constexpr double pi=3.14159265358979323846,beta=9.0;double top=1;{double t=1;for(int k=1;k<40;++k){t*=beta*beta/4/(double(k)*k);top+=t;}}
  for(int i=0;i<side*fineness;++i){
   const double u=double(i)/fineness,w=u/side,q=beta*beta/4*(1-w*w);double fade=1,t=1;for(int k=1;k<30;++k){t*=q/(double(k)*k);fade+=t;}
   double a=double(i%fineness)/fineness;if(a>0.5)a=1-a;a*=pi;double sine=0;t=a;for(int k=1;k<20;k+=2){sine+=t;t*=-a*a/((k+1)*(k+2));}if(i/fineness&1)sine=-sine;
   const double v=(i?sine/(pi*u):1.0)*fade/top*16777216.0;at[i]=int32_t(v<0?v-0.5:v+0.5);}}};
inline constexpr Curve curve{};
// ---- a song, whatever its .wav looks like, as the sound of a music CD: 44100 times a second, two sides, 16 bits ----
struct Song{
 unsigned want=0;                                                       // 0.88.0: mastering keeps a song of 48000 a second as it is. 0 means 44100: the kernel runs no constructors,
 unsigned goal()const{return want?want:44100;}                           // so what a global starts with must be zeros (0.88.0 had 44100 here, got 0, and called every song empty)
 unsigned rate=0,channels=0,bits=0,frame=0;bool flt=false;uint64_t data=0,frames=0,out=0;
 bool fine=false;                                                       // 0.89.0: mastering takes everything the file has: 24 bits (a float song also what is over full scale)
 uint8_t buf[24576];uint64_t buf_at=0;unsigned buf_n=0;bool bad=false;const Files* f=nullptr;
 static uint32_t l32(const uint8_t*p){return disc::Drive::le32(p);}static unsigned l16(const uint8_t*p){return p[0]|(unsigned(p[1])<<8);}
 const char* open(const Files& from,uint64_t size){
  f=&from;buf_n=0;ready_n=0;bad=false;rate=0;uint8_t h[48];
  if(size<44||!f->read(0,h,12)||h[0]!='R'||h[1]!='I'||h[2]!='F'||h[3]!='F'||h[8]!='W'||h[9]!='A'||h[10]!='V'||h[11]!='E')return "is not a .wav song";
  uint64_t at=12;
  for(unsigned guard=0;guard<64&&at+8<=size;++guard){
   uint8_t c[8];if(!f->read(at,c,8))return "could not be read";
   uint64_t len=l32(c+4);
   if(c[0]=='f'&&c[1]=='m'&&c[2]=='t'){
    if(len<16||at+8+(len<40?len:40)>size||!f->read(at+8,h,len<40?unsigned(len):40))return "has a damaged beginning";
    unsigned tag=l16(h);if(tag==0xfffe&&len>=26)tag=l16(h+24);
    if(tag!=1&&tag!=3)return "is packed in a way MOKI does not know";
    flt=tag==3;channels=l16(h+2);rate=l32(h+4);bits=l16(h+14);
   }else if(c[0]=='d'&&c[1]=='a'&&c[2]=='t'&&c[3]=='a'){
    if(!rate||rate<4000||rate>200000||!channels||channels>8||(flt?bits!=32:(bits!=8&&bits!=16&&bits!=24&&bits!=32)))return "is packed in a way MOKI does not know";
    data=at+8;if(!len||data+len>size)len=size-data;
    frame=channels*bits/8;frames=len/frame;out=frames*goal()/rate;return out?nullptr:"is empty";
   }
   at+=8+len+(len&1);
  }
  return "has no sound in it";
 }
 uint32_t sectors()const{const uint64_t n=(out+587)/588;return n<300?300:uint32_t(n);}          // a track is at least four seconds: the rest is silence
 int one(const uint8_t* p)const{                                       // one value as 16 bits
  if(flt){const uint32_t v=l32(p);const int e=int((v>>23)&255)-127;int64_t m=(v&0x7fffff)|0x800000;if(e>=0)m=32767;else if(e<-16)m=0;else m=(m<<15)>>(23-e);if(m>32767)m=32767;return v>>31?-int(m):int(m);}
  if(bits==8)return (int(p[0])-128)*256;
  return int16_t(l16(p+bits/8-2));
 }
 static constexpr int fine_most=1<<27;                                  // 16 times full scale, the room of the mastering chain
 int one24(const uint8_t* p)const{                                     // one value as 24 bits
  if(flt){const uint32_t v=l32(p);const int e=int((v>>23)&255)-127;const int64_t m=(v&0x7fffff)|0x800000;int64_t y=0;
   if(e>=4)y=e==128&&(v&0x7fffff)?0:fine_most;else if(e>=0)y=m<<e;else if(e>=-24)y=(m+(int64_t(1)<<(-e-1)))>>-e;
   return v>>31?-int(y):int(y);}
  if(bits==8)return (int(p[0])-128)*65536;
  if(bits==16)return int(int16_t(l16(p)))*256;
  return int32_t(uint32_t(p[bits/8-1])<<24|uint32_t(p[bits/8-2])<<16|uint32_t(p[bits/8-3])<<8)>>8;
 }
 void at(int64_t i,int& l,int& r,bool deep){                           // the i-th moment of the song; deep: as 24 bits
  if(i<0)i=0;
  if(uint64_t(i)>=frames)i=int64_t(frames)-1;
  if(!buf_n||uint64_t(i)<buf_at||uint64_t(i)>=buf_at+buf_n){
   buf_at=uint64_t(i)>320?uint64_t(i)-320:0;uint64_t n=sizeof buf/frame;if(n>frames-buf_at)n=frames-buf_at;buf_n=unsigned(n);
   if(!f->read(data+buf_at*frame,buf,buf_n*frame)){bad=true;for(auto& x:buf)x=0;}
  }
  const uint8_t* p=buf+(uint64_t(i)-buf_at)*frame;if(deep){l=one24(p);r=channels>1?one24(p+bits/8):l;return;}l=one(p);r=channels>1?one(p+bits/8):l;
 }
 // Another number of moments a second (0.89.1; before, a curve through four points, which dulled the treble): each moment is worked out from the 64 around it
 // (more when the file is much finer than a CD). Up to 20000 Hz nothing changes, and what a CD cannot hold is taken out instead of folding back as noise.
 static constexpr int side=Curve::side,fineness=Curve::fineness;                             // so many moments to each side; the curve is known at so many places between two
 int32_t ready[2][1024];int64_t ready_at=0;unsigned ready_n=0;          // the moments around the last place, unpacked: each is needed 64 times or more
 void change(uint64_t pos,int& l,int& r){                              // pos: the place in the file, in parts of 1/goal()
  const int32_t* c=curve.at;const unsigned g=goal(),most=rate>g?rate:g;const int64_t i=int64_t(pos/g);const int reach=int((uint64_t(side)*most+g-1)/g);
  const int64_t step=int64_t((uint64_t(g)<<36)/most);int64_t d=-int64_t(((pos%g)<<36)/most)-step*(reach-1),sl=0,sr=0;                // how far away, in 1/2^36 of one
  const int64_t first=i-reach+1;if(!ready_n||first<ready_at||i+reach>=ready_at+int64_t(ready_n)){ready_at=first;ready_n=1024;for(unsigned k=0;k<1024;++k){int a,b;at(first+k,a,b,true);ready[0][k]=a;ready[1][k]=b;}}
  const int32_t *a=ready[0]+(first-ready_at),*b=ready[1]+(first-ready_at);
  for(int j=0;j<2*reach;++j,d+=step){
   const uint64_t x=uint64_t(d<0?-d:d);const unsigned k=unsigned(x>>28);if(k>=unsigned(side*fineness))continue;
   const int64_t h=c[k]+((int64_t(c[k+1]-c[k])*int64_t(x>>12&65535))>>16);sl+=a[j]*h;sr+=b[j]*h;}
  const auto end=[&](int64_t v){v=(v+(1<<23))>>24;if(rate>g)v=v*int64_t(g)/int64_t(rate);return clamp(fine?v:(v+128)>>8);};
  l=end(sl);r=end(sr);}
 int clamp(int64_t v)const{if(fine)return v>fine_most?fine_most:v<-fine_most?-fine_most:int(v);return v>32767?32767:v<-32768?-32768:int(v);}
 // n moments of finished sound from `from` on; silence after the end
 void make(uint64_t from,unsigned n,uint8_t* to){
  for(unsigned k=0;k<n;++k,to+=4){
   int l=0,r=0;moment(from+k,l,r);
   to[0]=uint8_t(l);to[1]=uint8_t(l>>8);to[2]=uint8_t(r);to[3]=uint8_t(r>>8);
  }
 }
 void make24(uint64_t from,unsigned n,int32_t* to){for(unsigned k=0;k<n;++k,to+=2){int l=0,r=0;moment(from+k,l,r);to[0]=l;to[1]=r;}}   // with `fine` on
 void moment(uint64_t o,int& l,int& r){
   if(o<out){
    if(rate==goal())at(int64_t(o),l,r,fine);
    else change(o*rate,l,r);
   }
 }
};

// ---- a disc with files: ISO 9660 with short names, and Joliet with the long ones ----
struct Item{char name[112];char brief[14];uint8_t len8=0;bool dir=false;int16_t parent=-1,root=-1;uint64_t size=0;uint32_t lba=0,crc=0;
 uint16_t first=0,count=0;uint32_t dir_lba[2]={0,0},dir_size[2]={0,0};uint16_t number[2]={0,0};};
struct Tree{
 Item item[max_items];unsigned items=0;char root[max_roots][512];unsigned roots=0;
 uint16_t order[2][max_items];uint16_t folder[2][max_items];unsigned folders=0;    // 0 short names, 1 long names
 uint32_t table_lba[2][2]={},table_size[2]={0,0},data_lba=0,total=0;uint8_t when[7]={126,1,1,0,0,0,0};char label[17]="MOKI";
 void clear(){items=1;roots=0;item[0]=Item{};item[0].name[0]=0;item[0].brief[0]=0;item[0].dir=true;folders=0;}
 int add(int parent,const char* name,bool dir,uint64_t size,int from_root){
  if(items>=max_items)return -1;
  Item& e=item[items];e=Item{};copy(e.name,name,sizeof e.name);
  const unsigned n=length(name);if(n>64){unsigned dot=n;for(unsigned i=n;i-->0&&n-i<=8;)if(name[i]=='.'){dot=i;break;}const unsigned x=dot<n?n-dot:0;for(unsigned i=0;i<x;++i)e.name[64-x+i]=name[dot+i];e.name[64]=0;}   // the longest Joliet allows
  e.dir=dir;e.size=size;e.parent=int16_t(parent);e.root=int16_t(from_root);
  Item& p=item[parent];if(!p.count)p.first=uint16_t(items);++p.count;
  return int(items++);
 }
 // the file's full name where it is now
 bool source(unsigned i,char* out,unsigned cap)const{
  uint16_t chain[64];unsigned d=0;while(item[i].root<0){if(d==64||item[i].parent<0)return false;chain[d++]=uint16_t(i);i=unsigned(item[i].parent);}
  copy(out,root[item[i].root],cap);unsigned n=length(out);
  while(d){const char* s=item[chain[--d]].name;if(n+length(s)+2>cap)return false;if(n&&out[n-1]!='\\')out[n++]='\\';while(*s)out[n++]=*s++;out[n]=0;}
  return true;
 }
 static int cmp(const char* a,const char* b){while(*a&&*a==*b)++a,++b;return int(uint8_t(*a))-int(uint8_t(*b));}
 const char* name(unsigned i,int w)const{return w?item[i].name:item[i].brief;}
 void sort(uint16_t* o,unsigned n,int w){for(unsigned gap=n/2;gap;gap/=2)for(unsigned i=gap;i<n;++i){const uint16_t v=o[i];unsigned j=i;for(;j>=gap&&cmp(name(o[j-gap],w),name(v,w))>0;j-=gap)o[j]=o[j-gap];o[j]=v;}}
 void shorten(Item& p){                                                // the old short names: 8 letters, a dot, 3 letters, each only once in its folder
  for(unsigned k=0;k<p.count;++k){
   Item& e=item[p.first+k];char base[9],ext[4];unsigned b=0,x=0,dot=length(e.name);if(!e.dir)for(unsigned i=dot;i-->1;)if(e.name[i]=='.'){dot=i;break;}
   const auto ok=[](char c){return c>='a'&&c<='z'?char(c-32):(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'?c:char(0);};
   for(unsigned i=0;i<dot&&b<8;++i)if(char c=ok(e.name[i]))base[b++]=c;
   if(!e.dir)for(unsigned i=dot;e.name[i]&&x<3;++i)if(char c=ok(e.name[i]))ext[x++]=c;
   if(!b)base[b++]='_';
   for(unsigned t=0;;++t){
    unsigned n=b;char num[6];unsigned d=0;for(unsigned v=t;v;v/=10)num[d++]=char('0'+v%10);
    if(n+d>8)n=8-d;
    unsigned o=0;for(unsigned i=0;i<n;++i)e.brief[o++]=base[i];while(d)e.brief[o++]=num[--d];
    e.len8=uint8_t(o);if(x){e.brief[o++]='.';for(unsigned i=0;i<x;++i)e.brief[o++]=ext[i];}
    e.brief[o]=0;bool twice=false;for(unsigned q=0;q<k&&!twice;++q)twice=cmp(item[p.first+q].brief,e.brief)==0;
    if(!twice)break;
   }
  }
 }
 unsigned name_bytes(unsigned i,int w)const{const Item& e=item[i];return w?2*length(e.name):length(e.brief)+(e.dir?0:(e.len8==length(e.brief)?3:2));}
 static unsigned record_bytes(unsigned n){return 33+n+(n&1?0:1);}
 // Every place on the disc. nullptr, or what is wrong.
 const char* layout(){
  for(unsigned i=0;i<items;++i)if(item[i].dir){unsigned d=0;for(int p=int(i);p>0;p=item[p].parent)++d;if(d>7)return "The folders are too deep for a disc: at most 7 inside each other.";shorten(item[i]);}
  for(int w=0;w<2;++w){
   for(unsigned i=0;i<items;++i)order[w][i]=uint16_t(i);
   folders=0;folder[w][folders++]=0;item[0].number[w]=1;
   for(unsigned f=0;f<folders;++f){Item& p=item[folder[w][f]];sort(order[w]+p.first,p.count,w);
    for(unsigned k=0;k<p.count;++k){const uint16_t i=order[w][p.first+k];if(item[i].dir){folder[w][folders++]=i;item[i].number[w]=uint16_t(folders);}}}
   table_size[w]=0;for(unsigned f=0;f<folders;++f){const unsigned i=folder[w][f],n=i?name_bytes(i,w):1;table_size[w]+=8+n+(n&1);}
  }
  uint32_t at=20;
  for(int w=0;w<2;++w)for(int m=0;m<2;++m){table_lba[w][m]=at;at+=(table_size[w]+2047)/2048;}
  for(int w=0;w<2;++w)for(unsigned f=0;f<folders;++f){
   Item& p=item[folder[w][f]];uint32_t s=0,in=68;for(unsigned k=0;k<p.count;++k){const unsigned r=record_bytes(name_bytes(order[w][p.first+k],w));if(in+r>2048){++s;in=0;}in+=r;}
   p.dir_lba[w]=at;p.dir_size[w]=(s+1)*2048;at+=s+1;}
  data_lba=at;
  for(unsigned i=1;i<items;++i)if(!item[i].dir){if(item[i].size>0xffffffffull-2048)return "One of the files is too big for a disc.";item[i].lba=item[i].size?at:0;const uint64_t n=(item[i].size+2047)/2048;if(at+n>0x7fffffff)return "That does not fit on a disc.";at+=uint32_t(n);}
  total=at;return nullptr;
 }
 static void both32(uint8_t*p,uint32_t v){for(unsigned i=0;i<4;++i){p[i]=uint8_t(v>>(8*i));p[7-i]=uint8_t(v>>(8*i));}}
 static void both16(uint8_t*p,unsigned v){p[0]=p[3]=uint8_t(v);p[1]=p[2]=uint8_t(v>>8);}
 void put_name(uint8_t* p,unsigned i,int w)const{
  const Item& e=item[i];if(w){for(unsigned k=0;e.name[k];++k){p[2*k]=0;p[2*k+1]=uint8_t(e.name[k]);}return;}
  unsigned n=0;for(;e.brief[n];++n)p[n]=uint8_t(e.brief[n]);
  if(!e.dir){if(e.len8==n)p[n++]='.';p[n++]=';';p[n]='1';}}
 unsigned record(uint8_t* p,unsigned i,int w,int self)const{             // self: 0 its own name, 1 "this folder", 2 "the folder above"
  const Item& e=item[i];const unsigned n=self?1:name_bytes(i,w),len=record_bytes(n);
  p[0]=uint8_t(len);both32(p+2,e.dir?e.dir_lba[w]:e.lba);both32(p+10,e.dir?e.dir_size[w]:uint32_t(e.size));for(unsigned k=0;k<7;++k)p[18+k]=when[k];
  p[25]=e.dir?2:0;both16(p+28,1);p[32]=uint8_t(n);if(self)p[33]=uint8_t(self-1);else put_name(p+33,i,w);return len;}
 static void text(uint8_t* p,unsigned n,const char* s,int w){for(unsigned i=0;i<n;++i)p[i]=w?(i&1?' ':0):' ';for(unsigned i=0;s[i]&&(w?2*i+1:i)<n;++i)p[w?2*i+1:i]=uint8_t(s[i]);}
 static void stamp(uint8_t* p,const uint8_t* t){const unsigned v[7]={t[0]+1900u,t[1],t[2],t[3],t[4],t[5],0};unsigned o=0;const auto d=[&](unsigned x,unsigned n){for(unsigned i=n;i-->0;){p[o+i]=uint8_t('0'+x%10);x/=10;}o+=n;};d(v[0],4);for(int i=1;i<6;++i)d(v[i],2);d(0,2);p[16]=t[6];}
 // One of the sectors before the files
 void sector(uint32_t lba,uint8_t* b)const{
  for(unsigned i=0;i<2048;++i)b[i]=0;
  if(lba<16||lba==19)return;
  if(lba==18){b[0]=255;b[6]=1;for(unsigned i=0;i<5;++i)b[1+i]=uint8_t("CD001"[i]);return;}
  if(lba<18){const int w=int(lba)-16;
   b[0]=uint8_t(w?2:1);b[6]=1;for(unsigned i=0;i<5;++i)b[1+i]=uint8_t("CD001"[i]);
   text(b+8,32,"",w);text(b+40,32,label,w);both32(b+80,total);if(w){b[88]='%';b[89]='/';b[90]='E';}
   both16(b+120,1);both16(b+124,1);both16(b+128,2048);both32(b+132,table_size[w]);
   for(unsigned i=0;i<4;++i){b[140+i]=uint8_t(table_lba[w][0]>>(8*i));b[151-i]=uint8_t(table_lba[w][1]>>(8*i));}
   record(b+156,0,w,1);text(b+190,128,"",w);text(b+318,128,"",w);text(b+446,128,"MOKI 64",w);text(b+574,128,"MOKI 64",w);text(b+702,111,"",w);if(w){b[738]=0;b[775]=0;b[812]=0;}
   stamp(b+813,when);stamp(b+830,when);for(unsigned i=0;i<16;++i)b[847+i]='0';stamp(b+864,when);b[881]=1;return;}
  for(int w=0;w<2;++w)for(int m=0;m<2;++m){const uint32_t n=(table_size[w]+2047)/2048;if(lba<table_lba[w][m]||lba>=table_lba[w][m]+n)continue;
   const uint32_t lo=(lba-table_lba[w][m])*2048;uint32_t at=0;
   for(unsigned f=0;f<folders;++f){const unsigned i=folder[w][f],k=i?name_bytes(i,w):1,len=8+k+(k&1);
    if(at+len>lo&&at<lo+2048){uint8_t r[256]={};r[0]=uint8_t(k);const uint32_t x=item[i].dir_lba[w];const unsigned p=i?item[item[i].parent].number[w]:1;
     for(unsigned q=0;q<4;++q)r[2+(m?3-q:q)]=uint8_t(x>>(8*q));
    r[6+(m?1:0)]=uint8_t(p);r[6+(m?0:1)]=uint8_t(p>>8);
    if(i)put_name(r+8,i,w);
     for(unsigned q=0;q<len;++q)if(at+q>=lo&&at+q<lo+2048)b[at+q-lo]=r[q];}
    at+=len;}
   return;}
  for(int w=0;w<2;++w)for(unsigned f=0;f<folders;++f){const Item& p=item[folder[w][f]];if(lba<p.dir_lba[w]||lba>=p.dir_lba[w]+p.dir_size[w]/2048)continue;
   uint32_t s=0,in=68;const uint32_t me=lba-p.dir_lba[w];
   if(!me){const unsigned i=folder[w][f];record(b,i,w,1);record(b+34,i?unsigned(p.parent):0,w,2);}
   for(unsigned k=0;k<p.count;++k){const unsigned i=order[w][p.first+k],r=record_bytes(name_bytes(i,w));if(in+r>2048){++s;in=0;}if(s==me)record(b+in,i,w,0);else if(s>me)return;in+=r;}
   return;}
 }
};
inline uint32_t crc(uint32_t c,const uint8_t* p,unsigned n){c=~c;while(n--){c^=*p++;for(int k=0;k<8;++k)c=(c>>1)^(0xedb88320u&(0u-(c&1)));}return ~c;}

// ---- the burner ----
struct Media{bool in=false,cd=false,blank=false,rewritable=false,dvd=false;uint32_t room=0,lead=0;};
enum class State{Idle,Erase,Erasing,Start,Ready,Plan,Lead,Track,Write,Flush,Flushing,CloseTrack,ClosingTrack,Close,Closing,Look,Check,Done,Failed};
struct Job{
 disc::Drive* d=nullptr;bool (*out)(void* ctx,const uint8_t* cdb,const uint8_t* from,unsigned len,unsigned ms,disc::Sense& s)=nullptr;Files files;
 Tree tree;bool music=false,practice=false,erase_first=false,only_erase=false,sound_off=false;
 struct Track{char path[512];uint32_t sectors=0,first=0;};Track track[max_songs];unsigned tracks=0;
 // 0.111.0: titles. The caller fills `text`, calls text.build() and sets `titles`; shown: 1 the drive reads the titles from the finished disc, 0 it does not say, -1 they are not right
 cdtext::Text text;bool titles=false;int shown=0;uint32_t lead=0;unsigned way=0,gap=0;
 bool titled()const{return music&&titles;}
 State state=State::Idle;unsigned now=0;uint32_t next=0,done_in=0,all=0,done=0;uint64_t since=0,poll=0;Song song;bool open=false,checked=false,locked=false,partly=false;
 int file=-1;uint64_t file_at=0;unsigned missing=0;char error[200]={};disc::Sense why;uint8_t buf[32768];
 // 0.86.0: where the time went, in thousandths of a second, and how often the drive had to be asked again because its memory was full (never: MOKI was the slow one)
 uint64_t clock=0,took_write=0,took_end=0,took_check=0,took_erase=0;uint32_t waits=0,written=0;bool running=false;
 void count(uint64_t ms){
  const uint64_t t=running&&ms>clock?ms-clock:0;clock=ms;running=true;
  switch(state){case State::Lead:case State::Write:took_write+=t;break;case State::Erase:case State::Erasing:took_erase+=t;break;case State::Look:case State::Check:took_check+=t;break;default:took_end+=t;}}
 unsigned speed_was()const{return took_write?unsigned((uint64_t(written)*1000/75+took_write/2)/took_write):0;}          // 1 is as fast as music plays
 bool busy()const{return state!=State::Idle&&state!=State::Done&&state!=State::Failed;}
 // ---- what disc is in? ----
 bool media(Media& m){
  m=Media{};uint8_t b[40]={};
  bool ok=false;for(int i=0;i<4&&!ok;++i)ok=d->ready();
  if(!ok)return false;
  m.in=true;
  {const uint8_t c[12]={0x46,0,0,0,0,0,0,0,8};if(d->send(c,b,8,10000)){const unsigned p=unsigned(b[6])<<8|b[7];m.cd=p>=8&&p<=10;m.dvd=p>=0x10;m.rewritable=p==10;}}
  for(auto& x:b){x=0;}
  {const uint8_t c[12]={0x51,0,0,0,0,0,0,0,34};if(!d->send(c,b,34,10000))return true;}
  m.blank=(b[2]&3)==0;if(b[2]&16&&m.cd)m.rewritable=true;
  if(m.blank&&m.cd){m.lead=lead_in(b+17);if(!m.lead){uint8_t a[28]={};const uint8_t c[12]={0x43,2,4,0,0,0,0,0,28};if(d->send(c,a,28,10000))m.lead=lead_in(a+8);}}
  if(m.blank&&m.cd){uint32_t at,room;if(where(at,room))m.room=room;if(!m.room&&b[21]!=0xff&&(b[21]|b[22]|b[23])){const uint32_t s=(uint32_t(b[21])*60+b[22])*75+b[23];m.room=s>150?s-150:0;}}
  return true;
 }
 // How many sectors there are before the songs' own beginning: discs are numbered in minutes, up to 100, and the lead-in begins at about minute 97. 0: this is no such time.
 static uint32_t lead_in(const uint8_t* t){if(t[0]<80||t[0]>99||t[1]>59||t[2]>74)return 0;return 450000-((uint32_t(t[0])*60+t[1])*75+t[2]);}
 // Can the drive write titles? 0 no, 1 yes, -1 it does not say
 int can_title(){uint8_t b[16]={};const uint8_t c[12]={0x46,2,0,0x2e,0,0,0,0,16};if(!d->send(c,b,16,10000)||b[8]||b[9]!=0x2e||b[11]<4)return -1;return b[12]&0x20?1:0;}
 bool where(uint32_t& at,uint32_t& room){                                // where the next track begins, and how much fits
  uint8_t b[36]={};const uint8_t c[12]={0x52,1,0,0,0,0xff,0,0,36};if(!d->send(c,b,36,20000))return false;
  at=disc::Drive::be32(b+12);room=disc::Drive::be32(b+16);return b[7]&1;}
 // ---- starting ----
 void clear(){state=State::Idle;tracks=0;music=practice=erase_first=only_erase=titles=false;shown=0;text.clear();tree.clear();error[0]=0;missing=0;checked=partly=false;}
 const char* add_song(const char* path){
  if(tracks>=max_songs)return "is one too many: a music CD holds 99 songs";
  uint64_t n;if(!files.open(path,n))return "could not be opened";
  const char* e=song.open(files,n);files.close();if(e)return e;
  copy(track[tracks].path,path,sizeof track[0].path);track[tracks++].sectors=song.sectors();return nullptr;}
 uint32_t need()const{if(!music)return tree.total+150;uint32_t n=0;for(unsigned i=0;i<tracks;++i)n+=track[i].sectors+(i?titled()?150:152:0);return n;}      // two seconds between the songs
 void begin(){running=false;took_write=took_end=took_check=took_erase=0;waits=written=0;error[0]=0;done=0;all=music?need():tree.total+150;now=way=gap=0;shown=0;lead=0;checked=partly=false;missing=0;open=false;held=false;tries=0;state=erase_first||only_erase?State::Erase:State::Start;why=disc::Sense{};}
 unsigned percent()const{return state==State::Done?100:all?unsigned(uint64_t(done<all?done:all)*100/all):0;}
 const char* doing()const{switch(state){case State::Erase:case State::Erasing:return "Erasing the disc...";case State::Start:case State::Ready:case State::Plan:case State::Lead:case State::Track:case State::Write:return practice?"Practicing...":"Burning...";case State::Look:case State::Check:return "Checking the disc...";case State::Done:return "Done.";case State::Failed:return "Stopped.";default:return "Finishing...";}}
 bool fail(const char* e){if(open){files.close();open=false;}copy(error,e,sizeof error);why=d->sense;state=State::Failed;lock(false);return false;}
 void lock(bool on){const uint8_t c[12]={0x1e,0,0,0,uint8_t(on)};const disc::Sense keep=d->sense;d->send(c,nullptr,0,5000);d->sense=keep;locked=on;}
 bool settings(){                                                        // how the drive must write: "write parameters", page 5
  uint8_t b[60]={};const uint8_t g[12]={0x5a,0,5,0,0,0,0,0,60};bool had=d->send(g,b,60,10000);unsigned skip=had?(unsigned(b[6])<<8|b[7]):0;if(skip)had=false;       // (a block descriptor should not be there)
  uint8_t m[60]={};if(had&&(b[8]&63)==5)for(unsigned i=8;i<60;++i)m[i]=b[i];
  uint8_t* p=m+8;p[0]=5;p[1]=0x32;
  for(int t=0;t<2;++t){
   p[2]=uint8_t((t?0:0x40)|(practice?0x10:0)|(titled()?2:1));p[3]=music?0:4;p[4]=music?titled()&&(way&1)?3:0:8;p[5]=0;p[7]=0;p[8]=0;p[10]=p[11]=p[12]=p[13]=0;p[14]=0;p[15]=150;
   const uint8_t s[12]={0x55,0x10,0,0,0,0,0,0,60};d->sense=disc::Sense{};if(out(d->ctx,s,m,60,10000,d->sense))return true;if(d->sense.key==6)--t,d->ready();   // something changed: once more
   if(d->sense.key==0xff)return false;
  }
  return false;}
 static void time(uint8_t* p,uint32_t f){p[0]=uint8_t(f/75/60);p[1]=uint8_t(f/75%60);p[2]=uint8_t(f%75);}
 // The plan of the whole disc: the lead-in (41: with titles in it), and for each song where its silence and its sound begin, then the end
 bool plan(){
  unsigned n=0;const auto line=[&](uint8_t song,uint8_t part,uint8_t form,uint32_t at){uint8_t* p=buf+8*n++;p[0]=1;p[1]=song;p[2]=part;p[3]=form;p[4]=0;time(p+5,at);};
  line(0,0,0x41,way==1||way==2?450000-lead:0);uint32_t at=0;
  for(unsigned i=0;i<tracks;++i){track[i].first=at;line(uint8_t(i+1),0,0,at);line(uint8_t(i+1),1,0,at+150);at+=track[i].sectors+150;}
  line(0xaa,1,1,at);
  const uint8_t c[12]={0x5d,0,0,0,0,0,0,uint8_t(8*n>>8),uint8_t(8*n)};
  for(int t=0;t<3;++t){d->sense=disc::Sense{};if(out(d->ctx,c,buf,8*n,30000,d->sense))return true;if(d->sense.key!=6)break;}
  return false;}
 // Sends n pieces of the disc. 1 done, 0 the drive's memory is full: the same again in a moment, -1 it said no
 int write(uint32_t lba,unsigned n,unsigned size,uint64_t ms){
  const uint8_t c[12]={0x2a,0,uint8_t(lba>>24),uint8_t(lba>>16),uint8_t(lba>>8),uint8_t(lba),0,uint8_t(n>>8),uint8_t(n)};
  d->sense=disc::Sense{};if(out(d->ctx,c,buf,n*size,60000,d->sense)||d->sense.key==1){tries=0;return 1;}
  if(d->sense.key==2&&d->sense.asc==4){if(!tries)since=ms;++tries;++waits;if(ms-since<60000)return 0;}
  return -1;}
 void read_titles(){                                                    // the finished disc's titles, as the drive reads them
  for(unsigned i=0;i<4560;++i)buf[i]=0;
  const uint8_t c[12]={0x43,0,5,0,0,0,0,4560>>8,4560&255};if(!d->send(c,buf,4560,20000))return;
  const unsigned n=(unsigned(buf[0])<<8|buf[1])+2;if(n<4+18)return;
  shown=text.matches(buf+4,n-4<4556?n-4:4556)?1:-1;}
 void speed(){const unsigned v=music?2822:4234;const uint8_t c[12]={0xbb,0,0xff,0xff,uint8_t(v>>8),uint8_t(v)};d->send(c,nullptr,0,10000);}       // 16 times for music, 24 for files: careful rather than quick
 // The drive is busy with something long: 1 ready, 0 not yet, -1 it failed or took too long
 int wait(uint64_t ms,uint64_t limit){
  if(ms<poll)return 0;
  poll=ms+500;
  if(d->ready())return 1;
  const auto& s=d->sense;if((s.key==2&&s.asc==4)||s.key==6)return ms-since>limit?-1:0;
  if(s.key==0xff)return ms-since>limit?-1:0;
  return -1;}
 bool next_data(unsigned n){                                             // fills buf with the next n sectors
  if(music){song.make(uint64_t(done_in)*588,n*588,buf);return !song.bad;}
  bool ok=true;
  for(unsigned k=0;k<n;++k){
   uint8_t* b=buf+k*2048;const uint32_t lba=done_in+k;
   if(lba<tree.data_lba){tree.sector(lba,b);continue;}
   for(unsigned i=0;i<2048;++i)b[i]=0;
   if(lba>=tree.total)continue;                                          // a little nothing behind the last file, which old drives want
   while(file<0||lba>=tree.item[file].lba+(tree.item[file].size+2047)/2048||tree.item[file].dir||!tree.item[file].size){
    if(open){files.close();open=false;}
    ++file;if(unsigned(file)>=tree.items)return false;
    if(tree.item[file].dir||!tree.item[file].size)continue;
    if(lba<tree.item[file].lba)return false;
    char p[1024];uint64_t s=0;if(!tree.source(unsigned(file),p,sizeof p)||!files.open(p,s)){ok=false;open=false;}else{open=true;if(s!=tree.item[file].size)ok=false;}
    if(!ok)return false;
   }
   Item& e=tree.item[file];const uint64_t at=uint64_t(lba-e.lba)*2048;const unsigned m=e.size-at<2048?unsigned(e.size-at):2048;
   if(!files.read(at,b,m))return false;
   e.crc=crc(at?e.crc:0,b,m);
  }
  return ok;}
 // One step. ms: a clock in thousandths of a second. True while there is more to do.
 bool step(uint64_t ms){
  count(ms);
  switch(state){
   case State::Idle:case State::Done:case State::Failed:return false;
   case State::Erase:{lock(true);const uint8_t c[12]={0xa1,0x11};bool ok=false;for(int t=0;t<3&&!ok;++t){ok=d->send(c,nullptr,0,60000);if(!ok&&d->sense.key!=6)break;}
    if(!ok)return fail("The disc could not be erased.");
    since=ms;poll=ms+2000;state=State::Erasing;return true;}
   case State::Erasing:{const int r=wait(ms,20*60000);if(r<0)return fail("The disc could not be erased. It may be worn out.");
    if(r&&only_erase){lock(false);state=State::Done;return false;}if(r)state=State::Start;return true;}
   case State::Start:{
    Media m;media(m);if(!m.in)return fail("The disc is gone.");if(!m.cd||!m.blank)return fail("That is not a blank CD.");
    if(m.room&&m.room<all)return fail("It does not all fit on this disc.");
    lock(true);speed();
    if(titled()){lead=m.lead;if(!lead)return fail("The drive does not say where the titles go on this disc. The disc was not touched. Burn it again and choose No titles.");all=need()+lead;now=0;state=State::Ready;return true;}
    if(!settings())return fail(practice?"This drive has no practice mode.":"The drive does not take these settings.");
    now=0;state=State::Track;return true;}
   case State::Ready:{                                                   // all songs are still there and as long as the plan says: once it has begun there is no way back
    if(now==tracks){now=0;state=State::Plan;return true;}
    uint64_t n;const bool ok=files.open(track[now].path,n);const char* e=ok?song.open(files,n):"";if(ok)files.close();
    if(!ok||e||song.sectors()!=track[now].sectors)return fail(ok?"A song was changed meanwhile. The disc was not touched.":"A song is gone from its folder. The disc was not touched.");
    ++now;return true;}
   case State::Plan:{
    if(way==4)return fail("This drive does not take the titles. The disc was not touched. Burn it again and choose No titles.");
    const bool set=settings();if(set){uint32_t at,room;where(at,room);}   // some drives want to be asked, whatever they answer
    if(!set||!plan()){if(d->sense.key==0xff)return fail("The drive does not answer.");++way;return true;}
    done_in=0;tries=0;state=State::Lead;return true;}
   case State::Lead:{
    const unsigned left=lead-done_in;if(!left){now=0;state=State::Track;return true;}
    const unsigned n=left<160?left:160;for(unsigned i=0;i<n;++i)text.sector(done_in+i,buf+96*i);
    const int r=write(uint32_t(-150)-lead+done_in,n,96,ms);if(!r)return true;
    if(r<0){if(!done_in&&d->sense.key==5){++way;state=State::Plan;return true;}return fail(practice?"The practice run went wrong.":"The burn went wrong. The disc is spoiled.");}
    done_in+=n;done+=n;written+=n;return true;}
   case State::Track:{
    if(titled()){                                                        // the plan says where; the silence before the song belongs to it
     uint64_t n;if(!files.open(track[now].path,n))return fail(practice?"A song is gone from its folder.":"A song is gone from its folder. The disc is spoiled.");
     open=true;if(song.open(files,n)||song.sectors()!=track[now].sectors)return fail(practice?"A song was changed meanwhile.":"A song was changed meanwhile. The disc is spoiled.");
     next=track[now].first;gap=150;done_in=0;held=false;state=State::Write;return true;}
    uint32_t room=0;if(!where(next,room)){if(practice&&now)return finish_practice();return fail("The drive does not say where to begin.");}
    done_in=0;file=-1;
    if(music){uint64_t n;if(!files.open(track[now].path,n))return fail(now?"A song is gone from its folder. The disc is spoiled.":"A song is gone from its folder. The disc was not touched.");open=true;if(song.open(files,n)||song.sectors()!=track[now].sectors)return fail(now?"A song was changed meanwhile. The disc is spoiled.":"A song was changed meanwhile. The disc was not touched.");track[now].first=next;}
    else if(next)return fail("The disc is not empty.");
    state=State::Write;return true;}
   case State::Write:{
    if(gap){const unsigned n=gap<music_run?gap:music_run;for(unsigned i=0;i<n*2352;++i)buf[i]=0;const int r=write(next-gap,n,2352,ms);
     if(r<0)return fail(practice?"The practice run went wrong.":"The burn went wrong. The disc is spoiled.");
     if(r){gap-=n;if(now)done+=n;written+=n;}return true;}
    const uint32_t len=music?track[now].sectors:tree.total+150,left=len-done_in;
    if(!left){if(open){files.close();open=false;}state=titled()&&++now<tracks?State::Track:State::Flush;return true;}
    const unsigned run=music?music_run:file_run,n=left<run?unsigned(left):run;
    if(!held){if(!next_data(n))return fail(practice?"A file could not be read.":"A file could not be read or was changed. The disc is spoiled.");held=true;tries=0;}
    const uint32_t lba=next+done_in;const uint8_t c[12]={0x2a,0,uint8_t(lba>>24),uint8_t(lba>>16),uint8_t(lba>>8),uint8_t(lba),0,uint8_t(n>>8),uint8_t(n)};
    d->sense=disc::Sense{};
    if(!out(d->ctx,c,buf,n*(music?2352:2048),60000,d->sense)&&d->sense.key!=1){
     const auto& s=d->sense;
     if(s.key==2&&s.asc==4){if(!tries)since=ms;++tries;++waits;if(ms-since<60000)return true;}                                   // its memory is full: the same piece again in a moment
     if(practice&&now&&s.key==5){held=false;return finish_practice();}
     held=false;return fail(practice?"The practice run went wrong.":s.key==5&&!done?"The drive would not begin. The disc was probably not touched.":"The burn went wrong. The disc is spoiled.");}
    held=false;done_in+=n;done+=n;written+=n;return true;}
   case State::Flush:{const uint8_t c[12]={0x35,2};bool ok=d->send(c,nullptr,0,240000);if(!ok&&d->sense.key==5){const uint8_t e[12]={0x35};ok=d->send(e,nullptr,0,240000);}
    if(!ok&&!(d->sense.key==2&&d->sense.asc==4))return fail(practice?"The practice run went wrong at the end.":"The last part could not be written. The disc is spoiled.");
    since=ms;poll=ms+200;state=State::Flushing;return true;}
   case State::Flushing:{const int r=wait(ms,5*60000);if(r<0)return fail(practice?"The practice run went wrong at the end.":"The last part could not be written. The disc is spoiled.");
    if(r&&titled()){if(practice)return finish_practice();lock(false);since=ms;poll=ms;state=State::Look;return true;}                  // the plan had the end in it: nothing to close
    if(r)state=practice?State::ClosingTrack:State::CloseTrack;
    return true;}
   case State::CloseTrack:{const uint8_t c[12]={0x5b,1,1,0,0,uint8_t(now+1)};if(!d->send(c,nullptr,0,240000)&&d->sense.key!=5&&!(d->sense.key==2&&d->sense.asc==4))return fail("The track could not be finished. The disc is spoiled.");   // 5: writing it out already finished it
    since=ms;poll=ms+200;state=State::ClosingTrack;return true;}
   case State::ClosingTrack:{const int r=wait(ms,5*60000);if(r<0)return fail("The track could not be finished. The disc is spoiled.");if(!r)return true;
    if(music&&++now<tracks){done+=152;state=State::Track;return true;}
    if(practice)return finish_practice();
    state=State::Close;return true;}
   case State::Close:{const uint8_t c[12]={0x5b,1,2};if(!d->send(c,nullptr,0,240000)&&!(d->sense.key==2&&d->sense.asc==4))return fail("The disc could not be closed, so other players will not read it.");since=ms;poll=ms+1000;state=State::Closing;return true;}
   case State::Closing:{const int r=wait(ms,10*60000);if(r<0)return fail("The disc could not be closed, so other players will not read it.");if(r){lock(false);since=ms;poll=ms;state=State::Look;}return true;}
   case State::Look:{                                                    // does it read back? Some drives only notice after the disc was out: then it stays unchecked
    if(ms<poll)return true;
    poll=ms+3000;
    for(int i=0;i<3&&!d->ready();++i){}
    if(d->look()&&(music?d->songs==tracks:d->files)){
     if(music){checked=true;disc::Entry e;unsigned k=0;for(unsigned i=0;i<d->tracks;++i)if(!d->track[i].data){if(d->track[i].first!=track[k].first||d->track[i].end-d->track[i].first<track[k].sectors)checked=false;++k;}if(titled())read_titles();state=State::Done;return false;}
     done=0;all=tree.total;file=0;file_at=0;state=State::Check;return true;}
    if(ms-since>30000){state=State::Done;return false;}
    return true;}
   case State::Check:{
    while(unsigned(file)<tree.items&&(tree.item[file].dir||!tree.item[file].size||file_at>=tree.item[file].size)){++file;file_at=0;}
    if(unsigned(file)>=tree.items){checked=true;state=State::Done;return false;}
    Item& e=tree.item[file];disc::Entry x;x.lba=e.lba;x.size=e.size;const unsigned n=e.size-file_at<sizeof buf?unsigned(e.size-file_at):unsigned(sizeof buf);
    if(!d->read(x,file_at,buf,n))return fail("The disc was burned, but it does not read back right. Try another disc.");
    sum=crc(file_at?sum:0,buf,n);file_at+=n;done=e.lba+uint32_t(file_at/2048);
    if(file_at>=e.size&&sum!=e.crc)return fail("The disc was burned, but a file on it is not right. Try another disc.");
    return true;}
  }
  return false;}
 bool finish_practice(){if(open){files.close();open=false;}partly=music&&now<tracks;lock(false);state=State::Done;return false;}
 bool held=false;unsigned tries=0;uint32_t sum=0;
};
}
