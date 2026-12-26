// battery.hpp against Joe's laptop: tests/fixtures/laptop/dsdt.bin (only the battery's piece of its DSDT) and the numbers from tools/laptop-look.sh (2026-12-26)
#include "battery.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iterator>
#include <vector>
static int checks;
#define CHECK(x) do{++checks;if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);return 1;}}while(0)
int main(int c,char** v){
 std::ifstream f(c>1?v[1]:"tests/fixtures/laptop/dsdt.bin",std::ios::binary);std::vector<uint8_t> t{std::istreambuf_iterator<char>(f),{}};CHECK(t.size()>300);
 using namespace batt;Map m{};CHECK(find(t.data(),uint32_t(t.size()),m));CHECK(m.phys==0xff000400&&m.size==0xff);
 // the places as the ACPI disassembler gives them
 CHECK(m.bit[STATE]==0xc1*8&&m.bit[REMAIN]==0xc2*8&&m.bit[VOLT]==0xc6*8&&m.bit[DESIGN_VOLT]==0xc8*8&&m.bit[DESIGN]==0xca*8&&m.bit[FULL]==0xcc*8);
 CHECK(m.bit[CURRENT]==0xd2*8&&m.bit[CHARGER]==0xa3*8+7&&m.bit[PRESENT]==0xbe*8&&m.bit[CYCLES]==0xee*8);
 {uint16_t r[ID_COUNT]={0,3215,12622,11250,3600,3338,0,1,1,43};Info b=decode(r);CHECK(b.ok&&b.present&&b.plugged&&!b.charging&&!b.draining&&b.percent==96&&b.remain==32150&&b.full==33380&&b.design==36000&&b.volt==12622&&b.cycles==43&&b.watt10==0);CHECK(minutes(b,9000)==-1);
  r[STATE]=1;r[CHARGER]=0;r[CURRENT]=uint16_t(~800);b=decode(r);CHECK(b.ok&&b.draining&&!b.plugged&&b.watt10==101);CHECK(minutes(b,10000)==192);r[CURRENT]=0;CHECK(decode(r).watt10==0);CHECK(minutes(decode(r),0)==-1);
  r[STATE]=2;r[CHARGER]=1;r[CURRENT]=2000;r[REMAIN]=1000;b=decode(r);CHECK(b.charging&&b.percent==29&&b.watt10==252);CHECK(minutes(b,25000)==56);
  r[PRESENT]=0;CHECK(decode(r).ok&&!decode(r).present);r[PRESENT]=1;for(int i=0;i<PRESENT;++i)r[i]=0xffff;CHECK(!decode(r).ok);for(int i=0;i<PRESENT;++i)r[i]=0;CHECK(!decode(r).ok);}
 // brightness as Linux set it
 {const uint32_t p=0x000c0ee1;const struct{unsigned of255;uint32_t reg;}s[]={{255,0xc000ee10},{217,0xc000ca95},{153,0xc0008ed5},{76,0xc00046f3},{25,0xc0001756}};
  for(auto& q:s){CHECK(pulse_ok(q.reg,p));CHECK(abs(int(pulse_percent(q.reg,p))-int((q.of255*100+127)/255))<=0);}
  CHECK(pulse_set(0xc0001756,p,100)==0xc000ee10);CHECK(abs(int(pulse_set(0xc000ee10,p,60)-0xc0008ed5))<=16);for(unsigned i=1;i<=100;++i)CHECK(pulse_percent(pulse_set(0xc000ee10,p,i),p)==i);
  CHECK(!pulse_ok(0x4000ee10,p));CHECK(!pulse_ok(0xffffffff,0xffffffff));CHECK(!pulse_ok(0,0));CHECK(!pulse_ok(0xc000ffff,p));CHECK(!pulse_ok(0xc0000000,p));}
 // damaged and cut tables: anything but a crash or a place outside the firmware's corner (run with the sanitizers)
 srand(5);for(int i=0;i<4000;++i){std::vector<uint8_t> d(t);const int k=rand()%20;for(int j=0;j<k;++j)d[size_t(rand())%d.size()]=uint8_t(rand());if(rand()%2){for(int j=0;j<6;++j)d[36+size_t(rand())%(d.size()-40)]=uint8_t(rand());}
  if(rand()%3==0)d.resize(40+size_t(rand())%(d.size()-40));d.shrink_to_fit();Map q{};if(find(d.data(),uint32_t(d.size()),q)){CHECK(q.phys>=0xfe000000ull&&q.phys+q.size<=0x100000000ull);for(int j=0;j<ID_COUNT;++j)if(q.has[j])CHECK(int(q.bit[j]+known[j].bits+7)/8<=int(q.size));}}
 printf("battery: %d checks PASS\n",checks);}
