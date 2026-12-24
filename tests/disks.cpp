// Checks the DISKS look: AHCI ports and NVMe registers are read and described; nothing is written.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#define CHECK(x) do{++checks;if(!(x)){++failed;printf("FAIL line %d: %s\n",__LINE__,#x);}}while(0)
static int checks=0,failed=0;
std::string output;
void say(const char* s){output+=s;}
void number(uint64_t n){output+=std::to_string(n);}
void hex_text(uint32_t v,unsigned digits,char* o){const char* h="0123456789ABCDEF";for(unsigned i=0;i<digits;++i)o[i]=h[(v>>(4*(digits-1-i)))&15];o[digits]=0;}
struct PciDevice{uint8_t bus,dev,fn,cls,sub,progif;uint16_t vendor,device;};
PciDevice pci_devices[8];unsigned pci_count=0;
static uint32_t cfg[8][64];static unsigned cfg_writes=0;
uint32_t pci_read(uint8_t,uint8_t dev,uint8_t,uint8_t off){return cfg[dev][off/4];}
void pci_write(uint8_t,uint8_t dev,uint8_t,uint8_t off,uint32_t v){cfg[dev][off/4]=v;++cfg_writes;}
void pci_scan(){}
alignas(16) static uint8_t ahci_mem[0x2000],nvme_mem[0x2000];
static unsigned mmio_maps=0;
uint64_t map_mmio(uint64_t phys,uint64_t){++mmio_maps;return phys==0xfe000000?reinterpret_cast<uint64_t>(ahci_mem):phys==0xfd000000?reinterpret_cast<uint64_t>(nvme_mem):0;}
#include "../kernel/disks.inc"
static void w32(uint8_t* m,unsigned o,uint32_t v){memcpy(m+o,&v,4);}
int main(){
 // device 0: AHCI with ports 0 (drive), 1 (empty), 3 (optical)
 pci_devices[0]={0,0,0,0x01,0x06,0x01,0x1022,0x7901};cfg[0][0x24/4]=0xfe000000;
 w32(ahci_mem,0,0x40141f05u);w32(ahci_mem,4,0x80000000u);w32(ahci_mem,0x0c,0x0b);w32(ahci_mem,0x10,0x00010301);
 w32(ahci_mem,0x100+0x28,3);w32(ahci_mem,0x100+0x24,0x101);
 w32(ahci_mem,0x180+0x28,0);
 w32(ahci_mem,0x100+0x80*3+0x28,3);w32(ahci_mem,0x100+0x80*3+0x24,0xEB140101u);
 // device 1: NVMe
 pci_devices[1]={0,1,0,0x01,0x08,0x02,0x144d,0xa808};cfg[1][0x10/4]=0xfd000004;cfg[1][0x14/4]=0;
 w32(nvme_mem,0,0x00003fffu|(10u<<24));w32(nvme_mem,4,0);w32(nvme_mem,8,0x00010400);w32(nvme_mem,0x1c,1);
 // device 2: a RAID-mode controller
 pci_devices[2]={0,2,0,0x01,0x04,0x00,0x8086,0x2822};
 // device 3: not storage at all
 pci_devices[3]={0,3,0,0x02,0x00,0x00,0x8086,0x100e};
 pci_count=4;
 uint8_t a0[0x2000],n0[0x2000];memcpy(a0,ahci_mem,sizeof a0);memcpy(n0,nvme_mem,sizeof n0);
 cmd_disks();
 auto has=[&](const char* s){return output.find(s)!=std::string::npos;};
 CHECK(has("1022:7901")&&has("SATA, AHCI")&&has("AHCI VERSION 0001.0301"));
 CHECK(has("PORT 0: SATA DRIVE")&&has("PORT 1: EMPTY")&&has("PORT 3: OPTICAL (ATAPI)"));
 CHECK(has("SATA DRIVES FOUND: 1"));
 CHECK(has("144D:A808")&&has("NVMe")&&has("NVME VERSION 1.4")&&has("CONTROLLER READY")&&has("5000 MS")&&has("16384 ENTRIES"));
 CHECK(has("RAID"));
 CHECK(!has("8086:100E"));
 CHECK(has("NOTHING WAS READ FROM OR WRITTEN TO ANY DRIVE"));
 CHECK(memcmp(a0,ahci_mem,sizeof a0)==0&&memcmp(n0,nvme_mem,sizeof n0)==0);     // registers untouched
 CHECK(cfg_writes==2);                                                          // only the memory-space bit, twice
 // a controller with no address, and one that reads all ones
 output.clear();cfg[0][0x24/4]=0;cmd_disks();CHECK(has("NO REGISTER ADDRESS"));
 output.clear();cfg[0][0x24/4]=0xfe000000;memset(ahci_mem,0xff,16);cmd_disks();CHECK(has("ALL ONES"));
 pci_count=0;output.clear();cmd_disks();CHECK(has("NO STORAGE CONTROLLER"));
 if(failed){printf("%d of %d checks FAILED\n",failed,checks);return 1;}
 printf("Disk look tests passed: %d checks\n",checks);return 0;
}
