// Touchpad (0.40.0 look and capture, 0.41.0 working driver): LOOK AND CAPTURE, THEN POINTER. The console command TOUCHPAD talks to the laptop's
// internal touchpad over the Synopsys DesignWare I2C controller (the one Linux calls AMDI0010:00),
// reads what the touchpad says it is (HID-over-I2C descriptors), switches it on, and records the raw
// reports it sends while a finger moves on it. Nothing is written to any disk and nothing runs at boot.
// The addresses below come from Joe's Linux (/proc/iomem and /proc/interrupts on the IdeaPad L340-15API):
//   AMDI0010:00 (I2C, ELAN0628)  fedc5000-fedc5fff      AMDI0030:00 (GPIO)  fed81500-fed818ff, touchpad line = pin 89
// Everything is polled and every wait has a time-out. Included from kernel/net.inc after usb.inc.

#ifdef I2C_HOST_TEST
uint32_t sim_read(uint32_t off);void sim_write(uint32_t off,uint32_t v);uint32_t sim_gpio(uint32_t off);   // tests/i2c.cpp plays the hardware
#endif
namespace i2cx{
constexpr uint64_t I2C_PHYS=0xFEDC5000ull,GPIO_PHYS=0xFED81500ull;
constexpr unsigned TP_PIN=89;
uint64_t base=0,gpio=0;unsigned txdepth=16,rxdepth=16;
const char* why="";uint32_t abort_source=0;
#ifdef I2C_HOST_TEST
inline uint32_t rd(uint32_t off){return sim_read(off);}
inline void wr(uint32_t off,uint32_t v){sim_write(off,v);}
inline uint32_t grd(uint32_t off){return sim_gpio(off);}
#else
inline uint32_t rd(uint32_t off){return *reinterpret_cast<volatile uint32_t*>(base+off);}
inline void wr(uint32_t off,uint32_t v){*reinterpret_cast<volatile uint32_t*>(base+off)=v;}
inline uint32_t grd(uint32_t off){return *reinterpret_cast<volatile uint32_t*>(gpio+off);}
#endif
inline uint64_t per_ms(){return tsc_per_ms?tsc_per_ms:1000000;}
void wait_ms(unsigned ms){const uint64_t per=per_ms(),start=perf::ticks();while(perf::ticks()-start<per*ms)asm volatile("pause");}
void hx(uint32_t v,unsigned digits){char t[12];hex_text(v,digits,t);say(t);}
void bytes(const uint8_t* b,unsigned n){for(unsigned i=0;i<n;++i){hx(b[i],2);say(" ");}}

// Turns the controller off or on and waits for it to agree.
bool enable(bool on){
 wr(0x6C,on?1u:0u);
 const uint64_t per=per_ms(),start=perf::ticks();
 for(;;){
  if(((rd(0x9C)&1u)!=0)==on)return true;
  if(perf::ticks()-start>per*25)return false;
  asm volatile("pause");
 }
}
// One I2C transaction with the device at 7-bit address `addr`: write `wl` bytes, then (if rl>0) read `rl` bytes
// after a repeated start. Returns false with `why` set on a NACK or a time-out.
bool xfer(unsigned addr,const uint8_t* w,unsigned wl,uint8_t* r,unsigned rl){
 why="";abort_source=0;
 if(!enable(false)){why="CONTROLLER WOULD NOT STOP";return false;}
 wr(0x04,addr&0x7f);
 if(!enable(true)){why="CONTROLLER WOULD NOT START";return false;}
 (void)rd(0x40);(void)rd(0x54);                                          // clear old flags
 unsigned wi=0,sent=0,got=0;
 const uint64_t per=per_ms(),start=perf::ticks(),limit=per*(30+rl/2+wl);
 while(wi<wl||got<rl){
  if(rd(0x34)&0x40){abort_source=rd(0x80);(void)rd(0x54);why=(abort_source&0xf)?"NO ANSWER FROM THAT ADDRESS":"TRANSFER ABORTED";return false;}
  while(wi<wl&&rd(0x74)<txdepth){uint32_t c=w[wi];if(wi+1==wl&&rl==0)c|=0x200u;wr(0x10,c);++wi;}
  while(wi>=wl&&sent<rl&&rd(0x74)<txdepth&&sent-got<rxdepth){uint32_t c=0x100u;if(sent==0&&wl)c|=0x400u;if(sent+1==rl)c|=0x200u;wr(0x10,c);++sent;}
  while(got<rl&&rd(0x78))r[got++]=uint8_t(rd(0x10));
  if(perf::ticks()-start>limit){why="TIME-OUT";return false;}
  asm volatile("pause");
 }
 const uint64_t s2=perf::ticks();
 while(rd(0x70)&1u){                                                     // wait for the bus to go quiet
  if(rd(0x34)&0x40){abort_source=rd(0x80);(void)rd(0x54);why="TRANSFER ABORTED";return false;}
  if(perf::ticks()-s2>per*25){why="BUS STAYED BUSY";return false;}
  asm volatile("pause");
 }
 return true;
}
bool read_reg(unsigned addr,unsigned reg,uint8_t* out,unsigned n){const uint8_t w[2]={uint8_t(reg),uint8_t(reg>>8)};return xfer(addr,w,2,out,n);}

bool start(){
 if(!base){base=map_mmio(I2C_PHYS,0x1000);gpio=map_mmio(GPIO_PHYS,0x400);}
 if(!base||!gpio){say("COULD NOT MAP THE I2C OR GPIO REGISTERS.\n");return false;}
 const uint32_t type=rd(0xFC),ver=rd(0xF8);
 say("I2C CONTROLLER AT FEDC5000: TYPE ");hx(type,8);say(", VERSION ");hx(ver,8);say("\n");
 if(type!=0x44570140u){say("THAT IS NOT A DESIGNWARE I2C CONTROLLER (IT MAY BE SWITCHED OFF). STOPPING.\n");return false;}
 say("FIRMWARE LEFT: CONTROL ");hx(rd(0x00),4);say(", STD COUNTS ");hx(rd(0x14),4);say("/");hx(rd(0x18),4);say(", FAST COUNTS ");hx(rd(0x1C),4);say("/");hx(rd(0x20),4);say("\n");
 if(!enable(false)){say("CONTROLLER WOULD NOT STOP.\n");return false;}
 wr(0x00,0x63);                                                          // master, standard speed, restart allowed, slave off
 wr(0x14,752);wr(0x18,900);wr(0x1C,752);wr(0x20,900);                    // slow and safe whatever the input clock is
 wr(0x30,0);wr(0x38,0);wr(0x3C,0);
 const uint32_t p=rd(0xF4);
 const unsigned t_depth=((p>>16)&0xff)+1,r_depth=((p>>8)&0xff)+1;
 txdepth=(t_depth>=2&&t_depth<=256)?t_depth-1:7;rxdepth=(r_depth>=2&&r_depth<=256)?r_depth-1:7;
 say("FIFO DEPTHS: SEND ");number(t_depth);say(", RECEIVE ");number(r_depth);say("\n");
 return true;
}

struct Hid{bool ok=false;unsigned addr=0,desc_len=0,bcd=0,report_len=0,report_reg=0,in_reg=0,in_max=0,out_reg=0,cmd_reg=0,data_reg=0,vid=0,pid=0;};
Hid hid;
uint8_t rdesc[1024];unsigned rdesc_len=0;

bool read_hid_descriptor(unsigned addr,unsigned reg){
 uint8_t d[30];
 if(!read_reg(addr,reg,d,30))return false;
 const unsigned len=d[0]|(d[1]<<8),bcd=d[2]|(d[3]<<8);
 if(len<30||len>64||bcd!=0x0100)return false;
 hid.addr=addr;hid.desc_len=len;hid.bcd=bcd;
 hid.report_len=d[4]|(d[5]<<8);hid.report_reg=d[6]|(d[7]<<8);hid.in_reg=d[8]|(d[9]<<8);hid.in_max=d[10]|(d[11]<<8);
 hid.out_reg=d[12]|(d[13]<<8);hid.cmd_reg=d[16]|(d[17]<<8);hid.data_reg=d[18]|(d[19]<<8);
 hid.vid=d[20]|(d[21]<<8);hid.pid=d[22]|(d[23]<<8);
 hid.ok=true;return true;
}
bool command(unsigned b2,unsigned opcode){
 const uint8_t w[4]={uint8_t(hid.cmd_reg),uint8_t(hid.cmd_reg>>8),uint8_t(b2),uint8_t(opcode)};
 return xfer(hid.addr,w,4,nullptr,0);
}

// Reads what the touchpad sends. `gated` waits for the touchpad's attention line (GPIO pin 89, low = report ready).
struct Capture{unsigned polls=0,low=0,high=0,reports=0,empty=0,failed=0;uint8_t first[6][40];unsigned first_len[6]={0,0,0,0,0,0};unsigned stored=0;};
void capture(Capture& c,bool gated,unsigned seconds){
 uint8_t buf[256];
 const unsigned want=hid.in_max>256?256:(hid.in_max<2?2:hid.in_max);
 const uint64_t per=per_ms(),start=perf::ticks();
 while(perf::ticks()-start<per*1000*seconds){
  ++c.polls;
  const unsigned level=(grd(TP_PIN*4)>>16)&1u;
  if(level)++c.high;else ++c.low;
  if(!gated||!level){
   if(xfer(hid.addr,nullptr,0,buf,want)){
    const unsigned len=buf[0]|(buf[1]<<8);
    if(len>2&&len<=want){
     ++c.reports;
     if(c.stored<6){unsigned n=len>40?40:len;for(unsigned i=0;i<n;++i)c.first[c.stored][i]=buf[i];c.first_len[c.stored]=n;++c.stored;}
    }else ++c.empty;
   }else ++c.failed;
  }
  wait_ms(gated?1:8);
 }
}
void show_capture(const char* name,const Capture& c){
 say(name);say(": REPORTS ");number(c.reports);say(", EMPTY READS ");number(c.empty);say(", FAILED READS ");number(c.failed);
 say(", LINE LOW ");number(c.low);say(" HIGH ");number(c.high);say("\n");
 for(unsigned i=0;i<c.stored;++i){say("   ");bytes(c.first[i],c.first_len[i]);say("\n");}
}

void look(){
 using namespace i2cx;
 say("TOUCHPAD LOOK. NOTHING IS WRITTEN TO ANY DISK.\n");
 if(!start())return;
 // who answers?
 unsigned found[8];unsigned nfound=0;
 say("ADDRESSES THAT ANSWER:");
 for(unsigned a=0x08;a<=0x77&&nfound<8;++a){uint8_t b;if(xfer(a,nullptr,0,&b,1)){found[nfound++]=a;say(" ");hx(a,2);}}
 if(!nfound){say(" NONE.\n");return;}
 say("\n");
 for(unsigned i=0;i<nfound&&!hid.ok;++i){
  const unsigned regs[3]={0x0001,0x0020,0x0000};
  for(unsigned k=0;k<3&&!hid.ok;++k)
   if(read_hid_descriptor(found[i],regs[k])){say("HID DESCRIPTOR AT ADDRESS ");hx(found[i],2);say(", REGISTER ");hx(regs[k],4);say("\n");}
 }
 if(!hid.ok){say("NO ANSWERING ADDRESS GAVE A HID DESCRIPTOR. SEND A PHOTO.\n");return;}
 say("   VERSION ");hx(hid.bcd,4);say(", VENDOR ");hx(hid.vid,4);say(", PRODUCT ");hx(hid.pid,4);say("\n");
 say("   REPORT DESCRIPTOR ");number(hid.report_len);say(" BYTES AT ");hx(hid.report_reg,4);say(", INPUT AT ");hx(hid.in_reg,4);say(" MAX ");number(hid.in_max);say(", COMMAND AT ");hx(hid.cmd_reg,4);say("\n");
 // the report descriptor, which tells me how to read the finger positions
 rdesc_len=hid.report_len>sizeof(rdesc)?sizeof(rdesc):hid.report_len;
 if(rdesc_len&&read_reg(hid.addr,hid.report_reg,rdesc,rdesc_len)){
  say("REPORT DESCRIPTOR BYTES:\n");
  for(unsigned i=0;i<rdesc_len;i+=24){unsigned n=rdesc_len-i>24?24:rdesc_len-i;bytes(rdesc+i,n);say("\n");}
 }else{say("COULD NOT READ THE REPORT DESCRIPTOR: ");say(why);say("\n");}
 // switch it on and reset it, the way every HID-over-I2C driver does
 if(!command(0x00,0x08)){say("   POWER-ON COMMAND NOT ACCEPTED: ");say(why);say("\n");}
 wait_ms(20);                                                            // SET_POWER, on
 if(!command(0x00,0x01)){say("   RESET COMMAND NOT ACCEPTED: ");say(why);say("\n");}
 wait_ms(150);                                                           // RESET
 uint8_t ack[2]={0xFF,0xFF};
 if(xfer(hid.addr,nullptr,0,ack,2)){say("RESET ANSWER: ");bytes(ack,2);say("(0000 IS NORMAL)\n");}else{say("NO RESET ANSWER: ");say(why);say("\n");}
 say("GPIO PIN 89 REGISTER: ");hx(grd(TP_PIN*4),8);say("\n");
 // record what it sends
 say("\nNOW MOVE ONE FINGER AROUND ON THE TOUCHPAD, AND KEEP MOVING IT FOR 6 SECONDS...\n");
 Capture g;capture(g,true,6);
 show_capture("WAITING FOR THE ATTENTION LINE",g);
 say("MOVE ONE FINGER AROUND AGAIN FOR 6 SECONDS...\n");
 Capture u;capture(u,false,6);
 show_capture("READING WITHOUT WAITING",u);
 say("DONE. SEND PHOTOS OF EVERYTHING ABOVE (PGUP SCROLLS BACK).\n");
}

// ---- the working touchpad: moves the pointer ------------------------------------------------------------
// The touchpad sends ordinary mouse reports (report 1: buttons, X, Y as signed bytes). The driver polls the
// touchpad's attention line from the main loop and reads a report whenever the line is low.
struct Pad{bool active=false;unsigned fails=0,idle=0,want=34;uint64_t reports=0,moves=0,clicks=0;int rem_x=0,rem_y=0;uint8_t last_buttons=0;const char* state="NOT STARTED";};
Pad pad;
bool pad_off=false;     // 0.66.78: Alt+T switches the touchpad off (its reports are read and thrown away) and on again
void set_speed(bool fast){
 (void)enable(false);
 if(fast){wr(0x00,0x65);wr(0x1C,0x80);wr(0x20,0xA0);}                     // fast mode, about 340 kHz from the 100 MHz clock
 else{wr(0x00,0x63);wr(0x14,0x190);wr(0x18,0x1D6);}                      // standard mode, about 100 kHz
}
// Starts the touchpad. Quiet: it is also used at boot. Every wait has a time-out.
bool pad_init(){
 pad.active=false;pad.fails=0;pad.idle=0;pad.reports=pad.moves=pad.clicks=0;pad.rem_x=pad.rem_y=0;pad.last_buttons=0;
 if(!base){base=map_mmio(I2C_PHYS,0x1000);gpio=map_mmio(GPIO_PHYS,0x400);}
 if(!base||!gpio){pad.state="COULD NOT MAP ITS REGISTERS";return false;}
 if(rd(0xFC)!=0x44570140u){pad.state="NO DESIGNWARE I2C CONTROLLER HERE";return false;}
 if(!enable(false)){pad.state="I2C CONTROLLER WOULD NOT STOP";return false;}
 wr(0x30,0);wr(0x38,0);wr(0x3C,0);
 const uint32_t p=rd(0xF4);
 const unsigned t_depth=((p>>16)&0xff)+1,r_depth=((p>>8)&0xff)+1;
 txdepth=(t_depth>=2&&t_depth<=256)?t_depth-1:7;rxdepth=(r_depth>=2&&r_depth<=256)?r_depth-1:7;
 hid=Hid();
 bool ok=false;
 for(unsigned attempt=0;attempt<2&&!ok;++attempt){
  set_speed(attempt==0);                                                  // fast first, then standard
  ok=read_hid_descriptor(0x15,0x0001);
 }
 if(!ok){pad.state="TOUCHPAD DID NOT ANSWER AT ADDRESS 15";return false;}
 if(hid.in_max<8||hid.in_max>64){pad.state="TOUCHPAD REPORT SIZE LOOKS WRONG";return false;}
 pad.want=hid.in_max;
 if(!command(0x00,0x08)){pad.state="TOUCHPAD REFUSED POWER-ON";return false;}
 wait_ms(20);
 if(!command(0x00,0x01)){pad.state="TOUCHPAD REFUSED RESET";return false;}
 wait_ms(150);
 uint8_t ack[2];(void)xfer(hid.addr,nullptr,0,ack,2);                   // the reset answer (0000)
 pad.active=true;pad.state="RUNNING";return true;
}
void pad_report(const uint8_t* b){
 ++pad.reports;
 if(pad_off)return;
 const uint8_t buttons=b[3]&7;
 int dx=int(int8_t(b[4])),dy=int(int8_t(b[5]));
 if(dx||dy)++pad.moves;
 if((buttons&1)&&!(pad.last_buttons&1))++pad.clicks;
 pad.last_buttons=buttons;
 const int sx=dx*pointer_speed_halves+pad.rem_x,sy=dy*pointer_speed_halves+pad.rem_y;
 dx=sx/2;dy=sy/2;pad.rem_x=sx-dx*2;pad.rem_y=sy-dy*2;
 pointer_x+=dx;pointer_y+=dy;
 if(pointer_x<0)pointer_x=0;if(pointer_y<0)pointer_y=0;
 if(pointer_x>=int(fb->width))pointer_x=int(fb->width)-1;
 if(pointer_y>=int(fb->height))pointer_y=int(fb->height)-1;
 pointer_buttons=buttons;++pointer_generation;
}
void pad_tick(){
 if(!pad.active)return;
 for(unsigned n=0;n<3;++n){
  if((grd(TP_PIN*4)>>16)&1u){pad.idle=0;return;}                          // line high: nothing waiting
  uint8_t b[64];
  if(!xfer(hid.addr,nullptr,0,b,pad.want)){if(++pad.fails>=20){pad.active=false;pad.state="STOPPED: TOO MANY FAILED READS";}return;}
  pad.fails=0;
  const unsigned len=b[0]|(b[1]<<8);
  if(len<6||len>pad.want){if(++pad.idle>=200){pad.active=false;pad.state="STOPPED: LINE STUCK LOW WITH NO REPORTS";}return;}
  pad.idle=0;
  if(b[2]==1)pad_report(b);
 }
}
void pad_status(){
 say("TOUCHPAD: ");say(pad.state);say(".\n");
 say("REPORTS ");number(pad.reports);say(", MOVES ");number(pad.moves);say(", CLICKS ");number(pad.clicks);say(", FAILED READS IN A ROW ");number(pad.fails);say("\n");
}
void cmd_look(){pad.active=false;look();pad_init();}
}
void cmd_touchpad(){i2cx::cmd_look();}
void touchpad_status(){i2cx::pad_status();}
void touchpad_boot(){
 i2cx::pad_init();
 log("TOUCHPAD: ");log(i2cx::pad.state);log("\n");
}
void touchpad_tick(){i2cx::pad_tick();}
