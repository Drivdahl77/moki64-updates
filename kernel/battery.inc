// The laptop's battery and the brightness of its screen (0.92.0). Included by main.cpp after power.inc; include/battery.hpp says how it works.
// The battery is only read, never written. Of the screen only one register is changed, the way AMD's own driver does it (dce_panel_cntl.c).
// A computer without these (no such names in its DSDT, no such chip) has neither: then nothing here does anything.
namespace power_watch{
bool started=false,has_battery=false,has_bright=false;
batt::Map map;volatile uint8_t* ec=nullptr;uint64_t screen_regs=0;
batt::Info now;int minutes=-1;unsigned even_mw=0,even_n=0,even_state=0;            // even_mw: the use of the last while
uint64_t sampled=0,polled=0;unsigned key_misses=0,key_events=0;uint8_t last_event=0;
constexpr uint32_t R_CNTL=0x17520,R_PERIOD=0x17528,R_LOCK=0x1752c;
uint32_t s_read(uint32_t r){return *reinterpret_cast<volatile uint32_t*>(screen_regs+r);}
void s_write(uint32_t r,uint32_t v){*reinterpret_cast<volatile uint32_t*>(screen_regs+r)=v;}
uint64_t ms(unsigned n){return (tsc_per_ms?tsc_per_ms:2000000)*uint64_t(n);}
// The chip may change a number while it is read: read until two looks agree.
uint16_t field(batt::Id id){
 if(!map.has[id])return 0;const unsigned byte=map.bit[id]/8,shift=map.bit[id]&7,bits=batt::known[id].bits;uint16_t v=0,last=0;
 for(int i=0;i<5;++i){v=ec[byte];if(bits>8)v=uint16_t(v|(uint16_t(ec[byte+1])<<8));if(i&&v==last)break;last=v;}
 return bits<8?uint16_t((v>>shift)&((1u<<bits)-1)):v;}
void start(){
 if(started)return;started=true;now.minutes=minutes=-1;
 if(const uint8_t* f=pwr::find_fadt()){
  uint64_t d=pwr::u32(f+40);if(pwr::u32(f+4)>=148&&pwr::u64(f+140))d=pwr::u64(f+140);
  if(d&&d<0x100000000ull){
   const uint8_t* t=pwr::table(d);const uint32_t len=pwr::u32(t+4);
   if(pwr::sig(t,"DSDT")&&len>=44&&len<=0x400000&&batt::find(t,len,map)){ec=reinterpret_cast<volatile uint8_t*>(map_mmio(map.phys,map.size));has_battery=ec!=nullptr;}}}
 for(unsigned i=0;i<pci_count&&!has_bright;++i){
  const PciDevice& d=pci_devices[i];if(d.vendor!=0x1002||(d.device!=0x15d8&&d.device!=0x15dd)||d.cls!=3)continue;               // Picasso and Raven: the same screen block
  const uint32_t bar=pci_read(d.bus,d.dev,d.fn,0x24);if((bar&15)||!bar||bar==~0u||!(pci_read(d.bus,d.dev,d.fn,4)&2))continue;
  screen_regs=map_mmio(uint64_t(bar)+0x17000,0x1000);if(!screen_regs)continue;screen_regs-=0x17000;
  has_bright=batt::pulse_ok(s_read(R_CNTL),s_read(R_PERIOD));}
 log(has_battery?"BATTERY: found\n":"BATTERY: none\n");log(has_bright?"BRIGHTNESS: found\n":"BRIGHTNESS: none\n");}
// true: what the gauge shows has changed
bool sample(){
 if(!has_battery)return false;uint16_t raw[batt::ID_COUNT];for(int i=0;i<batt::ID_COUNT;++i)raw[i]=field(batt::Id(i));
 const batt::Info b=batt::decode(raw);const unsigned state=(b.draining?1u:0u)|(b.charging?2u:0u);const unsigned mw=b.watt10*100;
 if(state!=even_state||!b.ok){even_state=state;even_n=0;even_mw=0;}
 if(state&&mw){even_mw=even_n?(even_mw*15+mw)/16:mw;if(even_n<1000)++even_n;}
 const int m=even_n>=3?batt::minutes(b,even_mw):-1;
 const bool changed=b.ok!=now.ok||b.present!=now.present||b.plugged!=now.plugged||b.charging!=now.charging||b.draining!=now.draining||b.percent!=now.percent||m!=minutes;
 now=b;minutes=m;return changed;}
unsigned bright(){return has_bright?batt::pulse_percent(s_read(R_CNTL),s_read(R_PERIOD)):0;}
bool bright_set(unsigned percent){
 if(!has_bright)return false;if(percent<batt::dimmest)percent=batt::dimmest;if(percent>100)percent=100;
 const uint32_t c=s_read(R_CNTL),p=s_read(R_PERIOD);if(!batt::pulse_ok(c,p))return false;
 s_write(R_LOCK,s_read(R_LOCK)|0x80000001u);s_write(R_CNTL,batt::pulse_set(c,p,percent));s_write(R_LOCK,s_read(R_LOCK)&~1u);return true;}
// The keys for brighter and darker are heard by the helper chip, which holds up a flag; then it can be asked what happened (ACPI: _Q11 darker, _Q12 brighter).
// Returns -1, +1 or 0. If it does not answer a few times, it is left alone.
int keys(){
 if(!has_battery||!has_bright||key_misses>=3)return 0;const uint8_t s=in(0x66);if(s==0xff||!(s&0x20))return 0;
 const auto wait=[](uint8_t mask,uint8_t want){const uint64_t t=perf::ticks();while((in(0x66)&mask)!=want)if(perf::ticks()-t>ms(4))return false;return true;};
 if(s&1)return 0;                                                       // an answer for somebody else (the firmware) is waiting
 if(!wait(2,0)){++key_misses;return 0;}out(0x66,0x84);if(!wait(1,1)){++key_misses;return 0;}
 last_event=in(0x62);key_misses=0;if(last_event)++key_events;return last_event==0x11?-1:last_event==0x12?1:0;}
void hours(char* o,unsigned cap,int m){
 char n[12];o[0]=0;const auto cat=[&](const char* s){unsigned k=0;while(o[k])++k;while(*s&&k+1<cap)o[k++]=*s++;o[k]=0;};
 const auto num=[&](unsigned v){unsigned k=11;n[k]=0;do{n[--k]=char('0'+v%10);v/=10;}while(v);cat(n+k);};
 if(m>=60){num(unsigned(m)/60);cat(" h ");}num(unsigned(m)%60);cat(" min");}
}
void cmd_battery(){
 using namespace power_watch;start();
 if(!has_battery){say("THIS COMPUTER SHOWS NO BATTERY THAT MOKI 64 CAN READ.\n");return;}
 sample();const auto& b=now;
 if(!b.ok){say("THE BATTERY GIVES NUMBERS THAT CANNOT BE RIGHT.\n");}
 else if(!b.present)say(b.plugged?"NO BATTERY IN. PLUGGED IN.\n":"NO BATTERY IN.\n");
 else{
  char t[40];const auto dec=[&](unsigned v,unsigned part,unsigned digits){number(v/part);say(".");for(unsigned d=part/10,k=0;k<digits;++k,d/=10)number(v/d%10);};
  say("BATTERY ");number(b.percent);say("%   ");say(b.charging?"CHARGING":b.draining?"IN USE, NOT PLUGGED IN":b.plugged?"PLUGGED IN, NOT CHARGING":"RESTING");
  if(minutes>=0){hours(t,sizeof t,minutes);say(b.charging?"   FULL IN ABOUT ":"   ABOUT ");say(t);if(!b.charging)say(" LEFT");}say("\n");
  say("HOLDS ");dec(b.remain,1000,1);say(" OF ");dec(b.full,1000,1);say(" WATT-HOURS; WHEN NEW ");dec(b.design,1000,1);say(". CHARGED ");number(b.cycles);say(" TIMES.\n");
  dec(b.volt,1000,2);say(" VOLTS");if(b.watt10){say(", ");dec(b.watt10,10,1);say(" WATTS");}say("\n");}
 say("FOR CLAUDE:");for(int i=0;i<batt::ID_COUNT;++i){say(" ");number(field(batt::Id(i)));}
 say("  KEYS ");number(key_events);say(" LAST ");number(last_event);say(" MISSED ");number(key_misses);say(" PORT ");number(in(0x66));say(" ACPI ");{const uint8_t* f=pwr::find_fadt();number(f?pwr::inw_(uint16_t(pwr::u32(f+64)))&1:9);}say("\n");}
void cmd_bright(const char* a){
 using namespace power_watch;start();
 if(!has_bright){say("MOKI 64 CANNOT CHANGE THE BRIGHTNESS OF THIS SCREEN.\n");return;}
 if(a){unsigned v=0;bool ok=a[0]!=0;for(const char* p=a;*p;++p){if(*p=='%'&&!p[1]&&p>a)break;if(*p<'0'||*p>'9'||v>100){ok=false;break;}v=v*10+unsigned(*p-'0');}
  if(!ok||v<batt::dimmest||v>100){say("USE BRIGHT 60, FROM 5 TO 100.\n");return;}
  bright_set(v);gui_bright_keep(v);}
 say("BRIGHTNESS ");number(bright());say("%\n");}
