// Intel 8254x ("e1000") network card driver, polled (no interrupts).
//
// This is the card QEMU emulates with -nic user,model=e1000, and the same design is used
// by many real Intel gigabit cards of the 2000s (82540, 82541, 82543, 82544, 82545, 82546,
// 82547). Frames are moved with the card's legacy receive and transmit descriptor rings in
// ordinary memory; the card reads and writes them by DMA.
//
// The driver talks to the hardware only through a Bus, so tests/net_host.cpp can run it
// against a simulated card. A Bus provides:
//   uint32_t read32(uint32_t reg); void write32(uint32_t reg,uint32_t value);
//   void* page(uint64_t& phys);   // one zeroed 4 KiB page for DMA: its address and physical address
//   void delay_us(uint32_t us);
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace e1000 {

// Registers (offsets into the card's memory-mapped register space).
enum : uint32_t {
 CTRL=0x0000,STATUS=0x0008,EERD=0x0014,ICR=0x00c0,IMC=0x00d8,RCTL=0x0100,TCTL=0x0400,TIPG=0x0410,
 RDBAL=0x2800,RDBAH=0x2804,RDLEN=0x2808,RDH=0x2810,RDT=0x2818,
 TDBAL=0x3800,TDBAH=0x3804,TDLEN=0x3808,TDH=0x3810,TDT=0x3818,
 MTA=0x5200,RAL0=0x5400,RAH0=0x5404,
};
constexpr uint32_t CTRL_ASDE=1u<<5,CTRL_SLU=1u<<6,CTRL_ILOS=1u<<7,CTRL_RST=1u<<26,CTRL_VME=1u<<30,CTRL_PHY_RST=1u<<31,CTRL_LRST=1u<<3;
constexpr uint32_t STATUS_LU=1u<<1;
constexpr uint32_t RCTL_EN=1u<<1,RCTL_BAM=1u<<15,RCTL_SECRC=1u<<26;   // buffer size bits 0 = 2048 bytes
constexpr uint32_t TCTL_EN=1u<<1,TCTL_PSP=1u<<3,TCTL_CT=0x0fu<<4,TCTL_COLD=0x40u<<12;
constexpr uint32_t TIPG_DEFAULT=10u|(8u<<10)|(6u<<20);
constexpr uint32_t RAH_AV=1u<<31;
constexpr uint32_t EERD_START=1u,EERD_DONE=1u<<4;
constexpr uint8_t RX_DD=1,RX_EOP=2;
constexpr uint8_t TX_EOP=1,TX_IFCS=2,TX_RS=8,TX_DD=1;

struct RxDesc{uint64_t addr;uint16_t length,csum;uint8_t status,errors;uint16_t special;};
struct TxDesc{uint64_t addr;uint16_t length;uint8_t cso,cmd,status,css;uint16_t special;};
static_assert(sizeof(RxDesc)==16&&sizeof(TxDesc)==16,"descriptors are 16 bytes");

constexpr uint32_t ring=64,buffer=2048,max_frame=1514;   // 64 frames can arrive between two polls

// PCI device ids of cards that work with this driver (vendor 0x8086).
constexpr uint16_t device_ids[]={0x100e,0x100f,0x1004,0x1008,0x1009,0x100c,0x100d,0x1010,0x1011,0x1012,0x1013,0x1015,
 0x1016,0x1017,0x1018,0x1019,0x101a,0x101d,0x101e,0x1026,0x1027,0x1028,0x1075,0x1076,0x1077,0x1078,0x1079,0x107a,
 0x107b,0x107c,0x108a,0x1099,0x10b5};
inline bool supported(uint16_t vendor,uint16_t device){
 if(vendor!=0x8086)return false;
 for(uint16_t d:device_ids)if(d==device)return true;
 return false;
}

inline void barrier(){asm volatile("":::"memory");}

template<class Bus> struct Nic{
 Bus* bus=nullptr;
 volatile RxDesc* rx=nullptr;volatile TxDesc* tx=nullptr;
 uint8_t* rx_buf[ring]{};uint8_t* tx_buf[ring]{};
 uint8_t mac[6]{};
 uint32_t rx_next=0,tx_next=0;
 bool ready=false;
 uint64_t rx_packets=0,tx_packets=0,rx_errors=0,tx_dropped=0;
 const char* error=nullptr;

 bool link_up()const{return ready&&(bus->read32(STATUS)&STATUS_LU);}

 // One EEPROM word, or -1 if the card does not answer.
 int eeprom(uint8_t word){
  bus->write32(EERD,(uint32_t(word)<<8)|EERD_START);
  for(int i=0;i<10000;++i){const uint32_t v=bus->read32(EERD);if(v&EERD_DONE)return int(v>>16);bus->delay_us(1);}
  return -1;
 }
 bool init(Bus& b){
  bus=&b;ready=false;error=nullptr;rx_next=tx_next=0;
  // reset, with interrupts masked before and after
  bus->write32(IMC,0xffffffffu);
  bus->write32(CTRL,bus->read32(CTRL)|CTRL_RST);
  bus->delay_us(1000);
  for(int i=0;i<1000&&(bus->read32(CTRL)&CTRL_RST);++i)bus->delay_us(100);
  if(bus->read32(CTRL)&CTRL_RST){error="THE NETWORK CARD DID NOT FINISH RESETTING.";return false;}
  bus->write32(IMC,0xffffffffu);(void)bus->read32(ICR);
  bus->write32(CTRL,(bus->read32(CTRL)|CTRL_SLU|CTRL_ASDE)&~(CTRL_LRST|CTRL_ILOS|CTRL_VME|CTRL_PHY_RST));
  // the MAC address: from the receive address register, or else the EEPROM
  uint32_t lo=bus->read32(RAL0),hi=bus->read32(RAH0);
  if(!(hi&RAH_AV)||(lo==0&&(hi&0xffff)==0)){
   const int w0=eeprom(0),w1=eeprom(1),w2=eeprom(2);
   if(w0<0||w1<0||w2<0){error="THE NETWORK CARD HAS NO ADDRESS (EEPROM).";return false;}
   lo=uint32_t(w0)|(uint32_t(w1)<<16);hi=uint32_t(w2);
   bus->write32(RAL0,lo);bus->write32(RAH0,(hi&0xffff)|RAH_AV);
  }
  for(int i=0;i<4;++i)mac[i]=uint8_t(lo>>(8*i));
  mac[4]=uint8_t(hi);mac[5]=uint8_t(hi>>8);
  for(uint32_t i=0;i<128;++i)bus->write32(MTA+4*i,0);
  // descriptor rings: one page each; buffers: two per page
  uint64_t rp=0,tp=0;
  void* rv=bus->page(rp);void* tv=bus->page(tp);
  if(!rv||!tv){error="NOT ENOUGH MEMORY FOR THE NETWORK CARD.";return false;}
  rx=static_cast<volatile RxDesc*>(rv);tx=static_cast<volatile TxDesc*>(tv);
  for(uint32_t i=0;i<ring;i+=2){
   uint64_t p=0,q=0;uint8_t* a=static_cast<uint8_t*>(bus->page(p));uint8_t* c=static_cast<uint8_t*>(bus->page(q));
   if(!a||!c){error="NOT ENOUGH MEMORY FOR THE NETWORK CARD.";return false;}
   rx_buf[i]=a;rx_buf[i+1]=a+buffer;rx[i].addr=p;rx[i+1].addr=p+buffer;
   tx_buf[i]=c;tx_buf[i+1]=c+buffer;tx[i].addr=q;tx[i+1].addr=q+buffer;
  }
  for(uint32_t i=0;i<ring;++i){rx[i].status=0;tx[i].status=TX_DD;tx[i].cmd=0;}   // every transmit slot starts free
  barrier();
  bus->write32(RDBAL,uint32_t(rp));bus->write32(RDBAH,uint32_t(rp>>32));bus->write32(RDLEN,ring*sizeof(RxDesc));
  bus->write32(RDH,0);bus->write32(RDT,ring-1);
  bus->write32(RCTL,RCTL_EN|RCTL_BAM|RCTL_SECRC);
  bus->write32(TDBAL,uint32_t(tp));bus->write32(TDBAH,uint32_t(tp>>32));bus->write32(TDLEN,ring*sizeof(TxDesc));
  bus->write32(TDH,0);bus->write32(TDT,0);
  bus->write32(TIPG,TIPG_DEFAULT);
  bus->write32(TCTL,TCTL_EN|TCTL_PSP|TCTL_CT|TCTL_COLD);
  ready=true;return true;
 }
 // Queues one Ethernet frame (without the CRC; the card adds it and pads short frames).
 // False if the frame is too long or every transmit slot is still busy.
 bool send(const uint8_t* frame,uint32_t len){
  if(!ready||len==0||len>max_frame){++tx_dropped;return false;}
  volatile TxDesc& d=tx[tx_next];
  // The card has not sent this slot yet, or sending would fill the ring: with every slot
  // queued the head would equal the tail, which the card reads as "nothing to send".
  if(!(d.status&TX_DD)||!(tx[(tx_next+1)%ring].status&TX_DD)){++tx_dropped;return false;}
  for(uint32_t i=0;i<len;++i)tx_buf[tx_next][i]=frame[i];
  d.length=uint16_t(len);d.cso=0;d.css=0;d.special=0;d.status=0;d.cmd=TX_EOP|TX_IFCS|TX_RS;
  barrier();
  tx_next=(tx_next+1)%ring;
  bus->write32(TDT,tx_next);
  ++tx_packets;return true;
 }
 // The next received frame: calls take(data,length) and returns true, or false if none.
 template<class Take> bool receive(Take take){
  if(!ready)return false;
  volatile RxDesc& d=rx[rx_next];
  if(!(d.status&RX_DD))return false;
  barrier();
  const uint32_t len=d.length;
  if((d.status&RX_EOP)&&!d.errors&&len>=14&&len<=buffer){++rx_packets;take(static_cast<const uint8_t*>(rx_buf[rx_next]),len);}
  else ++rx_errors;                                             // a frame split over buffers or with errors is dropped
  d.status=0;d.errors=0;
  barrier();
  bus->write32(RDT,rx_next);                                    // give the slot back to the card
  rx_next=(rx_next+1)%ring;
  return true;
 }
};

} // namespace e1000
