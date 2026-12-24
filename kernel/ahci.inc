// DISKINFO (0.30.1): stage 2 of the storage driver. For each SATA drive the AHCI controller reports,
// it sends ONE command, ATA IDENTIFY DEVICE ("who are you?"), and shows the model, size and kind.
// IDENTIFY only asks the drive to describe itself. It does not read anything you stored on the drive
// and it cannot write. Every wait has a time-out. Included from kernel/net.inc after disks.inc.

namespace ahcix{
using usbx::rd;using usbx::wr;using usbx::wait_for;
constexpr uint32_t CMD_ST=1u,CMD_FRE=1u<<4,CMD_FR=1u<<14,CMD_CR=1u<<15;
struct Info{char model[41];char firmware[9];uint64_t sectors;unsigned sector_bytes;unsigned rotation;bool lba48;};
const char* why="";
inline uint8_t* vptr(uint64_t phys){return usbx::virt(phys);}
// stop the port's command engine and the receive-FIS engine; true if both stopped
bool stop_port(uint64_t base,uint32_t pb){
 uint32_t c=rd(base,pb+0x18);
 if(c&(CMD_ST|CMD_CR)){wr(base,pb+0x18,c&~CMD_ST);if(!wait_for(base,pb+0x18,CMD_CR,0,600)){why="THE PORT WOULD NOT STOP";return false;}}
 c=rd(base,pb+0x18);
 if(c&(CMD_FRE|CMD_FR)){wr(base,pb+0x18,c&~CMD_FRE);if(!wait_for(base,pb+0x18,CMD_FR,0,600)){why="THE PORT WOULD NOT STOP RECEIVING";return false;}}
 return true;
}
void text_from_words(const uint16_t* w,unsigned first,unsigned count,char* out){
 unsigned n=0;
 for(unsigned i=0;i<count;++i){out[n++]=char(w[first+i]>>8);out[n++]=char(w[first+i]&0xff);}
 while(n&&(out[n-1]==' '||out[n-1]==0))--n;
 for(unsigned i=0;i<n;++i)if(out[i]<32||out[i]>126)out[i]='?';
 out[n]=0;
}
// One open port: command list, FIS area, one command table and one 4 KiB data page.
// A session may only write inside the window [w_first, w_last] (in sectors), and only if can_write is set.
// DISKINFO and PARTITIONS sessions never have a window, so they can never write anything.
struct Session{uint64_t base=0,clb=0,fb=0,ct=0,buf=0;uint32_t pb=0;unsigned sb=512;bool can_write=false;uint64_t w_first=0,w_last=0;};
bool open_port(uint64_t base,unsigned port,bool s64,Session& s){
 s.base=base;s.pb=0x100+0x80u*port;const uint32_t pb=s.pb;
 if(!stop_port(base,pb))return false;
 s.clb=zeroed_page();s.fb=zeroed_page();s.ct=zeroed_page();s.buf=zeroed_page();
 if(!s.clb||!s.fb||!s.ct||!s.buf){why="OUT OF MEMORY";return false;}
 if(!s64&&((s.clb|s.fb|s.ct|s.buf)>>32)){why="MEMORY IS ABOVE WHAT THIS CONTROLLER CAN REACH";return false;}
 wr(base,pb+0x00,uint32_t(s.clb));wr(base,pb+0x04,uint32_t(s.clb>>32));
 wr(base,pb+0x08,uint32_t(s.fb));wr(base,pb+0x0c,uint32_t(s.fb>>32));
 wr(base,pb+0x30,0xffffffffu);wr(base,pb+0x10,0xffffffffu);            // clear old errors and events
 wr(base,pb+0x18,rd(base,pb+0x18)|CMD_FRE);
 if(!wait_for(base,pb+0x20,0x88,0,1000)){why="THE DRIVE IS BUSY";stop_port(base,pb);return false;}
 wr(base,pb+0x18,rd(base,pb+0x18)|CMD_ST);
 return true;
}
void close_port(Session& s){stop_port(s.base,s.pb);}
// Run one command through the data page. Only four commands exist here: IDENTIFY DEVICE (0xEC),
// READ DMA EXT (0x25), WRITE DMA EXT (0x35) and FLUSH CACHE EXT (0xEA). A write is refused unless
// the session was given a window and every sector of it lies inside that window: this check is the
// last line of defence that keeps MOKI 64 from touching any partition but its own.
bool run(Session& s,uint8_t cmd,uint64_t lba,unsigned sectors,unsigned bytes){
 const bool write=cmd==0x35,flush=cmd==0xEA;
 if(cmd!=0xEC&&cmd!=0x25&&!write&&!flush){why="INTERNAL: BAD COMMAND";return false;}
 if(flush){bytes=0;sectors=0;}
 else if(bytes<2||bytes>4096||(bytes&1)||(cmd!=0xEC&&!sectors)){why="INTERNAL: BAD COMMAND";return false;}
 if(write&&(!s.can_write||lba<s.w_first||sectors>s.w_last+1||lba>s.w_last+1-sectors)){why="REFUSED: THAT IS OUTSIDE THE MOKI 64 PARTITION";return false;}
 const uint32_t pb=s.pb;
 uint32_t* hdr=reinterpret_cast<uint32_t*>(vptr(s.clb));
 hdr[0]=5u|(write?(1u<<6):0u)|(bytes?(1u<<16):0u);hdr[1]=0;hdr[2]=uint32_t(s.ct);hdr[3]=uint32_t(s.ct>>32);
 uint8_t* t=vptr(s.ct);
 for(unsigned i=0;i<0x40;++i)t[i]=0;
 t[0]=0x27;t[1]=0x80;t[2]=cmd;
 if(cmd==0x25||write){
  t[4]=uint8_t(lba);t[5]=uint8_t(lba>>8);t[6]=uint8_t(lba>>16);t[7]=0x40;t[8]=uint8_t(lba>>24);t[9]=uint8_t(lba>>32);t[10]=uint8_t(lba>>40);
  t[12]=uint8_t(sectors);t[13]=uint8_t(sectors>>8);
 }
 if(flush)t[7]=0x40;
 if(bytes){
  uint32_t* prd=reinterpret_cast<uint32_t*>(t+0x80);
  prd[0]=uint32_t(s.buf);prd[1]=uint32_t(s.buf>>32);prd[2]=0;prd[3]=(bytes-1)|(1u<<31);
 }
 usbx::fence();
 wr(s.base,pb+0x10,0xffffffffu);
 wr(s.base,pb+0x38,1);
 const bool done=wait_for(s.base,pb+0x38,1,0,flush?20000:5000);
 const uint32_t is=rd(s.base,pb+0x10),tfd=rd(s.base,pb+0x20);
 if(!done){why="THE DRIVE DID NOT ANSWER";return false;}
 if((is&(1u<<30))||(tfd&1)){why="THE DRIVE REPORTED AN ERROR";return false;}
 return true;
}
constexpr unsigned bulk_pages=16;
// 0.63.6: several 4 KiB blocks in one command (up to 16): one PRD entry per page, so the pages need not touch.
bool run_bulk(Session& s,const uint64_t* pages,bool write,uint64_t lba,unsigned blocks,unsigned per){
 if(!blocks||blocks>bulk_pages)return false;
 const unsigned sectors=blocks*per;
 if(write&&(!s.can_write||lba<s.w_first||sectors>s.w_last+1||lba>s.w_last+1-sectors)){why="REFUSED: THAT IS OUTSIDE THE MOKI 64 PARTITION";return false;}
 const uint32_t pb=s.pb;
 uint32_t* hdr=reinterpret_cast<uint32_t*>(vptr(s.clb));
 hdr[0]=5u|(write?(1u<<6):0u)|(blocks<<16);hdr[1]=0;hdr[2]=uint32_t(s.ct);hdr[3]=uint32_t(s.ct>>32);
 uint8_t* t=vptr(s.ct);
 for(unsigned i=0;i<0x40;++i)t[i]=0;
 const uint8_t cmd=write?0x35:0x25;
 t[0]=0x27;t[1]=0x80;t[2]=cmd;
 t[4]=uint8_t(lba);t[5]=uint8_t(lba>>8);t[6]=uint8_t(lba>>16);t[7]=0x40;t[8]=uint8_t(lba>>24);t[9]=uint8_t(lba>>32);t[10]=uint8_t(lba>>40);
 t[12]=uint8_t(sectors);t[13]=uint8_t(sectors>>8);
 uint32_t* prd=reinterpret_cast<uint32_t*>(t+0x80);
 for(unsigned i=0;i<blocks;++i){prd[i*4]=uint32_t(pages[i]);prd[i*4+1]=uint32_t(pages[i]>>32);prd[i*4+2]=0;prd[i*4+3]=4095|((i+1==blocks)?(1u<<31):0u);}
 usbx::fence();
 wr(s.base,pb+0x10,0xffffffffu);
 wr(s.base,pb+0x38,1);
 const bool done=wait_for(s.base,pb+0x38,1,0,10000);
 const uint32_t is=rd(s.base,pb+0x10),tfd=rd(s.base,pb+0x20);
 if(!done){why="THE DRIVE DID NOT ANSWER";return false;}
 if((is&(1u<<30))||(tfd&1)){why="THE DRIVE REPORTED AN ERROR";return false;}
 return true;
}
bool identify(Session& s,Info& info){
 if(!run(s,0xEC,0,0,512))return false;
 const uint16_t* w=reinterpret_cast<const uint16_t*>(vptr(s.buf));
 if(w[0]&0x8000){why="THIS IS NOT AN ATA DRIVE";return false;}
 text_from_words(w,27,20,info.model);text_from_words(w,23,4,info.firmware);
 info.lba48=(w[83]&(1u<<10))!=0;
 info.sectors=info.lba48?(uint64_t(w[100])|(uint64_t(w[101])<<16)|(uint64_t(w[102])<<32)|(uint64_t(w[103])<<48)):(uint64_t(w[60])|(uint64_t(w[61])<<16));
 info.sector_bytes=512;
 if((w[106]&0xC000)==0x4000&&(w[106]&(1u<<12))){const uint32_t words=uint32_t(w[117])|(uint32_t(w[118])<<16);if(words>=256&&words<=16384)info.sector_bytes=words*2;}
 info.rotation=w[217];
 s.sb=info.sector_bytes;
 return true;
}
// The partition MOKI 64 uses as drive C, once claimed at boot (0.31.0). Its port stays open.

struct Active{uint64_t bulk[bulk_pages]{};bool on=false;Session s;uint64_t base=0;unsigned port=0,per=8;uint64_t first=0,sectors=0,blocks=0;char model[41]={};};
Active A;
bool identify(uint64_t base,unsigned port,bool s64,Info& info){
 if(A.on&&A.base==base&&A.port==port)return identify(A.s,info);              // already open: do not disturb it
 Session s;
 if(!open_port(base,port,s64,s))return false;
 const bool ok=identify(s,info);
 close_port(s);
 return ok;
}
}
void cmd_diskinfo(){
 using namespace ahcix;
 if(!pci_count)pci_scan();
 unsigned found=0,drives=0;
 for(unsigned i=0;i<pci_count;++i){
  const PciDevice& d=pci_devices[i];
  if(d.cls!=0x01||d.sub!=0x06||d.progif!=0x01)continue;
  ++found;
  const uint64_t phys=dsk::bar_phys(d,0x24);
  if(!phys){say("THE SATA CONTROLLER HAS NO REGISTER ADDRESS.\n");continue;}
  pci_write(d.bus,d.dev,d.fn,4,(pci_read(d.bus,d.dev,d.fn,4)&0xffffu)|0x6u);           // memory space and bus mastering on
  const uint64_t base=map_mmio(phys,0x2000);
  if(!base){say("COULD NOT MAP THE SATA CONTROLLER.\n");continue;}
  const uint32_t cap=rd(base,0),ghc=rd(base,4),pi=rd(base,0x0c);
  if(cap==0xffffffffu){say("THE SATA CONTROLLER READS AS ALL ONES. STOPPING.\n");continue;}
  if(!(ghc>>31)){say("THE SATA CONTROLLER IS NOT IN AHCI MODE. STOPPING.\n");continue;}
  for(unsigned p=0;p<32;++p){
   if(!((pi>>p)&1))continue;
   const uint32_t pb=0x100+0x80u*p;
   if((rd(base,pb+0x28)&15)!=3||rd(base,pb+0x24)!=0x00000101u)continue;
   say("SATA PORT ");number(p);say(":\n");
   Info info;why="";
   if(!identify(base,p,(cap>>31)&1,info)){say("   ");say(why);say(".\n");continue;}
   ++drives;
   say("   MODEL    ");say(info.model[0]?info.model:"(NONE GIVEN)");say("\n");
   say("   FIRMWARE ");say(info.firmware[0]?info.firmware:"(NONE GIVEN)");say("\n");
   const uint64_t bytes=info.sectors*info.sector_bytes,mb=bytes/1000000,gb10=bytes/100000000;
   say("   SIZE     ");number(info.sectors);say(" SECTORS OF ");number(info.sector_bytes);say(" BYTES = ");
   if(mb>=1000){number(gb10/10);say(".");number(gb10%10);say(" GB");}else{number(mb);say(" MB");}
   say(info.lba48?" (48-BIT ADDRESSING)\n":"\n");
   say("   KIND     ");
   if(info.rotation==1)say("SOLID STATE (SSD)\n");
   else if(info.rotation>=0x0401)say("SPINNING DISK, ");else say("NOT REPORTED\n");
   if(info.rotation>=0x0401){number(info.rotation);say(" RPM\n");}
  }
 }
 if(!found)say("NO SATA (AHCI) CONTROLLER FOUND.\n");
 else if(!drives)say("NO SATA DRIVE ANSWERED.\n");
 else say("THIS ONLY ASKED EACH DRIVE WHO IT IS. NOTHING STORED ON IT WAS READ, AND NOTHING WAS WRITTEN.\n");
}

// PARTITIONS (0.30.2): stage 3. Reads the first sectors of each SATA drive (READ DMA EXT, read-only)
// and shows the partition table Windows, Linux or a tool put there. Nothing is written.
namespace ahcix{
void say_size(uint64_t bytes){
 const uint64_t mb=bytes/1000000,gb10=bytes/100000000;
 if(mb>=1000){number(gb10/10);say(".");number(gb10%10);say(" GB");}else{number(mb);say(" MB");}
}
bool read_at(Session& s,uint64_t lba,unsigned bytes){return run(s,0x25,lba,bytes/s.sb,bytes);}
// Read the partition table into t. On failure returns false with `stage` and `why` describing it.
const char* stage="";
bool load_table(Session& s,const Info& info,parts::Table& t,bool& has_mbr){
 const unsigned sb=info.sector_bytes;
 has_mbr=false;
 if(sb<512||sb>4096||(sb&(sb-1))){stage="THE SECTOR SIZE";why="UNUSUAL SECTOR SIZE";return false;}
 s.sb=sb;
 if(!read_at(s,0,sb)){stage="SECTOR 0";return false;}
 has_mbr=parts::parse_mbr(vptr(s.buf),t);
 if(!read_at(s,1,sb)){stage="SECTOR 1";return false;}
 parts::parse_gpt_header(vptr(s.buf),sb,info.sectors,t);
 if(t.gpt){
  const uint64_t total=uint64_t(t.entry_count)*t.entry_size;
  if(total>131072){t.gpt_header_bad=true;t.gpt=false;}
  else{
   parts::Crc crc;t.count=0;uint64_t done=0;
   while(done<total){
    uint64_t left=total-done;unsigned want=left>4096?4096:unsigned(left);
    unsigned rd_bytes=(want+sb-1)/sb*sb;
    if(!read_at(s,t.entries_lba+done/sb,rd_bytes)){stage="THE PARTITION LIST";return false;}
    const uint8_t* b=vptr(s.buf);
    parts::crc_add(crc,b,want);
    for(unsigned o=0;o+t.entry_size<=want;o+=t.entry_size)parts::add_gpt_entry(b+o,t);
    done+=want;
   }
   if(parts::crc_end(crc)!=t.entries_crc)t.gpt_entries_bad=true;
  }
 }
 return true;
}
void show_table(Session& s,const Info& info){
 parts::Table t;bool has_mbr=false;
 if(!load_table(s,info,t,has_mbr)){say("   COULD NOT READ ");say(stage);say(": ");say(why);say(".\n");return;}
 if(t.gpt){say("   PARTITION TABLE: GPT");say(t.gpt_entries_bad?" (THE LIST'S CHECKSUM DOES NOT MATCH; TREAT WITH CARE)\n":" (CHECKSUMS OK)\n");}
 else if(has_mbr&&t.protective){say("   PARTITION TABLE: GPT PROTECTIVE MBR, BUT THE GPT HEADER IS ");say(t.gpt_header_bad?"DAMAGED":"MISSING");say(".\n");}
 else if(has_mbr)say("   PARTITION TABLE: MBR (OLD STYLE)\n");
 else{say("   NO PARTITION TABLE FOUND (THE DRIVE IS EMPTY OR USES SOMETHING ELSE).\n");return;}
 if(!t.count){say("   NO PARTITIONS LISTED.\n");return;}
 for(unsigned i=0;i<t.count;++i){
  const parts::Entry& e=t.e[i];
  say("   ");number(i+1);say("  ");say(e.gpt?parts::gpt_type_name(e.guid):parts::mbr_type_name(e.mbr_type));
  say(e.boot?" (BOOT FLAG)":"");
  say("   START ");number(e.first);say("   SIZE ");say_size((e.last>=e.first?(e.last-e.first+1):0)*info.sector_bytes);
  if(e.gpt&&e.name[0]){say("   \"");say(e.name);say("\"");}
  say("\n");
 }
 if(t.count>=parts::max_entries)say("   (ONLY THE FIRST 16 ARE SHOWN)\n");
}
}
void cmd_partitions(){
 using namespace ahcix;
 if(!pci_count)pci_scan();
 unsigned found=0,drives=0;
 for(unsigned i=0;i<pci_count;++i){
  const PciDevice& d=pci_devices[i];
  if(d.cls!=0x01||d.sub!=0x06||d.progif!=0x01)continue;
  ++found;
  const uint64_t phys=dsk::bar_phys(d,0x24);
  if(!phys){say("THE SATA CONTROLLER HAS NO REGISTER ADDRESS.\n");continue;}
  pci_write(d.bus,d.dev,d.fn,4,(pci_read(d.bus,d.dev,d.fn,4)&0xffffu)|0x6u);
  const uint64_t base=map_mmio(phys,0x2000);
  if(!base){say("COULD NOT MAP THE SATA CONTROLLER.\n");continue;}
  const uint32_t cap=rd(base,0),ghc=rd(base,4),pi=rd(base,0x0c);
  if(cap==0xffffffffu){say("THE SATA CONTROLLER READS AS ALL ONES. STOPPING.\n");continue;}
  if(!(ghc>>31)){say("THE SATA CONTROLLER IS NOT IN AHCI MODE. STOPPING.\n");continue;}
  for(unsigned p=0;p<32;++p){
   if(!((pi>>p)&1))continue;
   const uint32_t pb=0x100+0x80u*p;
   if((rd(base,pb+0x28)&15)!=3||rd(base,pb+0x24)!=0x00000101u)continue;
   say("SATA PORT ");number(p);say(": ");
   Session local;Info info;why="";
   const bool reuse=A.on&&A.base==base&&A.port==p;
   Session& s=reuse?A.s:local;
   if(!reuse&&!open_port(base,p,(cap>>31)&1,s)){say(why);say(".\n");continue;}
   if(!identify(s,info)){say(why);say(".\n");if(!reuse)close_port(s);continue;}
   ++drives;
   say(info.model[0]?info.model:"(NO NAME)");say(", ");say_size(info.sectors*info.sector_bytes);say("\n");
   show_table(s,info);
   if(reuse)say("   (THE \"MOKI64\" PARTITION BELOW IS MOKI 64'S DRIVE C.)\n");
   if(!reuse)close_port(s);
  }
 }
 if(!found)say("NO SATA (AHCI) CONTROLLER FOUND.\n");
 else if(!drives)say("NO SATA DRIVE ANSWERED.\n");
 else say("THIS ONLY READ THE PARTITION TABLE. NOTHING WAS WRITTEN.\n");
}

// ---- drive C on a real SATA drive (0.31.0) -------------------------------------------------------------
// At boot, if there is no emulator IDE disk, look for a GPT partition named exactly "MOKI64" that is at
// least 128 MiB. If one exists, MOKI 64 uses its first 128 MiB as drive C (JoeFS 64). Every write
// is checked against that window, so no other partition and no other part of the drive can be changed.
constexpr uint64_t jfs_bytes=134217728ull;      // 32768 blocks of 4 KiB: what JoeFS 64 uses
bool name_is_moki64(const char* n){const char* w="MOKI64";for(int i=0;i<6;++i){char c=n[i];if(c>='a'&&c<='z')c=char(c-32);if(c!=w[i])return false;}return n[6]==0;}
bool ahci_storage_init(){
 using namespace ahcix;
 if(!pci_count)pci_scan();
 for(unsigned i=0;i<pci_count;++i){
  const PciDevice& d=pci_devices[i];
  if(d.cls!=0x01||d.sub!=0x06||d.progif!=0x01)continue;
  const uint64_t phys=dsk::bar_phys(d,0x24);
  if(!phys)continue;
  pci_write(d.bus,d.dev,d.fn,4,(pci_read(d.bus,d.dev,d.fn,4)&0xffffu)|0x6u);
  const uint64_t base=map_mmio(phys,0x2000);
  if(!base)continue;
  const uint32_t cap=rd(base,0),ghc=rd(base,4),pi=rd(base,0x0c);
  if(cap==0xffffffffu||!(ghc>>31))continue;
  for(unsigned p=0;p<32;++p){
   if(!((pi>>p)&1))continue;
   const uint32_t pb=0x100+0x80u*p;
   if((rd(base,pb+0x28)&15)!=3||rd(base,pb+0x24)!=0x00000101u)continue;
   Session s;Info info;why="";
   if(!open_port(base,p,(cap>>31)&1,s))continue;
   bool keep=false;
   if(identify(s,info)){
    parts::Table t;bool has_mbr=false;
    if(load_table(s,info,t,has_mbr)&&t.gpt&&!t.gpt_entries_bad){
     for(unsigned k=0;k<t.count;++k){
      const parts::Entry& e=t.e[k];
      if(!e.gpt||!name_is_moki64(e.name))continue;
      if(e.last<e.first||e.last>=info.sectors||(e.last-e.first+1)*info.sector_bytes<jfs_bytes){log("AHCI: partition MOKI64 is missing or too small (needs 128 MiB)\n");continue;}
      const unsigned per=4096/info.sector_bytes;
      {uint64_t usable=(e.last-e.first+1)*info.sector_bytes/4096;if(usable>jfs::max_blocks)usable=jfs::max_blocks;A.blocks=usable;}   // 0.63.0: the whole partition (up to 20 GiB) may be written; JoeFS only uses what its superblock says
      s.can_write=true;s.w_first=e.first;s.w_last=e.first+A.blocks*(4096/info.sector_bytes)-1;
      for(unsigned i=0;i<bulk_pages;++i){A.bulk[i]=zeroed_page();if(!A.bulk[i]||(!((cap>>31)&1)&&(A.bulk[i]>>32))){A.bulk[0]=0;break;}}   // (no pages: one block at a time)
      A.on=true;A.s=s;A.base=base;A.port=p;A.per=per;A.first=e.first;A.sectors=e.last-e.first+1;
      for(unsigned c=0;c<41;++c)A.model[c]=info.model[c];
      keep=true;break;
     }
    }
   }
   if(keep){log("AHCI: drive C is the MOKI64 partition\n");return true;}
   close_port(s);
  }
 }
 return false;
}
bool ahci_active(){return ahcix::A.on;}
const char* ahci_why(){return ahcix::why;}
uint64_t ahci_blocks(){return ahcix::A.on?ahcix::A.blocks:0;}   // blocks of the MOKI64 partition JoeFS may use (at most 20 GiB)
bool ahci_disk_read(void*,uint64_t block,void* out){
 using namespace ahcix;
 if(!A.on||block>=A.blocks)return false;
 if(!run(A.s,0x25,A.first+block*A.per,A.per,4096))return false;
 const uint8_t* src=vptr(A.s.buf);uint8_t* d=static_cast<uint8_t*>(out);
 for(unsigned i=0;i<4096;++i)d[i]=src[i];
 return true;
}
bool ahci_disk_write(void*,uint64_t block,const void* in){
 using namespace ahcix;
 if(!A.on||block>=A.blocks)return false;
 uint8_t* dst=vptr(A.s.buf);const uint8_t* s=static_cast<const uint8_t*>(in);
 for(unsigned i=0;i<4096;++i)dst[i]=s[i];
 return run(A.s,0x35,A.first+block*A.per,A.per,4096);
}
bool ahci_disk_read_n(void*,uint64_t block,unsigned n,void* out){
 using namespace ahcix;
 if(!A.on||!A.bulk[0]||!n||n>bulk_pages||block+n>A.blocks)return false;
 if(!run_bulk(A.s,A.bulk,false,A.first+block*A.per,n,A.per))return false;
 uint8_t* d=static_cast<uint8_t*>(out);
 for(unsigned p=0;p<n;++p){const uint8_t* src=vptr(A.bulk[p]);for(unsigned i=0;i<4096;++i)d[p*4096+i]=src[i];}
 return true;
}
bool ahci_disk_write_n(void*,uint64_t block,unsigned n,const void* in){
 using namespace ahcix;
 if(!A.on||!A.bulk[0]||!n||n>bulk_pages||block+n>A.blocks)return false;
 const uint8_t* s=static_cast<const uint8_t*>(in);
 for(unsigned p=0;p<n;++p){uint8_t* dst=vptr(A.bulk[p]);for(unsigned i=0;i<4096;++i)dst[i]=s[p*4096+i];}
 return run_bulk(A.s,A.bulk,true,A.first+block*A.per,n,A.per);
}
bool ahci_disk_flush(void*){using namespace ahcix;return A.on&&run(A.s,0xEA,0,0,0);}
jfs::Device ahci_device(){return {nullptr,ahci_disk_read,ahci_disk_write,ahci_disk_flush,ahci_disk_read_n,ahci_disk_write_n};}
const char* ahci_model(){return ahcix::A.model;}

// ---- the boot (EFI) partition, for UPDATE KERNEL (0.66.90) ------------------------------------------------
// Finds the EFI System partition on the same drive as drive C and gives a raw-sector FAT32 device over it.
// The write window is moved to that partition ONLY while espu::install runs, then always put back to MOKI64.
struct EspDisk{uint64_t first=0,sectors=0;};
EspDisk esp_disk;
bool esp_read(void*,uint64_t n,void* out){
 using namespace ahcix;
 if(!A.on||n>=esp_disk.sectors||A.s.sb!=512)return false;
 if(!run(A.s,0x25,esp_disk.first+n,1,512))return false;
 const uint8_t* s=vptr(A.s.buf);uint8_t* d=static_cast<uint8_t*>(out);for(unsigned i=0;i<512;++i)d[i]=s[i];return true;
}
bool esp_write(void*,uint64_t n,const void* in){
 using namespace ahcix;
 if(!A.on||n>=esp_disk.sectors||A.s.sb!=512)return false;
 uint8_t* d=vptr(A.s.buf);const uint8_t* s=static_cast<const uint8_t*>(in);for(unsigned i=0;i<512;++i)d[i]=s[i];
 return run(A.s,0x35,esp_disk.first+n,1,512);
}
bool esp_read_run(void*,uint64_t n,unsigned k,void* out){
 using namespace ahcix;
 uint8_t* d=static_cast<uint8_t*>(out);
 while(k){const unsigned c=k>8?8:k;
  if(!A.on||n+c>esp_disk.sectors||A.s.sb!=512||!run(A.s,0x25,esp_disk.first+n,c,c*512))return false;
  const uint8_t* s=vptr(A.s.buf);for(unsigned i=0;i<c*512;++i)d[i]=s[i];
  d+=c*512;n+=c;k-=c;}
 return true;
}
bool esp_write_run(void*,uint64_t n,unsigned k,const void* in){
 using namespace ahcix;
 const uint8_t* s=static_cast<const uint8_t*>(in);
 while(k){const unsigned c=k>8?8:k;
  if(!A.on||n+c>esp_disk.sectors||A.s.sb!=512)return false;
  uint8_t* d=vptr(A.s.buf);for(unsigned i=0;i<c*512;++i)d[i]=s[i];
  if(!run(A.s,0x35,esp_disk.first+n,c,c*512))return false;
  s+=c*512;n+=c;k-=c;}
 return true;
}
bool esp_flush(void*){using namespace ahcix;return A.on&&run(A.s,0xEA,0,0,0);}
// Opens the boot partition. Returns false (with `why` set) if there is not exactly one EFI System partition.
bool ahci_esp_find(){
 using namespace ahcix;
 why="";
 if(!A.on){why="DRIVE C IS NOT ON A SATA DRIVE.";return false;}
 Info info;if(!identify(A.s,info)){return false;}
 if(info.sector_bytes!=512){why="ONLY 512-BYTE SECTORS ARE SUPPORTED FOR THE KERNEL UPDATE.";return false;}
 parts::Table t;bool has_mbr=false;
 if(!load_table(A.s,info,t,has_mbr)||!t.gpt||t.gpt_entries_bad){if(!why[0])why="COULD NOT READ THE PARTITION LIST.";return false;}
 A.s.sb=512;
 unsigned found=0;uint64_t f=0,l=0;
 for(unsigned k=0;k<t.count;++k){const parts::Entry& e=t.e[k];
  if(!e.gpt)continue;
  const char* n=parts::gpt_type_name(e.guid);
  const char* w="EFI SYSTEM PARTITION";unsigned i=0;while(w[i]&&n[i]==w[i])++i;
  if(w[i])continue;
  ++found;f=e.first;l=e.last;}
 if(found!=1){why=found?"MORE THAN ONE EFI PARTITION. NOT GUESSING.":"NO EFI SYSTEM PARTITION FOUND.";return false;}
 if(l<f||l>=info.sectors){why="THE EFI PARTITION LOOKS WRONG.";return false;}
 esp_disk.first=f;esp_disk.sectors=l-f+1;return true;
}
fat32::Device esp_device(){return {nullptr,esp_disk.sectors,esp_read,esp_write,esp_flush,esp_read_run,esp_write_run};}
// Moves the write window to the boot partition (on=true) or back to MOKI64 (on=false). UPDATE KERNEL always puts it back.
uint64_t esp_saved_first=0,esp_saved_last=0;
void ahci_esp_window(bool on){
 using namespace ahcix;
 if(on){esp_saved_first=A.s.w_first;esp_saved_last=A.s.w_last;A.s.w_first=esp_disk.first;A.s.w_last=esp_disk.first+esp_disk.sectors-1;}
 else{A.s.w_first=esp_saved_first;A.s.w_last=esp_saved_last;}
}
