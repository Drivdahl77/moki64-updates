// Drive B:, whichever way it is set up: FAT32 (include/fat32.hpp) or exFAT (include/exfat.hpp). 0.94.0. The kernel's `exchange` is one of these.
#pragma once
#include "fat32.hpp"
#include "exfat.hpp"
struct BDrive{
 fat32::Fs fat;exfat::Fs ex;bool is_ex=false,mounted=false,writable=false,working=false;const char* error="NO DRIVE IN B:.";uint32_t(*stamp)()=nullptr;uint64_t root=0;
 bool fail(const char* s){error=s;return false;}
 bool say(bool ok){error=is_ex?ex.error:fat.error;return ok;}
 bool taken_in(bool ok){say(ok);mounted=ok;writable=ok&&(is_ex?ex.writable:fat.writable);root=is_ex?ex.root:fat.root;return ok;}
 bool mount(fat32::Device d){is_ex=false;ex.mounted=false;fat.stamp=stamp;return taken_in(fat.mount(d));}
 bool mount_ex(fat32::Device d){is_ex=true;fat.mounted=false;ex.stamp=stamp;return taken_in(ex.mount(d));}
 void leave(const char* why){mounted=writable=fat.mounted=ex.mounted=false;error=why;}
 const char* kind()const{return is_ex?"EXFAT":fat.kind();}
 uint64_t file_most()const{return is_ex?~0ull>>1:0xffffffffull;}
 uint64_t total_bytes()const{return is_ex?uint64_t(ex.clusters)*ex.cluster_bytes():uint64_t(fat.clusters)*fat.spc*512;}
 bool settle(){return !mounted||!is_ex||working||say(ex.settle());}            // the "in use" mark of exFAT goes away
 bool unsettled()const{return mounted&&is_ex&&ex.marked&&!working;}   // working: in the middle of saving a file
 bool resolve(const char* p,fat32::Entry& e){return say(is_ex?ex.resolve(p,e):fat.resolve(p,e));}
 template<class F> bool list(uint64_t place,F fn,unsigned limit=0){return say(is_ex?ex.list(place,fn,limit):fat.list(uint32_t(place),fn,limit));}
 template<class F> bool file(const fat32::Entry& e,F fn){return mine([&]{return is_ex?ex.file(e,fn):fat.file(e,fn);});}
 // fn may set `error` itself (with fail) before it returns false: that message is then kept.
 template<class F> bool mine(F call){error=nullptr;const bool ok=call();const char* own=error;say(ok);if(!ok&&own)error=own;return ok;}
 template<class F> bool write_stream(const char* p,uint64_t size,F fn){
  if(!mounted)return false;
  if(size>file_most())return fail("THIS KIND OF DRIVE CANNOT HOLD A FILE OF 4 GB OR MORE.");
  working=true;const bool ok=mine([&]{return is_ex?ex.write_stream(p,size,fn):fat.write_stream(p,uint32_t(size),fn);});working=false;return ok;}
 bool write_file(const char* p,const void* b,uint32_t n){return say(is_ex?ex.write_file(p,b,n):fat.write_file(p,b,n));}
 bool make_dir(const char* p){return say(is_ex?ex.make_dir(p):fat.make_dir(p));}
 bool remove(const char* p){return say(is_ex?ex.remove(p):fat.remove(p));}
 bool move(const char* a,const char* b){return say(is_ex?ex.move(a,b):fat.move(a,b));}
 bool free_bytes(uint64_t& n){return say(is_ex?ex.free_bytes(n):fat.free_bytes(n));}
 // Reading anywhere in a file: the sector that holds byte `off`, and how many follow it in one piece.
 bool locate(exfat::Pos& p,uint64_t off,uint64_t& lba,uint64_t& row){
  if(is_ex)return ex.locate(p,off,lba,row);
  const uint64_t bytes=fat.spc*512u,want=off/bytes;if(!p.at||want<p.nth){p.at=uint32_t(p.place);p.nth=0;}
  while(p.nth<want){uint32_t n;if(!fat.next(p.at,n)||!n)return false;p.at=n;++p.nth;}
  if(p.at<2||p.at>=fat.clusters+2)return false;
  const unsigned s=unsigned(off%bytes/512);lba=fat.clba(p.at)+s;row=fat.spc-s;return true;}
 bool sectors(uint64_t lba,unsigned n,uint8_t* to){
  auto& d=is_ex?ex.dev:fat.dev;if(lba>=d.sectors||n>d.sectors-lba)return false;
  if(d.read_run)return d.read_run(d.context,lba,n,to);
  for(unsigned i=0;i<n;++i)if(!d.read(d.context,lba+i,to+i*512))return false;
  return true;}
 // A file read from front to back while something else is written.
 struct Reader{exfat::Pos p{};uint64_t at=0,size=0,valid=0,have=0;unsigned n=0;};
 static inline uint8_t reader_window[64*512];                       // one Reader at a time
 void open_reader(const fat32::Entry& e,Reader& r){r={};r.p.place=e.cluster;r.size=e.size;r.valid=is_ex?e.valid:e.size;}
 bool read_next(Reader& r,uint8_t* b,unsigned n){
  if(n>r.size-r.at)return fail("THE FILE ENDED TOO EARLY.");
  while(n){
   const unsigned in=unsigned(r.at%512);unsigned k=512-in<n?512-in:n;
   if(r.at>=r.valid)for(unsigned i=0;i<k;++i)b[i]=0;
   else{
    const uint64_t s=r.at/512;
    if(!r.n||s<r.have||s>=r.have+r.n){uint64_t lba,row;r.n=0;if(!locate(r.p,s*512,lba,row))return fail("THE FILE COULD NOT BE READ.");const uint64_t w=(r.valid+511)/512-s;unsigned m=row<64?unsigned(row):64;if(m>w)m=unsigned(w);if(!sectors(lba,m,reader_window))return fail("THE FILE COULD NOT BE READ.");r.have=s;r.n=m;}
    const uint8_t* f=reader_window+(s-r.have)*512+in;for(unsigned i=0;i<k;++i)b[i]=r.at+i<r.valid?f[i]:0;}
   b+=k;n-=k;r.at+=k;}
  return true;}
 bool copy_file(const char* from,const char* to){
  fat32::Entry e;if(!resolve(from,e))return false;
  if(e.directory)return fail("ONLY FILES CAN BE COPIED.");
  Reader r;open_reader(e,r);return write_stream(to,e.size,[&](uint8_t* b,unsigned n){return read_next(r,b,n);});}
};
