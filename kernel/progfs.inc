// MOKI 64 0.66.12: the file service for programs outside the kernel (calls 20 to 29). The rules are in include/progfs.hpp;
// this file only joins them to the real drives: C: (JoeFS), B: (the exchange stick) and Z: (the Dell).
// Included inside namespace gui by kernel/desktop.inc, before calc.inc.
#ifdef MOKI_USERLAND
#include "progfs.hpp"
extern "C" const uint8_t english_dict[],english_dict_end[];   // the word list for spell check (arch/x86_64/logo.S)
char progfs_err[160]={0};
struct KernelFs{
 int kind(const char* p){
  if(is_b_path(p))return b_kind(p);
  if(!filesystem.mounted)return 0;
  const int id=filesystem.resolve(p);return id<0?0:int(filesystem.entries()[id].kind);
 }
 uint64_t size(const char* p){
  if(is_z_path(p))return hook_up(p)&&hooks(p).size?hooks(p).size(p):0;   // 0.66.44: a file on Z: has its real size (it was 0, so a program made a 1 byte buffer and said "too large")
  if(is_b_path(p)){fat32::Entry e;if(!exchange.mounted||!exchange_exists(p,e))return 0;return e.size;}
  const int id=filesystem.resolve(p);return id<0?0:filesystem.entries()[id].size;
 }
 template<class F> bool list(const char* folder,F fn){
  if(is_b_path(folder)){
   if(!is_z_path(folder)){fat32::Entry d;if(!exchange.mounted||!exchange.resolve(folder,d)||!d.directory)return false;return exchange.list(d.cluster?d.cluster:exchange.root,[&](const fat32::Entry& e){return fn(e.name,e.directory,e.size);});}      // the whole size: a file on an exFAT drive may be over 4 GB
   return b_list(folder,[&](const char* name,bool dir,uint32_t size){return fn(name,dir,uint64_t(size));});}
  if(!filesystem.mounted)return false;
  const int id=filesystem.resolve(folder);if(id<0)return false;
  for(unsigned n=1;n<jfs::capacity;++n){
   const auto& e=filesystem.entries()[n];
   if(!e.kind||e.parent!=unsigned(id))continue;
   if(!fn(e.name,e.kind==2,uint64_t(e.size)))break;
  }
  return true;
 }
 const char* read_all(const char* p,uint8_t* buf,uint64_t cap,uint64_t& size){
  if(is_b_path(p))return b_read_all(p,buf,cap,size);
  const int id=filesystem.resolve(p);if(id<0)return "NO SUCH FILE.";
  const uint64_t n=filesystem.entries()[id].size;if(n>cap)return "THE FILE IS TOO LARGE.";
  for(uint64_t at=0;at<n;){const unsigned c=unsigned(n-at<4096?n-at:4096);if(!filesystem.read_at(unsigned(id),at,buf+at,c))return filesystem.error?filesystem.error:"READ FAILED.";at+=c;}
  size=n;return nullptr;
 }
 const char* write_all(const char* p,const void* bytes,uint32_t n){
  if(is_b_path(p))return b_write_all(p,bytes,n);
  if(!filesystem.mounted)return "DRIVE C IS NOT MOUNTED.";
  return filesystem.store_text(p,bytes,n)?nullptr:(filesystem.error?filesystem.error:"COULD NOT SAVE.");
 }
};
KernelFs kernel_fs;
bool progfs_path(uint64_t ptr,char (&out)[512]){
 if(!userland::from_user(out,ptr,sizeof out))return false;
 out[sizeof out-1]=0;
 char cwd[400];cwd[0]=0;if(!filesystem.path(filesystem.cwd,cwd,sizeof cwd))cwd[0]=0;
 char full[512];progfs::full_path(out,cwd,full,sizeof full);copystr(out,full,sizeof out);
 return true;
}
void progfs_set_err(const char* s){copystr(progfs_err,s?s:"",sizeof progfs_err);}
bool progfs_syscall(uint64_t* r){
 const uint64_t n=r[14];
 if((n<20||n>30)&&n!=37&&(n<91||n>96))return false;
 const uint64_t fail=progfs::FAIL;
 char path[512];const char* err=nullptr;
 if(n!=28)progfs_set_err("");   // 0.66.43: reading the reason must not wipe it (programs only ever saw the generic message)
 if(n>=91){                                                                  // 0.66.41/45: Z: in pieces: 91 zw_begin(path) 92 zw_chunk(buf,len) 93 zw_end()  94 zr_begin(path,&size) 95 zr_chunk(buf,cap)->bytes (0 at the end) 96 zr_end()
  const char* e=nullptr;uint64_t value=0;
  static bool from_d=false;                                                 // which drive the file being read is on
  if((!z_mounted()&&!d_mounted())||(n!=94&&!from_d&&!z_mounted()))e="Z: IS NOT CONNECTED.";
  else if(n==91){if(!progfs_path(r[9],path)||!is_z_path(path))e="THAT IS NOT A PATH ON Z:.";else e=hooks(path).wbegin(path);}
  else if(n==92){if(r[10]>(1u<<20)||!userland::in_program(r[9],r[10]))e="BAD BUFFER.";else e=zhooks.wchunk(reinterpret_cast<const void*>(r[9]),uint32_t(r[10]));}
  else if(n==93)e=zhooks.wend();
  else if(n==94){uint64_t size=0;if(!progfs_path(r[9],path)||!is_z_path(path)||!userland::in_program(r[10],8))e="THAT IS NOT A PATH ON Z:.";else{from_d=is_d_path(path);e=hook_up(path)&&hooks(path).rbegin?hooks(path).rbegin(path,size):hook_off(path);if(!e)*reinterpret_cast<uint64_t*>(r[10])=size;}}
  else if(n==95){uint32_t got=0;if(r[10]>(1u<<20)||!userland::in_program(r[9],r[10]))e="BAD BUFFER.";else{e=(from_d?dhooks:zhooks).rchunk(reinterpret_cast<uint8_t*>(r[9]),uint32_t(r[10]),got);value=got;}}
  else e=(from_d?dhooks:zhooks).rend();
  if(e)progfs_set_err(e);
  r[14]=e?fail:value;return true;}
 if(n==20||n==21||n==22||n==23||n==26||n==27||n==29){
  // 29 fullpath, 20 stat, 21 list, 22 read, 23 write: arg 1 is a path. 26/27 (recent add, remove): the path is arg 2.
  const uint64_t ptr=(n==26||n==27)?r[10]:r[9];
  if(!progfs_path(ptr,path)){r[14]=fail;return true;}
 }
 if(n==29){uint8_t* back=reinterpret_cast<uint8_t*>(r[9]);for(unsigned i=0;i<sizeof path;++i)back[i]=uint8_t(path[i]);r[14]=0;return true;}   // the program's 512-byte buffer now holds the full path
 if(n==20){                                                                // stat(path, {u64 kind,size}) -> 0
  uint64_t out[2]={uint64_t(kernel_fs.kind(path)),0};
  if(out[0]==1)out[1]=kernel_fs.size(path);
  if(!userland::in_program(r[10],sizeof out)){r[14]=fail;return true;}
  uint64_t* d=reinterpret_cast<uint64_t*>(r[10]);d[0]=out[0];d[1]=out[1];r[14]=0;return true;}
 if(n==21){                                                                // list(path, Entry* out, max) -> count
  const uint64_t max=r[11]>1024?1024:r[11];
  if(!userland::in_program(r[10],max*sizeof(progfs::Entry))||(r[10]&7)){r[14]=fail;return true;}
  const uint64_t c=progfs::list(kernel_fs,path,reinterpret_cast<progfs::Entry*>(r[10]),max,err);
  if(c==fail)progfs_set_err(err);
  r[14]=c;return true;}
 if(n==22){                                                                // read(path,buf,cap) -> size, ~1 missing, ~2 too big, ~0 other
  const uint64_t cap=r[11];
  if(!userland::in_program(r[10],cap)||cap>userland::cur->limit){r[14]=fail;return true;}
  const uint64_t c=progfs::read(kernel_fs,path,reinterpret_cast<uint8_t*>(r[10]),cap,err);
  if(c==fail)progfs_set_err(err);
  r[14]=c;return true;}
 if(n==23){                                                                // write(path,buf,len) -> 0 or ~0
  if(!userland::in_program(r[10],r[11])){r[14]=fail;return true;}
  const uint64_t c=progfs::write(kernel_fs,path,reinterpret_cast<const void*>(r[10]),r[11],err);
  if(c==fail)progfs_set_err(err);
  r[14]=c;return true;}
 if(n==24){r[14]=r[9]<recent::APPS?uint64_t(recent_count(int(r[9]))):fail;return true;}      // recent_count(app)
 if(n==25){                                                                // recent_get(app,k,buf,cap) -> length
  const uint64_t cap=r[5];
  if(r[9]>=recent::APPS||cap==0||!userland::in_program(r[11],cap)){r[14]=fail;return true;}
  const char* p=recent_path(int(r[9]),int(r[10]));char* d=reinterpret_cast<char*>(r[11]);
  uint64_t i=0;for(;p[i]&&i+1<cap;++i)d[i]=p[i];d[i]=0;r[14]=i;return true;}
 if(n==26||n==27){                                                         // recent_add(app,path), recent_remove(app,path)
  if(r[9]>=recent::APPS){r[14]=fail;return true;}
  if(n==26)recent_add(int(r[9]),path);else recent_remove(int(r[9]),path);
  r[14]=0;return true;}
 if(n==30){                                                                // font_copy(buf,cap) -> size: the document fonts (4.5 MB) into the program's own memory
  const uint64_t size=uint64_t(tuey_fonts_blob_end-tuey_fonts_blob);
  if(r[10]<size||!userland::in_program(r[9],size)){r[14]=fail;return true;}
  uint8_t* d=reinterpret_cast<uint8_t*>(r[9]);for(uint64_t i=0;i<size;++i)d[i]=tuey_fonts_blob[i];
  r[14]=size;return true;}
 if(n==37){                                                                // dict_copy(buf,cap) -> size: the English word list (1.6 MB) for spell check
  const uint64_t size=uint64_t(english_dict_end-english_dict);
  if(r[10]<size||!userland::in_program(r[9],size)){r[14]=fail;return true;}
  uint8_t* d=reinterpret_cast<uint8_t*>(r[9]);for(uint64_t i=0;i<size;++i)d[i]=english_dict[i];
  r[14]=size;return true;}
 if(n==28){                                                                // errtext(buf,cap): why the last file call failed
  const uint64_t cap=r[10];if(cap==0||!userland::in_program(r[9],cap)){r[14]=fail;return true;}
  char* d=reinterpret_cast<char*>(r[9]);uint64_t i=0;for(;progfs_err[i]&&i+1<cap;++i)d[i]=progfs_err[i];d[i]=0;r[14]=i;return true;}
 return false;
}
#endif
