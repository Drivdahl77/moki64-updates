// MOKI 64 0.110.0: an image of drive C, one file on the Dell that holds the whole drive, and putting it back. No hardware here: a JoeFS disk on one
// side, an SMB client on the other, one small step at a time. kernel/imager.inc makes images from the desktop; kernel/rescue.inc puts one back.
//
// The file, all numbers little-endian:
//   0       Head (4096 bytes, with its own checksum; `whole` is set only after everything was read back from the Dell and found right)
//   4096    the blocks of drive C that hold something, 4096 bytes each, packed one after the other in the order of the drive
//   table   the runs (first block, how many), then a CRC-32 for every 64 KB of the packed blocks
// What is in use is what JoeFS itself reserves (both file lists and every file either of them knows, deleted ones that can still be brought back
// too), plus the places the notes of UNDELETE /OLD point at.
// While an image is made the drive must hold still: Fs::frozen refuses every change. Putting back wipes the two superblocks first and writes them
// last, so a drive that was only half done is never taken for a good one; started again, it simply goes from the beginning.
#pragma once
#include "joefs64.hpp"
#include "smb.hpp"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
namespace di{
constexpr const char* folder="BACKUP\\IMAGES",* unfinished="BACKUP\\IMAGES\\UNFINISHED.TMP";
constexpr uint64_t head_magic=0x31474d49494b4f4dull;                        // "MOKIIMG1"
constexpr unsigned block=4096,piece_blocks=16,piece_bytes=block*piece_blocks;
struct Run{uint64_t start,count;};
struct Head{uint64_t magic,disk_blocks,used,runs,pieces,table_at,table_bytes,made;uint32_t table_crc,whole,files,crc;char version[24],when[40],drive[48];uint8_t pad[4096-8*8-4*4-24-40-48];};
static_assert(sizeof(Head)==4096);
inline uint32_t head_crc(Head h){h.crc=0;return jfs::crc(&h,sizeof h);}
inline uint64_t pieces_for(uint64_t used){return (used+piece_blocks-1)/piece_blocks;}
inline uint64_t table_bytes(uint64_t runs,uint64_t used){return runs*sizeof(Run)+pieces_for(used)*4;}
// Runs lie on the drive in order, do not touch each other's blocks, begin with block 0 and 1 (the superblocks) and add up.
inline bool runs_good(const Run* r,uint64_t n,uint64_t used,uint64_t disk){
 uint64_t at=0,sum=0;for(uint64_t i=0;i<n;++i){if(!r[i].count||r[i].start<at||r[i].start>=disk||r[i].count>disk-r[i].start)return false;at=r[i].start+r[i].count;sum+=r[i].count;}
 return n&&sum==used&&!r[0].start&&r[0].count>=2;}
// Walks along the runs: where packed block `k` lives, and how many follow it there.
struct Walk{const Run* r=nullptr;uint64_t n=0,i=0,in=0;
 void begin(const Run* a,uint64_t c){r=a;n=c;i=in=0;}
 uint64_t place()const{return r[i].start+in;}
 unsigned stretch(unsigned most)const{const uint64_t l=r[i].count-in;return l<most?unsigned(l):most;}
 void go(unsigned k){in+=k;if(in==r[i].count){++i;in=0;}}};
struct Common{
 smb::Client* cl=nullptr;uint8_t* buf=nullptr;const char* fatal=nullptr;smb::FileId id{};bool open=false;     // buf: 64 KB
 bool dead()const{return cl->status==0xffffffffu;}
 bool stop(const char* w){fatal=w;return false;}
 bool gone(){open=false;return stop("The Dell stopped answering.");}
 bool shut(){if(!open)return true;open=false;cl->close(id);return !dead();}
 bool get(uint64_t at,uint8_t* to,uint64_t n){while(n){const int r=cl->read(id,at,to,n>65536?65536u:unsigned(n));if(r<=0)return false;at+=unsigned(r);to+=r;n-=unsigned(r);}return true;}
 bool put(uint64_t at,const uint8_t* p,uint64_t n){while(n){const int w=cl->write(id,at,p,n>65536?65536u:unsigned(n));if(w<=0)return false;at+=unsigned(w);p+=w;n-=unsigned(w);}return true;}
};
// ---- making one ------------------------------------------------------------------------------------------------------------------
struct Maker:Common{
 enum Phase{IDLE,OPEN,DATA,TABLE,CHECK,FINISH,DONE};
 Phase phase=IDLE;jfs::Fs* fs=nullptr;Run* run=nullptr;uint32_t* sum=nullptr;Head h{};Walk walk;uint64_t piece=0;unsigned sub=0;char name[120]="";
 // Holds the drive still and counts what there is to save. Returns the bytes of memory that begin() needs.
 uint64_t look(jfs::Fs* f){
  fs=f;fs->mark();const auto& b=fs->banks[fs->active];
  if(b.version==2)for(const auto& t:b.tombs)if(t.magic==jfs::tomb_magic&&t.start<fs->nb&&t.blocks<=fs->nb-t.start)for(uint64_t k=0;k<t.blocks;++k)fs->used[t.start+k]=1;
  h=Head{};for(uint64_t k=0;k<fs->nb;++k)if(fs->used[k]){++h.used;if(!k||!fs->used[k-1])++h.runs;}
  return table_bytes(h.runs,h.used);}
 void begin(uint8_t* table,const char* file,uint64_t made,const char* when,const char* version,const char* drive){
  run=reinterpret_cast<Run*>(table);uint64_t n=0;for(uint64_t k=0;k<fs->nb;++k)if(fs->used[k]){if(!k||!fs->used[k-1])run[n++]={k,0};++run[n-1].count;}
  sum=reinterpret_cast<uint32_t*>(table+n*sizeof(Run));
  h.magic=head_magic;h.disk_blocks=fs->nb;h.pieces=pieces_for(h.used);h.table_at=block+h.used*block;h.table_bytes=table_bytes(h.runs,h.used);h.made=made;
  for(unsigned i=1;i<jfs::capacity;++i)h.files+=fs->entries()[i].kind==1;
  const auto text=[](char* d,const char* s,unsigned cap){unsigned i=0;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;};text(h.when,when,sizeof h.when);text(h.version,version,sizeof h.version);text(h.drive,drive,sizeof h.drive);
  text(name,folder,sizeof name);unsigned l=unsigned(jfs::length(name));name[l++]='\\';text(name+l,file,unsigned(sizeof name-l));
  walk.begin(run,h.runs);piece=0;sub=0;fatal=nullptr;open=false;phase=OPEN;}
 unsigned bytes_of(uint64_t p)const{const uint64_t left=h.used-p*piece_blocks;return left<piece_blocks?unsigned(left)*block:piece_bytes;}
 bool end(const char* w){const bool there=phase!=OPEN;stop(w);if(shut()&&there)cl->remove(unfinished,false);phase=DONE;return false;}
 bool lost(){phase=DONE;return gone();}
 bool refused(const char* w){return dead()?lost():end(cl->status==smb::ST_NO_ROOM?"The Dell's disk is full.":w);}
 void cancel(){if(phase!=IDLE&&phase!=DONE)end("Stopped.");phase=IDLE;}
 bool step(unsigned bytes){                                                  // bytes: how much at most crosses the network now (16 to 64 KB)
  if(phase==IDLE||phase==DONE)return false;
  if(!fs->frozen||!fs->mounted)return end("Drive C did not hold still.");
  switch(phase){
  case OPEN:
   {const char* const need[2]={"BACKUP",folder};for(const char* p:need)if(!cl->make_folder(p)&&cl->status!=smb::ST_EXISTS)return refused("The Dell does not let MOKI make the folder for images.");}
   if(!cl->create(unfinished,0x0012019Fu,5,0x40,0x80,id))return refused("The Dell does not let MOKI write the image.");
   open=true;h.whole=0;h.crc=head_crc(h);
   if(!put(0,reinterpret_cast<const uint8_t*>(&h),sizeof h))return refused("The Dell does not let MOKI write the image.");
   phase=DATA;return true;
  case DATA:{
   const unsigned all=bytes_of(piece);
   if(!sub){for(unsigned k=0;k<all/block;){const unsigned s=walk.stretch(all/block-k);if(!fs->read_run(walk.place(),s,buf+k*block))return end("Drive C could not be read.");walk.go(s);k+=s;}
    sum[piece]=jfs::crc(buf,all);}
   const unsigned k=all-sub<bytes?all-sub:bytes;if(!put(block+piece*piece_bytes+sub,buf+sub,k))return refused("The Dell stopped taking the image.");
   sub+=k;if(sub==all){sub=0;if(++piece==h.pieces){phase=TABLE;}}
   return true;}
  case TABLE:
   h.table_crc=jfs::crc(run,size_t(h.table_bytes));if(!put(h.table_at,reinterpret_cast<const uint8_t*>(run),h.table_bytes))return refused("The Dell stopped taking the image.");
   piece=0;phase=CHECK;return true;
  case CHECK:{                                                              // everything is read back from the Dell
   const unsigned all=bytes_of(piece),k=all-sub<bytes?all-sub:bytes;if(!get(block+piece*piece_bytes+sub,buf+sub,k))return refused("The image could not be read back from the Dell.");
   sub+=k;if(sub<all)return true;
   sub=0;if(jfs::crc(buf,all)!=sum[piece])return end("What arrived on the Dell is not what was sent.");
   if(++piece==h.pieces){
    uint32_t c=~0u;for(uint64_t at=0;at<h.table_bytes;){const unsigned n=h.table_bytes-at<piece_bytes?unsigned(h.table_bytes-at):piece_bytes;if(!get(h.table_at+at,buf,n))return refused("The image could not be read back from the Dell.");c=jfs::crc_update(c,buf,n);at+=n;}
    if(~c!=h.table_crc)return end("What arrived on the Dell is not what was sent.");
    phase=FINISH;}
   return true;}
  case FINISH:
   h.whole=1;h.crc=head_crc(h);if(!put(0,reinterpret_cast<const uint8_t*>(&h),sizeof h))return refused("The Dell stopped taking the image.");
   if(!shut())return lost();
   if(!cl->rename(unfinished,name))return refused("The image could not get its name on the Dell.");
   phase=DONE;return false;
  default:return false;}
 }
 unsigned percent()const{if(!h.pieces||phase<=OPEN)return 0;if(phase>=FINISH)return 100;const uint64_t d=phase==DATA?piece:phase==TABLE?h.pieces:h.pieces+piece;return unsigned(d*100/(2*h.pieces));}
};
// ---- putting one back ----------------------------------------------------------------------------------------------------------------
struct Restorer:Common{
 enum Phase{IDLE,CHECK,WIPE,WRITE,LAST,DONE};
 Phase phase=IDLE;jfs::Device dev{};uint64_t room=0;Run* run=nullptr;uint32_t* sum=nullptr;Head h{};Walk walk;uint64_t piece=0;char name[300]="";uint8_t* back=nullptr;uint8_t super[2*block];   // back: 64 KB
 // The head alone, for the list. False: this is not a whole image.
 bool head(const char* file){
  if(!cl->create(file,0x00120089u,1,0x40,0,id)){if(dead())return gone();return stop("The image could not be opened.");}
  open=true;const bool ok=get(0,reinterpret_cast<uint8_t*>(&h),sizeof h);if(!ok&&dead())return gone();
  if(!shut())return gone();
  if(!ok||h.magic!=head_magic||h.crc!=head_crc(h))return stop("That is not an image of drive C, or it is damaged.");
  h.version[23]=h.when[39]=h.drive[47]=0;
  if(h.whole!=1)return stop("That image was never finished.");
  if(h.disk_blocks<jfs::base_blocks||h.disk_blocks>jfs::max_blocks||!h.used||h.used>h.disk_blocks||!h.runs||h.runs>h.used||h.pieces!=pieces_for(h.used)||h.table_at!=block+h.used*block||h.table_bytes!=table_bytes(h.runs,h.used))return stop("That image is damaged.");
  return true;}
 // After head(): table is h.table_bytes of memory. Reads the table and gets ready to check the whole image before anything is written.
 bool begin(const char* file,uint8_t* table,jfs::Device d,uint64_t blocks){
  dev=d;room=blocks;name[0]=0;unsigned l=0;for(;file[l]&&l+1<sizeof name;++l)name[l]=file[l];name[l]=0;fatal=nullptr;
  if(h.disk_blocks>room)return stop("Drive C on this computer is smaller than the one in the image.");
  if(!again())return false;
  if(!get(h.table_at,table,h.table_bytes)){if(dead())return gone();return stop("That image is damaged.");}
  if(jfs::crc(table,size_t(h.table_bytes))!=h.table_crc)return stop("That image is damaged.");
  run=reinterpret_cast<Run*>(table);sum=reinterpret_cast<uint32_t*>(table+h.runs*sizeof(Run));
  if(!runs_good(run,h.runs,h.used,h.disk_blocks))return stop("That image is damaged.");
  piece=0;phase=CHECK;return true;}
 bool again(){                                                              // opens the image (once more, after the line broke): the work goes on where it was
  fatal=nullptr;open=false;if(!cl->create(name,0x00120089u,1,0x40,0,id)){if(dead())return gone();return stop("The image could not be opened.");}open=true;return true;}
 unsigned bytes_of(uint64_t p)const{const uint64_t left=h.used-p*piece_blocks;return left<piece_blocks?unsigned(left)*block:piece_bytes;}
 bool fetch(){if(!get(block+piece*piece_bytes,buf,bytes_of(piece))){if(dead())return gone();return stop("The image could not be read all the way.");}
  return jfs::crc(buf,bytes_of(piece))==sum[piece]?true:stop("The image is damaged.");}
 bool out(uint64_t at,unsigned n,const uint8_t* p){if(n>1&&dev.write_n&&dev.write_n(dev.context,at,n,p))return true;for(unsigned i=0;i<n;++i)if(!dev.write(dev.context,at+i,p+i*block))return false;return true;}
 bool in(uint64_t at,unsigned n,uint8_t* p){if(n>1&&dev.read_n&&dev.read_n(dev.context,at,n,p))return true;for(unsigned i=0;i<n;++i)if(!dev.read(dev.context,at+i,p+i*block))return false;return true;}
 bool sure(uint64_t at,unsigned n,const uint8_t* p){                          // written, read back, compared
  if(!out(at,n,p)||!in(at,n,back))return false;
  for(unsigned i=0;i<n*block;++i)if(back[i]!=p[i])return false;
  return true;}
 bool touched()const{return phase==WRITE||phase==LAST;}                        // from here on the old drive C is gone
 // Nothing is written before phase becomes WIPE, and that needs go().
 bool ready_to_write()const{return phase==WIPE;}
 bool step(){
  switch(phase){
  case IDLE:case DONE:return false;
  case CHECK:if(!fetch())return false;if(++piece==h.pieces){piece=0;phase=WIPE;return false;}return true;
  case WIPE:{
   for(unsigned i=0;i<piece_bytes;++i)buf[i]=0;
   phase=WRITE;walk.begin(run,h.runs);piece=0;
   if(!sure(0,2,buf)||!dev.flush(dev.context))return stop("The drive did not take what was written.");
   return true;}
  case WRITE:{
   if(!fetch())return false;
   const unsigned n=bytes_of(piece)/block;
   for(unsigned k=0;k<n;){
    unsigned s=walk.stretch(n-k);const uint64_t p=walk.place();
    if(p<2){for(unsigned i=0;i<block;++i)super[p*block+i]=buf[k*block+i];s=1;}          // the superblocks wait until everything else is there
    else if(!sure(p,s,buf+k*block))return stop("The drive did not take what was written.");
    walk.go(s);k+=s;}
   if(++piece==h.pieces)phase=LAST;
   return true;}
  case LAST:
   if(!dev.flush(dev.context)||!sure(1,1,super+block)||!dev.flush(dev.context)||!sure(0,1,super)||!dev.flush(dev.context))return stop("The drive did not take what was written.");
   if(open){open=false;cl->close(id);}
   fatal=nullptr;phase=DONE;return false;}
  return false;}
 unsigned percent()const{return !h.pieces?0:phase>=LAST?100:unsigned(piece*100/h.pieces);}
};
}
#pragma GCC diagnostic pop
