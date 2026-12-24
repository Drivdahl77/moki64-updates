// Host test for include/rtw8821c.hpp (Wi-Fi chip power-on) against a simulated chip.
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include "rtw8821c.hpp"
#include "rtw8821c_tables.inc"
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
using namespace rtw8821c;
struct Sim{
 uint8_t efuse[512]{};bool efuse_dead=false;uint64_t wlog=1469598103934665603ull;
 uint8_t reg[0x3000]{};bool deaf=false;uint64_t delays=0;
 std::vector<uint8_t> arena=std::vector<uint8_t>(1<<20);uint32_t pages_used=0;
 bool bad_checksum=false,no_dma=false,no_start=false;uint8_t txbuf[8192]{};
 std::vector<std::vector<uint8_t>> sections;std::vector<uint32_t> dsts;int rounds=0;uint32_t chunk_len[64]{};unsigned chunks=0;
 static constexpr uint32_t ARENA=0x10000000u;
 uint32_t rf[256]{};uint32_t hw_wp=0;unsigned delivered=0;
 struct Pending{std::vector<uint8_t> frame;unsigned channel;bool done;};std::vector<Pending> pending;
 void inject(const std::vector<uint8_t>& f,unsigned ch){pending.push_back({f,ch,false});}
 void deliver(){
  const unsigned ch=rf[0x18]&0xff;unsigned given=0;
  for(auto& p:pending){
   if(p.done||p.channel!=ch)continue;
   if(given++>=1)break;                                 // the air delivers one frame at a time
   const uint32_t bd=read32(0x338)-ARENA;const uint8_t* e=arena.data()+bd+(hw_wp%64)*8;
   const uint32_t dma=uint32_t(e[4]|e[5]<<8|e[6]<<16|(uint32_t)e[7]<<24)-ARENA;
   uint8_t* b=arena.data()+dma;
   const uint32_t len=uint32_t(p.frame.size());
   memset(b,0,24+32);
   b[0]=uint8_t(len);b[1]=uint8_t(len>>8&0x3f);b[2]=4;b[3]=0;       // pkt_len, drv_info_size=4 (32 bytes), shift 0
   memcpy(b+24+32,p.frame.data(),len);
   p.done=true;++delivered;++hw_wp;
   reg[0x3b6]=uint8_t(hw_wp);reg[0x3b7]=uint8_t((hw_wp>>8)&0xf);
  }
 }
 void* page(uint64_t& phys){phys=ARENA+uint64_t(pages_used)*4096;return arena.data()+4096*pages_used++;}
 Sim(){reg[CR]=CR_WHEN_OFF;}
 uint8_t read8(uint32_t o){
  if(deaf&&(o==0x06||o==0x05))return o==0x06?0x00:0x01;      // never gets ready
  return reg[o];
 }
 uint16_t read16(uint32_t o){return uint16_t(reg[o]|reg[o+1]<<8);}
 uint32_t read32(uint32_t o){
  if(o>=0x2800&&o<0x2c00&&!(o&3))return rf[(o-0x2800)>>2];
  return uint32_t(reg[o]|reg[o+1]<<8|reg[o+2]<<16|(uint32_t)reg[o+3]<<24);}
 void bcn_go(){
  if(no_dma)return;
  const uint32_t desc=read32(0x308)-ARENA;const uint8_t* b=arena.data()+desc;
  const uint32_t d0=uint32_t(b[4]|b[5]<<8|b[6]<<16|(uint32_t)b[7]<<24)-ARENA,len=uint32_t(b[8]|b[9]<<8);
  memcpy(txbuf,arena.data()+d0,48+len);
  reg[0x205]|=0x80;                                         // BCN_VALID
 }
 void ddma(){
  const uint32_t sa=read32(0x1200),da=read32(0x1204),ctl=read32(0x1208),len=ctl&0x3ffff;
  const bool first=!(ctl&(1u<<24));
  if(first){sections.emplace_back();dsts.push_back(da);}
  const uint32_t off=sa-0x18780000u;
  sections.back().insert(sections.back().end(),txbuf+off,txbuf+off+len);chunk_len[chunks++&63]=len;
  uint32_t c=ctl&~(1u<<31);if(bad_checksum)c|=1u<<27;else c&=~(1u<<27);
  write32_raw(0x1208,c);
 }
 void write32_raw(uint32_t o,uint32_t v){for(int i=0;i<4;++i)reg[o+i]=uint8_t(v>>(8*i));}
 void write8(uint32_t o,uint8_t v){
  wlog=(wlog^(o*257u+v))*1099511628211ull;
  reg[o]=v;
  if(o==0x33&&!(v&0x80)&&!efuse_dead){const uint32_t a=(uint32_t(reg[0x31])|uint32_t(reg[0x32])<<8)>>0;const uint32_t addr=(a>>0)&0x3ffu;reg[0x30]=efuse[addr&511];reg[0x33]|=0x80;}   // byte 0x30 = data
  if(o==0x208)reg[o]=uint8_t(v&~1);                           // auto LLT finishes at once
  if(o==0x205)reg[o]=uint8_t(v&~0x80);                       // BCN_VALID: write 1 clears
  if(o==0x03&&(v&4)&&(reg[0x81]&0x40)&&!no_start)reg[0x81]|=0x80;   // CPU started: INIT_RDY
  if(o==0x383&&(v&0x10))bcn_go();
  if(o==0x1208+3&&(v&0x80)){ddma();}
  if(o==0x75)reg[0x06]=uint8_t((reg[0x06]&~2)|((v&1)?2:0));    // ready bit follows
  if(o==0x05&&(v&1)){reg[0x05]=uint8_t(reg[0x05]&~1);}          // self-clearing power-on bit
  if(o==0x05&&(v&2)){reg[0x05]=uint8_t(reg[0x05]&~2);}          // self-clearing power-off bit
  if(o==0x20)reg[CR]=(v&8)?0x00:CR_WHEN_OFF;
 }
 void write16(uint32_t o,uint16_t v){write8(o,uint8_t(v));write8(o+1,uint8_t(v>>8));}
 void write32(uint32_t o,uint32_t v){
  if(o==0xc90)rf[(v>>20)&0xff]=v&0xfffff;
  for(int i=0;i<4;++i)write8(o+i,uint8_t(v>>(8*i)));}
 void delay_us(uint32_t){++delays;if(!pending.empty())deliver();}
};
int main(){
 { // a chip that is off
  Sim s;Chip<Sim> c;c.bus=&s;
  CHECK(c.power_on());CHECK(c.powered);CHECK(!c.was_on);CHECK(c.cr_before==CR_WHEN_OFF);
  CHECK(s.reg[CR]==0x00);
  CHECK((s.reg[0x75]&1)==0);CHECK((s.reg[0x74]&0x20)!=0);CHECK((s.reg[0x62]&0xe0)==0xe0);CHECK((s.reg[0x61]&0xe0)==0);
  CHECK((s.reg[0x04]&0x08)==0);                              // WOWL toggle not left set
  CHECK((s.reg[0x03]&0xd8)==0xd8);                           // system functions enabled
  CHECK((s.reg[0x1103]&0x0f)==0x0c);
  CHECK((s.reg[0x75]&1)==0);
  CHECK((s.reg[0x1c])==0);                                   // RSV_CTRL cleared
  CHECK((s.reg[0x75-0]&1)==0);
  CHECK((s.read32(HCI_OPT_CTRL)&(1u<<8))==0);                // same bit as 0x75 bit 0: set by pre-config, cleared by the power-on table (as in Realtek's driver)
  CHECK((s.read32(PAD_CTRL1)&((1u<<29)|(1u<<28)))==((1u<<29)|(1u<<28)));
 }
 { // already on: powered off, then on again
  Sim s;s.reg[CR]=0x00;s.reg[0x20]=0x08;Chip<Sim> c;c.bus=&s;
  CHECK(c.power_on());CHECK(c.was_on);CHECK(s.reg[CR]==0x00);
 }
 { // a chip that never answers: fail cleanly, never hang
  Sim s;s.deaf=true;Chip<Sim> c;c.bus=&s;
  CHECK(!c.power_on());CHECK(!c.powered);CHECK(c.error!=nullptr);CHECK(c.failed_offset==0x06);
  CHECK(s.delays>=20000);CHECK((s.reg[0x04]&0x08)==0);
 }
 { // power off from on
  Sim s;s.reg[CR]=0x00;s.reg[0x20]=0x08;Chip<Sim> c;c.bus=&s;
  CHECK(c.power_switch(false));CHECK(s.reg[CR]==CR_WHEN_OFF);
  CHECK(!c.power_switch(false));
 }

 { // firmware loading
  auto make=[&](uint32_t dm,uint32_t im,bool bad_size=false){
   std::vector<uint8_t> f(64+dm+8+im+8+(bad_size?3:0));
   for(size_t i=0;i<f.size();++i)f[i]=uint8_t(i*7+3);
   f[24]=0;                                                  // no EMEM
   auto w=[&](int o,uint32_t v){for(int i=0;i<4;++i)f[o+i]=uint8_t(v>>(8*i));};
   w(32,0x80200000u);w(36,dm);w(48,im);w(52,0);w(56,0);w(60,0x80030000u);
   return f;
  };
  const auto fw=make(1000,5000);
  { Sim s;Chip<Sim> c;c.bus=&s;CHECK(c.power_on());
    CHECK(c.load_firmware(fw.data(),uint32_t(fw.size())));
    CHECK(s.sections.size()==2);
    CHECK(s.dsts[0]==0x200000u&&s.dsts[1]==0x30000u);
    CHECK(s.sections[0].size()==1008&&s.sections[1].size()==5008);
    CHECK(memcmp(s.sections[0].data(),fw.data()+64,1008)==0);
    CHECK(memcmp(s.sections[1].data(),fw.data()+64+1008,5008)==0);
    for(unsigned i=0;i<s.chunks;++i)CHECK(s.chunk_len[i]<=0x800);
    CHECK(s.chunks==1+3+0+0||s.chunks==1+3);                 // 1008 -> 1 piece, 5008 -> 3 pieces
    CHECK((s.reg[0x80]&0x78)==0x78);                         // imem/dmem download + checksum ok
    CHECK(s.read32(0x308)>=0x10000000u);                     // ring address written
    CHECK(std::string(c.step)=="FIRMWARE RUNNING");
    // the 48-byte descriptor in front of the last piece is right
    const uint8_t* d=s.txbuf;CHECK((d[0]|d[1]<<8)==5008-2*0x800);CHECK(d[2]==48);CHECK((d[4+1])==16);
    uint16_t x=0;for(int i=0;i<32;i+=2)x^=uint16_t(d[i]|d[i+1]<<8);CHECK(x==0xffff);   // checksum makes the xor all ones
    CHECK(s.reg[0x100]==0x00);                               // CR restored
  }
  { Sim s;Chip<Sim> c;c.bus=&s;CHECK(c.power_on());const auto bad=make(1000,5000,true);
    CHECK(!c.load_firmware(bad.data(),uint32_t(bad.size())));CHECK(s.sections.empty()); }
  { Sim s;Chip<Sim> c;c.bus=&s;CHECK(!c.load_firmware(fw.data(),uint32_t(fw.size()))); }      // not powered
  { Sim s;Chip<Sim> c;c.bus=&s;CHECK(c.power_on());CHECK(!c.load_firmware(nullptr,0));CHECK(c.error!=nullptr); }
  { Sim s;s.bad_checksum=true;Chip<Sim> c;c.bus=&s;CHECK(c.power_on());CHECK(!c.load_firmware(fw.data(),uint32_t(fw.size())));CHECK(std::string(c.error)=="FIRMWARE CHECKSUM WRONG");CHECK(s.read8(0x80)==s.reg[0x80]); }
  { Sim s;s.no_dma=true;Chip<Sim> c;c.bus=&s;CHECK(c.power_on());CHECK(!c.load_firmware(fw.data(),uint32_t(fw.size())));CHECK(c.error!=nullptr); }
  { Sim s;s.no_start=true;Chip<Sim> c;c.bus=&s;CHECK(c.power_on());CHECK(!c.load_firmware(fw.data(),uint32_t(fw.size())));CHECK(std::string(c.error)=="THE FIRMWARE DID NOT START"); }
 }

 { // efuse: encode a logical map the way the chip stores it, then read it back through the register protocol
  Sim s;Chip<Sim> c;c.bus=&s;
  uint8_t logical[512];memset(logical,0xff,sizeof logical);
  logical[0]=0x29;logical[1]=0x81;                          // id 0x8129
  logical[0xb8]=0x20;logical[0xb9]=0x1c;logical[0xca]=0x25; // plan, xtal, rfe (with bit 5 set: masked out)
  const uint8_t mac[6]={0x02,0x11,0x22,0x33,0x44,0x55};for(int i=0;i<6;++i)logical[0xd0+i]=mac[i];
  unsigned p=0;
  for(unsigned blk=0;blk<64;++blk){
   unsigned en=0xf;bool any=false;
   for(unsigned w=0;w<4;++w){const unsigned li=blk*8+w*2;if(logical[li]!=0xff||logical[li+1]!=0xff){en&=~(1u<<w);any=true;}}
   if(!any)continue;
   if(blk<16)s.efuse[p++]=uint8_t((blk<<4)|en);
   else{s.efuse[p++]=uint8_t(((blk&7)<<5)|0x0f);s.efuse[p++]=uint8_t(((blk>>3)<<4)|en);}
   for(unsigned w=0;w<4;++w)if(!(en&(1u<<w))){s.efuse[p++]=logical[blk*8+w*2];s.efuse[p++]=logical[blk*8+w*2+1];}
  }
  while(p<512)s.efuse[p++]=0xff;
  CHECK(c.power_on());
  CHECK(c.read_efuse());CHECK(c.efuse_ok);
  CHECK(c.rtl_id()==0x8129);CHECK(memcmp(c.mac_addr(),mac,6)==0);CHECK(c.rfe_option()==5);CHECK(c.xtal_k()==0x1c);CHECK(c.channel_plan()==0x20);
  CHECK(memcmp(c.log_map,logical,512)==0);
  CHECK(s.reg[0xcf]==0x00);                                  // access switched off again
 }
 { Sim s;Chip<Sim> c;c.bus=&s;CHECK(!c.read_efuse()); }       // not powered
 { Sim s;Chip<Sim> c;c.bus=&s;CHECK(c.power_on());s.efuse_dead=true;CHECK(!c.read_efuse());CHECK(std::string(c.error)=="THE EFUSE DID NOT ANSWER"); }
 { // an empty (all 0xff) efuse is fine: map stays all ones
  Sim s;for(auto& b:s.efuse)b=0xff;Chip<Sim> c;c.bus=&s;CHECK(c.power_on());CHECK(c.read_efuse());CHECK(c.rtl_id()==0xffff);
 }

 { // radio tables: the walk picks exactly one branch of every block (counts computed independently in Python)
  Sim s;Chip<Sim> c;c.bus=&s;
  c.tables.mac={rtw8821c_mac,276};c.tables.bb={rtw8821c_bb,3360};c.tables.agc={rtw8821c_agc,2400};c.tables.rf_a={rtw8821c_rf_a,5424};
  c.set_conditions(0x00,1);
  CHECK(c.load_radio(0x2d));
  CHECK(c.tbl_applied==138+1669+386+586);
  CHECK(s.read32(0x800)==0x9020d010u);CHECK(s.read32(0x804)==0x80018180u);
  CHECK(s.read32(0x80c)==0x13d10011u);CHECK(s.read32(0xc04)==0x03050020u);
  CHECK(s.read32(0x808)==0x34028211u);                        // table value, then both receiver enables (bits 29:28) set at the end (0.39.7)
  CHECK(s.read32(0x24)>>25==0x2d);                            // crystal setting
  CHECK(std::string(c.step)=="RADIO TABLES LOADED");
 }
 { // other boards of the family: the rfe=4/5 branches are chosen instead, so the chip ends up configured differently
  auto sum=[&](uint8_t rfe){Sim s;Chip<Sim> c;c.bus=&s;c.tables.mac={rtw8821c_mac,276};c.tables.bb={rtw8821c_bb,3360};c.tables.agc={rtw8821c_agc,2400};c.tables.rf_a={rtw8821c_rf_a,5424};
   c.set_conditions(rfe,1);CHECK(c.load_radio(0));return s.wlog;};
  CHECK(sum(0x00)!=sum(0x04|0x20));CHECK(sum(0x00)==sum(0x00));
 }
 { Sim s;Chip<Sim> c;c.bus=&s;CHECK(!c.load_radio(0));CHECK(c.error!=nullptr); }          // no tables
 { // queues
  Sim s;Chip<Sim> c;c.bus=&s;c.tables.rqpn={rqpn_table_8821c,30};c.tables.page={page_table_8821c,12};
  CHECK(c.init_queues());
  CHECK(c.rsvd_boundary==512-52);
  CHECK(c.txdma_map[0]==2&&c.txdma_map[1]==2&&c.txdma_map[2]==1&&c.txdma_map[3]==1&&c.txdma_map[4]==0&&c.txdma_map[5]==3);
  CHECK(s.read16(0x10c)==uint16_t((3<<14)|(0<<12)|(1<<10)|(1<<8)|(2<<6)|(2<<4)));
  CHECK(s.read16(0x424)==460);CHECK(s.read32(0x11c)==16384-256-1);
  CHECK(unsigned(c.pg_hq+c.pg_lq+c.pg_nq+c.pg_exq+c.pubq)<=460);
 }

 { // Stage 3: listening
  auto beacon=[&](const char* ssid,uint8_t last,uint8_t ds,bool priv,bool rsn){
   std::vector<uint8_t> f(24,0);f[0]=0x80;for(int i=0;i<6;++i)f[4+i]=0xff;f[16]=0x02;f[17]=0x11;f[18]=0x22;f[19]=0x33;f[20]=0x44;f[21]=last;
   for(int i=0;i<8;++i){f.push_back(0);}
   f.push_back(0x64);f.push_back(0);f.push_back(priv?0x11:0x01);f.push_back(0);
   f.push_back(0);f.push_back(uint8_t(strlen(ssid)));for(const char* q=ssid;*q;++q)f.push_back(uint8_t(*q));
   f.push_back(3);f.push_back(1);f.push_back(ds);
   if(rsn){f.push_back(48);f.push_back(4);for(int i=0;i<4;++i)f.push_back(1);}
   return f;};
  { Beacon b;auto f=beacon("MyNet",7,6,true,true);CHECK(parse_beacon(f.data(),f.size(),b));CHECK(std::string(b.ssid)=="MyNet");CHECK(b.channel==6);CHECK(b.wpa2&&b.privacy&&!b.wpa);CHECK(b.bssid[5]==7);
    auto o=beacon("Cafe",8,11,false,false);CHECK(parse_beacon(o.data(),o.size(),b));CHECK(!b.privacy&&!b.wpa2);
    auto g=beacon("A\x01Z",9,1,false,false);CHECK(parse_beacon(g.data(),g.size(),b));CHECK(std::string(b.ssid)=="A?Z");
    auto sh=beacon("X",1,1,false,false);sh.resize(30);CHECK(!parse_beacon(sh.data(),sh.size(),b));
    auto data=beacon("X",1,1,false,false);data[0]=0x08;CHECK(!parse_beacon(data.data(),data.size(),b));
    auto trunc=beacon("LongName",1,1,false,false);trunc.resize(trunc.size()-2);CHECK(parse_beacon(trunc.data(),trunc.size(),b));CHECK(b.channel==0);CHECK(std::string(b.ssid)=="LongName");   // cut inside the later elements: SSID still read
  }
  Sim s;Chip<Sim> c;c.bus=&s;
  c.tables.mac={rtw8821c_mac,276};c.tables.bb={rtw8821c_bb,3360};c.tables.agc={rtw8821c_agc,2400};c.tables.rf_a={rtw8821c_rf_a,5424};
  c.set_conditions(0x00,1);CHECK(c.load_radio(0x2d));
  CHECK(c.rf18_tracked!=0);CHECK(c.rf18_tracked==s.rf[0x18]);
  const uint32_t before18=s.rf[0x18];
  CHECK(c.setup_rx());CHECK(c.configure_rx());
  CHECK(s.read32(0x338)>=0x10000000u);CHECK(s.read16(0x382)==64);CHECK(s.read8(0x383)==0x00);
  CHECK((s.read32(0x608)&0x1000003fu)==0x1000003fu);CHECK((s.read32(0x608)&0x1c0)==0);
  CHECK(s.read16(0x6a0)==0xffff&&s.read16(0x6a2)==0&&s.read16(0x6a4)==0);CHECK(s.reg[0x60f]==4);
  CHECK(c.set_channel(6));CHECK(c.rf_direct_ok);
  CHECK((s.rf[0x18]&0xff)==6);CHECK(((s.rf[0x18]>>10)&3)==3);CHECK((s.rf[0x18]&0x10300)==0);CHECK(c.rf18_before==before18);
  CHECK(!c.set_channel(0));CHECK(!c.set_channel(15));
  CHECK((s.rf[0xdf]&0x40)==0x40);CHECK((s.rf[0x64]&0xf)==0xf);   // 0.39.4: Linux leaves RF 0xDF bit 6 set and RF 0x64 low nibble = F on 2.4 GHz
  CHECK(c.set_channel(12));
  // frames heard on their own channels only
  s.inject(beacon("Home",1,1,true,true),1);s.inject(beacon("Cafe",2,6,false,false),6);s.inject(beacon("Home",1,1,true,true),1);
  s.inject(beacon("Far",3,11,true,false),11);s.inject(beacon("Nobody",4,13,false,false),13);
  { auto d=beacon("D",5,6,false,false);d[0]=0x08;s.inject(d,6); }                      // a data frame: counted, not listed
  ScanList list;uint32_t per[16]{};
  CHECK(scan_channels(c,list,1,11,3,per));
  CHECK(list.n==3);CHECK(std::string(list.e[0].ssid)=="Home");CHECK(std::string(list.e[1].ssid)=="Cafe");CHECK(std::string(list.e[2].ssid)=="Far");
  CHECK(list.e[1].channel==6&&list.e[2].channel==11&&!list.e[1].privacy&&list.e[0].wpa2);
  CHECK(per[1]==2&&per[6]==1+1&&per[11]==1);                  // the second Home beacon is heard but not listed twice
  CHECK(c.rx_frames==5);CHECK(c.rx_beacons==4);CHECK(c.rx_other==1);CHECK(s.delivered==5);   // channel 13 never tuned
  CHECK(c.rx_rp==5);CHECK(s.read16(0x3b4)==5);CHECK(c.have_first&&c.first_len>0);
  // more than one ring-full of frames, polled as they come, keeps working
  for(int i=0;i<150;++i)s.inject(beacon("Loop",uint8_t(100+(i%3)),11,false,false),11);
  list.clear();CHECK(scan_channels(c,list,11,11,150,nullptr));CHECK(list.n==3);CHECK(c.rx_rp==(5+150)%64);
 }
 { // coexistence set-up and antenna switch write what the Linux driver writes
  Sim s;Chip<Sim> c;c.bus=&s;c.coex_hw_init();c.coex_antenna(2);
  CHECK(s.reg[0x550]&8);CHECK(s.reg[0x790]==0x05);CHECK(s.reg[0x778]==1);CHECK((s.read32(0x40)&0x220)==0x220);CHECK((s.reg[0x4c6]&0x30)==0x10);CHECK(s.read16(0x762)&0x1000);CHECK(s.reg[0x6cf]&8);
  CHECK((s.read32(0x4c)&0x01800000)==0x01000000);CHECK((s.read32(0xcb4)>>28)==2);CHECK(s.reg[0xcb4]==0x77);CHECK((s.reg[0x67]&0x30)==0x30);
 }
 { // radio mode switch keeps the other bits
  {Sim s;Chip<Sim> c;c.bus=&s;s.write32(0x808,0x24028211u);s.reg[0x454]=0x85;s.write32(0xc1c,0x40040253u);s.write32(0x860,0xffffffffu);c.variant_setup(0);
   CHECK(s.read32(0x808)&0x10000000u);CHECK((s.reg[0x454]&0x80)==0);CHECK((s.read32(0xc1c)&0xf00)==0);CHECK((s.read32(0x860)&0x1ffe0000u)==0x12d40000u);
   CHECK((s.read32(0x814)&0x3c00)==0x3c00);CHECK((s.read32(0x8ac)&0x10010000u)==0x10010000u);CHECK(s.read32(0x8c4)&0x40000000u);
   CHECK((s.read32(0x948)&0x30000000u)==0x20000000u);CHECK(s.read32(0xc20)&0x80000000u);CHECK((s.read32(0x8f0)&0x80000000u)==0);CHECK((s.read32(0xa84)&0xff0000u)==0x0e0000u);}
  Sim s;Chip<Sim> c;c.bus=&s;s.rf[0]=0x100ab;c.rf_mode(3);CHECK(s.rf[0]==0x300ab);c.rf_mode(1);CHECK(s.rf[0]==0x100ab);
 }
 { // no receive memory
  struct NoMem:Sim{void* page(uint64_t& p){p=0;return nullptr;}};
  NoMem s;Chip<NoMem> c;c.bus=&s;CHECK(!c.setup_rx());CHECK(c.error!=nullptr);
 }
 printf("Wi-Fi power-on tests passed: %u checks\n",checks);
}
