// The disc drive (0.84.2) as drive D:, read only. include/disc.hpp knows discs; this file has the wires (a SATA port in AHCI mode, or an old IDE port),
// looks now and then whether a disc went in or out, and makes D: a drive for the rest of MOKI (kernel/zhooks.inc). Included by main.cpp after drives.inc.
// The disc drive has a SATA port of its own: nothing here touches the port of the laptop's own drive. Data goes to the disc drive only through packet_out, for burning (kernel/burner.inc, 0.85.0).
namespace optical{
disc::Drive drive;
enum Wire{Nothing,Sata,Ide};Wire wire=Nothing;
ahcix::Session port;uint64_t mem[8]={};bool dmadir=false;char model[41]={};
bool ready=false,looked=false,busy=false;uint64_t next_ms=0;unsigned tries=0;
uint64_t now_ms(){return perf::ticks()/(tsc_per_ms?tsc_per_ms:1000000);}
// ---- SATA ----
// One command with its own waiting: an error leaves the port stopped, and it is started again here.
bool sata_send(uint8_t ata_cmd,const uint8_t* cdb,unsigned len,unsigned ms,uint8_t& err,bool send=false){                // send: the data goes to the drive (only kernel/burner.inc does that)
 using namespace ahcix;
 const uint32_t pb=port.pb;err=0xff;
 if(len>32768||(rd(port.base,pb+0x28)&15)!=3)return false;
 uint32_t* h=reinterpret_cast<uint32_t*>(vptr(port.clb));const unsigned parts=(len+4095)/4096;
 h[0]=5u|(cdb?1u<<5:0u)|(send?1u<<6:0u)|(parts<<16);h[1]=0;h[2]=uint32_t(port.ct);h[3]=uint32_t(port.ct>>32);
 uint8_t* t=vptr(port.ct);for(unsigned i=0;i<0x80;++i)t[i]=0;
 t[0]=0x27;t[1]=0x80;t[2]=ata_cmd;
 // "by itself" (DMA) only for round sizes: many disc drives stumble over it otherwise (Linux does the same)
 if(cdb){t[3]=len&&!(len&15)?uint8_t(1|(dmadir&&!send?4:0)):uint8_t(0);t[5]=uint8_t(len);t[6]=uint8_t(len>>8);for(unsigned i=0;i<12;++i)t[0x40+i]=cdb[i];}
 uint32_t* p=reinterpret_cast<uint32_t*>(t+0x80);
 for(unsigned i=0;i<parts;++i){const unsigned n=len-i*4096<4096?len-i*4096:4096;p[i*4]=uint32_t(mem[i]);p[i*4+1]=uint32_t(mem[i]>>32);p[i*4+2]=0;p[i*4+3]=((n+1)&~1u)-1;}
 usbx::fence();
 wr(port.base,pb+0x30,0xffffffffu);wr(port.base,pb+0x10,0xffffffffu);wr(port.base,pb+0x38,1);
 const uint64_t start=now_ms();bool done=false,bad=false;
 for(;;){
  const uint32_t is=rd(port.base,pb+0x10);
  if(is&0x78000000u){bad=true;break;}                                                 // the drive said no, or the line had an error
  if(!(rd(port.base,pb+0x38)&1)){done=true;break;}
  if(now_ms()-start>ms)break;
  asm volatile("pause");
 }
 const uint32_t tfd=rd(port.base,pb+0x20);
 if(done&&!(tfd&1)){err=0;return true;}
 if(bad||done)err=uint8_t(tfd>>8);
 uint32_t c=rd(port.base,pb+0x18);wr(port.base,pb+0x18,c&~CMD_ST);wait_for(port.base,pb+0x18,CMD_CR,0,600);
 if(rd(port.base,pb+0x20)&0x88){                                                       // still in the middle of something: a fresh start of the line to this drive
  const uint32_t sc=rd(port.base,pb+0x2c);wr(port.base,pb+0x2c,(sc&~15u)|1);net_delay_us(2000);wr(port.base,pb+0x2c,sc&~15u);wait_for(port.base,pb+0x28,15,3,1000);
 }
 wr(port.base,pb+0x30,0xffffffffu);wr(port.base,pb+0x10,0xffffffffu);wait_for(port.base,pb+0x20,0x88,0,1000);
 c=rd(port.base,pb+0x18);wr(port.base,pb+0x18,c|CMD_ST);
 return false;
}
bool sata_find(){
 using namespace ahcix;
 if(!pci_count)pci_scan();
 for(unsigned i=0;i<pci_count;++i){
  const PciDevice& d=pci_devices[i];if(d.cls!=0x01||d.sub!=0x06||d.progif!=0x01)continue;
  const uint64_t phys=dsk::bar_phys(d,0x24);if(!phys)continue;
  pci_write(d.bus,d.dev,d.fn,4,(pci_read(d.bus,d.dev,d.fn,4)&0xffffu)|0x6u);
  const uint64_t base=A.on?A.base:map_mmio(phys,0x2000);if(!base)continue;
  const uint32_t cap=rd(base,0),ghc=rd(base,4),pi=rd(base,0x0c);if(cap==0xffffffffu||!(ghc>>31))continue;
  for(unsigned p=0;p<32;++p){
   if(!((pi>>p)&1)||(A.on&&A.base==base&&A.port==p))continue;                          // never the port of drive C
   const uint32_t pb=0x100+0x80u*p;if((rd(base,pb+0x28)&15)!=3||rd(base,pb+0x24)!=0xEB140101u)continue;
   const bool wide=(cap>>31)&1;bool ok=true;for(auto& m:mem){if(!m)m=zeroed_page();if(!m||(!wide&&(m>>32)))ok=false;}
   if(!ok||!open_port(base,p,wide,port))continue;
   uint8_t e;if(sata_send(0xA1,nullptr,512,5000,e)){const uint16_t* w=reinterpret_cast<const uint16_t*>(vptr(mem[0]));text_from_words(w,27,20,model);dmadir=(w[62]&0x8000)!=0;}
   wire=Sata;return true;
  }
 }
 return false;
}
// ---- IDE: the second drive of the second port, in the old way, one word at a time (this is what the test machine has) ----
constexpr uint16_t io=0x170,ctl=0x376;
bool ide_wait(uint8_t mask,uint8_t want,unsigned ms){const uint64_t s=now_ms();for(;;){const uint8_t v=in(uint16_t(io+7));if(!(v&0x80)&&(v&mask)==want)return true;if(now_ms()-s>ms)return false;asm volatile("pause");}}
bool ide_send(const uint8_t* cdb,uint8_t* to,unsigned len,unsigned ms,uint8_t& err){
 err=0xff;out(uint16_t(io+6),0xb0);for(unsigned i=0;i<4;++i)(void)in(ctl);
 if(!ide_wait(8,0,2000))return false;
 out(uint16_t(io+1),0);out(uint16_t(io+4),0);out(uint16_t(io+5),0x80);out(uint16_t(io+7),0xa0);for(unsigned i=0;i<4;++i)(void)in(ctl);
 if(!ide_wait(9,8,2000))return false;
 ata::write_words(io,cdb,6);
 for(unsigned got=0;;){
  for(unsigned i=0;i<4;++i)(void)in(ctl);
  if(!ide_wait(0,0,ms))return false;
  const uint8_t v=in(uint16_t(io+7));
  if(v&1){err=in(uint16_t(io+1));return false;}
  if(!(v&8)){err=0;return true;}
  unsigned n=in(uint16_t(io+4))|(unsigned(in(uint16_t(io+5)))<<8);
  for(;n>1;n-=2){const uint16_t w=ata::in16(io);if(got+2<=len){to[got]=uint8_t(w);to[got+1]=uint8_t(w>>8);}got+=2;}
  if(n)(void)ata::in16(io);
 }
}
bool ide_find(){
 out(uint16_t(io+6),0xb0);for(unsigned i=0;i<4;++i)(void)in(ctl);
 const uint8_t v=in(uint16_t(io+7));if(v==0xff)return false;
 out(uint16_t(io+7),0x08);net_delay_us(3000);out(uint16_t(io+6),0xb0);for(unsigned i=0;i<4;++i)(void)in(ctl);          // "reset yourself": a disc drive answers with its signature
 if(!ide_wait(0,0,1000)||in(uint16_t(io+4))!=0x14||in(uint16_t(io+5))!=0xeb)return false;
 wire=Ide;return true;
}
bool wire_send(const uint8_t* cdb,uint8_t* to,unsigned len,unsigned ms,uint8_t& err){
 if(wire==Ide)return ide_send(cdb,to,len,ms,err);
 if(wire!=Sata)return false;
 if(!sata_send(0xA0,cdb,len,ms,err))return false;
 for(unsigned i=0;i<len;i+=4096)__builtin_memcpy(to+i,ahcix::vptr(mem[i/4096]),len-i<4096?len-i:4096);
 return true;
}
bool explain(uint8_t err,disc::Sense& s){                                              // asks the drive why it said no
 s.key=err==0xff?0xff:uint8_t(err>>4);
 if(err==0xff)return false;
 const uint8_t c[12]={3,0,0,0,18,0};uint8_t b[18]={};if(wire_send(c,b,18,3000,err)&&(b[0]&0x70)==0x70){s.key=b[2]&15;s.asc=b[12];s.ascq=b[13];}
 return false;
}
bool packet(void*,const uint8_t* cdb,uint8_t* to,unsigned len,unsigned ms,disc::Sense& s){
 uint8_t err;return wire_send(cdb,to,len,ms,err)||explain(err,s);
}
bool packet_out(void*,const uint8_t* cdb,const uint8_t* from,unsigned len,unsigned ms,disc::Sense& s){
 if(wire!=Sata||len>32768){s.key=5;s.asc=0x20;return false;}
 for(unsigned i=0;i<len;i+=4096)__builtin_memcpy(ahcix::vptr(mem[i/4096]),from+i,len-i<4096?len-i:4096);
 usbx::fence();uint8_t err;return sata_send(0xA0,cdb,len,ms,err,true)||explain(err,s);
}
// ---- a disc comes and goes ----
unsigned news=0;                                                                       // for the desktop: 1 show its files, 2 it is gone, 4 say `note`, 8 show its songs, 16 only bring Files up to date
bool settled=false;                                                                     // 0.92.1: known what was in the drive when MOKI started. That disc opens nothing: only one that is put in later does
char note[300]={};
void tell(const char* a){unsigned n=0;for(;*a&&n+1<sizeof note;++a)note[n++]=*a;note[n]=0;news|=4;log("DISC: ");log(note);log("\n");}
void gone(){
 if(hdax::P.held&&hdax::P.src.d)hdax::pl_stop();
 if(ready){news=(news&~25u)|2u;log("DISC: taken out\n");}
 ready=looked=false;tries=0;drive.forget();
}
void forget_disc(bool quiet){looked=quiet;ready=false;next_ms=now_ms()+1500;}          // after burning: look at the disc anew, or (quiet) leave it until it was out
}
namespace burner{bool busy();void command(int,char**);}
namespace optical{
void tick(){
 if(busy||burner::busy())return;
 const uint64_t t=now_ms();
 if(!next_ms){next_ms=t+3000;return;}                                                 // not while MOKI is starting
 if(t<next_ms)return;
 busy=true;next_ms=t+2000;
 if(wire==Nothing){if(!sata_find()&&!(!ahci_active()&&ide_find()))next_ms=~0ull;else{drive.packet=&packet;log("DISC: there is a disc drive ");log(model);log("\n");next_ms=t+100;}busy=false;return;}
 if(drive.ready()){
  if(!looked){
   looked=true;const bool ok=drive.look(),was_in=!settled;settled=true;
   if(ok){
    ready=true;log("DISC: ");log(drive.label);log(drive.songs?" (music)":"");log("\n");
    news=(news&~2u)|(was_in?16u:drive.songs?8u:1u);if(was_in)log("DISC: was in at the start\n");
    else if(drive.movie)tell("This is a movie disc. Its files are on D:, but MOKI cannot play movies yet.");
   }else if(was_in)log("DISC: was in at the start, not readable\n");
   else if(drive.kind==disc::Kind::Blank)tell("This disc is blank. To put something on it, select songs or files in Files (hold Ctrl and click), right-click them and choose Burn to disc.");
   else tell("A disc went in, but MOKI does not know how it is written, so it cannot be read.");
  }
 }else if(drive.no_disc()){settled=true;if(looked)gone();tries=0;}
 else if(drive.changed()){if(looked)gone();next_ms=t+200;}
 else if(drive.sense.key==0xff){if(++tries>5){if(looked)gone();next_ms=t+30000;}}
 else next_ms=t+500;                                                                  // it is getting up to speed
 busy=false;
}
bool eject(){if(wire==Nothing||burner::busy())return false;settled=true;gone();news&=~2u;news|=2u;const bool ok=drive.tray(true);next_ms=now_ms()+1500;return ok;}
// ---- D: for the rest of MOKI: the same calls that Z: answers ----
struct Open{disc::Entry e;uint64_t at=0;bool on=false;};Open piece;
const char* const only_read="D: is a disc. It can be read, not changed.";
const char* const no_read="The disc could not be read there. It may be dirty or scratched.";
int kind(const char* p){disc::Entry e;if(!ready||busy)return 0;return drive.resolve(p,e)?e.dir?2:1:0;}
uint64_t size(const char* p){disc::Entry e;return ready&&drive.resolve(p,e)&&!e.dir?e.size:0;}
bool list(const char* p,void* c,bool(*fn)(void*,const char*,bool,uint32_t)){if(!ready)return false;return drive.list(p,[&](const disc::Entry& e){return fn(c,e.name,e.dir,e.size>0xffffffffull?0xffffffffu:uint32_t(e.size));});}
const char* read_all(const char* p,uint8_t* to,uint64_t cap,uint64_t& n){
 disc::Entry e;if(!ready)return "There is no disc in D:.";if(!drive.resolve(p,e)||e.dir)return "That file is not on the disc.";if(e.size>cap)return "THE FILE IS TOO LARGE.";
 for(n=0;n<e.size;){const unsigned k=e.size-n<65536?unsigned(e.size-n):65536;if(!drive.read(e,n,to+n,k))return no_read;n+=k;}
 return nullptr;}
const char* rbegin(const char* p,uint64_t& n){piece.on=false;if(!ready)return "There is no disc in D:.";if(!drive.resolve(p,piece.e)||piece.e.dir)return "That file is not on the disc.";n=piece.e.size;piece.at=0;piece.on=true;return nullptr;}
const char* rchunk(uint8_t* to,uint32_t cap,uint32_t& got){if(!ready||!piece.on)return "There is no disc in D:.";const uint64_t left=piece.e.size-piece.at;got=left<cap?uint32_t(left):cap;if(got&&!drive.read(piece.e,piece.at,to,got))return no_read;piece.at+=got;return nullptr;}
const char* rend(){piece.on=false;return nullptr;}
// ---- the Console ----
bool on_d(const char* p){return p[0]&&p[1]==':'&&jfs::fold(p[0])=='D';}
bool command(int argc,char** a){
 if(jfs::same(a[0],"BURN")){burner::command(argc,a);return true;}
 if(jfs::same(a[0],"EJECT")&&argc==2&&jfs::same(a[1],"D:")){say(wire==Nothing?"THERE IS NO DISC DRIVE.\n":eject()?"THE DRAWER IS OPEN.\n":"THE DRIVE DID NOT OPEN.\n");return true;}
 if(argc<2||!on_d(a[1]))return false;
 const bool dir=jfs::same(a[0],"DIR"),copy=jfs::same(a[0],"COPY"),type=jfs::same(a[0],"TYPE");
 if(!dir&&!copy&&!type){if(jfs::same(a[0],"PLAY")||jfs::same(a[0],"MP3")||jfs::same(a[0],"MASTER"))return false;say("ON D: YOU CAN USE DIR, TYPE, COPY, PLAY AND EJECT.\n");return true;}
 if(!ready){say(wire==Nothing?"THERE IS NO DISC DRIVE.\n":"THERE IS NO DISC IN D:.\n");return true;}
 disc::Entry e;if(!drive.resolve(a[1],e)){say("THAT IS NOT ON THE DISC.\n");return true;}
 if(dir){
  if(!e.dir){say("THAT IS A FILE.\n");return true;}
  unsigned files=0,folders=0;say("DISC ");say(drive.label);say("\n");
  if(!drive.list(a[1],[&](const disc::Entry& x){if(x.dir){say("<DIR>        ");++folders;}else{char t[24];unsigned k=0;uint64_t v=x.size;do{t[k++]=char('0'+v%10);v/=10;}while(v);for(unsigned i=k;i<12;++i)say(" ");while(k){const char o[2]={t[--k],0};say(o);}say(" ");++files;}say(x.name);say("\n");return true;})){say(no_read);say("\n");}
  number(files);say(" FILES, ");number(folders);say(" FOLDERS\n");return true;}
 if(e.dir){say("THAT IS A FOLDER.\n");return true;}
 if(type){static uint8_t b[4097];for(uint64_t at=0;at<e.size;){const unsigned k=e.size-at<4096?unsigned(e.size-at):4096;if(!drive.read(e,at,b,k)){say(no_read);say("\n");return true;}for(unsigned i=0;i<k;++i)if(b[i]!='\n'&&(b[i]<32||b[i]>126))b[i]=b[i]=='\r'||b[i]==9?' ':'.';b[k]=0;say(reinterpret_cast<char*>(b));at+=k;}say("\n");return true;}
 if(argc!=3){say("USE COPY D:\\FILE C:\\FOLDER\n");return true;}
 char to[1024];const char* leaf=e.name;const bool to_b=bpath(a[2]);uint64_t at=0;
 const auto fill=[&](uint8_t* b,unsigned n){if(!drive.read(e,at,b,n))return false;at+=n;return true;};
 if(to_b){
  if(!b_target(a[2],leaf,to))return true;fat32::Entry x;
  if(!exchange.mounted){say("THERE IS NO THUMB DRIVE IN B:.\n");return true;}
  if(exchange_exists(to,x)&&(x.directory||!confirm("OVERWRITE DESTINATION FILE?")))return true;
  if(e.size>exchange.file_most()){say("THIS DRIVE (FAT32) CANNOT HOLD A FILE OF 4 GB OR MORE.\n");return true;}
  say(exchange.write_stream(to,e.size,fill)?"OK. COPIED TO B:.\n":at<e.size?"THE DISC COULD NOT BE READ, OR THE DRIVE IS FULL.\n":"COULD NOT WRITE TO B:.\n");return true;}
 const int id=filesystem.resolve(a[2]);
 if(id>=0&&filesystem.entries()[id].kind==2){filesystem.path(unsigned(id),to,sizeof to);unsigned n=unsigned(jfs::length(to));if(n&&to[n-1]!='\\')to[n++]='\\';for(const char* q=leaf;*q&&n+1<sizeof to;++q)to[n++]=*q;to[n]=0;}
 else{unsigned n=0;for(const char* q=a[2];*q&&n+1<sizeof to;++q)to[n++]=*q;to[n]=0;}
 if(filesystem.resolve(to)>=0&&!confirm("OVERWRITE DESTINATION FILE?"))return true;
 if(filesystem.store_stream(to,e.size,fill))say("OK. COPIED FROM THE DISC.\n");else storage_error();
 return true;
}
// ---- songs for the Player (kernel/hda.inc) ----
disc::Entry song;
bool song_open(const char* p,uint64_t& n){if(!ready||!drive.resolve(p,song)||song.dir)return false;n=song.size;return true;}
bool song_read(uint64_t at,uint8_t* to,unsigned n){return ready&&!busy&&drive.read(song,at,to,n);}
bool is_ready(){return ready;}
void start(){                                                                          // D: answers from now on (kernel/zhooks.inc)
 dhooks.mounted=&is_ready;dhooks.kind=&kind;dhooks.list=&list;dhooks.read_all=&read_all;dhooks.size=&size;dhooks.rbegin=&rbegin;dhooks.rchunk=&rchunk;dhooks.rend=&rend;
 dhooks.write_all=[](const char*,const void*,uint32_t)->const char*{return only_read;};dhooks.remove=[](const char*,bool)->const char*{return only_read;};dhooks.make_dir=[](const char*)->const char*{return only_read;};
 dhooks.wbegin=[](const char*)->const char*{return only_read;};
}
}
