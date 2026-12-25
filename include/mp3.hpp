// MP3 songs (0.86.0). An open MP3 looks like a .wav file from outside: 44 bytes of header made up here, then its sound, 16 bits, at any place asked for.
// So the Player, PLAY and the CD burner need not know the difference. include/mp3_core.hpp decodes; this file finds the pieces ("frames") in the file,
// counts them, takes away the silence that the MP3 maker added (LAME's note says how much) and starts a little earlier after a jump.
#pragma once
#include "mp3_core.hpp"
namespace mp3{
struct Song{
 bool (*get)(void* ctx,uint64_t at,uint8_t* to,unsigned n)=nullptr;void* ctx=nullptr;
 uint64_t file=0,first=0,skip=0,total=0;                               // bytes in the file, where the sound begins, moments left out at the beginning, moments to hear
 unsigned rate=0,channels=0,each=0,stride=1,marks=0;uint32_t frames=0;uint8_t head[4]={};
 uint32_t mark[4096];                                                  // where every stride-th frame is
 uint8_t win[32768];uint64_t win_at=0;unsigned win_n=0;bool bad=false;
 int64_t have=-1;uint32_t next=0;uint64_t next_at=0;                    // the frame in pcm; the frame that the decoder expects next, and its place
 mp3core::mp3dec_t dec;mp3core::mp3dec_scratch_t work;int16_t pcm[2304];
 const uint8_t* bytes(uint64_t at,unsigned n){                         // nullptr: past the end, or it cannot be read
  if(at+n>file)return nullptr;
  if(!win_n||at<win_at||at+n>win_at+win_n){
   win_at=at&~511ull;const uint64_t k=file-win_at;win_n=k<sizeof win?unsigned(k):unsigned(sizeof win);
   if(!get(ctx,win_at,win,win_n)){win_n=0;bad=true;return nullptr;}
  }
  return win+(at-win_at);}
 static unsigned length_of(const uint8_t* h){return unsigned(mp3core::hdr_frame_bytes(h,0)+mp3core::hdr_padding(h));}
 static bool good(const uint8_t* h){return mp3core::hdr_valid(h)&&((h[1]>>1)&3)==1&&(h[2]&0xf0);}      // Layer III, and it says how long it is
 // The frame at or after `at`: its place and length. At a damaged place it looks for the next one that is followed by another.
 bool frame(uint64_t& at,unsigned& len){
  for(uint64_t end=at+(first?262144:1048576);at<end;++at){
   const uint8_t* h=bytes(at,4);if(!h)return false;
   if(!good(h)||(first&&!mp3core::hdr_compare(head,h)))continue;
   len=length_of(h);
   if(at+len>file){if(first)return false;continue;}
   if(first&&at==expect)return true;
   uint8_t keep[4]={h[0],h[1],h[2],h[3]};uint64_t p=at;bool ok=true;     // something that only looks like one? Three more must follow, or the end
   for(int i=0;i<3&&ok;++i){const uint8_t* q=bytes(p,4);if(!q)return false;p+=length_of(q);if(p+4>file){ok=p<=file&&(i||first);break;}q=bytes(p,4);if(!q)return false;ok=(good(q)&&mp3core::hdr_compare(keep,q))||(i&&q[0]=='T'&&q[1]=='A'&&q[2]=='G');if(ok&&q[0]=='T')break;}
   if(ok)return true;
  }
  return false;}
 uint64_t expect=0;
 static uint32_t be32(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
 const char* open(uint64_t size){
  file=size;first=skip=total=0;rate=channels=each=0;stride=1;marks=0;frames=0;win_n=0;bad=false;have=-1;next=0;expect=0;
  if(size>0xfffffff0ull)return "is too big";
  uint64_t at=0;
  for(int i=0;i<8;++i){const uint8_t* h=bytes(at,10);if(!h||h[0]!='I'||h[1]!='D'||h[2]!='3'||((h[6]|h[7]|h[8]|h[9])&128))break;at+=10+(uint64_t(h[6])<<21|uint64_t(h[7])<<14|uint64_t(h[8])<<7|h[9])+(h[5]&16?10:0);}      // title, pictures
  unsigned len;if(!frame(at,len))return bad?"could not be read":"is not an MP3 song";
  const uint8_t* h=bytes(at,len);if(!h)return "could not be read";
  for(int i=0;i<4;++i)head[i]=h[i];
  rate=mp3core::hdr_sample_rate_hz(h);each=mp3core::hdr_frame_samples(h);channels=(h[3]>>6)==3?1:2;
  // a first frame without sound, only with notes?
  const bool one=h[1]&8;const unsigned x=4+(one?(channels==1?17:32):(channels==1?9:17));uint64_t from=at;unsigned cut=0,pad=0;
  const auto is=[&](unsigned o,const char* s){return o+4<=len&&h[o]==uint8_t(s[0])&&h[o+1]==uint8_t(s[1])&&h[o+2]==uint8_t(s[2])&&h[o+3]==uint8_t(s[3]);};
  if((is(x,"Xing")||is(x,"Info"))&&x+8<=len){
   const uint32_t f=be32(h+x+4);const unsigned o=x+8+(f&1?4:0)+(f&2?4:0)+(f&4?100:0)+(f&8?4:0);
   if(o+24<=len&&(is(o,"LAME")||is(o,"Lavc")||is(o,"Lavf")||is(o,"L3.9")||is(o,"MOKI"))){cut=(unsigned(h[o+21])<<4|h[o+22]>>4)+529;pad=(unsigned(h[o+22]&15)<<8|h[o+23]);}
   from=at+len;
  }else if(is(36,"VBRI"))from=at+len;
  first=at=expect=from;
  while(at+4<=file){
   if(!frame(at,len)){if(bad)return "could not be read";break;}
   if(frames%stride==0){if(marks==4096){for(unsigned i=0;i<2048;++i)mark[i]=mark[2*i];marks=2048;stride*=2;}if(frames%stride==0)mark[marks++]=uint32_t(at);}
   ++frames;at+=len;expect=at;
  }
  if(!frames)return "has no sound in it";
  total=uint64_t(frames)*each;
  if(cut<total)skip=cut;
  total-=skip;if(pad>529&&pad-529<total)total-=pad-529;
  if(total*channels*2>0xffffff00ull)return "is too long";
  return nullptr;}
 bool decode(uint32_t k){
  if(have==int64_t(k))return true;
  if(have<0||k!=next){                                                  // a jump: some frames earlier, because a frame may use what earlier ones left over
   const uint32_t s=k>30?k-30:0,m=s/stride;next=m*stride;next_at=mark[m];expect=next_at;
   while(next<s){unsigned len;if(!frame(next_at,len))return false;next_at+=len;expect=next_at;++next;}
   __builtin_memset(&dec,0,sizeof dec);
  }
  while(next<=k){
   unsigned len;expect=next_at;if(!frame(next_at,len))return false;
   const uint8_t* h=bytes(next_at,len);if(!h)return false;
   if(!mp3core::L3_frame(&dec,&work,h,int(len),pcm))for(auto& x:pcm)x=0;
   else{const bool mono=(h[3]>>6)==3;
    if(mono&&channels==2)for(unsigned i=each;i-->0;)pcm[2*i]=pcm[2*i+1]=pcm[i];
    else if(!mono&&channels==1)for(unsigned i=0;i<each;++i)pcm[i]=int16_t((int(pcm[2*i])+pcm[2*i+1])/2);}
   next_at+=len;have=next++;
  }
  return true;}
 // ---- as a .wav file ----
 uint64_t size()const{return 44+total*channels*2;}
 bool read(uint64_t off,uint8_t* to,unsigned n){
  if(off+n>size())return false;
  if(off<44){
   uint8_t h[44]={'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,uint8_t(channels),0,0,0,0,0,0,0,0,0,uint8_t(channels*2),0,16,0,'d','a','t','a',0,0,0,0};
   const auto put=[&](unsigned o,uint32_t v){for(unsigned i=0;i<4;++i)h[o+i]=uint8_t(v>>(8*i));};
   put(4,uint32_t(size()-8));put(24,rate);put(28,rate*channels*2);put(40,uint32_t(size()-44));
   while(n&&off<44){*to++=h[off++];--n;}
  }
  const unsigned unit=channels*2;
  while(n){
   const uint64_t at=(off-44)+skip*unit;const uint32_t k=uint32_t(at/(each*unit));const unsigned in=unsigned(at%(each*unit));
   if(!decode(k)){have=-1;return false;}
   unsigned m=each*unit-in;if(m>n)m=n;
   __builtin_memcpy(to,reinterpret_cast<const uint8_t*>(pcm)+in,m);to+=m;off+=m;n-=m;
  }
  return true;}
};
}
