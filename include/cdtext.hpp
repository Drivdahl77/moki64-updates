// The writing on a music CD (0.111.0), "CD-Text": the album's name, and each song's title, artist and songwriter, as car radios and CD players show them.
// Pure logic, written from the published description (MMC-3 annex J and the notes of GNU libcdio). It is not on the disc's songs but in front of them, in the
// lead-in: pieces ("packs") of 18 bytes, 12 of them text, over and over until the first song begins. include/burn.hpp puts them there.
// How long a song is does not go in here: every music CD has that in its own table, and every player shows it.
#pragma once
#include <stdint.h>
namespace cdtext{
constexpr unsigned songs=99,room=64,most=250;                          // letters in one text (with the 0 behind it); packs of text that fit
enum What{Title,Artist,Writer,Whats};
struct Text{
 char disc[Whats][room];char note[room];char song[songs][Whats][room];
 uint8_t pack[(most+3)*18];unsigned packs=0;                             // ready to be written, after build()
 void clear(){for(auto& a:disc)for(char& c:a)c=0;for(char& c:note)c=0;for(auto& s:song)for(auto& a:s)for(char& c:a)c=0;packs=0;}
 // What goes on the disc for a song. No artist or songwriter of its own: the album's.
 const char* of(unsigned s,unsigned w)const{return song[s][w][0]||w==Title?song[s][w]:disc[w];}
 bool any(unsigned n)const{for(const auto& a:disc)if(a[0])return true;if(note[0])return true;for(unsigned s=0;s<n&&s<songs;++s)for(const auto& a:song[s])if(a[0])return true;return false;}
 static uint16_t crc(const uint8_t* p,unsigned n){uint16_t c=0;while(n--){c^=uint16_t(*p++<<8);for(int k=0;k<8;++k)c=uint16_t(c&0x8000?(c<<1)^0x1021:c<<1);}return uint16_t(~c);}
 static bool same(const char* a,const char* b){while(*a&&*a==*b)++a,++b;return *a==*b;}
 // The packs for a disc with n songs. False: it is too much text for a disc.
 bool build(unsigned n){return n&&n<=songs&&(make(n,false)||make(n,true));}
 bool make(unsigned n,bool shorter){                                     // shorter: "the same as the song before" is one letter (a tab). Not all players know it, so only when there is no other way
  packs=0;uint8_t count[16]={};
  for(unsigned w=0;w<=Whats;++w){
   bool used=false;const auto text=[&](unsigned t){return w==Whats?(t?"":note):t?of(t-1,w):disc[w];};
   for(unsigned t=0;t<=n&&!used;++t)used=text(t)[0];
   if(!used)continue;
   const uint8_t kind=uint8_t(w==Whats?0x85:0x80+w);unsigned in=12;uint8_t* p=nullptr;
   for(unsigned t=0;t<=n;++t){                                           // 0: the disc itself. A kind that is used at all is there for every song, if only as an empty text
    const char* s=text(t);if(shorter&&t>1&&s[0]&&s[1]&&same(s,text(t-1)))s="\t";
    for(unsigned i=0;;++i){
     if(in==12){if(packs>=most)return packs=0,false;p=pack+18*packs;p[0]=kind;p[1]=uint8_t(t);p[2]=uint8_t(packs++);p[3]=uint8_t(i<15?i:15);for(unsigned k=4;k<18;++k)p[k]=0;in=0;++count[kind-0x80];}
     p[4+in++]=uint8_t(s[i]);if(!s[i])break;}}}
  if(!packs)return false;
  count[15]=3;uint8_t about[36]={0,1,uint8_t(n),0};for(unsigned i=0;i<16;++i)about[4+i]=count[i];about[20]=uint8_t(packs+2);about[28]=9;                    // Latin letters, songs 1 to n, the last pack's number, English
  for(unsigned k=0;k<3;++k){uint8_t* p=pack+18*packs;p[0]=0x8f;p[1]=uint8_t(k);p[2]=uint8_t(packs++);p[3]=0;for(unsigned i=0;i<12;++i)p[4+i]=about[12*k+i];}
  for(unsigned k=0;k<packs;++k){uint8_t* p=pack+18*k;const uint16_t c=crc(p,16);p[16]=uint8_t(c>>8);p[17]=uint8_t(c);}
  return true;}
 // The i-th sector of the lead-in: four packs, six bits to a byte
 void sector(uint32_t i,uint8_t* to)const{
  uint8_t b[72];for(unsigned k=0;k<4;++k){const uint8_t* p=pack+18*((uint64_t(i)*4+k)%packs);for(unsigned q=0;q<18;++q)b[18*k+q]=p[q];}
  for(unsigned k=0;k<24;++k){const uint32_t v=uint32_t(b[3*k])<<16|uint32_t(b[3*k+1])<<8|b[3*k+2];for(unsigned q=0;q<4;++q)to[4*k+q]=uint8_t(v>>(18-6*q)&63);}}
 // Is that what the drive reads from the disc? (n bytes of packs)
 bool matches(const uint8_t* p,unsigned n)const{if(n<packs*18)return false;for(unsigned i=0;i<packs*18;++i)if(i%18<16&&p[i]!=pack[i])return false;return true;}     // some drives leave the check numbers out
};
// A title made from a file's name: "C:\\MUSIC\\01 - Bartenders_Blues master.wav" is "Bartenders Blues"
inline void from_name(const char* path,char* out){
 const auto low=[](char c){return c>='A'&&c<='Z'?char(c+32):c;};
 const char* s=path;for(const char* p=path;*p;++p)if((*p=='\\'||*p=='/'||*p==':')&&p[1])s=p+1;
 unsigned n=0;while(s[n])++n;
 for(unsigned i=n;i-->1&&n-i<=5;)if(s[i]=='.'){n=i;break;}
 const auto ends=[&](const char* e){unsigned l=0;while(e[l])++l;if(n<=l)return false;for(unsigned i=0;i<l;++i)if(low(s[n-l+i])!=e[i])return false;n-=l;return true;};
 if(n>4&&s[n-1]==')'){unsigned i=n-1;while(i&&s[i-1]>='0'&&s[i-1]<='9')--i;if(i<n-1&&i>1&&s[i-1]=='('&&s[i-2]==' ')n=i-2;}                          // " (2)", MOKI's own numbering
 if(!ends(" 24-bit"))ends(" 32-bit");
 if(!ends(" master"))ends("_master");
 unsigned d=0;while(d<2&&s[d]>='0'&&s[d]<='9')++d;                       // a number in front, but only with a mark behind it: "99 Bottles" stays
 if(d){unsigned k=d;while(k<n&&(s[k]==' '||s[k]=='_'))++k;const bool mark=k<n&&(s[k]=='-'||s[k]=='.');if(mark||(d==2&&s[0]=='0'&&k>d)){if(mark)++k;while(k<n&&(s[k]==' '||s[k]=='_'))++k;if(k<n){s+=k;n-=k;}}}
 unsigned o=0;for(unsigned i=0;i<n&&o+1<room;++i){const char c=s[i]=='_'?' ':s[i];out[o++]=c>=32&&c<127?c:'?';}
 while(o&&out[o-1]==' '){--o;}out[o]=0;}
}
