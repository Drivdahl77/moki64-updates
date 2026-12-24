// Checks the ACPI table reading used by SHUTDOWN: finds the FADT through the XSDT and the sleep type in the DSDT.
#include <cstdint>
#include <cstdio>
#include <cstring>
#define CHECK(x) do{++checks;if(!(x)){++failed;printf("FAIL line %d: %s\n",__LINE__,#x);}}while(0)
static int checks=0,failed=0;
struct HD{uint64_t offset;};struct HDR{HD* response;};
HD hd_resp;HDR hd_req_obj{&hd_resp};
#define hd_req hd_req_obj
uint64_t tsc_per_ms=1;
namespace perf{inline uint64_t ticks(){static uint64_t t=0;return t+=1000;}}
void out(uint16_t,uint8_t){}uint8_t in(uint16_t){return 0;}
#include "../kernel/power.inc"
static uint8_t mem[0x4000];
static void p32(unsigned o,uint32_t v){memcpy(mem+o,&v,4);}
static void p64(unsigned o,uint64_t v){memcpy(mem+o,&v,8);}
int main(){
 hd_resp.offset=reinterpret_cast<uint64_t>(mem);
 // layout: RSDP @0x100 (as a real pointer), XSDT @0x200, FADT @0x300, DSDT @0x500
 uint8_t* rsdp=mem+0x100;memcpy(rsdp,"RSD PTR ",8);rsdp[15]=2;
 p64(0x100+24,0x200);
 memcpy(mem+0x200,"XSDT",4);p32(0x204,36+16);p64(0x200+36,0x700);p64(0x200+44,0x300);   // a decoy first, then the FADT
 memcpy(mem+0x700,"APIC",4);p32(0x704,40);
 memcpy(mem+0x300,"FACP",4);p32(0x304,244);
 p32(0x300+40,0x500);p32(0x300+48,0xB2);mem[0x300+52]=0xA0;p32(0x300+64,0x1804);p32(0x300+68,0);
 p32(0x300+112,1u<<10);mem[0x300+116]=1;p64(0x300+120,0xCF9);mem[0x300+128]=6;
 memcpy(mem+0x500,"DSDT",4);p32(0x504,36+40);
 // ...Name(_S5_, Package(){5,0,0,0}) as AML: 08 5F 53 35 5F 12 06 04 0A 05 0A 00 ...
 const uint8_t aml[]={0x08,'_','S','5','_',0x12,0x07,0x04,0x0A,0x05,0x0A,0x00,0x0A,0x00,0x0A,0x00};
 memcpy(mem+0x500+60,aml,sizeof aml);
 acpi_rsdp=rsdp;
 const uint8_t* f=pwr::find_fadt();
 CHECK(f==mem+0x300);
 uint16_t a=0xffff,b=0xffff;
 CHECK(f&&pwr::find_s5(f,a,b));
 CHECK(a==(5u<<10)&&b==0);
 // RSDT (32-bit) route
 rsdp[15]=0;p32(0x100+16,0x600);memcpy(mem+0x600,"RSDT",4);p32(0x604,36+8);p32(0x600+36,0x700);p32(0x600+40,0x300);
 CHECK(pwr::find_fadt()==mem+0x300);
 // no DSDT sleep object: report failure, never guess
 mem[0x500+60+1]='X';a=0;b=0;CHECK(!pwr::find_s5(f,a,b));
 // garbage pointers are refused
 p64(0x100+24,0x7fffffffffffull);rsdp[15]=2;CHECK(pwr::find_fadt()==nullptr);
 acpi_rsdp=nullptr;CHECK(pwr::find_fadt()==nullptr);
 if(failed){printf("%d of %d checks FAILED\n",failed,checks);return 1;}
 printf("Power table tests passed: %d checks\n",checks);return 0;
}
