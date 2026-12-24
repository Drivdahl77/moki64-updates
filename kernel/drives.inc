// Thumb drives as drive B: (0.84.0). kernel/usbdisk.inc finds the drive and moves sectors; this file looks for the part of it that MOKI can use,
// makes that drive B:, and tells the desktop (which opens it in Files). One drive is B: at a time; a second one waits until the first is gone.
int drive_b_stick=-1;                                             // which of usbx::sticks is B:; -1: none (B: may still be the exchange disk)
struct StickPart{usbx::Stick* s=nullptr;uint64_t from=0,sectors=0;};StickPart stick_part;
// What the desktop has to do: 1 show B:, 2 B: is gone, 4 show drive_note, 8 B: is there but no window has to open.
unsigned drive_news=0;char drive_note[400]={};
bool part_read(void* p,uint64_t n,void* b){auto& t=*static_cast<StickPart*>(p);return n<t.sectors&&usbx::stick_read(t.s,t.from+n,b);}
bool part_write(void* p,uint64_t n,const void* b){auto& t=*static_cast<StickPart*>(p);return n<t.sectors&&usbx::stick_write(t.s,t.from+n,b);}
bool part_read_run(void* p,uint64_t n,unsigned k,void* b){auto& t=*static_cast<StickPart*>(p);return n+k<=t.sectors&&usbx::stick_read_run(t.s,t.from+n,k,b);}
bool part_write_run(void* p,uint64_t n,unsigned k,const void* b){auto& t=*static_cast<StickPart*>(p);return n+k<=t.sectors&&usbx::stick_write_run(t.s,t.from+n,k,b);}
bool part_flush(void* p){return usbx::stick_flush(static_cast<StickPart*>(p)->s);}
// What is written on the first sector of a part: 1 FAT32, 2 FAT16 or FAT12, 3 exFAT, 4 NTFS, 0 something else.
unsigned part_kind(const uint8_t* b){
 const auto is=[&](unsigned at,const char* t){for(unsigned i=0;t[i];++i)if(b[at+i]!=uint8_t(t[i]))return false;return true;};
 if(is(3,"EXFAT   "))return 3;
 if(is(3,"NTFS    "))return 4;
 if(b[510]!=0x55||b[511]!=0xaa||(b[0]!=0xeb&&b[0]!=0xe9))return 0;
 if(is(82,"FAT32"))return 1;
 if(is(54,"FAT1"))return 2;
 return !(b[17]|b[18]|b[22]|b[23])&&(b[36]|b[37]|b[38])&&b[13]&&b[16]?1:0;
}
bool part_mount(usbx::Stick& s,uint64_t from,uint64_t sectors){
 stick_part={&s,from,sectors};exchange.stamp=fat_stamp;
 fat32::Device d{&stick_part,sectors,part_read,nullptr,part_flush,part_read_run,nullptr};
 if(!s.locked){d.write=part_write;d.write_run=part_write_run;}
 return exchange.mount(d);
}
void drive_say(const char* a,const char* b,const char* c){
 unsigned n=0;const char* const all[3]={a,b,c};for(const char* t:all)for(;*t&&n+1<sizeof drive_note;++t)drive_note[n++]=*t;drive_note[n]=0;
 log("DRIVE: ");log(drive_note);log("\n");drive_news|=4;
}
void drive_mount(unsigned i){
 usbx::Stick& s=usbx::sticks[i];s.told=true;
 const char* name=s.name[0]&&s.name[0]!='-'?s.name:"The drive";
 if(!s.sectors){drive_say(name," was plugged in, but it is built in a way MOKI cannot read","");return;}
 uint8_t b[512];unsigned seen=0;const char* why=nullptr;bool ok=false;
 const auto look=[&](uint64_t from,uint64_t n){                    // is this part one MOKI can use? Then it is B:
  if(ok||!from||from>=s.sectors||!n)return;
  if(n>s.sectors-from)n=s.sectors-from;
  uint8_t v[512];if(!usbx::stick_read(&s,from,v))return;
  const unsigned k=part_kind(v);if(k)seen|=1u<<k;
  if(k==1){ok=part_mount(s,from,n);if(!ok)why=exchange.error;}
 };
 if(!usbx::stick_read(&s,0,b)){drive_say(name," was plugged in, but it could not be read. Pull it out and try it again, perhaps in another port.","");return;}
 const unsigned whole=part_kind(b);
 if(whole){seen|=1u<<whole;if(whole==1){ok=part_mount(s,0,s.sectors);if(!ok)why=exchange.error;}}
 else if(b[510]==0x55&&b[511]==0xaa){
  bool gpt=false;for(unsigned p=0;p<4;++p)if(b[446+16*p+4]==0xee)gpt=true;
  const auto u32=[](const uint8_t* q){return uint32_t(q[0])|(uint32_t(q[1])<<8)|(uint32_t(q[2])<<16)|(uint32_t(q[3])<<24);};
  const auto u64=[&](const uint8_t* q){return uint64_t(u32(q))|(uint64_t(u32(q+4))<<32);};
  if(!gpt)for(unsigned p=0;p<4;++p){const uint8_t* e=b+446+16*p;if(e[4])look(u32(e+8),u32(e+12));}
  else{
   uint8_t h[512];
   if(usbx::stick_read(&s,1,h)&&h[0]=='E'&&h[1]=='F'&&h[2]=='I'&&h[3]==' '){
    const uint64_t table=u64(h+72);const unsigned size=u32(h+84);unsigned n=u32(h+80);if(n>128)n=128;
    if(size==128&&table>1&&table<s.sectors)for(int pass=0;pass<2&&!ok;++pass)for(unsigned p=0;p<n&&!ok;++p){                     // first the parts for files, then also a boot part
     uint8_t t[512];if(!usbx::stick_read(&s,table+p/4,t))break;
     const uint8_t* e=t+(p%4)*128;if(!u32(e)&&!u32(e+4))continue;
     const bool boot=u32(e)==0xC12A7328u;if(boot!=(pass==1))continue;
     const uint64_t first=u64(e+32),last=u64(e+40);if(last>=first)look(first,last-first+1);
    }
   }
  }
 }
 if(ok){
  drive_b_stick=int(i);drive_news=(drive_news&~2u)|(s.early?8u:1u);
  log("DRIVE: ");log(name);log(exchange.writable?" is B:\n":" is B: (write protected)\n");return;
 }
 exchange.mounted=false;exchange.error="NO DRIVE IN B:.";
 if(seen&(1u<<3))drive_say(name," was plugged in. It is set up as exFAT, and MOKI can only use FAT32 drives so far. Nothing on it was changed.","");
 else if(seen&(1u<<4))drive_say(name," was plugged in. It is set up as NTFS, which belongs to Windows. MOKI uses FAT32 drives. Nothing on it was changed.","");
 else if(seen&(1u<<2))drive_say(name," was plugged in. It is set up as FAT16, an older kind. MOKI uses FAT32 drives. Nothing on it was changed.","");
 else if(why)drive_say(name," was plugged in, but there is something wrong with how it is set up. Nothing on it was changed. ",why);
 else drive_say(name," was plugged in, but MOKI did not find anything on it that it can read. Nothing on it was changed.","");
}
void drive_leave(){                                                 // B: is gone
 if(hdax::P.held&&hdax::P.src.b)hdax::pl_stop();                    // and so is the song that came from it
 drive_b_stick=-1;exchange.mounted=exchange.writable=false;exchange.error="NO DRIVE IN B:.";
 exchange_cwd[0]='B';exchange_cwd[1]=':';exchange_cwd[2]='\\';exchange_cwd[3]=0;exchange_active=false;
 drive_news=(drive_news&~1u)|2u;
}
void drive_gone(unsigned i){if(int(i)==drive_b_stick){log("DRIVE: B: was pulled out\n");drive_leave();}}
void drives_tick(){
 usbx::stick_gone_hook=&drive_gone;
 if(exchange.mounted||usbx::stick_busy)return;
 for(unsigned i=0;i<usbx::sticks_n;++i){auto& s=usbx::sticks[i];if(s.used&&s.ready&&!s.told){drive_mount(i);return;}}
}
// EJECT: everything is written, and the drive is told.
bool drive_can_eject(){return drive_b_stick>=0;}
bool drive_eject(){                                                 // false: the drive did not answer, and B: stays
 usbx::Stick& s=usbx::sticks[drive_b_stick];
 if(!usbx::stick_flush(&s))return false;
 usbx::stick_stop(s);drive_leave();log("DRIVE: ejected\n");return true;
}
void cmd_eject(){
 if(!drive_can_eject()){say("THERE IS NO THUMB DRIVE IN B:.\n");return;}
 say(drive_eject()?"B: CAN BE PULLED OUT NOW.\n":"THE DRIVE DID NOT ANSWER. WAIT A MOMENT AND TRY EJECT AGAIN.\n");
}
