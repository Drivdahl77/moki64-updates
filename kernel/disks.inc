// DISKS (0.30.0): a read-only look at the computer's storage controllers (stage 1 of the storage
// driver). It finds SATA (AHCI) and NVMe controllers on the PCI bus and READS their registers. It
// writes nothing to any drive and sends no commands, so it cannot change anything on the computer.
// Included from kernel/net.inc after usb.inc.

namespace dsk{
inline uint32_t rd(uint64_t base,uint32_t off){return *reinterpret_cast<volatile uint32_t*>(base+off);}
void hex8(uint32_t v,unsigned digits){char t[12];hex_text(v,digits,t);say(t);}
const char* sata_kind(uint32_t sig){
 switch(sig){case 0x00000101:return "SATA DRIVE";case 0xEB140101:return "OPTICAL (ATAPI)";case 0xC33C0101:return "ENCLOSURE";case 0x96690101:return "PORT MULTIPLIER";default:return "SOMETHING ELSE";}
}
uint64_t bar_phys(const PciDevice& d,uint8_t off){
 const uint32_t b=pci_read(d.bus,d.dev,d.fn,off);
 if(b&1)return 0;
 uint64_t phys=b&~0xfull;
 if(((b>>1)&3)==2)phys|=uint64_t(pci_read(d.bus,d.dev,d.fn,uint8_t(off+4)))<<32;
 return phys;
}
void look_ahci(const PciDevice& d){
 const uint64_t phys=bar_phys(d,0x24);
 if(!phys){say("   THE FIRMWARE GAVE IT NO REGISTER ADDRESS.\n");return;}
 pci_write(d.bus,d.dev,d.fn,4,(pci_read(d.bus,d.dev,d.fn,4)&0xffffu)|0x2u);          // memory space on
 const uint64_t base=map_mmio(phys,0x2000);
 if(!base){say("   COULD NOT MAP ITS REGISTERS.\n");return;}
 const uint32_t cap=rd(base,0),ghc=rd(base,4),pi=rd(base,0x0c),vs=rd(base,0x10);
 if(cap==0xffffffffu){say("   REGISTERS READ AS ALL ONES. STOPPING.\n");return;}
 say("   AHCI VERSION ");hex8(vs>>16,4);say(".");hex8(vs&0xffff,4);say(", ");number((cap&31)+1);say(" PORTS POSSIBLE, ");say((ghc>>31)?"AHCI MODE ON":"AHCI MODE OFF");say("\n");
 unsigned drives=0;
 for(unsigned p=0;p<32;++p){
  if(!((pi>>p)&1))continue;
  const uint64_t pb=0x100+0x80ull*p;
  const uint32_t ssts=rd(base,uint32_t(pb+0x28)),sig=rd(base,uint32_t(pb+0x24));
  const unsigned det=ssts&15;
  say("   PORT ");number(p);say(": ");
  if(det==3){say(sata_kind(sig));say(" (SIGNATURE ");hex8(sig,8);say(")\n");if(sig==0x00000101)++drives;}
  else if(det==1)say("DEVICE SEEN, NOT READY\n");
  else say("EMPTY\n");
 }
 say("   SATA DRIVES FOUND: ");number(drives);say("\n");
}
void look_nvme(const PciDevice& d){
 const uint64_t phys=bar_phys(d,0x10);
 if(!phys){say("   THE FIRMWARE GAVE IT NO REGISTER ADDRESS.\n");return;}
 pci_write(d.bus,d.dev,d.fn,4,(pci_read(d.bus,d.dev,d.fn,4)&0xffffu)|0x2u);
 const uint64_t base=map_mmio(phys,0x2000);
 if(!base){say("   COULD NOT MAP ITS REGISTERS.\n");return;}
 const uint32_t cap_lo=rd(base,0),cap_hi=rd(base,4),vs=rd(base,8),csts=rd(base,0x1c);
 if(cap_lo==0xffffffffu&&cap_hi==0xffffffffu){say("   REGISTERS READ AS ALL ONES. STOPPING.\n");return;}
 say("   NVME VERSION ");number(vs>>16);say(".");number((vs>>8)&0xff);say(", QUEUES UP TO ");number((cap_lo&0xffff)+1);say(" ENTRIES, ");say((csts&1)?"CONTROLLER READY":"CONTROLLER NOT READY");say("\n");
 say("   READY TIME-OUT ");number(((cap_lo>>24)&0xff)*500);say(" MS, REGISTER STRIDE ");number(4u<<(cap_hi&15));say(" BYTES\n");
}
}
void cmd_disks(){
 using namespace dsk;
 if(!pci_count)pci_scan();
 unsigned found=0;
 for(unsigned i=0;i<pci_count;++i){
  const PciDevice& d=pci_devices[i];
  if(d.cls!=0x01)continue;
  ++found;
  hex8(d.bus,2);say(":");hex8(d.dev,2);say(".");hex8(d.fn,1);say("  ");hex8(d.vendor,4);say(":");hex8(d.device,4);say("  ");
  if(d.sub==0x08&&d.progif==0x02){say("NVMe\n");look_nvme(d);}
  else if(d.sub==0x06&&d.progif==0x01){say("SATA, AHCI\n");look_ahci(d);}
  else if(d.sub==0x06){say("SATA, NOT IN AHCI MODE\n   THE FIRMWARE HAS THIS CONTROLLER IN ANOTHER MODE. NOT SUPPORTED YET.\n");}
  else if(d.sub==0x01)say("IDE (OLD STYLE)\n");
  else if(d.sub==0x04)say("RAID (SEE THE FIRMWARE SETUP: IT MAY NEED AHCI MODE)\n");
  else if(d.sub==0x08)say("NON-VOLATILE MEMORY, NOT NVME\n");
  else if(d.sub==0x00)say("SCSI\n");
  else if(d.sub==0x07)say("SAS\n");
  else say("OTHER STORAGE\n");
 }
 if(!found)say("NO STORAGE CONTROLLER FOUND ON THE PCI BUS.\n");
 else say("THIS WAS ONLY A LOOK. NOTHING WAS READ FROM OR WRITTEN TO ANY DRIVE.\n");
}
