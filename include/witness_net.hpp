// MOKI 64 0.106.0: the calls of witness.hpp, over lwIP: ping to the router and to the Dell. Used by kernel/remote.inc and tests/net_loss.cpp.
#pragma once
#include "net.hpp"
#include "witness.hpp"
namespace rwcall{
constexpr uint16_t id=0x4d57;                                                    // not the number PING uses
struct Calls{
 witness::Witness wit;raw_pcb* pcb=nullptr;ip_addr_t dell{};
 static u8_t heard(void* me,raw_pcb*,pbuf* p,const ip_addr_t* from){
  Calls& c=*static_cast<Calls*>(me);ip_hdr ih;icmp_echo_hdr eh;
  if(pbuf_copy_partial(p,&ih,sizeof ih,0)!=sizeof ih||pbuf_copy_partial(p,&eh,sizeof eh,uint16_t(IPH_HL_BYTES(&ih)))!=sizeof eh)return 0;
  if(eh.type!=ICMP_ER||eh.id!=lwip_htons(id))return 0;
  if(ip_addr_eq(from,&c.dell))c.wit.answer(witness::Dell,lwip_ntohs(eh.seqno),sys_now());
  else if(ip4_addr_eq(ip_2_ip4(from),netif_ip4_gw(&net::nif)))c.wit.answer(witness::Router,lwip_ntohs(eh.seqno),sys_now());
  pbuf_free(p);return 1;}
 void one(const ip_addr_t& to,uint16_t nr){
  if(!pcb){pcb=raw_new(IP_PROTO_ICMP);if(!pcb)return;raw_recv(pcb,heard,this);raw_bind(pcb,IP_ADDR_ANY);}
  pbuf* p=pbuf_alloc(PBUF_IP,uint16_t(sizeof(icmp_echo_hdr)+16),PBUF_RAM);if(!p)return;
  auto* h=static_cast<icmp_echo_hdr*>(p->payload);h->type=ICMP_ECHO;h->code=0;h->chksum=0;h->id=lwip_htons(id);h->seqno=lwip_htons(nr);
  for(unsigned i=0;i<16;++i)reinterpret_cast<uint8_t*>(h+1)[i]=uint8_t('a'+i);
  h->chksum=inet_chksum(h,uint16_t(sizeof(icmp_echo_hdr)+16));raw_sendto(pcb,p,&to);pbuf_free(p);}
 // After wit.look() said so.
 void call(const ip_addr_t& to){
  dell=to;ip_addr_t gw;ip_addr_copy_from_ip4(gw,*netif_ip4_gw(&net::nif));
  if(!ip_addr_isany_val(gw))one(gw,wit.number());
  one(to,wit.number());}
};
}
