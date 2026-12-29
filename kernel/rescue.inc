// Putting an image of drive C back (0.110.0). MOKI cannot write over the drive it runs from, so this runs from the thumb drive that IMAGE STICK makes: the
// boot menu passes "rescue", and shell() comes here before anything touches drive C. Nobody logs in; no window is opened; nothing is written until the
// whole image was read and found good and the person typed YES. The driver itself refuses every write outside the MOKI64 partition (kernel/ahci.inc).
bool rescue_boot(){return file_req.response&&file_req.response->kernel_file&&file_req.response->kernel_file->cmdline&&equal(file_req.response->kernel_file->cmdline,"rescue");}
namespace rescue{
namespace di=gui::di;namespace nb=gui::nb;
di::Restorer run;uint8_t buf[65536],back[65536];struct Pick{char name[160];di::Head h;};Pick pick[30];unsigned picks=0;uint64_t room=0;
char host[96],share[96],user[96];uint8_t hash[16];
void restart(){say("\nPRESS ENTER TO RESTART THE COMPUTER.\n");while(key()!='\n')asm volatile("pause");power_reboot();for(;;)asm volatile("pause");}
unsigned ask_number(unsigned most){char t[8];smbk::ask("NUMBER (ENTER: LOOK AGAIN): ",t,sizeof t,false);unsigned v=0;for(unsigned i=0;t[i];++i){if(t[i]<'0'||t[i]>'9')return 0;v=v*10+unsigned(t[i]-'0');}return v<=most?v:0;}
void network(){
 while(!net::has_address()){
  wifi_autostart();
  if(net::wait([]{return net::has_address();},8000,net_cancel_key)==net::W_DONE)break;
  say("\nTHERE IS NO NETWORK YET. PRESS ENTER TO TRY AGAIN, OR TYPE W AND ENTER TO CHOOSE A WI-FI NETWORK: ");char t[4];smbk::ask("",t,sizeof t,false);
  if(t[0]=='w'||t[0]=='W')cmd_aic(3);}
}
void dell(){                                                                // until the Dell is there. The login stays in memory for when the line breaks
 if(!smbk::up&&smbk::saved_exists())smbk::mount_saved();
 while(!smbk::up){
  network();say("\nWHERE ARE THE IMAGES?\n");char h[96],s[96],u[96];
  if(!smbk::ask("ADDRESS OF THE DELL, LIKE 192.168.1.217: ",h,sizeof h,false)||!smbk::ask("NAME OF THE SHARED FOLDER, LIKE MokiStudio: ",s,sizeof s,false))continue;
  smbk::ask("YOUR NAME ON THE DELL: ",u,sizeof u,false);smbk::connect(h,s,u);}
 smbk::copy(host,smbk::host,sizeof host);smbk::copy(share,smbk::share,sizeof share);smbk::copy(user,smbk::user,sizeof user);for(unsigned i=0;i<16;++i)hash[i]=smbk::cl.nt_hash_used[i];
}
void dell_again(){                                                          // the same login, until it works
 say("\nTHE LINE TO THE DELL BROKE. GETTING IT BACK. LEAVE THE COMPUTER ON.\n");
 for(;;){smbk::drop();const uint32_t t=sys_now();net::wait([&]{return sys_now()-t>4000;},6000,[]{return false;});
  if(!net::has_address()){wifi_autostart();if(!net::has_address())continue;}
  smbk::connect(host,share,user,hash);if(smbk::up)return;}
}
bool lost(){return run.fatal&&(run.dead()||!smbk::up||jfs::same(run.fatal,"The Dell stopped answering."));}
void look(){
 picks=0;static char names[30][160];unsigned n=0;
 smbk::cl.list(di::folder,[&](const smb::DirEntry& d){const size_t l=jfs::length(d.name);if(d.dir||l<5||l>140||!jfs::same(d.name+l-4,".IMG"))return true;
  if(n==30){for(unsigned i=1;i<30;++i)jfs::copy(names[i-1],names[i],160);--n;}jfs::copy(names[n++],d.name,l+1);return true;});
 for(unsigned i=0;i<n;++i)for(unsigned j=i+1;j<n;++j){const char* a=names[i];const char* b=names[j];while(*a&&*a==*b){++a;++b;}if(uint8_t(*a)<uint8_t(*b)){char t[160];jfs::copy(t,names[i],160);jfs::copy(names[i],names[j],160);jfs::copy(names[j],t,160);}}      // the newest first
 say("\nIMAGES ON THE DELL, THE NEWEST FIRST:\n");
 for(unsigned i=0;i<n;++i){
  char f[300]="";nb::put(f,sizeof f,di::folder);nb::put(f,sizeof f,"\\");nb::put(f,sizeof f,names[i]);run.fatal=nullptr;run.cl=&smbk::cl;run.buf=buf;
  if(!run.head(f)){if(lost())return;say("      ");say(names[i]);say("   ");say(run.fatal);say("\n");continue;}
  auto& p=pick[picks++];jfs::copy(p.name,f,jfs::length(f)+1);p.h=run.h;
  say(picks<10?"  ":" ");number(picks);say("   ");say(p.h.when);say("   ");number(p.h.files);say(" FILES, ");number((p.h.used*4096+999999)/1000000);say(" MB, MADE BY MOKI ");say(p.h.version);if(p.h.disk_blocks>room)say("   TOO BIG FOR THIS DRIVE C");say("\n");}
 if(!picks)say("  NONE.\n");
}
// Steps until something ends it. The dots are tenths.
bool work(const char* what){
 say(what);unsigned shown=0;
 for(;;){
  if(!run.step())return !run.fatal;
  for(;shown<run.percent()/10;++shown){number((shown+1)*10);say("% ");}
  if(!run.touched()&&key()==27){run.fatal="STOPPED.";return false;}}
}
bool one(unsigned i){                                                       // false: back to the list
 const Pick& p=pick[i];const uint64_t need=p.h.table_bytes;uint8_t* table=gui::st_stage_alloc(need);if(!table){say("THERE IS NOT ENOUGH MEMORY.\n");return false;}
 run.phase=di::Restorer::IDLE;run.cl=&smbk::cl;run.buf=buf;run.back=back;run.fatal=nullptr;bool good=run.head(p.name)&&run.begin(p.name,table,data_device(),room);
 if(good)good=work("\nREADING THE WHOLE IMAGE FIRST, TO BE SURE IT IS GOOD. ESC STOPS IT.\n");
 if(!good){say("\n");say(run.fatal);say("\nNOTHING WAS CHANGED.\n");gui::st_stage_free(table,need);return false;}
 say("\nTHE IMAGE IS GOOD.\n\nDRIVE C WILL BE EXACTLY AS IT WAS: ");say(p.h.when);say(".\nEVERYTHING SAVED ON DRIVE C SINCE THEN WILL BE GONE.\nLINUX AND THE REST OF THE COMPUTER ARE NOT TOUCHED.\n");
 if(!confirm("PUT IT BACK?")){run.shut();gui::st_stage_free(table,need);say("NOTHING WAS CHANGED.\n");return false;}
 filesystem.mounted=false;smbk::leave_keys=true;                            // the old drive C ends here
 bool more=work("PUTTING IT BACK. DO NOT SWITCH OFF.\n");
 while(!more&&lost()){dell_again();run.cl=&smbk::cl;if(!run.again()){if(lost())continue;break;}more=work("GOING ON.\n");}
 smbk::leave_keys=false;
 if(!more||run.phase!=di::Restorer::DONE){say("\n");say(run.fatal?run.fatal:"IT DID NOT FINISH.");say("\nDRIVE C IS NOT COMPLETE, SO MOKI WILL NOT START FROM IT UNTIL AN IMAGE IS PUT BACK. THE IMAGE ON THE DELL IS FINE.\nSTART FROM THIS THUMB DRIVE AGAIN AND TRY ONCE MORE.\n");restart();}
 filesystem.frozen=false;const bool ok=filesystem.mount(data_device());filesystem.frozen=true;unsigned n=0;if(ok)for(unsigned k=1;k<jfs::capacity;++k)n+=filesystem.entries()[k].kind==1;
 if(!ok||n!=p.h.files){say("\nIT WAS WRITTEN, BUT DRIVE C DOES NOT LOOK RIGHT: ");say(filesystem.error);say("\nSTART FROM THIS THUMB DRIVE AGAIN AND TRY ONCE MORE.\n");restart();}
 log("RESCUE: done\n");say("\n\nDONE. DRIVE C IS BACK, WITH ");number(n);say(" FILES, AND EVERY BLOCK WAS CHECKED.\nTAKE THE THUMB DRIVE OUT NOW.\n");restart();return true;
}
[[noreturn]] void go(){
 log("RESCUE: started\n");clear_console();say("MOKI 64 " MOKI_VERSION " - PUT BACK AN IMAGE OF DRIVE C\n\nNOTHING IS CHANGED UNTIL YOU TYPE YES. TO LEAVE, SWITCH THE COMPUTER OFF.\n\n");
 filesystem.clock=joefs_clock;const bool there=data_disk.init()||ahci_storage_init();
 if(!there){say("THIS COMPUTER HAS NO DRIVE C FOR MOKI: NO PARTITION WITH THE NAME MOKI64 (AT LEAST 128 MB) WAS FOUND.\n");restart();}
 room=ahci_active()?ahci_blocks():jfs::base_blocks;say("DRIVE C: ");say(ahci_active()?ahci_model():"IDE DISK");say(", ");number(room*4096/1000000);say(" MB\n");
 filesystem.bypass=true;filesystem.mount(data_device());filesystem.frozen=true;   // only to read the saved Wi-Fi and Dell logins
 if(filesystem.mounted){unsigned n=0;uint64_t last=0;for(unsigned k=1;k<jfs::capacity;++k){const auto& e=filesystem.entries()[k];if(e.kind==1){++n;if(jfs::modified(e)>last)last=jfs::modified(e);}}
  say("IT CAN BE READ NOW, AND HOLDS ");number(n);say(" FILES");if(last){say(", THE NEWEST FROM ");say(clk::long_date(clk::civil(clk::to_local(gui::clock_zone(),int64_t(last)))).s);}say(".\n");}
 else{say("IT CANNOT BE READ NOW: ");say(filesystem.error);say("\n");}
 say("\n");
 for(;;){
  network();dell();look();
  if(!smbk::up||lost()){smbk::drop();continue;}
  const unsigned k=ask_number(picks);if(!k)continue;
  if(pick[k-1].h.disk_blocks>room){say("THAT IMAGE IS TOO BIG FOR THIS DRIVE C.\n");continue;}
  one(k-1);}
}
}
