// Host test of the SATA side of the disc drive (0.84.2, kernel/optical.inc): a pretend AHCI controller with drive C on port 0 and a disc drive on port 1.
// It is strict: the port must be stopped and started by the rules, memory must be described right, port 0 and the controller itself must not be touched,
// and after an error nothing works until the port was stopped and started again.
#include "../include/fat32.hpp"
#include "pretend_disc.hpp"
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
#include "../kernel/ahci.inc"
void net_delay_us(unsigned){}
#include "../build/optical_part.inc"
static Pretend disc_in;
namespace sim{
uint32_t* reg(uint32_t off){return reinterpret_cast<uint32_t*>(mmio+off);}
unsigned commands=0,foreign=0,rule=0,dma=0,pio=0;bool halted=false,hang=false,line=false;disc::Sense last;bool dmadir=false;unsigned dirbad=0,resets=0;
uint16_t id[256];
void init(){memset(mmio,0,sizeof mmio);*reg(0)=0xc0141f01u;*reg(4)=0x80000000u;*reg(0x0c)=3;
 *reg(0x128)=3;*reg(0x124)=0x101;*reg(0x120)=0x50;*reg(0x118)=0xc011;*reg(0x1a8)=3;*reg(0x1a4)=0xEB140101u;*reg(0x1a0)=0x50;*reg(0x198)=0xc011;
 halted=hang=line=false;memset(id,0,sizeof id);const char* m="PLDS DVD-RW DU8A5SH";for(unsigned i=0;i<20;++i){const char a=2*i<strlen(m)?m[2*i]:' ',b=2*i+1<strlen(m)?m[2*i+1]:' ';id[27+i]=uint16_t((uint8_t(a)<<8)|uint8_t(b));}if(dmadir)id[62]=0x8000;}
void wrote(uint64_t,uint32_t off,uint32_t v){
 if(off<0x180||off>=0x200){++foreign;return;}
 const uint32_t r=off-0x180;
 if(r==0x10||r==0x30){*reg(off)=0;return;}
 if(r==0x2c){if((v&15)==1){++resets;*reg(0x1a0)=0x50;*reg(0x1b8)=0;}return;}
 if(r==0x18){uint32_t c=v&~0xc000u;if(v&1){if(!(v&16))++rule;if(*reg(0x1a0)&0x88)++rule;c|=0x8000;}else{halted=false;*reg(0x1b8)=0;}if(v&16)c|=0x4000;*reg(off)=c;return;}
 if(r==0x38&&v){
  ++commands;if(v!=1||!(*reg(0x198)&1)||halted)++rule;
  if(halted)return;
  const uint64_t cl=(uint64_t(*reg(0x184))<<32)|*reg(0x180);uint32_t* h=reinterpret_cast<uint32_t*>(cl);uint8_t* t=reinterpret_cast<uint8_t*>((uint64_t(h[3])<<32)|h[2]);
  const unsigned parts=h[0]>>16;if((h[0]&31)!=5||(h[0]&(1u<<6))||t[0]!=0x27||t[1]!=0x80||h[1])++rule;
  uint32_t* p=reinterpret_cast<uint32_t*>(t+0x80);unsigned room=0;for(unsigned i=0;i<parts;++i){if(!(p[i*4+3]&1)||(p[i*4+3]&0x3fffff)>=4096)++rule;room+=(p[i*4+3]&0x3fffff)+1;}
  if(hang){*reg(0x1a0)=0xd0;return;}
  if(line){line=false;halted=true;*reg(0x190)|=1u<<27;return;}
  static uint8_t b[32768];memset(b,0xee,sizeof b);bool ok=true;unsigned len=room;
  if(t[2]==0xa1){if(h[0]&32)++rule;memcpy(b,id,512);}
  else if(t[2]==0xa0){
   if(!(h[0]&32))++rule;const uint8_t* c=t+0x40;
   if(t[3]&1)++dma;else ++pio;if((t[3]&1)&&(room&15))++rule;if(!(t[3]&1)&&room&&unsigned(t[5]|t[6]<<8)!=room)++rule;if((t[3]&1)&&dmadir!=bool(t[3]&4))++dirbad;
   if(c[0]==3){b[0]=0x70;b[2]=last.key;b[12]=last.asc;last=disc::Sense{};}
   else{disc::Sense s;ok=Pretend::packet(&disc_in,c,b,room,0,s);if(!ok)last=s;}
  }else{++rule;ok=false;}
  if(!ok){halted=true;*reg(0x1a0)=(uint32_t(last.key)<<12)|0x51;*reg(0x190)|=1u<<30;*reg(0x1b8)=1;return;}
  *reg(0x1a0)=0x50;for(unsigned i=0,at=0;i<parts;++i){const unsigned n=(p[i*4+3]&0x3fffff)+1;memcpy(reinterpret_cast<void*>((uint64_t(p[i*4+1])<<32)|p[i*4]),b+at,n);at+=n;}
  (void)len;*reg(0x1b8)=0;
 }
}
}
void usbx::sim_wrote(uint64_t b,uint32_t o,uint32_t v){sim::wrote(b,o,v);}
int main(int,char**v){
 pci_devices[0]={0,17,0,0x01,0x06,0x01,0x1022,0x7801};pci_count=1;
 for(int dir=0;dir<2;++dir){
  sim::dmadir=dir;sim::init();optical::wire=optical::Nothing;ahcix::A.on=true;ahcix::A.base=uint64_t(mmio);ahcix::A.port=0;
  disc_in=Pretend{};disc_in.iso=load(v[1]);disc_in.end=uint32_t(disc_in.iso.size()/2048);disc_in.toc={{1,true,0,0}};
  sim::foreign=0;CHECK(optical::sata_find()&&optical::wire==optical::Sata&&!strcmp(optical::model,"PLDS DVD-RW DU8A5SH")&&optical::dmadir==bool(dir));
  auto& d=optical::drive;d=disc::Drive{};d.packet=&optical::packet;disc_in.change=1;
  CHECK(!d.ready()&&d.changed());CHECK(d.ready());CHECK(d.look()&&d.kind==disc::Kind::Files);
  disc::Entry e;CHECK(d.resolve("D:\\song.wav",e)&&e.size==150001);B x(150001);CHECK(d.read(e,0,x.data(),150001));CHECK(!memcmp(x.data(),&disc_in.iso[size_t(e.lba)*2048],150001));
  disc_in.fail=2;d.buf_n=0;CHECK(d.read(e,0,x.data(),5000));                               // two errors, then it reads
  sim::line=true;CHECK(!d.ready());CHECK(d.ready());                                       // an error on the line: works again afterwards
  disc_in.in=false;for(int i=0;i<5;++i)CHECK(!d.ready()&&d.no_disc());disc_in.in=true;CHECK(d.ready());
  sim::hang=true;CHECK(!d.ready()&&d.sense.key==0xff&&sim::resets>0);sim::hang=false;CHECK(d.ready());     // it did not answer at all: a fresh start, and it works
  disc_in.toc={{1,false,0,0},{2,false,9000,0}};disc_in.end=20000;disc_in.iso.clear();CHECK(d.look()&&d.kind==disc::Kind::Music);
  CHECK(d.resolve("D:\\Track 02.wav",e));B m(300000);CHECK(d.read(e,44,m.data(),300000));for(unsigned i=0;i<300000;i+=97)CHECK(m[i]==Pretend::music(9000+i/2352,i%2352));
  CHECK(!sim::rule&&!sim::foreign&&!sim::dirbad&&sim::dma&&sim::pio);
 }
 printf("PASS disc drive on SATA: %d checks, %u commands\n",checks,sim::commands);
}
