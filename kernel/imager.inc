// IMAGE (0.110.0): an image of the whole drive C on the Dell, made from the desktop, and the thumb drive that puts one back. The work itself is in
// include/diskimg.hpp (read its first lines); putting back is in kernel/rescue.inc. Included by desktop.inc, inside namespace gui, after nightly.inc.
#include "../include/diskimg.hpp"
struct ImState{bool on=false;unsigned drops=0,shown=0;uint64_t room=0;uint8_t* table=nullptr;};
ImState ims;di::Maker im_run;uint8_t im_buf[65536];constexpr const char* im_title="Image of drive C";
void im_let_go(){filesystem.frozen=false;if(ims.table)st_stage_free(ims.table,ims.room);ims.table=nullptr;ims.on=false;}
void im_words(char* t,unsigned cap){
 t[0]=0;const unsigned p=im_run.percent();nb::put(t,cap,p<50?"Copying drive C to the Dell... ":"Reading it back, to be sure... ");nb::num(t,cap,p);
 nb::put(t,cap,"%\n\nNothing can be saved on drive C until this is done.\nYou can close this box; it goes on, and a message comes\nwhen it is done. IMAGE STOP in the Console stops it.");}
void im_box(){if(nbs.back<0)nbs.back=focus;char t[400];im_words(t,sizeof t);show_dialog(im_title,t);file_dialog=FileDialog::Details;auto& w=windows[1];if(!w.max){w.h+=30;fit(w);}dirty=true;}
void im_over(){
 const bool shown=windows[1].open&&dialog_title==im_title;char t[500]="";
 if(im_run.fatal){if(im_run.dead())smbk::z_fail("");nb::put(t,sizeof t,"There is no new image.\n");nb::put(t,sizeof t,im_run.fatal);nb::put(t,sizeof t,"\n\nDrive C is as it was, and so are older images.\nTo try again: IMAGE NOW");log("IMAGE: ");log(im_run.fatal);log("\n");}
 else{nb::put(t,sizeof t,"The image of drive C is on the Dell, and it was checked.\n");nb::num(t,sizeof t,(im_run.h.table_at+im_run.h.table_bytes+999999)/1000000);nb::put(t,sizeof t," MB, ");nb::num(t,sizeof t,im_run.h.files);nb::put(t,sizeof t," files.\n\nZ:\\");nb::put(t,sizeof t,im_run.name);nb::put(t,sizeof t,"\nYou can save again.");log("IMAGE: done\n");}
 im_run.phase=di::Maker::IDLE;im_let_go();if(shown)close_file_dialog();nb_tell(t,"Image of drive C ");dirty=true;
}
void im_stop(){if(!ims.on)return;smbk::leave_keys=true;if(ims.drops==smbk::drops&&smbk::up)im_run.cancel();else im_run.phase=di::Maker::IDLE;smbk::leave_keys=false;im_let_go();if(windows[1].open&&dialog_title==im_title)close_file_dialog();dirty=true;log("IMAGE: stopped\n");}
void im_tick(){
 if(!ims.on)return;
 if(ims.drops!=smbk::drops||!smbk::up){im_run.fatal="The connection to the Dell broke.";im_run.open=false;im_over();return;}
 const bool quiet=sv_on()||timer_ticks-sv.last>300;const unsigned was=smbk::cl.timeout_ms;smbk::cl.timeout_ms=6000;smbk::leave_keys=true;
 const uint64_t t=optical::now_ms();bool more=true;do more=im_run.step(quiet?65536:16384);while(more&&optical::now_ms()-t<(quiet?25u:8u));
 smbk::leave_keys=false;smbk::cl.timeout_ms=was;
 if(!more){im_over();return;}
 if(im_run.percent()!=ims.shown){ims.shown=im_run.percent();if(windows[1].open&&dialog_title==im_title){im_words(message,sizeof message);dirty=true;}}
}
const char* im_begin(){                                                       // nullptr, or why not
 if(!filesystem.ready())return filesystem.error;
 const int64_t now=nb_local();if(!now)return "THE CLOCK IS NOT SET, SO THE IMAGE CANNOT GET ITS DATE.";
 history_save();settings_flush();recent_flush();                                // what is only in memory goes along
 filesystem.frozen=true;ims.room=im_run.look(&filesystem);ims.table=st_stage_alloc(ims.room);if(!ims.table){filesystem.frozen=false;return "THERE IS NOT ENOUGH FREE MEMORY.";}
 const clk::Civil c=clk::civil(now);char f[40]="MOKI-",w[40]="";nb::num(f,sizeof f,uint64_t(c.year),4);nb::put(f,sizeof f,"-");nb::num(f,sizeof f,c.month,2);nb::put(f,sizeof f,"-");nb::num(f,sizeof f,c.day,2);nb::put(f,sizeof f,"-");
 nb::num(f,sizeof f,c.hour,2);nb::num(f,sizeof f,c.minute,2);nb::num(f,sizeof f,c.second,2);nb::put(f,sizeof f,".IMG");
 nb::put(w,sizeof w,clk::short_date(c).s);nb::put(w,sizeof w," ");nb::num(w,sizeof w,uint64_t(c.year));nb::put(w,sizeof w,", ");nb::put(w,sizeof w,clk::time_text(c,settings.h24).s);
 im_run.cl=&smbk::cl;im_run.buf=im_buf;im_run.begin(ims.table,f,uint64_t(utc_now()),w,MOKI_VERSION,::ahci_model());
 ims.on=true;ims.drops=smbk::drops;ims.shown=0;log("IMAGE: started\n");im_box();return nullptr;
}
// ---- the thumb drive that puts an image back: a boot loader, this very MOKI, and a menu ----------------------------------------------------------
extern "C" const uint8_t limine_efi[],limine_efi_end[];
constexpr const char* im_menu="timeout: 15\n/Put back an image of drive C\n    protocol: limine\n    path: boot():/moki64/kernel.elf\n    cmdline: rescue\n    resolution: 1366x768x32\n"
 "/Start MOKI 64 from this thumb drive\n    protocol: limine\n    path: boot():/moki64/kernel.elf\n    resolution: 1366x768x32\n";
bool im_stick_file(const char* to,const uint8_t* p,uint64_t n){                 // written, read back, compared
 say("  ");say(to);say("\n");uint64_t at=0;fat32::Entry e{};
 if(!exchange.write_stream(to,n,[&](uint8_t* b,unsigned k){__builtin_memcpy(b,p+at,k);at+=k;return true;})){say(exchange.error);say("\n");return false;}
 at=0;bool same=true;if(!exchange.resolve(to,e)||e.size!=n||!exchange.file(e,[&](const uint8_t* b,unsigned k){for(unsigned i=0;i<k&&same;++i)same=b[i]==p[at+i];at+=k;return same;})||!same||at!=n){say("WHAT IS ON THE THUMB DRIVE IS NOT WHAT WAS WRITTEN. TRY ANOTHER THUMB DRIVE.\n");return false;}
 return true;}
void im_stick(){
 const auto* r=file_req.response;const auto* k=r?r->kernel_file:nullptr;const uint8_t* p=k?static_cast<const uint8_t*>(k->address):nullptr;const uint64_t n=k?k->size:0;
 if(!p||n<5000000||p[0]!=0x7f||p[1]!='E'||p[2]!='L'||p[3]!='F'){say("MOKI CANNOT FIND ITS OWN FILE IN MEMORY, SO IT CANNOT PUT ITSELF ON A THUMB DRIVE.\n");return;}
 if(!exchange.mounted){say("PLUG IN A THUMB DRIVE FIRST. IF MOKI CANNOT READ IT, FORMAT B: SETS IT UP (AND ERASES IT).\n");return;}
 if(!exchange.writable){say("THAT THUMB DRIVE IS WRITE PROTECTED.\n");return;}
 if(!jfs::same(exchange.kind(),"FAT32")){say("A COMPUTER CAN ONLY START FROM A FAT32 THUMB DRIVE, AND THIS ONE IS ");say(exchange.kind());say(".\nFORMAT B: MAKES IT FAT32. IT ERASES EVERYTHING ON IT.\n");return;}
 fat32::Entry e{};const bool boots=exchange_exists("B:\\EFI\\BOOT\\BOOTX64.EFI",e);
 say("THIS MAKES THE THUMB DRIVE ONE THAT STARTS THE COMPUTER AND CAN PUT BACK AN IMAGE OF DRIVE C.\nYOUR OTHER FILES ON IT STAY.\n");if(boots)say("NOTE: THE COMPUTER CAN ALREADY START FROM IT. THAT WILL BE REPLACED.\n");
 if(!confirm("GO AHEAD?"))return;
 say("WRITING. LEAVE IT IN...\n");
 const char* const dirs[4]={"B:\\EFI","B:\\EFI\\BOOT","B:\\moki64","B:\\limine"};for(const char* d:dirs)if(!exchange_exists(d,e)&&!exchange.make_dir(d)){say(exchange.error);say("\n");return;}
 if(!im_stick_file("B:\\moki64\\kernel.elf",p,n)||!im_stick_file("B:\\limine\\limine.conf",reinterpret_cast<const uint8_t*>(im_menu),jfs::length(im_menu))||!im_stick_file("B:\\EFI\\BOOT\\BOOTX64.EFI",limine_efi,uint64_t(limine_efi_end-limine_efi)))return;
 if(!exchange.settle()){say("THE THUMB DRIVE DID NOT ANSWER AT THE END. TRY AGAIN.\n");return;}
 say("DONE, AND CHECKED. TYPE EJECT, THEN TAKE IT OUT AND WRITE \"MOKI RESCUE\" ON IT.\nTO USE IT: PLUG IT IN, SWITCH THE COMPUTER ON, PRESS F12 AND CHOOSE THE USB DRIVE.\n");
}
void im_list(){
 if(!smbk::up){say("Z: (THE DELL) IS NOT CONNECTED. TYPE SMB MOUNT.\n");return;}
 unsigned n=0;const bool ok=smbk::cl.list(di::folder,[&](const smb::DirEntry& d){const size_t l=jfs::length(d.name);if(d.dir||l<5||!jfs::same(d.name+l-4,".IMG"))return true;++n;say("  ");say(d.name);say("   ");number((d.size+999999)/1000000);say(" MB\n");return true;});
 if(!n)say(ok||smbk::cl.status==smb::ST_NOT_FOUND||smbk::cl.status==smb::ST_PATH_NOT_FOUND?"THERE ARE NO IMAGES ON THE DELL YET.\n":"THE DELL DID NOT SHOW ITS IMAGES.\n");else say("THEY ARE IN Z:\\BACKUP\\IMAGES. MOKI NEVER DELETES ONE.\n");}
bool im_command(int argc,char** a){
 const auto usage=[]{say("IMAGE NOW    MAKE AN IMAGE OF THE WHOLE DRIVE C ON THE DELL\nIMAGE STOP   STOP MAKING IT\nIMAGE STICK  MAKE THE THUMB DRIVE THAT PUTS AN IMAGE BACK\n");};
 if(argc==1){if(ims.on){say("MAKING ONE NOW: ");number(im_run.percent());say("%\n");}else im_list();usage();return true;}
 if(argc==2&&jfs::same(a[1],"STOP")){if(!ims.on)say("NO IMAGE IS BEING MADE.\n");else{im_stop();say("STOPPED. NO IMAGE WAS KEPT.\n");}return true;}
 if(argc==2&&jfs::same(a[1],"STICK")){if(ims.on)say("WAIT UNTIL THE IMAGE IS DONE.\n");else im_stick();return true;}
 if(argc==2&&jfs::same(a[1],"NOW")){
  if(ims.on){say("ONE IS ALREADY BEING MADE. TYPE IMAGE TO SEE HOW FAR IT IS.\n");return true;}
  if(!running){say("IMAGE NOW WORKS ON THE DESKTOP. TYPE DESKTOP FIRST.\n");return true;}
  if(!smbk::up){say("Z: (THE DELL) IS NOT CONNECTED. TYPE SMB MOUNT FIRST.\n");return true;}
  if(nbs.on||fc.on){say("SOMETHING IS BEING COPIED. WAIT UNTIL THAT IS DONE.\n");return true;}
  if(const char* w=im_begin()){say(w);say("\n");}
  else say("STARTED. NOTHING CAN BE SAVED ON DRIVE C UNTIL IT IS DONE.\nTHE IMAGE HOLDS EVERYTHING, ALSO ACCOUNTS AND SAVED LOGINS: KEEP IT PRIVATE.\n");
  return true;}
 usage();return true;
}
