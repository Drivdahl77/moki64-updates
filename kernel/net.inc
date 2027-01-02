// Networking in the kernel (0.20.0): the PCI bus, the e1000 card, a millisecond clock for
// lwIP, and the console commands PCI, IPCONFIG, PING, NSLOOKUP and FETCH.
// Included in kernel/main.cpp (anonymous namespace), after storage_shell.inc. The commands
// themselves are in kernel/net_commands.inc.

// ---- port I/O and PCI configuration space ---------------------------------------------------
inline void out32(uint16_t p,uint32_t v){asm volatile("outl %0,%1"::"a"(v),"Nd"(p));}
inline uint32_t in32(uint16_t p){uint32_t v;asm volatile("inl %1,%0":"=a"(v):"Nd"(p));return v;}
uint32_t pci_read(uint8_t bus,uint8_t dev,uint8_t fn,uint8_t off){
 out32(0xcf8,0x80000000u|(uint32_t(bus)<<16)|(uint32_t(dev)<<11)|(uint32_t(fn)<<8)|(off&0xfcu));
 return in32(0xcfc);
}
void pci_write(uint8_t bus,uint8_t dev,uint8_t fn,uint8_t off,uint32_t v){
 out32(0xcf8,0x80000000u|(uint32_t(bus)<<16)|(uint32_t(dev)<<11)|(uint32_t(fn)<<8)|(off&0xfcu));
 out32(0xcfc,v);
}
#include "tls.inc"
namespace optical{bool command(int,char**);}
void cmd_format_b(const char*);void cmd_eject();                      // drives.inc
#include "net_commands.inc"
void pci_scan(){
 pci_count=0;
 for(unsigned bus=0;bus<256;++bus)for(unsigned dev=0;dev<32;++dev){
  const uint32_t id0=pci_read(uint8_t(bus),uint8_t(dev),0,0);
  if((id0&0xffff)==0xffff)continue;
  const bool multi=(pci_read(uint8_t(bus),uint8_t(dev),0,0x0c)>>16)&0x80;
  for(unsigned fn=0;fn<(multi?8u:1u);++fn){
   const uint32_t id=pci_read(uint8_t(bus),uint8_t(dev),uint8_t(fn),0);
   if((id&0xffff)==0xffff||pci_count>=64)continue;
   const uint32_t cl=pci_read(uint8_t(bus),uint8_t(dev),uint8_t(fn),8);
   pci_devices[pci_count++]={uint8_t(bus),uint8_t(dev),uint8_t(fn),uint8_t(cl>>24),uint8_t(cl>>16),uint8_t(cl>>8),uint16_t(id),uint16_t(id>>16)};
  }
 }
 log("PCI: devices=");hex(pci_count);log("\n");
}

// ---- mapping the card's registers ---------------------------------------------------------------
// The card's registers sit at a physical address that is not ordinary memory, so they get
// their own uncached mapping in a part of the address space nothing else uses.
constexpr uint64_t mmio_window=0xffffc00000000000ull;   // PML4 slot 384
uint64_t mmio_next=mmio_window;
extern "C" uint64_t kernel_root,user_root;                // arch/x86_64/user.S
uint64_t* table_at(uint64_t phys){return reinterpret_cast<uint64_t*>(phys+hd_req.response->offset);}
uint64_t zeroed_page(){
 const uint64_t p=pages.alloc();if(!p)return 0;
 uint64_t* t=table_at(p);for(int i=0;i<512;++i)t[i]=0;
 return p;
}
// Maps `size` bytes at physical address `phys`; returns the virtual address, or 0.
uint64_t map_mmio(uint64_t phys,uint64_t size){
 uint64_t cr4;asm volatile("mov %%cr4,%0":"=r"(cr4));
 if(cr4&(1ull<<12))return 0;                                   // 5-level paging is not handled
 uint64_t cr3;asm volatile("mov %%cr3,%0":"=r"(cr3));if(kernel_root)cr3=kernel_root;   // 0.115.0: always into MOKI's own map
 const uint64_t root=cr3&0x000ffffffffff000ull;
 const uint64_t base=phys&~0xfffull,end=(phys+size+0xfff)&~0xfffull;
 const uint64_t virt=mmio_next;
 constexpr uint64_t P=1,RW=2,PWT=8,PCD=16,PS=128,ADDR=0x000ffffffffff000ull;
 for(uint64_t a=base,v=virt;a<end;a+=4096,v+=4096){
  uint64_t* t=table_at(root);
  for(int level=3;level>=1;--level){
   const unsigned i=unsigned(v>>(12+9*level))&511;
   if(!(t[i]&P)){const uint64_t n=zeroed_page();if(!n)return 0;t[i]=n|P|RW;}
   else if(t[i]&PS)return 0;
   t=table_at(t[i]&ADDR);
  }
  t[unsigned(v>>12)&511]=a|P|RW|PWT|PCD;
  asm volatile("invlpg (%0)"::"r"(v):"memory");
 }
 mmio_next=virt+(end-base)+4096;                                // a gap page between mappings
 return virt+(phys-base);
}

// ---- time --------------------------------------------------------------------------------------
// lwIP counts milliseconds. The processor's cycle counter is timed against the PIT once.
uint64_t tsc_per_ms=0,tsc_start=0;
void net_clock_init(){
 uint8_t saved=in(0x61);out(0x61,uint8_t(saved&~3));
 out(0x43,0xb0);out(0x42,0x38);out(0x42,0x5d);                 // 23864 ticks of 1.193182 MHz = 20 ms
 const uint64_t start=perf::ticks();out(0x61,uint8_t((saved&~2)|1));
 unsigned n=0;for(;n<50000000&&!(in(0x61)&32);++n)asm volatile("pause");
 const uint64_t elapsed=perf::ticks()-start;out(0x61,saved);
 tsc_per_ms=n<50000000&&elapsed>=20000?elapsed/20:1000000;
 tsc_start=perf::ticks();
 log("NET: clock cycles/ms=");hex(tsc_per_ms);log("\n");
}
extern "C" uint32_t sys_now(void){return tsc_per_ms?uint32_t((perf::ticks()-tsc_start)/tsc_per_ms):0;}
extern "C" void moki_lwip_assert(const char* message,const char* file,int line){
 log("LWIP ASSERT ");log(message);log(" ");log(file);log(":");hex(uint64_t(line));log("\n");panic("E200_NETWORK_ASSERT");
}
void net_delay_us(uint32_t us){const uint64_t t=perf::ticks()+tsc_per_ms*us/1000+1;while(perf::ticks()<t)asm volatile("pause");}

// ---- QEMU's fw_cfg: the home network that run.sh passes in (0.22.0) ----------------------------------
// run.sh adds -fw_cfg name=opt/moki/lan,string=a.b.c.d/n (the computer's address on its home
// network). fw_cfg is read through I/O ports 0x510 (which item) and 0x511 (its bytes).
char fwcfg_lan[40];
uint16_t fwcfg_https=0;            // 0.25.0: the port of run.sh's secure-page helper on the computer
uint16_t fwcfg_ruth=0;             // 0.27.0: the port of Ruth's voice helper (scripts/ruth_helper.py)
inline void out16(uint16_t p,uint16_t v){asm volatile("outw %0,%1"::"a"(v),"Nd"(p));}
void fwcfg_read(uint16_t item,uint8_t* out,uint32_t n){out16(0x510,item);for(uint32_t i=0;i<n;++i)out[i]=in(0x511);}
void fwcfg_init(){
 fwcfg_lan[0]=0;fwcfg_https=0;fwcfg_ruth=0;
 uint8_t sig[4];fwcfg_read(0,sig,4);
 if(sig[0]!='Q'||sig[1]!='E'||sig[2]!='M'||sig[3]!='U')return;           // not QEMU
 uint8_t head[4];fwcfg_read(0x19,head,4);                                // the file directory
 const uint32_t files=uint32_t(head[0])<<24|uint32_t(head[1])<<16|uint32_t(head[2])<<8|head[3];
 uint16_t lan_item=0,https_item=0,ruth_item=0;uint32_t lan_size=0,https_size=0,ruth_size=0;
 for(uint32_t f=0;f<files&&f<256;++f){
  uint8_t e[64];for(int i=0;i<64;++i)e[i]=in(0x511);                     // the directory continues
  const uint32_t size=uint32_t(e[0])<<24|uint32_t(e[1])<<16|uint32_t(e[2])<<8|e[3];
  const uint16_t item=uint16_t(e[4]<<8|e[5]);
  const char* name=reinterpret_cast<const char*>(e+8);
  if(jfs::same(name,"opt/moki/lan")&&size&&size<sizeof fwcfg_lan)lan_item=item,lan_size=size;
  if(jfs::same(name,"opt/moki/https")&&size&&size<8)https_item=item,https_size=size;
  if(jfs::same(name,"opt/moki/ruth")&&size&&size<8)ruth_item=item,ruth_size=size;
 }
 // read the items after the directory (reading one moves the port away from the directory)
 if(lan_item){
  fwcfg_read(lan_item,reinterpret_cast<uint8_t*>(fwcfg_lan),lan_size);fwcfg_lan[lan_size]=0;
  log("NET: home network ");log(fwcfg_lan);log("\n");
 }
 if(https_item){
  char p[8];fwcfg_read(https_item,reinterpret_cast<uint8_t*>(p),https_size);p[https_size]=0;
  uint32_t v=0;for(uint32_t i=0;p[i]>='0'&&p[i]<='9';++i)v=v*10+uint32_t(p[i]-'0');
  if(v>0&&v<65536){fwcfg_https=uint16_t(v);log("NET: secure-page helper on port ");log(p);log("\n");}
 }
 if(ruth_item){
  char p[8];fwcfg_read(ruth_item,reinterpret_cast<uint8_t*>(p),ruth_size);p[ruth_size]=0;
  uint32_t v=0;for(uint32_t i=0;p[i]>='0'&&p[i]<='9';++i)v=v*10+uint32_t(p[i]-'0');
  if(v>0&&v<65536){fwcfg_ruth=uint16_t(v);log("NET: Ruth's voice helper on port ");log(p);log("\n");}
 }
}
uint16_t net_https_port(){return fwcfg_https?fwcfg_https:443;}   // 0.75.0: 443 means MOKI does it itself (tls.inc)
uint16_t net_ruth_port(){return fwcfg_ruth;}
bool net_home_lan(char* out,unsigned cap){if(!fwcfg_lan[0])return false;unsigned i=0;while(fwcfg_lan[i]&&i+1<cap){out[i]=fwcfg_lan[i];++i;}out[i]=0;return true;}

// A card behind a PCI bridge can only reach memory if every bridge above it has bus mastering on.
// Firmware turns that on only for devices it used itself, so do it for the card's bridges.
uint32_t bridge_cmd_seen[4]{};unsigned bridge_count=0;
void enable_bridges_above(uint8_t bus){
 for(int guard=0;bus!=0&&guard<8;++guard){
  bool found=false;
  for(unsigned i=0;i<pci_count;++i){
   const PciDevice& b=pci_devices[i];
   if(b.cls!=0x06||b.sub!=0x04)continue;
   const uint32_t buses=pci_read(b.bus,b.dev,b.fn,0x18);
   if(uint8_t(buses>>8)!=bus)continue;            // this bridge's secondary bus is not ours
   const uint32_t cmd=pci_read(b.bus,b.dev,b.fn,4);
   pci_write(b.bus,b.dev,b.fn,4,(cmd&0xffffu)|0x7);   // I/O, memory and bus master on (status bits left alone)
   if(bridge_count<4)bridge_cmd_seen[bridge_count++]=pci_read(b.bus,b.dev,b.fn,4)&0xffffu;
   bus=b.bus;found=true;break;
  }
  if(!found)break;
 }
}
// ---- the e1000 card ----------------------------------------------------------------------------
struct KernelBus{
 volatile uint8_t* regs=nullptr;
 uint32_t read32(uint32_t r){return *reinterpret_cast<volatile uint32_t*>(regs+r);}
 void write32(uint32_t r,uint32_t v){*reinterpret_cast<volatile uint32_t*>(regs+r)=v;}
 void* page(uint64_t& phys){phys=zeroed_page();return phys?table_at(phys):nullptr;}
 void delay_us(uint32_t us){net_delay_us(us);}
};
KernelBus nic_bus;
e1000::Nic<KernelBus> nic;
bool nic_send(const uint8_t* f,uint32_t n){return nic.send(f,n);}
uint32_t nic_receive(uint8_t* out,uint32_t cap){
 uint32_t got=0;
 while(!got&&nic.receive([&](const uint8_t* d,uint32_t n){if(n<=cap){for(uint32_t i=0;i<n;++i)out[i]=d[i];got=n;}})){}
 return got;
}
bool nic_link(){return nic.link_up();}
// ---- the Realtek RTL8168 card (the Lenovo's wired port) ----
struct RtlBus{
 volatile uint8_t* regs=nullptr;
 uint8_t read8(uint32_t r){return *(regs+r);}
 uint16_t read16(uint32_t r){return *reinterpret_cast<volatile uint16_t*>(regs+r);}
 uint32_t read32(uint32_t r){return *reinterpret_cast<volatile uint32_t*>(regs+r);}
 void write8(uint32_t r,uint8_t v){*(regs+r)=v;}
 void write16(uint32_t r,uint16_t v){*reinterpret_cast<volatile uint16_t*>(regs+r)=v;}
 void write32(uint32_t r,uint32_t v){*reinterpret_cast<volatile uint32_t*>(regs+r)=v;}
 void* page(uint64_t& phys){phys=zeroed_page();return phys?table_at(phys):nullptr;}
 void delay_us(uint32_t us){net_delay_us(us);}
};
RtlBus rtl_bus;
rtl8168::Nic<RtlBus> rtl;
bool rtl_send(const uint8_t* f,uint32_t n){return rtl.send(f,n);}
uint32_t rtl_receive(uint8_t* out,uint32_t cap){
 uint32_t got=0;
 while(!got&&rtl.receive([&](const uint8_t* d,uint32_t n){if(n<=cap){for(uint32_t i=0;i<n;++i)out[i]=d[i];got=n;}})){}
 return got;
}
bool rtl_link(){return rtl.link_up();}
void net_start(){
 net_clock_init();
 fwcfg_init();
 pci_scan();
 for(unsigned i=0;i<pci_count;++i){
  const PciDevice& d=pci_devices[i];
  const bool is_rtl=rtl8168::supported(d.vendor,d.device);
  if(!is_rtl&&!e1000::supported(d.vendor,d.device))continue;
  // the first memory-mapped register window (the Realtek card also has an I/O-port one at BAR0)
  uint64_t phys=0;
  for(unsigned b=0x10;b<=0x24&&!phys;b+=4){
   const uint32_t bar=pci_read(d.bus,d.dev,d.fn,b);
   if(bar&1)continue;
   phys=bar&~0xfull;
   if(((bar>>1)&3)==2){phys|=uint64_t(pci_read(d.bus,d.dev,d.fn,b+4))<<32;b+=4;}
  }
  if(!phys&&!is_rtl){net_problem="THE NETWORK CARD HAS NO MEMORY-MAPPED REGISTERS.";continue;}
  if(!phys){net_problem="THE NETWORK CARD WAS NOT GIVEN AN ADDRESS BY THE FIRMWARE.";continue;}
  // memory space and bus mastering (DMA) on
  enable_bridges_above(d.bus);
  const uint32_t cmd=pci_read(d.bus,d.dev,d.fn,4);
  pci_write(d.bus,d.dev,d.fn,4,(cmd&0xffffu)|0x6);
  const uint64_t v=map_mmio(phys,is_rtl?0x1000:0x20000);
  if(!v){net_problem="COULD NOT MAP THE NETWORK CARD'S REGISTERS.";continue;}
  if(is_rtl){
   rtl_bus.regs=reinterpret_cast<volatile uint8_t*>(v);
   if(!rtl.init(rtl_bus)){net_problem=rtl.error;log("NET: rtl8168 init failed\n");continue;}
   nic_pci=&d;
   net::Driver rd;rd.send=rtl_send;rd.receive=rtl_receive;rd.link=rtl_link;for(int k=0;k<6;++k)rd.mac[k]=rtl.mac[k];rd.name="Realtek RTL8168 (wired)";
   net::start(rd);
   char rm[20];net::mac_text(rtl.mac,rm);
   log("NET: rtl8168 ready mac=");log(rm);log(rtl.link_up()?" link=up\n":" link=down\n");
   return;
  }
  nic_bus.regs=reinterpret_cast<volatile uint8_t*>(v);
  if(!nic.init(nic_bus)){net_problem=nic.error;log("NET: e1000 init failed\n");continue;}
  nic_pci=&d;
  net::Driver drv;drv.send=nic_send;drv.receive=nic_receive;drv.link=nic_link;for(int k=0;k<6;++k)drv.mac[k]=nic.mac[k];drv.name="Intel PRO/1000 (e1000)";
  net::start(drv);
  char m[20];net::mac_text(nic.mac,m);
  log("NET: e1000 ready mac=");log(m);log(nic.link_up()?" link=up\n":" link=down\n");
  return;
 }
 log("NET: no supported network card\n");
}
// NICINFO: the wired card's own view of things (for finding out why a cable does not work).
void cmd_nicinfo(){
 if(nic_pci==nullptr||!rtl8168::supported(nic_pci->vendor,nic_pci->device)){say("NICINFO: NO REALTEK CARD IN USE.\n");return;}
 auto h=[&](const char* n,uint32_t v,unsigned d){char t[12];hex_text(v,d,t);say(n);say("0x");say(t);say("\n");};
 say("REALTEK RTL8168\n");
 say("LINK (PHYSTATUS BIT): ");say(rtl.link_up()?"UP":"DOWN");say("\n");
 h("PHYSTATUS ",rtl_bus.read8(rtl8168::PHYSTATUS),2);
 h("CHIP ID   ",rtl.xid,4);
 h("MISC      ",rtl_bus.read32(rtl8168::MISC),8);
 for(unsigned i=0;i<bridge_count;++i)h("BRIDGE CMD  ",bridge_cmd_seen[i],4);
 h("DEVICE CMD  ",pci_read(nic_pci->bus,nic_pci->dev,nic_pci->fn,4)&0xffffu,4);
 h("RX RING REG ",rtl_bus.read32(rtl8168::RDSAR),8);h("RX RING OURS ",uint32_t(rtl.rx_phys),8);h("TX RING REG ",rtl_bus.read32(rtl8168::TNPDS),8);h("TX RING OURS ",uint32_t(rtl.tx_phys),8);
 h("RING HIGH  ",uint32_t(rtl.rx_phys>>32),8);h("CPLUSCMD  ",rtl_bus.read16(rtl8168::CPLUSCMD),4);h("MAXTXPKT  ",rtl_bus.read8(rtl8168::MAXTXPKT),2);
 h("CR        ",rtl_bus.read8(rtl8168::CR),2);
 h("RCR       ",rtl_bus.read32(rtl8168::RCR),8);
 h("TCR       ",rtl_bus.read32(rtl8168::TCR),8);
 h("ISR       ",rtl_bus.read16(rtl8168::ISR),4);
 const int bmcr=rtl.phy_read(0),bmsr=rtl.phy_read(1),adv=rtl.phy_read(4),lpa=rtl.phy_read(5),gig=rtl.phy_read(9),gst=rtl.phy_read(10);
 if(bmcr<0){say("PHY DOES NOT ANSWER\n");}
 else{h("PHY BMCR   ",uint32_t(bmcr),4);h("PHY BMSR   ",uint32_t(bmsr),4);h("PHY ADVERT  ",uint32_t(adv),4);h("PHY PARTNER ",uint32_t(lpa),4);h("PHY 1000 CTL ",uint32_t(gig),4);h("PHY 1000 STAT ",uint32_t(gst),4);}
 say("FRAMES OUT ");number(rtl.tx_packets);say("  IN ");number(rtl.rx_packets);
 say("  IN ERRORS ");number(rtl.rx_errors);say("  OUT DROPPED ");number(rtl.tx_dropped);say("\n");
 h("NEXT RX DESCRIPTOR ",rtl.rx[rtl.rx_next].opts1,8);
 h("NEXT TX DESCRIPTOR ",rtl.tx[rtl.tx_next?rtl.tx_next-1:rtl8168::ring-1].opts1,8);
}
// WIFI (0.34.0): a first look at the Wi-Fi chip. Only reads; it turns on memory access for the
// chip so its registers can be read, and nothing else (no bus mastering, no firmware, no radio).
struct WifiBus{
 volatile uint8_t* r=nullptr;
 uint8_t read8(uint32_t o){return *reinterpret_cast<volatile uint8_t*>(r+o);}
 uint16_t read16(uint32_t o){return *reinterpret_cast<volatile uint16_t*>(r+o);}
 uint32_t read32(uint32_t o){return *reinterpret_cast<volatile uint32_t*>(r+o);}
 void write8(uint32_t o,uint8_t v){*reinterpret_cast<volatile uint8_t*>(r+o)=v;}
 void write16(uint32_t o,uint16_t v){*reinterpret_cast<volatile uint16_t*>(r+o)=v;}
 void write32(uint32_t o,uint32_t v){*reinterpret_cast<volatile uint32_t*>(r+o)=v;}
 void* page(uint64_t& phys){phys=zeroed_page();return phys?table_at(phys):nullptr;}
 void delay_us(uint32_t us){net_delay_us(us);}
};
#include "wifi_fw_data.inc"      // the firmware file from the builder's Linux (empty if none was found)
#include "rtw8821c_tables.inc"    // Realtek's radio start-up tables for this chip
void cmd_wifi(int mode){          // 0 = look, 1 = WIFI ON, 2 = WIFI FW, 3 = WIFI MAC, 4 = WIFI RADIO, 5 = WIFI SCAN, 6 = WIFI DIFF
 const PciDevice* w=nullptr;
 for(unsigned i=0;i<pci_count;++i)if(pci_devices[i].vendor==0x10ec&&pci_devices[i].device==0xc821)w=&pci_devices[i];
 if(!w){
  for(unsigned i=0;i<pci_count;++i)if(pci_devices[i].cls==0x02&&pci_devices[i].sub==0x80)w=&pci_devices[i];   // any "other network" device
 }
 if(!w){say("WIFI: NO WI-FI CHIP FOUND ON THE PCI BUS.\n");return;}
 auto h=[&](const char* n,uint32_t v,unsigned d){char t[12];hex_text(v,d,t);say(n);say("0x");say(t);say("\n");};
 say("WI-FI CHIP AT BUS ");number(w->bus);say(" DEVICE ");number(w->dev);say(" FUNCTION ");number(w->fn);say("\n");
 h("VENDOR:DEVICE ",uint32_t(w->vendor)<<16|w->device,8);
 const uint32_t classrev=pci_read(w->bus,w->dev,w->fn,8);
 h("REVISION      ",classrev&0xff,2);
 h("SUBSYSTEM     ",pci_read(w->bus,w->dev,w->fn,0x2c),8);
 uint32_t cmd=pci_read(w->bus,w->dev,w->fn,4);
 h("COMMAND (BEFORE) ",cmd&0xffffu,4);
 uint64_t phys=0;uint32_t bar_index=0;
 for(unsigned b=0x10;b<=0x24;b+=4){
  const uint32_t bar=pci_read(w->bus,w->dev,w->fn,b);
  char nm[12]="BAR 0      ";nm[4]=char('0'+(b-0x10)/4);
  h(nm,bar,8);
  if(bar&1||!bar||phys)continue;
  phys=bar&~0xfull;bar_index=(b-0x10)/4;
  if(((bar>>1)&3)==2){phys|=uint64_t(pci_read(w->bus,w->dev,w->fn,b+4))<<32;b+=4;h("  (HIGH)    ",uint32_t(phys>>32),8);}
 }
 if(!phys){say("NO MEMORY WINDOW.\n");return;}
 if(!(cmd&2))pci_write(w->bus,w->dev,w->fn,4,(cmd&0xffffu)|2);
 const uint64_t v=map_mmio(phys,0x3000);
 if(!v){say("COULD NOT MAP THE REGISTERS.\n");return;}
 volatile uint8_t* r=reinterpret_cast<volatile uint8_t*>(v);
 auto reg=[&](uint32_t o){return *reinterpret_cast<volatile uint32_t*>(r+o);};
 say("REGISTERS (WINDOW BAR ");number(bar_index);say("):\n");
 h("  0x00 ",reg(0x00),8);h("  0x04 ",reg(0x04),8);h("  0x08 ",reg(0x08),8);h("  0x0C ",reg(0x0c),8);
 h("  0xF0 CHIP ID? ",reg(0xf0),8);h("  0xFC ",reg(0xfc),8);
 say("(ALL ONES = THE CHIP IS ASLEEP OR OFF)\n");
 if(mode==0)return;
 // WIFI ON (0.35.0, Stage 1a): switch the chip's power on the way Realtek's Linux driver does.
 // No firmware yet and the radio stays off. Memory access is already on; bus mastering is not needed yet.
 static WifiBus wb;static rtw8821c::Chip<WifiBus> chip;
 wb.r=r;chip.bus=&wb;
 say("WIFI ON: SWITCHING THE CHIP'S POWER ON...\n");
 h("  CR BEFORE   ",wb.read8(rtw8821c::CR),2);
 const bool ok=chip.power_on();
 say(chip.was_on?"  CHIP WAS ALREADY ON; POWERED OFF AND ON AGAIN\n":"  CHIP WAS OFF\n");
 if(ok)say("  POWER ON: DONE\n");
 else{say("  POWER ON FAILED: ");say(chip.error?chip.error:"UNKNOWN");say("\n");h("  AT REGISTER ",chip.failed_offset,4);}
 h("  CR AFTER    ",wb.read8(rtw8821c::CR),2);
 h("  0x00 ",wb.read32(0x00),8);h("  0x02 SYS_FUNC_EN ",wb.read16(0x02),4);h("  0x04 SYS_PW ",wb.read32(0x04),8);
 h("  0x80 MCUFW_CTRL ",wb.read32(0x80),8);h("  0xF0 SYS_CFG1 ",wb.read32(0xf0),8);
 h("  0x1080 CPU_DMEM ",wb.read32(0x1080),8);h("  0x1100 CR_EXT ",wb.read32(0x1100),8);
 if(mode==1){say("(NO FIRMWARE LOADED, RADIO OFF. SEND A PHOTO.)\n");return;}
 // WIFI FW (0.36.0, Stage 1b): load the firmware file into the chip and see whether it starts.
 say("WIFI FW: FIRMWARE FILE IN THIS BUILD: ");number(wifi_fw_len);say(" BYTES\n");
 if(!wifi_fw_len){say("  NO FIRMWARE WAS FOUND WHEN THIS BUILD WAS MADE. (EXPECTED /lib/firmware/rtw88/rtw8821c_fw.bin.zst)\n");return;}
 if(!chip.powered){say("  (POWER IS NOT ON; SWITCHING IT ON FIRST)\n");if(!chip.power_on()){say("  POWER ON FAILED: ");say(chip.error?chip.error:"UNKNOWN");say("\n");return;}}
 enable_bridges_above(w->bus);                                  // the chip must be allowed to read memory (DMA)
 pci_write(w->bus,w->dev,w->fn,4,(pci_read(w->bus,w->dev,w->fn,4)&0xffffu)|0x6);
 h("  DEVICE COMMAND ",pci_read(w->bus,w->dev,w->fn,4)&0xffffu,4);
 for(unsigned i=0;i<bridge_count;++i)h("  BRIDGE COMMAND ",bridge_cmd_seen[i],4);
 const bool fw_ok=chip.load_firmware(wifi_fw_data,wifi_fw_len);
 h("  FIRMWARE SIGNATURE ",chip.fw_sig,4);h("  DMEM SIZE ",chip.fw_dmem,8);h("  IMEM SIZE ",chip.fw_imem,8);h("  EMEM SIZE ",chip.fw_emem,8);
 say("  LAST STEP: ");say(chip.step);say("\n");
 if(fw_ok)say("  FIRMWARE: RUNNING\n");
 else{say("  FIRMWARE FAILED: ");say(chip.error?chip.error:"UNKNOWN");say("\n");}
 h("  0x80 MCUFW_CTRL ",wb.read32(0x80),8);h("  0x02 SYS_FUNC_EN ",wb.read16(0x02),4);h("  0x1208 DDMA CTRL ",wb.read32(0x1208),8);
 h("  0x204 FIFOPAGE_CTRL_2 ",wb.read32(0x204),8);h("  0x308 BCN RING ",wb.read32(0x308),8);h("  0x100 CR ",wb.read8(0x100),2);
 if(mode==2){say("(SEND A PHOTO.)\n");return;}
 // WIFI MAC (0.37.0, Stage 2a): read the chip's built-in settings (efuse). Read-only.
 say("WIFI MAC: READING THE CHIP'S BUILT-IN SETTINGS (EFUSE)...\n");
 if(chip.read_efuse()){
  h("  EFUSE BLOCKS USED ",chip.efuse_blocks,4);
  h("  ID (EXPECT 0x8129) ",chip.rtl_id(),4);
  const uint8_t* m=chip.mac_addr();
  h("  MAC ADDRESS, FIRST 3 BYTES ",uint32_t(m[0])<<16|uint32_t(m[1])<<8|m[2],6);
  h("  MAC ADDRESS, LAST 3 BYTES  ",uint32_t(m[3])<<16|uint32_t(m[4])<<8|m[5],6);
  h("  BOARD TYPE (RFE) ",chip.rfe_option(),2);
  h("  CRYSTAL TRIM ",chip.xtal_k(),2);
  h("  CHANNEL PLAN ",chip.channel_plan(),2);
  h("  CHIP REVISION (SYS_CFG1 BITS 15-12) ",(wb.read32(0xf0)>>12)&0xf,1);
  say("  FIRST 16 BYTES OF THE SETTINGS MAP:\n");
  for(unsigned i=0;i<16;i+=4)h("   ",uint32_t(chip.log_map[i])<<24|uint32_t(chip.log_map[i+1])<<16|uint32_t(chip.log_map[i+2])<<8|chip.log_map[i+3],8);
 }else{say("  EFUSE FAILED: ");say(chip.error?chip.error:"UNKNOWN");say("\n");say("  LAST STEP: ");say(chip.step);say("\n");}
 if(mode==3||!chip.efuse_ok){say("(SEND A PHOTO.)\n");return;}
 // WIFI RADIO (0.38.0, Stage 2b): queues + the radio start-up tables. Nothing is transmitted.
 say("WIFI RADIO: SETTING UP THE QUEUES AND LOADING THE RADIO TABLES...\n");
 chip.tables.mac={rtw8821c_mac,276};chip.tables.bb={rtw8821c_bb,3360};chip.tables.agc={rtw8821c_agc,2400};
 chip.tables.rf_a={rtw8821c_rf_a,5424};chip.tables.rqpn={rqpn_table_8821c,30};chip.tables.page={page_table_8821c,12};
 chip.set_conditions(chip.log_map[0xca],(wb.read32(0xf0)>>12)&0xf);
 const bool q_ok=chip.init_queues();
 if(q_ok)say("  QUEUES: DONE\n");else{say("  QUEUES FAILED: ");say(chip.error?chip.error:"UNKNOWN");say("\n");}
 h("  RESERVED BOUNDARY (PAGES) ",chip.rsvd_boundary,4);h("  PAGES HQ/LQ/NQ ",uint32_t(chip.pg_hq)<<16|uint32_t(chip.pg_lq)<<8|chip.pg_nq,8);
 h("  PAGES EXQ/PUBLIC ",uint32_t(chip.pg_exq)<<16|chip.pubq,8);
 h("  0x100 CR ",wb.read8(0x100),2);h("  0x10C TXDMA_PQ_MAP ",wb.read16(0x10c),4);h("  0x208 AUTO_LLT ",wb.read32(0x208),8);
 if(!q_ok){say("  LAST STEP: ");say(chip.step);say("\n(SEND A PHOTO.)\n");return;}
 const bool r_ok=chip.load_radio(chip.xtal_k());
 if(r_ok)say("  RADIO TABLES: DONE\n");else{say("  RADIO TABLES FAILED: ");say(chip.error?chip.error:"UNKNOWN");say("\n");}
 h("  TABLE ENTRIES WRITTEN ",chip.tbl_applied,6);h("  TABLE ENTRIES FOR OTHER BOARDS (SKIPPED) ",chip.tbl_skipped,6);
 say("  LAST STEP: ");say(chip.step);say("\n");
 h("  0x800 BASEBAND ",wb.read32(0x800),8);h("  0x808 ",wb.read32(0x808),8);h("  0x80C ",wb.read32(0x80c),8);
 h("  0xC04 ",wb.read32(0xc04),8);h("  0x24 CRYSTAL ",wb.read32(0x24),8);h("  0x02 SYS_FUNC_EN ",wb.read16(0x02),4);
 h("  0x80 MCUFW_CTRL ",wb.read32(0x80),8);
 if(mode==4||!r_ok){say("(SEND A PHOTO.)\n");return;}
#include "rtw8821c_linux_ref.inc"
 if(mode==6){                                                 // WIFI DIFF: our baseband/radio registers against a working Linux chip
  chip.variant_setup(1);chip.set_channel(6);
  say("WIFI DIFF: BASEBAND REGISTERS THAT DIFFER FROM LINUX (ADDRESS MINE/LINUX). LINUX WAS ON 5 GHZ, SO BAND REGISTERS DIFFER ON PURPOSE.\n");
  auto cell=[&](uint32_t addr,unsigned ad,uint32_t m,uint32_t l,unsigned d){char t[12];hex_text(addr,ad,t);say(" ");say(t);say(" ");hex_text(m,d,t);say(t);say("/");hex_text(l,d,t);say(t);};
  unsigned nd=0,col=0;
  for(unsigned i=0;i<sizeof(LINUX_BB)/sizeof(LINUX_BB[0]);++i){
   const uint32_t mine=wb.read32(LINUX_BB[i][0]);if(mine==LINUX_BB[i][1])continue;
   ++nd;cell(LINUX_BB[i][0],4,mine,LINUX_BB[i][1],8);if(++col==2){say("\n");col=0;}
  }
  if(col)say("\n");
  say("BASEBAND DIFFERENCES: ");number(nd);say("\n");
  say("RADIO (RF) REGISTERS THAT DIFFER (ADDRESS MINE/LINUX):\n");
  nd=0;col=0;
  for(unsigned r=0;r<256;++r){const uint32_t m=chip.rf_read(r)&0xfffffu;if(m==(LINUX_RF[r]&0xfffffu))continue;++nd;cell(r,2,m,LINUX_RF[r]&0xfffffu,5);if(++col==3){say("\n");col=0;}}
  if(col)say("\n");
  say("RF DIFFERENCES: ");number(nd);say("\n(SEND PHOTOS OF EVERYTHING.)\n");
  return;
 }
 // WIFI SCAN (0.39.0, Stage 3): listen on channels 1-11 and list the networks heard. Nothing is transmitted.
 say("WIFI SCAN: LISTENING ON CHANNELS 1 TO 11 (ABOUT 4 SECONDS)...\n");
 // 0.39.1: the first version heard nothing. Try four receive set-ups (about half a second each) and report what each one catches.
 say("  TRYING RECEIVE SET-UPS, ALL WITH THE LINUX 2.4 GHZ BASEBAND SETUP (V0 = THAT ONLY; V1 = + RADIO TO RECEIVE MODE; V2 = + BLUETOOTH-SHARING SETUP; V3-V5 = + ANTENNA TO WI-FI):\n");
 for(unsigned vv=0;vv<6;++vv){
  chip.variant_setup(vv);
  static rtw8821c::ScanList tmp;static uint32_t pc[16];tmp.clear();
  const uint32_t f0=chip.rx_frames;
  rtw8821c::scan_channels(chip,tmp,1,11,40,pc);
  char nm[]="   V0 FRAMES ";nm[4]=char('0'+vv);
  h(nm,chip.rx_frames-f0,4);h("      RF 0x00 AFTER ",chip.rf_read(0),5);
  h("      BB COUNTERS F04 ",wb.read32(0xf04),8);h(" F08 ",wb.read32(0xf08),8);h(" F0C ",wb.read32(0xf0c),8);h(" F10 ",wb.read32(0xf10),8);
  h("      GNT 0x38 BEFORE ",chip.gnt_before,8);h(" AFTER ",chip.gnt_after,8);h(" READY ",chip.gnt_ready?1:0,1);
  h("      F14 ",wb.read32(0xf14),8);h(" F48 ",wb.read32(0xf48),8);h(" A5C ",wb.read32(0xa5c),8);h(" 0x808 ",wb.read32(0x808),8);
 }
 h("  RF 0x00 ",chip.rf_read(0),5);h("  0x4C ",wb.read32(0x4c),8);h("  0xCB4 ",wb.read32(0xcb4),8);h("  0x67 ",wb.read8(0x67),2);h("  0x40 ",wb.read32(0x40),8);
 h("  0x284 ",wb.read32(0x284),8);h("  0x288 ",wb.read32(0x288),8);h("  0x118 ",wb.read32(0x118),8);h("  0x11C ",wb.read32(0x11c),8);
 h("  0x60C ",wb.read32(0x60c),8);h("  0x664 ",wb.read32(0x664),8);h("  0x668 ",wb.read32(0x668),8);h("  0x290 ",wb.read32(0x290),8);
 h("  0x300 ",wb.read32(0x300),8);h("  0x304 ",wb.read32(0x304),8);h("  0x1100 ",wb.read32(0x1100),8);h("  0x1104 ",wb.read32(0x1104),8);
 h("  0x808 ",wb.read32(0x808),8);h("  0x454 ",wb.read32(0x454),8);h("  0xA00 ",wb.read32(0xa00),8);h("  0xA04 ",wb.read32(0xa04),8);
 chip.variant_setup(0);
 const bool rx_ok=true;
 if(!rx_ok){say("  RECEIVE SETUP FAILED: ");say(chip.error?chip.error:"UNKNOWN");say("\n");return;}
 h("  RCR ",wb.read32(0x608),8);h("  RX RING AT ",uint32_t(chip.rxbd_phys),8);h("  RXBD NUM ",wb.read16(0x382),4);h("  PCI CTRL 0x300 ",wb.read32(0x300),8);
 static rtw8821c::ScanList list;static uint32_t per_ch[16];
 list.clear();for(unsigned i=0;i<16;++i)per_ch[i]=0;
 const bool sc_ok=rtw8821c::scan_channels(chip,list,1,11,350,per_ch);
 if(!sc_ok){say("  SCAN FAILED: ");say(chip.error?chip.error:"UNKNOWN");say("\n");}
 h("  RF 0x18 DIRECT READ WORKED (1=YES) ",chip.rf_direct_ok?1:0,1);
 h("  RF 0x18 BEFORE ",chip.rf18_before,5);h("  RF 0x18 WRITTEN ",chip.rf18_wrote,5);h("  RF 0x18 AFTER ",chip.rf18_after,5);h("  RF 0xDF SEEN ",chip.rf_lut_seen,5);
 h("  FRAMES RECEIVED ",chip.rx_frames,6);h("  BEACONS/REPLIES ",chip.rx_beacons,6);h("  OTHER FRAMES ",chip.rx_other,6);h("  TOO SHORT/ODD ",chip.rx_short,6);
 h("  RX HARDWARE INDEX ",chip.rx_hw,4);h("  RX READ INDEX ",chip.rx_rp,4);
 say("  FRAMES PER CHANNEL 1-11:");for(unsigned c=1;c<=11;++c){say(" ");number(per_ch[c]);}say("\n");
 if(chip.have_first){say("  FIRST RECEIVED DESCRIPTOR:\n");for(unsigned i=0;i<24;i+=4)h("   ",chip.r32(chip.first_raw+i),8);}
 if(!list.n)say("NO NETWORKS HEARD.\n");
 else{
  say("NETWORKS HEARD: ");number(list.n);say("\n");
  for(unsigned i=0;i<list.n;++i){
   const rtw8821c::Beacon& b=list.e[i];
   say("  CH ");number(b.channel);say("  ");
   say(b.wpa2?"WPA2 ":b.wpa?"WPA  ":b.privacy?"WEP  ":"OPEN ");
   say(b.ssid[0]?b.ssid:"(HIDDEN)");say("  ");
   char t[12];hex_text(uint32_t(b.bssid[0])<<16|uint32_t(b.bssid[1])<<8|b.bssid[2],6,t);say(t);hex_text(uint32_t(b.bssid[3])<<16|uint32_t(b.bssid[4])<<8|b.bssid[5],6,t);say(t);say("\n");
  }
 }
 say("(SEND A PHOTO. THE CHIP ONLY LISTENED; NOTHING WAS TRANSMITTED.)\n");
}
// Called from the keyboard loop and the desktop loop.
bool desktop_idle();void desktop_show();                                       // after desktop.inc: nobody has touched anything for 20 seconds; paint now, something slow follows
void usb_tick();void touchpad_tick();void drives_tick();namespace optical{void tick();bool command(int,char**);}
// LAG (0.81.0): the longest that each part of one round has kept the rest of MOKI waiting.
struct Lag{uint64_t start=0,last=0,worst_at=0;uint64_t whole=0,net=0,usb=0,pad=0;unsigned slow=0;};Lag lagstat;
void net_tick(){
 const uint64_t a=perf::ticks();net::poll();const uint64_t b=perf::ticks();usb_tick();drives_tick();optical::tick();const uint64_t c=perf::ticks();touchpad_tick();const uint64_t d=perf::ticks();
 auto& l=lagstat;const auto most=[](uint64_t& m,uint64_t v){if(v>m)m=v;};
 if(!l.start)l.start=a;
 else{if(a-l.last>l.whole){l.whole=a-l.last;l.worst_at=a;}if(tsc_per_ms&&a-l.last>50*tsc_per_ms)++l.slow;}
 l.last=d;most(l.net,b-a);most(l.usb,c-b);most(l.pad,d-c);
}
void lag_wifi(bool reset);void lag_dell(bool reset);
void cmd_lag(bool reset){
 if(reset){lagstat=Lag{};lag_wifi(true);lag_dell(true);say("LAG: COUNTING FROM NOW.\n");return;}
 const Lag l=lagstat;const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,now=perf::ticks();
 const auto line=[&](const char* s,uint64_t v){say(s);number(v/per);say(" MS\n");};
 say("LONGEST PAUSES IN THE LAST ");number((now-l.start)/per/1000);say(" SECONDS:\n");
 say("  BETWEEN TWO ROUNDS   ");number(l.whole/per);say(" MS (");number((now-l.worst_at)/per/1000);say(" S AGO)\n");
 line("  NETWORK              ",l.net);line("  USB AND WI-FI CARD   ",l.usb);line("  TOUCHPAD             ",l.pad);
 say("  PAUSES OVER 50 MS    ");number(l.slow);say("\n");lag_wifi(false);lag_dell(false);say("TYPE LAG RESET TO START COUNTING AGAIN.\n");
}
#include "usb.inc"
#include "i2c.inc"
#include "disks.inc"
#include "ahci.inc"
#include "hda.inc"
