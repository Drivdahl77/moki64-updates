#pragma once
#include <stdint.h>
#include <stddef.h>
namespace fat32 {
inline uint16_t u16(const uint8_t*p){return p[0]|uint16_t(p[1])<<8;}
inline uint32_t u32(const uint8_t*p){return u16(p)|uint32_t(u16(p+2))<<16;}
// write and flush are optional: without write the volume mounts read-only (0.27.0 adds writing).
struct Device {void* context;uint64_t sectors;bool(*read)(void*,uint64_t,void*);bool(*write)(void*,uint64_t,const void*)=nullptr;bool(*flush)(void*)=nullptr;
 // 0.29.5 (optional): `count` sectors in a row with as few disk commands as the disk allows -
 // a whole cluster of a file at a time instead of one 512-byte sector per command.
 bool(*read_run)(void*,uint64_t,unsigned,void*)=nullptr;bool(*write_run)(void*,uint64_t,unsigned,const void*)=nullptr;};
// 0.29.5: one cluster (at most 128 sectors) of a file, for read_run/write_run. Zero at the start
// (the kernel keeps it out of its image) and shared: MOKI 64 does one disk job at a time.
inline uint8_t run_buffer[128*512];
// 0.84.0: the clusters seen on the way along a chain (so that a chain that bites its own tail is noticed), a bit each: enough for 16 million, a
// 64 GB drive with 4 KB clusters. Shared, like run_buffer. seen_top: no bit at or above this byte is set, so only that much is cleared.
constexpr uint32_t clusters_max=16u<<20;
inline uint8_t seen[clusters_max/8+1];inline uint32_t seen_low=0,seen_top=0;
// 0.94.0: cluster and size are 64 bits for exFAT (include/exfat.hpp); valid is only used there.
struct Entry {char name[256],alias[13];uint64_t cluster,size,valid;bool directory;uint8_t attributes;uint16_t created_date,created_time,modified_date,modified_time;};
struct Fs {
 Device dev{};bool mounted=false;const char* error="NO FAT32 EXCHANGE DISK.";
 uint32_t base=0,total=0,fatsize=0,data=0,clusters=0,root=0;
 // 0.96.0: FAT16 and FAT12 too (bits). Their top folder is not made of clusters: it lies in a row in front of them and cannot grow. Here it gets numbers of its
 // own from `fixed_root` on, spc sectors each (the last one maybe fewer), so that everything that walks through a folder works on it as well.
 static constexpr uint32_t fixed_root=0x0f000000;
 unsigned bits=32;uint32_t top_sectors=0;
 bool fixed(uint32_t c)const{return bits!=32&&c>=fixed_root&&uint64_t(c-fixed_root)*spc<top_sectors;}
 unsigned secs(uint32_t c)const{if(!fixed(c))return spc;const uint32_t left=top_sectors-(c-fixed_root)*spc;return left<spc?left:spc;}
 uint64_t clba(uint32_t c)const{return fixed(c)?uint64_t(base)+data-top_sectors+uint64_t(c-fixed_root)*spc:uint64_t(base)+data+uint64_t(c-2)*spc;}
 const char* kind()const{return bits==32?"FAT32":bits==16?"FAT16":"FAT12";}
unsigned reserved=0,spc=0,fats=0,active=0;bool mirrored=true;
 bool writable=false;uint32_t free_count=0xffffffff,next_free=0xffffffff;unsigned info_sector=0;
 // Local time for new and changed entries: FAT date<<16 | FAT time (set by the kernel).
 uint32_t(*stamp)()=nullptr;
 bool fail(const char*s){error=s;return false;}
 bool read(uint64_t n,void*p){return n<dev.sectors&&dev.read(dev.context,n,p)?true:fail("FAT32 READ FAILED OR OUT OF BOUNDS.");}
 bool mount(Device d){dev=d;mounted=false;base=0;uint8_t b[512];if(!read(0,b))return false;
 if(b[510]!=85||b[511]!=170)return fail("UNSUPPORTED DISK SIGNATURE.");
 if(!(b[0]==0xeb||b[0]==0xe9)||u16(b+11)!=512){unsigned matches=0;for(unsigned i=0;i<4;++i){auto p=b+446+16*i;if(p[4]==0xee)return fail("GPT EXCHANGE DISKS ARE NOT SUPPORTED.");if(p[4]==11||p[4]==12){++matches;base=u32(p+8);total=u32(p+12);}}
 if(matches!=1||!base||!total||base>=d.sectors||total>d.sectors-base)return fail("INVALID OR AMBIGUOUS FAT32 PARTITION.");
 if(!read(base,b))return false;
 }else total=uint32_t(d.sectors>0xffffffff?0xffffffff:d.sectors);
 uint32_t declared=u32(b+32);bits=32;top_sectors=0;if(u16(b+22))return mount_small(b);spc=b[13];reserved=u16(b+14);fats=b[16];fatsize=u32(b+36);root=u32(b+44);uint16_t flags=u16(b+40);active=(flags&128)?flags&15:0;mirrored=!(flags&128);
 if(b[510]!=85||b[511]!=170||u16(b+11)!=512||!spc||spc>128||(spc&(spc-1))||reserved<2||fats<1||fats>2||!fatsize||u16(b+17)||u16(b+19)||u16(b+22)||u16(b+42)||!declared||declared>total||active>=fats||(flags&0xff70))return fail("INVALID OR UNSUPPORTED FAT32 BPB.");
 total=declared;uint64_t overhead=uint64_t(reserved)+uint64_t(fats)*fatsize;if(overhead>=total)return fail("FAT32 METADATA OUT OF BOUNDS.");data=uint32_t(overhead);clusters=(total-data)/spc;
 if(clusters<65525||clusters>=clusters_max||uint64_t(fatsize)*128<clusters+2||root<2||root>=clusters+2)return fail("UNSUPPORTED FAT32 CLUSTER GEOMETRY.");
 unsigned info=u16(b+48),backup=u16(b+50);if(info>=reserved||!info|| (backup!=0&&backup!=65535&&backup>=reserved))return fail("INVALID FAT32 RESERVED SECTOR REFERENCES.");
 if(!read(uint64_t(base)+info,b))return false;
 if(u32(b)!=0x41615252||u32(b+484)!=0x61417272||u32(b+508)!=0xaa550000)return fail("INVALID FAT32 FSINFO.");
 uint32_t free=u32(b+488),next=u32(b+492);if(free>clusters)free=0xffffffff;if(next<2||next>=clusters+2)next=0xffffffff;   // 0.84.0: only hints: a wrong one is not used
 info_sector=info;free_count=free;next_free=next;fc_index=0xffffffff;fc_dirty=false;writable=dev.write!=nullptr;
 mounted=true;error=writable?"FAT32 B: MOUNTED.":"FAT32 B: MOUNTED READ-ONLY.";return true;
 }
 bool mount_small(const uint8_t* b){                                      // FAT16 or FAT12: which one it is, only the number of clusters says
 uint32_t declared=u16(b+19);if(!declared)declared=u32(b+32);const unsigned entries=u16(b+17);fatsize=u16(b+22);reserved=u16(b+14);fats=b[16];spc=b[13];active=0;mirrored=true;
 if(b[510]!=85||b[511]!=170||u16(b+11)!=512||!spc||spc>128||(spc&(spc-1))||!reserved||fats<1||fats>2||!entries||(entries&15)||!declared||declared>total)return fail("INVALID OR UNSUPPORTED FAT16 BPB.");
 total=declared;top_sectors=entries/16;const uint64_t overhead=uint64_t(reserved)+uint64_t(fats)*fatsize+top_sectors;if(overhead>=total)return fail("FAT16 METADATA OUT OF BOUNDS.");
 data=uint32_t(overhead);clusters=(total-data)/spc;bits=clusters<4085?12:16;root=fixed_root;
 if(!clusters||clusters>=65525||uint64_t(fatsize)*512*8<uint64_t(clusters+2)*bits)return fail("UNSUPPORTED FAT16 CLUSTER GEOMETRY.");
 info_sector=0;free_count=next_free=0xffffffff;fc_index=0xffffffff;fc_dirty=false;writable=dev.write!=nullptr;
 mounted=true;error=writable?"FAT16 B: MOUNTED.":"FAT16 B: MOUNTED READ-ONLY.";return true;}
 bool next_small(uint32_t c,uint32_t& n){
 if(fixed(c)){n=fixed(c+1)?c+1:0;return true;}
 if(c<2||c>=clusters+2)return fail("INVALID FAT16 CHAIN.");
 uint8_t v[2]={};const uint32_t at=bits==16?c*2:c+c/2;uint64_t have=~0ull;uint8_t b[512],other[512];
 for(unsigned i=0;i<2;++i){const uint32_t s=(at+i)/512;if(s!=have){if(!read(uint64_t(base)+reserved+s,b))return false;have=s;if(fats==2){if(!read(uint64_t(base)+reserved+fatsize+s,other))return false;for(unsigned k=0;k<512;++k)if(b[k]!=other[k])return fail("FAT16 COPIES DISAGREE.");}}v[i]=b[(at+i)%512];}
 n=small_value(c,u16(v));if(n>=0xffffff8){n=0;return true;}return n>=2&&n<clusters+2?true:fail("INVALID/BAD FAT16 CLUSTER LINK.");}
 // A link as FAT32 would write it
 uint32_t small_value(uint32_t c,unsigned v)const{if(bits==12){v=c&1?v>>4:v&0xfff;return v>=0xff7?0x0ffff000u|v:v;}return v>=0xfff7?0x0fff0000u|v:v;}
 bool next(uint32_t c,uint32_t&n){if(bits!=32)return next_small(c,n);uint8_t b[512],other[512];uint64_t sector=uint64_t(base)+reserved+uint64_t(active)*fatsize+c/128;if(c<2||c>=clusters+2||!read(sector,b))return fail("INVALID FAT32 CHAIN.");
 // Mirrored FAT disagreement is refused, never repaired.
 if(fats==2&&mirrored){if(!read(uint64_t(base)+reserved+fatsize+c/128,other))return false;for(unsigned i=0;i<512;++i)if(b[i]!=other[i])return fail("FAT32 COPIES DISAGREE.");}
 n=u32(b+(c%128)*4)&0xfffffff;if(n>=0xffffff8){n=0;return true;}return n>=2&&n<clusters+2?true:fail("INVALID/BAD FAT32 CLUSTER LINK.");}
 void reset(){for(uint32_t i=seen_low;i<seen_top;++i)seen[i]=0;seen_low=clusters_max;seen_top=0;}
 bool visit(uint32_t c){if(fixed(c))return true;if(c<2||c>=clusters+2)return fail("FAT32 CLUSTER OUT OF RANGE.");unsigned i=c-2;if(seen[i/8]&(1<<(i%8)))return fail("CYCLIC FAT32 CHAIN.");seen[i/8]|=1<<(i%8);if(i/8<seen_low)seen_low=i/8;if(i/8>=seen_top)seen_top=i/8+1;return true;}
 bool sector(uint32_t c,unsigned s,void*p){return(fixed(c)||(c>=2&&c<clusters+2))&&s<secs(c)&&read(clba(c)+s,p);}
 template<class F> bool list(uint32_t dir,F fn,unsigned sector_limit=0){reset();uint32_t c=dir;uint16_t lfn[260]{};unsigned expected=0,count=0;uint8_t sum=0;bool valid=false;
 unsigned scanned=0;
 while(c){if(!visit(c))return false;for(unsigned s=0;s<secs(c);++s){if(sector_limit&&scanned++>=sector_limit)return fail("FAT32 DIRECTORY SCAN LIMIT REACHED.");uint8_t b[512];if(!sector(c,s,b))return false;for(unsigned off=0;off<512;off+=32){auto p=b+off;if(!p[0])return true;if(p[0]==0xe5){valid=false;continue;}if(p[11]==15){unsigned seq=p[0]&31;if(p[0]&64){valid=seq&&seq<=20;count=seq;expected=seq;sum=p[13];for(auto&v:lfn)v=0xffff;}
 if(!valid||p[0]!=(seq|(seq==count?64:0))||seq!=expected||!seq||p[13]!=sum||p[12]||u16(p+26)){valid=false;continue;}
 const unsigned offsets[]={1,3,5,7,9,14,16,18,20,22,24,28,30};for(unsigned i=0;i<13;++i)lfn[(seq-1)*13+i]=u16(p+offsets[i]);--expected;continue;}
 if(p[11]&8){valid=false;continue;}Entry e{};unsigned n=0;for(unsigned i=0;i<8&&p[i]!=' ';++i)e.alias[n++]=char(p[i]);if(p[8]!=' '){e.alias[n++]='.';for(unsigned i=8;i<11&&p[i]!=' ';++i)e.alias[n++]=char(p[i]);}e.alias[n]=0;
 uint8_t check=0;for(unsigned i=0;i<11;++i)check=uint8_t((check>>1)|(check<<7))+p[i];bool good=valid&&!expected&&sum==check;unsigned len=0;bool ended=false;
 if(good){for(unsigned i=0;i<count*13;++i){unsigned v=lfn[i];if(!v){ended=true;continue;}if(ended){if(v!=65535)good=false;continue;}if(v<32||v>126||v=='/'||v=='\\'||len>=255){good=false;break;}e.name[len++]=char(v);}e.name[len]=0;if(!len)good=false;}
 if(!good){for(n=0;e.alias[n];++n)e.name[n]=e.alias[n];e.name[n]=0;}valid=false;e.attributes=p[11];e.created_time=u16(p+14);e.created_date=u16(p+16);e.modified_time=u16(p+22);e.modified_date=u16(p+24);e.directory=p[11]&16;e.cluster=(bits==32?uint32_t(u16(p+20))<<16:0)|u16(p+26);e.size=u32(p+28);if(e.name[0]=='.'&&(!e.name[1]||(e.name[1]=='.'&&!e.name[2])))continue;
 if(!fn(e))return true;
 }}uint32_t n;if(!next(c,n))return false;c=n;}return true;}
 static bool same(const char*a,const char*b){while(*a&&*b){char x=*a++,y=*b++;if(x>='a'&&x<='z')x-=32;if(y>='a'&&y<='z')y-=32;if(x!=y)return false;}return *a==*b;}
 bool resolve(const char*path,Entry&out){out={};out.directory=true;out.cluster=root;const char*p=path;if(p[0]&&p[1]==':')p+=2;unsigned depth=0;uint32_t parents[64]={root};
 while(*p){while(*p=='/'||*p=='\\')++p;if(!*p)break;char name[256];unsigned n=0;while(*p&&*p!='/'&&*p!='\\'){if(n==255)return fail("FAT32 PATH COMPONENT TOO LONG.");name[n++]=*p++;}name[n]=0;if(same(name,"."))continue;if(same(name,"..")){if(depth)--depth;out.directory=true;out.cluster=parents[depth];continue;}if(!out.directory)return fail("NOT A FAT32 DIRECTORY.");Entry found{};bool hit=false;if(!list(out.cluster,[&](const Entry&e){if(same(e.name,name)||same(e.alias,name)){found=e;hit=true;return false;}return true;}))return false;if(!hit)return fail("FAT32 FILE NOT FOUND.");out=found;if(out.directory){if(depth==63)return fail("FAT32 PATH TOO DEEP.");parents[++depth]=out.cluster;}}
 return true;}
 template<class F> bool file(const Entry&e,F fn){if(e.directory)return fail("FAT32 SOURCE IS A DIRECTORY.");if(!e.size)return e.cluster==0?true:fail("EMPTY FAT32 FILE HAS A CHAIN.");reset();uint32_t c=e.cluster,remaining=e.size;
 while(c){if(!visit(c))return false;
  if(dev.read_run&&spc<=128){                                     // 0.29.5: the cluster in one go
   const unsigned want=remaining>=spc*512u?spc:(remaining+511)/512;
   const uint64_t lba=uint64_t(base)+data+uint64_t(c-2)*spc;
   if(c<2||c>=clusters+2||lba+want>dev.sectors||!dev.read_run(dev.context,lba,want,run_buffer))return fail("FAT32 READ FAILED OR OUT OF BOUNDS.");
   for(unsigned s=0;s<want;++s){unsigned n=remaining<512?remaining:512;if(!fn(run_buffer+s*512,n))return false;remaining-=n;}
  }else for(unsigned s=0;s<spc&&remaining;++s){uint8_t b[512];if(!sector(c,s,b))return false;unsigned n=remaining<512?remaining:512;if(!fn(b,n))return false;remaining-=n;}
  uint32_t n;if(!next(c,n))return false;if(!remaining)return !n?true:fail("FAT32 CHAIN LONGER THAN FILE.");c=n;}return fail("TRUNCATED FAT32 CHAIN.");}
#include "fat32_write.inc"
};
}
