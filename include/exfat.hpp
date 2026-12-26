// exFAT, the format of thumb drives and cards over 32 GB (MOKI 64 0.94.0). Written from Microsoft's published description of the format.
// The same calls as fat32::Fs, so that kernel code can use either through include/bdrive.hpp.
//
// Where a file is: Entry::cluster holds the first cluster in its low 32 bits and, for a file in one unbroken piece (exFAT keeps no chain for those),
// the number of clusters in its high 32 bits; 0 there means: follow the chain in the FAT.
//
// Order of work, so that a power cut never loses the old copy of a file:
//   1. the drive is marked "in use" (Windows then offers to check it if it is pulled out in the middle),
//   2. new data goes into free clusters, 3. those are marked used, 4. the folder entry is written, 5. only then the old clusters are freed.
// settle() takes the "in use" mark away again: the kernel calls it a moment after the last change, and before Eject.
// tests/exfat.cpp and test-exfat.sh check it against two other programs for exFAT.
#pragma once
#include "fat32.hpp"
namespace exfat {
using fat32::Device;using fat32::Entry;using fat32::u16;using fat32::u32;using fat32::run_buffer;
inline uint64_t u64(const uint8_t* p){return u32(p)|uint64_t(u32(p+4))<<32;}
inline uint16_t upper[65536];                                       // the drive's own table of capital letters
constexpr unsigned most_set=40;                                     // entries of one file: at most 1+1+17, and room for some of others
constexpr uint64_t folder_most=256u<<20;
struct Found{Entry e{};uint64_t slots[most_set]{};unsigned n=0;bool extras=false;uint8_t set[most_set*32]{};};      // slot: sector*16+number
struct Pos{uint64_t place=0;uint64_t nth=0;uint32_t at=0;};         // where reading is in a chain
struct Fs{
 Device dev{};bool mounted=false,writable=false,was_dirty=false,marked=false;const char* error="NO EXFAT DRIVE.";
 uint64_t fat=0,heap=0,bitmap=0;uint32_t clusters=0,root=0,spc=0,next_free=2,free_count=0xffffffff;
 uint32_t(*stamp)()=nullptr;
 uint8_t fc[512]{},bc[512]{},db[4096]{};uint32_t fc_at=0xffffffff,bc_at=0xffffffff;bool fc_dirty=false,bc_dirty=false;
 Found hit,taken,here,there,up;                                     // here, there: the folders a call works in

 bool fail(const char* s){error=s;return false;}
 static void zero(void* p,size_t n){auto* b=static_cast<uint8_t*>(p);for(size_t i=0;i<n;++i)b[i]=0;}
 static void copy(void* d,const void* s,size_t n){auto* a=static_cast<uint8_t*>(d);auto* b=static_cast<const uint8_t*>(s);for(size_t i=0;i<n;++i)a[i]=b[i];}
 static unsigned length(const char* s){unsigned n=0;while(s[n])++n;return n;}
 static void p16(uint8_t* p,unsigned v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
 static void p32(uint8_t* p,uint32_t v){p16(p,v&65535);p16(p+2,v>>16);}
 static void p64(uint8_t* p,uint64_t v){p32(p,uint32_t(v));p32(p+4,uint32_t(v>>32));}
 uint64_t cluster_bytes()const{return uint64_t(spc)*512;}
 uint64_t needed(uint64_t bytes)const{return bytes/cluster_bytes()+(bytes%cluster_bytes()?1:0);}
 uint64_t clba(uint32_t c)const{return heap+uint64_t(c-2)*spc;}
 bool good(uint64_t c)const{return c>=2&&c<uint64_t(clusters)+2;}

 // ---- sectors ----
 bool read(uint64_t n,void* p){return n<dev.sectors&&dev.read(dev.context,n,p)?true:fail("THE DRIVE COULD NOT BE READ.");}
 bool read_run(uint64_t n,unsigned k,uint8_t* p){
  if(n>=dev.sectors||k>dev.sectors-n)return fail("THE DRIVE COULD NOT BE READ.");
  if(dev.read_run)return dev.read_run(dev.context,n,k,p)?true:fail("THE DRIVE COULD NOT BE READ.");
  for(unsigned i=0;i<k;++i)if(!read(n+i,p+i*512))return false;
  return true;}
 bool write_run(uint64_t n,unsigned k,const uint8_t* p){
  if(!writable||!dev.write)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
  if(n>=dev.sectors||k>dev.sectors-n)return fail("THE DRIVE COULD NOT BE WRITTEN.");
  if(dev.write_run&&k>1)return dev.write_run(dev.context,n,k,p)?true:fail("THE DRIVE COULD NOT BE WRITTEN.");
  for(unsigned i=0;i<k;++i)if(!dev.write(dev.context,n+i,p+i*512))return fail("THE DRIVE COULD NOT BE WRITTEN.");
  return true;}

 // ---- the FAT (chains) and the bitmap (which clusters are used), a sector of each at hand ----
 bool fat_flush(){if(!fc_dirty)return true;if(!write_run(fat+fc_at,1,fc))return false;fc_dirty=false;return true;}
 bool fat_load(uint32_t i){if(i==fc_at)return true;if(!fat_flush())return false;fc_at=0xffffffff;if(!read(fat+i,fc))return false;fc_at=i;return true;}
 bool next(uint32_t c,uint32_t& n){                                 // 0: that was the last one
  if(!good(c))return fail("A FILE ON THIS DRIVE IS DAMAGED (CHAIN).");
  if(!fat_load(c/128))return false;
  n=u32(fc+(c%128)*4);if(n==0xffffffff){n=0;return true;}
  return good(n)?true:fail("A FILE ON THIS DRIVE IS DAMAGED (CHAIN).");}
 bool link(uint32_t c,uint32_t v){if(!good(c)||!fat_load(c/128))return false;p32(fc+(c%128)*4,v);fc_dirty=true;return true;}
 bool bit_flush(){if(!bc_dirty)return true;if(!write_run(bitmap+bc_at,1,bc))return false;bc_dirty=false;return true;}
 bool bit_load(uint32_t i){if(i==bc_at)return true;if(!bit_flush())return false;bc_at=0xffffffff;if(!read(bitmap+i,bc))return false;bc_at=i;return true;}
 bool used(uint32_t c,bool& u){const uint32_t i=c-2;if(!good(c)||!bit_load(i/4096))return false;u=bc[i%4096/8]>>(i%8)&1;return true;}
 bool mark(uint32_t c,bool u){
  const uint32_t i=c-2;if(!good(c))return fail("A FILE ON THIS DRIVE IS DAMAGED (CHAIN).");
  if(!bit_load(i/4096))return false;
  uint8_t& b=bc[i%4096/8];const uint8_t m=uint8_t(1u<<(i%8));if(bool(b&m)==u)return true;
  b=uint8_t(u?b|m:b&~m);bc_dirty=true;if(free_count!=0xffffffff)free_count+=u?-1u:1u;return true;}
 // The first free cluster at or after c; 0: none.
 bool free_from(uint32_t c,uint32_t& out){
  for(;good(c);){
   const uint32_t i=c-2;if(!bit_load(i/4096))return false;
   if(!(i%8)&&bc[i%4096/8]==0xff){c+=8;continue;}
   if(!(bc[i%4096/8]>>(i%8)&1)){out=c;return true;}
   ++c;}
  out=0;return true;}
 // `need` free clusters in a row; 0: there is no such place.
 bool free_row(uint64_t need,uint32_t& out){
  out=0;const uint32_t begin=good(next_free)?next_free:2;
  for(int pass=0;pass<2;++pass){
   uint32_t c=pass?2:begin,first=0;uint64_t n=0,limit=uint64_t(clusters)+2;if(pass&&uint64_t(begin)+need<limit)limit=uint64_t(begin)+need;
   while(c<limit){
    const uint32_t i=c-2;if(!bit_load(i/4096))return false;
    const uint8_t b=bc[i%4096/8];
    if(!(i%8)&&b==0xff){n=0;c+=8;continue;}
    if(!(i%8)&&!b&&limit-c>=8){if(!n)first=c;n+=8;c+=8;}
    else if(b>>(i%8)&1){n=0;++c;continue;}
    else{if(!n)first=c;++n;++c;}
    if(n>=need){out=first;return true;}
   }
   if(begin==2)break;}
  return true;}
 bool count_free(){
  if(free_count!=0xffffffff)return true;
  if(!bit_flush())return false;
  uint32_t n=0;const uint32_t sectors=(clusters+4095)/4096;
  for(uint32_t s=0;s<sectors;s+=8){
   const unsigned k=sectors-s<8?sectors-s:8;if(!read_run(bitmap+s,k,db))return false;
   for(unsigned j=0;j<k*512u;++j){const uint64_t first=(uint64_t(s)*512+j)*8;if(first>=clusters)break;
    uint8_t b=db[j];if(clusters-first<8)b|=uint8_t(0xff<<(clusters-first));
    for(b=uint8_t(~b);b;b&=uint8_t(b-1))++n;}
  }
  free_count=n;return true;}

 // ---- the "in use" mark ----
 bool begin(){
  if(!mounted)return fail(error);
  if(!writable)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
  if(marked||was_dirty)return true;
  uint8_t b[512];if(!read(0,b))return false;
  b[106]|=2;if(!write_run(0,1,b))return false;
  marked=true;return !dev.flush||dev.flush(dev.context)?true:fail("THE DRIVE DID NOT FINISH WRITING.");}
 bool finish(){return fat_flush()&&bit_flush()&&(!dev.flush||dev.flush(dev.context)?true:fail("THE DRIVE DID NOT FINISH WRITING."));}
 bool abandon(){const char* e=error;finish();error=e;return false;}
 bool settle(){
  if(!mounted||!marked)return true;
  if(!finish())return false;
  uint8_t b[512];if(!read(0,b))return false;
  b[106]&=uint8_t(~2u);b[112]=free_count==0xffffffff?0xff:uint8_t(uint64_t(clusters-free_count)*100/clusters);
  if(!write_run(0,1,b))return false;
  marked=false;return !dev.flush||dev.flush(dev.context)?true:fail("THE DRIVE DID NOT FINISH WRITING.");}

 // ---- where a piece of a file is ----
 // The sector that holds byte `off`, and how many sectors from there on follow in one piece.
 bool locate(Pos& p,uint64_t off,uint64_t& lba,uint64_t& row){
  const uint64_t want=off/cluster_bytes();const unsigned s=unsigned(off%cluster_bytes()/512);const uint32_t first=uint32_t(p.place),n=uint32_t(p.place>>32);
  if(!good(first))return fail("A FILE ON THIS DRIVE IS DAMAGED (CHAIN).");
  if(n){
   if(want>=n||uint64_t(first)+n>uint64_t(clusters)+2)return fail("A FILE ON THIS DRIVE IS DAMAGED (LENGTH).");
   lba=clba(first)+want*spc+s;row=(n-want)*spc-s;return true;}
  if(!p.at||want<p.nth){p.at=first;p.nth=0;}
  while(p.nth<want){uint32_t k;if(p.nth>clusters)return fail("A FILE ON THIS DRIVE IS DAMAGED (CIRCLE).");if(!next(p.at,k))return false;if(!k)return fail("A FILE ON THIS DRIVE IS DAMAGED (LENGTH).");p.at=k;++p.nth;}
  lba=clba(p.at)+s;row=spc-s;return true;}

 // ---- mounting ----
 bool read_small(uint32_t first,uint64_t at,uint8_t* to,unsigned n,Pos& p){      // whole sectors
  p.place=first;while(n){uint64_t lba,row;if(!locate(p,at,lba,row))return false;unsigned k=n/512;if(k>row)k=unsigned(row);if(!read_run(lba,k,to))return false;to+=k*512;at+=k*512;n-=k*512;}return true;}
 bool mount(Device d){
  dev=d;mounted=writable=marked=was_dirty=fc_dirty=bc_dirty=false;fc_at=bc_at=0xffffffff;free_count=0xffffffff;next_free=2;
  uint8_t b[512];uint32_t sum=0;
  for(unsigned s=0;s<12;++s){
   if(!read(s,b))return false;
   if(s==11){for(unsigned i=0;i<512;i+=4)if(u32(b+i)!=sum)return fail("THE FIRST SECTORS OF THE DRIVE ARE DAMAGED.");break;}
   for(unsigned i=0;i<512;++i){if(!s&&(i==106||i==107||i==112))continue;sum=(sum<<31|sum>>1)+b[i];}
   if(s)continue;
   const char* name="EXFAT   ";for(unsigned i=0;i<8;++i)if(b[3+i]!=uint8_t(name[i]))return fail("NOT AN EXFAT DRIVE.");
   if(b[510]!=0x55||b[511]!=0xaa)return fail("THE FIRST SECTORS OF THE DRIVE ARE DAMAGED.");
   if(b[108]!=9)return fail("THE DRIVE USES LARGE SECTORS, WHICH MOKI CANNOT READ YET.");
   if(b[105]!=1||b[110]!=1||b[109]>16||(b[106]&1))return fail("A KIND OF EXFAT THAT MOKI DOES NOT KNOW.");
   const uint64_t all=u64(b+72);fat=u32(b+80);const uint64_t fat_n=u32(b+84);heap=u32(b+88);clusters=u32(b+92);root=u32(b+96);spc=1u<<b[109];was_dirty=b[106]&2;
   if(all>dev.sectors||fat<24||!clusters||clusters>0xfffffff5u||fat_n*128<uint64_t(clusters)+2||fat+fat_n>heap||heap>all||uint64_t(clusters)*spc>all-heap||!good(root))return fail("THE DRIVE'S SIZES DO NOT FIT TOGETHER.");
  }
  // the root folder says where the bitmap and the table of capitals are
  uint32_t map=0,caps=0,caps_sum=0;uint64_t map_n=0,caps_n=0;bool end=false;Pos p;p.place=root;
  for(uint64_t at=0;!end&&at<folder_most;at+=512){
   if(at&&at%cluster_bytes()==0){uint32_t n;uint64_t x,y;if(!locate(p,at-512,x,y)||!next(p.at,n))return false;if(!n)break;}
   if(!read_small(root,at,b,512,p))return false;
   for(unsigned i=0;i<512&&!end;i+=32){const uint8_t* e=b+i;if(!e[0])end=true;
    if(e[0]==0x81&&!(e[1]&1)&&!map){map=u32(e+20);map_n=u64(e+24);}
    if(e[0]==0x82&&!caps){caps_sum=u32(e+4);caps=u32(e+20);caps_n=u64(e+24);}}
  }
  if(!good(map)||map_n<(uint64_t(clusters)+7)/8||!good(caps)||!caps_n||caps_n>131072||(caps_n&1))return fail("THE DRIVE'S LISTS ARE MISSING OR DAMAGED.");
  bool whole=true;{uint32_t c=map;for(uint64_t k=needed(map_n);k>1;--k){uint32_t n;if(!next(c,n))return false;if(n!=c+1){whole=false;break;}c=n;}}
  if(!whole)return fail("THE DRIVE'S LIST OF FREE SPACE IS IN PIECES, WHICH MOKI CANNOT USE.");
  bitmap=clba(map);
  for(unsigned i=0;i<65536;++i)upper[i]=uint16_t(i);
  {Pos q;uint32_t s=0;unsigned at=0;bool skip=false;
   for(uint64_t o=0;o<caps_n;o+=512){
    if(!read_small(caps,o,b,512,q))return false;
    const unsigned n=caps_n-o<512?unsigned(caps_n-o):512;
    for(unsigned i=0;i<n;++i)s=(s<<31|s>>1)+b[i];
    for(unsigned i=0;i<n;i+=2){const unsigned v=u16(b+i);if(skip){at+=v;skip=false;}else if(v==0xffff&&at!=0xffff)skip=true;else if(at<65536)upper[at++]=uint16_t(v);else return fail("THE DRIVE'S LISTS ARE MISSING OR DAMAGED.");}
   }
   if(s!=caps_sum)return fail("THE DRIVE'S LISTS ARE MISSING OR DAMAGED.");}
  mounted=true;writable=dev.write!=nullptr;error=writable?"EXFAT B: MOUNTED.":"EXFAT B: MOUNTED READ-ONLY.";return true;}

 // ---- names ----
 static char plain(unsigned v){                                     // the nearest letter MOKI can show
  if(v>=32&&v<127)return v=='"'||v=='*'||v=='/'||v==':'||v=='<'||v=='>'||v=='?'||v=='\\'||v=='|'?'_':char(v);
  if(v==0x2018||v==0x2019||v==0x201c||v==0x201d)return '\'';
  if(v==0x2013||v==0x2014)return '-';
  if(v>=0xc0&&v<=0xff){const char* t="AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo-ouuuuyty";return t[v-0xc0];}
  return '_';}
 static uint16_t name_hash(const uint8_t* set,unsigned n){uint16_t h=0;for(unsigned i=0;i<n;++i){const uint16_t v=upper[u16(name_at(set,i))];h=uint16_t((h<<15|h>>1)+(v&255));h=uint16_t((h<<15|h>>1)+(v>>8));}return h;}
 static const uint8_t* name_at(const uint8_t* set,unsigned i){return set+64+i/15*32+2+i%15*2;}
 static uint16_t set_sum(const uint8_t* set,unsigned n){uint16_t s=0;for(unsigned i=0;i<n*32;++i)if(i!=2&&i!=3)s=uint16_t((s<<15|s>>1)+set[i]);return s;}
 static bool same(const char* a,const char* b){return fat32::Fs::same(a,b);}
 // A whole set of entries (n of them, sum checked) as an Entry. A name with letters MOKI cannot show gets the nearest ones and a number of its own.
 bool fill(const uint8_t* set,unsigned n,Entry& e,bool& odd){
  e={};odd=false;if(n<3||set[32]!=0xc0||!set[35]||n<2+(set[35]+14u)/15)return false;
  const unsigned len=set[35];for(unsigned i=0;i<(len+14)/15;++i)if(set[64+i*32]!=0xc1)return false;
  for(unsigned i=0;i<len;++i){const unsigned v=u16(name_at(set,i));e.name[i]=plain(v);if(v!=uint8_t(e.name[i]))odd=true;}
  e.name[len]=0;
  if(odd){
   unsigned dot=len;for(unsigned i=len;i-->1;)if(e.name[i]=='.'){dot=i;break;}
   char tail[256];const unsigned t=len-dot;copy(tail,e.name+dot,t+1);if(dot>250-t)dot=t<200?250-t:50;
   const uint16_t h=name_hash(set,len);e.name[dot++]='~';for(int k=12;k>=0;k-=4)e.name[dot++]="0123456789ABCDEF"[h>>k&15];
   copy(e.name+dot,tail,t<200?t+1:1);if(t>=200)e.name[dot]=0;}
  e.attributes=set[4];e.directory=set[4]&16;const uint32_t c=u32(set+8),m=u32(set+12);e.created_time=uint16_t(c);e.created_date=uint16_t(c>>16);e.modified_time=uint16_t(m);e.modified_date=uint16_t(m>>16);
  e.size=u64(set+56);e.valid=u64(set+40);if(e.valid>e.size)e.valid=e.size;
  const uint32_t first=u32(set+52);
  if(first&&e.size){const uint64_t k=needed(e.size);e.cluster=first;if(set[33]&2)e.cluster|=k>0xffffffffull?0xffffffffull<<32:k<<32;}
  return true;}

 // ---- folders ----
 // fn(set,slots,n,ok) for everything in the folder; ok false: a damaged entry. It returns 0 to go on, 1 to stop.
 template<class F> bool walk(uint64_t place,uint64_t size,F fn,unsigned sector_limit=0){
  uint8_t set[most_set*32];uint64_t slots[most_set];unsigned n=0,want=0;Pos p;p.place=place;
  if(!size)size=folder_most;                                        // the root folder has no length: its chain ends
  for(uint64_t at=0;at<size;at+=512){
   if(sector_limit&&at/512>=sector_limit)return fail("FAT32 DIRECTORY SCAN LIMIT REACHED.");
   if(at&&at%cluster_bytes()==0&&!(place>>32)){uint32_t k;if(!next(p.at,k))return false;if(!k)return true;}
   uint64_t lba,row;if(!locate(p,at,lba,row))return false;
   uint8_t b[512];if(!read(lba,b))return false;
   for(unsigned o=0;o<512;o+=32){const uint8_t* e=b+o;
    if(want&&(e[0]&0xc0)!=0xc0){if(want){want=0;if(fn(set,slots,n<most_set?n:most_set,false))return true;}n=0;}
    if(!e[0])return true;
    if(e[0]==0x85){want=1u+e[1];n=0;}
    if(!want)continue;
    if(n<most_set){copy(set+n*32,e,32);slots[n]=lba*16+o/32;}
    if(++n<want)continue;
    const bool ok=want<=most_set&&u16(set+2)==set_sum(set,want);const unsigned k=want<most_set?want:most_set;want=n=0;
    if(fn(set,slots,k,ok))return true;}
  }
  return true;}
 uint64_t folder_size(const Entry& d){return uint32_t(d.cluster)==root?0:d.size;}
 template<class F> bool list(uint64_t place,F fn,unsigned sector_limit=0){
  const uint64_t n=place>>32;
  return walk(place,uint32_t(place)==root?0:n?n*cluster_bytes():0,[&](const uint8_t* set,const uint64_t*,unsigned k,bool ok)->int{
   Entry e;bool odd;if(!ok||!fill(set,k,e,odd))return 0;return fn(e)?0:1;},sector_limit);}
 // Looks for a name in a folder. `sure`: refuse when two odd names look the same.
 bool lookup(const Entry& d,const char* want,Found& f,bool& found){
  found=false;bool twice=false;
  if(!walk(d.cluster,folder_size(d),[&](const uint8_t* set,const uint64_t* slots,unsigned n,bool ok)->int{
   Entry e;bool odd;if(!ok||!fill(set,n,e,odd)||!same(e.name,want))return 0;
   if(found){twice=true;return 1;}
   found=true;f.e=e;f.n=n;copy(f.slots,slots,n*8);copy(f.set,set,n*32);f.extras=n>2+(set[35]+14u)/15;return odd?0:1;}))return false;
  return !twice?true:fail("TWO FILES HERE HAVE NAMES THAT LOOK THE SAME TO MOKI. RENAME ONE ON ANOTHER COMPUTER.");}
 void root_entry(Entry& e){e={};e.directory=true;e.cluster=root;}
 // Goes along a path. `f`: the folder or file at its end (n 0: the root folder). never: a folder it may not go through (for Move).
 bool go(const char* path,Found& f,uint32_t never=0){
  f=Found{};root_entry(f.e);const char* p=path;if(p[0]&&p[1]==':')p+=2;
  uint64_t trail[64];uint64_t sizes[64];unsigned depth=0;trail[0]=root;sizes[0]=0;
  while(*p){
   while(*p=='/'||*p=='\\')++p;
   if(!*p)break;
   char name[256];unsigned n=0;while(*p&&*p!='/'&&*p!='\\'){if(n==255)return fail("NAME TOO LONG.");name[n++]=*p++;}name[n]=0;
   if(same(name,"."))continue;
   if(same(name,"..")){if(depth)--depth;f=Found{};f.e.directory=true;f.e.cluster=trail[depth];f.e.size=sizes[depth];continue;}
   if(!f.e.directory)return fail("NOT A FOLDER.");
   bool found;const Entry d=f.e;if(!lookup(d,name,f,found))return false;
   if(!found)return fail("FILE NOT FOUND ON B:.");
   if(f.e.directory){if(depth==63)return fail("PATH TOO DEEP.");if(never&&uint32_t(f.e.cluster)==never)return fail("A FOLDER CANNOT GO INSIDE ITSELF.");trail[++depth]=f.e.cluster;sizes[depth]=f.e.size;}
  }
  return true;}
 bool resolve(const char* path,Entry& e){if(!go(path,up))return false;e=up.e;return true;}
 // "B:\A\B\name": the folder in f, the name in leaf.
 bool split(const char* path,Found& f,char* leaf,uint32_t never=0){
  const unsigned n=length(path);if(n>=1024)return fail("PATH TOO LONG.");
  char parent[1024];copy(parent,path,n+1);int cut=-1;for(unsigned i=0;i<n;++i)if(parent[i]=='\\'||parent[i]=='/')cut=int(i);
  const char* name=cut<0?(n>1&&path[1]==':'?path+2:path):path+cut+1;const unsigned ln=length(name);
  if(ln>255)return fail("NAME TOO LONG.");
  copy(leaf,name,ln+1);if(!fat32::Fs::valid_name(leaf))return fail("THAT NAME CANNOT BE USED ON B:. AVOID \" * / : < > ? \\ |.");
  parent[cut<0?0:cut]=0;if(!go(parent,f,never))return false;
  if(f.e.directory&&!f.n&&uint32_t(f.e.cluster)!=root)return fail("PATHS WITH .. CANNOT BE USED HERE.");   // where this folder is written down is not known
  return f.e.directory?true:fail("NOT A FOLDER.");}

 // ---- writing entries ----
 // Writes n entries to their slots: entries next to each other in one command.
 bool put_set(const uint8_t* set,const uint64_t* slots,unsigned n){
  // back to front, so that the first entry, which makes the others count, comes last
  unsigned end=n;
  while(end){
   unsigned from=end-1;while(from&&slots[from-1]+1==slots[from])--from;
   const uint64_t a=slots[from]/16,z=slots[end-1]/16;if(z-a>=8)return fail("THE FOLDER IS DAMAGED.");
   const unsigned k=unsigned(z-a+1);if(!read_run(a,k,db))return false;
   for(unsigned i=from;i<end;++i)copy(db+(slots[i]-a*16)*32,set+i*32,32);
   if(!write_run(a,k,db))return false;
   end=from;}
  return true;}
 bool put_found(Found& f){p16(f.set+2,set_sum(f.set,f.n));return put_set(f.set,f.slots,f.n);}
 bool erase(const Found& f){
  uint64_t have=~0ull;uint8_t b[512];
  for(unsigned i=0;i<f.n;++i){const uint64_t a=f.slots[i]/16;if(a!=have){if(have!=~0ull&&!write_run(have,1,b))return false;if(!read(a,b))return false;have=a;}b[f.slots[i]%16*32]&=0x7f;}
  return have==~0ull||write_run(have,1,b);}
 bool wipe(uint32_t c){
  zero(run_buffer,sizeof run_buffer);
  for(uint32_t s=0;s<spc;s+=128)if(!write_run(clba(c)+s,spc-s<128?spc-s:128,run_buffer))return false;
  return true;}
 // One more cluster for a folder. f is the folder itself (n 0: the root).
 bool grow(Found& f){
  const uint32_t first=uint32_t(f.e.cluster),n=uint32_t(f.e.cluster>>32);uint32_t c=0;
  if(n){
   bool u=true;const uint64_t after=uint64_t(first)+n;if(good(after)&&!used(uint32_t(after),u))return false;
   if(!u)c=uint32_t(after);}
  const bool row=c;
  if(!c){if(!free_from(good(next_free)?next_free:2,c))return false;if(!c&&!free_from(2,c))return false;}
  if(!c)return fail("B: IS FULL.");
  if(!wipe(c)||!mark(c,true))return false;
  next_free=c+1;
  if(!row){
   uint32_t last=first;
   if(n){for(uint32_t i=0;i+1<n;++i)if(!link(first+i,first+i+1))return false;last=first+n-1;}
   else{uint64_t steps=0;for(;;){uint32_t k;if(!next(last,k))return false;if(!k)break;last=k;if(++steps>clusters)return fail("THE FOLDER IS DAMAGED.");}}
   if(!link(c,0xffffffff)||!link(last,c))return false;}
  if(!fat_flush()||!bit_flush())return false;
  if(uint32_t(f.e.cluster)==root)return true;
  f.e.size+=cluster_bytes();f.e.valid=f.e.size;f.e.cluster=row?first|uint64_t(n+1)<<32:first;
  p64(f.set+40,f.e.size);p64(f.set+56,f.e.size);f.set[33]=uint8_t((f.set[33]&~2u)|(row?2u:0u));
  return put_found(f);}
 // `need` free places in a row in folder f, which grows when it is full.
 bool reserve(Found& f,unsigned need,uint64_t* out){
  for(int tries=0;tries<66;++tries){
   unsigned run=0;uint64_t before=0;bool end=false;Pos p;p.place=f.e.cluster;const uint64_t size=uint32_t(f.e.cluster)==root?folder_most:f.e.size;
   for(uint64_t at=0;at<size;at+=512){
    if(at&&at%cluster_bytes()==0&&!(p.place>>32)){uint32_t k;if(!next(p.at,k))return false;if(!k)break;}
    uint64_t lba,row;if(!locate(p,at,lba,row))return false;
    uint8_t b[512];if(!read(lba,b))return false;
    if(spc>1&&lba!=before+1){                                       // all in one place: then one command writes it, whole or not at all
     if(end)for(unsigned i=0;i<run;++i){uint8_t x[512];if(!read(out[i]/16,x))return false;if(!x[out[i]%16*32]){x[out[i]%16*32]=0x05;if(!write_run(out[i]/16,1,x))return false;}}      // the places before it: empty, but no longer the end
     run=0;}
    before=lba;
    for(unsigned o=0;o<16;++o){if(!b[o*32])end=true;if(end||!(b[o*32]&0x80)){out[run++]=lba*16+o;if(run==need)return true;}else run=0;}
   }
   if(f.e.size>=folder_most)return fail("THIS FOLDER IS FULL.");
   if(!grow(f))return false;}
  return fail("THIS FOLDER IS FULL.");}
 // The set for a new name: keep the file and stream entries of `set`, write the name behind them. Returns how many entries.
 unsigned name_set(uint8_t* set,const char* name){
  const unsigned len=length(name),parts=(len+14)/15;zero(set+64,parts*32);
  for(unsigned i=0;i<parts;++i)set[64+i*32]=0xc1;
  for(unsigned i=0;i<len;++i)set[size_t(name_at(set,i)-set)]=uint8_t(name[i]);
  set[0]=0x85;set[1]=uint8_t(1+parts);set[32]=0xc0;set[35]=uint8_t(len);p16(set+36,name_hash(set,len));p16(set+2,set_sum(set,2+parts));return 2+parts;}
 uint32_t now()const{return stamp?stamp():(uint32_t((2026-1980)<<9|1<<5|1)<<16);}
 void place_set(uint8_t* set,uint64_t place,uint64_t size,unsigned attr){
  const uint32_t t=now();zero(set,64);p16(set+4,attr);p32(set+8,t);p32(set+12,t);p32(set+16,t);
  set[33]=uint8_t(1|(place>>32?2:0));p64(set+40,size);p32(set+52,uint32_t(place));p64(set+56,size);}
 bool release(uint64_t place){                                       // the clusters of a file that is gone
  uint32_t c=uint32_t(place);const uint32_t n=uint32_t(place>>32);if(!c)return true;
  if(n){if(uint64_t(c)+n>uint64_t(clusters)+2)return fail("A FILE ON THIS DRIVE IS DAMAGED (LENGTH).");for(uint32_t i=0;i<n;++i)if(!mark(c+i,false))return false;}
  else for(uint64_t steps=0;c;++steps){if(steps>clusters)return fail("A FILE ON THIS DRIVE IS DAMAGED (CIRCLE).");uint32_t k;if(!next(c,k)||!mark(c,false))return false;c=k;}
  if(uint32_t(place)<next_free)next_free=uint32_t(place);
  return true;}

 // ---- what the rest of MOKI calls ----
 // Reads a file from anywhere. Past `valid` it is zeros, whatever the drive holds there.
 template<class F> bool file(const Entry& e,F fn){
  if(e.directory)return fail("THAT IS A FOLDER.");
  Pos p;p.place=e.cluster;
  for(uint64_t at=0;at<e.size;){
   uint64_t left=e.size-at;unsigned k=128;
   if(at<e.valid){uint64_t lba,row;if(!locate(p,at,lba,row))return false;const uint64_t w=(e.valid-at+511)/512;if(k>row)k=unsigned(row);if(k>w)k=unsigned(w);if(!read_run(lba,k,run_buffer))return false;
    if(e.valid-at<k*512ull)zero(run_buffer+(e.valid-at),size_t(k*512ull-(e.valid-at)));}
   else zero(run_buffer,sizeof run_buffer);
   for(unsigned i=0;i<k&&left;++i){const unsigned n=left<512?unsigned(left):512;if(!fn(run_buffer+i*512,n))return false;left-=n;at+=n;}}
  return true;}
 template<class F> bool write_stream(const char* path,uint64_t size,F fn){
  if(!mounted)return fail(error);
  if(!writable)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
  char leaf[256];bool old;if(!split(path,here,leaf)||!lookup(here.e,leaf,hit,old))return false;
  if(old&&hit.e.directory)return fail("A FOLDER ON B: ALREADY HAS THAT NAME.");
  if(old&&(hit.e.attributes&1))return fail("THAT FILE ON B: IS MARKED READ-ONLY.");
  if(old&&hit.extras)return fail("THAT FILE HAS EXTRA MARKS THAT MOKI DOES NOT KNOW. IT WAS LEFT ALONE.");
  const uint64_t need=needed(size);if(!count_free())return false;if(need>free_count)return fail("B: IS FULL.");
  if(!begin())return false;
  uint64_t place=0;
  if(need){
   uint32_t first;if(!free_row(need,first))return abandon();
   const bool row=first;if(!row&&!free_from(2,first))return abandon();
   uint32_t c=first;uint64_t left=size;
   for(uint64_t k=0;k<need;){                                       // the data, into places that are still free
    if(!c)return fail("B: IS FULL."),abandon();
    const uint64_t piece=row?need*spc:spc;
    for(uint64_t s=0;s<piece&&left;){
     unsigned m=piece-s<128?unsigned(piece-s):128;const uint64_t w=(left+511)/512;if(m>w)m=unsigned(w);
     for(unsigned i=0;i<m;++i){const unsigned n=left<512?unsigned(left):512;if(n<512)zero(run_buffer+i*512,512);error=nullptr;
      if(!fn(run_buffer+i*512,n)){if(!error)error="COULD NOT READ THE SOURCE.";return abandon();}left-=n;}
     if(!write_run(clba(c)+s,m,run_buffer))return abandon();
     s+=m;}
    k+=row?need:1;if(!row&&k<need&&!free_from(c+1,c))return abandon();}
   if(row){for(uint64_t i=0;i<need;++i)if(!mark(uint32_t(first+i),true))return abandon();place=first|need<<32;next_free=uint32_t(first+need);}
   else{                                                            // the same places again, in the same order
    place=first;c=first;
    for(uint64_t k=0;k<need;++k){uint32_t n=0;if(k+1<need&&!free_from(c+1,n))return abandon();if(!link(c,n?n:0xffffffff)||!mark(c,true))return abandon();next_free=c+1;c=n;}}
   if(!fat_flush()||!bit_flush())return abandon();
  }
  if(old){
   const uint32_t t=now();const uint64_t before=hit.e.cluster;uint8_t* s=hit.set;
   s[4]|=0x20;p32(s+12,t);p32(s+16,t);s[21]=s[23]=s[24]=0;s[33]=uint8_t(1|(place>>32?2:0));p64(s+40,size);p32(s+52,uint32_t(place));p64(s+56,size);
   bool split_up=false;for(unsigned i=1;i<hit.n;++i)if(hit.slots[i]!=hit.slots[i-1]+1)split_up=true;
   if(split_up){                                                    // in two places: the new entry first, then the old one goes
    uint64_t slots[most_set];p16(s+2,set_sum(s,hit.n));
    if(!reserve(here,hit.n,slots)||!put_set(s,slots,hit.n)){const char* e=error;release(place);error=e;return abandon();}
    if(!erase(hit)||!release(before))return abandon();
   }else if(!put_found(hit)||!release(before))return abandon();
  }else{
   uint8_t set[most_set*32];uint64_t slots[most_set];place_set(set,place,size,0x20);const unsigned n=name_set(set,leaf);
   if(!reserve(here,n,slots)||!put_set(set,slots,n)){const char* e=error;release(place);error=e;return abandon();}}
  return finish();}
 bool write_file(const char* path,const void* bytes,uint64_t size){
  const auto* src=static_cast<const uint8_t*>(bytes);uint64_t at=0;return write_stream(path,size,[&](uint8_t* b,unsigned n){copy(b,src+at,n);at+=n;return true;});}
 bool make_dir(const char* path){
  char leaf[256];bool old;if(!writable)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
  if(!split(path,here,leaf)||!lookup(here.e,leaf,hit,old))return false;
  if(old)return fail(hit.e.directory?"THAT FOLDER ALREADY EXISTS ON B:.":"A FILE ON B: ALREADY HAS THAT NAME.");
  if(!begin())return false;
  uint32_t c;if(!free_from(good(next_free)?next_free:2,c)||(!c&&!free_from(2,c)))return abandon();
  if(!c)return fail("B: IS FULL."),abandon();
  if(!wipe(c)||!mark(c,true)||!bit_flush())return abandon();
  next_free=c+1;const uint64_t place=c|1ull<<32;
  uint8_t set[most_set*32];uint64_t slots[most_set];place_set(set,place,cluster_bytes(),0x10);const unsigned n=name_set(set,leaf);
  if(!reserve(here,n,slots)||!put_set(set,slots,n)){const char* e=error;release(place);error=e;return abandon();}
  return finish();}
 bool remove(const char* path){                                     // a file, or an empty folder
  char leaf[256];bool old;if(!writable)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
  if(!split(path,here,leaf)||!lookup(here.e,leaf,hit,old))return false;
  if(!old)return fail("FILE NOT FOUND ON B:.");
  if(hit.e.attributes&1)return fail("THAT FILE ON B: IS MARKED READ-ONLY.");
  if(hit.extras)return fail("THAT FILE HAS EXTRA MARKS THAT MOKI DOES NOT KNOW. IT WAS LEFT ALONE.");
  if(hit.e.directory&&hit.e.cluster){bool any=false;if(!walk(hit.e.cluster,hit.e.size,[&](const uint8_t*,const uint64_t*,unsigned,bool)->int{any=true;return 1;}))return false;if(any)return fail("THAT FOLDER ON B: IS NOT EMPTY.");}
  if(!begin())return false;
  if(!erase(hit)||!release(hit.e.cluster))return abandon();
  return finish();}
 bool move(const char* from,const char* to){                        // also renames
  char a[256],b[256];bool old,is;if(!writable)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
  if(!split(from,here,a)||!lookup(here.e,a,hit,old))return false;
  if(!old)return fail("FILE NOT FOUND ON B:.");
  if(hit.extras)return fail("THAT FILE HAS EXTRA MARKS THAT MOKI DOES NOT KNOW. IT WAS LEFT ALONE.");
  if(!split(to,there,b,hit.e.directory?uint32_t(hit.e.cluster):0)||!lookup(there.e,b,taken,is))return false;
  if(is&&taken.slots[0]!=hit.slots[0])return fail("THAT NAME IS ALREADY USED ON B:.");
  if(is){bool equal=length(hit.e.name)==length(b);for(unsigned i=0;equal&&b[i];++i)equal=hit.e.name[i]==b[i];if(equal)return true;}   // it has that name already
  if(!begin())return false;
  uint8_t set[most_set*32];uint64_t slots[most_set];copy(set,hit.set,64);const unsigned n=name_set(set,b);
  if(!reserve(there,n,slots)||!put_set(set,slots,n)||!erase(hit))return abandon();
  return finish();}
 bool free_bytes(uint64_t& bytes){if(!count_free())return false;bytes=uint64_t(free_count)*cluster_bytes();return true;}
};
}
