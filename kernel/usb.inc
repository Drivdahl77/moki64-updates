// USB, stage 2 (0.29.1): the xHCI (USB 3) controller driver. The console command USB takes the
// controller from the firmware, starts it, sets up every device on the root ports, lists them, and
// starts using the first USB mouse it finds (boot protocol). USB keyboards, hubs and other devices
// come in later stages. Everything is polled; every wait has a time-out. Included from kernel/net.inc,
// after map_mmio, the PCI scan and the clock.

namespace usbx{
bool quiet=false;                                        // true while the driver starts itself at boot
char record[3072];unsigned record_len=0;                  // everything the start-up scan said, kept so USB can show it again
void keep(const char* s){while(*s&&record_len+1<sizeof(record))record[record_len++]=*s++;record[record_len]=0;}
void usay(const char* s){keep(s);if(!quiet)say(s);}
void unum(unsigned long long v){char t[24];unsigned n=0;unsigned long long x=v;char r[24];do{r[n++]=char('0'+x%10);x/=10;}while(x);for(unsigned i=0;i<n;++i)t[i]=r[n-1-i];t[n]=0;keep(t);if(!quiet)number(v);}
struct Trb{uint32_t p0,p1,status,control;};
#include "hidmouse.inc"
#ifdef USB_HOST_TEST
void sim_wrote(uint64_t base,uint32_t off,uint32_t v);      // tests/usb.cpp plays the controller
#endif
inline uint32_t rd(uint64_t base,uint32_t off){return *reinterpret_cast<volatile uint32_t*>(base+off);}
inline void wr(uint64_t base,uint32_t off,uint32_t v){*reinterpret_cast<volatile uint32_t*>(base+off)=v;
#ifdef USB_HOST_TEST
 sim_wrote(base,off,v);
#endif
}
inline void wr64(uint64_t base,uint32_t off,uint64_t v){wr(base,off,uint32_t(v));wr(base,off+4,uint32_t(v>>32));}
inline void fence(){asm volatile("":::"memory");}
void pause_ms(unsigned ms){const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();while(perf::ticks()-start<per*ms)asm volatile("pause");}
bool wait_for(uint64_t base,uint32_t off,uint32_t mask,uint32_t want,unsigned ms){
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 for(;;){
  if((rd(base,off)&mask)==want)return true;
  if(perf::ticks()-start>per*ms)return false;
  asm volatile("pause");
 }
}
const char* speed_name(unsigned s){
 switch(s){case 1:return "FULL SPEED";case 2:return "LOW SPEED";case 3:return "HIGH SPEED";case 4:return "SUPERSPEED";case 5:return "SUPERSPEED+";default:return "SPEED ?";}
}
inline uint8_t* virt(uint64_t phys){return reinterpret_cast<uint8_t*>(phys+hd_req.response->offset);}
uint64_t page(){return zeroed_page();}      // one zeroed 4 KiB page, physical address (0 if none)

// A ring of transfer request blocks with a link block at the end.
struct Ring{
 uint64_t phys=0;Trb* trb=nullptr;unsigned size=0,idx=0;uint32_t cycle=1;
 bool init(unsigned n){phys=page();if(!phys)return false;trb=reinterpret_cast<Trb*>(virt(phys));size=n;idx=0;cycle=1;
  trb[size-1]={uint32_t(phys),uint32_t(phys>>32),0,(6u<<10)|2u};return true;}   // link back to the start, toggle cycle
 uint64_t here()const{return phys+uint64_t(idx)*16;}
 void push(uint64_t param,uint32_t status,uint32_t control){
  Trb& t=trb[idx];t.p0=uint32_t(param);t.p1=uint32_t(param>>32);t.status=status;fence();t.control=control|cycle;fence();
  if(++idx==size-1){trb[idx].control=(6u<<10)|2u|cycle;fence();idx=0;cycle^=1;}
 }
};

struct Controller{
 uint64_t base=0,op=0,rt=0,db=0;unsigned ports=0,slots=0,ctx=32;
 uint64_t dcbaa=0;Ring cmd;
 uint64_t erst=0,evring=0;unsigned evidx=0;uint32_t evcycle=1;
 uint64_t buf=0;               // a page for descriptors
 bool running=false;
 // the mouse
 bool mouse=false;unsigned mouse_slot=0,mouse_dci=0;Ring mouse_ring;uint64_t mouse_buf=0;unsigned mouse_len=8;
 uint8_t last_buttons=0;int rem_x=0,rem_y=0;
 MouseMap map;bool report_mode=false;      // report protocol (with the wheel) when the mouse's descriptor could be read
 uint64_t mouse_reports=0;
};
Controller X;
const char* why="";

// ---- events -------------------------------------------------------------------------------------------
bool next_event(Trb& out){
 Trb* ring=reinterpret_cast<Trb*>(virt(X.evring));
 Trb t=ring[X.evidx];
 if((t.control&1)!=X.evcycle)return false;
 out=t;
 if(++X.evidx==256){X.evidx=0;X.evcycle^=1;}
 wr64(X.rt,0x38,(X.evring+uint64_t(X.evidx)*16)|8);                  // ERDP, clearing the busy flag
 return true;
}
void mouse_report(const uint8_t* r){
 ++X.mouse_reports;
 unsigned b=0;int dx=0,dy=0,wh=0;
 if(X.report_mode){if(!hid_mouse_apply(X.map,r,X.mouse_len,b,dx,dy,wh))return;}
 else{b=r[0]&7u;dx=int(int8_t(r[1]));dy=int(int8_t(r[2]));}
 b&=7u;
 const int sx=dx*pointer_speed_halves+X.rem_x,sy=dy*pointer_speed_halves+X.rem_y;
 dx=sx/2;dy=sy/2;X.rem_x=sx-dx*2;X.rem_y=sy-dy*2;
 pointer_x+=dx;pointer_y+=dy;
 if(pointer_x<0)pointer_x=0;if(pointer_y<0)pointer_y=0;
 if(pointer_x>=int(fb->width))pointer_x=int(fb->width)-1;
 if(pointer_y>=int(fb->height))pointer_y=int(fb->height)-1;
 if(wh)pointer_wheel+=pointer_reverse_wheel?-wh:wh;                       // USB: positive = wheel turned up
 pointer_buttons=uint8_t(b);++pointer_generation;
}
void queue_mouse(){
 uint8_t* mb=virt(X.mouse_buf);for(unsigned i=0;i<64;++i)mb[i]=0;               // a short report must not show old bytes
 X.mouse_ring.push(X.mouse_buf,X.mouse_len,(1u<<10)|(1u<<5)|(1u<<2));   // normal block, interrupt on completion, short packet ok
 wr(X.db,4*X.mouse_slot,X.mouse_dci);
}
// A transfer event for the mouse? Handle it and ask for the next report.
unsigned dbg_xcount=0,dbg_xcode=0,dbg_xdci=0;uint32_t dbg_xptr=0;    // the last transfer event of any kind (USB SWITCH's report)
bool (*bt_hook)(const Trb&)=nullptr;                     // the Bluetooth radio's events go here (set by bt.inc)
bool (*wifi_hook)(const Trb&)=nullptr;                   // the Wi-Fi card's transfers go here (set by aic.inc)
void handle_transfer(const Trb& t){
 if(bt_hook&&bt_hook(t))return;
 if(wifi_hook&&wifi_hook(t))return;
 const unsigned slot=t.control>>24,dci=(t.control>>16)&31,code=t.status>>24;
 ++dbg_xcount;dbg_xcode=code;dbg_xdci=dci;dbg_xptr=t.p0;
 if(X.mouse&&slot==X.mouse_slot&&dci==X.mouse_dci){
  if(code==1||code==13){mouse_report(virt(X.mouse_buf));queue_mouse();}
  else{X.mouse=false;why="MOUSE STOPPED ANSWERING";}
 }
}
// Waits for a command completion; returns the TRB, or false on a time-out.
bool wait_event(unsigned type,Trb& out,unsigned ms){
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 for(;;){
  Trb t;
  while(next_event(t)){
   const unsigned ty=(t.control>>10)&63;
   if(ty==type){out=t;return true;}
   if(ty==32)handle_transfer(t);
  }
  if(perf::ticks()-start>per*ms)return false;
  asm volatile("pause");
 }
}
// Sends a command; returns the completion code (1 = success), or 0 on a time-out. `slot_out` gets the slot id.
unsigned command(uint64_t param,uint32_t control,unsigned* slot_out=nullptr){
 X.cmd.push(param,0,control);
 wr(X.db,0,0);
 Trb t;
 if(!wait_event(33,t,1500))return 0;
 if(slot_out)*slot_out=t.control>>24;
 return t.status>>24;
}

// ---- one device ---------------------------------------------------------------------------------------
struct Device{
 unsigned port=0,speed=0,slot=0;Ring ep0;uint64_t out_ctx=0,in_ctx=0;
};
// A control transfer on endpoint 0. `data` is in X.buf. Returns the completion code (1 or 13 = good), 0 on a time-out.
unsigned control(Device& d,uint8_t type,uint8_t req,uint16_t value,uint16_t index,uint16_t length){
 const bool in=type&0x80;
 const uint64_t setup=uint64_t(type)|(uint64_t(req)<<8)|(uint64_t(value)<<16)|(uint64_t(index)<<32)|(uint64_t(length)<<48);
 const unsigned trt=length?(in?3u:2u):0u;
 d.ep0.push(setup,8,(2u<<10)|(1u<<6)|(trt<<16));
 if(length)d.ep0.push(X.buf,length,(3u<<10)|(in?1u<<16:0u));
 d.ep0.push(0,0,(4u<<10)|(1u<<5)|((length&&in)?0u:(1u<<16)));
 wr(X.db,4*d.slot,1);
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 for(;;){
  Trb t;
  while(next_event(t)){
   const unsigned ty=(t.control>>10)&63;
   if(ty==32){
    if((t.control>>24)==d.slot&&((t.control>>16)&31)==1)return t.status>>24;
    handle_transfer(t);
   }
  }
  if(perf::ticks()-start>per*1500)return 0;
  asm volatile("pause");
 }
}
inline uint32_t* ctx_at(uint64_t base_phys,unsigned index){return reinterpret_cast<uint32_t*>(virt(base_phys)+uint64_t(index)*X.ctx);}
unsigned fls(unsigned v){unsigned n=0;while(v){++n;v>>=1;}return n;}

// Resets a root port and returns true if a device is now enabled there. The speed comes back in d.speed.
bool reset_port(Device& d){
 const uint32_t off=0x400+0x10*(d.port-1);
 constexpr uint32_t keep=0x0e01c3e0u;                                       // state bits that are safe to write back
 uint32_t sc=rd(X.op,off);
 wr(X.op,off,(sc&keep)|(1u<<4)|(1u<<9));                                    // port reset, power on
 if(!wait_for(X.op,off,1u<<21,1u<<21,800)){why="PORT RESET DID NOT FINISH";return false;}
 sc=rd(X.op,off);
 wr(X.op,off,(sc&keep)|(1u<<21)|(1u<<17));                                  // clear the reset-done and connect-change flags
 pause_ms(20);
 sc=rd(X.op,off);
 if(!(sc&2)){why="PORT DID NOT ENABLE";return false;}
 d.speed=(sc>>10)&15;return true;
}
bool setup_device(Device& d){
 unsigned slot=0;
 unsigned code=command(0,(9u<<10),&slot);
 if(code!=1||!slot||slot>X.slots){why="ENABLE SLOT FAILED";return false;}
 d.slot=slot;
 d.out_ctx=page();d.in_ctx=page();
 if(!d.out_ctx||!d.in_ctx||!d.ep0.init(64)){why="OUT OF MEMORY";return false;}
 reinterpret_cast<uint64_t*>(virt(X.dcbaa))[slot]=d.out_ctx;
 const unsigned mps=d.speed==2?8:d.speed==1?8:d.speed==3?64:512;
 uint32_t* ic=ctx_at(d.in_ctx,0);
 ic[1]=(1u<<0)|(1u<<1);                                                    // add the slot and endpoint 0 contexts
 uint32_t* sl=ctx_at(d.in_ctx,1);
 sl[0]=(d.speed<<20)|(1u<<27);
 sl[1]=uint32_t(d.port)<<16;
 uint32_t* e0=ctx_at(d.in_ctx,2);
 e0[1]=(3u<<1)|(4u<<3)|(mps<<16);
 e0[2]=uint32_t(d.ep0.phys)|1u;e0[3]=uint32_t(d.ep0.phys>>32);
 e0[4]=8;
 code=command(d.in_ctx,(11u<<10)|(slot<<24));
 if(code!=1){why=code?"ADDRESS DEVICE FAILED":"ADDRESS DEVICE TIMED OUT";return false;}
 // the first 8 bytes of the device descriptor say how big endpoint 0's packets are
 code=control(d,0x80,6,0x0100,0,8);
 if(code!=1&&code!=13){why="FIRST DESCRIPTOR FAILED";return false;}
 const unsigned real=d.speed>=4?(1u<<virt(X.buf)[7]):virt(X.buf)[7];
 if(d.speed<4&&real&&real!=mps&&(real==8||real==16||real==32||real==64)){
  ic=ctx_at(d.in_ctx,0);ic[1]=(1u<<1);ic[0]=0;
  e0=ctx_at(d.in_ctx,2);e0[1]=(3u<<1)|(4u<<3)|(real<<16);
  command(d.in_ctx,(13u<<10)|(slot<<24));
 }
 return true;
}

void say_hex(uint32_t v,unsigned digits){char t[12];hex_text(v,digits,t);usay(t);}
// The Wi-Fi card starts life as a fake USB drive (A69C:5721). The scan remembers it so USB SWITCH can use it.
struct Stash{bool ok=false;unsigned port=0;Device dev;unsigned bout=0,bin=0,mps=512;};
Stash aic;
// The same card after USB SWITCH: 368B:88DF, two bulk OUT and two bulk IN channels (1 = Wi-Fi data, 2 = commands).
struct WifiCard{bool ok=false,awake=false;unsigned port=0;Device dev;unsigned out_ep[3]={0,0,0},in_ep[3]={0,0,0},out_mps[3]={0,0,0},in_mps[3]={0,0,0};};
WifiCard wf;
// The laptop's Bluetooth radio (Realtek 0BDA:C024): HCI events come on one interrupt channel, commands go on the control channel.
struct BtCard{bool ok=false;unsigned port=0;Device dev;unsigned cfgvalue=1,dci=3,mps=16,interval=1,bi_dci=0,bo_dci=0,bi_mps=64,bo_mps=64;};
BtCard bt;
void stick_add(Device& d,unsigned cfgvalue,unsigned iface,unsigned in,unsigned in_mps,unsigned out,unsigned out_mps);   // usbdisk.inc
// Reads the descriptors, prints what the device is, and starts it if it is a boot mouse.
void describe_and_start(Device& d){
 unsigned code=control(d,0x80,6,0x0100,0,18);
 if(code!=1&&code!=13){usay("   COULD NOT READ ITS DESCRIPTOR.\n");return;}
 const uint8_t* dd=virt(X.buf);
 const unsigned vid=dd[8]|(dd[9]<<8),pid=dd[10]|(dd[11]<<8),dclass=dd[4];
 usay("   DEVICE ");say_hex(vid,4);usay(":");say_hex(pid,4);usay(", CLASS ");say_hex(dclass,2);usay("\n");
 const bool is_aic=(vid==0xA69C&&pid==0x5721);
 code=control(d,0x80,6,0x0200,0,9);
 if(code!=1&&code!=13){usay("   COULD NOT READ ITS CONFIGURATION.\n");return;}
 unsigned total=virt(X.buf)[2]|(virt(X.buf)[3]<<8);if(total>255)total=255;
 const unsigned cfgvalue=virt(X.buf)[5];
 code=control(d,0x80,6,0x0200,0,uint16_t(total));
 if(code!=1&&code!=13){usay("   COULD NOT READ ITS CONFIGURATION.\n");return;}
 uint8_t cfg[256];for(unsigned i=0;i<total;++i)cfg[i]=virt(X.buf)[i];
 if(is_aic){                                              // remember this device and its two bulk endpoints
  aic=Stash();aic.dev=d;aic.port=d.port;
  for(unsigned i=0;i+1<total&&cfg[i];i+=cfg[i])
   if(cfg[i+1]==5&&i+5<total&&(cfg[i+3]&3)==2){
    if(cfg[i+2]&0x80){if(!aic.bin)aic.bin=cfg[i+2]&15;}else{if(!aic.bout)aic.bout=cfg[i+2]&15;}
    aic.mps=cfg[i+4]|(cfg[i+5]<<8);
   }
  aic.ok=aic.bout&&aic.bin;
  if(aic.ok)usay("   THIS IS THE WI-FI CARD IN ITS FAKE-DRIVE MODE. USB SWITCH CAN WAKE IT UP.\n");
 }
 if(vid==0x368B&&pid==0x88DF){                           // the awake Wi-Fi card: remember it and its bulk channels
  wf=WifiCard();wf.dev=d;wf.port=d.port;
  for(unsigned i=0;i+1<total&&cfg[i];i+=cfg[i])
   if(cfg[i+1]==5&&i+5<total&&(cfg[i+3]&3)==2){
    const unsigned n=cfg[i+2]&15,m=cfg[i+4]|(cfg[i+5]<<8);
    if(n<3){if(cfg[i+2]&0x80){wf.in_ep[n]=n;wf.in_mps[n]=m;}else{wf.out_ep[n]=n;wf.out_mps[n]=m;}}
   }
  wf.ok=wf.out_ep[1]&&wf.out_ep[2]&&wf.in_ep[1]&&wf.in_ep[2];
  if(wf.ok)usay("   THIS IS THE WI-FI CARD, AWAKE. TYPE AIC TO START IT.\n");
 }
 if(vid==0x0BDA&&pid==0xC024){                            // the laptop's Bluetooth radio: remember its interrupt channel
  bt=BtCard();bt.dev=d;bt.port=d.port;bt.cfgvalue=cfgvalue;
  bool first=false,seen=false;
  for(unsigned i=0;i+1<total&&cfg[i];i+=cfg[i]){
   if(cfg[i+1]==4&&i+5<total){if(seen)break;seen=true;first=(cfg[i+2]==0&&cfg[i+3]==0);}
   else if(cfg[i+1]==5&&first&&i+6<total&&(cfg[i+2]&0x80)&&(cfg[i+3]&3)==3&&!bt.ok){
    bt.dci=(cfg[i+2]&15)*2+1;bt.mps=cfg[i+4]|(cfg[i+5]<<8);bt.interval=cfg[i+6];bt.ok=true;
   }
   else if(cfg[i+1]==5&&first&&i+6<total&&(cfg[i+3]&3)==2){                    // the two bulk channels carry the data (ACL)
    if(cfg[i+2]&0x80){if(!bt.bi_dci){bt.bi_dci=(cfg[i+2]&15)*2+1;bt.bi_mps=cfg[i+4]|(cfg[i+5]<<8);}}
    else if(!bt.bo_dci){bt.bo_dci=(cfg[i+2]&15)*2;bt.bo_mps=cfg[i+4]|(cfg[i+5]<<8);}
   }
  }
  if(bt.mps<8||bt.mps>64)bt.mps=16;
  if(bt.ok)usay("   THIS IS THE BLUETOOTH RADIO. TYPE BT TO START IT.\n");
 }
 if(!is_aic&&vid!=0x368B){                                 // 0.84.0: a drive: the first storage interface that speaks the plain protocol (50), and its two channels
  bool here=false;unsigned at=0,in=0,out=0,im=0,om=0;
  for(unsigned i=0;i+1<total&&cfg[i];i+=cfg[i]){
   if(cfg[i+1]==4&&i+8<total){if(in&&out)break;here=cfg[i+5]==8&&cfg[i+7]==0x50&&(cfg[i+6]==6||cfg[i+6]==5||cfg[i+6]==2)&&cfg[i+3]==0;if(here){at=cfg[i+2];in=out=0;}}
   else if(cfg[i+1]==5&&here&&i+5<total&&(cfg[i+3]&3)==2){const unsigned m=(cfg[i+4]|(cfg[i+5]<<8))&0x7ff;if(cfg[i+2]&0x80){if(!in){in=cfg[i+2]&15;im=m;}}else if(!out){out=cfg[i+2]&15;om=m;}}
  }
  if(in&&out&&im&&om)stick_add(d,cfgvalue,at,in,im,out,om);
 }
 unsigned iface=0,icls=0,isub=0,iproto=0;bool is_mouse=false,have_iface=false;
 unsigned ep_addr=0,ep_mps=0,ep_interval=0;bool found_mouse=false;
 for(unsigned i=0;i+1<total&&cfg[i];i+=cfg[i]){
  if(cfg[i+1]==4&&i+8<total){
   iface=cfg[i+2];icls=cfg[i+5];isub=cfg[i+6];iproto=cfg[i+7];have_iface=true;
   is_mouse=(icls==3&&isub==1&&iproto==2);
   usay("   INTERFACE ");unum(iface);usay(": CLASS ");say_hex(icls,2);usay(" SUB ");say_hex(isub,2);usay(" PROTOCOL ");say_hex(iproto,2);
   usay(icls==3?(iproto==2?" (HID MOUSE)":iproto==1?" (HID KEYBOARD)":" (HID)"):icls==9?" (HUB)":icls==8?" (STORAGE)":icls==14?" (VIDEO)":icls==0xe0?" (BLUETOOTH)":"");usay("\n");
  }else if(cfg[i+1]==5&&have_iface&&is_mouse&&!found_mouse&&i+6<total){
   if((cfg[i+2]&0x80)&&(cfg[i+3]&3)==3){found_mouse=true;ep_addr=cfg[i+2];ep_mps=cfg[i+4]|(cfg[i+5]<<8);ep_interval=cfg[i+6];
    // keep the interface number of this mouse
    X.mouse_len=ep_mps>8?8:ep_mps;if(X.mouse_len<3)X.mouse_len=3;}
  }
 }
 if(!found_mouse||X.mouse){return;}
 // find the interface number again for SET_PROTOCOL
 unsigned mouse_if=0;
 for(unsigned i=0;i+1<total&&cfg[i];i+=cfg[i])if(cfg[i+1]==4&&i+8<total&&cfg[i+5]==3&&cfg[i+6]==1&&cfg[i+7]==2){mouse_if=cfg[i+2];break;}
 usay("   USING THIS MOUSE.\n");
 code=control(d,0x00,9,uint16_t(cfgvalue),0,0);
 if(code!=1){usay("   SET CONFIGURATION FAILED (");unum(code);usay(").\n");return;}
 // Ask the mouse how its reports look, so the scroll wheel works (boot protocol has none).
 X.map=MouseMap();X.report_mode=false;
 {
  unsigned hl=0;bool in_if=false;
  for(unsigned i=0;i+1<total&&cfg[i];i+=cfg[i]){
   if(cfg[i+1]==4&&i+8<total)in_if=(cfg[i+2]==mouse_if);
   else if(cfg[i+1]==0x21&&in_if&&i+8<total&&cfg[i+6]==0x22){hl=cfg[i+7]|(cfg[i+8]<<8);break;}
  }
  if(hl>=20&&hl<=1024){
   const unsigned c=control(d,0x81,6,0x2200,uint16_t(mouse_if),uint16_t(hl));
   if(c==1||c==13){
    uint8_t desc[1024];for(unsigned i=0;i<hl;++i)desc[i]=virt(X.buf)[i];
    X.map=hid_parse_mouse(desc,hl);
   }
  }
 }
 if(X.map.ok&&X.map.bytes>=3&&X.map.bytes<=64){
  control(d,0x21,0x0b,1,uint16_t(mouse_if),0);        // report protocol
  X.report_mode=true;X.mouse_len=X.map.bytes<ep_mps?X.map.bytes:ep_mps;if(X.mouse_len<3)X.mouse_len=3;
  usay(X.map.ws?"   THE MOUSE HAS A SCROLL WHEEL.\n":"   THE MOUSE HAS NO SCROLL WHEEL.\n");
 }else{
  X.map=MouseMap();
  control(d,0x21,0x0b,0,uint16_t(mouse_if),0);        // boot protocol (no wheel)
 }
 control(d,0x21,0x0a,0,uint16_t(mouse_if),0);        // idle: only report changes
 const unsigned dci=(ep_addr&15)*2+1;
 unsigned e;
 if(d.speed==1||d.speed==2){e=fls(ep_interval?ep_interval:1)-1+3;if(e<3)e=3;if(e>10)e=10;}
 else{e=ep_interval?ep_interval-1:0;if(e>15)e=15;}
 X.mouse_ring=Ring();
 if(!X.mouse_ring.init(32)){usay("   OUT OF MEMORY.\n");return;}
 X.mouse_buf=page();if(!X.mouse_buf){usay("   OUT OF MEMORY.\n");return;}
 uint32_t* ic=ctx_at(d.in_ctx,0);for(unsigned i=0;i<X.ctx/4*33;++i)ic[i]=0;
 ic[1]=1u|(1u<<dci);
 uint32_t* sl=ctx_at(d.in_ctx,1);
 // copy the slot context the controller holds, then raise the number of endpoints
 const uint32_t* cur=reinterpret_cast<const uint32_t*>(virt(d.out_ctx));
 for(unsigned i=0;i<8;++i)sl[i]=cur[i];
 sl[0]=(sl[0]&~(31u<<27))|(dci<<27);
 uint32_t* ep=ctx_at(d.in_ctx,dci+1);
 ep[0]=e<<16;
 ep[1]=(3u<<1)|(7u<<3)|(ep_mps<<16);
 ep[2]=uint32_t(X.mouse_ring.phys)|1u;ep[3]=uint32_t(X.mouse_ring.phys>>32);
 ep[4]=ep_mps|(ep_mps<<16);
 code=command(d.in_ctx,(12u<<10)|(d.slot<<24));
 if(code!=1){usay("   CONFIGURE ENDPOINT FAILED (");unum(code);usay(").\n");return;}
 X.mouse=true;X.mouse_slot=d.slot;X.mouse_dci=dci;
 queue_mouse();
}

bool start_controller(const PciDevice& d){
 using namespace usbx;
 uint32_t bar0=pci_read(d.bus,d.dev,d.fn,0x10);
 if(bar0&1){usay("   NO MEMORY ADDRESS (IO BAR).\n");return false;}
 uint64_t phys=bar0&~0xfull;
 if(((bar0>>1)&3)==2)phys|=uint64_t(pci_read(d.bus,d.dev,d.fn,0x14))<<32;
 if(!phys){usay("   THE FIRMWARE GAVE IT NO ADDRESS.\n");return false;}
 const uint32_t cmd=pci_read(d.bus,d.dev,d.fn,4);
 pci_write(d.bus,d.dev,d.fn,4,(cmd&0xffffu)|0x6u);
 const uint64_t base=map_mmio(phys,0x10000);
 if(!base){usay("   COULD NOT MAP ITS REGISTERS.\n");return false;}
 const uint32_t cap0=rd(base,0),hcs1=rd(base,4),hcs2=rd(base,8),hcc1=rd(base,0x10);
 const unsigned caplen=cap0&0xff,version=cap0>>16;
 char t[16];
 if(caplen<0x10||caplen>0x80||version<0x0090||version>0x0200){usay("   REGISTERS LOOK WRONG, CAP ");hex_text(cap0,8,t);usay(t);usay(". STOPPING.\n");return false;}
 X.base=base;X.op=base+caplen;X.rt=base+(rd(base,0x18)&~0x1fu);X.db=base+(rd(base,0x14)&~3u);
 X.slots=hcs1&0xff;X.ports=hcs1>>24;X.ctx=(hcc1&4)?64:32;
 usay("   VERSION ");hex_text(version,4,t);usay(t);usay(", ");unum(X.slots);usay(" SLOTS, ");unum(X.ports);usay(" PORTS, ");usay((hcc1&1)?"64-BIT":"32-BIT");usay(" ADDRESSING\n");
 // take the controller from the firmware
 unsigned xecp=(hcc1>>16)&0xffff;
 for(unsigned guard=0;xecp&&guard<32;++guard){
  const uint32_t off=xecp<<2;if(off>=0xff00)break;
  const uint32_t c=rd(base,off);const unsigned id=c&0xff,next=(c>>8)&0xff;
  if(id==1){
   if(c&(1u<<16)){wr(base,off,c|(1u<<24));if(!wait_for(base,off,1u<<16,0,1500))usay("   THE FIRMWARE DID NOT LET GO (CONTINUING).\n");}
   wr(base,off+4,0);
  }
  if(!next)break;xecp+=next;
 }
 // stop, reset
 if(rd(X.op,0)&1){wr(X.op,0,rd(X.op,0)&~1u);if(!wait_for(X.op,4,1,1,500)){usay("   DID NOT STOP WHEN ASKED.\n");return false;}}
 wr(X.op,0,rd(X.op,0)|2u);
 if(!wait_for(X.op,0,2,0,1000)){usay("   RESET DID NOT FINISH.\n");return false;}
 if(!wait_for(X.op,4,1u<<11,0,1000)){usay("   NOT READY AFTER RESET.\n");return false;}
 // memory structures
 X.dcbaa=page();X.evring=page();X.erst=page();X.buf=page();
 if(!X.dcbaa||!X.evring||!X.erst||!X.buf||!X.cmd.init(64)){usay("   OUT OF MEMORY.\n");return false;}
 // scratchpad pages the controller asks for
 const unsigned scratch=(((hcs2>>21)&31u)<<5)|((hcs2>>27)&31u);
 if(scratch){
  const uint64_t arr=page();if(!arr||scratch>500){usay("   OUT OF MEMORY (SCRATCHPAD).\n");return false;}
  for(unsigned i=0;i<scratch;++i){const uint64_t p=page();if(!p){usay("   OUT OF MEMORY (SCRATCHPAD).\n");return false;}reinterpret_cast<uint64_t*>(virt(arr))[i]=p;}
  reinterpret_cast<uint64_t*>(virt(X.dcbaa))[0]=arr;
 }
 wr(X.op,0x38,X.slots);                                                   // CONFIG: slots enabled
 wr64(X.op,0x30,X.dcbaa);                                                 // DCBAAP
 wr64(X.op,0x18,X.cmd.phys|1u);                                           // CRCR: ring start, cycle state 1
 reinterpret_cast<uint64_t*>(virt(X.erst))[0]=X.evring;
 reinterpret_cast<uint32_t*>(virt(X.erst))[2]=256;
 wr(X.rt,0x28,1);                                                         // ERSTSZ
 wr64(X.rt,0x38,X.evring);                                                // ERDP
 wr64(X.rt,0x30,X.erst);                                                  // ERSTBA
 X.evidx=0;X.evcycle=1;
 wr(X.op,0,rd(X.op,0)|1u);                                                // run
 if(!wait_for(X.op,4,1,0,1000)){usay("   DID NOT START.\n");return false;}
 // a no-op command proves the rings work
 const unsigned c=command(0,(23u<<10));
 if(c!=1){usay(c?"   THE TEST COMMAND FAILED (":"   THE CONTROLLER DID NOT ANSWER (");unum(c);usay(").\n");return false;}
 usay("   CONTROLLER STARTED. COMMAND RING WORKS.\n");
 X.running=true;
 return true;
}


// ---- USB SWITCH: tell the Wi-Fi card to leave fake-drive mode ------------------------------------------
// One bulk transfer on a transfer ring: returns the completion code (1 or 13 = good), 0 on a time-out.
unsigned dbg_events=0,dbg_type=0,dbg_code=0,dbg_slot=0,dbg_dci=0;      // the last event the controller sent, for USB SWITCH's report
unsigned bulk(Device& d,Ring& r,unsigned dci,uint64_t phys,unsigned len,unsigned ms){
 r.push(phys,len,(1u<<10)|(1u<<5)|(1u<<2));
 wr(X.db,4*d.slot,dci);
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 for(;;){
  Trb t;
  while(next_event(t)){
   ++dbg_events;dbg_type=(t.control>>10)&63;dbg_code=t.status>>24;dbg_slot=t.control>>24;dbg_dci=(t.control>>16)&31;
   if(((t.control>>10)&63)!=32)continue;
   if((t.control>>24)==d.slot&&((t.control>>16)&31)==dci)return t.status>>24;
   handle_transfer(t);
  }
  if(perf::ticks()-start>per*ms)return 0;
  asm volatile("pause");
 }
}

// ---- the card in fake-drive mode talks the standard "bulk-only" mass storage protocol ------------------
struct Bot{bool cbw=false,data=false,csw=false;unsigned status=0xFF;};
uint32_t bot_tag=0x4F4B4900;
// One command: the 31-byte command block, then optional data, then the 13-byte status.
Bot bot(Device& d,Ring& rout,Ring& rin,unsigned dout,unsigned din,uint64_t io,const uint8_t* cdb,unsigned cdb_len,bool data_in,unsigned data_len){
 Bot r;uint8_t* b=virt(io);
 for(unsigned i=0;i<64;++i)b[i]=0;
 b[0]='U';b[1]='S';b[2]='B';b[3]='C';
 ++bot_tag;b[4]=uint8_t(bot_tag);b[5]=uint8_t(bot_tag>>8);b[6]=uint8_t(bot_tag>>16);b[7]=uint8_t(bot_tag>>24);
 b[8]=uint8_t(data_len);b[9]=uint8_t(data_len>>8);
 b[12]=data_in?0x80:0x00;b[13]=0;b[14]=uint8_t(cdb_len);
 for(unsigned i=0;i<cdb_len&&i<16;++i)b[15+i]=cdb[i];
 unsigned c=bulk(d,rout,dout,io,31,1500);
 r.cbw=(c==1||c==13);if(!r.cbw)return r;
 if(data_len){c=bulk(d,rin,din,io+64,data_len,1500);r.data=(c==1||c==13);}
 uint8_t* s=virt(io+256);for(unsigned i=0;i<16;++i)s[i]=0;
 c=bulk(d,rin,din,io+256,13,2000);
 r.csw=(c==1||c==13);
 if(r.csw&&s[0]=='U'&&s[1]=='S'&&s[2]=='B'&&s[3]=='S')r.status=s[12];
 return r;
}
void show_bot(const char* name,const Bot& r){
 say("   ");say(name);say(": ");say(r.cbw?"COMMAND SENT":"COMMAND NOT ACCEPTED");
 if(r.cbw){say(r.csw?", ANSWERED":", NO STATUS BACK");if(r.csw){say(", STATUS ");number(r.status);}}
 say("\n");
}
void say_text(const uint8_t* p,unsigned n){char t[40];if(n>38)n=38;for(unsigned i=0;i<n;++i)t[i]=(p[i]>=32&&p[i]<127)?char(p[i]):'.';t[n]=0;say(t);}
// Throws away whatever is stuck on a data channel: stop it, point it past the stuck blocks, clear the card's own halt flag.
bool reset_pipe(Device& d,Ring& r,unsigned dci,unsigned epaddr){
 command(0,(15u<<10)|(dci<<16)|(d.slot<<24));
 const unsigned c=command(r.here()|r.cycle,(16u<<10)|(dci<<16)|(d.slot<<24));
 control(d,0x02,1,0,uint16_t(epaddr),0);
 return c==1;
}
// Sets up the card's two bulk endpoints, sends the standard "eject" command (the same one Linux's
// usb_modeswitch sends for this card) and waits for the card to come back as a different device.
void usb_switch(){
 using namespace usbx;
 quiet=false;
 if(!X.running){say("THE USB DRIVER IS NOT RUNNING.\n");return;}
 if(!aic.ok){say("NO WI-FI CARD IN FAKE-DRIVE MODE (A69C:5721) WAS FOUND AT START-UP.\n");say("PLUG IT IN, RESTART MOKI 64, AND TYPE USB TO CHECK.\n");return;}
 Device& d=aic.dev;
 const unsigned dout=aic.bout*2,din=aic.bin*2+1;
 say("CARD ON PORT ");number(aic.port);say(": BULK OUT ENDPOINT ");number(aic.bout);say(", BULK IN ENDPOINT ");number(aic.bin);say(".\n");
 unsigned code=control(d,0x00,9,1,0,0);                                  // configuration 1
 if(code!=1){say("SET CONFIGURATION FAILED (");number(code);say(").\n");return;}
 Ring rout,rin;
 if(!rout.init(16)||!rin.init(16)){say("OUT OF MEMORY.\n");return;}
 const uint64_t io=page();
 if(!io){say("OUT OF MEMORY.\n");return;}
 uint32_t* ic=ctx_at(d.in_ctx,0);for(unsigned i=0;i<X.ctx/4*33;++i)ic[i]=0;
 const unsigned top=dout>din?dout:din;
 ic[1]=1u|(1u<<dout)|(1u<<din);
 uint32_t* sl=ctx_at(d.in_ctx,1);
 const uint32_t* cur=reinterpret_cast<const uint32_t*>(virt(d.out_ctx));
 for(unsigned i=0;i<8;++i)sl[i]=cur[i];
 sl[0]=(sl[0]&~(31u<<27))|(top<<27);
 uint32_t* eo=ctx_at(d.in_ctx,dout+1);
 eo[0]=0;eo[1]=(3u<<1)|(2u<<3)|(aic.mps<<16);eo[2]=uint32_t(rout.phys)|1u;eo[3]=uint32_t(rout.phys>>32);eo[4]=aic.mps;
 uint32_t* ei=ctx_at(d.in_ctx,din+1);
 ei[0]=0;ei[1]=(3u<<1)|(6u<<3)|(aic.mps<<16);ei[2]=uint32_t(rin.phys)|1u;ei[3]=uint32_t(rin.phys>>32);ei[4]=aic.mps;
 code=command(d.in_ctx,(12u<<10)|(d.slot<<24));
 if(code!=1){say("CONFIGURE ENDPOINT FAILED (");number(code);say(").\n");return;}
 // Talk to the card the way Linux does: ask how many units it has, ask who it is, then eject it.
 pause_ms(200);
 code=control(d,0xA1,0xFE,0,0,1);
 say("   GET MAX LUN: ");say(code==1||code==13?"ANSWERED":"NO ANSWER OR STALL");say(" (CODE ");number(code);say(")\n");
 if(code==6){command(0,(14u<<10)|(1u<<16)|(d.slot<<24));command(d.ep0.here()|d.ep0.cycle,(16u<<10)|(1u<<16)|(d.slot<<24));}
 const uint8_t inq[6]={0x12,0,0,0,36,0},tur[6]={0,0,0,0,0,0},allow[6]={0x1E,0,0,0,0,0},eject[6]={0x1B,0,0,0,0x02,0};
 Bot r=bot(d,rout,rin,dout,din,io,inq,6,true,36);
 show_bot("INQUIRY",r);
 if(!r.cbw){
  say("   RESETTING THE DATA CHANNELS AND ASKING AGAIN...\n");
  reset_pipe(d,rout,dout,aic.bout);reset_pipe(d,rin,din,0x80|aic.bin);
  control(d,0x21,0xFF,0,0,0);                                             // bulk-only mass storage reset
  pause_ms(150);
  r=bot(d,rout,rin,dout,din,io,inq,6,true,36);
  show_bot("INQUIRY, SECOND TRY",r);
 }
 if(!r.cbw){
  say("THE CARD DOES NOT ACCEPT COMMANDS. SEND A PHOTO OF THIS SCREEN.\n");
  dbg_xcount=0;
  const unsigned sc=command(0,(15u<<10)|(dout<<16)|(d.slot<<24));
  const uint32_t* e2=ctx_at(d.out_ctx,dout);
  say("   STOP ENDPOINT CODE ");number(sc);say(", TRANSFER EVENTS ");number(dbg_xcount);say(" (LAST CODE ");number(dbg_xcode);say("), STATE ");number(e2[0]&7);say(".\n");
  return;
 }
 if(r.data){say("   THE CARD SAYS: ");say_text(virt(io+64)+8,8);say(" ");say_text(virt(io+64)+16,16);say("\n");}
 show_bot("TEST UNIT READY",bot(d,rout,rin,dout,din,io,tur,6,false,0));
 show_bot("ALLOW REMOVAL",bot(d,rout,rin,dout,din,io,allow,6,false,0));
 show_bot("EJECT",bot(d,rout,rin,dout,din,io,eject,6,false,0));
 // forget the old device, give the card time to restart, then look at the port again
 command(0,(10u<<10)|(d.slot<<24));
 const unsigned port=aic.port;aic.ok=false;
 say("WAITING FOR THE CARD TO RESTART...\n");
 pause_ms(2500);
 const uint32_t off=0x400+0x10*(port-1);
 if(!wait_for(X.op,off,1u,1u,4000)){say("NOTHING IS ON THAT PORT ANY MORE. TYPE USB SWITCH AGAIN AFTER A RESTART IF THE CARD IS STILL PLUGGED IN.\n");return;}
 Device nd;nd.port=port;why="";
 if(!reset_port(nd)){say(why);say(".\n");return;}
 say("PORT ");number(port);say(": ");say(speed_name(nd.speed));say("\n");
 if(!setup_device(nd)){say("   ");say(why);say(".\n");return;}
 describe_and_start(nd);
 say("DONE. SEND A PHOTO OF THIS SCREEN.\n");
}
#include "usbdisk.inc"
#include "aic.inc"
#include "bt.inc"
}
void usb_switch(){usbx::usb_switch();}
void cmd_aic(unsigned what){usbx::aic_command(what);}
void lag_wifi(bool reset){                                                     // 0.102.0: a part of LAG
 using namespace usbx;if(!aio.ready)return;if(reset){aio.line.count_again();aic_air=aicset::Air();return;}
 say("  WI-FI: UP TO ");number(aio.line.most);say(" OF ");number(aic_rx_n);say(" DELIVERIES WAITED AT ONCE; NO ROOM LEFT ");number(aio.line.full);say(" TIMES; ");number(aic_rx_drop);say(" DROPPED; ");number(aic_tx_fail);say(" NOT SENT\n");
 say("  WI-FI CARD: ");say(aic_awake?"STAYS AWAKE":"MAY DOZE");
 if(aic_air.asked){const auto dbm=[](int v){if(v<0)say("-");number(unsigned(v<0?-v:v));};say("; SIGNAL ");dbm(aic_air.signal);say(", WEAKEST ");dbm(aic_air.weakest);say(" (-40 STRONG, -80 WEAK); FAILED ");number(aic_air.fail);say(", MOST ");number(aic_air.fail_most);}
 say("\n");
}
void cmd_bt(unsigned mode){usbx::quiet=false;usbx::bt_command(mode);}

void usb_scan(){
 using namespace usbx;
 if(!pci_count)pci_scan();
 if(X.running){say("THE USB DRIVER IS ALREADY RUNNING. ");say(X.mouse?"A USB MOUSE IS IN USE.\n":"NO USB MOUSE IS IN USE.\n");
  say("MOUSE REPORTS SEEN: ");number(X.mouse_reports);say("\n");
  say("WHAT THE DRIVER FOUND AT START-UP:\n");say(record_len?record:"(NOTHING RECORDED)\n");return;}
 unsigned found=0;
 for(unsigned i=0;i<pci_count;++i){
  const PciDevice& d=pci_devices[i];
  if(d.cls!=0x0c||d.sub!=0x03)continue;
  ++found;
  char t[16];
  hex_text(d.bus,2,t);usay(t);usay(":");hex_text(d.dev,2,t);usay(t);usay(".");hex_text(d.fn,1,t);usay(t);usay("  ");
  hex_text(d.vendor,4,t);usay(t);usay(":");hex_text(d.device,4,t);usay(t);usay("  ");
  const char* kind=d.progif==0x30?"xHCI (USB 3)":d.progif==0x20?"EHCI (USB 2)":d.progif==0x10?"OHCI (USB 1)":d.progif==0x00?"UHCI (USB 1)":"USB";
  usay(kind);usay("\n");
  if(d.progif!=0x30){usay("   NOT SUPPORTED YET.\n");continue;}
  if(!start_controller(d))continue;
  // power every port, give devices a moment, then set each one up
  for(unsigned p=0;p<X.ports&&p<32;++p){
   const uint32_t off=0x400+0x10*p;const uint32_t sc=rd(X.op,off);
   if(!(sc&(1u<<9)))wr(X.op,off,(sc&0x0e01c3e0u)|(1u<<9));
  }
  pause_ms(300);
  unsigned devices=0;
  for(unsigned p=1;p<=X.ports&&p<=32;++p){
   if(!(rd(X.op,0x400+0x10*(p-1))&1))continue;
   usay("PORT ");unum(p);usay(": ");
   Device dev;dev.port=p;why="";
   port_on[p]=true;
   if(!reset_port(dev)){usay(why);usay(".\n");continue;}
   usay(speed_name(dev.speed));usay("\n");
   if(!setup_device(dev)){usay("   ");usay(why);usay(".\n");continue;}
   ++devices;port_slot[p]=uint8_t(dev.slot);
   describe_and_start(dev);
  }
  if(!devices)usay("NO DEVICE COULD BE SET UP.\n");
  if(X.mouse)usay("A USB MOUSE IS NOW IN USE. TYPE DESKTOP AND MOVE IT.\n");
  else usay("NO USB MOUSE WAS FOUND TO USE.\n");
 }
 if(!found)usay("NO USB CONTROLLER FOUND ON THE PCI BUS.\n");
}
void cmd_usb(){usbx::quiet=false;usb_scan();}
void wifi_start(bool force=false){
 usbx::quiet=false;
#ifndef USB_HOST_TEST
 if(!force&&usbx::aic_link.up&&net::has_address()){say("WI-FI IS ALREADY CONNECTED, SO NOTHING WAS CHANGED (STARTING IT AGAIN CAN UPSET THE CARD). TO START ANYWAY TYPE WIFI START FORCE.\n");return;}
#endif
 (void)force;usbx::aic_start(false);
}
void wifi_drop(){usbx::aic_link.up=false;}
void wifi_autostart(){usbx::quiet=false;usbx::aic_start(true);}
// Called once at boot: the same work as the USB command, without printing. Every wait inside has a
// time-out, so this can delay boot by a couple of seconds at most and can never stop it.
void usb_boot(){
 using namespace usbx;
 quiet=true;usb_scan();quiet=false;
 if(X.running){log("USB: xHCI running");log(X.mouse?", mouse in use\n":", no mouse\n");}
 else log("USB: no usable xHCI controller\n");
}
void usb_tick(){
 using namespace usbx;
 if(!X.running)return;
 Trb t;
 for(unsigned n=0;n<16&&next_event(t);++n)if(((t.control>>10)&63)==32)handle_transfer(t);
 aic_watchdog();aic_tick();
 usb_plug_tick();
}
