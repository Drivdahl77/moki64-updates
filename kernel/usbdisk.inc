// Thumb drives and card readers (0.84.0). USB "mass storage": every command is a 31-byte block, then the data, then a 13-byte answer (the same
// protocol that USB SWITCH speaks to the Wi-Fi card in its fake-drive mode). Included by kernel/usb.inc, inside namespace usbx.
// Everything is polled. Nothing here is started from inside another transfer (stick_busy).
// What a drive on B: means for the rest of MOKI is in kernel/drives.inc; this file knows only sectors.
struct StickEnd{Ring ring;unsigned dci=0,addr=0,mps=512;};
struct Stick{
 bool used=false,ready=false,reader=false,wrote=false,locked=false,told=false,early=false;
 Device dev;unsigned iface=0,luns=1,lun=0,tries=0;StickEnd out,in;
 uint64_t sectors=0,next=0;char name[28]={};uint8_t key=0,asc=0;
};
constexpr unsigned sticks_n=3,stick_pages=16,stick_run=stick_pages*8;          // 64 KB at a time
Stick sticks[sticks_n];uint64_t stick_io=0,stick_buf[stick_pages]={};bool stick_busy=false;
// Single sectors are read eight at a time and kept, because the file system asks for its tables one sector at a time. Writes go to the drive at once.
constexpr unsigned stick_lines=64;                                                 // who: 0 nobody, else the drive's number + 1 (so that all zeros is an empty cache)
struct StickLine{int who;uint64_t line=0;uint8_t data[4096];};StickLine stick_cache[stick_lines];
void stick_forget(int who){for(auto& l:stick_cache)if(l.who==who+1)l.who=0;}
bool stick_there(const Stick& s){return (rd(X.op,0x400+0x10*(s.dev.port-1))&1)!=0;}
unsigned stick_short=0;                                                             // how many bytes the last transfer fell short
// Waits for the transfer that ends at block `last`. Returns the completion code; 0: no answer in time, 255: the drive was pulled out.
unsigned stick_wait(Stick& s,unsigned dci,uint64_t last,unsigned ms){
 const uint64_t per=tsc_per_ms?tsc_per_ms:1000000,start=perf::ticks();
 for(unsigned round=1;;++round){
  Trb t;
  while(next_event(t)){
   if(((t.control>>10)&63)!=32)continue;
   if((t.control>>24)==s.dev.slot&&((t.control>>16)&31)==dci){
    const unsigned c=t.status>>24;
    if((c==1||c==13)&&(uint64_t(t.p0)|(uint64_t(t.p1)<<32))!=last)continue;      // an answer to something older
    stick_short=t.status&0xffffff;
    return c;}
   handle_transfer(t);
  }
  if(!(round&1023)&&!stick_there(s))return 255;
  if(perf::ticks()-start>per*ms)return 0;
  asm volatile("pause");
 }
}
// Sends or receives `len` bytes, page after page, as one transfer.
unsigned stick_move(Stick& s,StickEnd& e,const uint64_t* page_list,unsigned first,unsigned len,unsigned ms){
 Ring& r=e.ring;const unsigned blocks=(first+len+4095)/4096;
 while(r.idx+blocks>=r.size-1&&r.idx)r.push(0,0,8u<<10);                           // a transfer must not run over the end of the ring: fill it with "do nothing"
 uint64_t last=0;unsigned left=len;
 for(unsigned i=0;i<blocks;++i){
  const unsigned at=i?0:first,n=left<4096-at?left:4096-at;left-=n;
  unsigned after=(left+e.mps-1)/e.mps;if(after>31)after=31;
  last=r.here();
  r.push(page_list[i]+at,n|(after<<17),(1u<<10)|(left?1u<<4:(1u<<5)|(1u<<2)));    // chained; the last one reports
 }
 wr(X.db,4*s.dev.slot,e.dci);
 return stick_wait(s,e.dci,last,ms);
}
bool stick_good(unsigned c){return c==1||c==13;}
// A channel that stopped (the drive refused, or the line had an error) works again after this.
void stick_unhalt(Stick& s,StickEnd& e,unsigned code){
 command(0,((code==0?15u:14u)<<10)|(e.dci<<16)|(s.dev.slot<<24));                  // stop it (no answer) or reset it (halted)
 command(e.ring.here()|e.ring.cycle,(16u<<10)|(e.dci<<16)|(s.dev.slot<<24));       // go on after the blocks that failed
 control(s.dev,0x02,1,0,uint16_t(e.addr),0);                                       // and the drive's own mark
}
// Tells the controller about the two channels (again: they are dropped and made anew, which also starts their packet counts from the beginning).
unsigned stick_channels(Stick& s,bool again){
 const Device& d=s.dev;uint32_t* ic=ctx_at(d.in_ctx,0);for(unsigned i=0;i<X.ctx/4*33;++i)ic[i]=0;
 const uint32_t both=(1u<<s.out.dci)|(1u<<s.in.dci);const unsigned top=s.out.dci>s.in.dci?s.out.dci:s.in.dci;
 if(again)ic[0]=both;
 ic[1]=1u|both;
 uint32_t* sl=ctx_at(d.in_ctx,1);const uint32_t* cur=reinterpret_cast<const uint32_t*>(virt(d.out_ctx));
 for(unsigned i=0;i<4;++i)sl[i]=cur[i];
 sl[3]=0;sl[0]=(sl[0]&~(31u<<27))|(top<<27);
 const auto end=[&](StickEnd& e,unsigned type){uint32_t* c=ctx_at(d.in_ctx,e.dci+1);const uint64_t at=e.ring.here();c[0]=0;c[1]=(3u<<1)|(type<<3)|(e.mps<<16);c[2]=uint32_t(at)|e.ring.cycle;c[3]=uint32_t(at>>32);c[4]=e.mps;};
 end(s.out,2);end(s.in,6);
 return command(d.in_ctx,(12u<<10)|(d.slot<<24));
}
// Starting over after a real failure: the drive forgets the command, and both sides of both channels begin again.
void stick_reset(Stick& s,unsigned){
 if(!stick_there(s))return;
 control(s.dev,0x21,0xFF,0,uint16_t(s.iface),0);pause_ms(20);
 StickEnd* const ends[2]={&s.in,&s.out};
 for(StickEnd* e:ends){command(0,(15u<<10)|(e->dci<<16)|(s.dev.slot<<24));command(0,(14u<<10)|(e->dci<<16)|(s.dev.slot<<24));}   // stop it if it runs, reset it if it is halted
 stick_channels(s,true);
 control(s.dev,0x02,1,0,uint16_t(s.in.addr),0);control(s.dev,0x02,1,0,uint16_t(s.out.addr),0);
}
// One command. 0: done, 1: the drive says no (stick_sense tells why), 2: it did not work. all: every byte has to come; fewer is a failure.
unsigned stick_command(Stick& s,const uint8_t* cdb,unsigned cdb_len,bool in,const uint64_t* pages_at,unsigned first,unsigned len,unsigned ms,bool all=false){
 uint8_t* b=virt(stick_io);for(unsigned i=0;i<31;++i)b[i]=0;
 b[0]='U';b[1]='S';b[2]='B';b[3]='C';const uint32_t tag=++bot_tag;
 for(unsigned i=0;i<4;++i){b[4+i]=uint8_t(tag>>(8*i));b[8+i]=uint8_t(len>>(8*i));}
 b[12]=in?0x80:0;b[13]=uint8_t(s.lun);b[14]=uint8_t(cdb_len);for(unsigned i=0;i<cdb_len;++i)b[15+i]=cdb[i];
 unsigned c=stick_move(s,s.out,&stick_io,0,31,3000);
 if(!stick_good(c)){if(c!=255)stick_reset(s,c);return 2;}
 bool missing=false;
 if(len){
  c=stick_move(s,in?s.in:s.out,pages_at,first,len,ms);
  if(c==6)stick_unhalt(s,in?s.in:s.out,c);                                          // "no more data": the answer still comes
  else if(!stick_good(c)){if(c!=255)stick_reset(s,c);return 2;}
  missing=all&&(c==6||stick_short);
 }
 uint8_t* a=b+512;for(unsigned i=0;i<16;++i)a[i]=0;
 c=stick_move(s,s.in,&stick_io,512,13,ms);
 if(c==6){stick_unhalt(s,s.in,c);c=stick_move(s,s.in,&stick_io,512,13,ms);}
 if(!stick_good(c)){if(c!=255)stick_reset(s,c);return 2;}
 const uint32_t back=uint32_t(a[4])|(uint32_t(a[5])<<8)|(uint32_t(a[6])<<16)|(uint32_t(a[7])<<24);
 if(a[0]!='U'||a[1]!='S'||a[2]!='B'||a[3]!='S'||back!=tag||a[12]>1){stick_reset(s,1);return 2;}
 return a[12]?1:missing?2:0;
}
void stick_sense(Stick& s){
 const uint8_t c[6]={3,0,0,0,18,0};s.key=0xff;s.asc=0;uint8_t* b=virt(stick_io)+1024;for(unsigned i=0;i<18;++i)b[i]=0;
 if(stick_command(s,c,6,true,&stick_io,1024,18,3000)==0){s.key=b[2]&15;s.asc=b[12];}
}
// Reads or writes sectors, at most stick_run, by way of the 64 KB buffer.
bool stick_sectors(Stick& s,uint64_t at,unsigned n,bool write){
 if(!s.used||!s.ready||stick_busy||!n||n>stick_run||at+n>s.sectors)return false;
 stick_busy=true;bool ok=false;
 const uint8_t c[10]={uint8_t(write?0x2A:0x28),0,uint8_t(at>>24),uint8_t(at>>16),uint8_t(at>>8),uint8_t(at),0,uint8_t(n>>8),uint8_t(n),0};
 for(unsigned t=0;t<3&&!ok&&s.used&&stick_there(s);++t){
  const unsigned r=stick_command(s,c,10,!write,stick_buf,0,n*512,10000,true);
  if(r==0)ok=true;
  else if(r==1){stick_sense(s);if(s.key==7){s.locked=true;break;}if(s.key==2&&s.asc==0x3A)break;}      // write protected; no card in it
 }
 if(write&&ok)s.wrote=true;
 stick_busy=false;return ok;
}
bool stick_read_run(void* p,uint64_t at,unsigned n,void* to){
 Stick& s=*static_cast<Stick*>(p);auto* d=static_cast<uint8_t*>(to);
 while(n){const unsigned k=n<stick_run?n:stick_run;if(!stick_sectors(s,at,k,false))return false;
  for(unsigned i=0;i<k*512;i+=4096)__builtin_memcpy(d+i,virt(stick_buf[i/4096]),k*512-i<4096?k*512-i:4096);
  d+=k*512;at+=k;n-=k;}
 return true;
}
uint64_t stick_writes=0;                                                           // how often a drive was written to
bool stick_write_run(void* p,uint64_t at,unsigned n,const void* from){
 ++stick_writes;
 Stick& s=*static_cast<Stick*>(p);const auto* d=static_cast<const uint8_t*>(from);const int who=int(&s-sticks)+1;
 while(n){const unsigned k=n<stick_run?n:stick_run;
  for(auto& l:stick_cache)if(l.who==who&&l.line*8<at+k&&l.line*8+8>at)l.who=0;
  for(unsigned i=0;i<k*512;i+=4096)__builtin_memcpy(virt(stick_buf[i/4096]),d+i,k*512-i<4096?k*512-i:4096);
  if(!stick_sectors(s,at,k,true))return false;
  d+=k*512;at+=k;n-=k;}
 return true;
}
bool stick_read(void* p,uint64_t at,void* to){
 Stick& s=*static_cast<Stick*>(p);const int who=int(&s-sticks)+1;const uint64_t line=at/8;
 if(line*8+8>s.sectors)return stick_read_run(p,at,1,to);
 StickLine& l=stick_cache[line%stick_lines];
 if(l.who!=who||l.line!=line){l.who=0;if(!stick_read_run(p,line*8,8,l.data))return false;l.who=who;l.line=line;}
 __builtin_memcpy(to,l.data+(at%8)*512,512);return true;
}
bool stick_write(void* p,uint64_t at,const void* from){
 Stick& s=*static_cast<Stick*>(p);const int who=int(&s-sticks)+1;StickLine& l=stick_cache[(at/8)%stick_lines];
 const bool have=l.who==who&&l.line==at/8;static uint8_t keep[4096];if(have)__builtin_memcpy(keep,l.data,4096);
 if(!stick_write_run(p,at,1,from))return false;
 if(have){__builtin_memcpy(l.data,keep,4096);__builtin_memcpy(l.data+(at%8)*512,from,512);l.who=who;}
 return true;
}
bool stick_flush(void* p){                                                          // everything out of the drive's own memory
 Stick& s=*static_cast<Stick*>(p);if(!s.used||!s.ready||stick_busy)return false;
 if(!s.wrote)return true;
 stick_busy=true;const uint8_t c[10]={0x35,0,0,0,0,0,0,0,0,0};const unsigned r=stick_command(s,c,10,false,nullptr,0,0,30000);
 if(r==1)stick_sense(s);                                                            // many small drives do not know this command: they have nothing to empty
 stick_busy=false;if(r!=2)s.wrote=false;return r!=2;
}
// Tells the drive that it will be pulled out.
void stick_stop(Stick& s){
 if(!s.used||!s.ready||stick_busy)return;
 stick_flush(&s);stick_busy=true;const uint8_t c[6]={0x1B,0,0,0,0,0};if(stick_command(s,c,6,false,nullptr,0,0,5000)==1)stick_sense(s);stick_busy=false;
}
uint64_t ports_next=0;                                                              // when to look at the ports again (0: not looked yet, MOKI is starting)
// A new device on a port turned out to be a drive (from describe_and_start).
void stick_add(Device& d,unsigned cfgvalue,unsigned iface,unsigned in,unsigned in_mps,unsigned out,unsigned out_mps){
 Stick* s=nullptr;for(auto& x:sticks)if(!x.used){s=&x;break;}
 if(!s){usay("   TOO MANY DRIVES.\n");return;}
 if(!stick_io){stick_io=page();for(auto& p:stick_buf)p=page();}
 for(auto p:stick_buf)if(!stick_io||!p){usay("   OUT OF MEMORY.\n");stick_io=0;return;}
 const auto fresh=[](Ring& r){                                                      // the memory of a ring is used again for the next drive
  if(!r.phys)return r.init(64);
  Trb* t=r.trb;for(unsigned i=0;i<64;++i)t[i]={0,0,0,0};t[63]={uint32_t(r.phys),uint32_t(r.phys>>32),0,(6u<<10)|2u};r.idx=0;r.cycle=1;return true;};
 const Ring ro=s->out.ring,ri=s->in.ring;*s=Stick();s->out.ring=ro;s->in.ring=ri;
 s->dev=d;s->iface=iface;s->in.dci=(in&15)*2+1;s->in.addr=0x80|(in&15);s->in.mps=in_mps;s->out.dci=(out&15)*2;s->out.addr=out&15;s->out.mps=out_mps;
 if(!fresh(s->out.ring)||!fresh(s->in.ring)){usay("   OUT OF MEMORY.\n");return;}
 unsigned code=control(s->dev,0x00,9,uint16_t(cfgvalue),0,0);
 if(code!=1){usay("   SET CONFIGURATION FAILED (");unum(code);usay(").\n");return;}
 code=stick_channels(*s,false);
 if(code!=1){usay("   CONFIGURE ENDPOINT FAILED (");unum(code);usay(").\n");return;}
 code=control(s->dev,0xA1,0xFE,0,uint16_t(iface),1);                                 // how many units (slots of a card reader)
 if(code==6){command(0,(14u<<10)|(1u<<16)|(d.slot<<24));command(s->dev.ep0.here()|s->dev.ep0.cycle,(16u<<10)|(1u<<16)|(d.slot<<24));}
 else if(stick_good(code)){const unsigned n=virt(X.buf)[0];s->luns=n<8?n+1:1;}
 d.ep0=s->dev.ep0;s->used=true;s->reader=s->luns>1;s->next=0;s->early=!ports_next;
 usay("   THIS IS A DRIVE.\n");
}
// One step towards using a drive: is it awake, who is it, how big is it? Called now and then until it is ready.
void stick_try(Stick& s,uint64_t now_ms){
 if(stick_busy)return;
 stick_busy=true;++s.tries;s.next=now_ms+(s.reader&&s.tries>8?3000:300);
 uint8_t* b=virt(stick_io)+1024;
 const auto run=[&]{
  const uint8_t inq[6]={0x12,0,0,0,36,0},tur[6]={0,0,0,0,0,0},cap[10]={0x25,0,0,0,0,0,0,0,0,0},mode[6]={0x1A,0,0x3F,0,192,0};
  if(!s.name[0]){
   for(unsigned i=0;i<36;++i)b[i]=0;
   if(stick_command(s,inq,6,true,&stick_io,1024,36,3000)==0){
    if((b[0]&31)!=0){s.tries=1000;s.next=~0ull;s.name[0]='?';return;}               // not a disk (a CD drive, or one of those pretend drives with software on it)
    unsigned n=0;for(unsigned i=8;i<32;++i){const char c=char(b[i]);if(c<=' '||c>126){if(n&&s.name[n-1]!=' ')s.name[n++]=' ';}else s.name[n++]=c;}
    while(n&&s.name[n-1]==' ')--n;s.name[n]=0;if(!n){s.name[0]='-';s.name[1]=0;}
   }
  }
  const unsigned r=stick_command(s,tur,6,false,nullptr,0,0,5000);
  if(r==2)return;
  if(r==1){stick_sense(s);if(s.key==2&&s.asc==0x3A){s.reader=true;if(++s.lun>=s.luns)s.lun=0;}return;}   // a reader with no card in this slot: look at the next one
  for(unsigned i=0;i<8;++i)b[i]=0;
  if(stick_command(s,cap,10,true,&stick_io,1024,8,5000)!=0){stick_sense(s);return;}
  const uint32_t last=(uint32_t(b[0])<<24)|(uint32_t(b[1])<<16)|(uint32_t(b[2])<<8)|b[3],size=(uint32_t(b[4])<<24)|(uint32_t(b[5])<<16)|(uint32_t(b[6])<<8)|b[7];
  if(size!=512||last==0xffffffffu||last<63){s.sectors=0;s.ready=true;return;}        // ready, but not one MOKI can read: drives.inc says so
  for(unsigned i=0;i<4;++i)b[i]=0;
  s.locked=false;{const unsigned m=stick_command(s,mode,6,true,&stick_io,1024,192,3000);if(m==0)s.locked=(b[2]&0x80)!=0;else if(m==1)stick_sense(s);}
  s.sectors=uint64_t(last)+1;s.ready=true;
 };
 run();stick_busy=false;if(s.ready){s.told=false;s.tries=0;s.next=now_ms+3000;}
}
void (*stick_gone_hook)(unsigned)=nullptr;
void stick_lost(Stick& s){
 const unsigned i=unsigned(&s-sticks);s.ready=false;s.sectors=0;stick_forget(int(i));if(stick_gone_hook)stick_gone_hook(i);
}
// ---- plugging in and pulling out ----------------------------------------------------------------------------------------------
bool port_on[33]={};uint8_t port_slot[33]={},port_tries[33]={};uint64_t port_since[33]={};
void port_bring(unsigned p){
 const bool was=quiet;quiet=true;Device d;d.port=p;why="";
 const bool ok=reset_port(d)&&setup_device(d);
 if(ok){port_slot[p]=uint8_t(d.slot);port_tries[p]=0;describe_and_start(d);log("USB: something was plugged in\n");}
 else{
  if(d.slot)command(0,(10u<<10)|(d.slot<<24));
  if(++port_tries[p]<4)port_on[p]=false;                                             // once more in a moment
  else log("USB: a device that was plugged in did not start\n");
 }
 quiet=was;
}
void port_empty(unsigned p){
 const unsigned slot=port_slot[p];port_slot[p]=0;port_tries[p]=0;
 for(auto& s:sticks)if(s.used&&s.dev.port==p){s.used=false;stick_lost(s);}
 if(X.mouse&&slot==X.mouse_slot)X.mouse=false;
 if(slot){command(0,(10u<<10)|(slot<<24));reinterpret_cast<uint64_t*>(virt(X.dcbaa))[slot]=0;}
 log("USB: something was pulled out\n");
}
// The Wi-Fi card and the Bluetooth radio look after themselves (aic.inc, bt.inc).
bool port_taken(unsigned p){return (wf.port==p&&wf.dev.slot)||(aic.port==p&&aic.dev.slot)||(bt.port==p&&bt.dev.slot);}
void usb_plug_tick(){
 if(stick_busy)return;
 const uint64_t now=perf::ticks()/(tsc_per_ms?tsc_per_ms:1000000);if(now<ports_next)return;ports_next=now+200;
 for(unsigned p=1;p<=X.ports&&p<=32;++p){
  if(port_taken(p))continue;
  const uint32_t off=0x400+0x10*(p-1),sc=rd(X.op,off);if(sc==0xffffffffu)return;
  const bool on=sc&1,changed=sc&(1u<<17);
  if(port_on[p]&&(!on||(changed&&port_slot[p]))){                                    // pulled out (or out and in again between two looks)
   wr(X.op,off,(sc&0x0e01c3e0u)|(1u<<17));port_on[p]=false;port_since[p]=0;port_empty(p);continue;}
  if(!on){port_since[p]=0;port_tries[p]=0;continue;}
  if(port_on[p])continue;
  if(!port_since[p]){port_since[p]=now?now:1;continue;}
  if(now-port_since[p]<300)continue;                                                 // the plug is still moving
  port_on[p]=true;port_since[p]=0;port_bring(p);return;
 }
 for(auto& s:sticks)if(s.used&&now>=s.next){
  if(!s.ready){if(s.tries<200||s.reader)stick_try(s,now);return;}
  if(s.reader){                                                                      // a card can be taken out while the reader stays
   s.next=now+3000;const uint8_t tur[6]={0,0,0,0,0,0};stick_busy=true;const unsigned r=stick_command(s,tur,6,false,nullptr,0,0,3000);if(r==1)stick_sense(s);stick_busy=false;
   if(r==1&&(s.key==6||(s.key==2&&s.asc==0x3A))){stick_lost(s);s.next=now+300;}
   return;}
 }
}
