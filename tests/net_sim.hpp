// A simulated e1000 card and a TAP "cable" for the host network tests (0.20.0).
// Used by tests/net_host.cpp and tests/net_shell.cpp. Expects CHECK() to be defined.
#pragma once
#include <cstdlib>
#include <cstring>
#include <map>
#include <functional>
#include <deque>
#include <vector>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <poll.h>
#include <sys/ioctl.h>
#include <linux/if.h>
#include <linux/if_tun.h>
#include "e1000.hpp"
#include "rtl8168.hpp"
#include "print.hpp"
#include "printraster.hpp"
#include "net.hpp"

extern "C" uint32_t sys_now(void){timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return uint32_t(uint64_t(t.tv_sec)*1000+uint64_t(t.tv_nsec)/1000000);}
extern "C" void moki_lwip_assert(const char* m,const char* f,int l){fprintf(stderr,"LWIP ASSERT %s %s:%d\n",m,f,l);abort();}

// ---- a simulated e1000 card --------------------------------------------------------------------------
struct SimCard{
 std::map<uint32_t,uint32_t> reg;
 std::map<uint64_t,uint8_t*> mem;            // physical page -> host memory
 uint64_t next_phys=0x10000000;
 uint8_t mac[6]={0x52,0x54,0x00,0x12,0x34,0x56};
 bool mac_in_ra=true,link=true,eeprom_ok=true;
 std::function<void(const uint8_t*,uint32_t)> wire;   // frames the card sends
 uint32_t rx_missed=0;
 ~SimCard(){for(auto& m:mem)free(m.second);}
 void* page(uint64_t& phys){
  void* p=aligned_alloc(4096,4096);memset(p,0,4096);phys=next_phys;next_phys+=4096;mem[phys]=static_cast<uint8_t*>(p);return p;
 }
 uint8_t* at(uint64_t phys){auto it=mem.find(phys&~0xfffull);CHECK(it!=mem.end());return it->second+(phys&0xfff);}
 void reset(){
  reg.clear();
  if(mac_in_ra){reg[e1000::RAL0]=uint32_t(mac[0])|uint32_t(mac[1])<<8|uint32_t(mac[2])<<16|uint32_t(mac[3])<<24;reg[e1000::RAH0]=uint32_t(mac[4])|uint32_t(mac[5])<<8|e1000::RAH_AV;}
 }
 uint32_t read32(uint32_t r){
  if(r==e1000::STATUS)return link?e1000::STATUS_LU:0;
  if(r==e1000::ICR){const uint32_t v=reg[r];reg[r]=0;return v;}
  return reg[r];
 }
 void write32(uint32_t r,uint32_t v){
  if(r==e1000::CTRL&&(v&e1000::CTRL_RST)){reset();reg[r]=v&~e1000::CTRL_RST;return;}
  if(r==e1000::EERD&&(v&e1000::EERD_START)){
   const uint32_t word=(v>>8)&0xff;
   if(!eeprom_ok){reg[r]=0;return;}
   const uint32_t data=word<3?uint32_t(mac[word*2])|uint32_t(mac[word*2+1])<<8:0;
   reg[r]=(data<<16)|e1000::EERD_DONE;return;
  }
  reg[r]=v;
  if(r==e1000::TDT)transmit();
 }
 void delay_us(uint32_t){}
 e1000::TxDesc* txd(uint32_t i){return reinterpret_cast<e1000::TxDesc*>(at(uint64_t(reg[e1000::TDBAH])<<32|reg[e1000::TDBAL])+16*i);}
 e1000::RxDesc* rxd(uint32_t i){return reinterpret_cast<e1000::RxDesc*>(at(uint64_t(reg[e1000::RDBAH])<<32|reg[e1000::RDBAL])+16*i);}
 uint32_t count(uint32_t len_reg){return reg[len_reg]/16;}
 bool hold_tx=false;                         // stop sending, as a card whose link is busy
 void transmit(){
  if(!(reg[e1000::TCTL]&e1000::TCTL_EN)||hold_tx)return;
  const uint32_t n=count(e1000::TDLEN);
  while(reg[e1000::TDH]!=reg[e1000::TDT]){
   e1000::TxDesc* d=txd(reg[e1000::TDH]);
   CHECK(d->cmd&e1000::TX_EOP);CHECK(d->cmd&e1000::TX_IFCS);
   if(wire)wire(at(d->addr),d->length);
   d->status|=e1000::TX_DD;
   reg[e1000::TDH]=(reg[e1000::TDH]+1)%n;
  }
 }
 // A frame arriving from the network. False if the card had no free buffer (it is lost).
 bool deliver(const uint8_t* f,uint32_t len,uint8_t errors=0){
  if(!(reg[e1000::RCTL]&e1000::RCTL_EN))return false;
  const uint32_t n=count(e1000::RDLEN);
  if(reg[e1000::RDH]==reg[e1000::RDT]){++rx_missed;return false;}
  e1000::RxDesc* d=rxd(reg[e1000::RDH]);
  memcpy(at(d->addr),f,len);d->length=uint16_t(len);d->errors=errors;d->status=e1000::RX_DD|e1000::RX_EOP;
  reg[e1000::RDH]=(reg[e1000::RDH]+1)%n;
  return true;
 }
};

// ---- the TAP cable ----------------------------------------------------------------------------------
static int tap=-1;
static SimCard* card_ptr=nullptr;
static e1000::Nic<SimCard>* nic_ptr=nullptr;
static int loss_percent=0;                     // frames dropped on purpose, both ways
static uint64_t lost=0;
static bool drop(){if(loss_percent&&rand()%100<loss_percent){++lost;return true;}return false;}
// Frames waiting for a free receive buffer: QEMU holds them like this instead of losing them.
static std::deque<std::vector<uint8_t>> waiting;
static void pump(int wait_ms){
 while(!waiting.empty()&&card_ptr->deliver(waiting.front().data(),uint32_t(waiting.front().size())))waiting.pop_front();
 // frames from Linux to the card
 pollfd p{tap,POLLIN,0};
 if(poll(&p,1,waiting.empty()?wait_ms:0)>0)for(int k=0;k<64;++k){uint8_t f[2048];const ssize_t n=read(tap,f,sizeof f);if(n<=0)break;if(drop())continue;
  if(!waiting.empty()||!card_ptr->deliver(f,uint32_t(n)))waiting.emplace_back(f,f+n);}
}
static bool tap_send(const uint8_t* f,uint32_t n){return nic_ptr->send(f,n);}
static uint32_t tap_receive(uint8_t* out,uint32_t cap){uint32_t got=0;while(!got&&nic_ptr->receive([&](const uint8_t* d,uint32_t n){if(n<=cap){memcpy(out,d,n);got=n;}})){}return got;}
static bool tap_link(){return nic_ptr->link_up();}
[[maybe_unused]] static bool idle(){pump(1);return false;}
// Opens the TAP interface `name`, puts the simulated card on it and starts lwIP.
static void tap_start(const char* name){
 tap=open("/dev/net/tun",O_RDWR|O_NONBLOCK);CHECK(tap>=0);
 ifreq ifr{};ifr.ifr_flags=IFF_TAP|IFF_NO_PI;strncpy(ifr.ifr_name,name,IFNAMSIZ-1);CHECK(ioctl(tap,TUNSETIFF,&ifr)==0);
 static SimCard card;static e1000::Nic<SimCard> nic;card_ptr=&card;nic_ptr=&nic;
 card.wire=[](const uint8_t* f,uint32_t n){if(drop())return;CHECK(write(tap,f,n)==ssize_t(n));};
 CHECK(nic.init(card));
 net::Driver d;d.send=tap_send;d.receive=tap_receive;d.link=tap_link;memcpy(d.mac,nic.mac,6);d.name="Intel PRO/1000 (e1000)";
 net::start(d);
}
