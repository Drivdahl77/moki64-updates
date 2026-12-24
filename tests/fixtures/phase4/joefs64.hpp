#pragma once
#include <stdint.h>
#include <stddef.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
// Format v1: little-endian x86-64, whole disk, COW data and alternate CRC snapshots.
namespace jfs {
constexpr uint64_t block_size=4096, disk_blocks=32768, data_start=34;
constexpr unsigned capacity=256;
inline void zero(void* p,size_t n){auto b=(uint8_t*)p;while(n--)*b++=0;}
inline void copy(void* d,const void* s,size_t n){auto a=(uint8_t*)d;auto b=(const uint8_t*)s;while(n--)*a++=*b++;}
inline size_t length(const char* s){size_t n=0;while(s[n])++n;return n;}
inline char fold(char c){return c>='a'&&c<='z'?char(c-32):c;}
inline bool same(const char* a,const char* b){while(*a&&fold(*a)==fold(*b)){++a;++b;}return *a==*b;}
inline uint32_t crc(const void* p,size_t n){auto b=(const uint8_t*)p;uint32_t c=~0u;while(n--){c^=*b++;for(unsigned j=0;j<8;++j)c=(c>>1)^(0xedb88320u&uint32_t(-int(c&1)));}return ~c;}
inline bool name_ok(const char* s){
 size_t n=length(s);if(!n||n>127||s[n-1]==' '||s[n-1]=='.'||same(s,".")||same(s,".."))return false;
 for(size_t i=0;i<n;){unsigned c=(uint8_t)s[i++];if(c<32||c==127)return false;
 if(c<128){if(c=='/'||c=='\\'||c==':'||c=='"'||c=='*'||c=='?'||c=='<'||c=='>'||c=='|')return false;continue;}
 unsigned need=0,min=0,cp=0;
 if(c>=0xc2&&c<=0xdf){need=1;min=0x80;cp=c&31;}
 else if(c>=0xe0&&c<=0xef){need=2;min=0x800;cp=c&15;}
 else if(c>=0xf0&&c<=0xf4){need=3;min=0x10000;cp=c&7;}else return false;
 while(need--){if(i>=n||((uint8_t)s[i]&0xc0)!=0x80)return false;cp=(cp<<6)|((uint8_t)s[i++]&63);}
 if(cp<min||cp>0x10ffff||(cp>=0xd800&&cp<=0xdfff))return false;
 }return true;
}
struct Entry {uint32_t kind,parent;uint64_t size,start,blocks;char name[128];uint8_t reserved[32];};
struct Super {uint64_t magic,version,blocks,unit,features;uint32_t checksum;uint8_t pad[4052];};
constexpr unsigned recovery_capacity=8;
struct Recovery {Entry file;char path[1024];uint64_t deleted,expires;};
struct Bank {uint64_t magic,generation;uint32_t checksum,version;uint64_t retention,last_clock;uint8_t header_pad[4056];Entry entries[capacity];Recovery recovery[recovery_capacity];uint8_t pad[12288-sizeof(Recovery)*recovery_capacity];};
static_assert(sizeof(Entry)==192&&sizeof(Super)==4096&&sizeof(Bank)==65536);
constexpr uint64_t super_magic=0x3134365346454f4aull, bank_magic=0x314b4e414253464aull;
struct Device {void* context;bool(*read)(void*,uint64_t,void*);bool(*write)(void*,uint64_t,const void*);bool(*flush)(void*);};
struct File {unsigned id=capacity;uint64_t position=0,generation=0;bool writable=false;};
struct Fs {
 Device dev{};Bank banks[2]{},work{};Super super{};uint8_t used[disk_blocks]{},scratch[4096]{};
 bool valid[2]{},mounted=false,failed=false;unsigned active=0,cwd=0;const char* error="NO FILESYSTEM MOUNTED.";
 bool fail(const char* s){error=s;return false;}
 bool io_fail(){failed=true;mounted=false;return fail("DISK I/O FAILED. WRITES STOPPED; RESTART TO RECOVER.");}
 bool read(uint64_t b,void* p){return b<disk_blocks&&dev.read(dev.context,b,p);}
 bool write(uint64_t b,const void* p){return b<disk_blocks&&dev.write(dev.context,b,p);}
 bool flush(){return dev.flush(dev.context);}
 bool ready(){return mounted&&!failed?true:fail("NO WRITABLE JOEFS 64 MOUNT. TYPE HELP.");}
 const Recovery* recovery()const{return banks[active].recovery;}
 const Entry* entries()const{return banks[active].entries;}
 int child(unsigned parent,const char* name)const{for(unsigned i=1;i<capacity;++i)if(entries()[i].kind&&entries()[i].parent==parent&&same(entries()[i].name,name))return int(i);return -1;}
 void mark(){zero(used,sizeof used);for(uint64_t b=0;b<data_start;++b)used[b]=1;
 for(unsigned bank=0;bank<2;++bank)if(valid[bank])for(const auto& e:banks[bank].entries)if(e.kind==1)for(uint64_t b=0;b<e.blocks;++b)used[e.start+b]=1;
 for(unsigned bank=0;bank<2;++bank)if(valid[bank]&&banks[bank].version==2)for(const auto& r:banks[bank].recovery)if(r.file.kind)for(uint64_t b=0;b<r.file.blocks;++b)used[r.file.start+b]=1;
 }
 uint64_t free_blocks(){mark();uint64_t n=0;for(auto b:used)if(!b)++n;return n;}
 bool validate(Bank& b){
 uint32_t saved=b.checksum;b.checksum=0;uint32_t actual=crc(&b,sizeof b);b.checksum=saved;
 if(saved!=actual||b.magic!=bank_magic||(b.version!=1&&b.version!=2)||!b.generation)return false;
 if(b.entries[0].kind!=2||b.entries[0].parent||b.entries[0].size||b.entries[0].blocks||b.entries[0].start||b.entries[0].name[0])return false;
 zero(used,sizeof used);
 for(unsigned i=1;i<capacity;++i){auto& e=b.entries[i];if(!e.kind)continue;
 if(e.kind>2||e.parent>=capacity||b.entries[e.parent].kind!=2||e.name[127]||!name_ok(e.name))return false;
 size_t path_bytes=3+length(e.name)+(e.parent?1:0);unsigned parent=e.parent,n=0;while(parent){if(parent==i||++n>=capacity)return false;if(b.entries[parent].name[127])return false;path_bytes+=length(b.entries[parent].name);parent=b.entries[parent].parent;if(parent)++path_bytes;if(parent>=capacity)return false;}
 if(path_bytes>1023)return false;
 for(unsigned j=1;j<i;++j)if(b.entries[j].kind&&b.entries[j].parent==e.parent&&same(b.entries[j].name,e.name))return false;
 if(e.kind==2){if(e.size||e.blocks||e.start)return false;continue;}
 if(e.size>(disk_blocks-data_start)*block_size||e.blocks!=(e.size+block_size-1)/block_size)return false;
 if(!e.blocks){if(e.start)return false;continue;}
 if(e.start<data_start||e.start>=disk_blocks||e.blocks>disk_blocks-e.start)return false;
 for(uint64_t k=0;k<e.blocks;++k){if(used[e.start+k])return false;used[e.start+k]=1;}
 }
 if(b.version==2){
 if(b.retention<1||b.retention>3650)return false;
 for(const auto& r:b.recovery){const auto& e=r.file;if(!e.kind)continue;
 if(e.kind!=1||e.name[127]||!name_ok(e.name)||r.path[1023]||r.path[0]!='C'||r.path[1]!=':'||r.path[2]!='\\'||!r.deleted||r.expires<r.deleted)return false;
 if(e.size>(disk_blocks-data_start)*block_size||e.blocks!=(e.size+block_size-1)/block_size)return false;
 if(!e.blocks){if(e.start)return false;continue;}
 if(e.start<data_start||e.start>=disk_blocks||e.blocks>disk_blocks-e.start)return false;
 for(uint64_t k=0;k<e.blocks;++k){if(used[e.start+k])return false;used[e.start+k]=1;}
 }}return true;
 }
 bool super_ok(Super& s){uint32_t c=s.checksum;s.checksum=0;bool ok=s.magic==super_magic&&s.version==1&&s.blocks==disk_blocks&&s.unit==block_size&&s.features<=1&&crc(&s,sizeof s)==c;s.checksum=c;return ok;}
 bool mount(Device d){dev=d;mounted=false;failed=false;cwd=0;valid[0]=valid[1]=false;
 if(!read(0,&super)||!read(1,scratch))return io_fail();
 bool a=super_ok(super),b=super_ok(*(Super*)scratch);
 if(!a&&!b)return fail("UNKNOWN OR DAMAGED DISK. LEFT UNCHANGED.");
 if(!a&&b)copy(&super,scratch,sizeof super);
 for(unsigned bank=0;bank<2;++bank){auto p=(uint8_t*)&banks[bank];for(unsigned i=0;i<16;++i)if(!read(2+16*bank+i,p+i*block_size))return io_fail();valid[bank]=validate(banks[bank]);}
 if(!valid[0]&&!valid[1])return fail("BOTH METADATA COPIES INVALID. DISK LEFT UNCHANGED.");
 active=valid[1]&&(!valid[0]||banks[1].generation>banks[0].generation)?1:0;
 mounted=true;error=valid[0]&&valid[1]?"JOEFS 64 MOUNTED.":"JOEFS 64 RECOVERED ONE VALID SNAPSHOT.";return true;
 }
 bool commit(){if(!ready())return false;if(banks[active].generation==UINT64_MAX)return fail("GENERATION LIMIT. BACK UP DISK.");
 if(work.version!=2){zero(work.recovery,sizeof work.recovery);work.retention=10;work.last_clock=0;}
 work.magic=bank_magic;work.version=2;work.generation=banks[active].generation+1;work.checksum=0;work.checksum=crc(&work,sizeof work);
 if(!validate(work))return fail("TRANSACTION WOULD CREATE AN INVALID OR OVERLONG PATH. UNCHANGED.");
 // Publish the incompatible-feature guard before the first v2 transaction.
 // Phase 3 kernels refuse both superblocks instead of mounting a stale v1 bank.
 if(super.features==0){super.features=1;super.checksum=0;super.checksum=crc(&super,sizeof super);
 if(!write(1,&super)||!flush()||!write(0,&super)||!flush())return io_fail();}
 unsigned dest=1-active;auto p=(const uint8_t*)&work;
 // Payload first, flush, header last. Old active snapshot remains untouched.
 for(unsigned i=1;i<16;++i)if(!write(2+16*dest+i,p+i*block_size))return io_fail();
 if(!flush()||!write(2+16*dest,p)||!flush())return io_fail();
 for(unsigned i=0;i<16;++i){if(!read(2+16*dest+i,scratch))return io_fail();for(unsigned j=0;j<block_size;++j)if(scratch[j]!=p[i*block_size+j])return io_fail();}
 copy(&banks[dest],&work,sizeof work);valid[dest]=true;active=dest;return true;
 }
 void begin(){copy(&work,&banks[active],sizeof work);}
 bool format_blank(Device d){dev=d;
 // Never format a disk containing any nonzero byte, even if its superblock is blank.
 for(uint64_t b=0;b<disk_blocks;++b){if(!read(b,scratch))return io_fail();for(auto c:scratch)if(c)return fail("FORMAT REFUSED: DISK IS NOT BLANK. USE RESET-DISK.SH FOR BACKUP.");}
 mounted=false;failed=false;zero(&super,sizeof super);super.magic=super_magic;super.version=1;super.blocks=disk_blocks;super.unit=block_size;super.checksum=crc(&super,sizeof super);
 zero(banks,sizeof banks);valid[0]=true;valid[1]=false;active=0;mounted=true;banks[0].entries[0].kind=2;begin();
 const char* names[]={"SYSTEM","BIN","DOCS","TUEY","BUBBA","BASIC","GAMES","TEMP"};
 for(unsigned i=0;i<8;++i){auto& e=work.entries[i+1];e.kind=2;e.parent=(i==3||i==4)?3:0;copy(e.name,names[i],length(names[i])+1);}
 if(!commit())return false;begin();if(!commit())return false;
 // Superblocks publish the format only once the default tree is committed.
 if(!write(1,&super)||!flush()||!write(0,&super)||!flush())return io_fail();
 return mount(d);
 }
 int resolve(const char* path,unsigned from=capacity){if(!mounted){fail("NO FILESYSTEM MOUNTED.");return -1;}unsigned at=from==capacity?cwd:from;
 if(!path)return -1;
 if(path[0]&&path[1]==':'){if(fold(path[0])!='C'){fail("ONLY C: IS AVAILABLE.");return -1;}at=0;path+=2;}
 if(*path=='/'||*path=='\\')at=0;
 while(*path){while(*path=='/'||*path=='\\')++path;if(!*path)break;
 if(entries()[at].kind!=2){fail("NOT A DIRECTORY.");return -1;}
 char part[128];unsigned n=0;while(*path&&*path!='/'&&*path!='\\'){if(n==127){fail("NAME TOO LONG (127 UTF-8 BYTES MAX).");return -1;}part[n++]=*path++;}part[n]=0;
 if(same(part,"."))continue;if(same(part,"..")){at=entries()[at].parent;continue;}
 int next=child(at,part);if(next<0){fail("PATH NOT FOUND.");return -1;}at=unsigned(next);
 }return int(at);
 }
 bool parent(const char* path,unsigned& p,char* name){size_t n=length(path);if(!n||n>=1024||path[n-1]=='/'||path[n-1]=='\\')return fail("INVALID FILE PATH.");
 char prefix[1024];copy(prefix,path,n+1);size_t split=n;while(split&&path[split-1]!='/'&&path[split-1]!='\\'&&path[split-1]!=':')--split;
 if(n-split>127)return fail("NAME TOO LONG (127 UTF-8 BYTES MAX).");copy(name,path+split,n-split+1);if(!name_ok(name))return fail("INVALID FILENAME.");
 prefix[split]=0;int id=resolve(prefix);if(id<0)return false;if(entries()[id].kind!=2)return fail("PARENT IS NOT A DIRECTORY.");p=unsigned(id);
 size_t full=3+length(name)+(p?1:0);unsigned at=p;
 while(at){full+=length(entries()[at].name);at=entries()[at].parent;if(at)++full;}
 if(full>1023)return fail("FULL PATH TOO LONG (1023 UTF-8 BYTES MAX).");return true;
 }
 int slot(){for(unsigned i=1;i<capacity;++i)if(!entries()[i].kind)return int(i);fail("DIRECTORY CATALOG FULL (256 RECORDS INCLUDING ROOT).");return -1;}
 bool create(const char* path,bool directory=false){if(!ready())return false;unsigned p;char name[128];if(!parent(path,p,name))return false;if(child(p,name)>=0)return fail("NAME ALREADY EXISTS.");int id=slot();if(id<0)return false;
 begin();auto& e=work.entries[id];zero(&e,sizeof e);e.kind=directory?2:1;e.parent=p;copy(e.name,name,length(name)+1);return commit();}
 bool chdir(const char* path){int id=resolve(path);if(id<0)return false;if(entries()[id].kind!=2)return fail("NOT A DIRECTORY.");cwd=unsigned(id);return true;}
 bool path(unsigned id,char* out,size_t limit){unsigned stack[capacity],n=0;while(id){if(n==capacity||id>=capacity)return fail("INVALID PATH.");stack[n++]=id;id=entries()[id].parent;}
 size_t pos=0;if(limit<4)return false;out[pos++]='C';out[pos++]=':';out[pos++]='\\';while(n){const char* name=entries()[stack[--n]].name;size_t len=length(name);if(pos+len+(n?1:0)+1>limit)return fail("PATH BUFFER TOO SMALL.");copy(out+pos,name,len);pos+=len;if(n)out[pos++]='\\';}out[pos]=0;return true;}
 bool remove(const char* path,bool directory){if(!ready())return false;int id=resolve(path);if(id<=0)return fail("CANNOT REMOVE ROOT.");if((entries()[id].kind==2)!=directory)return fail("WRONG FILE TYPE.");
 if(directory){for(const auto& e:banks[active].entries)if(e.kind&&e.parent==unsigned(id))return fail("DIRECTORY NOT EMPTY.");if(unsigned(id)==cwd)return fail("CANNOT REMOVE CURRENT DIRECTORY.");}
 begin();zero(&work.entries[id],sizeof(Entry));return commit();}
 bool protected_delete(const char* source,uint64_t now){
 if(!ready())return false;int id=resolve(source);if(id<=0||entries()[id].kind!=1)return fail("DELETE REQUIRES A FILE.");
 if(!now||now<banks[active].last_clock)return fail("CLOCK INVALID OR BACKWARDS. FILE LEFT INTACT.");
 unsigned slot=recovery_capacity;if(banks[active].version==2)for(unsigned i=0;i<recovery_capacity;++i)if(!recovery()[i].file.kind){slot=i;break;}
 if(banks[active].version==1)slot=0;
 if(slot==recovery_capacity)return fail("RECOVERY CATALOG FULL. FILE LEFT INTACT.");
 char original[1024];if(!path(unsigned(id),original,sizeof original))return false;
 begin();if(work.version!=2){zero(work.recovery,sizeof work.recovery);work.retention=10;work.last_clock=0;work.version=2;}
 auto& r=work.recovery[slot];zero(&r,sizeof r);r.file=work.entries[id];copy(r.path,original,length(original)+1);r.deleted=now;
 if(now>UINT64_MAX-work.retention*86400)return fail("CLOCK OUT OF RANGE.");r.expires=now+work.retention*86400;work.last_clock=now;
 zero(&work.entries[id],sizeof(Entry));return commit();
 }
 int recovery_match(const char* query){int found=-1;for(unsigned i=0;i<recovery_capacity;++i)if(banks[active].version==2&&recovery()[i].file.kind&&(same(query,recovery()[i].path)||same(query,recovery()[i].file.name))){if(found>=0){fail("AMBIGUOUS NAME. USE UNDELETE ID DESTINATION.");return -1;}found=int(i);}if(found<0)fail("NO PROTECTED FILE MATCHES.");return found;}
 bool restore(unsigned index,const char* destination=nullptr){
 if(!ready()||index>=recovery_capacity||banks[active].version!=2||!recovery()[index].file.kind)return fail("NO SUCH RECOVERY RECORD.");
 const auto& r=recovery()[index];unsigned p;char name[128];if(!parent(destination?destination:r.path,p,name))return fail("PARENT MISSING OR INVALID. USE UNDELETE ID NEWPATH.");
 if(child(p,name)>=0)return fail("DESTINATION OCCUPIED. USE UNDELETE ID NEWPATH.");int id=slot();if(id<0)return false;
 begin();auto& e=work.entries[id];e=r.file;e.parent=p;zero(e.name,sizeof e.name);copy(e.name,name,length(name)+1);zero(&work.recovery[index],sizeof(Recovery));return commit();
 }
 bool cleanup(uint64_t now){if(!ready())return false;if(banks[active].version!=2)return true;
 if(!now||now<banks[active].last_clock)return fail("CLOCK INVALID OR BACKWARDS. PROTECTION RETAINED.");
 bool expired=false;for(const auto& r:recovery_array())if(r.file.kind&&now>=r.expires)expired=true;
 if(!expired&&now==banks[active].last_clock)return true;begin();for(auto& r:work.recovery)if(r.file.kind&&now>=r.expires)zero(&r,sizeof r);work.last_clock=now;return commit();
 }
 const Recovery (&recovery_array()const)[recovery_capacity]{return banks[active].recovery;}
 bool retention_days(uint64_t days){if(!ready())return false;if(!days||days>3650)return fail("RETENTION MUST BE 1 TO 3650 DAYS.");begin();if(work.version!=2){zero(work.recovery,sizeof work.recovery);work.last_clock=0;work.version=2;}work.retention=days;return commit();}
 // Publish removal before zeroing: interrupted erase can never damage a live fallback file.
 bool purge(const char* source){if(!ready())return false;int id=resolve(source);if(id<=0||entries()[id].kind!=1)return fail("PURGE REQUIRES A FILE.");Entry e=entries()[id];
 if(!remove(source,false))return false;begin();if(!commit())return false;
 // Both snapshots now omit this extent. No intervening allocation occurs.
 zero(scratch,sizeof scratch);for(uint64_t b=0;b<e.blocks;++b)if(!write(e.start+b,scratch))return io_fail();if(!flush())return io_fail();
 for(uint64_t b=0;b<e.blocks;++b){if(!read(e.start+b,scratch))return io_fail();for(auto c:scratch)if(c)return io_fail();}return true;
 }
 bool rename(const char* source,const char* dest,bool overwrite=false,bool same_directory=false){if(!ready())return false;int id=resolve(source);if(id<=0)return fail("INVALID SOURCE.");unsigned p;char name[128];if(!parent(dest,p,name))return false;
 if(same_directory&&p!=entries()[id].parent)return fail("RENAME STAYS IN ONE DIRECTORY. USE MOVE.");
 unsigned ancestor=p;for(unsigned n=0;n<capacity;++n){if(ancestor==unsigned(id))return fail("CANNOT MOVE DIRECTORY INTO ITSELF.");if(!ancestor)break;ancestor=entries()[ancestor].parent;}
 int other=child(p,name);if(other==id){begin();copy(work.entries[id].name,name,length(name)+1);return commit();}
 if(other>=0&&(!overwrite||entries()[other].kind!=1||entries()[id].kind!=1))return fail("DESTINATION EXISTS.");
 begin();if(other>=0)zero(&work.entries[other],sizeof(Entry));auto& e=work.entries[id];e.parent=p;zero(e.name,sizeof e.name);copy(e.name,name,length(name)+1);return commit();}
 uint64_t allocate(uint64_t count){if(!count)return 0;mark();uint64_t run=0;for(uint64_t i=data_start;i<disk_blocks;++i){run=used[i]?0:run+1;if(run==count)return i+1-count;}fail("DISK FULL OR NO LARGE ENOUGH CONTIGUOUS FREE EXTENT.");return UINT64_MAX;}
 bool read_at(unsigned id,uint64_t offset,void* buffer,size_t count){if(!mounted||id>=capacity||entries()[id].kind!=1)return fail("NOT AN OPEN FILE.");auto& e=entries()[id];if(offset>e.size||count>e.size-offset)return fail("READ PAST END OF FILE.");auto out=(uint8_t*)buffer;
 while(count){uint64_t b=offset/block_size;unsigned skip=unsigned(offset%block_size),n=unsigned(block_size-skip);if(n>count)n=unsigned(count);if(!read(e.start+b,scratch))return io_fail();copy(out,scratch+skip,n);offset+=n;out+=n;count-=n;}return true;}
 // Rebuild an entire file into a fresh extent; unchanged source stays intact until commit.
 bool rewrite(unsigned id,uint64_t newsize,uint64_t offset,const void* data,size_t count,int copy_source=-1){if(!ready()||id>=capacity||entries()[id].kind!=1)return fail("NOT A WRITABLE FILE.");if(newsize>(disk_blocks-data_start)*block_size||offset>newsize||count>newsize-offset)return fail("INVALID FILE SIZE OR OFFSET.");
 uint64_t blocks=(newsize+block_size-1)/block_size,start=allocate(blocks);if(start==UINT64_MAX)return false;
 Entry original=entries()[copy_source<0?id:unsigned(copy_source)];uint8_t buffer[4096];
 for(uint64_t b=0;b<blocks;++b){zero(buffer,sizeof buffer);uint64_t pos=b*block_size;
 if(pos<original.size){if(!read(original.start+b,buffer))return io_fail();uint64_t remain=original.size-pos;if(remain<block_size)zero(buffer+remain,block_size-remain);}
 uint64_t low=pos>offset?pos:offset,high=pos+block_size<offset+count?pos+block_size:offset+count;
 if(low<high)copy(buffer+low-pos,(const uint8_t*)data+low-offset,size_t(high-low));
 if(newsize-pos<block_size)zero(buffer+newsize-pos,block_size-(newsize-pos));
 if(!write(start+b,buffer))return io_fail();}
 if(!flush())return io_fail();begin();auto& e=work.entries[id];e.start=start;e.blocks=blocks;e.size=newsize;return commit();}
 bool copy_file(const char* source,const char* dest,bool overwrite=false){if(!ready())return false;int src=resolve(source);if(src<0)return false;if(entries()[src].kind!=1)return fail("COPY SOURCE MUST BE A FILE.");unsigned p;char name[128];if(!parent(dest,p,name))return false;int dst=child(p,name);if(dst==src)return fail("SOURCE AND DESTINATION ARE THE SAME FILE.");
 if(dst>=0&&(!overwrite||entries()[dst].kind!=1))return fail("DESTINATION EXISTS.");if(dst<0){dst=slot();if(dst<0)return false;}
 Entry original=entries()[src];uint64_t start=allocate(original.blocks);if(start==UINT64_MAX)return false;
 for(uint64_t b=0;b<original.blocks;++b)if(!read(original.start+b,scratch)||!write(start+b,scratch))return io_fail();if(!flush())return io_fail();
 begin();auto& e=work.entries[dst];zero(&e,sizeof e);e.kind=1;e.parent=p;e.start=start;e.blocks=original.blocks;e.size=original.size;copy(e.name,name,length(name)+1);return commit();}
 bool open(const char* path,File& f,bool writable=false){int id=resolve(path);if(id<0)return false;if(entries()[id].kind!=1)return fail("NOT A FILE.");f={unsigned(id),0,banks[active].generation,writable};return true;}
 bool handle(File& f){return mounted&&f.id<capacity&&entries()[f.id].kind==1&&f.generation==banks[active].generation?true:fail("STALE OR CLOSED FILE HANDLE. REOPEN FILE.");}
 bool read_file(File& f,void* p,size_t n){if(!handle(f)||!read_at(f.id,f.position,p,n))return false;f.position+=n;return true;}
 bool write_file(File& f,const void* p,size_t n){if(!handle(f)||!f.writable)return fail("FILE NOT OPEN FOR WRITE.");if(n>UINT64_MAX-f.position)return fail("OFFSET OVERFLOW.");uint64_t size=entries()[f.id].size;if(size<f.position+n)size=f.position+n;
 if(!rewrite(f.id,size,f.position,p,n))return false;f.position+=n;f.generation=banks[active].generation;return true;}
 bool append(File& f,const void* p,size_t n){if(!handle(f))return false;f.position=entries()[f.id].size;return write_file(f,p,n);}
 bool truncate(File& f,uint64_t size){if(!handle(f)||!f.writable)return fail("FILE NOT OPEN FOR WRITE.");if(!rewrite(f.id,size,0,nullptr,0))return false;f.generation=banks[active].generation;if(f.position>size)f.position=size;return true;}
 void close(File& f){f=File{};}
};
}

#pragma GCC diagnostic pop
