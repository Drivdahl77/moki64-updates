#pragma once
#include <stdint.h>
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
// The battery gauge and the screen's brightness (0.92.0): the parts without hardware, so that tests/battery.cpp can check them against the tables and
// numbers of Joe's laptop (Lenovo IdeaPad L340, tools/laptop-look.sh). kernel/battery.inc reads and writes the real thing.
//
// The laptop's helper chip (the embedded controller) keeps the battery's numbers in a piece of memory. Where that is, and which byte is what, stands in the
// firmware's own table (DSDT): OperationRegion(ERAX, SystemMemory, 0xFF000400, 0xFF) and a Field with names. We look the names up there, so a firmware
// update that moves something does no harm, and a computer without these names simply has no gauge. Nothing of the table's program code is run.
namespace batt{
enum Id{STATE,REMAIN,VOLT,DESIGN_VOLT,DESIGN,FULL,CURRENT,PRESENT,CHARGER,CYCLES,ID_COUNT};
struct Known{char name[5];uint8_t bits;bool must;};
inline constexpr Known known[ID_COUNT]={{"B1ST",8,true},{"B1RC",16,true},{"B1FV",16,true},{"B1DV",16,false},{"B1DC",16,true},{"B1FC",16,true},{"B1AC",16,true},{"BA1P",1,true},{"ADPT",1,true},{"B1CT",16,false}};
struct Map{uint64_t phys;uint32_t size;uint16_t bit[ID_COUNT];bool has[ID_COUNT];};
// AML's package length: how many bytes it takes itself (0: past the end), and its value
inline unsigned package_length(const uint8_t* t,uint32_t at,uint32_t end,uint32_t& v){
 if(at>=end)return 0;const unsigned more=t[at]>>6;if(at+more>=end)return 0;if(!more){v=t[at]&63;return 1;}
 v=t[at]&15;for(unsigned i=0;i<more;++i)v|=uint32_t(t[at+1+i])<<(4+8*i);return more+1;}
inline bool name_char(uint8_t c){return(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_';}
inline bool number(const uint8_t* t,uint32_t& at,uint32_t end,uint64_t& v){
 if(at>=end)return false;const uint8_t op=t[at++];if(op<2){v=op;return true;}
 const unsigned n=op==0x0a?1:op==0x0b?2:op==0x0c?4:op==0x0e?8:0;if(!n||at+n>end)return false;v=0;for(unsigned i=0;i<n;++i)v|=uint64_t(t[at+i])<<(8*i);at+=n;return true;}
inline bool region(const uint8_t* t,uint32_t end,const uint8_t* name,uint64_t& phys,uint64_t& size){
 for(uint32_t i=36;i+8<end;++i){
  if(t[i]!=0x5b||t[i+1]!=0x80||t[i+2]!=name[0]||t[i+3]!=name[1]||t[i+4]!=name[2]||t[i+5]!=name[3]||t[i+6]!=0)continue;   // 0: ordinary memory
  uint32_t at=i+7;if(number(t,at,end,phys)&&number(t,at,end,size))return true;}
 return false;}
// t: the whole DSDT, n bytes
inline bool find(const uint8_t* t,uint32_t n,Map& m){
 for(uint32_t i=36;i+12<n;++i){
  if(t[i]!=0x5b||t[i+1]!=0x81)continue;                                 // DefField
  uint32_t len=0;const unsigned k=package_length(t,i+2,n,len);if(!k||len<6||i+2+len>n)continue;
  const uint32_t end=i+2+len;uint32_t at=i+2+k;const uint8_t* name=t+at;if(at+5>end||!name_char(name[0])||!name_char(name[1])||!name_char(name[2])||!name_char(name[3]))continue;
  at+=5;                                                                // the region's name and the flags
  Map r{};uint32_t bit=0;bool good=true;
  while(at<end&&good){
   uint32_t bits=0;const uint8_t c=t[at];
   if(c==0){const unsigned q=package_length(t,at+1,end,bits);if(!q)good=false;at+=1+q;bit+=bits;}
   else if(c==1)at+=3;else if(c==3)at+=4;
   else if(name_char(c)&&at+4<end){
    const uint8_t* f=t+at;const unsigned q=package_length(t,at+4,end,bits);if(!q){good=false;break;}at+=4+q;
    for(int d=0;d<ID_COUNT;++d)if(f[0]==known[d].name[0]&&f[1]==known[d].name[1]&&f[2]==known[d].name[2]&&f[3]==known[d].name[3]&&bits==known[d].bits&&(bits==1||!(bit&7))&&bit<0x8000){r.bit[d]=uint16_t(bit);r.has[d]=true;}
    bit+=bits;}
   else good=false;
   if(bit>0x100000)good=false;}
  if(!good)continue;for(int d=0;d<ID_COUNT;++d)if(known[d].must&&!r.has[d])good=false;if(!good)continue;
  uint64_t phys=0,size=0;if(!region(t,n,name,phys,size)||size<16||size>0x1000||phys<0xfe000000ull||phys+size>0x100000000ull)continue;   // the firmware's corner of memory, nothing else
  for(int d=0;d<ID_COUNT;++d)if(r.has[d]&&(uint64_t(r.bit[d])+known[d].bits+7)/8>size)good=false;if(!good)continue;
  r.phys=phys;r.size=uint32_t(size);m=r;return true;}
 return false;}

struct Info{bool ok,present,plugged,charging,draining;unsigned percent,remain,full,design,volt,watt10,cycles;int minutes;};   // mWh, mV, tenths of a watt; minutes left or until full, -1: not known
// raw: what the chip says, by Id. What cannot be true gives ok=false.
inline Info decode(const uint16_t (&raw)[ID_COUNT]){
 Info b{};b.minutes=-1;b.present=raw[PRESENT]&1;b.plugged=raw[CHARGER]&1;if(!b.present){b.ok=true;return b;}
 b.remain=raw[REMAIN]*10u;b.full=raw[FULL]*10u;b.design=raw[DESIGN]*10u;b.volt=raw[VOLT];b.cycles=raw[CYCLES];
 if(b.full<1000||b.full==655350||b.remain>b.full+b.full/4||b.volt<3000||b.volt>30000)return b;
 b.percent=b.remain>=b.full?100:unsigned(uint64_t(b.remain)*100/b.full);
 b.draining=raw[STATE]&1;b.charging=(raw[STATE]&3)==2;
 unsigned ma=raw[CURRENT];if(b.draining)ma=ma?(~ma&0x7fff):0;else if(ma&0x8000)ma=0;                              // as the laptop's own table works it out (_BST)
 const unsigned mw=unsigned(uint64_t(ma)*b.volt/1000);if(mw<200000)b.watt10=(mw+50)/100;
 b.ok=true;return b;}
// mw: the use of the last while, evened out
inline int minutes(const Info& b,unsigned mw){
 if(!b.ok||!b.present||mw<300||(!b.draining&&!b.charging))return -1;const unsigned left=b.draining?b.remain:b.full>b.remain?b.full-b.remain:0;
 const uint64_t m=uint64_t(left)*60/mw;return m>5999?-1:int(m);}

// ---- brightness: the pulse generator behind the screen in AMD's Raven and Picasso chips -----------------------------------------------------
// The lit part of each pulse (BL_PWM_CNTL, 16 bits) counts in the same units as the pulse's length (BL_PWM_PERIOD_CNTL), moved up to 16 bits.
inline unsigned pulse_full(uint32_t period){unsigned n=(period>>16)&15;if(!n)n=16;const unsigned p=period&0xffff&((1u<<n)-1);return p<<(16-n);}
inline bool pulse_ok(uint32_t cntl,uint32_t period){const unsigned f=pulse_full(period);return cntl!=~0u&&period!=~0u&&(cntl>>31)&&f>=0x400&&(cntl&0xffff)<=f&&(cntl&0xffff)>1;}
inline unsigned pulse_percent(uint32_t cntl,uint32_t period){const unsigned f=pulse_full(period);return f?((cntl&0xffff)*100+f/2)/f:0;}
inline uint32_t pulse_set(uint32_t cntl,uint32_t period,unsigned percent){return(cntl&0xffff0000u)|((pulse_full(period)*percent+50)/100);}
constexpr unsigned dimmest=5;
}
#pragma GCC diagnostic pop
