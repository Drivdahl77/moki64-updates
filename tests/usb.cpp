// Host test of the xHCI driver (kernel/usb.inc). A small simulated controller plays the hardware:
// it follows the command ring, the event ring, device and endpoint contexts, control transfers and
// an interrupt endpoint exactly as the driver programs them, and the test checks what the driver does.
// It cannot prove the real chip agrees with the model, only that the driver's own logic is sound.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <vector>
#include "../include/perf.hpp"
#define USB_HOST_TEST 1
static int checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)

struct Hhdm{uint64_t offset;};struct HhdmReq{Hhdm* response;};Hhdm hhdm{0};HhdmReq hd_req{&hhdm};
uint64_t tsc_per_ms=1000000;
struct Fb{unsigned width,height;};Fb fbs{1366,768};Fb* fb=&fbs;
int pointer_x=100,pointer_y=100,pointer_speed_halves=2;unsigned pointer_buttons=0,pointer_generation=0;int pointer_wheel=0;bool pointer_reverse_wheel=false;
std::string output;
char key(){return 0;}
void say(const char* s){output+=s;}
void log(const char*){}
void number(uint64_t n){output+=std::to_string(n);}
void hex_text(uint32_t v,unsigned digits,char* out){for(unsigned i=0;i<digits;++i)out[i]="0123456789ABCDEF"[(v>>(4*(digits-1-i)))&15];out[digits]=0;}
struct PciDevice{uint8_t bus,dev,fn,cls,sub,progif;uint16_t vendor,device;};
PciDevice pci_devices[64];unsigned pci_count=0;
void pci_scan(){}
uint32_t pci_read(uint8_t,uint8_t,uint8_t,uint8_t off){return off==0x10?0xfe000004u:off==0x14?0u:0u;}
void pci_write(uint8_t,uint8_t,uint8_t,uint8_t,uint32_t){}
uint64_t zeroed_page(){void* p=aligned_alloc(4096,4096);memset(p,0,4096);return uint64_t(p);}
alignas(4096) static uint8_t mmio[0x10000];
uint64_t map_mmio(uint64_t,uint64_t){return uint64_t(mmio);}

#include "../kernel/usb.inc"

// ---- the simulated controller ---------------------------------------------------------------------------
namespace sim{
using usbx::Trb;
unsigned ctx_size=64;
bool mouse_present=true,keyboard_only=false;unsigned ep0_mps=8;
bool serve_report_desc=true;                     // false: the mouse refuses to give its report descriptor (boot protocol fallback)
const uint8_t report_desc[52]={0x05,0x01,0x09,0x02,0xA1,0x01,0x09,0x01,0xA1,0x00,0x05,0x09,0x19,0x01,0x29,0x03,0x15,0x00,0x25,0x01,0x95,0x03,0x75,0x01,0x81,0x02,0x95,0x01,0x75,0x05,0x81,0x03,
 0x05,0x01,0x09,0x30,0x09,0x31,0x09,0x38,0x15,0x81,0x25,0x7F,0x75,0x08,0x95,0x03,0x81,0x06,0xC0,0xC0};
bool protocol_report=false;
uint64_t cmd_ptr=0,erst_base=0,erdp=0,dcbaa=0;uint32_t cmd_cycle=1;
unsigned ev_idx=0;uint32_t ev_cycle=1;bool running=false;
struct Slot{bool used=false;uint64_t bo=0,bi=0;uint32_t bo_cycle=1,bi_cycle=1;uint64_t ep0=0;uint32_t ep0_cycle=1;uint64_t intr=0;uint32_t intr_cycle=1;unsigned intr_dci=0;bool configured=false,protocol_boot=false;unsigned addressed=0;};
struct PortState{bool connected=false,enabled=false,prc=false,csc=false;};PortState ports[4];
Slot slots[8];unsigned next_slot=1;
unsigned commands_seen=0,evaluate_seen=0,configure_seen=0,transfers=0;
uint32_t* op(){return reinterpret_cast<uint32_t*>(mmio+0x20);}
uint64_t ev_base(){return *reinterpret_cast<uint64_t*>(erst_base);}
void post(uint32_t p0,uint32_t p1,uint32_t status,uint32_t control){
 Trb* ring=reinterpret_cast<Trb*>(ev_base());
 ring[ev_idx]={p0,p1,status,(control&~1u)|ev_cycle};
 if(++ev_idx==256){ev_idx=0;ev_cycle^=1;}
}
uint32_t* ctx(uint64_t base,unsigned i){return reinterpret_cast<uint32_t*>(base+uint64_t(i)*ctx_size);}
uint8_t device_desc[18]={18,1,0x10,0x01,0,0,0,8,0x6d,0x04,0x2a,0xc0,0,1,1,2,0,1};
uint8_t config_desc[34]={9,2,34,0,1,1,0,0xa0,50, 9,4,0,0,1,3,1,2,0, 9,0x21,0x11,0x01,0,1,0x22,52,0, 7,5,0x81,3,4,0,10};
// ---- a Bluetooth radio instead of a mouse (bt_mode) ----
bool bt_mode=false;unsigned expect_mps=4;
uint8_t bt_device_desc[18]={18,1,0x00,0x02,0xe0,1,1,64,0xda,0x0b,0x24,0xc0,0,1,1,2,3,1};
uint8_t bt_config_desc[39]={9,2,39,0,1,1,0,0xe0,100, 9,4,0,0,3,0xe0,1,1,0, 7,5,0x81,3,16,0,1, 7,5,0x82,2,64,0,0, 7,5,0x02,2,64,0,0};
std::vector<uint8_t> bt_stream;std::vector<std::vector<uint8_t>> bt_cmds;std::vector<uint8_t> fw_seen;unsigned fw_frags=0;bool fw_last=false;
unsigned bt_rom=1;
void bt_event(unsigned code,const std::vector<uint8_t>& p){bt_stream.push_back(uint8_t(code));bt_stream.push_back(uint8_t(p.size()));bt_stream.insert(bt_stream.end(),p.begin(),p.end());}
void bt_cc(unsigned op,std::vector<uint8_t> ret){std::vector<uint8_t> p={1,uint8_t(op),uint8_t(op>>8)};p.insert(p.end(),ret.begin(),ret.end());bt_event(0x0E,p);}
void bt_cs(unsigned op){bt_event(0x0F,{0,1,uint8_t(op),uint8_t(op>>8)});}
void bt_hci(const uint8_t* d,unsigned n){
 bt_cmds.push_back(std::vector<uint8_t>(d,d+n));
 const unsigned op=d[0]|(d[1]<<8);const unsigned pl=d[2];CHECK(n==3+pl);const uint8_t* p=d+3;
 if(op==0x1001)bt_cc(op,{0,8,0x0c,0,8,0x5d,0,0x21,0x88});
 else if(op==0xFC6D)bt_cc(op,{0,uint8_t(bt_rom)});
 else if(op==0xFC20){
  CHECK(pl>=2);const unsigned idx=p[0];++fw_frags;
  for(unsigned i=1;i<pl;++i)fw_seen.push_back(p[i]);
  if(idx&0x80)fw_last=true;
  bt_cc(op,{0,uint8_t(idx)});
 }
 else if(op==0x1009)bt_cc(op,{0,1,2,3,4,5,6});
 else if(op==0x0C03||op==0x0C01||op==0x0C45)bt_cc(op,{0});
 else if(op==0x0401){
  bt_cs(op);
  // one device by the short result with signal strength
  bt_event(0x22,{1, 0x10,0x20,0x30,0x40,0x50,0x60, 1,0, 0x04,0x04,0x24, 0x34,0x12, uint8_t(-50)});
  // one with a name in the extended result (a full 255 byte event)
  std::vector<uint8_t> e={1, 0xA1,0xA2,0xA3,0xA4,0xA5,0xA6, 1,0, 0x04,0x04,0x24, 0x78,0x56, uint8_t(-40)};
  const uint8_t eir[]={8,9,'S','P','E','A','K','E','R',2,1,6};e.insert(e.end(),eir,eir+sizeof eir);e.resize(255,0);
  bt_event(0x2F,e);
  // one without a name in the plain result; its name comes later
  bt_event(0x02,{1, 0xB1,0xB2,0xB3,0xB4,0xB5,0xB6, 1,0,0, 0x0c,0x02,0x5a, 0x11,0x22});
  bt_event(0x01,{0});
 }
 else if(op==0x0419){
  CHECK(pl==10&&(p[0]==0xB1||p[0]==0x10)&&(p[9]&0x80));
  bt_cs(op);
  std::vector<uint8_t> e={0, p[0],p[1],p[2],p[3],p[4],p[5]};const char* nm=p[0]==0x10?"Watch":"Old Phone";for(const char* c=nm;*c;++c)e.push_back(uint8_t(*c));e.resize(255,0);
  bt_event(0x07,e);
 }
 else if(op==0x1005)bt_cc(op,{0,0xFD,0x03,0x40,0x08,0x00,0x08,0x00});
 else if(op==0x0406){bt_cs(op);bt_event(0x05,{0,0x0b,0x00,0x16});}
 else if(op==0x0C56){bt_cc(op,{0});CHECK(pl==1&&p[0]==1);}
 else if(op==0x0405){CHECK(pl==13&&p[0]==0xA1);bt_cs(op);bt_event(0x03,{0,0x0b,0x00,p[0],p[1],p[2],p[3],p[4],p[5],1,0});}
 else if(op==0x0411){CHECK(pl==2&&p[0]==0x0b);bt_cs(op);bt_event(0x17,{0xA1,0xA2,0xA3,0xA4,0xA5,0xA6});}
 else if(op==0x040C){bt_cc(op,{0,0xA1,0xA2,0xA3,0xA4,0xA5,0xA6});bt_event(0x31,{0xA1,0xA2,0xA3,0xA4,0xA5,0xA6});}
 else if(op==0x040B){CHECK(pl==22);bt_cc(op,{0,0xA1,0xA2,0xA3,0xA4,0xA5,0xA6});bt_event(0x06,{0,0x0b,0x00});}
 else if(op==0x042B){CHECK(pl==9&&p[6]==3);bt_cc(op,{0,0xA1,0xA2,0xA3,0xA4,0xA5,0xA6});bt_event(0x32,{0xA1,0xA2,0xA3,0xA4,0xA5,0xA6,3,0,4});bt_event(0x33,{0xA1,0xA2,0xA3,0xA4,0xA5,0xA6,1,2,3,4});}
 else if(op==0x042C){bt_cc(op,{0,0xA1,0xA2,0xA3,0xA4,0xA5,0xA6});bt_event(0x36,{0,0xA1,0xA2,0xA3,0xA4,0xA5,0xA6});
  std::vector<uint8_t> k={0xA1,0xA2,0xA3,0xA4,0xA5,0xA6};for(unsigned i=0;i<16;++i)k.push_back(uint8_t(0x40+i));k.push_back(4);bt_event(0x18,k);bt_event(0x06,{0,0x0b,0x00});}
 else if(op==0x0413){CHECK(pl==3&&p[2]==1);bt_cs(op);bt_event(0x08,{0,0x0b,0x00,1});}
 else bt_cc(op,{1});
}
void bt_deliver(unsigned id){
 Slot& s=slots[id];
 while(!bt_stream.empty()){
  Trb* t=reinterpret_cast<Trb*>(s.intr);
  if((t->control&1)!=s.intr_cycle)return;
  const unsigned type=(t->control>>10)&63;
  if(type==6){s.intr=t->p0|(uint64_t(t->p1)<<32);if(t->control&2)s.intr_cycle^=1;continue;}
  CHECK(type==1);
  const unsigned room=t->status&0x1ffff;CHECK(room==16);
  const unsigned n=bt_stream.size()<room?unsigned(bt_stream.size()):room;
  memcpy(reinterpret_cast<void*>(t->p0|(uint64_t(t->p1)<<32)),bt_stream.data(),n);
  bt_stream.erase(bt_stream.begin(),bt_stream.begin()+n);
  const uint64_t where=s.intr;s.intr+=16;
  post(uint32_t(where),uint32_t(where>>32),(1u<<24)|(room-n),(32u<<10)|(s.intr_dci<<16)|(id<<24));
 }
}

// ---- the fake speaker: ACL data, L2CAP, AVDTP, and a check of every sound packet ----
std::vector<std::vector<uint8_t>> bi_queue;
struct Peer{unsigned sig_cid=0,media_cid=0,host_sig=0,host_media=0;unsigned conns=0;bool cfg_ok=false;unsigned packets=0,frames=0,bad=0;int seq=-1;bool opened=false,started=false,closed=false;uint8_t cfg[10];unsigned id=100;};
Peer peer;
void peer_send(unsigned cid,const std::vector<uint8_t>& payload){
 std::vector<uint8_t> a;const unsigned hv=11|(2u<<12);
 a.push_back(uint8_t(hv));a.push_back(uint8_t(hv>>8));
 const unsigned l=4+payload.size();a.push_back(uint8_t(l));a.push_back(uint8_t(l>>8));
 a.push_back(uint8_t(payload.size()));a.push_back(uint8_t(payload.size()>>8));a.push_back(uint8_t(cid));a.push_back(uint8_t(cid>>8));
 a.insert(a.end(),payload.begin(),payload.end());bi_queue.push_back(a);
}
void peer_sig(unsigned code,unsigned id,std::vector<uint8_t> d){std::vector<uint8_t> p={uint8_t(code),uint8_t(id),uint8_t(d.size()),uint8_t(d.size()>>8)};p.insert(p.end(),d.begin(),d.end());peer_send(1,p);}
void peer_acl(const uint8_t* a,unsigned n){
 CHECK(n>=8);const unsigned hv=a[0]|(a[1]<<8);CHECK((hv&0xfff)==11);const unsigned pb=(hv>>12)&3;CHECK(pb==2);
 const unsigned al=a[2]|(a[3]<<8);CHECK(al+4==n);
 const unsigned ll=a[4]|(a[5]<<8),cid=a[6]|(a[7]<<8);CHECK(ll+4==al);const uint8_t* d=a+8;
 if(cid==1){
  const unsigned code=d[0],id=d[1];const uint8_t* p=d+4;
  if(code==0x02){
   CHECK((p[0]|(p[1]<<8))==0x19);const unsigned scid=p[2]|(p[3]<<8);
   const unsigned mine=peer.conns==0?0x50:0x51;
   if(peer.conns==0)peer.host_sig=scid;else peer.host_media=scid;++peer.conns;
   peer_sig(0x03,id,{uint8_t(mine),0,uint8_t(scid),uint8_t(scid>>8),0,0,0,0});
   peer_sig(0x04,peer.id++,{uint8_t(scid),uint8_t(scid>>8),0,0});
  }else if(code==0x04){
   const unsigned dcid=p[0]|(p[1]<<8);CHECK(dcid==0x50||dcid==0x51);
   const unsigned host=dcid==0x50?peer.host_sig:peer.host_media;
   peer_sig(0x05,id,{uint8_t(host),uint8_t(host>>8),0,0,0,0});peer.cfg_ok=true;
  }else if(code==0x05){}
  else CHECK(false);
 }else if(cid==0x50){
  const unsigned lbl=d[0]>>4,sig=d[1];CHECK((d[0]&3)==0);
  const uint8_t h=uint8_t((lbl<<4)|2);
  if(sig==1)peer_send(peer.host_sig,{h,1,uint8_t(1<<2),0x08});
  else if(sig==2){CHECK(d[2]==(1<<2));peer_send(peer.host_sig,{h,2,1,0,7,6,0,0,0xFF,0xFF,2,53});}
  else if(sig==3){CHECK(d[2]==(1<<2)&&d[3]==(1<<2));for(unsigned i=0;i<10;++i)peer.cfg[i]=d[4+i];peer_send(peer.host_sig,{h,3});}
  else if(sig==6){peer.opened=true;peer_send(peer.host_sig,{h,6});}
  else if(sig==7){peer.started=true;peer_send(peer.host_sig,{h,7});}
  else if(sig==8){peer.closed=true;peer_send(peer.host_sig,{h,8});}
  else CHECK(false);
 }else if(cid==0x51){
  CHECK(ll>=13&&d[0]==0x80&&d[1]==0x60);
  const int seq=(d[2]<<8)|d[3];if(peer.seq>=0&&seq!=((peer.seq+1)&0xffff))++peer.bad;peer.seq=seq;
  const unsigned nf=d[12];if(nf!=5||ll!=13+nf*82)++peer.bad;
  for(unsigned i=0;i<nf&&13+i*82<ll;++i)if(d[13+i*82]!=0x9C)++peer.bad;
  ++peer.packets;peer.frames+=nf;
 }else CHECK(false);
 bt_event(0x13,{1,11,0,1,0});                                         // the radio's room for one more packet
}
void bo_process(unsigned id){
 Slot& s=slots[id];
 for(;;){
  Trb* t=reinterpret_cast<Trb*>(s.bo);
  if((t->control&1)!=s.bo_cycle)return;
  const unsigned type=(t->control>>10)&63;
  if(type==6){s.bo=t->p0|(uint64_t(t->p1)<<32);if(t->control&2)s.bo_cycle^=1;continue;}
  CHECK(type==1);
  const unsigned len=t->status&0x1ffff;
  const uint64_t where=s.bo;s.bo+=16;
  peer_acl(reinterpret_cast<const uint8_t*>(t->p0|(uint64_t(t->p1)<<32)),len);
  post(uint32_t(where),uint32_t(where>>32),(1u<<24),(32u<<10)|(4u<<16)|(id<<24));
 }
}
void bi_deliver(unsigned id){
 Slot& s=slots[id];
 while(!bi_queue.empty()){
  Trb* t=reinterpret_cast<Trb*>(s.bi);
  if((t->control&1)!=s.bi_cycle)return;
  const unsigned type=(t->control>>10)&63;
  if(type==6){s.bi=t->p0|(uint64_t(t->p1)<<32);if(t->control&2)s.bi_cycle^=1;continue;}
  CHECK(type==1);
  const unsigned room=t->status&0x1ffff;CHECK(room==1024);
  const std::vector<uint8_t>& a=bi_queue.front();CHECK(a.size()<=room);
  memcpy(reinterpret_cast<void*>(t->p0|(uint64_t(t->p1)<<32)),a.data(),a.size());
  const uint64_t where=s.bi;s.bi+=16;
  post(uint32_t(where),uint32_t(where>>32),(1u<<24)|(room-a.size()),(32u<<10)|(5u<<16)|(id<<24));
  bi_queue.erase(bi_queue.begin());
 }
}
void control_td(Slot& s,unsigned slot_id){
 // walk the endpoint 0 ring, one transfer descriptor at a time
 for(;;){
  Trb* t=reinterpret_cast<Trb*>(s.ep0);
  if((t->control&1)!=s.ep0_cycle)return;
  unsigned type=(t->control>>10)&63;
  if(type==6){s.ep0=t->p0|(uint64_t(t->p1)<<32);if(t->control&2)s.ep0_cycle^=1;continue;}
  CHECK(type==2);                                                       // a setup block
  const uint64_t setup=t->p0|(uint64_t(t->p1)<<32);
  const uint8_t bm=setup&0xff,req=(setup>>8)&0xff;const unsigned value=(setup>>16)&0xffff,len=(setup>>48)&0xffff;
  s.ep0+=16;
  auto advance=[&](){Trb* n=reinterpret_cast<Trb*>(s.ep0);if(((n->control>>10)&63)==6){/* handled in next loop */}};
  (void)advance;
  auto take=[&]()->Trb*{Trb* n=reinterpret_cast<Trb*>(s.ep0);while((((n->control>>10)&63)==6)&&(n->control&1)==s.ep0_cycle){s.ep0=n->p0|(uint64_t(n->p1)<<32);if(n->control&2)s.ep0_cycle^=1;n=reinterpret_cast<Trb*>(s.ep0);}
   CHECK((n->control&1)==s.ep0_cycle);s.ep0+=16;return n;};
  const uint8_t* src=nullptr;unsigned srclen=0;
  if(bm==0x80&&req==6){
   if((value>>8)==1){src=bt_mode?bt_device_desc:device_desc;srclen=18;}
   else if((value>>8)==2){src=bt_mode?bt_config_desc:config_desc;srclen=bt_mode?39:34;}
  }
  if(bm==0x81&&req==6&&(value>>8)==0x22){static const uint8_t junk[52]={0};if(serve_report_desc){src=report_desc;srclen=52;}else{src=junk;srclen=52;}}
  if(len){
   Trb* d=take();CHECK(((d->control>>10)&63)==3);
   const uint64_t buf=d->p0|(uint64_t(d->p1)<<32);
   if(bm==0x20){CHECK(bt_mode&&req==0&&len>=3);bt_hci(reinterpret_cast<const uint8_t*>(buf),len);src=nullptr;}
   else{
   CHECK(bm&0x80);
   CHECK(src);
   unsigned n=len<srclen?len:srclen;memcpy(reinterpret_cast<void*>(buf),src,n);
   if(&device_desc[0]==src&&ep0_mps!=8)reinterpret_cast<uint8_t*>(buf)[7]=uint8_t(ep0_mps);
   }
  }
  Trb* st=take();CHECK(((st->control>>10)&63)==4);
  CHECK(((st->control>>16)&1)==((len&&(bm&0x80))?0u:1u));                // the status stage runs the other way
  if(bm==0x00&&req==9)s.configured=true;
  if(bm==0x21&&req==0x0b){if(value==0)s.protocol_boot=true;else protocol_report=true;}
  ++transfers;
  if(st->control&(1u<<5)){
   const uint64_t where=s.ep0-16;
   post(uint32_t(where),uint32_t(where>>32),(1u<<24),(32u<<10)|(1u<<16)|(slot_id<<24));
  }
 }
}
void run_commands(){
 for(;;){
  Trb* t=reinterpret_cast<Trb*>(cmd_ptr);
  if((t->control&1)!=cmd_cycle)return;
  const unsigned type=(t->control>>10)&63;
  if(type==6){cmd_ptr=t->p0|(uint64_t(t->p1)<<32);if(t->control&2)cmd_cycle^=1;continue;}
  ++commands_seen;
  const uint64_t here=cmd_ptr;cmd_ptr+=16;
  unsigned code=1,slot_id=(t->control>>24)&255;
  if(type==23){}
  else if(type==9){slot_id=next_slot++;slots[slot_id].used=true;}
  else if(type==11){
   const uint64_t in=t->p0|(uint64_t(t->p1)<<32);
   Slot& s=slots[slot_id];CHECK(s.used);
   CHECK(ctx(in,0)[1]==3);                                              // slot and endpoint 0
   CHECK(((ctx(in,1)[0]>>27)&31)==1);
   const uint64_t out=reinterpret_cast<uint64_t*>(dcbaa)[slot_id];CHECK(out);
   for(unsigned i=0;i<8;++i)ctx(out,0)[i]=ctx(in,1)[i];
   for(unsigned i=0;i<8;++i)ctx(out,1)[i]=ctx(in,2)[i];
   ctx(out,0)[3]=(2u<<27)|slot_id;                                      // addressed, with an address
   s.ep0=(ctx(in,2)[2]&~15u)|(uint64_t(ctx(in,2)[3])<<32);s.ep0_cycle=ctx(in,2)[2]&1;CHECK(s.ep0_cycle==1);
   s.addressed=(ctx(in,2)[1]>>16)&0xffff;
  }else if(type==13){++evaluate_seen;const uint64_t in=t->p0|(uint64_t(t->p1)<<32);CHECK(ctx(in,0)[1]==2);slots[slot_id].addressed=(ctx(in,2)[1]>>16)&0xffff;}
  else if(type==12){
   ++configure_seen;
   const uint64_t in=t->p0|(uint64_t(t->p1)<<32);Slot& s=slots[slot_id];
   const uint32_t add=ctx(in,0)[1];CHECK(add&1);
   unsigned dci=0;for(unsigned i=2;i<32;++i)if(add&(1u<<i))dci=i;
   if(bt_mode){                                                         // the radio: interrupt IN (3), bulk OUT (4), bulk IN (5)
    CHECK(dci==5&&((add>>3)&7)==7);
    const uint32_t* e3=ctx(in,4);CHECK(((e3[1]>>3)&7)==7&&((e3[1]>>16)&0xffff)==16);
    s.intr=(e3[2]&~15u)|(uint64_t(e3[3])<<32);s.intr_cycle=e3[2]&1;s.intr_dci=3;
    const uint32_t* e4=ctx(in,5);CHECK(((e4[1]>>3)&7)==2);s.bo=(e4[2]&~15u)|(uint64_t(e4[3])<<32);s.bo_cycle=e4[2]&1;
    const uint32_t* e5=ctx(in,6);CHECK(((e5[1]>>3)&7)==6);s.bi=(e5[2]&~15u)|(uint64_t(e5[3])<<32);s.bi_cycle=e5[2]&1;
    CHECK(((ctx(in,1)[0]>>27)&31)==5);
    post(uint32_t(here),uint32_t(here>>32),(1u<<24),(33u<<10)|(slot_id<<24));
    continue;
   }
   CHECK(dci==3);                                                       // endpoint 1 IN
   CHECK(((ctx(in,1)[0]>>27)&31)==dci);
   const uint32_t* ep=ctx(in,dci+1);
   CHECK(((ep[1]>>3)&7)==7);                                            // interrupt IN
   CHECK(((ep[1]>>16)&0xffff)==expect_mps);
   s.intr=(ep[2]&~15u)|(uint64_t(ep[3])<<32);s.intr_cycle=ep[2]&1;s.intr_dci=dci;
  }else code=5;
  post(uint32_t(here),uint32_t(here>>32),(code<<24),(33u<<10)|(slot_id<<24));
 }
}
void wrote(uint64_t base,uint32_t off_in,uint32_t v){
 const uint32_t off=uint32_t(base+off_in-uint64_t(mmio));
 if(off==0x20){                                                         // USBCMD
  uint32_t* o=op();
  if(v&2){o[0]=v&~2u;o[1]=1;running=false;return;}
  o[1]=(v&1)?(o[1]&~1u):(o[1]|1u);running=v&1;
 }else if(off==0x20+0x18)cmd_ptr=(cmd_ptr&~0xffffffffull)|(v&~63u),cmd_cycle=v&1;
 else if(off==0x20+0x1c)cmd_ptr=(cmd_ptr&0xffffffffull)|(uint64_t(v)<<32);
 else if(off==0x20+0x30)dcbaa=(dcbaa&~0xffffffffull)|v;
 else if(off==0x20+0x34)dcbaa=(dcbaa&0xffffffffull)|(uint64_t(v)<<32);
 else if(off==0x630)erst_base=(erst_base&~0xffffffffull)|v;
 else if(off==0x634)erst_base=(erst_base&0xffffffffull)|(uint64_t(v)<<32);
 else if(off>=0x20+0x400&&off<0x20+0x400+0x10*4&&((off-0x20-0x400)%16)==0){
  const unsigned pn=(off-0x20-0x400)/16;PortState& ps=ports[pn];
  uint32_t* sc=reinterpret_cast<uint32_t*>(mmio+off);
  if(v&(1u<<4)){ps.enabled=true;ps.prc=true;}
  if(v&(1u<<21))ps.prc=false;
  if(v&(1u<<17))ps.csc=false;
  *sc=(ps.connected?1u:0u)|(ps.enabled?2u:0u)|(7u<<5)|(1u<<9)|(ps.enabled?(1u<<10):0u)|(ps.csc?(1u<<17):0u)|(ps.prc?(1u<<21):0u);
 }
 else if(off==0x800){run_commands();}
 else if(off>0x800&&off<0x800+4*8){
  const unsigned slot=(off-0x800)/4;Slot& s=slots[slot];CHECK(s.used);
  if(v==1){control_td(s,slot);if(bt_mode&&s.intr)bt_deliver(slot);}
  else if(bt_mode&&v==s.intr_dci)bt_deliver(slot);
  else if(bt_mode&&v==4){bo_process(slot);bi_deliver(slot);bt_deliver(slot);}
  else if(bt_mode&&v==5){bi_deliver(slot);}
 }
}
// Sends one mouse report to the driver's interrupt endpoint. Returns false if the driver gave it no block to fill.
bool mouse_report(const uint8_t* r,unsigned n){
 Slot* s=nullptr;unsigned id=0;for(unsigned i=1;i<8;++i)if(slots[i].used&&slots[i].intr){s=&slots[i];id=i;}
 if(!s)return false;
 for(;;){
  Trb* t=reinterpret_cast<Trb*>(s->intr);
  if((t->control&1)!=s->intr_cycle)return false;
  const unsigned type=(t->control>>10)&63;
  if(type==6){s->intr=t->p0|(uint64_t(t->p1)<<32);if(t->control&2)s->intr_cycle^=1;continue;}
  CHECK(type==1);
  memcpy(reinterpret_cast<void*>(t->p0|(uint64_t(t->p1)<<32)),r,n);
  const uint64_t where=s->intr;s->intr+=16;
  post(uint32_t(where),uint32_t(where>>32),(1u<<24)|(8-n),(32u<<10)|(s->intr_dci<<16)|(id<<24));
  return true;
 }
}
void init_registers(){
 memset(mmio,0,sizeof mmio);
 *reinterpret_cast<uint32_t*>(mmio+0)=0x01100020u;                     // CAPLENGTH 0x20, version 1.10
 *reinterpret_cast<uint32_t*>(mmio+4)=(4u<<24)|64u;                    // 4 ports, 64 slots
 *reinterpret_cast<uint32_t*>(mmio+8)=(2u<<27);                        // 2 scratchpad buffers
 *reinterpret_cast<uint32_t*>(mmio+0x10)=(0x40u<<16)|1u|4u;            // 64-bit, 64-byte contexts (set below), xECP at 0x100
 *reinterpret_cast<uint32_t*>(mmio+0x14)=0x800;
 *reinterpret_cast<uint32_t*>(mmio+0x18)=0x600;
 if(ctx_size==32)*reinterpret_cast<uint32_t*>(mmio+0x10)=(0x40u<<16)|1u;
 *reinterpret_cast<uint32_t*>(mmio+0x100)=1u|(1u<<8);                  // legacy support, next at +4 dwords... see below
 *reinterpret_cast<uint32_t*>(mmio+0x100)=1u|(4u<<8);                  // legacy support capability; next one 16 bytes on
 *reinterpret_cast<uint32_t*>(mmio+0x110)=2u|(0u<<8)|(2u<<24);         // supported protocol: USB 2, last
 *reinterpret_cast<uint32_t*>(mmio+0x118)=1u|(4u<<8);                  // ports 1 to 4
 op()[1]=1;                                                            // halted
 for(unsigned p=0;p<4;++p){ports[p]=PortState();ports[p].connected=(p==1||p==2);ports[p].csc=ports[p].connected;uint32_t* sc=reinterpret_cast<uint32_t*>(mmio+0x20+0x400+0x10*p);*sc=(ports[p].connected?1u|(1u<<17):0u)|(7u<<5)|(1u<<9);}  // ports 2 and 3 have devices
 for(auto& s:slots)s=Slot();next_slot=1;commands_seen=evaluate_seen=configure_seen=transfers=0;
 cmd_ptr=erst_base=dcbaa=0;cmd_cycle=1;ev_idx=0;ev_cycle=1;running=false;
}
}
void usbx::sim_wrote(uint64_t base,uint32_t off,uint32_t v){sim::wrote(base,off,v);}

// 0.102.0: a pretend Wi-Fi card that keeps sending while MOKI does something else. It takes the buffers from the ring by itself, as the controller does.
void wifi_card(){
 using namespace usbx;using usbx::aio;
 CHECK(X.running);output.clear();                                                 // the controller of the test before
 CHECK(aio.ro1.init(16)&&aio.ri1.init(128));for(auto& b:aio.rx)b=page();sim::slots[5].used=true;wf.dev.slot=5;wf.ok=true;aio.ready=true;wifi_hook=aic_event;aic_link.up=true;aic_qh=aic_qt=0;
 uint64_t at=aio.ri1.phys;uint32_t cycle=1;uint32_t sent=0,got=0,lost=0;
 const auto deliver=[&](unsigned frames,bool good){                                  // one delivery with some frames in it; false: no buffer
  Trb* t=reinterpret_cast<Trb*>(at);if((t->control&1)!=cycle)return false;
  if(((t->control>>10)&63)==6){cycle^=1;at=aio.ri1.phys;t=reinterpret_cast<Trb*>(at);if((t->control&1)!=cycle)return false;}
  uint8_t* b=reinterpret_cast<uint8_t*>(uint64_t(t->p0)|uint64_t(t->p1)<<32);unsigned n=0;
  for(unsigned k=0;k<frames;++k){const unsigned pay=46+unsigned(rand())%900,l=32+pay;uint8_t* f=b+n+60;memset(b+n,0,60+l);b[n]=uint8_t(l);b[n+1]=uint8_t(l>>8);f[0]=8;f[1]=2;f[24]=f[25]=0xaa;f[26]=3;f[30]=8;const uint32_t v=good?sent++:0;memcpy(f+32,&v,4);n+=(60+l+3)&~3u;}
  sim::post(uint32_t(at),uint32_t(at>>32),(good?13u:4u)<<24|(4096-n),32u<<10|5u<<24|uint32_t(AIC_DCI_I1)<<16);at+=16;return true;};
 uint8_t out[1600];const auto drain=[&](unsigned most){for(unsigned i=0;i<most;++i){const uint32_t n=aic_net_receive(out,sizeof out);if(!n)return;uint32_t v;memcpy(&v,out+14,4);CHECK(n>=60&&out[12]==8&&v==got);++got;}};
 drain(1);CHECK(aio.line.out==48);
 for(int round=0;round<30000;++round){
  for(int k=rand()%30;k--;)if(!deliver(1+unsigned(rand())%4,rand()%50))++lost;           // meanwhile nobody listens
  aic_last_ka=perf::ticks();if(!(rand()%3))usb_tick();                                                             // the mouse's turn collects them too
  drain(unsigned(rand())%200);}
 drain(100000);CHECK(got==sent&&!aic_rx_drop&&aio.line.most>20&&aio.line.out==48);
 // a whole TCP window (32 pieces) during one long drawing
 lost=0;for(int k=0;k<32;++k)if(!deliver(1,true))++lost;CHECK(!lost);drain(1000);CHECK(got==sent);
 for(int k=0;k<60;++k)if(!deliver(1,true))++lost;CHECK(lost==12);drain(1000);CHECK(got==sent&&aio.line.most==48);     // 48 is the end of it
 {const uint8_t r[9]={0,0,0,0,7,0,0,0,uint8_t(-63)};aic_air.answer(r,9);}
 lag_wifi(false);CHECK(output.find("MAY DOZE; SIGNAL -63, WEAKEST -63 (-40 STRONG, -80 WEAK); FAILED 7, MOST 7")!=std::string::npos);CHECK(output.find("UP TO 48 OF 48")!=std::string::npos);lag_wifi(true);CHECK(!aio.line.most);
 sim::slots[5].used=false;aio.ready=false;wifi_hook=nullptr;wf.ok=false;aic_link.up=false;
 printf("Wi-Fi card: %u frames, none lost\n",got);
}
int main(){
 {// the driver starts itself at boot, without printing a word
  usbx::X=usbx::Controller();output.clear();sim::ctx_size=64;sim::init_registers();pointer_x=100;pointer_y=100;pointer_buttons=0;pointer_generation=0;
  pci_devices[0]={0,3,0,0x0c,0x03,0x30,0x1022,0x15e5};pci_count=1;sim::ep0_mps=8;
  usb_boot();
  CHECK(output.empty());CHECK(usbx::X.running&&usbx::X.mouse);
  uint8_t rq[3]={0,4,4};CHECK(sim::mouse_report(rq,3));usb_tick();CHECK(pointer_x==104&&pointer_y==104);
  output.clear();cmd_usb();CHECK(output.find("ALREADY RUNNING")!=std::string::npos);
  wifi_card();
  // no controller at all: boot goes on quietly
  usbx::X=usbx::Controller();output.clear();pci_count=0;usb_boot();CHECK(output.empty()&&!usbx::X.running);
 }
 for(unsigned size:{64u,32u}){
  usbx::X=usbx::Controller();output.clear();sim::ctx_size=size;sim::init_registers();pointer_x=100;pointer_y=100;pointer_buttons=0;pointer_generation=0;
  pci_devices[0]={0,3,0,0x0c,0x03,0x30,0x1022,0x15e5};pci_count=1;
  sim::ep0_mps=8;
  cmd_usb();
  if(!usbx::X.running)fprintf(stderr,"%s\n",output.c_str());
  CHECK(usbx::X.running);
  CHECK(output.find("CONTROLLER STARTED")!=std::string::npos);
  CHECK(output.find("DEVICE 046D:C02A")!=std::string::npos);
  CHECK(output.find("(HID MOUSE)")!=std::string::npos);
  CHECK(output.find("A USB MOUSE IS NOW IN USE")!=std::string::npos);
  CHECK(usbx::X.mouse&&sim::configure_seen==1&&sim::slots[1].configured&&!sim::slots[1].protocol_boot&&sim::protocol_report&&usbx::X.report_mode&&usbx::X.map.ws==8);
  // two devices were set up (ports 2 and 3); only the first mouse is used
  CHECK(sim::next_slot==3);
  CHECK(sim::evaluate_seen==0);
  // reports
  int x0=pointer_x,y0=pointer_y;unsigned g0=pointer_generation;
  uint8_t r1[3]={1,5,uint8_t(-3)};
  CHECK(sim::mouse_report(r1,3));usb_tick();
  CHECK(pointer_x==x0+5&&pointer_y==y0-3&&pointer_buttons==1&&pointer_generation==g0+1);
  uint8_t r2[3]={2,uint8_t(-10),20};
  CHECK(sim::mouse_report(r2,3));usb_tick();
  CHECK(pointer_x==x0-5&&pointer_y==y0+17&&pointer_buttons==2);
  // the scroll wheel (report protocol): up is positive, the Control Panel's "reverse" flips it
  {int xs=pointer_x;pointer_wheel=0;uint8_t rw[4]={0,0,0,1};CHECK(sim::mouse_report(rw,4));usb_tick();CHECK(pointer_wheel==1&&pointer_x==xs);
   uint8_t rw2[4]={0,0,0,uint8_t(-2)};CHECK(sim::mouse_report(rw2,4));usb_tick();CHECK(pointer_wheel==-1);
   pointer_reverse_wheel=true;pointer_wheel=0;CHECK(sim::mouse_report(rw,4));usb_tick();CHECK(pointer_wheel==-1);pointer_reverse_wheel=false;pointer_wheel=0;
   pointer_x=xs;}
  // far more reports than the ring holds: the ring must wrap and keep working
  for(int i=0;i<200;++i){uint8_t r[3]={0,1,1};CHECK(sim::mouse_report(r,3));usb_tick();}
  CHECK(pointer_x==x0-5+200&&pointer_y==y0+17+200);
  // clamped at the screen's edge
  for(int i=0;i<300;++i){uint8_t r[3]={0,127,127};CHECK(sim::mouse_report(r,3));usb_tick();}
  CHECK(pointer_x==int(fb->width)-1&&pointer_y==int(fb->height)-1);
  CHECK(usbx::X.mouse_reports==505);
  // running the command again says so
  output.clear();cmd_usb();CHECK(output.find("ALREADY RUNNING")!=std::string::npos);
  // the loose end: a second controller start after events piled up
  for(unsigned i=0;i<400;++i){
   // 400 commands wrap the command ring and the event ring
   const unsigned code=usbx::command(0,(23u<<10));CHECK(code==1);
  }
 }
 // a mouse that will not give its report descriptor: boot protocol, no wheel, and it still moves the pointer
 {usbx::X=usbx::Controller();output.clear();sim::ctx_size=64;sim::init_registers();sim::serve_report_desc=false;sim::protocol_report=false;pointer_x=100;pointer_y=100;pointer_wheel=0;pci_count=1;
  cmd_usb();CHECK(usbx::X.mouse&&!usbx::X.report_mode&&sim::slots[1].protocol_boot);
  uint8_t rb[3]={0,3,4};CHECK(sim::mouse_report(rb,3));usb_tick();CHECK(pointer_x==103&&pointer_y==104&&pointer_wheel==0);
  sim::serve_report_desc=true;}
 // a device whose endpoint 0 packets are 64 bytes: the driver must correct the controller's idea
 {usbx::X=usbx::Controller();output.clear();sim::ctx_size=64;sim::init_registers();sim::ep0_mps=64;pci_count=1;
  cmd_usb();CHECK(sim::evaluate_seen>=1&&usbx::X.mouse);}
 // no mouse among the devices: nothing is started
 {usbx::X=usbx::Controller();output.clear();sim::ctx_size=64;sim::init_registers();sim::ep0_mps=8;  sim::config_desc[9+7]=1;                                              // make the interface a keyboard
  cmd_usb();CHECK(!usbx::X.mouse&&output.find("NO USB MOUSE WAS FOUND")!=std::string::npos&&output.find("(HID KEYBOARD)")!=std::string::npos);
  sim::config_desc[9+7]=2;}
 // a controller that never answers: the driver gives up with a message instead of hanging
 {usbx::X=usbx::Controller();output.clear();sim::ctx_size=64;sim::init_registers();pci_count=1;
  *reinterpret_cast<uint32_t*>(mmio+0)=0xffffffffu;                     // a dead register block
  cmd_usb();CHECK(output.find("REGISTERS LOOK WRONG")!=std::string::npos&&!usbx::X.running);}
 // the Bluetooth radio: firmware download, start-up questions, inquiry with names
 {usbx::X=usbx::Controller();usbx::bt=usbx::BtCard();usbx::bio=usbx::BtIo();output.clear();sim::ctx_size=64;sim::init_registers();pci_count=1;
  sim::bt_mode=true;sim::expect_mps=16;sim::ports[2].connected=false;sim::ports[2].csc=false;
  cmd_usb();
  CHECK(usbx::X.running&&usbx::bt.ok&&usbx::bt.dci==3&&usbx::bt.mps==16);
  CHECK(output.find("DEVICE 0BDA:C024")!=std::string::npos&&output.find("TYPE BT TO START IT")!=std::string::npos);
  output.clear();cmd_bt(0);
  if(output.find("DONE. SEND A PHOTO")==std::string::npos)fprintf(stderr,"%s\n",output.c_str());
  CHECK(output.find("RADIO ROM VERSION 1")!=std::string::npos);
  CHECK(output.find("SUBVERSION 8821")!=std::string::npos);
  CHECK(output.find("RADIO ADDRESS: 06:05:04:03:02:01")!=std::string::npos);
  CHECK(output.find("RADIO IS UP")!=std::string::npos);
  { static const uint8_t expect[]={130,183,14,238,127,26,80,57,190,240,126,194,52,127,6,110,208,143,93,199,81,36,71,227,64,67,0,2,107,110,84,85,148,160,101,104,93,100,196,152,11,184,212,84,74,135,33,169,154,1,173,33,158,181,156,246,161,94,246,241,90,29,131,11,183,206,9,214,187,192,4,231,23,92,100,60,125,236,176,181,128,236,55,188,151,18,221,46,106,174,185,75,174,141,47,159,162,156,90,40,76,158,247,82,24,41,207,16,121,176,128,233,215,74,28,16,252,171,106,66,67,211,54,86,222,190,76,30,215,150,72,232,86,232,249,162,245,140,149,240,206,75,57,193,91,255,173,92,45,251,139,184,32,182,17,156,186,143,248,135,150,174,91,5,242,128,166,140,237,147,182,178,140,176,209,179,88,230,186,171,72,85,101,185,244,144,40,213,87,215,154,138,14,100,81,225,92,112,92,21,241,115,84,27,68,56,162,92,247,99,18,212,238,179,194,36,104,121,191,0,179,207,142,209,58,191,18,154,48,151,173,150,180,66,214,209,189,239,72,80,195,244,101,68,46,179,0,195,55,166,72,166,192,219,221,115,252,149,245,194,196,81,133,154,254,128,212,10,163,157,251,146,73,244,12,62,227,125,150,20,69,200,6,245,140,124,242,18,125,250,137,79,146,150,252,243,60,8,64,153,144,172,151,13,237,179,184,67,18,1,129,233,55,97,7,219,218,246,197,243,200,100,151,238,33,155,1,221,146,241,159,73,84,244,254,169,78,217,24,35,117,136,43,32,13,170,219,35,207,249,25,63,62,112,56,68,149,224,76,93,94,211,82,34,109,22,55,194,36,143,29,60,204,68,5,221,46,161,250,250,180,191,28,70,150,77,148,112,134,32,120,130,145,68,120,190,232,199,91,67,9,174,43,18,46,63,232,122,199,236,245,165,55,15,196,27,77,219,114,59,42,251,108,71,192,181,120,148,170,178,197,193,69,183,151,221,185,18,110,92,202,32,49,18,16,95,103,100,20,250,246,178,0,218,240,153,219,165,238,236,51,98,79,81,36,191,197,240,77,130,56,142,82,146,120,16,246,16,176,188,161,30,11,233,241,79,60,166,149,232,122,83,17,102,12,118,40,205,186,159,94,239,185,144,34,239,83,123,89,106,22,220,138,3,236,31,231,210,86,23,17,179,48,36,121,251,47,241,27,124,25,254,203,30,24,130,208,228,156,26,19,99,91,206,96,119,43,160,55,44,82,38,109,8,225,183,249,216,192,67,6,157,229,114,59,71,159,247,44,134,206,160,67,66,41,241,125,43,219,125,141,31,252,127,24,102,146,191,50,36,215,160,194,0,146,67,152,240,184,117,48,49,50,51,52,53,54,55,56,57};
    CHECK(sim::fw_seen.size()==sizeof expect&&memcmp(sim::fw_seen.data(),expect,sizeof expect)==0);
    CHECK(sim::fw_last&&sim::fw_frags==(sizeof expect+251)/252); }
  CHECK(output.find("FOUND 3 BLUETOOTH DEVICE(S)")!=std::string::npos);
  CHECK(output.find("60:50:40:30:20:10  CLASS 240404 (AUDIO)  SIGNAL -50  \"Watch\"")!=std::string::npos);
  CHECK(output.find("A6:A5:A4:A3:A2:A1  CLASS 240404 (AUDIO)  SIGNAL -40  \"SPEAKER\"")!=std::string::npos);
  CHECK(output.find("B6:B5:B4:B3:B2:B1  CLASS 5A020C")!=std::string::npos&&output.find("\"Old Phone\"")!=std::string::npos);
  CHECK(usbx::bio.lost==0&&usbx::bio.errs==0&&usbx::bio.events>=10);
  // the second run keeps the radio up: no second firmware download
  unsigned frags=sim::fw_frags;output.clear();cmd_bt(0);CHECK(sim::fw_frags==frags&&output.find("FOUND 3")!=std::string::npos);
  // connect and pair with the speaker (the strongest audio device is the one named SPEAKER)
  output.clear();cmd_bt(1);
  if(output.find("LINK IS ENCRYPTED")==std::string::npos)fprintf(stderr,"%s\n",output.c_str());
  CHECK(output.find("CONNECTING TO A6:A5:A4:A3:A2:A1")!=std::string::npos&&output.find("CONNECTED (LINK 11)")!=std::string::npos);
  CHECK(output.find("JUST WORKS")!=std::string::npos&&output.find("PAIRED. LINK KEY KEPT")!=std::string::npos&&output.find("LINK IS ENCRYPTED")!=std::string::npos);
  CHECK(output.find("THE SPEAKER IS PAIRED")!=std::string::npos);
  CHECK(usbx::bt_keys[0].have&&usbx::bt_keys[0].key[0]==0x40&&usbx::bt_keys[0].key[15]==0x4f);
  // the whole way to sound: audio channels, stream set-up, and a short tone made of SBC frames
  {sim::peer=sim::Peer();sim::bi_queue.clear();usbx::bt_tone_ms=300;output.clear();cmd_bt(2);
   if(output.find("SENT")==std::string::npos||sim::peer.bad)fprintf(stderr,"%s\n",output.c_str());
   CHECK(output.find("PLAYING A TEST TONE")!=std::string::npos&&output.find("SOUND PACKETS")!=std::string::npos);
   CHECK(sim::peer.opened&&sim::peer.started&&sim::peer.closed&&sim::peer.conns==2&&sim::peer.bad==0);
   CHECK(sim::peer.packets>=10&&sim::peer.frames==sim::peer.packets*5);
   CHECK(sim::peer.cfg[2]==7&&sim::peer.cfg[4]==0&&sim::peer.cfg[5]==0&&sim::peer.cfg[6]==0x22&&sim::peer.cfg[7]==0x15&&sim::peer.cfg[8]==35&&sim::peer.cfg[9]==35);
   CHECK(output.find("DID YOU HEAR A TONE")!=std::string::npos);}
  sim::bt_mode=false;sim::expect_mps=4;
 }
 printf("USB driver tests passed: %d checks\n",checks);
 return 0;
}
