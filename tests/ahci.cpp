// Host test of DISKINFO (kernel/ahci.inc) against a simulated AHCI controller with one SATA port.
// The model checks that the driver follows the AHCI rules (stop the port, set the command list and FIS
// areas, start, build a command, issue it, wait) and sends exactly one command: IDENTIFY DEVICE.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include <memory>
#include "../include/partitions.hpp"
#include "../include/perf.hpp"
#define USB_HOST_TEST 1
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
struct Hhdm{uint64_t offset;};struct HhdmReq{Hhdm* response;};Hhdm hhdm{0};HhdmReq hd_req{&hhdm};
uint64_t tsc_per_ms=100000;
struct Fb{unsigned width,height;};Fb fbs{1366,768};Fb* fb=&fbs;
int pointer_x=100,pointer_y=100,pointer_speed_halves=2;unsigned pointer_buttons=0,pointer_generation=0;int pointer_wheel=0;bool pointer_reverse_wheel=false;
std::string output;
char key(){return 0;}
void say(const char* s){output+=s;}
void log(const char*){}
void number(uint64_t n){output+=std::to_string(n);}
void hex_text(uint32_t v,unsigned digits,char* out){for(unsigned i=0;i<digits;++i)out[i]="0123456789ABCDEF"[(v>>(4*(digits-1-i)))&15];out[digits]=0;}
struct PciDevice{uint8_t bus,dev,fn,cls,sub,progif;uint16_t vendor,device;};
PciDevice pci_devices[64];unsigned pci_count=0;
void pci_scan(){}
static unsigned pci_cmd_writes=0;static uint32_t pci_cmd=0;
uint32_t pci_read(uint8_t,uint8_t,uint8_t,uint8_t off){return off==0x24?0xfe000000u:off==4?pci_cmd:0u;}
void pci_write(uint8_t,uint8_t,uint8_t,uint8_t off,uint32_t v){if(off==4){pci_cmd=v;++pci_cmd_writes;}}
uint64_t zeroed_page(){void* p=aligned_alloc(4096,4096);memset(p,0,4096);return uint64_t(p);}
alignas(4096) static uint8_t mmio[0x2000];
uint64_t map_mmio(uint64_t,uint64_t){return uint64_t(mmio);}
#include "../include/joefs64.hpp"
#include "../kernel/usb.inc"
#include "../kernel/disks.inc"
#include "../include/fat32.hpp"
#include "../include/diskimg.hpp"
#include "../kernel/ahci.inc"

// ---- the simulated controller port ------------------------------------------------------------------
namespace sim{
uint32_t* reg(uint32_t off){return reinterpret_cast<uint32_t*>(mmio+off);}
unsigned commands=0,identify_cmds=0,other_cmds=0,write_flag=0,ci_writes=0,read_cmds=0,bad_dev=0,write_cmds=0,flush_cmds=0,bad_write_hdr=0;uint64_t wr_min=~0ull,wr_max=0;std::vector<uint8_t> image;
bool answer=true,error=false,busy=false,no_stop=false;
bool st_before_fre=false,st_without_clb=false;
uint16_t id[256];
void put_text(unsigned first,unsigned words,const char* s){size_t n=strlen(s);for(unsigned i=0;i<words;++i){char a=2*i<n?s[2*i]:' ',b=2*i+1<n?s[2*i+1]:' ';id[first+i]=uint16_t((uint8_t(a)<<8)|uint8_t(b));}}
void make_identify(){memset(id,0,sizeof id);put_text(27,20,"MOKI TEST SSD 500GB");put_text(23,4,"FW12");id[83]=1u<<10;
 uint64_t sectors=976773168ull;id[100]=sectors&0xffff;id[101]=(sectors>>16)&0xffff;id[102]=(sectors>>32)&0xffff;id[103]=(sectors>>48)&0xffff;id[217]=1;}
void init(){
 memset(mmio,0,sizeof mmio);
 *reg(0)=0x40141f01u|(1u<<31);*reg(4)=0x80000000u;*reg(0x0c)=1;*reg(0x10)=0x00010301;
 *reg(0x100+0x28)=3;*reg(0x100+0x24)=0x101;*reg(0x100+0x20)=0x50;
 *reg(0x100+0x18)=(1u<<14)|(1u<<15)|1u|(1u<<4);       // firmware left the port running
 commands=identify_cmds=other_cmds=write_flag=ci_writes=read_cmds=bad_dev=write_cmds=flush_cmds=bad_write_hdr=0;wr_min=~0ull;wr_max=0;image.clear();answer=true;error=false;busy=false;no_stop=false;st_before_fre=st_without_clb=false;make_identify();
 if(busy)*reg(0x100+0x20)=0x80;
}
void wrote(uint64_t,uint32_t off,uint32_t v){
 if(off<0x100||off>=0x180)return;
 const uint32_t r=off-0x100;
 if(r==0x10||r==0x30){*reg(off)=0;return;}                                      // write-1-to-clear registers
 if(r==0x18){
  uint32_t c=v;
  c=(c&~((1u<<14)|(1u<<15)));
  if(v&1){ if(!(v&(1u<<4)))st_before_fre=true; if(!*reg(0x100+0x00)||!*reg(0x100+0x08))st_without_clb=true; c|=(1u<<15);}
  if(v&(1u<<4))c|=(1u<<14);
  if(no_stop){c=*reg(off)|(v&0x11);}
  *reg(off)=c;                                                                 // the controller follows ST and FRE
  return;
 }
 if(r==0x38&&v){
  ++ci_writes;++commands;
  uint32_t clb=*reg(0x100+0x00);uint32_t clbu=*reg(0x100+0x04);
  uint64_t cl=(uint64_t(clbu)<<32)|clb;
  uint32_t* hdr=reinterpret_cast<uint32_t*>(cl);
  uint64_t ctba=(uint64_t(hdr[3])<<32)|hdr[2];
  uint8_t* t=reinterpret_cast<uint8_t*>(ctba);
  if((hdr[0]&(1u<<6))&&t[2]!=0x35)++write_flag;
  uint32_t* prd=reinterpret_cast<uint32_t*>(t+0x80);
  uint64_t dba=(uint64_t(prd[1])<<32)|prd[0];
  const bool fis=t[0]==0x27&&t[1]==0x80&&(hdr[0]&31)==5;const unsigned prdtl=hdr[0]>>16;const bool shape=fis&&prdtl>=1&&prdtl<=16;
  unsigned all=0;for(unsigned i=0;shape&&i<prdtl;++i)all+=(prd[i*4+3]&0x3fffff)+1;       // several pages in one command since the drive moves 64 KB at a time
  if(shape&&t[2]==0xEC)++identify_cmds;
  else if(shape&&t[2]==0x25){
   ++read_cmds;if(t[7]!=0x40)++bad_dev;
   const uint64_t lba=uint64_t(t[4])|(uint64_t(t[5])<<8)|(uint64_t(t[6])<<16)|(uint64_t(t[8])<<24)|(uint64_t(t[9])<<32)|(uint64_t(t[10])<<40);
   uint64_t off=lba*512;if(all!=unsigned(t[12]|(t[13]<<8))*512)++bad_write_hdr;
   for(unsigned k=0;k<prdtl;++k){const unsigned bytes=(prd[k*4+3]&0x3fffff)+1;uint8_t* out=reinterpret_cast<uint8_t*>((uint64_t(prd[k*4+1])<<32)|prd[k*4]);memset(out,0,bytes);
    for(unsigned i=0;i<bytes;++i)if(off+i<image.size())out[i]=image[off+i];off+=bytes;}
  }else if(shape&&t[2]==0x35){
   ++write_cmds;if(!(hdr[0]&(1u<<6)))++bad_write_hdr;if(t[7]!=0x40)++bad_dev;
   const uint64_t lba=uint64_t(t[4])|(uint64_t(t[5])<<8)|(uint64_t(t[6])<<16)|(uint64_t(t[8])<<24)|(uint64_t(t[9])<<32)|(uint64_t(t[10])<<40);
   const unsigned sectors=t[12]|(t[13]<<8),bytes=all;
   if(bytes!=sectors*512)++bad_write_hdr;
   if(lba<wr_min)wr_min=lba;if(lba+sectors-1>wr_max)wr_max=lba+sectors-1;
   const uint64_t off=lba*512;if(image.size()<off+bytes)image.resize(off+bytes);
   uint64_t to=off;for(unsigned k=0;k<prdtl;++k){const unsigned b=(prd[k*4+3]&0x3fffff)+1;memcpy(&image[to],reinterpret_cast<void*>((uint64_t(prd[k*4+1])<<32)|prd[k*4]),b);to+=b;}
  }else if(fis&&t[2]==0xEA&&prdtl==0)++flush_cmds;
  else ++other_cmds;
  if(answer){
   if(error){*reg(0x100+0x10)|=(1u<<30);*reg(0x100+0x20)|=1;}
   else if(t[2]==0xEC)memcpy(reinterpret_cast<void*>(dba),id,512);
   *reg(0x100+0x38)=0;                                                         // command finished
  }else *reg(0x100+0x38)=1;                                                    // never finishes
 }
}
}
void usbx::sim_wrote(uint64_t b,uint32_t o,uint32_t v){sim::wrote(b,o,v);}

int main(){
 pci_devices[0]={4,0,0,0x01,0x06,0x01,0x1022,0x7901};pci_count=1;
 // a healthy SSD
 sim::init();cmd_diskinfo();
 CHECK(output.find("MODEL    MOKI TEST SSD 500GB")!=std::string::npos);
 CHECK(output.find("FIRMWARE FW12")!=std::string::npos);
 CHECK(output.find("976773168 SECTORS OF 512 BYTES = 500.1 GB (48-BIT ADDRESSING)")!=std::string::npos);
 CHECK(output.find("SOLID STATE (SSD)")!=std::string::npos);
 CHECK(output.find("NOTHING STORED ON IT WAS READ")!=std::string::npos);
 CHECK(sim::commands==1&&sim::identify_cmds==1&&sim::other_cmds==0&&sim::write_flag==0);
 CHECK(!sim::st_before_fre&&!sim::st_without_clb);
 CHECK((*sim::reg(0x100+0x18)&((1u<<15)|1u))==0);                                // port left stopped
 CHECK((pci_cmd&6)==6);
 // a spinning disk with 4K sectors and 28-bit addressing
 sim::init();sim::id[83]=0;sim::id[60]=0x1234;sim::id[61]=0x0010;sim::id[217]=7200;sim::id[106]=0x4000|(1u<<12);sim::id[117]=2048;sim::id[118]=0;
 output.clear();cmd_diskinfo();
 CHECK(output.find("1053236 SECTORS OF 4096 BYTES = 4.3 GB")!=std::string::npos);
 CHECK(output.find("SPINNING DISK, 7200 RPM")!=std::string::npos);
 // a drive that is busy: nothing is sent
 sim::init();*sim::reg(0x100+0x20)=0x80;output.clear();cmd_diskinfo();
 CHECK(output.find("THE DRIVE IS BUSY")!=std::string::npos&&sim::commands==0);
 // a drive that never answers
 sim::init();sim::answer=false;output.clear();cmd_diskinfo();
 CHECK(output.find("THE DRIVE DID NOT ANSWER")!=std::string::npos&&sim::commands==1);
 // a drive that reports an error
 sim::init();sim::error=true;output.clear();cmd_diskinfo();
 CHECK(output.find("THE DRIVE REPORTED AN ERROR")!=std::string::npos);
 // a port that will not stop: nothing is sent
 sim::init();sim::no_stop=true;output.clear();cmd_diskinfo();
 CHECK(output.find("THE PORT WOULD NOT STOP")!=std::string::npos&&sim::commands==0);
 // not a SATA drive on the port (optical): not touched at all
 sim::init();*sim::reg(0x100+0x24)=0xEB140101u;output.clear();cmd_diskinfo();
 CHECK(sim::commands==0&&output.find("NO SATA DRIVE ANSWERED")!=std::string::npos);
 // AHCI mode off: stop
 sim::init();*sim::reg(4)=0;output.clear();cmd_diskinfo();
 CHECK(output.find("NOT IN AHCI MODE")!=std::string::npos&&sim::commands==0);

 // ---- PARTITIONS: a GPT disk, read-only ----
 {
  auto p32=[](uint8_t* p,uint32_t v){for(int i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));};
  auto p64=[](uint8_t* p,uint64_t v){for(int i=0;i<8;++i)p[i]=uint8_t(v>>(8*i));};
  const uint64_t total=976773168;
  auto build=[&](std::vector<uint8_t>& img){
   img.assign(34*512,0);
   uint8_t* ents=&img[2*512];
   // entry 0: EFI system, entry 1: Windows data
   const uint8_t esp[16]={0x28,0x73,0x2A,0xC1,0x1F,0xF8,0xD2,0x11,0xBA,0x4B,0x00,0xA0,0xC9,0x3E,0xC9,0x3B};
   const uint8_t msd[16]={0xA2,0xA0,0xD0,0xEB,0xE5,0xB9,0x33,0x44,0x87,0xC0,0x68,0xB6,0xB7,0x26,0x99,0xC7};
   memcpy(ents,esp,16);memcpy(ents+16,"0123456789ABCDEF",16);p64(ents+32,2048);p64(ents+40,534527);
   const char* n0="EFI";for(int k=0;n0[k];++k)ents[56+2*k]=uint8_t(n0[k]);
   memcpy(ents+128,msd,16);memcpy(ents+128+16,"FEDCBA9876543210",16);p64(ents+128+32,534528);p64(ents+128+40,976000000);
   const char* n1="Windows";for(int k=0;n1[k];++k)ents[128+56+2*k]=uint8_t(n1[k]);
   uint8_t* h=&img[512];
   memcpy(h,"EFI PART",8);p32(h+8,0x00010000);p32(h+12,92);p64(h+24,1);p64(h+32,total-1);p64(h+72,2);p32(h+80,128);p32(h+84,128);
   p32(h+88,parts::crc32(ents,128*128));p32(h+16,parts::crc32(h,92));
   uint8_t* m=&img[0];m[446+4]=0xEE;p32(m+446+8,1);p32(m+446+12,uint32_t(total-1));m[510]=0x55;m[511]=0xAA;
  };
  sim::init();build(sim::image);output.clear();cmd_partitions();
  CHECK(output.find("MOKI TEST SSD 500GB")!=std::string::npos);
  CHECK(output.find("PARTITION TABLE: GPT (CHECKSUMS OK)")!=std::string::npos);
  CHECK(output.find("1  EFI SYSTEM PARTITION   START 2048   SIZE 272 MB   \"EFI\"")!=std::string::npos);
  CHECK(output.find("2  WINDOWS DATA (NTFS OR FAT)   START 534528   SIZE 499.4 GB   \"Windows\"")!=std::string::npos);
  CHECK(output.find("NOTHING WAS WRITTEN")!=std::string::npos);
  CHECK(sim::identify_cmds==1&&sim::read_cmds==2+4&&sim::other_cmds==0&&sim::write_flag==0&&sim::bad_dev==0);   // sector 0, sector 1, 4 pages of entries
  CHECK((*sim::reg(0x100+0x18)&((1u<<15)|1u))==0);
  // a damaged entry list: flagged
  sim::init();build(sim::image);sim::image[2*512+40]^=1;output.clear();cmd_partitions();
  CHECK(output.find("CHECKSUM DOES NOT MATCH")!=std::string::npos);
  // a blank drive
  sim::init();sim::image.assign(34*512,0);output.clear();cmd_partitions();
  CHECK(output.find("NO PARTITION TABLE FOUND")!=std::string::npos&&sim::write_flag==0&&sim::other_cmds==0);
  // an old MBR
  sim::init();sim::image.assign(34*512,0);{uint8_t* m=&sim::image[0];m[510]=0x55;m[511]=0xAA;uint8_t* a=m+446;a[0]=0x80;a[4]=0x07;p32(a+8,2048);p32(a+12,1000000);}
  output.clear();cmd_partitions();
  CHECK(output.find("MBR (OLD STYLE)")!=std::string::npos&&output.find("NTFS OR EXFAT (BOOT FLAG)   START 2048")!=std::string::npos);
  // the drive fails to read: reported, not guessed
  sim::init();build(sim::image);sim::error=true;output.clear();cmd_partitions();
  CHECK(output.find("THE DRIVE REPORTED AN ERROR")!=std::string::npos);
 }

 // ---- 0.31.0: drive C on a real drive: claim the "MOKI64" partition, guard every write ----
 {
  auto p32=[](uint8_t* p,uint32_t v){for(int i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));};
  auto p64=[](uint8_t* p,uint64_t v){for(int i=0;i<8;++i)p[i]=uint8_t(v>>(8*i));};
  const uint64_t total=976773168,moki_first=40000,moki_sectors=262144+1000;
  const uint64_t win=moki_sectors/8*8,last=win/8-1;                          // since 0.63.0 the window is the whole partition
  const uint8_t esp[16]={0x28,0x73,0x2A,0xC1,0x1F,0xF8,0xD2,0x11,0xBA,0x4B,0x00,0xA0,0xC9,0x3E,0xC9,0x3B};
  const uint8_t lin[16]={0xAF,0x3D,0xC6,0x0F,0x83,0x84,0x72,0x47,0x8E,0x79,0x3D,0x69,0xD8,0x47,0x7D,0xE4};
  auto build=[&](std::vector<uint8_t>& img,const char* name,uint64_t size_sectors){
   img.assign((moki_first+moki_sectors+8)*512,0);
   uint8_t* ents=&img[2*512];
   memcpy(ents,esp,16);memcpy(ents+16,"0123456789ABCDEF",16);p64(ents+32,2048);p64(ents+40,39999);
   const char* n0="EFI";for(int k=0;n0[k];++k)ents[56+2*k]=uint8_t(n0[k]);
   memcpy(ents+128,lin,16);memcpy(ents+128+16,"FEDCBA9876543210",16);p64(ents+128+32,moki_first+moki_sectors+8);p64(ents+128+40,976000000);
   const char* n1="root";for(int k=0;n1[k];++k)ents[128+56+2*k]=uint8_t(n1[k]);
   memcpy(ents+256,lin,16);memcpy(ents+256+16,"1111222233334444",16);p64(ents+256+32,moki_first);p64(ents+256+40,moki_first+size_sectors-1);
   for(int k=0;name[k];++k)ents[256+56+2*k]=uint8_t(name[k]);
   uint8_t* h=&img[512];
   memcpy(h,"EFI PART",8);p32(h+8,0x00010000);p32(h+12,92);p64(h+24,1);p64(h+32,total-1);p64(h+72,2);p32(h+80,128);p32(h+84,128);
   p32(h+88,parts::crc32(ents,128*128));p32(h+16,parts::crc32(h,92));
   uint8_t* m=&img[0];m[446+4]=0xEE;p32(m+446+8,1);p32(m+446+12,uint32_t(total-1));m[510]=0x55;m[511]=0xAA;
  };
  auto reset_active=[&](){ahcix::A=ahcix::Active();};
  // a drive with no MOKI64 partition: nothing is claimed and nothing is ever written
  sim::init();build(sim::image,"data",moki_sectors);reset_active();
  CHECK(!ahci_storage_init()&&!ahci_active()&&sim::write_cmds==0&&sim::flush_cmds==0);
  CHECK((*sim::reg(0x100+0x18)&((1u<<15)|1u))==0);                                  // port left stopped
  // too small (64 MiB): refused
  sim::init();build(sim::image,"MOKI64",131072);reset_active();
  CHECK(!ahci_storage_init()&&sim::write_cmds==0);
  // a damaged partition list: refused
  sim::init();build(sim::image,"MOKI64",moki_sectors);sim::image[2*512+256+40]^=1;reset_active();
  CHECK(!ahci_storage_init()&&sim::write_cmds==0);
  // lower-case name is fine; the real thing
  sim::init();build(sim::image,"moki64",moki_sectors);reset_active();
  CHECK(ahci_storage_init()&&ahci_active());
  CHECK(ahcix::A.first==moki_first&&ahcix::A.s.can_write&&ahcix::A.s.w_first==moki_first&&ahcix::A.s.w_last==moki_first+win-1);
  CHECK(!strcmp(ahci_model(),"MOKI TEST SSD 500GB"));
  // the guard: writes outside the window never reach the drive
  const unsigned w0=sim::write_cmds;
  CHECK(!ahcix::run(ahcix::A.s,0x35,0,8,4096));                                      // the start of the drive (the partition table)
  CHECK(!ahcix::run(ahcix::A.s,0x35,2048,8,4096));                                   // the EFI partition
  CHECK(!ahcix::run(ahcix::A.s,0x35,moki_first-1,8,4096));                           // one sector before
  CHECK(!ahcix::run(ahcix::A.s,0x35,moki_first+win-4,8,4096));                    // straddles the end of the window
  CHECK(!ahcix::run(ahcix::A.s,0x35,moki_first+win,8,4096));                      // just after the window
  CHECK(!ahcix::run(ahcix::A.s,0x35,~0ull-3,8,4096));                                // wrap-around
  CHECK(!ahcix::run(ahcix::A.s,0x35,moki_first,0,0));                                // nothing to write
  CHECK(sim::write_cmds==w0);
  CHECK(!ahci_disk_write(nullptr,last+1,sim::image.data())&&!ahci_disk_read(nullptr,last+1,sim::image.data()));   // JoeFS never goes past the last block
  // a normal session (as DISKINFO and PARTITIONS open) can never write
  { ahcix::Session plain=ahcix::A.s;plain.can_write=false;CHECK(!ahcix::run(plain,0x35,moki_first,8,4096)); }
  // inside the window it works, and the first/last blocks are allowed
  { std::vector<uint8_t> blk(4096,0x5A);CHECK(ahci_disk_write(nullptr,0,blk.data())&&ahci_disk_write(nullptr,last,blk.data()));
    std::vector<uint8_t> back(4096,0);CHECK(ahci_disk_read(nullptr,0,back.data())&&back==blk);
    CHECK(sim::wr_min==moki_first&&sim::wr_max==moki_first+win-1);
    // put it back to blank for the file system test
    std::vector<uint8_t> zero(4096,0);CHECK(ahci_disk_write(nullptr,0,zero.data())&&ahci_disk_write(nullptr,last,zero.data())); }
  // a real file system on top: format, write a file, flush, and read it back through a fresh mount
  {
   auto fs=std::make_unique<jfs::Fs>();
   CHECK(fs->format_blank(ahci_device()));
   CHECK(fs->create("C:\\HELLO.TXT"));int id=fs->resolve("C:\\HELLO.TXT");CHECK(id>0);
   const char text[]="drive C on a real drive";CHECK(fs->rewrite(unsigned(id),sizeof text,0,text,sizeof text));
   CHECK(ahci_device().flush(nullptr));
   auto again=std::make_unique<jfs::Fs>();CHECK(again->mount(ahci_device()));
   int id2=again->resolve("C:\\HELLO.TXT");CHECK(id2>0);char buf[64]={};CHECK(again->read_at(unsigned(id2),0,buf,sizeof text)&&!strcmp(buf,text));
  }
  // 0.110.0: what putting an image back does to a real drive: pieces of 1 to 16 blocks, up to the very last one, each written, read back and compared
  {
   static di::Restorer rs;static uint8_t back[65536],data[65536];rs.dev=ahci_device();rs.back=back;const uint64_t n=ahci_blocks();std::vector<uint8_t> before=sim::image;before.resize((moki_first+n*8+64)*512);
   srand(7);for(int k=0;k<400;++k){const unsigned c=1+unsigned(rand())%16;const uint64_t at=k==0?0:k==1?n-c:uint64_t(rand())%(n-c+1);for(auto& b:data)b=uint8_t(rand());
    CHECK(rs.sure(at,c,data));memcpy(&before[(moki_first+at*8)*512],data,c*4096);}
   sim::image.resize(before.size());CHECK(sim::image==before);                    // exactly there, and nowhere else
   const unsigned w=sim::write_cmds;CHECK(!rs.sure(n,1,data)&&!rs.sure(n+5,16,data));CHECK(sim::write_cmds==w);
   CHECK(!rs.sure(n-8,16,data)&&sim::wr_max<=moki_first+n*8-1);                   // over the end: refused there
  }
  CHECK(sim::write_cmds>0&&sim::flush_cmds>=1);
  CHECK(sim::wr_min>=moki_first&&sim::wr_max<=moki_first+win-1);                  // every write landed inside the partition
  CHECK(sim::other_cmds==0&&sim::write_flag==0&&sim::bad_write_hdr==0&&sim::bad_dev==0);
  // the partition list and the rest of the drive are byte-for-byte what they were
  { std::vector<uint8_t> ref;build(ref,"moki64",moki_sectors);
    CHECK(memcmp(ref.data(),sim::image.data(),moki_first*512)==0); }
  // DISKINFO and PARTITIONS now share the open port and do not stop it
  output.clear();cmd_diskinfo();CHECK(output.find("MOKI TEST SSD 500GB")!=std::string::npos);
  output.clear();cmd_partitions();CHECK(output.find("MOKI 64'S DRIVE C")!=std::string::npos&&output.find("\"moki64\"")!=std::string::npos);
  CHECK((*sim::reg(0x100+0x18)&((1u<<15)|1u))==(1u<<15|1u));                         // still running
  reset_active();
 }
 // no controller
 pci_count=0;output.clear();cmd_diskinfo();CHECK(output.find("NO SATA (AHCI) CONTROLLER FOUND")!=std::string::npos);
 printf("DISKINFO tests passed: %d checks\n",checks);return 0;
}
