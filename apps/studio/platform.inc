// Moki Studio: the few things it needs from MOKI 64 itself, in one place. Included inside
// namespace gui by kernel/desktop.inc, just before apps/studio/studio.inc. The host tests
// (tests/studio_gui.cpp) supply their own versions of everything here.
//
//   ports and PCI     find the AC'97 card, switch on its I/O and bus mastering
//   memory            4 KB pages for audio (from the kernel's page pool, through the direct map),
//                     DMA pages for the card, and long runs of pages for whole WAV files
//   files             read and write on C: (JoeFS 64) and B: (the FAT32 exchange disk)

// ---- ports ------------------------------------------------------------------------------------------
// "memory": audio written to a DMA buffer is never moved past the port write that gives it to the card.
// 0.62.0: the laptop has no AC'97 chip but a High Definition Audio one. Rather than teach the driver two
// chips, the HDA chip is wrapped to LOOK like an AC'97 card at two made-up port ranges: the driver writes
// "run" and reads "which buffer is playing" exactly as before, and the shim turns that into an HDA stream
// (kernel/hda.inc, the same code the Player uses). Playing works, and since 0.91.0 recording from the built-in microphone or the one in the jack.
bool st_hda_mode=false;          // true: the card is the HDA chip behind the fake ports below
int st_vol=40;                   // 0.62.6: listening volume in percent (the chip used to play at full)
int st_sound=0;                  // 0.62.5: Studio's own Sound button: 0 Auto, 1 Speaker, 2 Headphones
bool st_input_missing=false;     // true: this card cannot record (yet)
constexpr uint16_t st_fake_nam=0xFE00,st_fake_nabm=0xFF00;
struct HdaShim {
 uint32_t list_phys=0;uint64_t bdl=0;bool running=false;uint32_t sd=0;
 unsigned epoch=0;int route=-1;bool prepared=false;unsigned codec=0,dac=0,vol_max=0;
 void apply_volume(){if(!prepared||!vol_max)return;unsigned g=vol_max*unsigned(st_vol<0?0:st_vol>100?100:st_vol)/100;using namespace hdax;verb16(codec,dac,0x3,0xB000u|g|(st_vol<=0?0x80u:0u));}
 static constexpr unsigned buffers=32,buffer_bytes=2048;
 bool prepare(){   // find the controller and switch the output path on (again when the Sound setting changed)
  using namespace hdax;
  if(prepared&&epoch==hdax::epoch&&route==st_sound)return true;
  pl_stop();quiet=true;msg_len=0;msg[0]=0;
  uint16_t st=0;bool ok=open_controller(0,st,true)!=nullptr;
  Out o;
  if(ok){const bool hp=st_sound==2||(st_sound==0&&headphones_plugged(st));ok=prepare_output(st,hp,o);}
  quiet=false;
  if(!ok)return prepared=false;
  const unsigned iss=(r16(regs,GCAP)>>8)&15;sd=0x80+0x20*iss;
  uint16_t fmt=0;if(!format_for(48000,fmt))return prepared=false;
  verb16(o.codec,o.dac,0x2,fmt);setv(o.codec,o.dac,0x706,0x10);
  w8(regs,sd,1);wait32(sd,1,1,20);w8(regs,sd,0);wait32(sd,1,0,20);
  w8(regs,sd+2,uint8_t(1<<4));w16(regs,sd+0x12,fmt);
  epoch=hdax::epoch;route=st_sound;prepared=true;codec=o.codec;dac=o.dac;fg=o.fg;{unsigned gain=0;gain_for(o.codec,o.dac,o.fg,false,gain);vol_max=gain;}return true;
 }
 // ---- recording (0.91.0) ----
 uint32_t in_list=0;uint64_t in_bdl=0;bool in_run=false,jack=false,way_for=false,way_ok=false,failed=false;unsigned in_epoch=0,seen=0,failed_epoch=0,fg=0;uint64_t seen_at=0;hdamic::Way way;hdamic::Place place;
 bool has_mic(){return prepared&&(hdax::mic_find(codec,fg,false,way)||hdax::mic_find(codec,fg,true,way));}
 // Switches the wanted microphone on. When the computer has only the other one, that one.
 bool in_prepare(){
  using namespace hdax;
  if(!prepare())return false;
  if(way_ok&&in_epoch==hdax::epoch&&way_for==jack)return true;
  MicChip c{codec};if(way_ok&&in_epoch==hdax::epoch)hdamic::close(c,way);
  way_ok=mic_find(codec,fg,jack,way)||mic_find(codec,fg,!jack,way);if(!way_ok)return false;
  hdamic::open(c,fg,way,mic_db);in_epoch=hdax::epoch;way_for=jack;return true;}
 uint64_t in_page(unsigned i)const{const uint8_t* d=reinterpret_cast<const uint8_t*>(uint64_t(in_list)+hd_req.response->offset)+i*8;uint64_t p=0;for(unsigned k=0;k<4;++k)p|=uint64_t(d[k])<<(8*k);return p;}
 void in_forget(unsigned i){hdax::forget_cached(reinterpret_cast<const void*>(in_page(i)+hd_req.response->offset),buffer_bytes);}
 void in_stop(){if(in_run&&hdax::regs&&in_epoch==hdax::epoch){hdax::w8(hdax::regs,0x80,hdax::r8(hdax::regs,0x80)&uint8_t(~2));hdax::wait32(0x80,2,0,50);}in_run=false;}
 void in_start(){
  using namespace hdax;
  in_stop();if(P.held||!in_list)return;                                       // the Player or a game has the sound chip: it goes first
  if(failed&&failed_epoch==hdax::epoch)return;                                // no use asking again and again
  if(!in_prepare()){failed=true;failed_epoch=hdax::epoch;return;}
  failed=false;
  if(!in_bdl){in_bdl=::pages.alloc();if(!in_bdl)return;}
  uint8_t* b=reinterpret_cast<uint8_t*>(in_bdl+hd_req.response->offset);
  for(unsigned i=0;i<4096;++i)b[i]=0;
  for(unsigned i=0;i<buffers;++i){uint8_t* e=b+i*16;const uint64_t p=in_page(i);for(unsigned k=0;k<4;++k)e[k]=uint8_t(p>>(8*k));e[8]=uint8_t(buffer_bytes);e[9]=uint8_t(buffer_bytes>>8);in_forget(i);}
  forget_cached(b,4096);
  if(!mic_stream(codec,way.adc,in_bdl,buffers*buffer_bytes,buffers))return;
  place.begin(buffers*buffer_bytes,r16(regs,0x90));seen=0;seen_at=perf::ticks();in_run=true;
  w8(regs,0x80,r8(regs,0x80)|2);}
 // Which buffer the chip is filling. The ones before it are ready to be read.
 unsigned in_buffer(){
  if(!in_run||in_epoch!=hdax::epoch)return seen;
  const unsigned now=place.at(hdax::r32(hdax::regs,0x84))/buffer_bytes;
  while(seen!=now){in_forget(seen);seen=(seen+1)%buffers;}
  seen_at=perf::ticks();return now;}
 // False when nobody looked for so long that the chip has gone round and written over what was not read yet.
 bool in_alive()const{const uint64_t per=tsc_per_ms?tsc_per_ms:1000000;return in_run&&in_epoch==hdax::epoch&&perf::ticks()-seen_at<per*300;}
 void in_choose(bool in_the_jack){
  if(jack==in_the_jack)return;
  jack=in_the_jack;failed=false;if(!in_run)return;in_stop();in_start();}
 void in_level(){if(way_ok&&in_epoch==hdax::epoch){hdax::MicChip c{codec};hdamic::open(c,fg,way,hdax::mic_db);}}
 void stop(){if(running&&hdax::regs){hdax::w8(hdax::regs,sd,hdax::r8(hdax::regs,sd)&uint8_t(~2));hdax::wait32(sd,2,0,50);}running=false;}
 void start(){
  using namespace hdax;
  stop();if(!prepare())return;apply_volume();
  if(!bdl){bdl=::pages.alloc();if(!bdl)return;}
  uint8_t* b=reinterpret_cast<uint8_t*>(bdl+hd_req.response->offset);
  const uint8_t* d=reinterpret_cast<const uint8_t*>(uint64_t(list_phys)+hd_req.response->offset);   // the driver's 32 descriptors
  for(unsigned i=0;i<4096;++i)b[i]=0;
  for(unsigned i=0;i<buffers;++i){
   uint8_t* e=b+i*16;
   for(unsigned k=0;k<4;++k)e[k]=d[i*8+k];                       // address (below 4 GB)
   e[8]=uint8_t(buffer_bytes);e[9]=uint8_t(buffer_bytes>>8);     // length; no interrupt
  }
  w8(regs,sd,r8(regs,sd)&uint8_t(~2));
  w32(regs,sd+0x08,buffers*buffer_bytes);w16(regs,sd+0x0C,buffers-1);
  w32(regs,sd+0x18,uint32_t(bdl));w32(regs,sd+0x1C,uint32_t(bdl>>32));
  w8(regs,sd,r8(regs,sd)|2);running=true;
 }
 unsigned lpib(){return running?hdax::r32(hdax::regs,sd+4)%(buffers*buffer_bytes):0;}
};
HdaShim st_shim;
void st_apply_volume(){st_shim.apply_volume();}
void mic_level(int db){hdax::mic_db=db;st_shim.in_level();}
struct StudioIo {
 static bool fake(uint16_t p){return st_hda_mode&&p>=st_fake_nam;}
 uint8_t in8(uint16_t p){
  if(fake(p)){const unsigned o=p-st_fake_nabm;if(o==0x14)return uint8_t(st_shim.lpib()/HdaShim::buffer_bytes);if(o==0x1b)return st_shim.running?1:0;if(o==0x04)return uint8_t(st_shim.in_buffer());if(o==0x0b)return st_shim.in_run?1:0;return 0;}
  uint8_t v;asm volatile("inb %1,%0":"=a"(v):"Nd"(p):"memory");return v;}
 uint16_t in16(uint16_t p){
  if(fake(p)){const unsigned o=p-st_fake_nabm;if(o==0x16)return st_shim.running?0:1;if(o==0x06)return st_shim.in_alive()?0:1;
   if(o==0x18)return uint16_t((HdaShim::buffer_bytes-st_shim.lpib()%HdaShim::buffer_bytes)/2);return 0;}
  uint16_t v;asm volatile("inw %1,%0":"=a"(v):"Nd"(p):"memory");return v;}
 uint32_t in32(uint16_t p){
  if(fake(p))return p==st_fake_nabm+0x30?0x100u:0u;
  uint32_t v;asm volatile("inl %1,%0":"=a"(v):"Nd"(p):"memory");return v;}
 void out8(uint16_t p,uint8_t v){
  if(fake(p)){if(p==st_fake_nabm+0x1b){if(v&1)st_shim.start();else st_shim.stop();}else if(p==st_fake_nabm+0x0b){if(v&1)st_shim.in_start();else st_shim.in_stop();}return;}
  asm volatile("outb %0,%1"::"a"(v),"Nd"(p):"memory");}
 void out16(uint16_t p,uint16_t v){if(fake(p)){if(p==st_fake_nam+0x1a)st_shim.in_choose(v==0);return;}asm volatile("outw %0,%1"::"a"(v),"Nd"(p):"memory");}
 void out32(uint16_t p,uint32_t v){if(fake(p)){if(p==st_fake_nabm+0x10)st_shim.list_phys=v;else if(p==st_fake_nabm)st_shim.in_list=v;return;}asm volatile("outl %0,%1"::"a"(v),"Nd"(p):"memory");}
 void pause(){asm volatile("outb %0,%1"::"a"(uint8_t(0)),"Nd"(uint16_t(0x80)):"memory");}                   // about a microsecond: the classic POST-port delay
};

// The first AC'97 controller on the PCI bus: its mixer (BAR0) and bus-master (BAR1) ports.
bool st_find_card(uint16_t& nam,uint16_t& nabm,char* what,unsigned cap){
 if(!::pci_count)::pci_scan();
 for(unsigned pass=0;pass<2;++pass)for(unsigned i=0;i<::pci_count;++i){
  const PciDevice& d=::pci_devices[i];
  // first pass: devices known to be AC'97; second: any audio device with two I/O BARs
  if(pass==0?!ac97::known(d.vendor,d.device):!(d.cls==0x04&&d.sub==0x01))continue;
  const uint32_t bar0=::pci_read(d.bus,d.dev,d.fn,0x10),bar1=::pci_read(d.bus,d.dev,d.fn,0x14);
  if(!(bar0&1)||!(bar1&1)||!(bar0&0xfffc)||!(bar1&0xfffc))continue;
  uint32_t command=::pci_read(d.bus,d.dev,d.fn,0x04)&0xffff;
  command|=0x0001|0x0004|0x0400;               // I/O space, bus master, no interrupt line
  ::pci_write(d.bus,d.dev,d.fn,0x04,command);
  nam=uint16_t(bar0&0xfffc);nabm=uint16_t(bar1&0xfffc);
  studio::copy(what,"AC'97 ",cap);
  const char hex[]="0123456789abcdef";char id[10]={hex[d.vendor>>12],hex[(d.vendor>>8)&15],hex[(d.vendor>>4)&15],hex[d.vendor&15],':',hex[d.device>>12],hex[(d.device>>8)&15],hex[(d.device>>4)&15],hex[d.device&15],0};
  studio::cat(what,cap,id);
  log("STUDIO: sound card ");log(what);log("\n");
  return true;
 }
 // No AC'97: the laptop's HDA chip, wrapped (see HdaShim above).
 st_hda_mode=true;
 if(st_shim.prepare()){
  nam=st_fake_nam;nabm=st_fake_nabm;st_input_missing=!st_shim.has_mic();
  studio::copy(what,st_input_missing?"HDA (playing only)":"HDA",cap);log("STUDIO: sound card HDA\n");
  return true;
 }
 st_hda_mode=false;
 return false;
}

// ---- memory -----------------------------------------------------------------------------------------
// Studio leaves at least this much of the page pool for the rest of MOKI 64.
constexpr uint64_t st_reserve_pages=8192;     // 32 MB
uint64_t st_direct(){return hd_req.response->offset;}
int16_t* st_page_alloc(void*){
 if(::pages.available<=st_reserve_pages)return nullptr;
 const uint64_t p=::pages.alloc();
 return p?reinterpret_cast<int16_t*>(p+st_direct()):nullptr;
}
void st_page_free(void*,int16_t* v){if(v)::pages.free(reinterpret_cast<uint64_t>(v)-st_direct());}
uint64_t st_free_bytes(){return ::pages.available>st_reserve_pages?(::pages.available-st_reserve_pages)*4096:0;}
// A zeroed page for the card's DMA (its physical address fits in 32 bits: the pool is below 1 GB).
bool st_dma_page(void*& virt,uint32_t& phys){
 const uint64_t p=::pages.alloc();if(!p)return false;
 auto* q=reinterpret_cast<uint64_t*>(p+st_direct());for(unsigned i=0;i<512;++i)q[i]=0;
 virt=q;phys=uint32_t(p);return true;
}
// One run of physically consecutive pages, so a whole WAV file can be handed to the file system.
uint8_t* st_stage_alloc(uint64_t bytes){
 const uint64_t n=(bytes+4095)/4096;
 if(!n||::pages.available<n+st_reserve_pages/4)return nullptr;
 uint64_t run=0;
 for(uint64_t p=256;p<mokie::Pages::count;++p){            // never the first megabyte
  if(::pages.state[p]!=1){run=0;continue;}
  if(++run<n)continue;
  const uint64_t first=p+1-n;
  for(uint64_t q=first;q<=p;++q)::pages.state[q]=2;
  ::pages.available-=n;
  return reinterpret_cast<uint8_t*>(first*4096+st_direct());
 }
 return nullptr;
}
void st_stage_free(uint8_t* v,uint64_t bytes){
 if(!v)return;const uint64_t first=reinterpret_cast<uint64_t>(v)-st_direct(),n=(bytes+4095)/4096;
 for(uint64_t i=0;i<n;++i)::pages.free(first+i*4096);
}

// ---- files ------------------------------------------------------------------------------------------
// Each returns nullptr when it worked, or a message.
bool st_is_b(const char* p){return is_b_path(p);}                  // B: or Z: (anything not on C:)
bool st_is_z(const char* p){return is_z_path(p);}
// 0.62.6: a drive letter that is not C:, B: or Z: used to be taken for C:. Now it is refused.
bool st_bad_drive(const char* p){
 if(!p||!p[0]||p[1]!=':')return false;const char d=jfs::fold(p[0]);return d!='C'&&d!='B'&&d!='Z';
}
const char* ST_NO_DRIVE="There is no drive with that letter. Use C:, B: or Z:.";
const char* st_write(const char* path,const void* data,uint64_t n){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 if(st_is_z(path)){if(n>0xffffffffull)return "The file is too large for Z:.";return b_write_all(path,data,uint32_t(n));}
 if(st_is_b(path)){
  if(!exchange.mounted)return "Drive B: is not available.";
  if(n>0xffffffffull)return "The file is too large for drive B:.";
  return exchange.write_file(path,data,uint32_t(n))?nullptr:exchange.error;
 }
 if(!filesystem.mounted)return "Drive C: is not available.";
 return filesystem.store_text(path,data,size_t(n))?nullptr:filesystem.error;
}
// 0.29.5: st_write with progress(done,total) every 2 MB; on B: the file goes a cluster at a time.
template<class P> const char* st_write_progress(const char* path,const void* data,uint64_t n,P progress){
 if(!st_is_b(path)||st_is_z(path))return st_write(path,data,n);
 if(!exchange.mounted)return "Drive B: is not available.";
 if(n>0xffffffffull)return "The file is too large for drive B:.";
 const uint8_t* src=(const uint8_t*)data;uint64_t at=0,next=2u<<20;
 return exchange.write_stream(path,uint32_t(n),[&](uint8_t* b,unsigned k){
  for(unsigned i=0;i<k;++i)b[i]=src[at+i];at+=k;
  if(at>=next){progress(at,n);next=at+(2u<<20);}
  return true;})?nullptr:exchange.error;
}
// 0.29.6: the clock, in seconds (to say how long a mixdown took).
uint64_t st_seconds(){return clock_now();}
// 0.29.5: room left on B: (bytes), or false when B: is not there.
bool st_b_free(uint64_t& bytes){return exchange.mounted&&exchange.free_bytes(bytes);}
// Streams a file: fn(const uint8_t* bytes,unsigned n) returns false to stop early.
template<class F> const char* st_read(const char* path,F fn){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 if(st_is_z(path)){                                           // 0.62.6: the Dell: read the whole file, then hand it over
  uint64_t size=0;if(!fm_size(path,size))return "There is no such file on Z:.";
  if(size>0x7fffffffull)return "That file is too big to read from Z:.";
  uint8_t* buf=st_stage_alloc(size?size:1);if(!buf)return "There is not enough free memory to read that file.";
  uint64_t got=0;const char* e=b_read_all(path,buf,size,got);
  if(!e){for(uint64_t at=0;at<got;){const unsigned k=unsigned(got-at<16384?got-at:16384);if(!fn(buf+at,k))break;at+=k;}}
  st_stage_free(buf,size?size:1);return e;
 }
 if(st_is_b(path)){
  if(!exchange.mounted)return "Drive B: is not available.";
  fat32::Entry e;if(!exchange.resolve(path,e))return exchange.error;
  if(e.directory)return "That is a folder, not a file.";
  bool stop=false;
  if(!exchange.file(e,[&](const uint8_t* p,unsigned n){if(!stop&&!fn(p,n))stop=true;return true;}))return exchange.error;
  return nullptr;
 }
 if(!filesystem.mounted)return "Drive C: is not available.";
 const int id=filesystem.resolve(path);if(id<0)return "There is no such file.";
 if(filesystem.entries()[id].kind!=1)return "That is a folder, not a file.";
 static uint8_t chunk[16384];
 const uint64_t size=filesystem.entries()[id].size;
 for(uint64_t at=0;at<size;){
  const unsigned n=unsigned(size-at<sizeof chunk?size-at:sizeof chunk);
  if(!filesystem.read_at(unsigned(id),at,chunk,n))return filesystem.error;
  at+=n;if(!fn(chunk,n))break;
 }
 return nullptr;
}
bool st_exists(const char* path){
 if(st_is_b(path))return b_kind(path)==1;
 if(!filesystem.mounted)return false;const int id=filesystem.resolve(path);
 return id>=0&&filesystem.entries()[id].kind==1;
}
// A folder on C: or B: (fine if it is there already).
const char* st_folder(const char* path){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 if(is_z_path(path)){                                       // 0.62.4: folders on the Dell
  if(!z_mounted())return "Z: is not connected.";
  const int k=b_kind(path);if(k==2)return nullptr;if(k==1)return "A file has the folder's name.";
  return zhooks.make_dir?zhooks.make_dir(path):"Z: cannot make folders.";
 }
 if(st_is_b(path)){                                          // 0.30.0: songs live on B:
  if(!exchange.mounted)return "Drive B: is not available.";
  const int k=b_kind(path);if(k==2)return nullptr;if(k==1)return "A file has the folder's name.";
  return exchange.make_dir(path)?nullptr:exchange.error;
 }
 if(!filesystem.mounted)return "Drive C: is not available.";
 const int id=filesystem.resolve(path);
 if(id>=0)return filesystem.entries()[id].kind==2?nullptr:"A file has the folder's name.";
 return filesystem.create(path,true)?nullptr:filesystem.error;
}
const char* st_remove(const char* path){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 if(st_is_z(path))return z_mounted()&&zhooks.remove?zhooks.remove(path,false):"Z: is not connected.";
 if(st_is_b(path)){if(!exchange.mounted)return "Drive B: is not available.";return exchange.remove(path)?nullptr:exchange.error;}
 if(!filesystem.mounted)return "Drive C: is not available.";
 return filesystem.remove(path,false)?nullptr:filesystem.error;
}
// The song folders: those in B:\STUDIO first, then C:\STUDIO: fn(const char* name,bool on_b).
template<class F> void st_list_songs(F fn){
 if(exchange.mounted){                                       // 0.30.0
  fat32::Entry d;
  if(exchange.resolve("B:\\STUDIO",d)&&d.directory&&d.cluster){
   static char names[24][32];int n=0;      // (collected first: the folder walk finishes before anything else reads B:)
   exchange.list(d.cluster,[&](const fat32::Entry& e){if(e.directory&&e.name[0]!='.'&&!(e.attributes&8)&&n<24){unsigned i=0;while(e.name[i]&&i<31){names[n][i]=e.name[i];++i;}names[n][i]=0;++n;}return true;});
   for(int i=0;i<n;++i)fn(names[i],true);
  }
 }
 if(!filesystem.mounted)return;
 const int id=filesystem.resolve("C:\\STUDIO");if(id<0||filesystem.entries()[id].kind!=2)return;
 const auto* e=filesystem.entries();
 for(unsigned i=0;i<jfs::capacity;++i)if(i!=unsigned(id)&&e[i].kind==2&&e[i].parent==unsigned(id))fn(e[i].name,false);
}
bool st_b_ready(){return exchange.mounted;}
// 0.29.2: what is in a folder (C: or B:), for the file list: fn(name,is_folder,size). nullptr or a reason.
template<class F> const char* st_list_dir(const char* path,F fn){
 if(st_bad_drive(path))return ST_NO_DRIVE;
 if(st_is_z(path)){
  if(!z_mounted())return "Z: is not connected.";
  char p[300];studio::copy(p,path,sizeof p);unsigned n=studio::len(p);while(n>3&&p[n-1]=='\\')p[--n]=0;
  if(!b_list(p,[&](const char* name,bool dir,uint32_t size){fn(name,dir,uint64_t(size));return true;}))return "There is no such folder on Z:.";
  return nullptr;
 }
 if(st_is_b(path)){
  if(!exchange.mounted)return "Drive B: is not available.";
  fat32::Entry d;if(!exchange.resolve(path,d))return exchange.error;
  if(!d.directory)return "That is a file, not a folder.";
  if(!exchange.list(d.cluster?d.cluster:exchange.root,[&](const fat32::Entry& e){if(!(e.attributes&8))fn(e.name,e.directory,uint64_t(e.size));return true;}))return exchange.error;
  return nullptr;
 }
 if(!filesystem.mounted)return "Drive C: is not available.";
 char p[64];studio::copy(p,path,sizeof p);unsigned n=studio::len(p);while(n>3&&p[n-1]=='\\')p[--n]=0;
 const int id=(n<=3)?0:filesystem.resolve(p);
 if(id<0)return "There is no such folder.";
 const auto* e=filesystem.entries();
 if(id>0&&e[id].kind!=2)return "That is a file, not a folder.";
 for(unsigned i=1;i<jfs::capacity;++i)if(i!=unsigned(id)&&(e[i].kind==1||e[i].kind==2)&&e[i].parent==unsigned(id))fn(e[i].name,e[i].kind==2,e[i].size);
 return nullptr;
}
// 0.33.0: the drives, for the buttons above Import's and Mix down's list.
template<class F> void st_list_drives(F fn){
 if(exchange.mounted)fn("B:\\","B: (to and from Linux)");
 if(z_mounted())fn("Z:\\","Z: the Dell");
 if(filesystem.mounted)fn("C:\\","C: MOKI 64");
}
// MOKI 64 brings MP3s in as WAV on the Linux side (USB sticks, Home > MOKI 64), so Studio reads WAV only.
bool st_can_decode(){return false;}
bool st_is_folder(const char* path){
 if(st_is_b(path))return b_kind(path)==2;                    // 0.30.0
 if(!filesystem.mounted)return false;const int id=filesystem.resolve(path);
 return id>=0&&filesystem.entries()[id].kind==2;
}
