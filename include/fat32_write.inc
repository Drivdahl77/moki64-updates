// FAT32 writing for drive B: (MOKI 64 0.27.0). Included inside struct fat32::Fs.
//
// What it can do: write a file (new or replacing one), make a folder, delete a file or an
// empty folder, rename, and move a file or folder to another folder. Long names are written
// with matching 8.3 short names, so Windows, macOS and Linux read the disk as usual.
//
// Order of work, so a power cut never loses the old copy of a file:
//   1. the new data goes into newly allocated clusters,
//   2. then the directory entry is pointed at them,
//   3. and only then are the old clusters freed.
// Both FAT copies are always written the same, because the reading side refuses a disk whose
// copies disagree. Every public call ends with finish(): FAT written, FSInfo updated, disk flushed.

struct Slot {uint64_t lba;uint16_t off;};
struct Found {Entry e{};Slot slots[21]{};unsigned n=0;};   // slots: long-name entries, then the short entry

static void p16(uint8_t*p,uint16_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
static void p32(uint8_t*p,uint32_t v){p16(p,uint16_t(v));p16(p+2,uint16_t(v>>16));}
static void zero(void*p,unsigned n){auto*b=(uint8_t*)p;for(unsigned i=0;i<n;++i)b[i]=0;}
static void copy(void*d,const void*s,unsigned n){auto*a=(uint8_t*)d;auto*b=(const uint8_t*)s;for(unsigned i=0;i<n;++i)a[i]=b[i];}
static unsigned length(const char*s){unsigned n=0;while(s[n])++n;return n;}

bool wsec(uint64_t n,const void*p){
 if(!writable||!dev.write)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
 return n<dev.sectors&&dev.write(dev.context,n,p)?true:fail("FAT32 WRITE FAILED OR OUT OF BOUNDS.");
}
uint64_t fat_lba(unsigned copy_index,uint32_t index)const{return uint64_t(base)+reserved+uint64_t(copy_index)*fatsize+index;}

// ---- one-sector FAT cache, written to every FAT copy ---------------------------------------
uint8_t fc[512]{};uint32_t fc_index=0xffffffff;bool fc_dirty=false;
bool fat_flush(){
 if(!fc_dirty)return true;
 for(unsigned f=0;f<fats;++f){if(!mirrored&&f!=active)continue;if(!wsec(fat_lba(f,fc_index),fc))return false;}
 fc_dirty=false;return true;
}
bool fat_load(uint32_t index){
 if(index==fc_index)return true;
 if(!fat_flush())return false;
 if(!read(fat_lba(active,index),fc)){fc_index=0xffffffff;return false;}
 fc_index=index;return true;
}
bool fat_get(uint32_t c,uint32_t&v){
 if(c<2||c>=clusters+2)return fail("FAT32 CLUSTER OUT OF RANGE.");
 if(bits!=32){uint8_t v2[2];const uint32_t at=bits==16?c*2:c+c/2;for(unsigned i=0;i<2;++i){if(!fat_load((at+i)/512))return false;v2[i]=fc[(at+i)%512];}v=small_value(c,u16(v2));return true;}
 if(!fat_load(c/128))return false;
 v=u32(fc+(c%128)*4)&0x0fffffff;return true;
}
bool fat_put(uint32_t c,uint32_t v){
 if(c<2||c>=clusters+2)return fail("FAT32 CLUSTER OUT OF RANGE.");
 if(bits==16){if(!fat_load(c/256))return false;p16(fc+(c%256)*2,uint16_t(v));fc_dirty=true;return true;}
 if(bits==12){                                                           // one and a half bytes each: the other half belongs to the neighbor
  const uint32_t at=c+c/2;v&=0xfff;if(!fat_load(at/512))return false;
  uint8_t*a=fc+at%512;*a=c&1?uint8_t((*a&0x0f)|v<<4):uint8_t(v);fc_dirty=true;if(!fat_load((at+1)/512))return false;
  a=fc+(at+1)%512;*a=c&1?uint8_t(v>>4):uint8_t((*a&0xf0)|v>>8);fc_dirty=true;return true;}
 if(!fat_load(c/128))return false;
 uint8_t*p=fc+(c%128)*4;p32(p,(u32(p)&0xf0000000)|(v&0x0fffffff));fc_dirty=true;return true;
}
// Ends every change: FAT out, FSInfo hints, disk cache flushed.
bool finish(){
 if(!fat_flush())return false;
 fc_index=0xffffffff;
 uint8_t b[512];
 if(info_sector&&read(uint64_t(base)+info_sector,b)){
  p32(b+488,free_count);p32(b+492,next_free);
  if(!wsec(uint64_t(base)+info_sector,b))return false;
 }
 if(dev.flush&&!dev.flush(dev.context))return fail("FAT32 FLUSH FAILED.");
 return true;
}
// finish() after a failure, keeping the first error message.
bool abandon(){const char*e=error;finish();error=e;return false;}

// ---- clusters ------------------------------------------------------------------------------
bool alloc(uint32_t&out){
 if(free_count==0)return fail("B: IS FULL.");
 uint32_t start=next_free>=2&&next_free<clusters+2?next_free:2;
 for(uint32_t i=0;i<clusters;++i){
  uint32_t c=start+i;if(c>=clusters+2)c-=clusters;
  uint32_t v;if(!fat_get(c,v))return false;
  if(!v){
   if(!fat_put(c,0x0fffffff))return false;
   out=c;next_free=c+1<clusters+2?c+1:2;
   if(free_count!=0xffffffff)--free_count;
   return true;
  }
 }
 free_count=0;return fail("B: IS FULL.");
}
bool free_chain(uint32_t c){
 reset();
 while(c){
  if(!visit(c))return false;
  uint32_t n;if(!fat_get(c,n))return false;
  if(!fat_put(c,0))return false;
  if(free_count!=0xffffffff)++free_count;
  if(n>=0x0ffffff8)break;
  if(n<2||n>=clusters+2)return fail("INVALID FAT32 CHAIN.");
  c=n;
 }
 return true;
}
bool zero_cluster(uint32_t c){uint8_t b[512]{};for(unsigned s=0;s<spc;++s)if(!wsec(clba(c)+s,b))return false;return true;}
// Writes `size` bytes from fn(buffer,n) (fill n<=512 bytes) into a fresh chain; first=0 when empty.
template<class F> bool write_chain(uint32_t size,F fn,uint32_t&first){
 first=0;uint32_t prev=0,remaining=size;
 while(remaining){
  uint32_t c;
  if(!alloc(c)){if(first){const char*e=error;free_chain(first);error=e;first=0;}return false;}
  if(prev){if(!fat_put(prev,c))return false;}else first=c;
  prev=c;
  if(dev.write_run&&spc<=128){                                     // 0.29.5: the cluster in one go
   for(unsigned s=0;s<spc;++s){
    uint8_t*b=run_buffer+s*512;for(unsigned i=0;i<512;++i)b[i]=0;
    unsigned n=remaining<512?remaining:512;
    if(n&&!fn(b,n)){const char*e=error;free_chain(first);first=0;return fail(e&&e[0]?e:"COULD NOT READ THE SOURCE.");}
    remaining-=n;
   }
   if(clba(c)+spc>dev.sectors||!dev.write_run(dev.context,clba(c),spc,run_buffer)){free_chain(first);first=0;return fail("FAT32 WRITE FAILED OR OUT OF BOUNDS.");}
  }else for(unsigned s=0;s<spc;++s){
   uint8_t b[512]{};unsigned n=remaining<512?remaining:512;
   if(n&&!fn(b,n)){const char*e=error;free_chain(first);first=0;return fail(e&&e[0]?e:"COULD NOT READ THE SOURCE.");}
   remaining-=n;
   if(!wsec(clba(c)+s,b)){const char*e=error;free_chain(first);first=0;error=e;return false;}
  }
 }
 return true;
}

// ---- directories ---------------------------------------------------------------------------
// fn(entry,lba,offset) returns 0 to go on, 1 to stop (success) or -1 to stop (failure).
template<class F> bool walk(uint32_t dir,F fn){
 if(!fat_flush())return false;
 reset();uint32_t c=dir;
 while(c){
  if(!visit(c))return false;
  for(unsigned s=0;s<secs(c);++s){
   uint8_t b[512];const uint64_t lba=clba(c)+s;if(!read(lba,b))return false;
   for(unsigned off=0;off<512;off+=32){const int r=fn(b+off,lba,off);if(r)return r>0;}
  }
  uint32_t n;if(!next(c,n))return false;c=n;
 }
 return true;
}
static void short_text(const uint8_t*p,char*out){
 unsigned n=0;for(unsigned i=0;i<8&&p[i]!=' ';++i)out[n++]=char(i==0&&p[0]==5?0xe5:p[i]);
 if(p[8]!=' '){out[n++]='.';for(unsigned i=8;i<11&&p[i]!=' ';++i)out[n++]=char(p[i]);}
 out[n]=0;
}
static uint8_t checksum(const uint8_t*p){uint8_t c=0;for(unsigned i=0;i<11;++i)c=uint8_t((c>>1)|(c<<7))+p[i];return c;}
void fill_entry(const uint8_t*p,Entry&e)const{
 short_text(p,e.alias);e.attributes=p[11];e.created_time=u16(p+14);e.created_date=u16(p+16);
 e.modified_time=u16(p+22);e.modified_date=u16(p+24);e.directory=p[11]&16;
 e.cluster=(bits==32?uint32_t(u16(p+20))<<16:0)|u16(p+26);e.size=u32(p+28);
}
// Finds `want` (long or short name) in `dir`. ok=false only for a disk problem.
bool lookup(uint32_t dir,const char*want,Found&f,bool&hit){
 hit=false;f=Found{};
 Slot run[21];unsigned rn=0,expected=0,count=0;uint16_t lfn[260];uint8_t sum=0;bool valid=false;
 const unsigned offsets[]={1,3,5,7,9,14,16,18,20,22,24,28,30};
 bool ok=walk(dir,[&](const uint8_t*p,uint64_t lba,unsigned off)->int{
  if(!p[0])return 1;
  if(p[0]==0xe5){valid=false;rn=0;return 0;}
  if(p[11]==15){
   const unsigned seq=p[0]&31;
   if(p[0]&64){valid=seq&&seq<=20;count=seq;expected=seq;sum=p[13];rn=0;for(auto&x:lfn)x=0;}
   if(!valid||seq!=expected||!seq||p[13]!=sum||p[0]!=(seq|(seq==count?64:0))){valid=false;rn=0;return 0;}
   for(unsigned i=0;i<13;++i)lfn[(seq-1)*13+i]=u16(p+offsets[i]);
   run[rn++]={lba,uint16_t(off)};--expected;return 0;
  }
  if(p[11]&8){valid=false;rn=0;return 0;}
  char alias[13];short_text(p,alias);
  char name[256];unsigned len=0;bool good=valid&&!expected&&sum==checksum(p);
  if(good){for(unsigned i=0;i<count*13&&lfn[i]&&len<255;++i){if(lfn[i]>126||lfn[i]<32){good=false;break;}name[len++]=char(lfn[i]);}name[len]=0;if(!len)good=false;}
  if(!good){copy(name,alias,length(alias)+1);rn=0;}
  if(!(alias[0]=='.'&&(!alias[1]||(alias[1]=='.'&&!alias[2])))&&(same(name,want)||same(alias,want))){
   hit=true;fill_entry(p,f.e);copy(f.e.name,name,length(name)+1);
   for(unsigned i=0;i<rn;++i)f.slots[f.n++]=run[i];
   f.slots[f.n++]={lba,uint16_t(off)};
   return 1;
  }
  valid=false;rn=0;return 0;
 });
 return ok;
}
bool last_cluster(uint32_t c,uint32_t&last){
 reset();
 for(;;){if(!visit(c))return false;uint32_t n;if(!fat_get(c,n))return false;if(n>=0x0ffffff8){last=c;return true;}if(n<2||n>=clusters+2)return fail("INVALID FAT32 CHAIN.");c=n;}
}
// Finds `need` free slots in a row, growing the directory when it is full.
bool reserve(uint32_t dir,unsigned need,Slot*out){
 unsigned run=0;
 if(!walk(dir,[&](const uint8_t*p,uint64_t lba,unsigned off)->int{
  if(!p[0]||p[0]==0xe5){out[run++]={lba,uint16_t(off)};return run==need?1:0;}
  run=0;return 0;
 }))return false;
 if(run<need&&bits!=32&&dir==root)return fail("THE TOP FOLDER OF THIS DRIVE IS FULL. PUT IT IN A FOLDER.");
 while(run<need){
  uint32_t last,c;
  if(!last_cluster(dir,last))return false;
  if(!alloc(c))return false;
  if(!fat_put(last,c)||!zero_cluster(c))return false;
  for(unsigned s=0;s<spc&&run<need;++s)for(unsigned off=0;off<512&&run<need;off+=32)out[run++]={clba(c)+s,uint16_t(off)};
 }
 return true;
}
bool put_slot(const Slot&s,const uint8_t*e){uint8_t b[512];if(!read(s.lba,b))return false;copy(b+s.off,e,32);return wsec(s.lba,b);}
bool mark_deleted(const Found&f){
 for(unsigned i=0;i<f.n;++i){uint8_t b[512];if(!read(f.slots[i].lba,b))return false;b[f.slots[i].off]=0xe5;if(!wsec(f.slots[i].lba,b))return false;}
 return true;
}

// ---- names ---------------------------------------------------------------------------------
static bool bad_char(char c){return c<32||c>126||c=='"'||c=='*'||c=='/'||c==':'||c=='<'||c=='>'||c=='?'||c=='\\'||c=='|';}
static bool valid_name(const char*n){
 const unsigned len=length(n);
 if(!len||len>255||n[0]==' '||n[len-1]=='.'||n[len-1]==' ')return false;
 if(n[0]=='.'&&(len==1||(len==2&&n[1]=='.')))return false;
 for(unsigned i=0;i<len;++i)if(bad_char(n[i]))return false;
 return true;
}
static bool short_ok(char c){
 if((c>='A'&&c<='Z')||(c>='0'&&c<='9'))return true;
 const char* extra="$%'-_@~`!(){}^#&";for(const char*p=extra;*p;++p)if(*p==c)return true;return false;
}
// A name that is already an upper-case 8.3 name needs no long-name entries.
static bool plain_short(const char*n,uint8_t out[11]){
 for(unsigned i=0;i<11;++i)out[i]=' ';
 unsigned i=0,b=0;
 for(;n[i]&&n[i]!='.';++i){if(b==8||!short_ok(n[i]))return false;out[b++]=uint8_t(n[i]);}
 if(!b)return false;
 if(n[i]=='.'){++i;unsigned e=0;for(;n[i];++i){if(e==3||!short_ok(n[i]))return false;out[8+e++]=uint8_t(n[i]);}if(!e)return false;}
 return true;
}
bool make_alias(uint32_t dir,const char*name,uint8_t out[11],bool&lfn){
 if(plain_short(name,out)){lfn=false;return true;}
 lfn=true;
 const unsigned len=length(name);int dot=-1;for(unsigned i=0;i<len;++i)if(name[i]=='.')dot=int(i);
 if(dot==0)dot=-1;   // ".profile": no extension
 char basepart[9];unsigned bn=0;char ext[4];unsigned en=0;
 for(unsigned i=0;i<(dot<0?len:unsigned(dot))&&bn<8;++i){char c=name[i];if(c==' '||c=='.')continue;if(c>='a'&&c<='z')c=char(c-32);basepart[bn++]=short_ok(c)?c:'_';}
 if(dot>=0)for(unsigned i=unsigned(dot)+1;i<len&&en<3;++i){char c=name[i];if(c==' '||c=='.')continue;if(c>='a'&&c<='z')c=char(c-32);ext[en++]=short_ok(c)?c:'_';}
 if(!bn){copy(basepart,"FILE",4);bn=4;}
 for(unsigned n=1;n<1000000;++n){
  char tail[8];unsigned tn=0;char digits[8];unsigned dn=0;for(unsigned v=n;v;v/=10)digits[dn++]=char('0'+v%10);
  tail[tn++]='~';while(dn)tail[tn++]=digits[--dn];
  unsigned keep=bn;if(keep+tn>8)keep=8-tn;
  char text[13];unsigned t=0;
  for(unsigned i=0;i<11;++i)out[i]=' ';
  for(unsigned i=0;i<keep;++i){out[i]=uint8_t(basepart[i]);text[t++]=basepart[i];}
  for(unsigned i=0;i<tn;++i){out[keep+i]=uint8_t(tail[i]);text[t++]=tail[i];}
  if(en){text[t++]='.';for(unsigned i=0;i<en;++i){out[8+i]=uint8_t(ext[i]);text[t++]=ext[i];}}
  text[t]=0;
  Found f;bool hit;if(!lookup(dir,text,f,hit))return false;
  if(!hit)return true;
 }
 return fail("TOO MANY SIMILAR NAMES IN THIS FOLDER.");
}
uint32_t now_stamp(){return stamp?stamp():(uint32_t((2026-1980)<<9|1<<5|1)<<16);}
// Writes the long-name entries and the short entry for a new item. `tail` is bytes 12..31
// of the short entry (times, cluster, size), already filled in.
bool create_entry(uint32_t dir,const char*name,uint8_t attr,const uint8_t*tail){
 uint8_t alias[11];bool lfn;if(!make_alias(dir,name,alias,lfn))return false;
 const unsigned len=length(name),parts=lfn?(len+12)/13:0;
 Slot slots[21];if(!reserve(dir,parts+1,slots))return false;
 const uint8_t sum=checksum(alias);
 const unsigned offsets[]={1,3,5,7,9,14,16,18,20,22,24,28,30};
 for(unsigned k=0;k<parts;++k){
  const unsigned seq=parts-k;uint8_t e[32]{};
  e[0]=uint8_t(seq|(k==0?64:0));e[11]=15;e[13]=sum;
  for(unsigned i=0;i<13;++i){const unsigned at=(seq-1)*13+i;p16(e+offsets[i],at<len?uint16_t(uint8_t(name[at])):at==len?0:0xffff);}
  if(!put_slot(slots[k],e))return false;
 }
 uint8_t e[32]{};copy(e,alias,11);e[11]=attr;copy(e+12,tail+12,20);
 return put_slot(slots[parts],e);
}
void fill_tail(uint8_t*e,uint32_t cluster,uint32_t size){
 const uint32_t t=now_stamp();
 p16(e+14,uint16_t(t));p16(e+16,uint16_t(t>>16));p16(e+18,uint16_t(t>>16));
 p16(e+20,uint16_t(cluster>>16));p16(e+22,uint16_t(t));p16(e+24,uint16_t(t>>16));p16(e+26,uint16_t(cluster));p32(e+28,size);
}
// Splits "B:\\A\\B\\name" into the folder's first cluster and "name".
bool split(const char*path,uint32_t&dir,char*leaf){
 unsigned n=length(path);if(n>=1024)return fail("PATH TOO LONG.");
 char parent[1024];copy(parent,path,n+1);
 int cut=-1;for(unsigned i=0;i<n;++i)if(parent[i]=='\\'||parent[i]=='/')cut=int(i);
 const char*name;
 if(cut<0){name=parent[0]&&parent[1]==':'?parent+2:parent;}
 else {parent[cut]=0;name=parent+cut+1;}
 const unsigned ln=length(name);if(ln>255)return fail("NAME TOO LONG.");
 copy(leaf,name,ln+1);
 if(!valid_name(leaf))return fail("THAT NAME CANNOT BE USED ON B:. AVOID \" * / : < > ? \\ |.");
 if(cut<0){dir=root;return true;}
 char folder[1024];copy(folder,parent,length(parent)+1);if(!folder[0]||(folder[1]==':'&&!folder[2])){dir=root;return true;}
 Entry e;if(!resolve(folder,e))return false;
 if(!e.directory)return fail("NOT A FAT32 DIRECTORY.");
 dir=e.directory&&e.cluster?e.cluster:root;return true;
}

// ---- what the rest of MOKI 64 calls -------------------------------------------------------
// Writes a whole file, made of `size` bytes from fn(buffer,n). Replaces an existing file.
template<class F> bool write_stream(const char*path,uint32_t size,F fn){
 if(!mounted)return fail(error);
 if(!writable)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
 uint32_t dir;char leaf[256];if(!split(path,dir,leaf))return false;
 Found f;bool hit;if(!lookup(dir,leaf,f,hit))return false;
 if(hit&&f.e.directory)return fail("A FOLDER ON B: ALREADY HAS THAT NAME.");
 if(hit&&(f.e.attributes&1))return fail("THAT FILE ON B: IS MARKED READ-ONLY.");
 // 0.29.5: say "full" straight away, not after searching a nearly full disk cluster by cluster
 // (the free count is a hint on the disk: when it says no, the FAT is counted to be sure)
 {const uint64_t need=(uint64_t(size)+spc*512u-1)/(spc*512u);
  if(free_count==0xffffffff||need>free_count){uint64_t room=0;if(free_bytes(room)&&room/(spc*512u)<need)return fail("B: IS FULL.");}}
 uint32_t first;if(!write_chain(size,fn,first))return abandon();
 if(hit){
  const Slot&s=f.slots[f.n-1];uint8_t b[512];if(!read(s.lba,b))return abandon();
  uint8_t*e=b+s.off;const uint32_t t=now_stamp();
  p16(e+18,uint16_t(t>>16));p16(e+20,uint16_t(first>>16));p16(e+22,uint16_t(t));p16(e+24,uint16_t(t>>16));p16(e+26,uint16_t(first));p32(e+28,size);e[11]|=0x20;
  if(!wsec(s.lba,b))return abandon();
  if(f.e.cluster&&!free_chain(f.e.cluster))return abandon();
 }else{
  uint8_t e[32]{};fill_tail(e,first,size);
  if(!create_entry(dir,leaf,0x20,e)){const char*err=error;if(first)free_chain(first);error=err;return abandon();}
 }
 return finish();
}
bool write_file(const char*path,const void*bytes,uint32_t size){
 const uint8_t*src=(const uint8_t*)bytes;uint32_t at=0;
 return write_stream(path,size,[&](uint8_t*b,unsigned n){copy(b,src+at,n);at+=n;return true;});
}
bool make_dir(const char*path){
 if(!writable)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
 uint32_t dir;char leaf[256];if(!split(path,dir,leaf))return false;
 Found f;bool hit;if(!lookup(dir,leaf,f,hit))return false;
 if(hit)return fail(f.e.directory?"THAT FOLDER ALREADY EXISTS ON B:.":"A FILE ON B: ALREADY HAS THAT NAME.");
 uint32_t c;if(!alloc(c))return abandon();
 if(!zero_cluster(c))return abandon();
 uint8_t b[512]{};uint8_t tail[32]{};fill_tail(tail,c,0);
 for(unsigned i=0;i<11;++i){b[i]=' ';b[32+i]=' ';}
 b[0]='.';b[32]='.';b[33]='.';b[11]=0x10;b[32+11]=0x10;
 copy(b+12,tail+12,20);copy(b+32+12,tail+12,20);
 const uint32_t up=dir==root?0:dir;p16(b+32+20,uint16_t(up>>16));p16(b+32+26,uint16_t(up));
 if(!wsec(clba(c),b))return abandon();
 if(!create_entry(dir,leaf,0x10,tail)){const char*err=error;free_chain(c);error=err;return abandon();}
 return finish();
}
// Deletes a file, or a folder when it is empty.
bool remove(const char*path){
 if(!writable)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
 uint32_t dir;char leaf[256];if(!split(path,dir,leaf))return false;
 Found f;bool hit;if(!lookup(dir,leaf,f,hit))return false;
 if(!hit)return fail("FILE NOT FOUND ON B:.");
 if(f.e.attributes&1)return fail("THAT FILE ON B: IS MARKED READ-ONLY.");
 if(f.e.directory){
  unsigned items=0;
  if(!list(f.e.cluster,[&](const Entry&){++items;return false;}))return false;
  if(items)return fail("THAT FOLDER ON B: IS NOT EMPTY.");
 }
 if(!mark_deleted(f))return abandon();
 if(f.e.cluster&&!free_chain(f.e.cluster))return abandon();
 return finish();
}
// True when folder `dir` is `ancestor` or inside it (follows ".." entries up to the root).
bool inside(uint32_t dir,uint32_t ancestor){
 for(unsigned depth=0;depth<128;++depth){
  if(dir==ancestor)return true;
  if(dir==root||dir<2)return false;
  uint8_t b[512];if(!read(clba(dir),b))return true;   // unsure: refuse the move
  if(b[32]!='.'||b[33]!='.')return false;
  dir=(bits==32?uint32_t(u16(b+32+20))<<16:0)|u16(b+32+26);if(!dir)dir=root;
 }
 return true;
}
// Moves and/or renames: `to` is the full new path (same folder for a rename).
bool move(const char*from,const char*to){
 if(!writable)return fail("B: IS READ-ONLY ON THIS COMPUTER.");
 uint32_t sdir,ddir;char sleaf[256],dleaf[256];
 if(!split(from,sdir,sleaf)||!split(to,ddir,dleaf))return false;
 Found f;bool hit;if(!lookup(sdir,sleaf,f,hit))return false;
 if(!hit)return fail("FILE NOT FOUND ON B:.");
 Found g;bool taken;if(!lookup(ddir,dleaf,g,taken))return false;
 if(taken&&!(sdir==ddir&&g.slots[g.n-1].lba==f.slots[f.n-1].lba&&g.slots[g.n-1].off==f.slots[f.n-1].off))return fail("THAT NAME IS ALREADY USED ON B:.");
 if(f.e.directory&&sdir!=ddir&&inside(ddir,f.e.cluster))return fail("A FOLDER CANNOT GO INSIDE ITSELF.");
 uint8_t b[512];const Slot s=f.slots[f.n-1];if(!read(s.lba,b))return false;
 uint8_t tail[32];copy(tail,b+s.off,32);
 // Free the old name first, so a case-only rename can take the same short name.
 if(!mark_deleted(f))return abandon();
 if(!create_entry(ddir,dleaf,tail[11],tail)){
  // Put the old entries back exactly as they were.
  const char*err=error;
  for(unsigned i=0;i<f.n;++i){uint8_t x[512];if(read(f.slots[i].lba,x)){uint8_t first=0;
   if(i+1==f.n)first=tail[0];
   else {first=uint8_t((f.n-1-i)|(i==0?64:0));}
   x[f.slots[i].off]=first;wsec(f.slots[i].lba,x);}}
  error=err;return abandon();
 }
 if(f.e.directory&&sdir!=ddir&&f.e.cluster){
  uint8_t d[512];if(!read(clba(f.e.cluster),d))return abandon();
  if(d[32]=='.'&&d[33]=='.'){const uint32_t up=ddir==root?0:ddir;p16(d+32+20,uint16_t(up>>16));p16(d+32+26,uint16_t(up));if(!wsec(clba(f.e.cluster),d))return abandon();}
 }
 return finish();
}
// Counts free space by reading the whole FAT (and corrects the FSInfo hint).
bool free_bytes(uint64_t&bytes){
 uint32_t n=0;
 for(uint32_t c=2;c<clusters+2;++c){uint32_t v;if(!fat_get(c,v))return false;if(!v)++n;}
 bytes=uint64_t(n)*spc*512;
 if(writable&&free_count!=n){free_count=n;return finish();}
 fc_index=0xffffffff;return true;
}
// Reads a file 512 bytes at a time, for copies that write while they read (B: to B:, APPEND).
struct Reader {uint32_t c=0;unsigned s=0;uint32_t left=0;};
void open_reader(const Entry&e,Reader&r){r.c=e.cluster;r.s=0;r.left=e.size;}
bool read_next(Reader&r,uint8_t*b,unsigned n){
 if(!r.c||n>r.left)return fail("TRUNCATED FAT32 CHAIN.");
 uint8_t sec[512];if(!sector(r.c,r.s,sec))return false;
 copy(b,sec,n);r.left-=n;
 if(++r.s==spc){r.s=0;if(r.left){uint32_t nx;if(!next(r.c,nx))return false;r.c=nx;}}
 return true;
}
// Copies one file on B: to another path on B:.
bool copy_file(const char*from,const char*to){
 Entry e;if(!resolve(from,e))return false;
 if(e.directory)return fail("ONLY FILES CAN BE COPIED.");
 Reader r;open_reader(e,r);
 return write_stream(to,e.size,[&](uint8_t*b,unsigned n){return read_next(r,b,n);});
}
