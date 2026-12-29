#pragma once
#include <stdint.h>
#include <stddef.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
// Format v1: little-endian x86-64, whole disk, COW data and alternate CRC snapshots.
namespace jfs {
// 0.63.0: the disk can grow. A new disk is base_blocks (128 MiB); GROW (storage shell) raises Super.blocks up to the
// partition, never beyond max_blocks (20 GiB). Nothing on the disk moves: the data area just gets longer.
constexpr uint64_t block_size=4096, base_blocks=32768, disk_blocks=base_blocks, max_blocks=5242880, data_start=34;
// 0.90.0: a drive has one of two layouts, named by its superblock (Fs::big). The small one (superblock version 1) is what every MOKI 64 up to
// 0.89.1 knows: 255 files and folders, 8 deleted files kept. The big one (version 2) has 8191 and 64. The two snapshots then sit in the
// data area, where the superblock says. In memory there is one shape, Bank, with room for the big one; pack and unpack turn it into the small
// one. A drive only changes when somebody asks (more_files; back again: fewer_files), because an older MOKI 64 cannot open the big layout.
constexpr unsigned capacity=8192,small_capacity=256;
constexpr unsigned max_depth=512;                      // a full path has at most 1023 bytes, so never more folders than this inside each other
inline void zero(void* p,size_t n){auto b=(uint8_t*)p;while(n--)*b++=0;}
inline void copy(void* d,const void* s,size_t n){auto a=(uint8_t*)d;auto b=(const uint8_t*)s;while(n--)*a++=*b++;}
inline size_t length(const char* s){size_t n=0;while(s[n])++n;return n;}
inline char fold(char c){return c>='a'&&c<='z'?char(c-32):c;}
inline bool same(const char* a,const char* b){while(*a&&fold(*a)==fold(*b)){++a;++b;}return *a==*b;}
// CRC-32, eight bytes at a time (the big layout has 1.6 MB of notes to add up at every change).
struct CrcTable{uint32_t t[8][256];constexpr CrcTable():t{}{for(unsigned i=0;i<256;++i){uint32_t c=i;for(unsigned j=0;j<8;++j)c=(c>>1)^(0xedb88320u&uint32_t(-int(c&1)));t[0][i]=c;}
 for(unsigned k=1;k<8;++k)for(unsigned i=0;i<256;++i)t[k][i]=(t[k-1][i]>>8)^t[0][t[k-1][i]&255];}};
inline constexpr CrcTable crc_table{};
inline uint32_t crc_update(uint32_t c,const void* p,size_t n){auto b=(const uint8_t*)p;const auto& t=crc_table.t;
 while(n>=8){const uint32_t x=c^(uint32_t(b[0])|uint32_t(b[1])<<8|uint32_t(b[2])<<16|uint32_t(b[3])<<24);
  c=t[7][x&255]^t[6][(x>>8)&255]^t[5][(x>>16)&255]^t[4][x>>24]^t[3][b[4]]^t[2][b[5]]^t[1][b[6]]^t[0][b[7]];b+=8;n-=8;}
 while(n--)c=(c>>8)^t[0][(c^*b++)&255];return c;}
inline uint32_t crc(const void* p,size_t n){return ~crc_update(~0u,p,n);}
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
// 0.27.0: dates live in the first 16 reserved bytes (UTC seconds since 1970; 0 = not known, as on
// every file made before 0.27.0). Older kernels ignore these bytes, so the disk layout is unchanged.
inline uint64_t get64(const uint8_t* p){uint64_t v=0;for(unsigned i=0;i<8;++i)v|=uint64_t(p[i])<<(8*i);return v;}
inline void put64(uint8_t* p,uint64_t v){for(unsigned i=0;i<8;++i)p[i]=uint8_t(v>>(8*i));}
inline uint64_t created(const Entry& e){return get64(e.reserved);}
inline uint64_t modified(const Entry& e){return get64(e.reserved+8);}
// 0.46.0: attributes live in reserved[16] with the same bit values DIR /A already uses (R=1, H=2, S=4, A=0x20).
// Older kernels ignore the byte. A system (S) file has a spare copy in the hidden SPARE folder; the spare's
// own reserved bytes hold the file's CRC (20..23) and its attributes (24).
constexpr uint8_t attr_readonly=0x01,attr_hidden=0x02,attr_system=0x04,attr_archive=0x20,attr_mask=0x27;
inline uint8_t attrs(const Entry& e){return e.reserved[16]&attr_mask;}
inline uint32_t get32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline void put32(uint8_t* p,uint32_t v){for(unsigned i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
constexpr const char* spare_dir_name="SPARE";
// bank_blocks to notes: only in the big layout (zero in the small one).
struct Super {uint64_t magic,version,blocks,unit,features;uint32_t checksum,bank_blocks;uint64_t bank_at[2];uint32_t entries,records,notes;uint8_t pad[4020];};
constexpr unsigned recovery_capacity=64,small_recovery=8;
struct Recovery {Entry file;char path[1024];uint64_t deleted,expires;};
struct SmallBank {uint64_t magic,generation;uint32_t checksum,version;uint64_t retention,last_clock;uint8_t header_pad[4056];Entry entries[small_capacity];Recovery recovery[small_recovery];uint8_t pad[12288-sizeof(Recovery)*small_recovery];};
static_assert(sizeof(Entry)==192&&sizeof(Super)==4096&&sizeof(SmallBank)==65536);
// 0.66.67: when a file's UNDELETE protection runs out, a short note of where its data sat is kept in the Bank's spare bytes (the old
// kernels leave them alone and copy them along, so the disk layout is unchanged). UNDELETE /OLD can bring the file back while nothing has
// been written over that space. The data itself is not touched when protection ends; only a newer file taking the space ruins it.
constexpr unsigned tomb_capacity=64,small_tombs=11;
constexpr uint32_t tomb_magic=0x424d4f54u;   // "TOMB"
struct Tomb {uint32_t magic,spare;uint64_t start,blocks,size,deleted;uint8_t reserved[32];char path[136];};
static_assert(sizeof(Tomb)*small_tombs<=12288-sizeof(Recovery)*small_recovery);
struct Bank {uint64_t magic,generation;uint32_t checksum,version;uint64_t retention,last_clock;uint8_t header_pad[4056];Entry entries[capacity];Recovery recovery[recovery_capacity];Tomb tombs[tomb_capacity];uint8_t pad[2048];};
constexpr unsigned bank_blocks=sizeof(Bank)/4096;
static_assert(sizeof(Bank)%4096==0&&sizeof(Tomb)==208&&capacity<=65535);
constexpr uint64_t super_magic=0x3134365346454f4aull, bank_magic=0x314b4e414253464aull, big_bank_magic=0x324b4e414253464aull;
// 0.63.6: read_n/write_n (optional) move several blocks in one command; without them the blocks go one at a time.
struct Device {void* context;bool(*read)(void*,uint64_t,void*);bool(*write)(void*,uint64_t,const void*);bool(*flush)(void*);bool(*read_n)(void*,uint64_t,unsigned,void*)=nullptr;bool(*write_n)(void*,uint64_t,unsigned,const void*)=nullptr;};
constexpr unsigned run_blocks=16;
struct File {unsigned id=capacity;uint64_t position=0,generation=0;bool writable=false;};
struct Accounting {
 uint64_t live_bytes=0,protected_bytes=0,live=0,protected_blocks=0,fallback=0,metadata=data_start,available=0,total=disk_blocks;
 unsigned files=0,directories=0,records=0;
 bool reconciles()const{return live+protected_blocks+fallback+metadata+available==total;}
};
struct Fs {
 Device dev{};Bank banks[2]{},work{};SmallBank small{};Super super{};
 bool big=false,super_split=false;uint64_t bank_at[2]{2,18};unsigned top=1;      // big: which layout this drive has. top: one past the last entry in use
 uint16_t name_first[16384]{},name_next[capacity]{};                              // to find two equal names in one folder quickly
 uint8_t used[max_blocks]{};alignas(16) uint8_t scratch[4096]{};uint64_t nb=base_blocks;   // nb: blocks this disk has (from its superblock)

 bool super_valid[2]{};const char* super_error[2]{"NOT CHECKED","NOT CHECKED"};const char* bank_error[2]{"NOT CHECKED","NOT CHECKED"};unsigned bank_record[2]{},bank_related[2]{};
 const char* validation_error="NOT CHECKED";unsigned validation_record=0,validation_related=0;
 bool valid[2]{},mounted=false,failed=false;unsigned active=0,cwd=0;const char* error="NO FILESYSTEM MOUNTED.";
 uint64_t(*clock)()=nullptr;   // UTC seconds for file dates (0.27.0); set by the kernel
 bool fail(const char* s){error=s;return false;}
 bool bypass=false;   // internal spare-copy repairs may write protected files
 bool(*policy)(const char* full_path,bool write)=nullptr;   // 0.55.0 accounts: who may touch this path (null = everyone)
 bool allow_path(const char* full,bool write){if(bypass||!policy||policy(full,write))return true;return fail("ACCESS DENIED. THAT BELONGS TO ANOTHER ACCOUNT OR NEEDS A HIGHER LEVEL.");}
 bool allow_id(unsigned id,bool write){if(bypass||!policy)return true;char full[1100];if(!path(id,full,sizeof full))return false;return allow_path(full,write);}
 bool allow_in(unsigned dir,const char* name,bool write){if(bypass||!policy)return true;char full[1100];if(!path(dir,full,sizeof full-130))return false;size_t n=length(full);if(n&&full[n-1]!='\\'){full[n++]='\\';}copy(full+n,name,length(name)+1);return allow_path(full,write);}
 bool io_fail(){failed=true;mounted=false;return fail("DISK I/O FAILED. WRITES STOPPED; RESTART TO RECOVER.");}
 bool read(uint64_t b,void* p){return b<nb&&dev.read(dev.context,b,p);}
 bool write(uint64_t b,const void* p){return b<nb&&dev.write(dev.context,b,p);}
 alignas(16) uint8_t bulk[run_blocks*4096],bulk2[run_blocks*4096];
 bool write_run(uint64_t b,unsigned n,const void* p){if(b+n>nb)return false;if(dev.write_n)return dev.write_n(dev.context,b,n,p);for(unsigned i=0;i<n;++i)if(!dev.write(dev.context,b+i,(const uint8_t*)p+size_t(i)*4096))return false;return true;}
 bool read_run(uint64_t b,unsigned n,void* p){if(b+n>nb)return false;if(dev.read_n)return dev.read_n(dev.context,b,n,p);for(unsigned i=0;i<n;++i)if(!dev.read(dev.context,b+i,(uint8_t*)p+size_t(i)*4096))return false;return true;}
 bool flush(){return dev.flush(dev.context);}
 bool frozen=false;   // 0.110.0: an image of the drive is being made; nothing may change meanwhile
 bool ready(){return !mounted||failed?fail("NO WRITABLE JOEFS 64 MOUNT. TYPE HELP."):frozen?fail("DRIVE C HOLDS STILL WHILE ITS IMAGE IS MADE. TRY AGAIN IN A MOMENT."):true;}
 unsigned entry_limit()const{return big?capacity:small_capacity;}               // how many entries this drive has (the root is one)
 unsigned recovery_limit()const{return big?recovery_capacity:small_recovery;}
 unsigned tomb_limit()const{return big?tomb_capacity:small_tombs;}
 unsigned end()const{return top;}                                                // for a walk through entries(): nothing is in use from here on
 void find_top(){top=1;for(unsigned i=capacity;i-->1;)if(banks[active].entries[i].kind){top=i+1;break;}}
 static void copy_bank(Bank& d,const Bank& s){auto a=(uint64_t*)(void*)&d;auto b=(const uint64_t*)(const void*)&s;for(size_t i=0;i<sizeof(Bank)/8;++i)a[i]=b[i];}
 static void unpack(const SmallBank& s,Bank& b){zero(&b,sizeof b);b.magic=s.magic;b.generation=s.generation;b.checksum=s.checksum;b.version=s.version;b.retention=s.retention;b.last_clock=s.last_clock;
  copy(b.entries,s.entries,sizeof s.entries);copy(b.recovery,s.recovery,sizeof s.recovery);
  for(unsigned i=0;i<small_tombs;++i){copy(&b.tombs[i],s.pad+i*sizeof(Tomb),sizeof(Tomb));if(b.tombs[i].magic!=tomb_magic)zero(&b.tombs[i],sizeof(Tomb));}}
 static void pack(const Bank& b,SmallBank& s){zero(&s,sizeof s);s.magic=b.magic;s.generation=b.generation;s.version=b.version;s.retention=b.retention;s.last_clock=b.last_clock;
  copy(s.entries,b.entries,sizeof s.entries);copy(s.recovery,b.recovery,sizeof s.recovery);copy(s.pad,b.tombs,sizeof(Tomb)*small_tombs);s.checksum=crc(&s,sizeof s);}
 void mark_metadata(){for(uint64_t b=0;b<data_start;++b)used[b]=1;if(big)for(unsigned k=0;k<2;++k)for(uint64_t b=0;b<bank_blocks;++b)used[bank_at[k]+b]=1;}
 const Recovery* recovery()const{return banks[active].recovery;}
 const Entry* entries()const{return banks[active].entries;}
 int child(unsigned parent,const char* name)const{for(unsigned i=1;i<top;++i)if(entries()[i].kind&&entries()[i].parent==parent&&same(entries()[i].name,name))return int(i);return -1;}
 void mark(){zero(used,size_t(nb));mark_metadata();
 for(unsigned bank=0;bank<2;++bank)if(valid[bank])for(const auto& e:banks[bank].entries)if(e.kind==1)for(uint64_t b=0;b<e.blocks;++b)used[e.start+b]=1;
 for(unsigned bank=0;bank<2;++bank)if(valid[bank]&&banks[bank].version==2)for(const auto& r:banks[bank].recovery)if(r.file.kind)for(uint64_t b=0;b<r.file.blocks;++b)used[r.file.start+b]=1;
 }
 uint64_t free_blocks(){mark();uint64_t n=0;for(uint64_t i=0;i<nb;++i)if(!used[i])++n;return n;}
 // sum_ok: whether the checksum was right (it is over the bytes on the disk, which differ from a Bank in the small layout).
 bool validate(Bank& b,bool sum_ok){
 validation_error="VALID";validation_record=validation_related=0;
 auto bad=[&](const char* message,unsigned record=0,unsigned related=0){validation_error=message;validation_record=record;validation_related=related;return false;};
 if(!sum_ok)return bad("METADATA CRC MISMATCH");
 if(b.magic!=(big?big_bank_magic:bank_magic))return bad("METADATA MAGIC MISMATCH");
 if(b.version!=1&&b.version!=2)return bad("UNSUPPORTED METADATA VERSION");
 if(!b.generation)return bad("ZERO SNAPSHOT GENERATION");
 if(b.entries[0].kind!=2||b.entries[0].parent||b.entries[0].size||b.entries[0].blocks||b.entries[0].start||b.entries[0].name[0])return bad("INVALID ROOT ENTRY");
 zero(used,size_t(nb));if(big)mark_metadata();zero(name_first,sizeof name_first);
 for(unsigned i=1;i<capacity;++i){auto& e=b.entries[i];if(!e.kind)continue;
 if(e.kind>2)return bad("INVALID ENTRY TYPE",i);
 if(e.parent>=capacity||b.entries[e.parent].kind!=2)return bad("INVALID PARENT DIRECTORY",i,e.parent);
 if(e.name[127]||!name_ok(e.name))return bad("INVALID FILENAME",i);
 size_t path_bytes=3+length(e.name)+(e.parent?1:0);unsigned parent=e.parent,n=0;
 while(parent){if(parent==i||++n>=capacity)return bad("DIRECTORY CYCLE",i,parent);if(b.entries[parent].name[127])return bad("UNTERMINATED PARENT NAME",i,parent);path_bytes+=length(b.entries[parent].name);parent=b.entries[parent].parent;if(parent)++path_bytes;if(parent>=capacity)return bad("PARENT OUT OF RANGE",i,parent);}
 if(path_bytes>1023)return bad("FULL PATH TOO LONG",i);
 {uint32_t h=2166136261u^(e.parent*2654435761u);for(const char* q=e.name;*q;++q)h=(h^uint8_t(fold(*q)))*16777619u;h=(h^(h>>16))&16383;
 for(unsigned j=name_first[h];j;j=name_next[j])if(b.entries[j].parent==e.parent&&same(b.entries[j].name,e.name))return bad("DUPLICATE NAME IN DIRECTORY",i,j);
 name_next[i]=name_first[h];name_first[h]=uint16_t(i);}
 if(e.kind==2){if(e.size||e.blocks||e.start)return bad("DIRECTORY HAS DATA EXTENT",i);continue;}
 if(e.size>(nb-data_start)*block_size||e.blocks!=(e.size+block_size-1)/block_size)return bad("FILE LENGTH AND BLOCK COUNT DISAGREE",i);
 if(!e.blocks){if(e.start)return bad("EMPTY FILE HAS EXTENT",i);continue;}
 if(e.start<data_start||e.start>=nb||e.blocks>nb-e.start)return bad("FILE EXTENT OUT OF DATA RANGE",i);
 for(uint64_t k=0;k<e.blocks;++k){if(used[e.start+k])return bad("DUPLICATE BLOCK OWNERSHIP",i,unsigned(e.start+k));used[e.start+k]=1;}
 }
 if(b.version==2){
 if(b.retention<1||b.retention>3650)return bad("INVALID RETENTION DAYS");
 for(unsigned i=0;i<recovery_capacity;++i){const auto& r=b.recovery[i];const auto& e=r.file;if(!e.kind)continue;
 unsigned record=capacity+i;
 if(e.kind!=1||e.name[127]||!name_ok(e.name))return bad("INVALID RECOVERY FILE",record);
 if(r.path[1023]||r.path[0]!='C'||r.path[1]!=':'||r.path[2]!='\\')return bad("INVALID RECOVERY PATH",record);
 // Recovery paths are durable identities; reject malformed components and mismatched leaves.
 const char* part=r.path+3;char component[128];
 while(*part){unsigned n=0;while(*part&&*part!='\\'){if(n==127)return bad("RECOVERY COMPONENT TOO LONG",record);component[n++]=*part++;}component[n]=0;
 if(!name_ok(component))return bad("INVALID RECOVERY PATH COMPONENT",record);
 if(!*part){if(!same(component,e.name))return bad("RECOVERY PATH AND NAME DISAGREE",record);break;}
 ++part;if(!*part)return bad("RECOVERY PATH HAS TRAILING SEPARATOR",record);}
 if(!r.path[3])return bad("RECOVERY PATH HAS NO FILENAME",record);
 if(!r.deleted||r.deleted>b.last_clock||r.expires<=r.deleted||r.expires-r.deleted>3650ull*86400)return bad("INVALID RECOVERY TIMESTAMPS",record);
 if(e.size>(nb-data_start)*block_size||e.blocks!=(e.size+block_size-1)/block_size)return bad("RECOVERY LENGTH AND BLOCK COUNT DISAGREE",record);
 if(!e.blocks){if(e.start)return bad("EMPTY RECOVERY FILE HAS EXTENT",record);continue;}
 if(e.start<data_start||e.start>=nb||e.blocks>nb-e.start)return bad("RECOVERY EXTENT OUT OF DATA RANGE",record);
 for(uint64_t k=0;k<e.blocks;++k){if(used[e.start+k])return bad("RECOVERY BLOCK ALREADY OWNED",record,unsigned(e.start+k));used[e.start+k]=1;}
 }}return true;
 }
 Accounting accounting(){Accounting a;if(!mounted)return a;zero(used,size_t(nb));mark_metadata();if(big)a.metadata+=2*bank_blocks;
 for(unsigned i=1;i<top;++i){const auto& e=entries()[i];if(e.kind==2)++a.directories;if(e.kind!=1)continue;++a.files;a.live_bytes+=e.size;for(uint64_t b=0;b<e.blocks;++b)used[e.start+b]=2;}
 if(banks[active].version==2)for(const auto& r:recovery_array())if(r.file.kind){++a.records;a.protected_bytes+=r.file.size;for(uint64_t b=0;b<r.file.blocks;++b)used[r.file.start+b]=3;}
 for(unsigned bank=0;bank<2;++bank)if(valid[bank]){
 for(const auto& e:banks[bank].entries)if(e.kind==1)for(uint64_t b=0;b<e.blocks;++b)if(!used[e.start+b])used[e.start+b]=4;
 if(banks[bank].version==2)for(const auto& r:banks[bank].recovery)if(r.file.kind)for(uint64_t b=0;b<r.file.blocks;++b)if(!used[r.file.start+b])used[r.file.start+b]=4;
 }
 a.total=nb;for(uint64_t b=data_start;b<nb;++b){if(used[b]==2)++a.live;else if(used[b]==3)++a.protected_blocks;else if(used[b]==4)++a.fallback;else if(!used[b])++a.available;}return a;
 }
 const char* super_problem(Super& s){uint32_t saved=s.checksum;s.checksum=0;uint32_t actual=crc(&s,sizeof s);s.checksum=saved;
 if(saved!=actual)return "SUPERBLOCK CRC MISMATCH";
 if(s.magic!=super_magic)return "SUPERBLOCK MAGIC MISMATCH";
 if(s.version!=1&&s.version!=2)return "UNSUPPORTED SUPERBLOCK VERSION";
 if(s.blocks<base_blocks||s.blocks>max_blocks||s.unit!=block_size)return "UNSUPPORTED DISK GEOMETRY";
 if(s.version==1)return s.features>1?"UNSUPPORTED FILESYSTEM FEATURES":nullptr;
 if(s.features!=2)return "UNSUPPORTED FILESYSTEM FEATURES";
 if(s.bank_blocks!=bank_blocks||s.entries!=capacity||s.records!=recovery_capacity||s.notes!=tomb_capacity)return "UNSUPPORTED FILE LIST SIZE";
 for(unsigned k=0;k<2;++k)if(s.bank_at[k]<data_start||s.bank_at[k]>=s.blocks||s.blocks-s.bank_at[k]<bank_blocks)return "FILE LIST OUT OF RANGE";
 if(s.bank_at[0]<s.bank_at[1]+bank_blocks&&s.bank_at[1]<s.bank_at[0]+bank_blocks)return "FILE LISTS OVERLAP";
 return nullptr;
 }
 bool super_ok(Super& s){return !super_problem(s);}
 bool mount(Device d){dev=d;nb=base_blocks;mounted=false;failed=false;cwd=0;valid[0]=valid[1]=false;super_valid[0]=super_valid[1]=false;super_error[0]=super_error[1]="NOT CHECKED";bank_error[0]=bank_error[1]="NOT CHECKED";bank_record[0]=bank_record[1]=bank_related[0]=bank_related[1]=0;
 if(!read(0,&super)||!read(1,scratch))return io_fail();
 super_error[0]=super_problem(super);super_error[1]=super_problem(*(Super*)scratch);bool a=!super_error[0],b=!super_error[1];super_valid[0]=a;super_valid[1]=b;
 if(!a&&!b)return fail("UNKNOWN OR DAMAGED DISK. LEFT UNCHANGED.");
 super_split=false;if(a&&b)for(unsigned i=0;i<4096&&!super_split;++i)super_split=scratch[i]!=((const uint8_t*)&super)[i];
 if(!a&&b)copy(&super,scratch,sizeof super);
 big=super.version==2;bank_at[0]=big?super.bank_at[0]:2;bank_at[1]=big?super.bank_at[1]:18;
 nb=super.blocks;   // 0.63.0: a grown disk is longer than base_blocks
 for(unsigned bank=0;bank<2;++bank){bool sum_ok;auto& t=banks[bank];
 if(big){if(!read_blocks(bank_at[bank],bank_blocks,(uint8_t*)&t))return io_fail();const uint32_t saved=t.checksum;t.checksum=0;sum_ok=saved==crc(&t,sizeof t);t.checksum=saved;}
 else {if(!read_blocks(bank_at[bank],16,(uint8_t*)&small))return io_fail();const uint32_t saved=small.checksum;small.checksum=0;sum_ok=saved==crc(&small,sizeof small);small.checksum=saved;unpack(small,t);}
 valid[bank]=validate(t,sum_ok);bank_error[bank]=validation_error;bank_record[bank]=validation_record;bank_related[bank]=validation_related;}
 if(!valid[0]&&!valid[1])return fail("BOTH METADATA COPIES INVALID. DISK LEFT UNCHANGED.");
 active=valid[1]&&(!valid[0]||banks[1].generation>banks[0].generation)?1:0;
 find_top();mounted=true;error=valid[0]&&valid[1]?"JOEFS 64 MOUNTED.":"JOEFS 64 RECOVERED ONE VALID SNAPSHOT.";return true;
 }
 // Stamps entries this transaction creates or changes (0.27.0). Renames keep their dates.
 void stamp_dates(){
  const uint64_t now=clock?clock():0;if(!now)return;
  for(unsigned i=1;i<entry_limit();++i){
   auto& w=work.entries[i];if(!w.kind)continue;const auto& o=banks[active].entries[i];
   if(o.kind!=w.kind){   // new here (a restored file keeps the dates it had)
    if(!created(w))put64(w.reserved,now);
    if(!modified(w))put64(w.reserved+8,now);
    continue;
   }
   // Same item: keep the old dates unless the caller rebuilt the entry, and move "modified"
   // when the contents changed. A file from before 0.27.0 keeps an unknown creation date.
   if(!created(w))put64(w.reserved,created(o));
   if(o.start!=w.start||o.size!=w.size||o.blocks!=w.blocks)put64(w.reserved+8,now);
   else if(!modified(w))put64(w.reserved+8,modified(o));
  }
 }
 bool commit(){if(!ready())return false;if(banks[active].generation==UINT64_MAX)return fail("GENERATION LIMIT. BACK UP DISK.");
 stamp_dates();
 if(work.version!=2){zero(work.recovery,sizeof work.recovery);work.retention=10;work.last_clock=0;}
 seal(banks[active].generation+1);
 if(!validate(work,true))return fail("TRANSACTION WOULD CREATE AN INVALID OR OVERLONG PATH. UNCHANGED.");
 // Publish the incompatible-feature guard before the first v2 transaction.
 // Phase 3 kernels refuse both superblocks instead of mounting a stale v1 bank.
 if(super.features==0){super.features=1;super.checksum=0;super.checksum=crc(&super,sizeof super);
 if(!write(1,&super)||!flush()||!write(0,&super)||!flush())return io_fail();super_split=false;}
 // 0.90.0: the power went off between the two superblocks of more_files or fewer_files: the second is made like the first, which counts.
 if(super_split){if(!write(1,&super)||!flush())return io_fail();super_split=false;}
 unsigned dest=1-active;if(!write_bank(dest,valid[dest]))return io_fail();
 copy_bank(banks[dest],work);valid[dest]=true;active=dest;find_top();return true;
 }
 // Makes `work` ready to be written as this generation. In the small layout the bytes for the disk are then in `small`.
 void seal(uint64_t generation){work.magic=big?big_bank_magic:bank_magic;work.version=2;work.generation=generation;work.checksum=0;
  if(big)work.checksum=crc(&work,sizeof work);else {pack(work,small);work.checksum=small.checksum;}}
 // Writes `work` as snapshot `dest`. Payload first, flush, header last. The other snapshot remains untouched. In the big layout only the blocks that
 // differ from what the disk has there are written (known: `dest` is valid, so banks[dest] is what it holds); all of it is read back.
 bool write_bank(unsigned dest,bool known){
  const uint64_t at=bank_at[dest];const auto p=big?(const uint8_t*)&work:(const uint8_t*)&small;const unsigned n=big?bank_blocks:16;
  if(!big){for(unsigned i=1;i<n;++i)if(!write(at+i,p+i*block_size))return false;}
  else for(unsigned i=1;i<n;){
   if(known&&!differs(p,(const uint8_t*)&banks[dest],i)){++i;continue;}
   unsigned k=1;while(k<run_blocks&&i+k<n&&(!known||differs(p,(const uint8_t*)&banks[dest],i+k)))++k;
   if(!write_run(at+i,k,p+size_t(i)*block_size))return false;
   i+=k;}
  if(!flush()||!write(at,p)||!flush())return false;
  for(unsigned i=0;i<n;i+=run_blocks){const unsigned k=n-i<run_blocks?n-i:run_blocks;if(!read_run(at+i,k,bulk))return false;
   const auto q=(const uint64_t*)(const void*)bulk;const auto w=(const uint64_t*)(const void*)(p+size_t(i)*block_size);
   for(size_t j=0;j<size_t(k)*block_size/8;++j)if(q[j]!=w[j])return false;}
  return true;
 }
 static bool differs(const uint8_t* a,const uint8_t* b,unsigned block){
  const auto x=(const uint64_t*)(const void*)(a+size_t(block)*block_size);const auto y=(const uint64_t*)(const void*)(b+size_t(block)*block_size);
  for(unsigned j=0;j<block_size/8;++j)if(x[j]!=y[j])return true;
  return false;}
 bool read_blocks(uint64_t at,unsigned n,uint8_t* p){for(unsigned i=0;i<n;i+=run_blocks){const unsigned k=n-i<run_blocks?n-i:run_blocks;if(!read_run(at+i,k,p+size_t(i)*block_size))return false;}return true;}
 // Writes a superblock to both places and reads both back. first: the place that is written first.
 bool write_supers(const Super& s,unsigned first){
  if(!write(first,&s)||!flush()||!write(1-first,&s)||!flush())return false;
  for(unsigned k=0;k<2;++k){if(!read(k,scratch))return false;for(unsigned j=0;j<block_size;++j)if(scratch[j]!=((const uint8_t*)&s)[j])return false;}
  super_valid[0]=super_valid[1]=true;super_error[0]=super_error[1]=nullptr;super_split=false;return true;}
 // ---- 0.90.0: from the small layout to the big one, and back ----------------------------------------------------------------------
 // No file moves. Both new snapshots are written into free space and read back; only then do the superblocks change, one at a time. mount takes
 // superblock 0 when it is good, so it goes last here: until then every MOKI 64, old or new, sees the drive as it was. The two small
 // snapshots stay where they are, untouched and reserved.
 bool more_files(){
  if(!ready())return false;
  if(big)return fail("DRIVE C ALREADY HAS ROOM FOR 8191 FILES AND FOLDERS.");
  const uint64_t g=banks[active].generation;if(g>=UINT64_MAX-2)return fail("GENERATION LIMIT. BACK UP DISK.");
  const uint64_t at=allocate(2*bank_blocks);if(at==UINT64_MAX)return false;
  begin();if(work.version!=2){zero(work.recovery,sizeof work.recovery);work.retention=10;work.last_clock=0;}
  big=true;bank_at[0]=at;bank_at[1]=at+bank_blocks;
  for(unsigned k=0;k<2;++k){seal(g+1+k);
   if(!validate(work,true)){big=false;bank_at[0]=2;bank_at[1]=18;return fail("THE FILE LIST DID NOT PASS ITS CHECK. NOTHING CHANGED.");}
   if(!write_bank(k,false))return io_fail();
   copy_bank(banks[k],work);}
  Super s=super;s.version=2;s.features=2;s.bank_blocks=bank_blocks;s.bank_at[0]=bank_at[0];s.bank_at[1]=bank_at[1];s.entries=capacity;s.records=recovery_capacity;s.notes=tomb_capacity;
  s.checksum=0;s.checksum=crc(&s,sizeof s);
  if(!write_supers(s,1))return io_fail();
  super=s;valid[0]=valid[1]=true;active=1;find_top();return true;
 }
 // Back to the small layout, for an older MOKI 64. Superblock 0 goes first: from then on both old and new see the small one.
 bool fewer_files(){
  if(!ready())return false;
  if(!big)return fail("DRIVE C HAS THE OLD KIND OF FILE LIST ALREADY.");
  unsigned n=1,records=0;for(unsigned i=1;i<top;++i)if(entries()[i].kind)++n;for(const auto& r:recovery_array())if(r.file.kind)++records;
  if(n>small_capacity)return fail("THERE ARE MORE THAN 255 FILES AND FOLDERS. NOTHING CHANGED.");
  if(records>small_recovery)return fail("MORE THAN 8 DELETED FILES ARE BEING KEPT. NOTHING CHANGED.");
  const uint64_t g=banks[active].generation;if(g>=UINT64_MAX-2)return fail("GENERATION LIMIT. BACK UP DISK.");
  begin();
  uint16_t* const moved=name_next;zero(name_next,sizeof name_next);
  for(unsigned i=small_capacity,j=1;i<capacity;++i)if(work.entries[i].kind){while(work.entries[j].kind)++j;work.entries[j]=work.entries[i];zero(&work.entries[i],sizeof(Entry));moved[i]=uint16_t(j);}
  for(unsigned i=1;i<small_capacity;++i)if(work.entries[i].kind&&work.entries[i].parent>=small_capacity)work.entries[i].parent=moved[work.entries[i].parent];
  const unsigned here=cwd>=small_capacity?moved[cwd]:cwd;
  for(unsigned i=small_recovery,j=0;i<recovery_capacity;++i)if(work.recovery[i].file.kind){while(work.recovery[j].file.kind)++j;work.recovery[j]=work.recovery[i];zero(&work.recovery[i],sizeof(Recovery));}
  for(unsigned i=0;i<small_tombs;++i){unsigned best=tomb_capacity;                   // the newest notes come along
   for(unsigned k=i;k<tomb_capacity;++k)if(work.tombs[k].magic==tomb_magic&&(best==tomb_capacity||work.tombs[k].deleted>work.tombs[best].deleted))best=k;
   if(best==tomb_capacity)break;const Tomb t=work.tombs[best];work.tombs[best]=work.tombs[i];work.tombs[i]=t;}
  zero(work.tombs+small_tombs,sizeof(Tomb)*(tomb_capacity-small_tombs));
  const uint64_t was[2]={bank_at[0],bank_at[1]};big=false;bank_at[0]=2;bank_at[1]=18;
  for(unsigned k=0;k<2;++k){seal(g+1+k);
   if(!validate(work,true)){big=true;bank_at[0]=was[0];bank_at[1]=was[1];return fail("THE FILE LIST DID NOT PASS ITS CHECK. NOTHING CHANGED.");}
   if(!write_bank(k,false))return io_fail();
   copy_bank(banks[k],work);}
  Super s=super;s.version=1;s.features=1;s.bank_blocks=0;s.bank_at[0]=s.bank_at[1]=0;s.entries=s.records=s.notes=0;s.checksum=0;s.checksum=crc(&s,sizeof s);
  if(!write_supers(s,0))return io_fail();
  super=s;valid[0]=valid[1]=true;active=1;cwd=here;find_top();return true;
 }
 void begin(){copy_bank(work,banks[active]);}
 bool format_blank(Device d){dev=d;nb=base_blocks;
 // Never format a disk containing any nonzero byte, even if its superblock is blank.
 for(uint64_t b=0;b<base_blocks;++b){if(!read(b,scratch))return io_fail();for(auto c:scratch)if(c)return fail("FORMAT REFUSED: DISK IS NOT BLANK. USE RESET-DISK.SH FOR BACKUP.");}
 mounted=false;failed=false;big=super_split=false;bank_at[0]=2;bank_at[1]=18;top=1;zero(&super,sizeof super);super.magic=super_magic;super.version=1;super.blocks=base_blocks;super.unit=block_size;super.checksum=crc(&super,sizeof super);
 zero(banks,sizeof banks);valid[0]=true;valid[1]=false;active=0;mounted=true;banks[0].entries[0].kind=2;begin();
 const char* names[]={"SYSTEM","BIN","DOCS","TUEY","BUBBA","BASIC","GAMES","TEMP"};
 for(unsigned i=0;i<8;++i){auto& e=work.entries[i+1];e.kind=2;e.parent=(i==3||i==4)?3:0;copy(e.name,names[i],length(names[i])+1);}
 if(!commit())return false;begin();if(!commit())return false;
 // Superblocks publish the format only once the default tree is committed.
 if(!write(1,&super)||!flush()||!write(0,&super)||!flush())return io_fail();
 return mount(d);
 }
 // 0.63.0: make the disk longer (to `blocks`, at most max_blocks). Only the superblocks change, copy 1 first then copy 0.
 // Every file stays where it is. Returns false (and says why in `error`) if it cannot.
 bool grow(uint64_t blocks){
  if(!ready())return false;
  if(blocks<=nb)return fail("THE DISK ALREADY HAS THAT MANY BLOCKS.");
  if(blocks>max_blocks)return fail("TOO BIG FOR THIS VERSION.");
  Super s=super;s.blocks=blocks;s.checksum=0;s.checksum=crc(&s,sizeof s);
  // the new area must be readable before the disk says it is there
  if(!dev.read(dev.context,blocks-1,scratch))return fail("THE NEW AREA COULD NOT BE READ. NOTHING CHANGED.");
  if(!dev.write(dev.context,1,&s)||!flush()||!dev.write(dev.context,0,&s)||!flush())return io_fail();
  super=s;nb=blocks;super_split=false;mark();return true;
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
 int slot(){for(unsigned i=1;i<entry_limit();++i)if(!entries()[i].kind)return int(i);fail(big?"DIRECTORY CATALOG FULL (8191 FILES AND FOLDERS).":"DIRECTORY CATALOG FULL (255 FILES AND FOLDERS). TYPE GROW FILES IN THE CONSOLE TO MAKE ROOM FOR MORE.");return -1;}
 bool create(const char* path,bool directory=false){if(!ready())return false;unsigned p;char name[128];if(!parent(path,p,name))return false;if(child(p,name)>=0)return fail("NAME ALREADY EXISTS.");if(!allow_in(p,name,true))return false;int id=slot();if(id<0)return false;
 begin();auto& e=work.entries[id];zero(&e,sizeof e);e.kind=directory?2:1;e.parent=p;copy(e.name,name,length(name)+1);return commit();}
 bool chdir(const char* path){int id=resolve(path);if(id<0)return false;if(entries()[id].kind!=2)return fail("NOT A DIRECTORY.");if(!allow_id(unsigned(id),false))return false;cwd=unsigned(id);return true;}   // 0.66.38: a regular user cannot step above their own places
 bool path(unsigned id,char* out,size_t limit){unsigned stack[max_depth],n=0;while(id){if(n==max_depth||id>=capacity)return fail("INVALID PATH.");stack[n++]=id;id=entries()[id].parent;}
 size_t pos=0;if(limit<4)return false;out[pos++]='C';out[pos++]=':';out[pos++]='\\';while(n){const char* name=entries()[stack[--n]].name;size_t len=length(name);if(pos+len+(n?1:0)+1>limit)return fail("PATH BUFFER TOO SMALL.");copy(out+pos,name,len);pos+=len;if(n)out[pos++]='\\';}out[pos]=0;return true;}
 bool remove(const char* path,bool directory){if(!ready())return false;int id=resolve(path);if(id<=0)return fail("CANNOT REMOVE ROOT.");if((entries()[id].kind==2)!=directory)return fail("WRONG FILE TYPE.");if(!guard(unsigned(id),true))return false;
 if(directory){for(const auto& e:banks[active].entries)if(e.kind&&e.parent==unsigned(id))return fail("DIRECTORY NOT EMPTY.");if(unsigned(id)==cwd)return fail("CANNOT REMOVE CURRENT DIRECTORY.");}
 begin();zero(&work.entries[id],sizeof(Entry));return commit();}
 bool protected_delete(const char* source,uint64_t now){
 if(!ready())return false;int id=resolve(source);if(id<=0||entries()[id].kind!=1)return fail("DELETE REQUIRES A FILE.");if(!guard(unsigned(id)))return false;
 if(!now||now<banks[active].last_clock)return fail("CLOCK INVALID OR BACKWARDS. FILE LEFT INTACT.");
 unsigned slot=recovery_capacity;if(banks[active].version==2)for(unsigned i=0;i<recovery_limit();++i)if(!recovery()[i].file.kind){slot=i;break;}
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
 // ---- 0.66.67: notes on files whose protection ended ------------------------------------------------------------------------------
 static void tomb_get(const Bank& b,unsigned i,Tomb& t){t=b.tombs[i];if(t.magic!=tomb_magic)zero(&t,sizeof t);}
 static void tomb_put(Bank& b,unsigned i,const Tomb& t){b.tombs[i]=t;}
 // Keeps a note of an expired record (the oldest note makes room when all are used). Files with no data are not worth a note.
 void tomb_add(Bank& b,const Recovery& r)const{
  if(r.file.kind!=1||!r.file.blocks)return;
  unsigned slot=tomb_capacity,oldest=0;uint64_t oldest_at=UINT64_MAX;
  for(unsigned i=0;i<tomb_limit();++i){Tomb t;tomb_get(b,i,t);if(!t.magic){slot=i;break;}if(t.deleted<oldest_at){oldest_at=t.deleted;oldest=i;}}
  if(slot==tomb_capacity)slot=oldest;
  Tomb n;zero(&n,sizeof n);n.magic=tomb_magic;n.start=r.file.start;n.blocks=r.file.blocks;n.size=r.file.size;n.deleted=r.deleted;
  copy(n.reserved,r.file.reserved,sizeof n.reserved);
  const size_t len=length(r.path);
  if(len<sizeof n.path)copy(n.path,r.path,len+1);
  else{n.path[0]='C';n.path[1]=':';n.path[2]='\\';copy(n.path+3,r.file.name,length(r.file.name)+1);}   // a path too long for the note: the file comes back in the root
  tomb_put(b,slot,n);
 }
 bool tomb_info(unsigned i,Tomb& t)const{if(i>=tomb_capacity||!mounted||banks[active].version!=2)return false;tomb_get(banks[active],i,t);return t.magic==tomb_magic;}
 // True while nothing newer has taken the space the file's data sat in: not a live file, not a protected one, not a newer note.
 bool tomb_intact(const Tomb& t)const{
  if(!t.blocks)return true;
  if(t.start<data_start||t.start>=nb||t.blocks>nb-t.start)return false;
  auto hit=[&](uint64_t s,uint64_t n){return n&&s<t.start+t.blocks&&t.start<s+n;};
  if(big)for(unsigned k=0;k<2;++k)if(hit(bank_at[k],bank_blocks))return false;
  for(const auto& e:banks[active].entries)if(e.kind==1&&hit(e.start,e.blocks))return false;
  if(banks[active].version==2){
   for(const auto& r:banks[active].recovery)if(r.file.kind&&hit(r.file.start,r.file.blocks))return false;
   for(unsigned i=0;i<tomb_capacity;++i){Tomb o;tomb_get(banks[active],i,o);if(o.magic==tomb_magic&&o.deleted>t.deleted&&hit(o.start,o.blocks))return false;}
  }
  return true;
 }
 unsigned tomb_count()const{unsigned n=0;Tomb t;for(unsigned i=0;i<tomb_capacity;++i)if(tomb_info(i,t))++n;return n;}
 bool restore_tomb(unsigned index,const char* destination=nullptr){
  if(!ready())return false;
  Tomb t;if(!tomb_info(index,t))return fail("NO SUCH OLD RECORD.");
  if(!tomb_intact(t))return fail("THAT SPACE HAS BEEN WRITTEN OVER. THE FILE CANNOT BE RECOVERED.");
  unsigned p;char name[128];if(!parent(destination?destination:t.path,p,name))return fail("PARENT MISSING OR INVALID. USE UNDELETE /OLD ID NEWPATH.");
  if(child(p,name)>=0)return fail("DESTINATION OCCUPIED. USE UNDELETE /OLD ID NEWPATH.");int id=slot();if(id<0)return false;
  begin();auto& e=work.entries[id];zero(&e,sizeof e);e.kind=1;e.parent=p;e.size=t.size;e.start=t.start;e.blocks=t.blocks;copy(e.reserved,t.reserved,sizeof e.reserved);
  copy(e.name,name,length(name)+1);
  Tomb none;zero(&none,sizeof none);tomb_put(work,index,none);return commit();
 }
 bool cleanup(uint64_t now){if(!ready())return false;if(banks[active].version!=2)return true;
 if(!now||now<banks[active].last_clock)return fail("CLOCK INVALID OR BACKWARDS. PROTECTION RETAINED.");
 bool expired=false;for(const auto& r:recovery_array())if(r.file.kind&&now>=r.expires)expired=true;
 if(!expired&&now==banks[active].last_clock)return true;begin();for(auto& r:work.recovery)if(r.file.kind&&now>=r.expires){tomb_add(work,r);zero(&r,sizeof r);}work.last_clock=now;return commit();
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
 bool rename(const char* source,const char* dest,bool overwrite=false,bool same_directory=false){if(!ready())return false;int id=resolve(source);if(id<=0)return fail("INVALID SOURCE.");if(!guard(unsigned(id),true))return false;unsigned p;char name[128];if(!parent(dest,p,name))return false;
 if(same_directory&&p!=entries()[id].parent)return fail("RENAME STAYS IN ONE DIRECTORY. USE MOVE.");
 unsigned ancestor=p;for(unsigned n=0;n<max_depth;++n){if(ancestor==unsigned(id))return fail("CANNOT MOVE DIRECTORY INTO ITSELF.");if(!ancestor)break;ancestor=entries()[ancestor].parent;}
 if(!allow_in(p,name,true))return false;
 int other=child(p,name);if(other==id){begin();copy(work.entries[id].name,name,length(name)+1);return commit();}
 if(other>=0&&(!overwrite||entries()[other].kind!=1||entries()[id].kind!=1))return fail("DESTINATION EXISTS.");if(other>=0&&other!=id&&!guard(unsigned(other)))return false;
 begin();if(other>=0)zero(&work.entries[other],sizeof(Entry));auto& e=work.entries[id];e.parent=p;zero(e.name,sizeof e.name);copy(e.name,name,length(name)+1);return commit();}
 uint64_t allocate(uint64_t count){if(!count)return 0;mark();uint64_t run=0;for(uint64_t i=data_start;i<nb;++i){run=used[i]?0:run+1;if(run==count)return i+1-count;}fail("DISK FULL OR NO LARGE ENOUGH CONTIGUOUS FREE EXTENT.");return UINT64_MAX;}
 bool read_at(unsigned id,uint64_t offset,void* buffer,size_t count){if(!mounted||id>=capacity||entries()[id].kind!=1)return fail("NOT AN OPEN FILE.");auto& e=entries()[id];if(offset>e.size||count>e.size-offset)return fail("READ PAST END OF FILE.");auto out=(uint8_t*)buffer;
 while(count){uint64_t b=offset/block_size;unsigned skip=unsigned(offset%block_size),n=unsigned(block_size-skip);if(n>count)n=unsigned(count);if(!read(e.start+b,scratch))return io_fail();copy(out,scratch+skip,n);offset+=n;out+=n;count-=n;}return true;}
 // Rebuild an entire file into a fresh extent; unchanged source stays intact until commit.
 bool rewrite(unsigned id,uint64_t newsize,uint64_t offset,const void* data,size_t count,int copy_source=-1){if(!ready()||id>=capacity||entries()[id].kind!=1)return fail("NOT A WRITABLE FILE.");if(!guard(id))return false;if(newsize>(nb-data_start)*block_size||offset>newsize||count>newsize-offset)return fail("INVALID FILE SIZE OR OFFSET.");
 uint64_t blocks=(newsize+block_size-1)/block_size,start=allocate(blocks);if(start==UINT64_MAX)return false;
 Entry original=entries()[copy_source<0?id:unsigned(copy_source)];uint8_t buffer[4096];
 for(uint64_t b=0;b<blocks;++b){zero(buffer,sizeof buffer);uint64_t pos=b*block_size;
 if(pos<original.size){if(!read(original.start+b,buffer))return io_fail();uint64_t remain=original.size-pos;if(remain<block_size)zero(buffer+remain,block_size-remain);}
 uint64_t low=pos>offset?pos:offset,high=pos+block_size<offset+count?pos+block_size:offset+count;
 if(low<high)copy(buffer+low-pos,(const uint8_t*)data+low-offset,size_t(high-low));
 if(newsize-pos<block_size)zero(buffer+newsize-pos,block_size-(newsize-pos));
 if(!write(start+b,buffer))return io_fail();}
 if(!flush())return io_fail();begin();auto& e=work.entries[id];e.start=start;e.blocks=blocks;e.size=newsize;return commit();}
 // Stage a complete text update and verify bytes before publishing one snapshot.
 bool store_text(const char* path,const void* text,size_t count,bool append=false){
 if(!ready())return false;unsigned parent_id;char name[128];if(!parent(path,parent_id,name))return false;
 int id=child(parent_id,name);Entry original{};if(id>=0){original=entries()[id];if(original.kind!=1)return fail("NOT A FILE.");if(!guard(unsigned(id)))return false;}else {if(!allow_in(parent_id,name,true))return false;id=slot();if(id<0)return false;}
 uint64_t prefix=append?original.size:0;if(count>UINT64_MAX-prefix)return fail("FILE TOO LARGE.");
 uint64_t size=prefix+count,blocks=(size+block_size-1)/block_size,start=allocate(blocks);if(start==UINT64_MAX)return false;
 for(uint64_t first=0;first<blocks;first+=run_blocks){unsigned n=unsigned(blocks-first<run_blocks?blocks-first:run_blocks);
 for(unsigned k=0;k<n;++k){uint8_t* buffer=bulk+size_t(k)*4096;uint64_t b=first+k;zero(buffer,4096);uint64_t pos=b*block_size;
 if(pos<prefix){if(!read(original.start+b,buffer))return io_fail();if(prefix-pos<block_size)zero(buffer+prefix-pos,block_size-(prefix-pos));}
 uint64_t low=pos>prefix?pos:prefix,high=pos+block_size<size?pos+block_size:size;
 if(low<high)copy(buffer+low-pos,(const uint8_t*)text+low-prefix,size_t(high-low));}
 if(!write_run(start+first,n,bulk)||!read_run(start+first,n,bulk2))return io_fail();
 for(size_t i=0;i<size_t(n)*block_size;++i)if(bulk[i]!=bulk2[i])return fail("DATA VERIFY FAILED; FILE UNCHANGED.");}
 if(!flush())return io_fail();begin();auto& e=work.entries[id];zero(&e,sizeof e);e.kind=1;e.parent=parent_id;e.start=start;e.blocks=blocks;e.size=size;copy(e.name,name,length(name)+1);copy(e.reserved,original.reserved,sizeof e.reserved);return commit();}
 // 0.51.0: a file of a known size that arrives in pieces (from the Dell): fill(buffer,n) supplies the next n bytes
 // (n is 4096 except for the last piece). Staged in free blocks, checked, then published in one snapshot, so a
 // broken transfer leaves any old file as it was.
 template<class Fill> bool store_stream(const char* path,uint64_t size,Fill fill){
 if(!ready())return false;unsigned parent_id;char name[128];if(!parent(path,parent_id,name))return false;
 int id=child(parent_id,name);Entry original{};if(id>=0){original=entries()[id];if(original.kind!=1)return fail("NOT A FILE.");if(!guard(unsigned(id)))return false;}else {if(!allow_in(parent_id,name,true))return false;id=slot();if(id<0)return false;}
 uint64_t blocks=(size+block_size-1)/block_size,start=allocate(blocks);if(start==UINT64_MAX)return false;
 for(uint64_t first=0;first<blocks;first+=run_blocks){unsigned cnt=unsigned(blocks-first<run_blocks?blocks-first:run_blocks);
 for(unsigned k=0;k<cnt;++k){uint8_t* buffer=bulk+size_t(k)*4096;uint64_t pos=(first+k)*block_size;uint64_t n=size-pos<block_size?size-pos:block_size;zero(buffer,4096);
 if(!fill(buffer,unsigned(n)))return fail("THE TRANSFER STOPPED; FILE UNCHANGED.");}
 if(!write_run(start+first,cnt,bulk)||!read_run(start+first,cnt,bulk2))return io_fail();
 for(size_t i=0;i<size_t(cnt)*block_size;++i)if(bulk[i]!=bulk2[i])return fail("DATA VERIFY FAILED; FILE UNCHANGED.");}
 if(!flush())return io_fail();begin();auto& e=work.entries[id];zero(&e,sizeof e);e.kind=1;e.parent=parent_id;e.start=start;e.blocks=blocks;e.size=size;copy(e.name,name,length(name)+1);copy(e.reserved,original.reserved,sizeof e.reserved);return commit();}
 bool copy_file(const char* source,const char* dest,bool overwrite=false){if(!ready())return false;int src=resolve(source);if(src<0)return false;if(entries()[src].kind!=1)return fail("COPY SOURCE MUST BE A FILE.");if(!allow_id(unsigned(src),false))return false;unsigned p;char name[128];if(!parent(dest,p,name))return false;int dst=child(p,name);if(dst==src)return fail("SOURCE AND DESTINATION ARE THE SAME FILE.");
 if(dst>=0&&(!overwrite||entries()[dst].kind!=1))return fail("DESTINATION EXISTS.");if(dst>=0&&!guard(unsigned(dst)))return false;uint8_t keep[32]{};if(dst>=0)copy(keep,entries()[dst].reserved,sizeof keep);if(dst<0){if(!allow_in(p,name,true))return false;dst=slot();if(dst<0)return false;}
 Entry original=entries()[src];uint64_t start=allocate(original.blocks);if(start==UINT64_MAX)return false;
 for(uint64_t first=0;first<original.blocks;first+=run_blocks){unsigned cnt=unsigned(original.blocks-first<run_blocks?original.blocks-first:run_blocks);
 if(!read_run(original.start+first,cnt,bulk)||!write_run(start+first,cnt,bulk)||!read_run(start+first,cnt,bulk2))return io_fail();
 for(size_t i=0;i<size_t(cnt)*block_size;++i)if(bulk[i]!=bulk2[i])return fail("COPY VERIFY FAILED; SOURCE AND DESTINATION UNCHANGED.");}if(!flush())return io_fail();
 begin();auto& e=work.entries[dst];zero(&e,sizeof e);e.kind=1;e.parent=p;e.start=start;e.blocks=original.blocks;e.size=original.size;copy(e.name,name,length(name)+1);copy(e.reserved,keep,sizeof e.reserved);return commit();}
 bool open(const char* path,File& f,bool writable=false){int id=resolve(path);if(id<0)return false;if(entries()[id].kind!=1)return fail("NOT A FILE.");if(!allow_id(unsigned(id),writable))return false;f={unsigned(id),0,banks[active].generation,writable};return true;}
 bool handle(File& f){return mounted&&f.id<capacity&&entries()[f.id].kind==1&&f.generation==banks[active].generation?true:fail("STALE OR CLOSED FILE HANDLE. REOPEN FILE.");}
 bool read_file(File& f,void* p,size_t n){if(!handle(f)||!read_at(f.id,f.position,p,n))return false;f.position+=n;return true;}
 bool write_file(File& f,const void* p,size_t n){if(!handle(f)||!f.writable)return fail("FILE NOT OPEN FOR WRITE.");if(n>UINT64_MAX-f.position)return fail("OFFSET OVERFLOW.");uint64_t size=entries()[f.id].size;if(size<f.position+n)size=f.position+n;
 if(!rewrite(f.id,size,f.position,p,n))return false;f.position+=n;f.generation=banks[active].generation;return true;}
 bool append(File& f,const void* p,size_t n){if(!handle(f))return false;f.position=entries()[f.id].size;return write_file(f,p,n);}
 bool truncate(File& f,uint64_t size){if(!handle(f)||!f.writable)return fail("FILE NOT OPEN FOR WRITE.");if(!rewrite(f.id,size,0,nullptr,0))return false;f.generation=banks[active].generation;if(f.position>size)f.position=size;return true;}
 void close(File& f){f=File{};}

 // ---- attributes, spare copies, repair (0.46.0) -------------------------------------------------------
 bool has_system_inside(unsigned dir,unsigned depth=0){
  if(depth>max_depth)return false;
  for(unsigned i=1;i<top;++i){const auto& e=entries()[i];if(!e.kind||e.parent!=dir)continue;
   if(e.kind==1&&(attrs(e)&attr_system))return true;if(e.kind==2&&has_system_inside(i,depth+1))return true;}
  return false;
 }
 // True when the item may be changed, deleted or renamed.
 bool guard(unsigned id,bool folder_check=false){
  if(bypass||id==0||id>=capacity)return true;
  if(!allow_id(id,true))return false;
  const auto& e=entries()[id];const uint8_t a=attrs(e);
  if(a&attr_readonly)return fail("THAT IS READ-ONLY. TYPE ATTRIB -R NAME FIRST.");
  if(a&attr_system)return fail("THAT IS A PROTECTED SYSTEM FILE. TYPE ATTRIB -S NAME FIRST.");
  if(folder_check&&e.kind==2&&has_system_inside(id))return fail("THAT FOLDER HOLDS PROTECTED SYSTEM FILES. TYPE ATTRIB -S /T NAME FIRST.");
  return true;
 }
 bool file_crc(unsigned id,uint32_t& out){
  if(!mounted||id>=capacity||entries()[id].kind!=1)return false;
  const Entry e=entries()[id];uint32_t c=~0u;
  for(uint64_t b=0;b<e.blocks;++b){if(!read(e.start+b,scratch))return false;const uint64_t pos=b*block_size;const size_t n=e.size-pos<block_size?size_t(e.size-pos):size_t(block_size);c=crc_update(c,scratch,n);}
  out=~c;return true;
 }
 // "DOCS!X.TXT" for C:\DOCS\X.TXT
 bool spare_name(unsigned id,char* out){
  char full[1024];if(!path(id,full,sizeof full))return false;
  const char* q=full+3;size_t n=length(q);if(!n||n>127)return fail("PATH TOO LONG FOR A SPARE COPY.");
  for(size_t i=0;i<=n;++i)out[i]=q[i]=='\\'?'!':q[i];
  return true;
 }
 int spare_dir(bool create_it){
  int d=child(0,spare_dir_name);if(d>=0||!create_it)return d;
  int id=slot();if(id<0)return -1;
  begin();auto& e=work.entries[id];zero(&e,sizeof e);e.kind=2;e.parent=0;copy(e.name,spare_dir_name,length(spare_dir_name)+1);e.reserved[16]=attr_readonly|attr_hidden;
  if(!commit())return -1;return id;
 }
 bool spare_path(const char* name,char* out){const char* base="C:\\SPARE\\";size_t n=length(base),m=length(name);if(n+m+1>1024)return false;copy(out,base,n);copy(out+n,name,m+1);return true;}
 bool make_spare(unsigned id){
  char name[128],src[1024],dst[1024];uint32_t c;
  if(!spare_name(id,name)||!path(id,src,sizeof src)||!file_crc(id,c))return false;
  if(spare_dir(true)<0)return false;
  if(!spare_path(name,dst))return fail("PATH TOO LONG FOR A SPARE COPY.");
  const bool before=bypass;bypass=true;const bool ok=copy_file(src,dst,true);bypass=before;if(!ok)return false;
  const int sid=child(unsigned(spare_dir(false)),name);if(sid<0)return fail("SPARE COPY NOT FOUND AFTER COPYING.");
  begin();auto& e=work.entries[sid];put32(e.reserved+20,c);e.reserved[24]=uint8_t(attrs(entries()[id])|attr_system);e.reserved[16]=attr_readonly|attr_hidden;
  return commit();
 }
 void drop_spare(unsigned id){
  char name[128];if(!spare_name(id,name))return;const int d=spare_dir(false);if(d<0)return;
  const int sid=child(unsigned(d),name);if(sid<0)return;begin();zero(&work.entries[sid],sizeof(Entry));commit();
 }
 // Sets and clears attribute bits. Making a file SYSTEM takes its spare copy; clearing SYSTEM drops it.
 bool set_attr(unsigned id,uint8_t add,uint8_t clear){
  if(!ready()||id==0||id>=capacity||!entries()[id].kind)return fail("NOTHING TO CHANGE.");
  const uint8_t old=attrs(entries()[id]);const uint8_t now=uint8_t(((old|add)&~clear)&attr_mask);
  if(now==old)return true;
  if(entries()[id].kind==2&&(now&attr_system))return fail("A FOLDER CANNOT BE A SYSTEM FILE. USE ATTRIB +S FOLDER /T FOR THE FILES INSIDE.");
  const bool gains=(now&attr_system)&&!(old&attr_system),loses=(old&attr_system)&&!(now&attr_system);
  if(loses)drop_spare(id);
  begin();work.entries[id].reserved[16]=uint8_t((work.entries[id].reserved[16]&~attr_mask)|now);
  if(!commit())return false;
  if(gains&&!make_spare(id)){const char* why=error;begin();work.entries[id].reserved[16]=uint8_t(work.entries[id].reserved[16]&~attr_system);commit();error=why;return false;}
  return true;
 }
 bool make_dirs(const char* full_dir){   // creates every missing folder of "C:\A\B"
  char part[1024];size_t n=length(full_dir);if(n>=sizeof part)return fail("PATH TOO LONG.");
  for(size_t i=3;i<=n;++i)if(i==n||full_dir[i]=='\\'){copy(part,full_dir,i);part[i]=0;if(i>3&&resolve(part)<0&&!create(part,true))return false;}
  return true;
 }
 // Looks at every system file and its spare. fix = repair what can be repaired. Calls report(path,message) per finding.
 struct SpareResult{unsigned checked=0,good=0,repaired=0,damaged=0;};
 template<class F> SpareResult check_spares(bool fix,F report){
  SpareResult r;if(!mounted)return r;
  const int sd=spare_dir(false);
  for(unsigned id=1;id<top;++id){
   const Entry& e=entries()[id];if(e.kind!=1||!(attrs(e)&attr_system))continue;
   ++r.checked;char name[128],full[1024],spath[1024];
   if(!spare_name(id,name)||!path(id,full,sizeof full)||!spare_path(name,spath)){++r.damaged;report(e.name,"NO SPARE POSSIBLE (NAME TOO LONG)");continue;}
   const int sid=sd>=0?child(unsigned(sd),name):-1;
   if(sid<0){
    if(fix&&make_spare(id)){++r.repaired;report(full,"HAD NO SPARE COPY; ONE WAS MADE");}
    else{++r.damaged;report(full,"HAS NO SPARE COPY");}
    continue;
   }
   const uint32_t want=get32(entries()[sid].reserved+20);uint32_t pc=0,sc=0;
   const bool pgood=file_crc(id,pc)&&pc==want&&entries()[id].size==entries()[sid].size;
   const bool sgood=file_crc(unsigned(sid),sc)&&sc==want;
   if(pgood&&sgood){++r.good;continue;}
   if(pgood){
    if(fix&&make_spare(id)){++r.repaired;report(full,"SPARE COPY WAS DAMAGED; MADE AGAIN FROM THE FILE");}else{++r.damaged;report(full,"SPARE COPY IS DAMAGED");}
   }else if(sgood){
    bool ok=false;if(fix){const bool b=bypass;bypass=true;ok=copy_file(spath,full,true);bypass=b;}
    if(ok){++r.repaired;report(full,"WAS DAMAGED; PUT BACK FROM ITS SPARE COPY");}else{++r.damaged;report(full,"IS DAMAGED (A GOOD SPARE COPY EXISTS)");}
   }else{++r.damaged;report(full,"AND ITS SPARE COPY ARE BOTH DAMAGED");}
  }
  // spare copies whose file is gone
  if(sd>=0)for(unsigned sid=1;sid<top;++sid){
   const Entry se=entries()[sid];if(se.kind!=1||se.parent!=unsigned(sd))continue;
   char full[1024];size_t n=length(se.name);if(n+4>=sizeof full)continue;
   full[0]='C';full[1]=':';full[2]='\\';for(size_t i=0;i<=n;++i)full[3+i]=se.name[i]=='!'?'\\':se.name[i];
   if(resolve(full)>=0)continue;
   ++r.checked;uint32_t sc=0;char spath[1024];
   if(!spare_path(se.name,spath)||!file_crc(sid,sc)||sc!=get32(se.reserved+20)){++r.damaged;report(full,"IS MISSING AND ITS SPARE COPY IS DAMAGED");continue;}
   bool ok=false;
   if(fix){
    size_t cut=length(full);while(cut>3&&full[cut-1]!='\\')--cut;char dir[1024];copy(dir,full,cut);dir[cut>3?cut-1:cut]=0;
    const bool b=bypass;bypass=true;ok=make_dirs(dir)&&copy_file(spath,full,true);bypass=b;
    if(ok){const int nid=resolve(full);if(nid>=0){begin();work.entries[nid].reserved[16]=uint8_t(se.reserved[24]&attr_mask);ok=commit();}else ok=false;}
   }
   if(ok){++r.repaired;report(full,"WAS MISSING; PUT BACK FROM ITS SPARE COPY");}else{++r.damaged;report(full,"IS MISSING (A GOOD SPARE COPY EXISTS)");}
  }
  return r;
 }
 // Rewrites a damaged superblock or snapshot from the good one. Never touches file data. fixed = how many copies were redone.
 bool repair_metadata(unsigned& fixed){
  fixed=0;if(!ready())return false;
  if(!(super_valid[0]&&super_valid[1])){
   if(!write(1,&super)||!flush()||!write(0,&super)||!flush())return io_fail();
   super_valid[0]=super_valid[1]=true;super_error[0]=super_error[1]=nullptr;++fixed;
  }
  if(!(valid[0]&&valid[1])){
   begin();if(!commit())return false;bank_error[0]=bank_error[1]="VALID";++fixed;
  }
  return true;
 }
};
}

#pragma GCC diagnostic pop
