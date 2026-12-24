// Power (0.29.3): switching the machine off and restarting it on real hardware, through the
// firmware's ACPI tables. QEMU and common virtual machines are tried as well. Nothing here runs
// until the person types SHUTDOWN or REBOOT in the Console.
const uint8_t* acpi_rsdp=nullptr;                       // set at boot once the RSDP has been checked
namespace pwr{
inline void outw_(uint16_t p,uint16_t v){asm volatile("outw %0,%1"::"a"(v),"Nd"(p));}
inline uint16_t inw_(uint16_t p){uint16_t v;asm volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
inline const uint8_t* table(uint64_t phys){return reinterpret_cast<const uint8_t*>(phys+hd_req.response->offset);}
inline uint32_t u32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline uint64_t u64(const uint8_t* p){return uint64_t(u32(p))|(uint64_t(u32(p+4))<<32);}
bool sig(const uint8_t* t,const char* s){for(int i=0;i<4;++i)if(t[i]!=uint8_t(s[i]))return false;return true;}
void wait_ms(unsigned ms){const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,s=perf::ticks();while(perf::ticks()-s<per*ms)asm volatile("pause");}
// the FADT ("FACP"), or null
const uint8_t* find_fadt(){
 if(!acpi_rsdp||!hd_req.response)return nullptr;
 const bool x=acpi_rsdp[15]>=2;
 const uint64_t root=x?u64(acpi_rsdp+24):u32(acpi_rsdp+16);
 if(!root||root>0x100000000000ull)return nullptr;
 const uint8_t* r=table(root);
 const uint32_t len=u32(r+4);
 if(len<36||len>0x10000)return nullptr;
 const unsigned w=x?8:4;
 for(uint32_t o=36;o+w<=len;o+=w){
  const uint64_t a=x?u64(r+o):u32(r+o);
  if(!a||a>0x100000000000ull)continue;
  const uint8_t* t=table(a);
  if(sig(t,"FACP")&&u32(t+4)>=116&&u32(t+4)<0x1000)return t;
 }
 return nullptr;
}
// SLP_TYP values for sleep state S5 ("soft off") out of the DSDT's _S5_ object
bool find_s5(const uint8_t* fadt,uint16_t& a,uint16_t& b){
 uint64_t d=u32(fadt+40);
 if(u32(fadt+4)>=148&&u64(fadt+140))d=u64(fadt+140);
 if(!d||d>0x100000000000ull)return false;
 const uint8_t* t=table(d);const uint32_t len=u32(t+4);
 if(!sig(t,"DSDT")||len<44||len>0x400000)return false;
 for(uint32_t i=36;i+8<len;++i){
  if(t[i]!='_'||t[i+1]!='S'||t[i+2]!='5'||t[i+3]!='_'||t[i+4]!=0x12)continue;
  const uint8_t* p=t+i+5;
  p+=((*p&0xC0)>>6)+2;                                   // skip package length and element count
  if(*p==0x0A)++p;a=uint16_t(*p)<<10;++p;
  if(*p==0x0A)++p;b=uint16_t(*p)<<10;
  return true;
 }
 return false;
}
}
// Does not return when it works. Returns when nothing switched the machine off.
void power_off(){
 using namespace pwr;
 asm volatile("cli");
 const uint8_t* f=find_fadt();
 uint16_t a=0,b=0;
 if(f&&find_s5(f,a,b)){
  const uint16_t pm1a=uint16_t(u32(f+64)),pm1b=uint16_t(u32(f+68)),smi=uint16_t(u32(f+48));
  if(pm1a){
   if(!(inw_(pm1a)&1)&&smi&&f[52]){                      // ACPI not switched on yet: ask the firmware
    out(smi,f[52]);
    for(unsigned i=0;i<3000&&!(inw_(pm1a)&1);++i)wait_ms(1);
   }
   outw_(pm1a,uint16_t(a|(1u<<13)));
   if(pm1b)outw_(pm1b,uint16_t(b|(1u<<13)));
   wait_ms(2000);
  }
 }
 outw_(0x604,0x2000);outw_(0xB004,0x2000);outw_(0x4004,0x3400);     // QEMU, Bochs, VirtualBox
 asm volatile("sti");
}
// Does not return when it works.
void power_reboot(){
 using namespace pwr;
 asm volatile("cli");
 const uint8_t* f=find_fadt();
 if(f&&u32(f+4)>=129&&(u32(f+112)&(1u<<10))){           // the firmware's own reset register
  const uint8_t space=f[116];const uint64_t addr=u64(f+120);const uint8_t val=f[128];
  if(space==1&&addr<0x10000)out(uint16_t(addr),val);
  else if(space==0&&addr&&addr<0x100000000000ull)*const_cast<volatile uint8_t*>(table(addr))=val;
  wait_ms(500);
 }
 out(0xCF9,0x02);out(0xCF9,0x06);                       // PCI reset
 wait_ms(200);
 for(unsigned i=0;i<100000&&(in(0x64)&2);++i)asm volatile("pause");
 out(0x64,0xFE);                                        // keyboard controller reset line
 wait_ms(200);
 struct{uint16_t limit;uint64_t base;}__attribute__((packed)) empty={0,0};   // last resort: break the CPU on purpose
 asm volatile("lidt %0; int3"::"m"(empty));
 asm volatile("sti");
}
