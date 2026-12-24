// Realtek RTL8111/8168/8411 gigabit Ethernet driver, polled (no interrupts). 0.32.0
//
// The Lenovo IdeaPad L340 has this chip (PCI 10EC:8168). Frames move through two rings of
// 16-byte descriptors in ordinary memory (the card reads and writes them by DMA).
// The driver talks to the hardware only through a Bus so a host test can run it against a
// simulated card. A Bus provides:
//   uint8_t read8(r); uint16_t read16(r); uint32_t read32(r); write8/write16/write32(r,v);
//   void* page(uint64_t& phys);   // one zeroed 4 KiB page for DMA: its address and physical address
//   void delay_us(uint32_t us);
// UNVERIFIED on real hardware until tested with a cable.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace rtl8168 {

enum : uint32_t {
 IDR0=0x00,TNPDS=0x20,CR=0x37,TPPOLL=0x38,IMR=0x3c,ISR=0x3e,TCR=0x40,RCR=0x44,CR9346=0x50,
 MISC=0xf0,PHYAR=0x60,PHYSTATUS=0x6c,RMS=0xda,CPLUSCMD=0xe0,RDSAR=0xe4,MAXTXPKT=0xec,
};
constexpr uint8_t CR_RST=0x10,CR_RE=0x08,CR_TE=0x04,TPPOLL_NPQ=0x40,PHY_LINK=0x02;
constexpr uint32_t DESC_OWN=1u<<31,DESC_EOR=1u<<30,DESC_FS=1u<<29,DESC_LS=1u<<28,RX_RES=1u<<21;
constexpr uint32_t RCR_VALUE=0x0e|(7u<<13)|(7u<<8);          // broadcast + my address + multicast, no FIFO limit, unlimited DMA bursts
constexpr uint32_t TCR_VALUE=(3u<<24)|(7u<<8);
constexpr uint32_t MISC_RXDV_GATED=1u<<19,TCR_AUTO_FIFO=1u<<7;
// The chip generation, as the Linux driver reads it: bits 20-30 of TCR (read-only), masked.
inline uint32_t chip_xid(uint32_t tcr){return (tcr>>20)&0x7cf;}
inline bool chip_has_rxdv_gate(uint32_t xid){return xid>=0x4c0;}   // RTL8168g, h, ep and newer
inline bool chip_has_auto_fifo(uint32_t xid){return xid>=0x2c8;}   // RTL8168evl and newer

struct Desc{volatile uint32_t opts1;volatile uint32_t opts2;volatile uint64_t addr;};
static_assert(sizeof(Desc)==16,"descriptors are 16 bytes");

constexpr uint32_t ring=64,buffer=2048,max_frame=1514;

inline bool supported(uint16_t vendor,uint16_t device){
 if(vendor!=0x10ec)return false;
 return device==0x8168||device==0x8136||device==0x8167||device==0x8169;   // 8136 = 810x (100 Mbit), 8169 = old gigabit
}
inline void barrier(){asm volatile("":::"memory");}

template<class Bus> struct Nic{
 Bus* bus=nullptr;
 Desc* rx=nullptr;Desc* tx=nullptr;
 uint8_t* rx_buf[ring]{};uint8_t* tx_buf[ring]{};
 uint8_t mac[6]{};
 uint32_t rx_next=0,tx_next=0,xid=0;uint64_t rx_phys=0,tx_phys=0;
 bool ready=false;
 uint64_t rx_packets=0,tx_packets=0,rx_errors=0,tx_dropped=0;
 const char* error=nullptr;

 bool link_up()const{return ready&&(bus->read8(PHYSTATUS)&PHY_LINK);}

 bool phy_write(uint8_t reg,uint16_t v){
  bus->write32(PHYAR,0x80000000u|(uint32_t(reg&0x1f)<<16)|v);
  for(int i=0;i<2000;++i){if(!(bus->read32(PHYAR)&0x80000000u))return true;bus->delay_us(20);}
  return false;
 }
 // One PHY register, or -1 if the PHY does not answer.
 int phy_read(uint8_t reg){
  bus->write32(PHYAR,uint32_t(reg&0x1f)<<16);
  for(int i=0;i<2000;++i){const uint32_t v=bus->read32(PHYAR);if(v&0x80000000u)return int(v&0xffff);bus->delay_us(20);}
  return -1;
 }
 void arm_rx(uint32_t i){rx[i].opts2=0;barrier();rx[i].opts1=DESC_OWN|(i==ring-1?DESC_EOR:0)|buffer;}

 bool init(Bus& b){
  bus=&b;ready=false;error=nullptr;rx_next=tx_next=0;
  bus->write16(IMR,0);bus->write16(ISR,0xffff);
  bus->write8(CR,CR_RST);
  bool done=false;
  for(int i=0;i<1000;++i){if(!(bus->read8(CR)&CR_RST)){done=true;break;}bus->delay_us(100);}
  if(!done){error="THE NETWORK CARD DID NOT FINISH RESETTING.";return false;}
  for(int i=0;i<6;++i)mac[i]=bus->read8(IDR0+i);
  bool any=false;for(int i=0;i<6;++i)if(mac[i]&&mac[i]!=0xff)any=true;
  if(!any){error="THE NETWORK CARD HAS NO ADDRESS.";return false;}
  // rings: one page for each ring of descriptors, one page per two buffers
  uint64_t rp=0,tp=0;void* rv=bus->page(rp);void* tv=bus->page(tp);
  if(!rv||!tv){error="NOT ENOUGH MEMORY FOR THE NETWORK CARD.";return false;}
  rx=static_cast<Desc*>(rv);tx=static_cast<Desc*>(tv);
  for(uint32_t i=0;i<ring;i+=2){
   uint64_t p=0,q=0;uint8_t* a=static_cast<uint8_t*>(bus->page(p));uint8_t* c=static_cast<uint8_t*>(bus->page(q));
   if(!a||!c){error="NOT ENOUGH MEMORY FOR THE NETWORK CARD.";return false;}
   rx_buf[i]=a;rx_buf[i+1]=a+buffer;rx[i].addr=p;rx[i+1].addr=p+buffer;
   tx_buf[i]=c;tx_buf[i+1]=c+buffer;tx[i].addr=q;tx[i+1].addr=q+buffer;
  }
  for(uint32_t i=0;i<ring;++i){arm_rx(i);tx[i].opts1=(i==ring-1?DESC_EOR:0);tx[i].opts2=0;}
  barrier();
  bus->write8(CR9346,0xc0);                                       // unlock the configuration registers
  xid=chip_xid(bus->read32(TCR));
  // Everything is programmed while the receiver and transmitter are still off, and they are
  // switched on last (the chip ignores the ring addresses otherwise). PCIDAC lets the chip use
  // ring and buffer addresses above 4 GiB.
  bus->write16(CPLUSCMD,uint16_t((bus->read16(CPLUSCMD)&~(1u<<6))|0x08|0x10));   // no VLAN stripping
  bus->write16(RMS,0x1fff);bus->write8(MAXTXPKT,xid>=0x480?0x27:0x3b);
  rx_phys=rp;tx_phys=tp;
  bus->write32(RDSAR+4,uint32_t(rp>>32));bus->write32(RDSAR,uint32_t(rp));
  bus->write32(TNPDS+4,uint32_t(tp>>32));bus->write32(TNPDS,uint32_t(tp));
  // Newer chips close a gate on incoming frames when reset and wait for the driver to open it.
  if(chip_has_rxdv_gate(xid))bus->write32(MISC,bus->read32(MISC)&~MISC_RXDV_GATED);
  bus->write32(TCR,TCR_VALUE|(chip_has_auto_fifo(xid)?TCR_AUTO_FIFO:0));bus->write32(RCR,RCR_VALUE);
  bus->write32(0x08,0xffffffffu);bus->write32(0x0c,0xffffffffu);  // accept all multicast hash buckets
  bus->write8(CR,CR_RE|CR_TE);
  bus->write8(CR9346,0x00);                                       // lock again
  // wake the PHY and (re)start auto-negotiation; a failure here only means no link yet
  phy_write(0x1f,0);phy_write(0,0x1200);
  ready=true;return true;
 }
 // Queues one frame (without CRC; the card adds it). Short frames are padded to 60 bytes.
 bool send(const uint8_t* frame,uint32_t len){
  if(!ready||len==0||len>max_frame){++tx_dropped;return false;}
  Desc& d=tx[tx_next];
  if(d.opts1&DESC_OWN){++tx_dropped;return false;}                // the card has not sent this slot yet
  for(uint32_t i=0;i<len;++i)tx_buf[tx_next][i]=frame[i];
  uint32_t n=len;while(n<60)tx_buf[tx_next][n++]=0;
  d.opts2=0;barrier();
  d.opts1=DESC_OWN|DESC_FS|DESC_LS|(tx_next==ring-1?DESC_EOR:0)|n;
  barrier();
  tx_next=(tx_next+1)%ring;
  bus->write8(TPPOLL,TPPOLL_NPQ);
  ++tx_packets;return true;
 }
 // The next received frame: calls take(data,length) and returns true, or false if none.
 template<class Take> bool receive(Take take){
  if(!ready)return false;
  Desc& d=rx[rx_next];
  const uint32_t o=d.opts1;
  if(o&DESC_OWN)return false;
  barrier();
  uint32_t len=o&0x3fff;                                          // includes the 4-byte CRC
  if(len>=4)len-=4;
  if((o&DESC_FS)&&(o&DESC_LS)&&!(o&RX_RES)&&len>=14&&len<=buffer){++rx_packets;take(static_cast<const uint8_t*>(rx_buf[rx_next]),len);}
  else ++rx_errors;
  arm_rx(rx_next);
  rx_next=(rx_next+1)%ring;
  return true;
 }
};

} // namespace rtl8168
