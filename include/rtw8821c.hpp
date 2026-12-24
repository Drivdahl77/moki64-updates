// Realtek RTL8821CE Wi-Fi chip: power-on (Stage 1a, 0.35.0).
//
// The steps follow Realtek's published Linux driver (rtw88: mac.c and rtw8821c.c, dual licensed
// GPL-2.0 or BSD-3-Clause): power-sequence tables for a PCIe card, then the system setup writes.
// Stage 1a switches the chip's power on. Stage 1b (0.36.0) loads the firmware file into the chip
// (through a one-entry DMA ring, then the chip's own copy engine) and checks that it started.
// The radio stays off.
// The driver talks to the chip through a Bus: read8/16/32(offset), write8/16/32(offset,v), delay_us(us),
// and (for the firmware stage) void* page(uint64_t& phys): one zeroed 4 KiB DMA page below 4 GiB.
// UNVERIFIED on real hardware until Joe runs it.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace rtw8821c {

enum : uint32_t {
 MCUFW_CTRL=0x80,SYS_FUNC_EN=0x02,SYS_PW_CTRL=0x04,RSV_CTRL=0x1c,RF_CTRL=0x1f,GPIO_MUXCFG=0x40,LED_CFG=0x4c,
 PAD_CTRL1=0x64,HCI_OPT_CTRL=0x74,WLRF1=0xec,SYS_CFG1=0xf0,CR=0x100,CPU_DMEM_CON=0x1080,CR_EXT=0x1100,
};
enum : uint32_t {
 TXDMA_PQ_MAP=0x10c,TXDMA_STATUS=0x210,FIFOPAGE_CTRL_2=0x204,RQPN_CTRL_2=0x22c,FIFOPAGE_INFO_1=0x230,
 PCI_CTRL=0x300,TXBD_DESA_BCNQ=0x308,TXBD_RWPTR_CLR=0x39c,TXBD_BCN_WORK=0x383,
 FWHW_TXQ_CTRL=0x420,BCN_CTRL=0x550,SYS_CLK_CTRL=0x08,
 DDMA_CH0SA=0x1200,DDMA_CH0DA=0x1204,DDMA_CH0CTRL=0x1208,H2CQ_CSR=0x1330,
};
enum : uint32_t { EFUSE_CTRL=0x30,LDO_EFUSE_CTRL=0x34,EFUSE_ACCESS=0xcf };
constexpr unsigned PHY_EFUSE_SIZE=512,LOG_EFUSE_SIZE=512,PROT_EFUSE_SIZE=96;
constexpr uint32_t TXBUF_BASE=0x18780000u,DMEM_BASE=0x00200000u;
constexpr uint32_t DDMA_OWN=1u<<31,DDMA_CHKSUM_EN=1u<<29,DDMA_CHKSUM_CONT=1u<<24,DDMA_RESET_CHKSUM=1u<<25,DDMA_CHKSUM_STS=1u<<27,DDMA_LEN_MASK=0x3ffffu;
constexpr uint16_t FW_READY=0xc078;                          // INIT_RDY | DW_RDY | IMEM/DMEM download ok + checksum ok
constexpr unsigned FW_HDR_SIZE=64,FW_CHKSUM_SIZE=8,TX_DESC_SIZE=48,CHUNK=0x800;
constexpr uint8_t CR_WHEN_OFF=0xea;
constexpr uint32_t POLL_TRIES=20000,POLL_US=50;

struct Cmd{uint16_t offset;bool poll;uint8_t mask;uint8_t value;};   // poll=false means read-modify-write

// PCIe entries only, in Realtek's order.
constexpr Cmd carddis_to_cardemu[]={{0x05,false,0x98,0x00},{0x300,false,0xff,0},{0x301,false,0xff,0}};
constexpr Cmd cardemu_to_act[]={
 {0x05,false,0x1c,0x00},{0x75,false,0x01,0x01},{0x06,true,0x02,0x02},{0x75,false,0x01,0x00},{0x06,false,0x01,0x01},
 {0x05,false,0x80,0x00},{0x05,false,0x18,0x00},{0x05,false,0x01,0x01},{0x05,true,0x01,0x00},{0x20,false,0x08,0x08},
 {0x74,false,0x20,0x20},{0x22,false,0x02,0x00},{0x62,false,0xe0,0xe0},{0x61,false,0xe0,0x00},{0x7c,false,0x02,0x00},
};
constexpr Cmd act_to_cardemu[]={
 {0x93,false,0x08,0x00},{0x1f,false,0xff,0x00},{0x49,false,0x02,0x00},{0x06,false,0x01,0x01},{0x02,false,0x02,0x00},
 {0x05,false,0x02,0x02},{0x05,true,0x02,0x00},{0x20,false,0x08,0x00},
};
constexpr Cmd cardemu_to_carddis[]={{0x67,false,0x20,0x00},{0x05,false,0x04,0x04},{0x81,false,0xc0,0x00},{0x90,false,0x02,0x00}};

template<class Bus> struct Chip{
 Bus* bus=nullptr;
 const char* error=nullptr;
 uint32_t failed_offset=0;
 bool was_on=false,powered=false;
 uint8_t cr_before=0;

 void set8(uint32_t o,uint8_t m){bus->write8(o,uint8_t(bus->read8(o)|m));}
 void clr8(uint32_t o,uint8_t m){bus->write8(o,uint8_t(bus->read8(o)&~m));}
 void set32(uint32_t o,uint32_t m){bus->write32(o,bus->read32(o)|m);}
 void clr32(uint32_t o,uint32_t m){bus->write32(o,bus->read32(o)&~m);}

 bool poll_once(const Cmd& c){
  for(uint32_t i=0;i<POLL_TRIES;++i){
   if((bus->read8(c.offset)&c.mask)==(c.value&c.mask))return true;
   bus->delay_us(POLL_US);
  }
  return false;
 }
 bool run(const Cmd* t,unsigned n){
  for(unsigned i=0;i<n;++i){
   const Cmd& c=t[i];
   if(!c.poll){bus->write8(c.offset,uint8_t((bus->read8(c.offset)&~c.mask)|(c.value&c.mask)));continue;}
   if(poll_once(c))continue;
   set8(SYS_PW_CTRL,0x08);clr8(SYS_PW_CTRL,0x08);          // Realtek's trick on PCIe: toggle WOWL, poll again
   if(poll_once(c))continue;
   failed_offset=c.offset;error="THE CHIP DID NOT ANSWER IN TIME";return false;
  }
  return true;
 }
 bool is_off(){return bus->read8(CR)==CR_WHEN_OFF;}
 // true = now in the requested state
 bool power_switch(bool on){
  if(on==!is_off()){error="ALREADY";return false;}
  if(on)return run(carddis_to_cardemu,sizeof carddis_to_cardemu/sizeof(Cmd))&&run(cardemu_to_act,sizeof cardemu_to_act/sizeof(Cmd));
  return run(act_to_cardemu,sizeof act_to_cardemu/sizeof(Cmd))&&run(cardemu_to_carddis,sizeof cardemu_to_carddis/sizeof(Cmd));
 }
 void pre_system_cfg(){
  bus->write8(RSV_CTRL,0);
  set32(HCI_OPT_CTRL,1u<<8);                               // PCIe: USB suspend disable bit
  set32(PAD_CTRL1,(1u<<29)|(1u<<28));
  clr32(LED_CFG,(1u<<25)|(1u<<26));
  set32(GPIO_MUXCFG,1u<<2);
  clr8(SYS_FUNC_EN,0x03);                                  // baseband reset off
  clr8(RF_CTRL,0x07);                                      // RF off
  clr32(WLRF1,(1u<<24)|(1u<<25)|(1u<<26));
 }
 void init_system_cfg(){
  set32(CPU_DMEM_CON,(1u<<16)|(1u<<8));                    // platform reset released, DDMA on
  set8(SYS_FUNC_EN+1,0xd8);
  bus->write8(CR_EXT+3,uint8_t((bus->read8(CR_EXT+3)&0xf0)|0x0c));
  if(bus->read32(MCUFW_CTRL)&(1u<<20)){clr32(MCUFW_CTRL,1u<<20);clr32(GPIO_MUXCFG,1u<<19);}
 }
 // Realtek's order: pre-config, power on; if the chip was already on, power off first, then on again.
 bool power_on(){
  error=nullptr;failed_offset=0;powered=false;fw_up=false;efuse_ok=false;
  cr_before=bus->read8(CR);was_on=!is_off();
  pre_system_cfg();
  if(!power_switch(true)){
   if(!error||error[0]!='A'){return false;}
   error=nullptr;
   if(!power_switch(false)){if(!error)error="POWER OFF FAILED";return false;}
   pre_system_cfg();
   if(!power_switch(true))return false;
  }
  init_system_cfg();
  powered=true;
  return true;
 }

 // ---------------------------------------------------------------- firmware (Stage 1b)
 const char* step="";                                       // what we were doing (for the screen)
 uint32_t fw_sig=0,fw_dmem=0,fw_imem=0,fw_emem=0,fw_mem_usage=0,mcufw_after=0;
 uint8_t* bd=nullptr;uint64_t bd_phys=0;                    // one buffer descriptor + the packet, in one page
 uint8_t* pkt=nullptr;uint64_t pkt_phys=0;
 static uint32_t le32(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
 static void put32(uint8_t* p,uint32_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);p[2]=uint8_t(v>>16);p[3]=uint8_t(v>>24);}
 static void put16(uint8_t* p,uint16_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}

 bool ready(uint32_t reg,uint32_t mask,uint32_t value,uint32_t tries=2000){
  for(uint32_t i=0;i<tries;++i){if((bus->read32(reg)&mask)==value)return true;bus->delay_us(50);}
  return false;
 }
 void cpu_enable(bool on){
  if(on){set8(RSV_CTRL+1,0x01);set8(SYS_FUNC_EN+1,0x04);}
  else{clr8(SYS_FUNC_EN+1,0x04);clr8(RSV_CTRL+1,0x01);}
 }
 // One-entry beacon-queue ring: the chip fetches reserved-page packets from it by DMA.
 bool setup_ring(){
  step="PREPARING THE DMA RING";
  if(!bd){
   void* page=bus->page(bd_phys);
   if(!page||!bd_phys||bd_phys>=(1ull<<32)-4096){error="NO DMA MEMORY BELOW 4 GIB";return false;}
   bd=static_cast<uint8_t*>(page);pkt=bd+64;pkt_phys=bd_phys+64;
  }
  set32(PCI_CTRL,(1u<<20)|(1u<<15));                       // reset TX/RX DMA interface, tag enable
  bus->write8(PCI_CTRL+3,uint8_t(bus->read8(PCI_CTRL+3)|0xf7));
  bus->write32(TXBD_RWPTR_CLR,0xffffffffu);
  bus->write32(TXBD_DESA_BCNQ,uint32_t(bd_phys));
  return true;
 }
 // Send one packet (header 48 bytes + data) to reserved-page memory at page 0, like Realtek's rtw_fw_write_data_rsvd_page.
 bool send_rsvd(const uint8_t* data,uint32_t n){
  step="SENDING A FIRMWARE PIECE TO THE CHIP";
  const uint8_t bcn=bus->read8(BCN_CTRL),cr1=bus->read8(CR+1),tx2=bus->read8(FWHW_TXQ_CTRL+2);
  bus->write16(FIFOPAGE_CTRL_2,uint16_t(0|0x8000u));      // page 0, BCN_VALID flag
  bus->write8(CR+1,uint8_t(cr1|0x01));                     // software beacon on
  bus->write8(BCN_CTRL,uint8_t((bcn&~0x08)|0x10));
  bus->write8(FWHW_TXQ_CTRL+2,uint8_t(tx2&~0x40));
  for(unsigned i=0;i<TX_DESC_SIZE;++i)pkt[i]=0;
  put32(pkt+0,(n&0xffffu)|(uint32_t(TX_DESC_SIZE)<<16)|(1u<<26));   // size, offset, last segment
  put32(pkt+4,16u<<8);                                     // queue select: beacon
  uint16_t sum=0;for(unsigned i=0;i<32;i+=2)sum^=uint16_t(pkt[i]|pkt[i+1]<<8);
  sum=uint16_t(~sum);put32(pkt+28,uint32_t(sum));          // word 7, low 16 bits
  for(uint32_t i=0;i<n;++i)pkt[TX_DESC_SIZE+i]=data[i];
  for(unsigned i=0;i<16;++i)bd[i]=0;
  put16(bd+0,TX_DESC_SIZE);put16(bd+2,uint16_t(((TX_DESC_SIZE+n-1)/128+1)|(1u<<15)));put32(bd+4,uint32_t(pkt_phys));
  put16(bd+8,uint16_t(n));put32(bd+12,uint32_t(pkt_phys+TX_DESC_SIZE));
  asm volatile("":::"memory");
  bus->write8(TXBD_BCN_WORK,uint8_t(bus->read8(TXBD_BCN_WORK)|0x10));   // go
  bool ok=false;
  for(uint32_t i=0;i<4000;++i){if(bus->read16(FIFOPAGE_CTRL_2)&0x8000u){ok=true;break;}bus->delay_us(50);}
  bus->write16(FIFOPAGE_CTRL_2,uint16_t(0|0x8000u));
  bus->write8(BCN_CTRL,bcn);bus->write8(FWHW_TXQ_CTRL+2,tx2);bus->write8(CR+1,cr1);
  if(!ok){error="THE CHIP NEVER TOOK A FIRMWARE PIECE (DMA)";return false;}
  return true;
 }
 bool ddma(uint32_t src,uint32_t dst,uint32_t len,bool first){
  step="COPYING A FIRMWARE PIECE INSIDE THE CHIP";
  if(!ready(DDMA_CH0CTRL,DDMA_OWN,0)){error="COPY ENGINE BUSY";return false;}
  uint32_t ctrl=DDMA_CHKSUM_EN|DDMA_OWN|(len&DDMA_LEN_MASK);
  if(!first)ctrl|=DDMA_CHKSUM_CONT;
  bus->write32(DDMA_CH0SA,src);bus->write32(DDMA_CH0DA,dst);bus->write32(DDMA_CH0CTRL,ctrl);
  if(!ready(DDMA_CH0CTRL,DDMA_OWN,0)){error="COPY ENGINE DID NOT FINISH";return false;}
  return true;
 }
 bool section(const uint8_t* d,uint32_t len,uint32_t dst){
  bus->write32(DDMA_CH0CTRL,bus->read32(DDMA_CH0CTRL)|DDMA_RESET_CHKSUM);
  bool first=true;
  for(uint32_t off=0;off<len;off+=CHUNK){
   const uint32_t n=len-off<CHUNK?len-off:CHUNK;
   if(!send_rsvd(d+off,n))return false;
   if(!ddma(TXBUF_BASE+TX_DESC_SIZE,dst+off,n,first))return false;
   first=false;
  }
  step="CHECKING THE FIRMWARE PIECE";
  const bool bad=(bus->read32(DDMA_CH0CTRL)&DDMA_CHKSUM_STS)!=0;
  uint8_t f=bus->read8(MCUFW_CTRL);
  const bool imem=dst<DMEM_BASE;
  const uint8_t dw=imem?0x08:0x20,ok=imem?0x10:0x40;
  if(bad){bus->write8(MCUFW_CTRL,uint8_t((f|dw)&~ok));error="FIRMWARE CHECKSUM WRONG";return false;}
  bus->write8(MCUFW_CTRL,uint8_t(f|dw|ok));
  return true;
 }
 // fw/len: the whole decompressed file. Returns true when the chip says its firmware is running.
 bool load_firmware(const uint8_t* fw,uint32_t len){
  error=nullptr;failed_offset=0;
  step="CHECKING THE FIRMWARE FILE";
  if(!powered){error="POWER THE CHIP ON FIRST";return false;}
  if(!fw||len<FW_HDR_SIZE){error="NO FIRMWARE FILE IN THIS BUILD";return false;}
  fw_sig=uint32_t(fw[0])|uint32_t(fw[1])<<8;
  fw_mem_usage=fw[24];fw_dmem=le32(fw+36);fw_imem=le32(fw+48);fw_emem=le32(fw+52);
  const uint32_t dmem_a=le32(fw+32)&0x7fffffffu,imem_a=le32(fw+60)&0x7fffffffu,emem_a=le32(fw+56)&0x7fffffffu;
  const bool has_emem=(fw_mem_usage&0x10)!=0;
  const uint64_t dsz=uint64_t(fw_dmem)+FW_CHKSUM_SIZE,isz=uint64_t(fw_imem)+FW_CHKSUM_SIZE,esz=has_emem?uint64_t(fw_emem)+FW_CHKSUM_SIZE:0;
  if(FW_HDR_SIZE+dsz+isz+esz!=len){error="FIRMWARE FILE SIZE DOES NOT MATCH ITS HEADER";return false;}
  if(!setup_ring())return false;
  step="STOPPING THE CHIP'S CPU";
  cpu_enable(false);
  // save what the download changes
  const uint8_t b_pq=bus->read8(TXDMA_PQ_MAP+1),b_cr=bus->read8(CR),b_bcn=bus->read8(BCN_CTRL);
  const uint16_t b_info=bus->read16(FIFOPAGE_INFO_1);const uint32_t b_rqpn=bus->read32(RQPN_CTRL_2)|(1u<<31);
  bus->write8(TXDMA_PQ_MAP+1,0xc0);
  bus->write8(CR,0x05);bus->write32(H2CQ_CSR,1u<<31);
  bus->write16(FIFOPAGE_INFO_1,0x200);bus->write32(RQPN_CTRL_2,b_rqpn);
  bus->write8(BCN_CTRL,uint8_t((bus->read8(BCN_CTRL)&~0x08)|0x10));
  // reset the CPU platform
  step="RESETTING THE CHIP'S CPU PLATFORM";
  clr8(CPU_DMEM_CON+2,0x01);clr8(SYS_CLK_CTRL+1,0x40);set8(CPU_DMEM_CON+2,0x01);set8(SYS_CLK_CTRL+1,0x40);
  bus->write16(MCUFW_CTRL,uint16_t((bus->read16(MCUFW_CTRL)&0x3800)|0x0001));   // download mode on
  const uint8_t* p=fw+FW_HDR_SIZE;
  bool ok=section(p,uint32_t(dsz),dmem_a);
  if(ok){p+=dsz;ok=section(p,uint32_t(isz),imem_a);}
  if(ok&&has_emem){p+=isz;ok=section(p,uint32_t(esz),emem_a);}
  // restore
  bus->write8(TXDMA_PQ_MAP+1,b_pq);bus->write8(CR,b_cr);bus->write32(H2CQ_CSR,1u<<31);
  bus->write16(FIFOPAGE_INFO_1,b_info);bus->write32(RQPN_CTRL_2,b_rqpn);bus->write8(BCN_CTRL,b_bcn);
  if(!ok){
   bus->write16(MCUFW_CTRL,uint16_t(bus->read16(MCUFW_CTRL)&~0x0001));set8(SYS_FUNC_EN+1,0x04);
   return false;
  }
  step="STARTING THE FIRMWARE";
  bus->write32(TXDMA_STATUS,1u<<2);
  uint16_t f=bus->read16(MCUFW_CTRL);
  if((f&0x50)!=0x50){error="FIRMWARE CHECKSUM BITS NOT SET";return false;}
  bus->write16(MCUFW_CTRL,uint16_t((f|0x4000u)&~0x0001u));
  cpu_enable(true);
  bool up=false;
  for(uint32_t i=0;i<20000;++i){mcufw_after=bus->read16(MCUFW_CTRL);if((mcufw_after&FW_READY)==FW_READY){up=true;break;}bus->delay_us(50);}
  if(!up){error="THE FIRMWARE DID NOT START";return false;}
  step="FIRMWARE RUNNING";
  fw_up=true;
  return true;
 }

 // ---------------------------------------------------------------- efuse (Stage 2a): the chip's built-in settings
 bool fw_up=false,efuse_ok=false;
 uint8_t phys_map[PHY_EFUSE_SIZE]{},log_map[LOG_EFUSE_SIZE]{};
 uint32_t efuse_blocks=0;
 bool read_physical_efuse(){
  step="READING THE CHIP'S EFUSE";
  bus->write8(EFUSE_ACCESS,0x69);                                     // grant access
  bus->write32(LDO_EFUSE_CTRL,bus->read32(LDO_EFUSE_CTRL)&~(3u<<8)); // Wi-Fi bank
  clr8(LDO_EFUSE_CTRL+3,0x80);                                        // 2.5 V LDO off
  bool ok=true;
  uint32_t ctl=bus->read32(EFUSE_CTRL);
  for(unsigned a=0;a<PHY_EFUSE_SIZE&&ok;++a){
   ctl&=~(0xffu|(0x3ffu<<8));ctl|=(a&0x3ffu)<<8;
   bus->write32(EFUSE_CTRL,ctl&~(1u<<31));
   uint32_t n=0;
   do{ctl=bus->read32(EFUSE_CTRL);if(!(ctl&(1u<<31)))bus->delay_us(5);}while(!(ctl&(1u<<31))&&++n<20000);
   if(!(ctl&(1u<<31))){failed_offset=a;ok=false;break;}
   phys_map[a]=uint8_t(ctl&0xff);
  }
  bus->write8(EFUSE_ACCESS,0x00);
  if(!ok)error="THE EFUSE DID NOT ANSWER";
  return ok;
 }
 static bool bad_header(uint8_t h1,uint8_t h2){return h1==0xff||((h1&0x1f)==0x0f&&h2==0xff);}
 bool parse_logical_efuse(){
  for(unsigned i=0;i<LOG_EFUSE_SIZE;++i)log_map[i]=0xff;
  const unsigned limit=PHY_EFUSE_SIZE-PROT_EFUSE_SIZE;efuse_blocks=0;
  unsigned idx=0;
  while(idx<limit){
   const uint8_t h1=phys_map[idx],h2=idx+1<PHY_EFUSE_SIZE?phys_map[idx+1]:0xff;
   if(bad_header(h1,h2))break;
   unsigned blk,en;
   if((h1&0x1f)==0x0f){blk=((h2&0xf0u)>>1)|((h1>>5)&0x07u);en=h2&0x0fu;idx+=2;}
   else{blk=(h1&0xf0u)>>4;en=h1&0x0fu;idx+=1;}
   ++efuse_blocks;
   for(unsigned w=0;w<4;++w){
    if(en&(1u<<w))continue;                                           // 1 = word not written
    const unsigned li=(blk<<3)+(w<<1);
    if(idx+1>limit){error="EFUSE DATA RUNS PAST ITS END";return false;}
    if(li+1>=LOG_EFUSE_SIZE){error="EFUSE BLOCK OUT OF RANGE";return false;}
    log_map[li]=phys_map[idx];log_map[li+1]=phys_map[idx+1];idx+=2;
   }
  }
  return true;
 }
 uint16_t rtl_id()const{return uint16_t(log_map[0]|log_map[1]<<8);}
 const uint8_t* mac_addr()const{return log_map+0xd0;}
 uint8_t rfe_option()const{return uint8_t(log_map[0xca]&0x1f);}
 uint8_t xtal_k()const{return log_map[0xb9];}
 uint8_t channel_plan()const{return log_map[0xb8];}
 bool read_efuse(){
  error=nullptr;efuse_ok=false;
  if(!powered){error="POWER THE CHIP ON FIRST";return false;}
  if(!read_physical_efuse())return false;
  step="DECODING THE EFUSE";
  if(!parse_logical_efuse())return false;
  efuse_ok=true;step="EFUSE READ";return true;
 }
 // ---------------------------------------------------------------- MAC queues + radio tables (Stage 2b)
 struct Table{const unsigned* data=nullptr;unsigned words=0;};
 struct Tables{Table mac,bb,agc,agc_btg,rf_a,rqpn,page;};
 Tables tables;
 uint32_t cond_cut=15,cond_pkg=15,cond_rfe=0;               // what this chip is, as the tables compare it
 uint32_t tbl_applied=0,tbl_skipped=0,rx_fifo_end=0,rsvd_boundary=0;
 uint8_t txdma_map[6]{};                                     // vo vi be bk mg hi
 uint16_t pg_hq=0,pg_nq=0,pg_lq=0,pg_exq=0,pubq=0;
 uint32_t rf18_tracked=0;                                     // last value the radio table wrote to RF register 0x18
 enum : uint32_t { REG_RXPSEL=0x808,REG_AFE_XTAL_CTRL=0x24,REG_AFE_PLL_CTRL=0x28,RF_SIPI_A=0xc90,
  FIFOPAGE_INFO_2=0x234,FIFOPAGE_INFO_3=0x238,FIFOPAGE_INFO_4=0x23c,FIFOPAGE_INFO_5=0x240,
  BCNQ_BDNY_V1=0x424,BCNQ1_BDNY_V1=0x456,RXFF_BNDY=0x11c,AUTO_LLT_V1=0x208,TXDMA_OFFSET_CHK=0x20c,
  H2C_HEAD=0x244,H2C_TAIL=0x248,H2C_READ_ADDR=0x24c,H2C_INFO=0x254,H2C_PKT_WRITEADDR=0x250,H2C_PKT_READADDR=0x258,
  RX_DRVINFO_SZ=0x60f,RCR=0x608,WMAC_OPTION_FUNCTION=0x7d0,TRXFF_BNDY=0x114 };
 static constexpr unsigned PAGE_SIZE_SHIFT=7;                // 128-byte pages
 static constexpr unsigned TXFF_SIZE=65536,RXFF_SIZE=16384,C2H_PKT_BUF=256,PHY_STATUS_SIZE=4;
 static constexpr unsigned RSVD_DRV=8,RSVD_H2C_EXTRA=24,RSVD_H2C_STATIC=8,RSVD_H2CQ=8,RSVD_FW_TXBUF=4;

 // Tell the tables who we are. rfe_raw is the whole efuse byte (bit 5 = package type).
 void set_conditions(uint8_t rfe_raw,uint32_t cut){
  cond_rfe=rfe_raw&0x1f;cond_pkg=(rfe_raw&0x20)?1:15;cond_cut=cut?cut:15;
 }
 bool cond_matches(uint32_t h)const{                        // one "IF" header (Realtek's check_positive)
  const uint32_t rfe=h&0xff,intf=(h>>8)&0xf,pkg=(h>>12)&0xf,cut=(h>>24)&0xf;
  if(cut&&cut!=cond_cut)return false;
  if(pkg&&pkg!=cond_pkg)return false;
  if(intf&&intf!=4)return false;                           // 4 = PCIe
  return rfe==cond_rfe;
 }
 enum Kind{K_MAC,K_AGC,K_BB,K_RF};
 void apply(Kind k,uint32_t a,uint32_t d){
  switch(k){
   case K_MAC:bus->write8(a,uint8_t(d));break;
   case K_AGC:bus->write32(a,d);break;
   case K_BB:
    if(a>=0xf9&&a<=0xfe){bus->delay_us(a==0xfe?50000:a==0xfd?5000:a==0xfc?1000:a==0xfb?55:a==0xfa?5:1);break;}
    bus->write32(a,d);break;
   case K_RF:
    if(a==0xffe){bus->delay_us(50000);break;}
    if(a==0xfe){bus->delay_us(105);break;}
    if(a==0x18)rf18_tracked=d&0xfffffu;
    bus->write32(RF_SIPI_A,(((a&0xffu)<<20)|(d&0xfffffu))&0x0fffffffu);bus->delay_us(13);break;
  }
 }
 // Realtek's table walk: pairs of words; headers (top bit set) start IF / ELIF / ELSE / ENDIF blocks.
 bool load_table(const Table& t,Kind k){
  if(!t.data||t.words<2){error="A RADIO TABLE IS MISSING";return false;}
  bool matched=true,skipped=false;uint32_t pos=0;
  for(unsigned i=0;i+1<t.words;i+=2){
   const uint32_t a=t.data[i],d=t.data[i+1];
   if(a&0x80000000u){
    switch((a>>28)&3){
     case 3:matched=true;skipped=false;break;                // ENDIF
     case 2:matched=skipped?false:true;break;                // ELSE
     default:pos=a;break;                                    // IF / ELIF
    }
   }else if(a&0x40000000u){                                  // "then" marker: decide the block
    if(!skipped){if(cond_matches(pos)){matched=true;skipped=true;}else{matched=false;skipped=false;}}
    else matched=false;
   }else if(matched){apply(k,a,d);++tbl_applied;}
   else ++tbl_skipped;
  }
  return true;
 }
 uint16_t tbl16(const Table& t,unsigned byte_off)const{
  const uint8_t* b=reinterpret_cast<const uint8_t*>(t.data);return uint16_t(b[byte_off]|b[byte_off+1]<<8);
 }
 // txdma queue map, page budget, boundaries, H2C queue: Realtek's rtw_mac_init (PCIe branch)
 bool init_queues(){
  step="SETTING UP THE CHIP'S QUEUES";
  if(!tables.rqpn.data||!tables.page.data){error="QUEUE TABLES MISSING";return false;}
  const unsigned* r=tables.rqpn.data+6;                        // entry 1 = PCIe
  for(int i=0;i<6;++i)txdma_map[i]=uint8_t(r[i]&3);
  const uint16_t map=uint16_t((txdma_map[5]<<14)|(txdma_map[4]<<12)|(txdma_map[3]<<10)|(txdma_map[2]<<8)|(txdma_map[1]<<6)|(txdma_map[0]<<4));
  bus->write16(TXDMA_PQ_MAP,map);
  bus->write8(CR,0);bus->write8(CR,0xff);                     // MAC_TRX_ENABLE
  bus->write32(H2CQ_CSR,1u<<31);
  const unsigned pages=TXFF_SIZE>>PAGE_SIZE_SHIFT,rsvd=RSVD_DRV+RSVD_H2C_EXTRA+RSVD_H2C_STATIC+RSVD_H2CQ+RSVD_FW_TXBUF;
  if(rsvd>pages){error="RESERVED PAGES EXCEED THE FIFO";return false;}
  rsvd_boundary=pages-rsvd;
  const unsigned acq=pages-rsvd;
  pg_hq=tbl16(tables.page,10);pg_nq=tbl16(tables.page,12);pg_lq=tbl16(tables.page,14);pg_exq=tbl16(tables.page,16);
  const unsigned gap=tbl16(tables.page,18);
  if(pg_hq+pg_lq+pg_nq+pg_exq+gap>acq){error="PAGE TABLE DOES NOT FIT";return false;}
  pubq=uint16_t(acq-pg_hq-pg_lq-pg_nq-pg_exq-gap);
  bus->write16(FIFOPAGE_INFO_1,pg_hq);bus->write16(FIFOPAGE_INFO_2,pg_lq);bus->write16(FIFOPAGE_INFO_3,pg_nq);
  bus->write16(FIFOPAGE_INFO_4,pg_exq);bus->write16(FIFOPAGE_INFO_5,pubq);
  set32(RQPN_CTRL_2,1u<<31);
  bus->write16(FIFOPAGE_CTRL_2,uint16_t(rsvd_boundary));
  set8(FWHW_TXQ_CTRL+2,0x10);
  bus->write16(BCNQ_BDNY_V1,uint16_t(rsvd_boundary));
  bus->write16(FIFOPAGE_CTRL_2+2,uint16_t(rsvd_boundary));
  bus->write16(BCNQ1_BDNY_V1,uint16_t(rsvd_boundary));
  rx_fifo_end=RXFF_SIZE-C2H_PKT_BUF-1;
  bus->write32(RXFF_BNDY,rx_fifo_end);
  set32(AUTO_LLT_V1,1u);
  { bool ok=false;for(uint32_t i=0;i<2000;++i){if(!(bus->read32(AUTO_LLT_V1)&1u)){ok=true;break;}bus->delay_us(50);}
    if(!ok){error="THE CHIP'S PAGE TABLE (LLT) DID NOT FINISH";return false;} }
  bus->write8(CR+3,0);
  // (the firmware-command (H2C) queue is not needed for listening; it comes with a later stage)
  step="QUEUES READY";
  return true;
 }
 // BB reset, RF on, then the tables (Realtek's rtw8821c_phy_set_param)
 bool load_radio(uint8_t xtal_cap){
  error=nullptr;tbl_applied=tbl_skipped=0;rf18_tracked=0;
  step="SWITCHING THE RADIO PARTS ON";
  bus->write16(SYS_FUNC_EN,uint16_t(bus->read16(SYS_FUNC_EN)|0x40));            // PCIe analog on
  for(int i=0;i<3;++i){
   const uint16_t v=bus->read16(SYS_FUNC_EN);
   bus->write16(SYS_FUNC_EN,i==1?uint16_t(v&~0x03):uint16_t(v|0x03));          // baseband reset: on, off, on
  }
  bus->write8(RF_CTRL,0x07);bus->delay_us(11);
  bus->write8(WLRF1+3,0x07);bus->delay_us(11);
  clr32(REG_RXPSEL,0x30000000u);                           // 0.39.7: Linux clears BOTH bits 29:28 (OFDM and CCK receiver enables) before the tables
  step="LOADING THE MAC TABLE";if(!load_table(tables.mac,K_MAC))return false;
  step="LOADING THE BASEBAND TABLE";if(!load_table(tables.bb,K_BB))return false;
  step="LOADING THE GAIN (AGC) TABLE";if(!load_table(tables.agc,K_AGC))return false;
  step="LOADING THE RADIO (RF) TABLE";if(!load_table(tables.rf_a,K_RF))return false;
  step="CRYSTAL SETTING";
  const uint32_t cap=xtal_cap&0x3f;
  bus->write32(REG_AFE_XTAL_CTRL,(bus->read32(REG_AFE_XTAL_CTRL)&~0x7e000000u)|(cap<<25));
  bus->write32(REG_AFE_PLL_CTRL,(bus->read32(REG_AFE_PLL_CTRL)&~0x7eu)|(cap<<1));
  clr32(0xa2c,0x00440000u);                                    // as rtw8821c_phy_set_param: 0xA2C &= 0xFFBBFFFF
  set32(REG_RXPSEL,0x30000000u);                               // ... and sets both receiver enables afterwards (0.39.6 and earlier set only bit 28: OFDM stayed off)
  bus->write32(0x1c94,0xafffafffu);                            // end of rtw8821c_phy_set_param
  step="RADIO TABLES LOADED";
  return true;
 }

 // ---- Stage 3 (0.39.0): listening. Receive ring, receive filters, channel, beacon list. Nothing is transmitted. ----
 enum : uint32_t { RXBD_DESA=0x338,RXBD_NUM=0x382,RXBD_IDX=0x3b4,RF_DIRECT_A=0x2800,
  RXFLTMAP0=0x6a0,RXFLTMAP1=0x6a2,RXFLTMAP2=0x6a4,MAR_REG=0x620,
  RCR_AAP=1u<<0,RCR_APM=1u<<1,RCR_AM=1u<<2,RCR_AB=1u<<3,RCR_ADD3=1u<<4,RCR_APWRMGT=1u<<5,
  RCR_CBSSID_DATA=1u<<6,RCR_CBSSID_BCN=1u<<7,RCR_ACRC32=1u<<8,RCR_AICV=1u<<9,RCR_HTC_LOC=1u<<14,RCR_APP_PHYSTS=1u<<28 };
 static constexpr unsigned RX_RING=64,RX_BUF=4096,RX_DESC=24;
 uint8_t* rxbd=nullptr;uint64_t rxbd_phys=0;
 uint8_t* rxbuf[RX_RING]{};uint64_t rxbuf_phys[RX_RING]{};
 uint32_t rx_rp=0,rx_hw=0,rx_frames=0,rx_beacons=0,rx_other=0,rx_short=0;
 uint32_t rf18_before=0,rf18_after=0,rf18_wrote=0,rf_lut_seen=0;
 bool rf_direct_ok=false;uint8_t cur_channel=0;
 uint8_t first_raw[RX_DESC]{};bool have_first=false;uint32_t first_len=0;
 uint32_t rf_read(uint32_t a){return bus->read32(RF_DIRECT_A+((a&0xffu)<<2))&0xfffffu;}
 void rf_write(uint32_t a,uint32_t v){bus->write32(RF_SIPI_A,(((a&0xffu)<<20)|(v&0xfffffu))&0x0fffffffu);bus->delay_us(13);}
 static void w16(uint8_t* p,uint32_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
 static void w32(uint8_t* p,uint32_t v){for(int i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
 uint32_t r32(const uint8_t* p)const{return uint32_t(p[0]|p[1]<<8|p[2]<<16|(uint32_t)p[3]<<24);}
 // The receive ring: RX_RING buffers of RX_BUF bytes, each described by an 8-byte entry (size, packet size, 32-bit address).
 bool setup_rx(){
  step="PREPARING THE RECEIVE RING";error=nullptr;
  if(!rxbd){
   void* pg=bus->page(rxbd_phys);
   if(!pg||!rxbd_phys||rxbd_phys>=(1ull<<32)-4096){error="NO DMA MEMORY BELOW 4 GIB";return false;}
   rxbd=static_cast<uint8_t*>(pg);
   for(unsigned i=0;i<RX_RING;++i){
    uint64_t ph=0;void* b=bus->page(ph);
    if(!b||!ph||ph>=(1ull<<32)-4096){error="NOT ENOUGH DMA MEMORY FOR THE RECEIVE RING";return false;}
    rxbuf[i]=static_cast<uint8_t*>(b);rxbuf_phys[i]=ph;
   }
  }
  for(unsigned i=0;i<RX_RING;++i){
   for(unsigned k=0;k<RX_DESC;++k)rxbuf[i][k]=0;
   uint8_t* e=rxbd+i*8;w16(e,RX_BUF);w16(e+2,0);w32(e+4,uint32_t(rxbuf_phys[i]));
  }
  rx_rp=0;rx_hw=0;
  bus->write8(RXBD_NUM+1,uint8_t(bus->read8(RXBD_NUM+1)&0xf0u));          // keep clear the "beacon work" flag that shares this register
  bus->write32(RXBD_DESA,uint32_t(rxbd_phys));bus->write32(RXBD_DESA+4,0);
  bus->write16(RXBD_NUM,uint16_t(RX_RING&0xfffu));
  bus->write32(TXBD_RWPTR_CLR,0xffffffffu);
  bus->write16(RXBD_IDX,0);
  return true;
 }
 // Receive filter: take every management frame (beacons are among them) from every address, no data frames yet.
 bool configure_rx(){
  step="SETTING THE RECEIVE FILTER";
  bus->write8(RX_DRVINFO_SZ,PHY_STATUS_SIZE);
  clr32(WMAC_OPTION_FUNCTION+4,0x300u);
  uint32_t r=bus->read32(RCR);
  r|=RCR_AAP|RCR_APM|RCR_AM|RCR_AB|RCR_ADD3|RCR_APWRMGT|RCR_HTC_LOC|RCR_APP_PHYSTS;
  r&=~(RCR_CBSSID_DATA|RCR_CBSSID_BCN|RCR_ACRC32|RCR_AICV);
  bus->write32(RCR,r);
  bus->write16(RXFLTMAP0,0xffff);bus->write16(RXFLTMAP1,0x0000);bus->write16(RXFLTMAP2,0x0000);
  bus->write32(MAR_REG,0xffffffffu);bus->write32(MAR_REG+4,0xffffffffu);
  return true;
 }
 // Tune the radio to a 2.4 GHz channel (1-14, 20 MHz). Only the radio chip's channel register is changed (Realtek's
 // rtw8821c_set_channel_rf); the baseband's own per-channel tweaks are left at their table defaults.
 bool set_channel(unsigned ch){
  if(ch<1||ch>14){error="CHANNEL OUT OF RANGE";return false;}
  step="TUNING THE RADIO";
  uint32_t base=rf_read(0x18);
  rf_direct_ok=(base!=0&&base!=0xfffffu);
  if(!rf_direct_ok)base=rf18_tracked;                        // could not read it back: start from the table's value
  rf18_before=base;
  uint32_t v=base&~(0x10300u|0xffu|0x60000u|0xc00u);        // band, channel, RFSI and bandwidth fields
  v|=ch|0xc00u;                                              // 2.4 GHz band is all zeros; 20 MHz bandwidth
  rf18_wrote=v;
  const uint32_t lut=rf_read(0xdf);rf_lut_seen=lut;
  const bool lut_ok=(lut!=0xfffffu);
  if(lut_ok)rf_write(0xdf,lut|0x40);                         // Linux leaves this bit SET on 2.4 GHz (0.39.3 cleared it again)
  const uint32_t r64=rf_read(0x64);
  if(r64!=0xfffffu)rf_write(0x64,r64|0xfu);                  // 2.4 GHz: RF 0x64 low nibble = 0xF
  rf_write(0x18,v);
  const uint32_t x=rf_read(0xb8);
  if(x!=0xfffffu){rf_write(0xb8,x&~(1u<<19));rf_write(0xb8,x|(1u<<19));}
  bus->delay_us(1000);
  rf18_after=rf_read(0x18);
  cur_channel=uint8_t(ch);
  return true;
 }

 // ---- 0.39.1 diagnostics: the first scan heard nothing, so try a few receive set-ups and count what arrives ----
 uint32_t survey()const{                                      // ring entries whose descriptor area is no longer empty
  uint32_t n=0;
  for(unsigned i=0;i<RX_RING;++i){bool any=false;for(unsigned k=0;k<RX_DESC;++k)if(rxbuf[i][k])any=true;if(any)++n;}
  return n;
 }
 // Realtek's Bluetooth/Wi-Fi coexistence hardware set-up (rtw8821c_coex_cfg_init, read from the Linux driver file)
 void coex_hw_init(){
  set8(0x550,0x08);
  bus->write8(0x790,uint8_t((bus->read8(0x790)&0xc0)|0x05));
  bus->write8(0x778,0x01);
  set32(0x40,0x20);set32(0x40,0x200);
  set8(0x4c6,0x10);clr8(0x4c6,0x20);
  bus->write16(0x762,uint16_t(bus->read16(0x762)|0x1000));
  set8(0x6cf,0x08);
 }
 // The antenna switch (rtw8821c_coex_cfg_ant_switch, main path): hand the shared antenna to Wi-Fi. nib = top nibble of 0xCB4.
 void coex_antenna(unsigned nib){
  clr32(0x4c,1u<<23);set32(0x4c,1u<<24);
  bus->write8(0xcb4,0x77);
  bus->write32(0xcb4,(bus->read32(0xcb4)&0x0fffffffu)|(uint32_t(nib&0xf)<<28));
  set8(0x67,0x20);set8(0x67,0x10);
 }
 void variant_setup(unsigned v){
  setup_rx();configure_rx();
  band_2g();                                                  // 0.39.4
  gnt_wl_high();                                              // 0.39.6: the Linux driver's 2.4 GHz baseband/radio-path set-up
  bb_counters_reset();
  if(v>=1)rf_mode(3);                                         // radio parts out of standby into receive mode
  if(v>=2)coex_hw_init();
  if(v>=3)coex_antenna(v==3?1:v==4?2:3);
 }
 // Bluetooth/Wi-Fi "grant" lines. Linux runs with GNT_WL forced high by software (WL RF+BB = SW, GNT_WL = 1; BT = hardware).
 // MOKI never touched it, so the hardware arbiter may be holding the Wi-Fi receiver off. The grant lives in an indirect register
 // (LTE coex register 0x38) reached through 0x1700 (control), 0x1704 (write data), 0x1708 (read data), as in rtw88.
 uint32_t gnt_before=0,gnt_after=0;bool gnt_ready=false;
 bool lte_ready(){for(unsigned i=0;i<200;++i){if(bus->read32(0x1700)&(1u<<5))return true;bus->delay_us(10);}return false;}
 uint32_t lte_read(uint32_t reg){lte_ready();bus->write32(0x1700,0x800f0000u|reg);return bus->read32(0x1708);}
 void lte_write(uint32_t reg,uint32_t v){lte_ready();bus->write32(0x1704,v);bus->write32(0x1700,0xc00f0000u|reg);}
 void gnt_wl_high(){
  gnt_ready=lte_ready();
  gnt_before=lte_read(0x38);
  lte_write(0x38,(gnt_before&~0xcc00u)|0x3300u);
  gnt_after=lte_read(0x38);
 }
 void bb32(uint32_t o,uint32_t clear,uint32_t set){bus->write32(o,(bus->read32(o)&~clear)|set);}
 // Everything Realtek's rtw8821c_switch_rf_set(0) + rtw8821c_set_channel_bb(2.4 GHz, 20 MHz) + the receive-path part of
 // rtw8821c_set_channel do, read out of Joe's Linux driver file. 0.39.3 and earlier never switched the baseband to 2.4 GHz
 // (in particular the CCK receiver, which carries 1 Mbps beacons, was never enabled).
 void band_2g(){
  set32(0x1080,1u<<16);
  set32(0x0,1u<<26);
  bb32(0xcb8,0x00f40000u,0x00010000u);
  bb32(0xa84,0x00ff0000u,0x000e0000u);
  set32(0xa80,0xfc84u);
  set32(0x808,1u<<28);                                        // CCK receiver on
  clr8(0x454,0x80);
  clr32(0xa80,1u<<18);
  bb32(0x814,0xfc00u,0x3c00u);
  bb32(0xc1c,0xf00u,0);
  bb32(0x860,0x1ffe0000u,0x12d40000u);
  bb32(0x8ac,0x003003ffu,0x10010000u);
  set32(0x8c4,1u<<30);
  bb32(0x948,0x30000000u,0x20000000u);
  bb32(0x94c,0x30000000u,0x20000000u);
  set32(0xc20,1u<<31);
  clr32(0x8f0,1u<<31);
  bus->delay_us(100);
 }
 // Baseband packet counters (cleared the way rtw8821c_false_alarm_statistics does)
 void bb_counters_reset(){
  set32(0x9a4,1u<<17);clr32(0x9a4,1u<<17);
  set32(0xb58,1u);clr32(0xb58,1u);
 }
 // RF register 0x00 bits 19:16 is the radio's mode: 0 off, 1 standby, 2 transmit, 3 receive (as the Realtek tables use it)
 void rf_mode(uint32_t m){rf_write(0,(rf_read(0)&~0xf0000u)|((m&0xfu)<<16));}
 // One received frame, if any: calls take(frame,length) for a good one. Returns true when a ring entry was used up.
 template<class Take> bool rx_poll(Take take){
  if(!rxbd)return false;
  rx_hw=(bus->read32(RXBD_IDX)>>16)&0xfffu;
  uint8_t* b=rxbuf[rx_rp];
  const volatile uint8_t* vb=b;
  const uint32_t w0=uint32_t(vb[0]|vb[1]<<8|vb[2]<<16|(uint32_t)vb[3]<<24);
  const uint32_t len=w0&0x3fffu;
  if(!len)return false;
  ++rx_frames;
  const uint32_t drv=((w0>>16)&0xfu)*8,shift=(w0>>24)&3u;
  const uint32_t off=RX_DESC+drv+shift;
  if(!have_first){have_first=true;first_len=len;for(unsigned i=0;i<RX_DESC;++i)first_raw[i]=b[i];}
  if(off+len<=RX_BUF&&len>=24)take(b+off,len);else ++rx_short;
  for(unsigned k=0;k<RX_DESC;++k)b[k]=0;
  rx_rp=(rx_rp+1)%RX_RING;
  bus->write16(RXBD_IDX,uint16_t(rx_rp));
  return true;
 }
};


// ---- Beacon / probe-response reader (pure function; host-tested) ----
struct Beacon{char ssid[33];uint8_t bssid[6];uint8_t channel;uint8_t heard_on;bool privacy,wpa,wpa2,probe_resp;};
inline bool parse_beacon(const uint8_t* f,uint32_t n,Beacon& b){
 if(n<36)return false;
 const uint8_t fc=f[0];
 if(fc!=0x80&&fc!=0x50)return false;                         // beacon, probe response
 b.probe_resp=(fc==0x50);
 for(int i=0;i<6;++i)b.bssid[i]=f[16+i];
 b.ssid[0]=0;b.channel=0;b.wpa=b.wpa2=false;
 b.privacy=(f[34]&0x10)!=0;
 bool have_ssid=false;
 uint32_t p=36;
 while(p+2<=n){
  const uint8_t id=f[p],len=f[p+1];
  if(p+2+len>n)break;
  const uint8_t* d=f+p+2;
  if(id==0){
   uint32_t m=len>32?32:len;for(uint32_t i=0;i<m;++i){const uint8_t c=d[i];b.ssid[i]=(c>=32&&c<127)?char(c):'?';}
   b.ssid[m]=0;have_ssid=true;
  }else if(id==3&&len>=1)b.channel=d[0];
  else if(id==48)b.wpa2=true;
  else if(id==221&&len>=4&&d[0]==0x00&&d[1]==0x50&&d[2]==0xf2&&d[3]==0x01)b.wpa=true;
  p+=2u+len;
 }
 return have_ssid;
}
struct ScanList{
 static constexpr unsigned MAX=48;
 Beacon e[MAX];unsigned n=0;
 void clear(){n=0;}
 bool add(const Beacon& b){
  for(unsigned i=0;i<n;++i){
   bool same=true;for(int k=0;k<6;++k)if(e[i].bssid[k]!=b.bssid[k])same=false;
   if(same){if(!b.probe_resp&&b.ssid[0]&&!e[i].ssid[0])e[i]=b;return false;}
  }
  if(n>=MAX)return false;
  e[n++]=b;return true;
 }
};


// Listen on channels first..last (dwell_ms each) and collect the networks heard. Stops early only on a hardware problem.
template<class C> bool scan_channels(C& chip,ScanList& list,unsigned first,unsigned last,unsigned dwell_ms,uint32_t* per_channel){
 for(unsigned ch=first;ch<=last;++ch){
  if(!chip.set_channel(ch))return false;
  uint32_t got=0;
  for(unsigned t=0;t<dwell_ms;++t){
   while(chip.rx_poll([&](const uint8_t* f,uint32_t n){
    Beacon b;
    if(parse_beacon(f,n,b)){b.heard_on=uint8_t(ch);if(!b.channel)b.channel=uint8_t(ch);++chip.rx_beacons;list.add(b);}
    else ++chip.rx_other;
   }))++got;
   chip.bus->delay_us(1000);
  }
  if(per_channel)per_channel[ch]=got;
 }
 return true;
}

}
