// Host test for include/rtl8168.hpp against a simulated RTL8168 card.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <vector>
#include <functional>
#include "rtl8168.hpp"
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
using namespace rtl8168;
struct Sim{
 uint8_t reg[256]{};uint8_t mac[6]{0x00,0xe0,0x4c,0x68,0x01,0x02};
 uint32_t xid=0x540;bool link=true,reset_hangs=false,phy_hangs=false;int resets=0;
 uint32_t rdsar_lo=0,rdsar_hi=0,tnpds_lo=0,tnpds_hi=0;uint32_t rx_at=0,tx_at=0;uint64_t missed=0;
 std::function<void(const uint8_t*,uint32_t)> wire;uint16_t bmcr=0x0800;   // starts powered down
 Sim(){for(int i=0;i<6;++i)reg[i]=mac[i];st(TCR,uint64_t(xid)<<20,4);reset_state();}
 uint8_t read8(uint32_t r){if(r==PHYSTATUS)return link?PHY_LINK:0;return reg[r];}
 uint16_t read16(uint32_t r){return uint16_t(reg[r]|reg[r+1]<<8);}
 uint32_t read32(uint32_t r){return uint32_t(reg[r]|reg[r+1]<<8|reg[r+2]<<16|(uint32_t)reg[r+3]<<24);}
 void st(uint32_t r,uint64_t v,int n){for(int i=0;i<n;++i)reg[r+i]=uint8_t(v>>(8*i));}
 void write8(uint32_t r,uint8_t v){
  if(r==CR){if(v&CR_RST){++resets;if(!reset_hangs){reg[CR]=0;reset_state();}else reg[CR]=v;return;}reg[CR]=v;return;}
  if(r==TPPOLL){reg[r]=0;if(v&TPPOLL_NPQ)transmit();return;}
  reg[r]=v;
 }
 void write16(uint32_t r,uint16_t v){st(r,v,2);}
 void write32(uint32_t r,uint32_t v){
  if(r==PHYAR){uint32_t reg_no=(v>>16)&0x1f;if(v&0x80000000u){if(reg_no==0)bmcr=uint16_t(v);}
   st(PHYAR,phy_hangs?(v):(v&~0x80000000u),4);return;}
  if((reg[CR]&(CR_RE|CR_TE))&&(r==RDSAR||r==RDSAR+4||r==TNPDS||r==TNPDS+4))return;   // like the real chip: ignored while running
  if(r==RDSAR){rdsar_lo=v;}
  if(r==RDSAR+4){rdsar_hi=v;}
  if(r==TNPDS){tnpds_lo=v;}
  if(r==TNPDS+4){tnpds_hi=v;}
  if(r==TCR){v=(v&~0x7cf00000u)|(read32(TCR)&0x7cf00000u);}   // the chip id bits cannot be written
  st(r,v,4);
 }
 void reset_state(){rx_at=tx_at=0;if(xid>=0x4c0)st(MISC,read32(MISC)|MISC_RXDV_GATED,4);for(int i=0x08;i<0x10;++i)reg[i]=0;}
 void* page(uint64_t& phys){void* p=aligned_alloc(4096,4096);memset(p,0,4096);phys=reinterpret_cast<uint64_t>(p);return p;}
 void delay_us(uint32_t){}
 Desc* rxd(){return reinterpret_cast<Desc*>(uint64_t(rdsar_lo)|uint64_t(rdsar_hi)<<32);}
 Desc* txd(){return reinterpret_cast<Desc*>(uint64_t(tnpds_lo)|uint64_t(tnpds_hi)<<32);}
 void transmit(){
  if(!(reg[CR]&CR_TE))return;
  while(txd()[tx_at].opts1&DESC_OWN){Desc& d=txd()[tx_at];
   if(wire)wire(reinterpret_cast<uint8_t*>(d.addr),d.opts1&0xffff);
   d.opts1&=~DESC_OWN;tx_at=(tx_at+1)%ring;}
 }
 bool deliver(const uint8_t* f,uint32_t n,bool bad=false){
  if(!(reg[CR]&CR_RE)||(read32(MISC)&MISC_RXDV_GATED)){++missed;return false;}
  Desc& d=rxd()[rx_at];if(!(d.opts1&DESC_OWN)){++missed;return false;}
  memcpy(reinterpret_cast<uint8_t*>(d.addr),f,n);
  uint32_t eor=d.opts1&DESC_EOR;
  d.opts1=eor|DESC_FS|DESC_LS|(bad?RX_RES:0)|(n+4);   // OWN cleared by the card; the length includes the CRC
  rx_at=(rx_at+1)%ring;return true;
 }
};
int main(){
 { Sim c;Nic<Sim> nic;
   CHECK(!nic.ready);CHECK(nic.init(c)&&nic.ready&&!nic.error);
   CHECK(memcmp(nic.mac,c.mac,6)==0);CHECK(c.resets==1);
   CHECK((c.reg[CR]&(CR_RE|CR_TE))==(CR_RE|CR_TE));CHECK(c.reg[CR9346]==0);
   CHECK(c.read32(RCR)==RCR_VALUE&&(c.read32(TCR)&~0x7cf00000u)==(TCR_VALUE|TCR_AUTO_FIFO)&&c.read16(RMS)==0x1fff);
   CHECK(nic.xid==0x540&&!(c.read32(MISC)&MISC_RXDV_GATED));   // the receive gate was opened
   CHECK(c.read8(MAXTXPKT)==0x27&&(c.read16(CPLUSCMD)&0x10));CHECK(nic.rx_phys==(uint64_t(c.rdsar_hi)<<32|c.rdsar_lo));
   CHECK(c.bmcr==0x1200);                                    // PHY powered up and autonegotiation restarted
   CHECK(nic.link_up());c.link=false;CHECK(!nic.link_up());c.link=true;
   CHECK(c.rxd()==nic.rx&&c.txd()==nic.tx);
   CHECK(nic.rx[ring-1].opts1&DESC_EOR&&nic.tx[ring-1].opts1&DESC_EOR&&!(nic.rx[0].opts1&DESC_EOR));
   // send, many times round the ring; short frames padded to 60
   std::vector<std::vector<uint8_t>> sent;c.wire=[&](const uint8_t* f,uint32_t n){sent.emplace_back(f,f+n);};
   for(int k=0;k<200;++k){uint8_t f[1514];const uint32_t n=uint32_t(14+k*7%1500);for(uint32_t i=0;i<n;++i)f[i]=uint8_t(i*31+k);
    CHECK(nic.send(f,n));const uint32_t want=n<60?60:n;
    CHECK(sent.size()==size_t(k+1)&&sent.back().size()==want&&memcmp(sent.back().data(),f,n)==0);
    for(uint32_t i=n;i<want;++i)CHECK(sent.back()[i]==0);}
   uint8_t big[1600]={};CHECK(!nic.send(big,1515));CHECK(!nic.send(big,0));CHECK(nic.tx_dropped==2);
   // a card that stops sending: ring fills and sends are refused
   c.reg[CR]&=uint8_t(~CR_TE);int ok=0;for(int k=0;k<int(ring)+5;++k)if(nic.send(big,60))++ok;
   CHECK(ok==int(ring));
   c.reg[CR]|=CR_TE;c.transmit();sent.clear();CHECK(nic.send(big,60)&&sent.size()==1);
   // receive: in order, many times round the ring, CRC removed
   std::vector<std::vector<uint8_t>> got;auto take=[&](const uint8_t* d,uint32_t n){got.emplace_back(d,d+n);};
   CHECK(!nic.receive(take));
   for(int k=0;k<300;++k){uint8_t f[1514];const uint32_t n=uint32_t(60+k*13%1450);for(uint32_t i=0;i<n;++i)f[i]=uint8_t(i^k);
    CHECK(c.deliver(f,n));CHECK(nic.receive(take));CHECK(got.size()==size_t(k+1)&&got.back().size()==n&&memcmp(got.back().data(),f,n)==0);}
   CHECK(!nic.receive(take));
   // ring full: every slot can be used; extras are lost by the card
   got.clear();int fit=0;uint8_t f[100]={1,2,3};for(int k=0;k<int(ring)+9;++k)if(c.deliver(f,100))++fit;
   CHECK(fit==int(ring)&&c.missed==9);
   while(nic.receive(take)){}CHECK(got.size()==size_t(fit));
   CHECK(c.deliver(f,100)&&nic.receive(take));
   // a frame with errors is dropped; the next arrives
   const uint64_t e=nic.rx_errors;got.clear();
   CHECK(c.deliver(f,100,true));CHECK(c.deliver(f,90));
   CHECK(nic.receive(take)&&got.empty()&&nic.rx_errors==e+1);CHECK(nic.receive(take)&&got.size()==1&&got[0].size()==90);
 }
 { Sim c;c.xid=0x2c8;Nic<Sim> nic;CHECK(nic.init(c)&&!(c.read32(MISC)&MISC_RXDV_GATED));uint8_t f[64]={};CHECK(c.deliver(f,64)&&nic.receive([&](const uint8_t*,uint32_t){})); }   // an older chip has no gate
 { Sim c;c.reset_hangs=true;Nic<Sim> nic;CHECK(!nic.init(c)&&nic.error&&!nic.ready);CHECK(!nic.send((const uint8_t*)"x",1)); }
 { Sim c;memset(c.mac,0,6);memset(c.reg,0,6);Nic<Sim> nic;CHECK(!nic.init(c)&&nic.error); }
 { Sim c;c.phy_hangs=true;Nic<Sim> nic;CHECK(nic.init(c)&&nic.ready); }   // a slow PHY never stops start-up
 CHECK(supported(0x10ec,0x8168)&&!supported(0x8086,0x8168)&&!supported(0x10ec,0xc821));
 printf("rtl8168: %u checks passed\n",checks);return 0;
}
