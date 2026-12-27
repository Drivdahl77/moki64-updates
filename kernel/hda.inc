#include "wavconv.hpp"
#include "synth.hpp"
#include "hdamic.hpp"
// HDA (0.57.0): stage 1 of sound. Looks at the laptop's High Definition Audio controller and the audio
// chip (codec) behind it, and lists what is plugged into what: speakers, headphone jack, output converters.
// It resets the controller and asks the codec questions ("who are you?", "what is this pin?"). It plays
// nothing and changes no settings. Every wait has a time-out. Included from kernel/net.inc after ahci.inc.
namespace hdax{
// 0.60.0: the Player window uses this code too, and must not print on the screen. With `quiet` set, messages are
// kept in `msg` (the first one) instead of being said.
bool quiet=false;char msg[96];unsigned msg_len=0;
void hsay(const char* s){
 if(!quiet){::say(s);return;}
 for(;*s&&msg_len+1<sizeof msg;++s){if(*s=='\n'||(*s==' '&&!msg_len))continue;msg[msg_len++]=*s;}
 msg[msg_len]=0;
}
void hnum(uint64_t n){if(!quiet){::number(n);return;}char b[24];unsigned i=0;do{b[i++]=char('0'+n%10);n/=10;}while(n);char c[2]={0,0};while(i){c[0]=b[--i];hsay(c);}}
}
namespace hdax{
inline uint8_t  r8 (uint64_t b,uint32_t o){return *reinterpret_cast<volatile uint8_t*>(b+o);}
inline uint16_t r16(uint64_t b,uint32_t o){return *reinterpret_cast<volatile uint16_t*>(b+o);}
inline uint32_t r32(uint64_t b,uint32_t o){return *reinterpret_cast<volatile uint32_t*>(b+o);}
inline void w8(uint64_t b,uint32_t o,uint8_t v){*reinterpret_cast<volatile uint8_t*>(b+o)=v;}
inline void w16(uint64_t b,uint32_t o,uint16_t v){*reinterpret_cast<volatile uint16_t*>(b+o)=v;}
inline void w32(uint64_t b,uint32_t o,uint32_t v){*reinterpret_cast<volatile uint32_t*>(b+o)=v;}
constexpr uint32_t GCAP=0x00,VMIN=0x02,VMAJ=0x03,GCTL=0x08,STATESTS=0x0E,ICW=0x60,IRR=0x64,ICS=0x68;
uint64_t regs=0;
bool wait16(uint32_t off,uint16_t mask,uint16_t want,unsigned ms){
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 for(;;){if((r16(regs,off)&mask)==want)return true;if(perf::ticks()-start>per*ms)return false;asm volatile("pause");}
}
bool wait32(uint32_t off,uint32_t mask,uint32_t want,unsigned ms){
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 for(;;){if((r32(regs,off)&mask)==want)return true;if(perf::ticks()-start>per*ms)return false;asm volatile("pause");}
}
// Resets the controller. True when it came back.
unsigned epoch=0;   // 0.62.0: counts controller resets, so Moki Studio knows its stream was wiped
bool reset(){
 ++epoch;
 w32(regs,GCTL,r32(regs,GCTL)&~1u);
 if(!wait32(GCTL,1,0,100))return false;
 net_delay_us(200);
 w32(regs,GCTL,r32(regs,GCTL)|1u);
 if(!wait32(GCTL,1,1,100))return false;
 net_delay_us(2000);
 return true;
}
// Sends one command through the "immediate command" registers. verb is 12 bits, payload 8 bits.
bool verb(unsigned codec,unsigned nid,unsigned v12,unsigned payload,uint32_t& answer){
 if(!wait16(ICS,1,0,20))return false;
 w16(regs,ICS,2);                                                      // clear "answer valid"
 w32(regs,ICW,(uint32_t(codec)<<28)|(uint32_t(nid)<<20)|(uint32_t(v12)<<8)|(payload&0xffu));
 w16(regs,ICS,1);                                                      // go
 if(!wait16(ICS,2,2,20))return false;
 answer=r32(regs,IRR);return true;
}
bool param(unsigned codec,unsigned nid,unsigned p,uint32_t& answer){return verb(codec,nid,0xF00,p,answer);}
// A command whose verb is 4 bits and payload 16 bits (amplifier gain, stream format).
bool verb16(unsigned codec,unsigned nid,unsigned v4,unsigned payload16){
 if(!wait16(ICS,1,0,20))return false;
 w16(regs,ICS,2);
 w32(regs,ICW,(uint32_t(codec)<<28)|(uint32_t(nid)<<20)|(uint32_t(v4)<<16)|(payload16&0xffffu));
 w16(regs,ICS,1);
 if(!wait16(ICS,2,2,20))return false;
 return true;
}
bool setv(unsigned codec,unsigned nid,unsigned v12,unsigned payload){uint32_t a;return verb(codec,nid,v12,payload,a);}
const char* widget_name(unsigned t){
 switch(t){case 0:return "OUTPUT (DAC)";case 1:return "INPUT (ADC)";case 2:return "MIXER";case 3:return "SELECTOR";case 4:return "PIN";case 5:return "POWER";case 6:return "VOLUME KNOB";case 7:return "BEEP";case 15:return "VENDOR";default:return "OTHER";}
}
const char* pin_device(unsigned d){
 static const char* const n[16]={"LINE OUT","SPEAKER","HEADPHONE OUT","CD","SPDIF OUT","DIGITAL OUT","MODEM LINE","MODEM HANDSET","LINE IN","AUX","MIC IN","TELEPHONY","SPDIF IN","DIGITAL IN","?","OTHER"};
 return n[d&15];
}
const char* pin_conn(unsigned c){static const char* const n[4]={"JACK","NOT CONNECTED","FIXED (BUILT IN)","JACK OR FIXED"};return n[c&3];}
void hex8(uint32_t v,char* out){hex_text(v,8,out);}
}

// Finds the controller (which = 0: the AMD one, else the n-th), switches it on and resets it. `codec` gets the
// first audio chip's address. quiet = print nothing unless something is wrong.
const PciDevice* open_controller(int which,uint16_t& st,bool quiet){
 using namespace hdax;
 if(!pci_count)pci_scan();
 const PciDevice* pick=nullptr;unsigned seen=0;
 for(unsigned i=0;i<pci_count;++i){
  const PciDevice& d=pci_devices[i];
  if(d.cls!=0x04||d.sub!=0x03)continue;
  ++seen;
  if(which>0?unsigned(which)==seen:(!pick&&d.vendor==0x1022))pick=&d;
 }
 if(!pick&&which<=0){for(unsigned i=0;i<pci_count;++i)if(pci_devices[i].cls==0x04&&pci_devices[i].sub==0x03){pick=&pci_devices[i];break;}}
 if(!seen){hsay("NO HIGH DEFINITION AUDIO CONTROLLER WAS FOUND.\n");return nullptr;}
 if(!pick){hsay("THERE IS NO SUCH CONTROLLER. TYPE HDA, OR HDA 1 TO HDA ");hnum(seen);hsay(".\n");return nullptr;}
 const PciDevice& d=*pick;char t[12];
 if(!quiet){
  hsay("SOUND CONTROLLER AT ");hex_text(d.bus,2,t);hsay(t);hsay(":");hex_text(d.dev,2,t);hsay(t);hsay(".");hex_text(d.fn,1,t);hsay(t);
  hsay("  ");hex_text(d.vendor,4,t);hsay(t);hsay(":");hex_text(d.device,4,t);hsay(t);hsay("\n");
 }
 const uint64_t phys=dsk::bar_phys(d,0x10);
 if(!phys){hsay("THE FIRMWARE GAVE IT NO REGISTER ADDRESS.\n");return nullptr;}
 pci_write(d.bus,d.dev,d.fn,4,(pci_read(d.bus,d.dev,d.fn,4)&0xffffu)|0x6u);   // memory space and bus mastering on
 regs=map_mmio(phys,0x4000);
 if(!regs){hsay("COULD NOT MAP THE CONTROLLER.\n");return nullptr;}
 const uint16_t gcap=r16(regs,GCAP);
 if(gcap==0xffff){hsay("THE CONTROLLER READS AS ALL ONES. STOPPING.\n");return nullptr;}
 if(!quiet){
  hsay("VERSION ");hnum(r8(regs,VMAJ));hsay(".");hnum(r8(regs,VMIN));
  hsay("   OUTPUT STREAMS ");hnum((gcap>>12)&15);hsay("   INPUT STREAMS ");hnum((gcap>>8)&15);hsay("   64-BIT ");hsay((gcap&1)?"YES":"NO");hsay("\n");
 }
 if(!reset()){hsay("THE CONTROLLER WOULD NOT RESET. STOPPING.\n");return nullptr;}
 st=0;
 { const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
   while(perf::ticks()-start<per*100){st=r16(regs,STATESTS)&0x7fff;if(st)break;asm volatile("pause");} }
 if(!st){hsay("NO AUDIO CHIP ANSWERED. (THE SOUND CHIP MAY BE OFF OR HIDDEN BY THE FIRMWARE.)\n");return nullptr;}
 return pick;
}

void cmd_hda(int which){
 using namespace hdax;
 uint16_t st=0;char t[12];
 if(!open_controller(which,st,false))return;
 for(unsigned codec=0;codec<15;++codec){
  if(!((st>>codec)&1))continue;
  uint32_t a=0;
  hsay("AUDIO CHIP ");hnum(codec);hsay(": ");
  if(!param(codec,0,0,a)){hsay("DID NOT ANSWER.\n");continue;}
  hex_text(a>>16,4,t);hsay("VENDOR ");hsay(t);hsay(" DEVICE ");hex_text(a&0xffff,4,t);hsay(t);
  uint32_t rev=0;if(param(codec,0,2,rev)){hsay("  REVISION ");hex8(rev,t);hsay(t);}
  hsay("\n");
  uint32_t sub=0;if(!param(codec,0,4,sub)){hsay("   COULD NOT LIST ITS FUNCTIONS.\n");continue;}
  const unsigned fg0=(sub>>16)&0xff,fgn=sub&0xff;
  for(unsigned fg=fg0;fg<fg0+fgn;++fg){
   uint32_t type=0;if(!param(codec,fg,5,type))continue;
   if((type&0xff)!=1)continue;                                             // audio function group only
   uint32_t w=0;if(!param(codec,fg,4,w))continue;
   const unsigned n0=(w>>16)&0xff,nn=w&0xff;
   hsay("   AUDIO FUNCTION GROUP AT NODE ");hnum(fg);hsay(", WIDGETS ");hnum(n0);hsay(" TO ");hnum(n0+nn-1);hsay("\n");
   for(unsigned nid=n0;nid<n0+nn;++nid){
    uint32_t caps=0;if(!param(codec,nid,9,caps))continue;
    const unsigned ty=(caps>>20)&15;
    if(ty!=0&&ty!=4)continue;                                              // only outputs and pins, to keep it short
    hsay("   NODE ");hnum(nid);hsay("  ");hsay(widget_name(ty));
    if(ty==4){
     uint32_t cfg=0,pc=0;
     if(verb(codec,nid,0xF1C,0,cfg)){
      hsay("  ");hsay(pin_device((cfg>>20)&15));hsay(", ");hsay(pin_conn(cfg>>30));hsay("  CONFIG ");hex8(cfg,t);hsay(t);
     }
     if(param(codec,nid,0x0C,pc)){hsay((pc&(1u<<4))?"  CAN OUTPUT":"");hsay((pc&(1u<<16))?"  AMP-POWER-PIN":"");}
    }
    hsay("\n");
   }
  }
 }
 hsay("DONE. NOTHING WAS PLAYED AND NOTHING WAS CHANGED.\n");
}

// ---- HDA TONE (0.58.0): stage 2. Plays a steady tone for two seconds through the built-in speaker (or the
// headphone jack with HDA TONE HP). It follows the connections from the speaker pin back to an output
// converter, switches each step on, points one output stream at the converter, and runs it.
namespace hdax{
struct Hop{unsigned nid;unsigned index;};   // `index` = which input of this node leads toward the converter
Hop path[8];unsigned path_len=0;
unsigned conns(unsigned codec,unsigned nid,unsigned* out,unsigned max){
 uint32_t len=0;if(!param(codec,nid,0x0E,len))return 0;
 const unsigned n=len&0x7f;const bool lng=(len&0x80)!=0;unsigned got=0;
 for(unsigned i=0;i<n&&got<max;){
  uint32_t a=0;if(!verb(codec,nid,0xF02,i,a))return got;
  if(lng){for(unsigned k=0;k<2&&i<n&&got<max;++k,++i)out[got++]=(a>>(16*k))&0x7fff;}
  else{for(unsigned k=0;k<4&&i<n&&got<max;++k,++i)out[got++]=(a>>(8*k))&0x7f;}
 }
 return got;
}
// Looks for an analog output converter (DAC) at the far end of `nid`. Fills path[from..] on success.
bool find_dac(unsigned codec,unsigned nid,unsigned depth,unsigned& dac){
 uint32_t caps=0;if(!param(codec,nid,9,caps))return false;
 const unsigned ty=(caps>>20)&15;
 if(ty==0){if(caps&(1u<<9))return false;dac=nid;return true;}   // digital converters (S/PDIF) do not count
 if(depth>=6||(ty!=4&&ty!=2&&ty!=3))return false;
 unsigned list[16];const unsigned n=conns(codec,nid,list,16);
 for(unsigned i=0;i<n;++i){
  if(find_dac(codec,list[i],depth+1,dac)){
   if(path_len<8){path[path_len++]={nid,i};}
   return true;
  }
 }
 return false;
}
void gain_for(unsigned codec,unsigned nid,unsigned fg,bool input,unsigned& gain){
 uint32_t c=0;param(codec,nid,input?0x0D:0x12,c);
 if(!c)param(codec,fg,input?0x0D:0x12,c);
 const unsigned offset=c&0x7f,steps=(c>>8)&0x7f;
 gain=offset?offset:(steps/2);
}
}

namespace hdax{
struct Out{unsigned codec=0,fg=0,pin=0,dac=0;};
// Finds the speaker (or headphone) pin and the converter behind it, switches the whole way on, and switches
// the OTHER output off. False (with a message) if anything is missing.
bool prepare_output(uint16_t st,bool headphone,Out& o){
 unsigned codec=0;while(codec<15&&!((st>>codec)&1))++codec;
 uint32_t sub=0;if(!param(codec,0,4,sub)){hsay("THE AUDIO CHIP WOULD NOT ANSWER.\n");return false;}
 unsigned fg=0;
 for(unsigned f=(sub>>16)&0xff;f<((sub>>16)&0xff)+(sub&0xff);++f){uint32_t ty=0;if(param(codec,f,5,ty)&&(ty&0xff)==1){fg=f;break;}}
 if(!fg){hsay("NO AUDIO FUNCTION GROUP.\n");return false;}
 uint32_t w=0;param(codec,fg,4,w);
 const unsigned n0=(w>>16)&0xff,nn=w&0xff;
 unsigned pin=0,other=0;
 for(unsigned nid=n0;nid<n0+nn;++nid){
  uint32_t caps=0;if(!param(codec,nid,9,caps)||((caps>>20)&15)!=4)continue;
  uint32_t cfg=0;if(!verb(codec,nid,0xF1C,0,cfg))continue;
  const unsigned dev=(cfg>>20)&15,conn=cfg>>30;
  if(conn==1)continue;
  const bool is_hp=dev==2,is_sp=dev==1&&conn==2;
  if(headphone?is_hp:is_sp){if(!pin)pin=nid;}
  else if(headphone?is_sp:is_hp){if(!other)other=nid;}
 }
 if(!pin){hsay(headphone?"NO HEADPHONE PIN WAS FOUND.\n":"NO BUILT-IN SPEAKER PIN WAS FOUND.\n");return false;}
 unsigned dac=0;path_len=0;
 if(!find_dac(codec,pin,0,dac)){hsay("COULD NOT FIND A CONVERTER BEHIND THE PIN.\n");return false;}
 if(other){setv(codec,other,0x707,0);setv(codec,other,0x70C,0);}         // the other output off
 for(unsigned k=0;k<path_len;++k){   // path[0] is nearest the converter
  const unsigned nid=path[k].nid;unsigned gain=0;
  setv(codec,nid,0x705,0);
  setv(codec,nid,0x701,path[k].index);
  gain_for(codec,nid,fg,true,gain);
  verb16(codec,nid,0x3,0x7000u|(path[k].index<<8)|gain);
  gain_for(codec,nid,fg,false,gain);
  verb16(codec,nid,0x3,0xB000u|gain);
 }
 setv(codec,dac,0x705,0);
 { unsigned gain=0;gain_for(codec,dac,fg,false,gain);verb16(codec,dac,0x3,0xB000u|gain); }
 setv(codec,pin,0x707,0x40);
 setv(codec,pin,0x70C,0x02);
 o.codec=codec;o.fg=fg;o.pin=pin;o.dac=dac;
 return true;
}
bool headphones_plugged(uint16_t st){
 Out dummy;(void)dummy;
 unsigned codec=0;while(codec<15&&!((st>>codec)&1))++codec;
 uint32_t sub=0;if(!param(codec,0,4,sub))return false;
 unsigned fg=0;
 for(unsigned f=(sub>>16)&0xff;f<((sub>>16)&0xff)+(sub&0xff);++f){uint32_t ty=0;if(param(codec,f,5,ty)&&(ty&0xff)==1){fg=f;break;}}
 uint32_t w=0;if(!fg||!param(codec,fg,4,w))return false;
 const unsigned n0=(w>>16)&0xff,nn=w&0xff;
 for(unsigned nid=n0;nid<n0+nn;++nid){
  uint32_t caps=0;if(!param(codec,nid,9,caps)||((caps>>20)&15)!=4)continue;
  uint32_t cfg=0;if(!verb(codec,nid,0xF1C,0,cfg)||((cfg>>20)&15)!=2||(cfg>>30)==1)continue;
  uint32_t pc=0;if(!param(codec,nid,0x0C,pc)||!(pc&4))continue;           // can detect a plug
  uint32_t sense=0;setv(codec,nid,0x709,0);net_delay_us(2000);
  if(verb(codec,nid,0xF09,0,sense))return (sense>>31)!=0;
 }
 return false;
}
// Stream format word for a sample rate, 16 bits, 2 channels. False if the rate cannot be made.
bool format_for(unsigned rate,uint16_t& fmt){
 for(unsigned b=0;b<2;++b){
  const unsigned base=b?44100:48000;
  for(unsigned mult=1;mult<=4;++mult)for(unsigned div=1;div<=8;++div)
   if(base*mult/div==rate&&(base*mult)%div==0){fmt=uint16_t((b<<14)|((mult-1)<<11)|((div-1)<<8)|0x11);return true;}
 }
 return false;
}
}
void cmd_hda_tone(bool headphone,int side){   // side: 0 both ears, 1 left only, 2 right only
 using namespace hdax;
 uint16_t st=0;char t[12];
 const PciDevice* d=open_controller(0,st,true);if(!d)return;
 Out o;if(!prepare_output(st,headphone,o))return;
 hsay(headphone?"HEADPHONE":"SPEAKER");hsay(" PIN ");hnum(o.pin);hsay(" <- CONVERTER ");hnum(o.dac);hsay("\n");
 const unsigned codec=o.codec,dac=o.dac;
 constexpr unsigned pages_n=4,frames=pages_n*1024,period=128;            // 375 Hz at 48 kHz
 uint64_t buf[pages_n];
 for(unsigned i=0;i<pages_n;++i){buf[i]=pages.alloc();if(!buf[i]){hsay("OUT OF MEMORY.\n");return;}}
 const uint64_t bdl=pages.alloc();if(!bdl){hsay("OUT OF MEMORY.\n");return;}
 static const int16_t sine[period]={
 0,1608,3211,4807,6392,7961,9512,11039,12539,14010,15446,16846,18204,19519,20787,22005,23170,24279,25329,26319,27245,28105,28898,29621,30273,30852,31356,31785,32137,32412,32609,32728,
 32767,32728,32609,32412,32137,31785,31356,30852,30273,29621,28898,28105,27245,26319,25329,24279,23170,22005,20787,19519,18204,16846,15446,14010,12539,11039,9512,7961,6392,4807,3211,1608,
 0,-1608,-3211,-4807,-6392,-7961,-9512,-11039,-12539,-14010,-15446,-16846,-18204,-19519,-20787,-22005,-23170,-24279,-25329,-26319,-27245,-28105,-28898,-29621,-30273,-30852,-31356,-31785,-32137,-32412,-32609,-32728,
 -32767,-32728,-32609,-32412,-32137,-31785,-31356,-30852,-30273,-29621,-28898,-28105,-27245,-26319,-25329,-24279,-23170,-22005,-20787,-19519,-18204,-16846,-15446,-14010,-12539,-11039,-9512,-7961,-6392,-4807,-3211,-1608};
 for(unsigned f=0;f<frames;++f){
  int16_t* p=reinterpret_cast<int16_t*>(usbx::virt(buf[f/1024]))+(f%1024)*2;
  const int16_t v=int16_t(int32_t(sine[f%period])/5);
  p[0]=side==2?int16_t(0):v;p[1]=side==1?int16_t(0):v;
 }
 uint8_t* b=usbx::virt(bdl);for(unsigned i=0;i<4096;++i)b[i]=0;
 for(unsigned i=0;i<pages_n;++i){
  uint8_t* e=b+i*16;
  for(unsigned k=0;k<8;++k)e[k]=uint8_t(buf[i]>>(8*k));
  e[8]=0;e[9]=0x10;e[10]=0;e[11]=0;
 }
 const unsigned iss=(r16(regs,GCAP)>>8)&15;
 const uint32_t sd=0x80+0x20*iss;
 w8(regs,sd,1);if(!wait32(sd,1,1,20)){hsay("THE STREAM WOULD NOT RESET.\n");return;}
 w8(regs,sd,0);if(!wait32(sd,1,0,20)){hsay("THE STREAM WOULD NOT LEAVE RESET.\n");return;}
 w8(regs,sd+2,uint8_t(1<<4));
 w32(regs,sd+0x08,pages_n*4096);w16(regs,sd+0x0C,pages_n-1);w16(regs,sd+0x12,0x0011);
 w32(regs,sd+0x18,uint32_t(bdl));w32(regs,sd+0x1C,uint32_t(bdl>>32));
 verb16(codec,dac,0x2,0x0011);
 setv(codec,dac,0x706,0x10);
 w8(regs,sd,r8(regs,sd)|2);
 hsay("PLAYING A TONE FOR TWO SECONDS...\n");
 net_delay_us(200000);
 const uint32_t pos1=r32(regs,sd+4);
 net_delay_us(300000);
 const uint32_t pos2=r32(regs,sd+4);
 net_delay_us(1500000);
 w8(regs,sd,r8(regs,sd)&uint8_t(~2));
 wait32(sd,2,0,50);
 setv(codec,dac,0x706,0);
 hsay("SOUND DATA ");hsay(pos1!=pos2?"WAS MOVING":"DID NOT MOVE");hsay(" (POSITION ");hex_text(pos1,8,t);hsay(t);hsay(" THEN ");hex_text(pos2,8,t);hsay(t);hsay(").\n");
 for(unsigned i=0;i<pages_n;++i)pages.free(buf[i]);pages.free(bdl);
 hsay("DONE. DID YOU HEAR A STEADY HUM FROM THE LAPTOP?\n");
}

// ---- PLAY (0.59.0): a WAV file from C:, a thumb drive (B:) or the Dell (Z:), played as it is read. Esc stops it. ----------
// 8, 16 and 24 bit PCM, mono or stereo (more channels: the first two), at 8000 to 96000 Hz where the sound
// chip can make the rate. The file is read in pieces while a half-second-sized ring buffer plays.
namespace hdax{
}
namespace optical{bool song_open(const char* p,uint64_t& n);bool song_read(uint64_t at,uint8_t* to,unsigned n);}      // optical.inc
namespace hdax{
struct Src{int mp3=-1;uint64_t whole=0;                                                  // 0.86.0: an MP3 (which of mp3_song), and the size of its file; size is then that of the .wav it looks like
 bool z=false,d=false;smb::FileId id{};unsigned cid=0;uint64_t size=0;
 bool b=false;exfat::Pos pos{};uint64_t valid=0;};                                     // 0.84.2: a song on B:, the thumb drive: where it is, and the piece read last
uint8_t src_window[64*512];uint64_t src_window_at=0;unsigned src_window_n=0;          // the sectors of B: read last (0 of them: none)
// Reads from a song on B:, wherever in the file.
bool src_read_b(Src& s,uint64_t off,uint8_t* out,unsigned n){
 if(!exchange.mounted)return false;
 while(n){
  if(off>=s.valid){for(unsigned i=0;i<n;++i)out[i]=0;return true;}       // exFAT: written down as part of the file, but nothing was ever put there
  uint64_t lba,row;if(!exchange.locate(s.pos,off&~uint64_t(511),lba,row))return false;
  if(!src_window_n||lba<src_window_at||lba>=src_window_at+src_window_n){
   src_window_n=0;const unsigned count=row<64?unsigned(row):64;
   if(!exchange.sectors(lba,count,src_window))return false;
   src_window_at=lba;src_window_n=count;
  }
  const unsigned at=unsigned(lba-src_window_at)*512+unsigned(off%512);unsigned k=src_window_n*512-at;if(k>n)k=n;if(k>row*512-off%512)k=unsigned(row*512-off%512);if(k>s.valid-off)k=unsigned(s.valid-off);
  __builtin_memcpy(out,src_window+at,k);out+=k;off+=k;n-=k;
 }
 return true;
}
bool raw_open(const char* arg,Src& s){                                                 // the file just as it is
 const char d=arg[0]&&arg[1]==':'?char(jfs::fold(arg[0])):0;
 s.z=d=='Z'||(!d&&smbk::z_active&&smbk::up);
 if(s.z){
  if(!smbk::up){hsay("Z: IS NOT CONNECTED. TYPE SMB MOUNT Z: HOST SHARE [USER].\n");return false;}
  char p[256];smbk::join(arg,p,sizeof p);
  if(!smbk::cl.create(p,0x00120089u,1,0x40,0,s.id,&s.size)){hsay("COULD NOT OPEN THAT FILE ON Z:.\n");return false;}
  return true;
 }
 s.b=d=='B'||(!d&&exchange_active);
 if(s.b){
  char full[1024];fat32::Entry e{};s.b=false;
  if(!exchange.mounted){hsay("THERE IS NO THUMB DRIVE IN B:.\n");return false;}
  if(!exchange_path(arg,full)||!exchange_exists(full,e)||e.directory||!e.size){hsay("FILE NOT FOUND.\n");return false;}
  s.b=true;s.pos={e.cluster,0,0};s.size=e.size;s.valid=exchange.is_ex?e.valid:e.size;src_window_n=0;return true;
 }
 s.d=false;if(d=='D'){if(!optical::song_open(arg,s.size)){hsay("THAT SONG IS NOT ON A DISC IN D:.\n");return false;}s.d=true;return true;}
 if(d&&d!='C'){hsay("ONLY FILES ON C:, B:, D: AND Z: CAN BE PLAYED.\n");return false;}
 const int id=filesystem.resolve(arg);
 if(id<0||filesystem.entries()[id].kind!=1){hsay("FILE NOT FOUND.\n");return false;}
 s.cid=unsigned(id);s.size=filesystem.entries()[id].size;return true;
}
int raw_read(Src&,uint64_t,uint8_t*,unsigned);
bool is_mp3(const char* p){const size_t n=jfs::length(p);return n>4&&jfs::same(p+n-4,".MP3");}
mp3::Song mp3_song[2];const char* mp3_why=nullptr;bool mp3_used[2]={};                                              // one for the Player, one for the burner
bool mp3_get(void* c,uint64_t at,uint8_t* to,unsigned n){auto& s=*static_cast<Src*>(c);return raw_read(s,at,to,n)==int(n);}
void raw_close(Src& s);
// Any song: an MP3 is unpacked on the way and looks like a .wav file. s must stay where it is while the song is open.
bool src_open(const char* arg,Src& s){
 mp3_why=nullptr;s.mp3=-1;if(!raw_open(arg,s))return false;
 if(!is_mp3(arg))return true;
 int k=0;while(k<2&&mp3_used[k])++k;
 if(k==2){hsay("TWO MP3 SONGS ARE OPEN ALREADY.\n");raw_close(s);return false;}
 s.whole=s.size;auto& m=mp3_song[k];m.get=mp3_get;m.ctx=&s;
 if(const char* e=m.open(s.size)){mp3_why=e;hsay("THIS SONG ");hsay(e);hsay(".\n");raw_close(s);return false;}
 mp3_used[k]=true;s.mp3=k;s.size=m.size();return true;
}
void src_close(Src& s){if(s.mp3>=0){mp3_used[s.mp3]=false;s.mp3=-1;}raw_close(s);}
void raw_close(Src& s){if(s.z)smbk::cl.close(s.id);s.z=s.b=s.d=false;}
// Reads exactly n bytes (or fewer at the end of the file). Returns the count, -1 on an error.
int raw_read(Src& s,uint64_t off,uint8_t* out,unsigned n){
 const uint64_t size=s.mp3>=0?s.whole:s.size;
 if(off>=size)return 0;
 if(n>size-off)n=unsigned(size-off);
 if(s.d)return optical::song_read(off,out,n)?int(n):-1;
 if(s.b)return src_read_b(s,off,out,n)?int(n):-1;
 if(!s.z)return filesystem.read_at(s.cid,off,out,n)?int(n):-1;
 unsigned got=0;
 while(got<n){const int r=smbk::cl.read(s.id,off+got,out+got,n-got>65536?65536u:n-got);if(r<=0)return -1;got+=unsigned(r);}
 return int(got);
}
int src_read(Src& s,uint64_t off,uint8_t* out,unsigned n){
 if(s.mp3<0)return raw_read(s,off,out,n);
 if(off>=s.size)return 0;
 if(n>s.size-off)n=unsigned(s.size-off);
 return mp3_song[s.mp3].read(off,out,n)?int(n):-1;
}
inline uint32_t le32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline uint16_t le16(const uint8_t* p){return uint16_t(p[0]|(p[1]<<8));}
struct Wav{unsigned rate=0,channels=0,bits=0;bool flt=false;uint64_t data=0,length=0;};
const char* wav_parse(Src& s,Wav& w){
 uint8_t h[48];
 if(src_read(s,0,h,12)!=12||h[0]!='R'||h[1]!='I'||h[2]!='F'||h[3]!='F'||h[8]!='W'||h[9]!='A'||h[10]!='V'||h[11]!='E')return "THAT IS NOT A WAV FILE.";
 uint64_t off=12;bool have_fmt=false;
 for(unsigned guard=0;guard<64;++guard){
  uint8_t c[8];if(src_read(s,off,c,8)!=8)break;
  const uint32_t len=le32(c+4);
  if(c[0]=='f'&&c[1]=='m'&&c[2]=='t'&&c[3]==' '){
   if(len<16||len>40||src_read(s,off+8,h,len)!=int(len))return "THE WAV FILE HEADER IS DAMAGED.";
   unsigned tag=le16(h);
   if(tag==0xFFFE&&len>=26)tag=le16(h+24);
   if(tag!=1&&tag!=3)return "ONLY PCM AND 32-BIT FLOAT WAV FILES CAN BE PLAYED.";
   w.flt=tag==3;
   w.channels=le16(h+2);w.rate=le32(h+4);w.bits=le16(h+14);have_fmt=true;
  }else if(c[0]=='d'&&c[1]=='a'&&c[2]=='t'&&c[3]=='a'){
   if(!have_fmt)return "THE WAV FILE HAS NO FORMAT CHUNK.";
   w.data=off+8;w.length=len;if(w.data+w.length>s.size||!len)w.length=s.size-w.data;
   if(!w.channels||w.channels>8||(w.bits!=8&&w.bits!=16&&w.bits!=24&&w.bits!=32)||(w.flt&&w.bits!=32))return "ONLY 8, 16, 24 AND 32 BIT SOUND IS SUPPORTED.";
   return nullptr;
  }
  off+=8+uint64_t(len)+(len&1);
 }
 return "NO SOUND DATA WAS FOUND IN THE FILE.";
}
}

// ---- the Player engine (0.60.0) -------------------------------------------------------------------------------
// One track at a time, played through a 512 KB ring that the hardware reads round and round. It is NOT blocking:
// pl_tick() is called often (by the PLAY command's loop, or by the desktop) and refills the half of the ring that
// has just been played, a piece at a time, so the screen stays alive while music plays.
namespace hdax{
constexpr unsigned ring_pages=128,half_pages=ring_pages/2,half_frames=half_pages*1024;
struct Player{
 int state=0;                   // 0 nothing, 1 playing, 2 paused
 bool finished=false;           // a track played to its end (the window takes this and starts the next)
 bool broken=false;             // the file stopped answering
 bool held=false;               // buffers, file and stream are in use
 bool synth=false;              // 0.78.0: the engine sound of a game, not a file
 Src src;Wav w;uint16_t fmt=0;Out o;uint32_t sd=0;
 unsigned frame_in=0;uint64_t consumed=0;bool eof=false,hp=false;
 uint64_t total_frames=0,crossings=0;unsigned last=0;
 int filling=-1;unsigned fill_at=0;
 unsigned volume=100,vol_max=0;
 unsigned got_pages=0,raw_pages=0;uint64_t bdl=0;
};
Player P;uint64_t ring[ring_pages];uint8_t stage[65536];bool in_tick=false;

inline int16_t* ring_frame(unsigned half,unsigned f){return reinterpret_cast<int16_t*>(usbx::virt(ring[half*half_pages+f/1024]))+(f%1024)*2;}
// 0.100.0: the equalizer (include/player_eq.hpp). fill_some writes the song into a second ring just as it is; EQ makes from it what the chip reads.
uint64_t raw_ring[ring_pages];
struct EqStore{
 static int16_t* raw(unsigned i){return reinterpret_cast<int16_t*>(usbx::virt(raw_ring[i/1024]))+(i%1024)*2;}
 static int16_t* out(unsigned i){return reinterpret_cast<int16_t*>(usbx::virt(ring[i/1024]))+(i%1024)*2;}
};
peq::Rings<EqStore,ring_pages*1024> EQ;
// Reads part of the half chosen in P.filling, at most `budget` frames. False on a read error.
bool read_some(unsigned budget){
 while(P.filling>=0&&budget){
  const unsigned f0=P.fill_at;unsigned want=half_frames-f0;if(want>budget)want=budget;unsigned done=0;
  if(!P.eof){
   unsigned chunk=sizeof stage/P.frame_in;if(chunk>want)chunk=want;
   const uint64_t left=(P.w.length-P.consumed)/P.frame_in;if(left<chunk)chunk=unsigned(left);
   if(!chunk){P.eof=true;continue;}
   const int r=src_read(P.src,P.w.data+P.consumed,stage,chunk*P.frame_in);
   if(r<=0||unsigned(r)<chunk*P.frame_in)return false;
   P.consumed+=uint64_t(chunk)*P.frame_in;
   const unsigned ch=P.w.channels,bits=P.w.bits;
   const uint64_t first_frame=(P.consumed-uint64_t(chunk)*P.frame_in)/P.frame_in;     // 0.66.5: the first 20 ms of a track fade in (no click at the start)
   const unsigned fade_in=P.w.rate/50;
   for(unsigned i=0;i<chunk;++i){
    int16_t* out=EQ.next_raw();
    const uint8_t* in=stage+i*P.frame_in;int16_t l,rr;
    if(bits==16){l=int16_t(le16(in));rr=ch>1?int16_t(le16(in+2)):l;}
    else if(bits==32){const uint32_t a=le32(in),b2=ch>1?le32(in+4):a;if(P.w.flt){l=wavconv::from_float32(a);rr=wavconv::from_float32(b2);}else{l=wavconv::from_int32(a);rr=wavconv::from_int32(b2);}}
    else if(bits==8){l=int16_t((int(in[0])-128)<<8);rr=ch>1?int16_t((int(in[1])-128)<<8):l;}
    else{l=int16_t(le16(in+1));rr=ch>1?int16_t(le16(in+4)):l;}
    if(first_frame+i<fade_in){const int32_t k=int32_t(first_frame+i),n=int32_t(fade_in);l=int16_t(int32_t(l)*k/n);rr=int16_t(int32_t(rr)*k/n);}
    out[0]=l;out[1]=rr;++EQ.filled;
   }
   done=chunk;
  }else{
   unsigned run=1024-(f0%1024);if(run>want)run=want;
   for(unsigned i=0;i<run;++i){int16_t* out=EQ.next_raw();out[0]=out[1]=0;++EQ.filled;}
   done=run;
  }
  P.fill_at+=done;budget-=done;
  if(P.fill_at>=half_frames)P.filling=-1;
 }
 return true;
}
// The same, and through the equalizer into the ring.
bool fill_some(unsigned budget){const bool ok=read_some(budget);EQ.make(budget+16384);return ok;}
void pl_volume_apply(){
 if(!P.held||!P.vol_max)return;
 unsigned g=P.vol_max*P.volume/100;if(g>P.vol_max)g=P.vol_max;
 unsigned v=0xB000u|g;if(!P.volume)v|=0x80;
 verb16(P.o.codec,P.o.dac,0x3,v);
}
void pl_set_volume(unsigned percent){P.volume=percent>100?100:percent;pl_volume_apply();}
void pl_release(){
 if(!P.held)return;
 w8(regs,P.sd,r8(regs,P.sd)&uint8_t(~2));
 wait32(P.sd,2,0,50);
 setv(P.o.codec,P.o.dac,0x706,0);
 for(unsigned i=0;i<P.got_pages;++i)pages.free(ring[i]);
 for(unsigned i=0;i<P.raw_pages;++i)pages.free(raw_ring[i]);
 if(P.bdl)pages.free(P.bdl);
 src_close(P.src);
 P.got_pages=0;P.raw_pages=0;P.bdl=0;P.held=false;
}
// 0.66.5: no click when a song stops or another starts. Stopping the sound in the middle of a wave makes the speaker jump,
// which is heard as a click. So the sound just ahead of where the card is playing is faded to nothing over 10 ms, and only then
// does the stream stop. (A track fades in again at its start: see fill_some.)
void ramp_ring(unsigned start,unsigned n,bool rising){
 const unsigned total=ring_pages*1024;
 for(unsigned i=0;i<n;++i){
  const unsigned g=(start+i)%total;int16_t* sm=ring_frame(g/half_frames,g%half_frames);
  const int32_t k=rising?int32_t(i):int32_t(n-1-i);
  sm[0]=int16_t(int32_t(sm[0])*k/int32_t(n));sm[1]=int16_t(int32_t(sm[1])*k/int32_t(n));
 }
}
void zero_ring(unsigned start,unsigned n){
 const unsigned total=ring_pages*1024;
 for(unsigned i=0;i<n;++i){const unsigned g=(start+i)%total;int16_t* sm=ring_frame(g/half_frames,g%half_frames);sm[0]=sm[1]=0;}
}
void pl_fade_out(){
 if(!P.held||P.state!=1||!P.w.rate)return;
 const unsigned total=ring_pages*1024;
 const unsigned pos=(r32(regs,P.sd+4)/4)%total;
 const unsigned lead=256,ramp=P.w.rate/100>64?P.w.rate/100:64,tail=128;      // the card has already fetched a little ahead
 ramp_ring(pos+lead,ramp,false);zero_ring(pos+lead+ramp,tail);
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,t0=perf::ticks();
 for(;;){
  const unsigned now=(r32(regs,P.sd+4)/4)%total;
  if((now+total-pos)%total>=lead+ramp+tail/2)break;
  if(perf::ticks()-t0>per*60)break;
  asm volatile("pause");
 }
}
void pl_stop(){if(!P.broken)pl_fade_out();pl_release();P.state=0;P.filling=-1;P.synth=false;}
// Opens the sound chip and gets the ring ready (silent). `P.fmt` says what kind of sound.
bool pl_open(int force,bool song){
 uint16_t st=0;
 if(!open_controller(0,st,true))return false;
 P.hp=force==2||(force==0&&headphones_plugged(st));
 if(!prepare_output(st,P.hp,P.o))return false;
 if(pages.available<ring_pages*(song?2:1)+8){hsay("NOT ENOUGH FREE MEMORY.");return false;}
 P.held=true;P.got_pages=0;P.raw_pages=0;P.bdl=0;
 if(song)for(;P.raw_pages<ring_pages;++P.raw_pages){raw_ring[P.raw_pages]=pages.alloc();if(!raw_ring[P.raw_pages])break;}
 for(;P.got_pages<ring_pages;++P.got_pages){ring[P.got_pages]=pages.alloc();if(!ring[P.got_pages])break;}
 if(P.got_pages==ring_pages)P.bdl=pages.alloc();
 if(P.got_pages<ring_pages||!P.bdl||(song&&P.raw_pages<ring_pages)){hsay("OUT OF MEMORY.");pl_release();return false;}
 uint8_t* b=usbx::virt(P.bdl);for(unsigned i=0;i<4096;++i)b[i]=0;
 for(unsigned i=0;i<ring_pages;++i){
  uint8_t* e=b+i*16;
  for(unsigned k=0;k<8;++k)e[k]=uint8_t(ring[i]>>(8*k));
  e[8]=0;e[9]=0x10;
  uint8_t* pg=usbx::virt(ring[i]);for(unsigned k=0;k<4096;++k)pg[k]=0;
 }
 return true;
}
// Starts the chip reading the ring round and round.
bool pl_run(){
 const unsigned iss=(r16(regs,GCAP)>>8)&15;
 P.sd=0x80+0x20*iss;
 w8(regs,P.sd,1);if(!wait32(P.sd,1,1,20)){hsay("THE STREAM WOULD NOT RESET.");pl_release();return false;}
 w8(regs,P.sd,0);if(!wait32(P.sd,1,0,20)){hsay("THE STREAM WOULD NOT LEAVE RESET.");pl_release();return false;}
 w8(regs,P.sd+2,uint8_t(1<<4));
 w32(regs,P.sd+0x08,ring_pages*4096);w16(regs,P.sd+0x0C,ring_pages-1);w16(regs,P.sd+0x12,P.fmt);
 w32(regs,P.sd+0x18,uint32_t(P.bdl));w32(regs,P.sd+0x1C,uint32_t(P.bdl>>32));
 verb16(P.o.codec,P.o.dac,0x2,P.fmt);
 setv(P.o.codec,P.o.dac,0x706,0x10);
 { unsigned gain=0;gain_for(P.o.codec,P.o.dac,P.o.fg,false,gain);P.vol_max=gain; }
 pl_volume_apply();
 w8(regs,P.sd,r8(regs,P.sd)|2);
 P.state=1;
 return true;
}
bool pl_begin(const char* path,int force){
 if(!src_open(path,P.src))return false;
 if(const char* why=wav_parse(P.src,P.w)){hsay(why);src_close(P.src);return false;}
 if(!format_for(P.w.rate,P.fmt)){hsay("THE SOUND CHIP CANNOT PLAY ");hnum(P.w.rate);hsay(" HZ.");src_close(P.src);return false;}
 if(!pl_open(force,true)){if(!P.held)src_close(P.src);return false;}
 P.frame_in=P.w.channels*(P.w.bits/8);P.consumed=0;P.eof=false;
 P.total_frames=P.w.length/P.frame_in;P.crossings=0;P.last=0;P.finished=false;P.broken=false;
 P.filling=0;P.fill_at=0;EQ.begin(P.w.rate);
 if(!fill_some(half_frames)){hsay("THE FILE COULD NOT BE READ.");pl_release();return false;}
 P.filling=1;P.fill_at=0;                    // the second half is filled in pieces while the first plays
 return pl_run();
}
// Starts a track (stopping any other). `silent`: keep messages in `msg` instead of printing them.
bool pl_start(const char* path,int force,bool silent){
 pl_stop();quiet=silent;msg_len=0;msg[0]=0;
 const bool ok=pl_begin(path,force);
 quiet=false;
 return ok;
}
void pl_pause(bool on){
 if(!P.held||P.synth)return;
 if(on&&P.state==1){pl_fade_out();w8(regs,P.sd,r8(regs,P.sd)&uint8_t(~2));P.state=2;}
 else if(!on&&P.state==2){
  const unsigned total=ring_pages*1024;if(P.w.rate)ramp_ring((r32(regs,P.sd+4)/4)%total,P.w.rate/100>64?P.w.rate/100:64,true);   // 0.66.5: and fade back in
  w8(regs,P.sd,r8(regs,P.sd)|2);P.state=1;}
}
// ---- the engine sound (0.78.0) ---------------------------------------------------------------------------------
// The same ring, but filled by include/synth.hpp a quarter of a second ahead of where the chip is playing.
synth::Engine engine;unsigned engine_at=0;uint64_t engine_failed=0;      // engine_at: the next frame of the ring to write
void engine_fill(unsigned n){
 constexpr unsigned total=ring_pages*1024;const unsigned from=engine_at;
 synth::make(engine,P.w.rate,n,[&](unsigned i,int16_t v){const unsigned g=(from+i)%total;int16_t* s=ring_frame(g/half_frames,g%half_frames);s[0]=s[1]=v;});
 engine_at=(from+n)%total;
}
bool engine_start(){
 if(P.held)return false;                                                   // music is playing: it goes first
 if(engine_failed&&timer_ticks-engine_failed<1000)return false;             // no sound chip: ask again in ten seconds, not all the time
 quiet=true;msg_len=0;msg[0]=0;
 P.src=Src{};P.w=Wav{};P.w.channels=2;P.w.bits=16;P.w.rate=48000;
 bool ok=format_for(48000,P.fmt)&&pl_open(0,false);
 if(ok){
  P.frame_in=4;P.consumed=0;P.eof=false;P.total_frames=~0ull;P.crossings=0;P.last=0;P.finished=P.broken=false;P.filling=-1;P.fill_at=0;
  engine.pitch=engine.want_pitch;engine.loud=engine.noise=0;               // it comes up from nothing
  engine_at=512;engine_fill(P.w.rate/4);ok=pl_run();
 }
 quiet=false;P.synth=ok;engine_failed=ok?0:timer_ticks|1;
 return ok;
}
void engine_tick(){
 constexpr unsigned total=ring_pages*1024;
 const unsigned pos=(r32(regs,P.sd+4)/4)%total,ahead=P.w.rate/4;
 unsigned have=(engine_at+total-pos)%total;
 if(have<256||have>P.w.rate){engine_at=(pos+P.w.rate/20)%total;have=P.w.rate/20;}   // it ran out while the computer was busy: go on from here
 if(have<ahead)engine_fill(ahead-have);
}
// The equalizer's sliders, and its meters. Only a song goes through it, not the engine sound of a game.
inline bool eq_song(){return P.held&&!P.synth&&P.state!=0&&EQ.filled;}
inline unsigned eq_place(){return eq_song()?(r32(regs,P.sd+4)/4)%(ring_pages*1024):0;}
void eq_set(const peq::Setting& s){EQ.change(s,eq_song(),eq_place(),32768);}
uint64_t eq_meters(){return EQ.meters(eq_song()&&P.state==1,eq_place());}
// Frames played so far.
uint64_t pl_played(){
 if(!P.held)return 0;
 const unsigned pos=r32(regs,P.sd+4);const unsigned now=pos>=half_pages*4096?1:0;
 return P.crossings*half_frames+(pos-now*half_pages*4096)/4;
}
unsigned pl_seconds(){return P.held&&P.w.rate?unsigned(pl_played()/P.w.rate):0;}
unsigned pl_length(){return P.held&&P.w.rate?unsigned(P.total_frames/P.w.rate):0;}
// Call often. Keeps the ring filled and notices the end of the track.
void pl_tick(){
 if(!P.held||in_tick)return;
 in_tick=true;
 if(P.synth){engine_tick();in_tick=false;return;}
 const unsigned pos=r32(regs,P.sd+4);const unsigned now=pos>=half_pages*4096?1:0;
 if(now!=P.last){
  if(P.filling>=0&&!fill_some(half_frames)){P.broken=true;}
  P.filling=int(P.last);P.fill_at=0;P.last=now;++P.crossings;
 }
 if(!P.broken&&P.filling>=0){if(!fill_some(16384))P.broken=true;}else EQ.make(32768);
 if(P.broken){pl_stop();in_tick=false;return;}
 if(P.state==1&&pl_played()>=P.total_frames){pl_stop();P.finished=true;}
 in_tick=false;
}
}

void cmd_play(const char* path,int force){   // force: 0 automatic, 1 speaker, 2 headphones
 using namespace hdax;
 if(!pl_start(path,force,false))return;
 { const uint64_t secs=P.total_frames/P.w.rate;say("PLAYING ");say(path);say(" (");number(secs/60);say(":");if(secs%60<10)say("0");number(secs%60);say(")");say(P.hp?" ON THE HEADPHONES":" ON THE SPEAKER");say(". ESC STOPS.\n"); }
 for(;;){
  const char c=key();
  if(c==27||c=='q'||c=='Q')break;
  pl_tick();
  if(P.state==0)break;
  asm volatile("pause");
 }
 const bool bad=P.broken;
 pl_stop();
 say(bad?"THE FILE STOPPED ANSWERING; PLAYBACK ENDED.\n":"DONE.\n");
}

// ---- the microphones (0.91.0) ----------------------------------------------------------------------------------------
// include/hdamic.hpp finds the way from the built-in microphone, or the one in the jack, to a recording converter and switches it on. Moki
// Studio records through apps/studio/platform.inc (HdaShim), HDA MIC below tries a microphone on its own.
namespace hdax{
struct MicChip{unsigned codec;
 bool param(unsigned nid,unsigned p,uint32_t& a){return hdax::param(codec,nid,p,a);}
 bool verb(unsigned nid,unsigned v,unsigned p,uint32_t& a){return hdax::verb(codec,nid,v,p,a);}
 bool set(unsigned nid,unsigned v,unsigned p){return setv(codec,nid,v,p);}
 bool set16(unsigned nid,unsigned v,unsigned p){return verb16(codec,nid,v,p);}};
int mic_db=20;                                                            // how much louder a microphone is made (HDA MIC LEVEL)
bool mic_find(unsigned codec,unsigned fg,bool jack,hdamic::Way& w){MicChip c{codec};uint32_t n=0;if(!param(codec,fg,4,n))return false;return hdamic::find(c,(n>>16)&0xff,n&0xff,jack,w);}
// The recording stream (the controller's first input stream, number 2): resets it and points it at a list of buffers.
bool mic_stream(unsigned codec,unsigned adc,uint64_t bdl,unsigned bytes,unsigned entries){
 constexpr uint32_t sd=0x80;
 if(!((r16(regs,GCAP)>>8)&15))return false;
 w8(regs,sd,r8(regs,sd)&uint8_t(~2));wait32(sd,2,0,50);
 w8(regs,sd,1);if(!wait32(sd,1,1,20))return false;
 w8(regs,sd,0);if(!wait32(sd,1,0,20))return false;
 w8(regs,sd+2,uint8_t(2<<4));
 w32(regs,sd+0x08,bytes);w16(regs,sd+0x0C,uint16_t(entries-1));w16(regs,sd+0x12,0x0011);          // 48000 Hz, 16 bits, stereo
 w32(regs,sd+0x18,uint32_t(bdl));w32(regs,sd+0x1C,uint32_t(bdl>>32));
 return verb16(codec,adc,0x2,0x0011)&&setv(codec,adc,0x706,0x20);
}
// The chip may write to memory behind the processor's back: what the processor remembers of these bytes is dropped.
void forget_cached(const void* p,unsigned n){const auto* b=reinterpret_cast<const uint8_t*>(p);asm volatile("mfence":::"memory");for(unsigned i=0;i<n;i+=64)asm volatile("clflush (%0)"::"r"(b+i):"memory");asm volatile("mfence":::"memory");}
}
// HDA MIC [JACK]: five seconds from a microphone, how loud they were, and then they are played back.
void cmd_hda_mic(bool jack){
 using namespace hdax;constexpr unsigned most=240;
 pl_stop();
 uint16_t st=0;if(!open_controller(0,st,true))return;
 unsigned codec=0;while(codec<15&&!((st>>codec)&1))++codec;
 uint32_t sub=0;unsigned fg=0;param(codec,0,4,sub);
 for(unsigned f=(sub>>16)&0xff;f<((sub>>16)&0xff)+(sub&0xff);++f){uint32_t ty=0;if(param(codec,f,5,ty)&&(ty&0xff)==1){fg=f;break;}}
 hdamic::Way w;
 if(!fg||!mic_find(codec,fg,jack,w)){say(jack?"NO MICROPHONE JACK WAS FOUND.\n":"NO BUILT-IN MICROPHONE WAS FOUND.\n");return;}
 say(jack?"THE MICROPHONE IN THE JACK":"THE BUILT-IN MICROPHONE");say(": NODE ");number(w.pin);for(unsigned i=w.n;i-->0;){say(" -> ");number(w.step[i].nid);}say(" -> CONVERTER ");number(w.adc);say(". MADE ");number(unsigned(mic_db));say(" DB LOUDER.\n");
 static uint64_t page[most];unsigned got=0;const uint64_t bdl=pages.alloc();if(!bdl||pages.available<most+64){if(bdl)pages.free(bdl);say("NOT ENOUGH FREE MEMORY.\n");return;}
 for(;got<most;++got){page[got]=pages.alloc();if(!page[got])break;}
 const auto done=[&]{for(unsigned i=0;i<got;++i)pages.free(page[i]);pages.free(bdl);};
 if(got<most){done();say("NOT ENOUGH FREE MEMORY.\n");return;}
 uint8_t* b=usbx::virt(bdl);for(unsigned i=0;i<4096;++i)b[i]=0;
 for(unsigned i=0;i<most;++i){uint8_t* e=b+i*16;for(unsigned k=0;k<8;++k)e[k]=uint8_t(page[i]>>(8*k));e[9]=0x10;uint8_t* v=usbx::virt(page[i]);for(unsigned k=0;k<4096;++k)v[k]=0;forget_cached(v,4096);}
 forget_cached(b,4096);
 MicChip chip{codec};hdamic::open(chip,fg,w,mic_db);
 constexpr uint32_t sd=0x80;constexpr unsigned total=most*4096;
 if(!mic_stream(codec,w.adc,bdl,total,most)){done();say("THE RECORDING STREAM WOULD NOT START.\n");return;}
 net_delay_us(100000);                                                     // the microphone's bias voltage settles
 say("LISTENING FOR FIVE SECONDS. SAY SOMETHING... (ESC STOPS)\n");
 w8(regs,sd,r8(regs,sd)|2);
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,t0=perf::ticks();unsigned at=0;bool stop=false;
 while(perf::ticks()-t0<per*5000){const unsigned p=r32(regs,sd+4);if(p<at)break;at=p;if(key()==27){stop=true;break;}asm volatile("pause");}
 w8(regs,sd,r8(regs,sd)&uint8_t(~2));wait32(sd,2,0,50);hdamic::close(chip,w);
 const unsigned frames=(at>total?total:at)/4096*1024;
 if(frames<4096){done();say(stop?"STOPPED.\n":"NO SOUND DATA CAME IN: THE CHIP'S STREAM DID NOT MOVE.\n");return;}
 for(unsigned i=0;i<frames/1024;++i)forget_cached(usbx::virt(page[i]),4096);
 const auto frame=[&](unsigned i){return reinterpret_cast<int16_t*>(usbx::virt(page[i/1024]))+(i%1024)*2;};
 constexpr unsigned skip=4800;unsigned peak[2]={0,0};                       // the first tenth of a second is the microphone waking up
 for(unsigned c=0;c<2;++c){
  int64_t sum=0;for(unsigned i=skip;i<frames;++i)sum+=frame(i)[c];const int mid=frames>skip?int(sum/int64_t(frames-skip)):0;
  uint64_t power=0;for(unsigned i=0;i<frames;++i){int v=int(frame(i)[c])-mid;if(i<skip)v=0;const unsigned a=unsigned(v<0?-v:v);if(a>peak[c])peak[c]=a>32767?32767:a;power+=uint64_t(a)*a;}
  uint64_t mean=power/frames,root=0;for(uint64_t bit=1ull<<16;bit;bit>>=1)if((root+bit)*(root+bit)<=mean)root+=bit;
  const auto db=[](unsigned v){const int d=hdamic::decibels(v);if(d<0)say("-");number(unsigned(-d));say(" DB");};
  say(c?"RIGHT: LOUDEST ":"LEFT:  LOUDEST ");db(peak[c]);say(", AVERAGE ");db(unsigned(root));say("\n");
 }
 const unsigned loudest=peak[0]>peak[1]?peak[0]:peak[1];
 if(!loudest){done();say("ONLY SILENCE CAME IN (EVERY NUMBER WAS THE SAME). SEND CLAUDE A PHOTO OF THIS.\n");return;}
 if(loudest>32000)say("THAT WAS TOO LOUD. TRY HDA MIC LEVEL WITH A SMALLER NUMBER.\n");
 // Played back as loud as it can go (at most 40 times louder), so even a quiet recording can be judged by ear.
 unsigned gain=loudest?26000u*16/loudest:16;if(gain>640)gain=640;if(gain<16)gain=16;
 for(unsigned i=0;i<total/4;++i)for(unsigned c=0;c<2;++c){int v=i<frames&&i>=skip?int(int64_t(frame(i)[c])*gain/16):0;frame(i)[c]=int16_t(v>32767?32767:v<-32768?-32768:v);}
 for(unsigned i=0;i<most;++i)forget_cached(usbx::virt(page[i]),4096);
 Out o;if(!prepare_output(st,headphones_plugged(st),o)){done();return;}
 const uint32_t so=0x80+0x20*((r16(regs,GCAP)>>8)&15);
 w8(regs,so,1);wait32(so,1,1,20);w8(regs,so,0);wait32(so,1,0,20);
 w8(regs,so+2,uint8_t(1<<4));w32(regs,so+0x08,total);w16(regs,so+0x0C,most-1);w16(regs,so+0x12,0x0011);w32(regs,so+0x18,uint32_t(bdl));w32(regs,so+0x1C,uint32_t(bdl>>32));
 verb16(o.codec,o.dac,0x2,0x0011);setv(o.codec,o.dac,0x706,0x10);
 say("NOW PLAYING IT BACK...\n");w8(regs,so,r8(regs,so)|2);
 const uint64_t t1=perf::ticks();while(perf::ticks()-t1<per*(frames/48)&&key()!=27)asm volatile("pause");
 w8(regs,so,r8(regs,so)&uint8_t(~2));wait32(so,2,0,50);setv(o.codec,o.dac,0x706,0);
 done();say("DONE.\n");
}
