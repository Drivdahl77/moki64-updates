// CDs and DVDs (0.84.2): what is on a disc, read only. This file knows the drive's commands and the disc's layout, not the wires: `Drive::packet` sends one
// command (kernel/optical.inc gives it the laptop's SATA port or an old IDE port; tests/disc.cpp gives it a pretend drive).
//   A disc with files (ISO 9660, with the long names of Joliet or Rock Ridge): its folders and files.
//   A music CD: every track is shown as a file, "Track 01.wav": a 44-byte header made up here, then the sound just as it is on the disc.
#pragma once
#include <stdint.h>
#include <stddef.h>
namespace disc{
struct Sense{uint8_t key=0,asc=0,ascq=0;};
struct Entry{char name[128];bool dir=false,audio=false;uint32_t lba=0;uint64_t size=0;uint16_t date=0,time=0;};     // date and time as FAT keeps them
struct Track{uint8_t n=0;bool data=false;uint32_t first=0,end=0;};
constexpr unsigned raw=2352,max_tracks=99;
enum class Kind{None,Files,Music,Both,Blank,Unknown};
struct Drive{
 // Sends a 12-byte command and takes up to `len` bytes from the drive. false: it said no, and `s` tells why (key 0xff: it did not answer at all).
 bool (*packet)(void* ctx,const uint8_t* cdb,uint8_t* to,unsigned len,unsigned ms,Sense& s)=nullptr;void* ctx=nullptr;
 Sense sense{};Kind kind=Kind::None;uint32_t sectors=0;Track track[max_tracks];unsigned tracks=0,songs=0;
 bool files=false,joliet=false,ridge=false,movie=false;unsigned skip=0;uint32_t root=0,root_size=0;char label[33]={};
 // the piece of the disc read last: 2048-byte sectors, or raw music sectors
 static constexpr unsigned window=32768,music_run=13;
 uint8_t buf[window];uint32_t buf_at=0;unsigned buf_n=0;bool buf_music=false;
 static uint32_t be32(const uint8_t*p){return (uint32_t(p[0])<<24)|(uint32_t(p[1])<<16)|(uint32_t(p[2])<<8)|p[3];}
 static uint32_t le32(const uint8_t*p){return p[0]|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
 static void put32(uint8_t*p,uint32_t v){for(unsigned i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
 static char up(char c){return c>='a'&&c<='z'?char(c-32):c;}
 static bool same(const char*a,const char*b){for(;*a&&up(*a)==up(*b);++a,++b);return !*a&&!*b;}
 bool send(const uint8_t* cdb,uint8_t* to,unsigned len,unsigned ms){sense=Sense{};return packet&&packet(ctx,cdb,to,len,ms,sense);}
 // ---- asking the drive ----
 bool ready(){const uint8_t c[12]={0};return send(c,nullptr,0,3000);}
 bool no_disc()const{return sense.key==2&&sense.asc==0x3a;}
 bool changed()const{return sense.key==6;}                      // something happened since the last command (usually: another disc)
 bool tray(bool out){                                           // opens or closes the drawer
  uint8_t c[12]={0x1e};send(c,nullptr,0,3000);                  // the button works again
  uint8_t e[12]={0x1b,0,0,0,uint8_t(out?2:3)};return send(e,nullptr,0,15000);}
 void forget(){kind=Kind::None;tracks=songs=0;files=joliet=ridge=movie=false;buf_n=0;sectors=0;label[0]=0;root=root_size=0;skip=0;}
 // ---- sectors ----
 bool read_data(uint32_t lba,unsigned n,uint8_t* to){
  const uint8_t c[12]={0x28,0,uint8_t(lba>>24),uint8_t(lba>>16),uint8_t(lba>>8),uint8_t(lba),0,uint8_t(n>>8),uint8_t(n),0,0,0};
  for(unsigned t=0;t<3;++t){if(send(c,to,n*2048,20000))return true;if(sense.key==0xff||no_disc()||sense.key==5)return false;}
  return false;}
 bool read_music(uint32_t lba,unsigned n,uint8_t* to){
  const uint8_t c[12]={0xbe,0x04,uint8_t(lba>>24),uint8_t(lba>>16),uint8_t(lba>>8),uint8_t(lba),0,uint8_t(n>>8),uint8_t(n),0x10,0,0};
  for(unsigned t=0;t<3;++t){if(send(c,to,n*raw,20000))return true;if(sense.key==0xff||no_disc()||sense.key==5)return false;}
  return false;}
 // The sector `lba`, out of the piece read last or a new one.
 const uint8_t* sector(uint32_t lba){
  if(buf_n&&!buf_music&&lba>=buf_at&&lba<buf_at+buf_n)return buf+(lba-buf_at)*2048;
  buf_n=0;unsigned n=window/2048;if(sectors&&lba<sectors&&sectors-lba<n)n=sectors-lba;
  if(!read_data(lba,n,buf)){if(n<2||sense.key==0xff||!read_data(lba,1,buf))return nullptr;n=1;}
  buf_at=lba;buf_n=n;buf_music=false;return buf;}
 // ---- what is it? Called when a disc is in and the drive is ready ----
 bool look(){
  forget();uint8_t b[12+max_tracks*8+8];
  {const uint8_t c[12]={0x25};if(send(c,b,8,20000)&&be32(b+4)==2048)sectors=be32(b)+1;}
  uint32_t session=0;
  for(auto& x:b){x=0;}
  {uint8_t c[12]={0x43,0,0,0,0,0,0,uint8_t(sizeof b>>8),uint8_t(sizeof b&255)};
   if(send(c,b,sizeof b,20000)){
    const unsigned len=(unsigned(b[0])<<8|b[1])+2;uint32_t end=0;
    for(unsigned at=4;at+8<=len&&at+8<=sizeof b;at+=8){
     const uint8_t* t=b+at;const uint32_t lba=be32(t+4);
     if(tracks&&!end&&track[tracks-1].end==0)track[tracks-1].end=lba;
     if(t[2]==0xaa){end=lba;break;}
     if(tracks<max_tracks){Track& k=track[tracks++];k.n=t[2];k.data=(t[1]&4)!=0;k.first=lba;k.end=0;}
    }
    if(!end)tracks=0;
    if(end&&(!sectors||end>sectors))sectors=end;
    for(unsigned i=0;i<tracks;++i){Track& k=track[i];if(k.end<k.first)k.end=k.first;
     if(!k.data&&i+1<tracks&&track[i+1].data&&k.end-k.first>11400+75)k.end-=11400;         // files after the music: the gap between the two is not music
     if(!k.data)++songs;}
    for(auto& x:b){x=0;}
    c[2]=1;if(send(c,b,12,10000)&&b[1]>=10)session=be32(b+8);             // where the last part written begins
   }}
  bool data=!tracks;for(unsigned i=0;i<tracks;++i)data|=track[i].data;
  if(data){files=mount(session);if(!files&&session)files=mount(0);}
  kind=files&&songs?Kind::Both:files?Kind::Files:songs?Kind::Music:!tracks&&!sectors?Kind::Blank:Kind::Unknown;
  if(files){Entry e;movie=find(root,root_size,"VIDEO_TS",e)&&e.dir;}
  if(songs){const uint8_t c[12]={0xbb,0,0x05,0x85,0xff,0xff};Sense keep=sense;send(c,nullptr,0,3000);sense=keep;}     // music: 8 times playing speed is plenty, and quieter
  return kind!=Kind::Blank&&kind!=Kind::Unknown;
 }
 bool mount(uint32_t base){
  root=0;joliet=ridge=false;skip=0;
  for(unsigned i=0;i<32;++i){
   const uint8_t* s=sector(base+16+i);if(!s)break;
   if(s[1]!='C'||s[2]!='D'||s[3]!='0'||s[4]!='0'||s[5]!='1')break;
   if(s[0]==255)break;
   const bool j=s[0]==2&&s[88]=='%'&&s[89]=='/'&&(s[90]=='@'||s[90]=='C'||s[90]=='E');
   if((s[0]!=1&&!j)||(s[128]|(s[129]<<8))!=2048)continue;
   if(s[0]==1&&!root){unsigned n=0;for(unsigned k=0;k<32;++k){const char c=char(s[40+k]);label[k]=c>=32&&c<127?c:' ';if(label[k]!=' ')n=k+1;}label[n]=0;}
   if(s[0]==1&&root)continue;
   root=le32(s+158);root_size=le32(s+166);if(j)joliet=true;
  }
  if(!root||!root_size)return false;
  const uint8_t* s=sector(root);if(!s||s[0]<34)return false;
  if(!joliet){const unsigned at=34;if(s[0]>=at+7&&s[at]=='S'&&s[at+1]=='P'&&s[at+4]==0xbe&&s[at+5]==0xef){skip=s[at+6];ridge=true;}}
  return true;
 }
 // ---- folders ----
 static bool good(char c){return c>=32&&c<127&&c!='\\'&&c!='/'&&c!=':'&&c!='*'&&c!='?'&&c!='"'&&c!='<'&&c!='>'&&c!='|';}
 void take_name(const uint8_t* r,Entry& e)const{
  const unsigned len=r[0],nl=r[32];unsigned n=0;
  if(joliet){for(unsigned i=0;i+1<nl&&n<sizeof e.name-1;i+=2){const char c=r[33+i]?'_':char(r[34+i]);e.name[n++]=good(c)||c==';'?c:'_';}}
  else for(unsigned i=0;i<nl&&n<sizeof e.name-1;++i)e.name[n++]=good(char(r[33+i]))?char(r[33+i]):'_';
  e.name[n]=0;
  for(unsigned i=n;i-->1;){if(e.name[i]==';'){n=i;e.name[n]=0;break;}if(e.name[i]<'0'||e.name[i]>'9')break;}              // ";1", the version
  if(!joliet&&n>1&&e.name[n-1]=='.')e.name[--n]=0;
  if(ridge){                                                                                                              // the real name is behind it
   unsigned at=33+nl+(nl&1?0:1)+skip,k=0;char t[sizeof e.name];
   while(at+4<=len&&r[at+2]>=4&&at+r[at+2]<=len){if(r[at]=='N'&&r[at+1]=='M'&&r[at+2]>5&&!(r[at+4]&6))for(unsigned i=5;i<r[at+2]&&k<sizeof t-1;++i)t[k++]=good(char(r[at+i]))?char(r[at+i]):'_';at+=r[at+2];}
   if(k){t[k]=0;for(unsigned i=0;i<=k;++i)e.name[i]=t[i];}
  }
 }
 // fn(entry) for everything in a folder; it returns false to stop. False when the disc could not be read.
 template<class F> bool each(uint32_t lba,uint32_t size,F fn){
  if(size>(4u<<20))size=4u<<20;
  Entry big;bool more=false;
  for(uint32_t at=0;at<size;at+=2048){
   uint8_t s[2048];{const uint8_t* p=sector(lba+at/2048);if(!p)return false;for(unsigned i=0;i<2048;++i)s[i]=p[i];}         // a copy: fn may read elsewhere
   for(unsigned o=0;o+34<=2048;){
    const uint8_t* r=s+o;const unsigned len=r[0];if(!len)break;if(len<34||o+len>2048||33u+r[32]>len)return true;
    o+=len;
    if(r[32]==1&&r[33]<2)continue;                                                                                        // the folder itself, and the one above
    if(r[25]&4)continue;
    Entry e;take_name(r,e);if(!e.name[0])continue;
    e.dir=(r[25]&2)!=0;e.lba=le32(r+2)+r[1];e.size=le32(r+10);
    const unsigned y=r[18]+1900u;if(y>=1980&&r[19]&&r[20]){e.date=uint16_t((y-1980)<<9|unsigned(r[19])<<5|r[20]);e.time=uint16_t(unsigned(r[21])<<11|unsigned(r[22])<<5|r[23]/2);}
    if(more){if(e.lba==big.lba+uint32_t((big.size+2047)/2048)){big.size+=e.size;}e=big;more=false;if(r[25]&0x80){big=e;more=true;continue;}}   // a very big file, in parts
    else if(r[25]&0x80){big=e;more=true;continue;}
    if(!fn(static_cast<const Entry&>(e)))return true;
   }
  }
  return true;
 }
 bool find(uint32_t lba,uint32_t size,const char* name,Entry& out){bool hit=false;each(lba,size,[&](const Entry& e){if(same(e.name,name)){out=e;hit=true;return false;}return true;});return hit;}
 void song(unsigned i,Entry& e)const{                              // the i-th music track (from 0) as a file
  e=Entry{};unsigned k=0;for(unsigned t=0;t<tracks;++t){if(track[t].data)continue;if(k++!=i)continue;
   const char* a="Track ";unsigned n=0;for(;a[n];++n)e.name[n]=a[n];e.name[n++]=char('0'+track[t].n/10%10);e.name[n++]=char('0'+track[t].n%10);const char* w=".wav";for(unsigned j=0;j<5;++j)e.name[n+j]=w[j];
   e.audio=true;e.lba=track[t].first;e.size=44+uint64_t(track[t].end-track[t].first)*raw;return;}
 }
 // "D:\\Folder\\File". An empty path is the top.
 bool resolve(const char* p,Entry& out){
  out=Entry{};out.dir=true;out.lba=root;out.size=root_size;
  if(p[0]&&p[1]==':')p+=2;
  bool top=true;
  for(;;){
   while(*p=='\\'||*p=='/')++p;
   if(!*p)return true;
   char name[128];unsigned n=0;for(;*p&&*p!='\\'&&*p!='/';++p){if(n<sizeof name-1)name[n++]=*p;else return false;}name[n]=0;
   if(!out.dir)return false;
   Entry e;bool hit=false;
   if(top)for(unsigned i=0;i<songs&&!hit;++i){song(i,e);hit=same(e.name,name);}
   if(!hit&&files)hit=find(out.lba,uint32_t(out.size),name,e);
   if(!hit)return false;
   out=e;top=false;
  }
 }
 template<class F> bool list(const char* folder,F fn){
  Entry d;if(!resolve(folder,d)||!d.dir)return false;
  bool top=true;{const char* p=folder;if(p[0]&&p[1]==':')p+=2;while(*p=='\\'||*p=='/')++p;if(*p)top=false;}
  if(top)for(unsigned i=0;i<songs;++i){Entry e;song(i,e);if(!fn(static_cast<const Entry&>(e)))return true;}
  return !files||each(d.lba,uint32_t(d.size),fn);
 }
 // Part of a file. False when the disc could not be read there.
 bool read(const Entry& e,uint64_t off,uint8_t* to,unsigned n){
  if(e.dir||off>e.size||n>e.size-off)return false;
  if(e.audio&&off<44){
   uint8_t h[44]={'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,2,0,0x44,0xac,0,0,0x10,0xb1,2,0,4,0,16,0,'d','a','t','a'};
   put32(h+4,uint32_t(e.size-8));put32(h+40,uint32_t(e.size-44));
   while(n&&off<44){*to++=h[off++];--n;}
  }
  while(n){
   unsigned have;const uint8_t* from;
   if(e.audio){
    const uint64_t at=off-44;const uint32_t lba=e.lba+uint32_t(at/raw);const unsigned in=unsigned(at%raw);
    if(!buf_n||!buf_music||lba<buf_at||lba>=buf_at+buf_n){
     buf_n=0;const uint32_t end=e.lba+uint32_t((e.size-44)/raw);unsigned c=end-lba<music_run?unsigned(end-lba):music_run;
     if(!read_music(lba,c,buf))return false;
     buf_at=lba;buf_n=c;buf_music=true;}
    from=buf+(lba-buf_at)*raw+in;have=(buf_at+buf_n-lba)*raw-in;
   }else{
    const uint32_t lba=e.lba+uint32_t(off/2048);const unsigned in=unsigned(off%2048);if(!sector(lba))return false;
    from=buf+(lba-buf_at)*2048+in;have=(buf_at+buf_n-lba)*2048-in;}
   if(have>n)have=n;
   for(unsigned i=0;i<have;++i)to[i]=from[i];
   to+=have;off+=have;n-=have;
  }
  return true;
 }
};
}
