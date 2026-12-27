// The Player's equalizer (0.100.0): six sliders for what comes out of the speaker. It never touches a song's file.
//
//   the song as it is (raw ring) > low shelf, 4 bells, high shelf > limiter > the ring the sound chip reads
//
// kernel/hda.inc keeps up to three seconds of the song ready, so a slider that only changed what is read from the file
// would be heard seconds late. So the song is kept twice: as it was read, and as it is played. When a slider moves, the part that
// has not been played yet is made again from the first copy, beginning a twentieth of a second ahead of where the chip is,
// with a short crossfade from the old sound to the new. Flat (or switched off) the samples are copied, bit for bit.
//
// The filters are those of Moki Studio (apps/studio/master.hpp): whole numbers only, 8 more bits than the sound has.
// The limiter looks 96 frames ahead; nothing it lets out is louder than `ceiling`, whatever the sliders say.
// tests/player_eq.cpp tests it.
#pragma once
#include <stdint.h>
#include "../apps/studio/master.hpp"

namespace peq{
namespace mfx=studio::mfx;
constexpr int bands=6,most_db=12;
constexpr int centre_hz[bands]={80,200,500,1250,3150,8000};          // what the screen says, and where the meters listen
constexpr int corner_hz[bands]={125,200,500,1250,3150,6000};         // the two outer ones are shelves: they start further in, to have most of their gain at centre_hz
struct Setting{int8_t db[bands];bool on;
 bool flat()const{if(!on)return true;for(int b=0;b<bands;++b)if(db[b])return false;return true;}
 bool operator==(const Setting& o)const{if(on!=o.on)return false;for(int b=0;b<bands;++b)if(db[b]!=o.db[b])return false;return true;}
};
// The six gains and the switch in one number, for call 117: a byte for each band (whole dB, signed), then the switch.
constexpr uint64_t pack(const Setting& s){uint64_t v=s.on?1ull<<48:0;for(int b=0;b<bands;++b)v|=uint64_t(uint8_t(s.db[b]))<<(8*b);return v;}
constexpr Setting unpack(uint64_t v){
 Setting s{};s.on=(v>>48)&1;
 for(int b=0;b<bands;++b){int g=int8_t(uint8_t(v>>(8*b)));if(g>most_db)g=most_db;if(g<-most_db)g=-most_db;s.db[b]=int8_t(g);}
 return s;
}
inline int64_t at_rate(int hz,unsigned rate){return (int64_t(hz)*mfx::fs_rate+rate/2)/rate;}   // master.hpp designs for 48000 a second: the same filter at another speed
inline mfx::Bq filter(int b,int db,unsigned rate){
 const int64_t hz=at_rate(corner_hz[b],rate);if(hz>21600||hz<1)return mfx::Bq{};                // above what this song can hold
 return mfx::design(b==0?mfx::LOWSHELF:b==bands-1?mfx::HIGHSHELF:mfx::PEAK,hz,11,db*10);
}
// What the sliders do at one frequency, in hundredths of a dB (for the tests).
inline int response(const Setting& s,int hz,unsigned rate){
 if(!s.on)return 0;
 int t=0;for(int b=0;b<bands;++b)t+=mfx::bq_db100(filter(b,s.db[b],rate),at_rate(hz,rate));
 return t;
}

constexpr int look=96;                                                // how far the limiter looks ahead, in frames
constexpr int32_t ceiling=32440*256;                                  // -0.09 dB
struct Chain{
 mfx::Bq f[bands];mfx::BqState st[2][bands];
 int32_t dl[look],dr[look];uint32_t need[look],env[look];uint64_t sum;uint32_t lowest,now,back;int at;
 static constexpr uint32_t unity=1u<<30;
 void start(const Setting& s,unsigned rate){
  for(int b=0;b<bands;++b){f[b]=filter(b,s.db[b],rate);st[0][b]=st[1][b]={};}
  for(int i=0;i<look;++i){dl[i]=dr[i]=0;need[i]=env[i]=unity;}
  sum=uint64_t(unity)*look;lowest=now=unity;at=0;
  back=rate?uint32_t((uint64_t(1)<<32)/(uint64_t(rate)/8+1)):0;       // the limiter lets go in about an eighth of a second
 }
 static int16_t to16(int32_t v){v=(v+128)>>8;return int16_t(v>32767?32767:v<-32768?-32768:v);}
 // One frame in, and the one that went in `look`-1 frames ago out.
 void step(int32_t l,int32_t r,int16_t& ol,int16_t& orr){
  l*=256;r*=256;
  for(int b=0;b<bands;++b)if(f[b].active){l=mfx::run(f[b],st[0][b],l);r=mfx::run(f[b],st[1][b],r);}
  const int32_t a=l<0?-l:l,c=r<0?-r:r,peak=a>c?a:c;
  const uint32_t want=peak>ceiling?uint32_t((uint64_t(ceiling)<<30)/uint32_t(peak)):unity,leaving=need[at];
  need[at]=want;dl[at]=l;dr[at]=r;
  if(want<=lowest)lowest=want;                                        // the smallest of the last `look`
  else if(leaving==lowest){lowest=unity;for(int i=0;i<look;++i)if(need[i]<lowest)lowest=need[i];}
  if(lowest<now)now=lowest;else if(now<lowest){now+=uint32_t((uint64_t(unity-now)*back)>>32)+1;if(now>lowest)now=lowest;}
  sum+=now;sum-=env[at];env[at]=now;
  if(++at==look)at=0;
  if(sum==uint64_t(unity)*look){ol=to16(dl[at]);orr=to16(dr[at]);return;}
  const int64_t g=int64_t(sum/look);
  ol=to16(int32_t((int64_t(dl[at])*g)>>30));orr=to16(int32_t((int64_t(dr[at])*g)>>30));
 }
};

// The two rings. `Store` gives them: int16_t* raw(unsigned i), int16_t* out(unsigned i), i below `total`.
// Frames are counted from the start of the song and never wrap; frame n lives at n % total.
template<class Store,unsigned total> struct Rings:Store{
 Setting set{};unsigned rate=48000;
 uint64_t filled=0;                 // raw frames there are
 uint64_t made=0;                   // frames ready to be played (never more than filled)
 uint64_t fed=0;                    // raw frames the chain has eaten
 uint64_t blend_to=0;               // up to here the ring still holds the old sound,
 uint64_t blend_from=0;             // and from here it fades over to the new
 Chain chain;
 // the meters
 mfx::Bq mf[bands];mfx::BqState ms[bands];uint32_t mp[bands];uint64_t heard=0;bool listening=false;
 static constexpr unsigned blend=512;

 void begin(unsigned r){rate=r?r:48000;filled=made=fed=blend_to=blend_from=heard=0;listening=false;if(!set.flat())chain.start(set,rate);}
 int16_t* next_raw(){return Store::raw(unsigned(filled%total));}      // write a frame here, then ++filled
 // Which frame is at place `place` of the ring now (the chip is reading there).
 uint64_t playing(unsigned place)const{
  const unsigned end=unsigned(filled%total);unsigned behind=(end+total-place%total)%total;if(!behind)behind=total;
  return filled>behind?filled-behind:0;
 }
 void put(uint64_t n,int16_t l,int16_t r){
  int16_t* o=Store::out(unsigned(n%total));
  if(n<blend_to&&n<blend_from+blend){
   const int32_t k=int32_t(n-blend_from);
   l=int16_t((int32_t(o[0])*(int32_t(blend)-k)+int32_t(l)*k)/int32_t(blend));r=int16_t((int32_t(o[1])*(int32_t(blend)-k)+int32_t(r)*k)/int32_t(blend));
  }
  o[0]=l;o[1]=r;
 }
 // Makes up to `most` more frames ready.
 void make(unsigned most){
  if(set.flat()){
   for(;most&&made<filled;--most,++made){const int16_t* q=Store::raw(unsigned(made%total));put(made,q[0],q[1]);}
   return;
  }
  for(;most&&fed<filled;--most){
   const int16_t* q=Store::raw(unsigned(fed%total));int16_t l,r;chain.step(q[0],q[1],l,r);++fed;
   if(fed>=uint64_t(look)&&fed-look>=made){put(fed-look,l,r);made=fed-look+1;}
  }
 }
 // New sliders. `place`: where the chip is reading, `running`: there is a song in the rings.
 void change(const Setting& s,bool running,unsigned place,unsigned most){
  if(s==set)return;
  const bool same_sound=s.flat()&&set.flat();set=s;
  if(!running||same_sound)return;
  const uint64_t oldest=filled>total?filled-total:0;
  uint64_t from=playing(place)+rate/20;
  if(from<made){blend_from=from;blend_to=made;made=from;}else blend_to=0;
  if(!set.flat()){
   uint64_t warm=made>4096?made-4096:0;if(warm<oldest)warm=oldest;     // the filters get going on what was played just before
   chain.start(set,rate);fed=warm;
   most+=unsigned(made-warm);
  }
  make(most);
 }
 // How loud each of the six parts was since the last look, in half dB from -66 dB (0) to 0 dB (132); a byte each.
 uint64_t meters(bool running,unsigned place){
  if(!running){listening=false;return 0;}
  const uint64_t now=playing(place);
  if(!listening||now<heard||now-heard>rate/2){
   for(int b=0;b<bands;++b){const int64_t hz=at_rate(centre_hz[b],rate);mf[b]=hz>21600?mfx::Bq{}:mfx::design(mfx::BANDPASS,hz,11);ms[b]={};mp[b]=0;}
   listening=true;heard=now>rate/10?now-rate/10:0;
  }
  for(;heard<now;++heard){
   const int16_t* o=Store::out(unsigned(heard%total));const int32_t x=(int32_t(o[0])+o[1])*128;
   for(int b=0;b<bands;++b)if(mf[b].active){int32_t y=mfx::run(mf[b],ms[b],x);if(y<0)y=-y;if(uint32_t(y)>mp[b])mp[b]=uint32_t(y);}
  }
  uint64_t v=0;
  for(int b=0;b<bands;++b){
   int h=0;if(mp[b]>=8){h=132+int(int64_t(mfx::log2q16(mp[b])-mfx::log2q16(uint64_t(32767)<<8))*12041/(65536*1000));if(h<0)h=0;if(h>132)h=132;}
   v|=uint64_t(h)<<(8*b);mp[b]=0;
  }
  return v;
 }
};
}
