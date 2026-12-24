// 0.66.56: the service manager. The things the system starts at boot (the C: drive, Wi-Fi, accounts, the Dell as Z:) are a list
// (include/services.hpp); SERVICE shows it and starts, stops or restarts what can be. C:\SYSTEM\SERVICES.TXT says which of the optional
// ones start at boot. Nothing here changes how a service works; it only runs the same start-up functions in the same order.
#include "../include/services.hpp"
namespace services{
bool ran[svc::COUNT]{};          // the start-up function has run since boot
bool up(int id){
 switch(id){
  case svc::DISK:return filesystem.mounted&&!filesystem.failed;
  case svc::SPARES:return ran[id];
  case svc::WIFI:return net::has_address();
  case svc::ACCOUNTS:return session.in;
  case svc::HISTORY:return ran[id];
  case svc::ZDRIVE:return smbk::up;
 }
 return false;
}
bool can_start(int id){return id==svc::SPARES||id==svc::WIFI||id==svc::HISTORY||id==svc::ZDRIVE;}   // DISK and ACCOUNTS start once, at boot
bool can_stop(int id){return id==svc::ZDRIVE;}
void do_start(int id){
 switch(id){
  case svc::DISK:storage_init();break;
  case svc::SPARES:spare_boot_check();break;
  case svc::WIFI:wifi_autostart();break;
  case svc::ACCOUNTS:accounts_boot();break;
  case svc::HISTORY:history_load();break;
  case svc::ZDRIVE:smb_autostart();break;
 }
 ran[id]=true;
}
void load_config(){
 static char text[1024];unsigned n=0;
 if(filesystem.mounted){const int id=filesystem.resolve("C:\\SYSTEM\\SERVICES.TXT");
  if(id>=0&&filesystem.entries()[id].kind==1){const uint64_t sz=filesystem.entries()[id].size;
   if(sz>0&&sz<=sizeof text&&filesystem.read_at(unsigned(id),0,text,unsigned(sz)))n=unsigned(sz);}}
 svc::parse(text,n);
}
bool save_config(){
 static char out[512];const unsigned l=svc::render(out,sizeof out);
 return filesystem.mounted&&filesystem.make_dirs("C:\\SYSTEM")&&filesystem.store_text("C:\\SYSTEM\\SERVICES.TXT",out,l);
}
// The same order as before 0.66.56. The C: drive comes first, so the file that says which services to leave out can be read.
void boot(){
 do_start(svc::DISK);
 optical::start();smp::start_carefully();                                          // 0.83.1: as soon as drive C is there
 load_config();
 if(svc::config_bad)say("SERVICES.TXT: SOME LINES WERE NOT UNDERSTOOD AND ARE LEFT OUT. TYPE SERVICE.\n");
 const int order[]={svc::SPARES,svc::WIFI,svc::ACCOUNTS,svc::HISTORY,svc::ZDRIVE};
 for(int id:order)if(svc::autostart[id])do_start(id);
}
void list(){
 say("SERVICE        STATE     AT BOOT  WHAT\n");
 for(int i=0;i<svc::COUNT;++i){
  const char* nm=svc::info[i].name;say(nm);for(unsigned k=jfs::length(nm);k<15;++k)say(" ");
  const char* st=up(i)?"RUNNING":(svc::autostart[i]?"STOPPED":"OFF");say(st);for(unsigned k=jfs::length(st);k<10;++k)say(" ");
  const char* ab=svc::info[i].required?"ALWAYS":(svc::autostart[i]?"ON":"OFF");say(ab);for(unsigned k=jfs::length(ab);k<9;++k)say(" ");
  say(svc::info[i].what);say("\n");
 }
 say("SERVICE START|STOP|RESTART NAME   SERVICE ON|OFF NAME (STARTS AT BOOT OR NOT)\n");
}
}
bool service_command(int argc,char** a){
 if(!(svc::same(a[0],"SERVICE")||svc::same(a[0],"SERVICES")))return false;
 if(argc==1||(argc==2&&svc::same(a[1],"LIST"))){services::list();return true;}
 if(argc!=3){say("USE: SERVICE   OR   SERVICE START|STOP|RESTART|ON|OFF NAME\n");return true;}
 const int id=svc::find(a[2]);
 if(id<0){say("NO SUCH SERVICE. TYPE SERVICE FOR THE LIST.\n");return true;}
 const char* nm=svc::info[id].name;
 if(svc::same(a[1],"ON")||svc::same(a[1],"OFF")){
  const bool on=svc::same(a[1],"ON");
  if(!on&&svc::info[id].required){say(nm);say(" MUST ALWAYS START.\n");return true;}
  svc::autostart[id]=on;
  if(!services::save_config()){say("COULD NOT WRITE C:\\SYSTEM\\SERVICES.TXT.\n");return true;}
  say(nm);say(on?" WILL START AT BOOT.\n":" WILL NOT START AT BOOT. (IT KEEPS RUNNING UNTIL YOU RESTART.)\n");return true;
 }
 const bool st=svc::same(a[1],"START"),sp=svc::same(a[1],"STOP"),rs=svc::same(a[1],"RESTART");
 if(!st&&!sp&&!rs){say("USE: SERVICE START|STOP|RESTART|ON|OFF NAME\n");return true;}
 if((st||rs)&&!services::can_start(id)){say(nm);say(" STARTS ONCE, AT BOOT. RESTART THE COMPUTER TO START IT AGAIN.\n");return true;}
 if((sp||rs)&&!services::can_stop(id)&&sp){say(nm);say(" CANNOT BE STOPPED.\n");return true;}
 if(sp||rs){if(services::can_stop(id)){if(services::up(id)){if(id==svc::ZDRIVE)smbk::disconnect();}else if(sp){say(nm);say(" IS NOT RUNNING.\n");return true;}}}
 if(st&&services::up(id)){say(nm);say(" IS ALREADY RUNNING.\n");return true;}
 if(st||rs){say("STARTING ");say(nm);say("...\n");services::do_start(id);say(services::up(id)?"RUNNING.\n":"NOT RUNNING (IT MAY STILL BE STARTING; TYPE SERVICE).\n");}
 return true;
}
