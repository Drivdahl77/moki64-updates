// The nightly backup (0.109.0): drive C to BACKUP\NIGHTLY on the Dell, by itself, at a time the person chose. What is copied and how is in
// include/nightly.hpp (read its first lines); this gives it turns, remembers when it last worked and says when it did not.
//   nb_tick      from the desktop loop: starts a backup that is due, does a little of it, and after a problem tries again every ten minutes
//   NIGHTLY      the Console command
// Because "due" only asks whether there was a backup since the last 3:00, a night the laptop was off is made up for after the next login.
// Nobody waits for it: one small piece each round while somebody types or moves the mouse, more when nobody does. Keys are left alone while the
// Dell is asked for something (smbk::leave_keys), so nothing that is typed gets lost. Included by desktop.inc, inside namespace gui.
#include "../include/nightly.hpp"
#include "../include/catchup.hpp"
struct NbState{bool loaded=false,on=false,by_hand=false,note=false,told=false,again=false,owed=false;unsigned bad=0,drops=0;int back=-1;const char* title="Nightly Backup";uint32_t next=0;int64_t began=0;uint64_t looked=0;char text[700]="";};
NbState nbs;nb::Config nb_cfg;nb::Engine nb_run;uint8_t nb_buf[65536];
constexpr unsigned nb_items=8200;constexpr const char* nb_file="C:\\SYSTEM\\NIGHTLY.TXT";
void nb_load(){
 nbs.loaded=true;nb_cfg=nb::Config{};const int id=filesystem.mounted?filesystem.resolve(nb_file):-1;if(id<0||filesystem.entries()[id].kind!=1)return;
 static char t[1024];const uint64_t n=filesystem.entries()[id].size;if(n&&n<=sizeof t&&filesystem.read_at(unsigned(id),0,t,unsigned(n)))nb::parse(t,unsigned(n),nb_cfg);
}
bool nb_save(){                                                               // for the whole computer, whoever is logged in when it happens
 char t[700];const unsigned n=nb::render(nb_cfg,t,sizeof t);const bool b=filesystem.bypass;filesystem.bypass=true;
 const bool ok=filesystem.mounted&&filesystem.make_dirs("C:\\SYSTEM")&&filesystem.store_text(nb_file,t,n);filesystem.bypass=b;return ok;
}
int64_t nb_local(){const int64_t u=utc_now();return u?clk::to_local(clock_zone(),u):0;}
void nb_when(int64_t local,char* o,unsigned cap){const clk::Civil c=clk::civil(local);nb::put(o,cap,clk::short_date(c).s);nb::put(o,cap,", ");nb::put(o,cap,clk::time_text(c,settings.h24).s);}
void nb_clock(unsigned minute,char* o,unsigned cap){clk::Civil c{};c.hour=minute/60;c.minute=minute%60;nb::put(o,cap,clk::time_text(c,settings.h24).s);}
void nb_tell(const char* text,const char* title="Nightly Backup"){nbs.title=title;nbs.text[0]=0;nb::put(nbs.text,sizeof nbs.text,text);nbs.note=true;}
void nb_let_go(){if(nb_run.item)st_stage_free(reinterpret_cast<uint8_t*>(nb_run.item),uint64_t(nb_items)*sizeof(nb::Item));nb_run.item=nullptr;nbs.on=false;}
// It did not work. Ten minutes later again; after the third time in a row it is said once, and then tried every half hour.
void nb_problem(const char* why){
 ++nbs.bad;nbs.next=sys_now()+(nbs.bad<3?600000u:1800000u);log("NIGHTLY: ");log(why);log("\n");
 if((nbs.bad>=3||nbs.by_hand)&&!nbs.told){nbs.told=true;char t[600]="The backup to the Dell did not work.\n";nb::put(t,sizeof t,why);nb::put(t,sizeof t,"\n\nMOKI keeps trying by itself. Is the Dell on?\nEverything backed up before is still there.");nb_tell(t);}
 nbs.owed|=nbs.by_hand;nbs.by_hand=false;                                    // asked for by hand: also owed when tonight's is not due yet
}
void nb_begin(){
 const int64_t now=nb_local();if(!now)return;
 if(!smbk::up){nb_problem("Drive Z: (the Dell) is not connected.");return;}
 nb_run.item=reinterpret_cast<nb::Item*>(st_stage_alloc(uint64_t(nb_items)*sizeof(nb::Item)));if(!nb_run.item){nb_problem("There was not enough free memory.");return;}
 const clk::Civil c=clk::civil(now);char w[32]="";nb::num(w,sizeof w,uint64_t(c.year),4);nb::put(w,sizeof w,"-");nb::num(w,sizeof w,c.month,2);nb::put(w,sizeof w,"-");nb::num(w,sizeof w,c.day,2);
 nb::put(w,sizeof w," ");nb::num(w,sizeof w,c.hour,2);nb::put(w,sizeof w,"-");nb::num(w,sizeof w,c.minute,2);nb::put(w,sizeof w,"-");nb::num(w,sizeof w,c.second,2);
 nb_run.fs=&filesystem;nb_run.cl=&smbk::cl;nb_run.item_most=nb_items;nb_run.buf=nb_buf;nb_run.begin(w,uint64_t(utc_now()));
 nbs.on=true;nbs.began=now;nbs.drops=smbk::drops;log("NIGHTLY: started\n");
}
void nb_summary(char* o,unsigned cap){
 const auto& r=nb_run;o[0]=0;nb::num(o,cap,r.copied);nb::put(o,cap,r.copied==1?" file copied, ":" files copied, ");nb::num(o,cap,r.same);nb::put(o,cap," had not changed");
 if(r.failed){nb::put(o,cap,", ");nb::num(o,cap,r.failed);nb::put(o,cap," could not be copied");}
}
void nb_over(){
 const bool dead=nb_run.fatal!=nullptr;
 if(dead){char t[120]="";smbk::z_fail("");nb::put(t,sizeof t,nb_run.fatal);nb_run.phase=nb::Engine::IDLE;nb_let_go();nb_problem(t);return;}
 const bool first=!nb_cfg.ok;char s[160];nb_summary(s,sizeof s);nb_cfg.ok=nbs.began;nb_cfg.result[0]=0;nb::put(nb_cfg.result,sizeof nb_cfg.result,s);
 const bool kept=nb_save();log("NIGHTLY: done: ");log(s);log("\n");
 char t[700]="";
 if(nb_run.failed){nb::put(t,sizeof t,"The backup to the Dell is done, but not everything could be copied.\nThe first one was:\n");nb::put(t,sizeof t,nb_run.why_name);nb::put(t,sizeof t,"\nWhy: ");nb::put(t,sizeof t,nb_run.why);nb::put(t,sizeof t,".\n\n");nb::put(t,sizeof t,s);nb::put(t,sizeof t,".");}
 else if(first||nbs.by_hand||nbs.told){nb::put(t,sizeof t,first?"Your first backup is on the Dell.\n":"The backup is on the Dell.\n");nb::put(t,sizeof t,s);nb::put(t,sizeof t,".\n\nIt is in Z:\\BACKUP\\NIGHTLY\\LATEST.");
  if(nb_cfg.on){nb::put(t,sizeof t,"\nThe next one comes by itself at ");nb_clock(nb_cfg.minute,t,sizeof t);nb::put(t,sizeof t,".");}}
 if(!kept){nb::put(t,sizeof t,"\nMOKI could not write down that it is done, so it may do it again.");nbs.next=sys_now()+1800000u;}
 if(t[0])nb_tell(t);
 nb_let_go();nbs.bad=0;nbs.told=nbs.by_hand=nbs.again=nbs.owed=false;if(windows[0].open)refresh();
}
void nb_stop(){if(!nbs.on)return;smbk::leave_keys=true;if(nbs.drops==smbk::drops&&smbk::up)nb_run.cancel();else nb_run.phase=nb::Engine::IDLE;smbk::leave_keys=false;nb_let_go();nbs.by_hand=false;log("NIGHTLY: stopped\n");}
void nb_tick(){
 if(!nbs.loaded)nb_load();
 // The message waits until nobody types: a box that comes up under somebody's fingers is gone with the next Enter, unread.
 if(nbs.note&&!menu&&!file_menu&&file_dialog==FileDialog::None&&!windows[1].open&&drag<0&&!sv_on()&&!pointer_buttons&&timer_ticks-sv.last>300){nbs.note=false;if(nbs.back<0)nbs.back=focus;show_dialog(nbs.title,nbs.text);file_dialog=FileDialog::Details;auto& w=windows[1];if(!w.max){w.h+=30;fit(w);}dirty=true;}
 else if(nbs.back>=0&&!windows[1].open){const int b=nbs.back;nbs.back=-1;if(focus==0&&!windows[0].open&&windows[b].open&&!windows[b].hidden){focus_window(b);dirty=true;}}      // the keys go back to where they went before
 if(!nbs.on){
  static uint32_t looked=0;if(sys_now()-looked<2000)return;looked=sys_now();
  if(fc.on||!filesystem.mounted||filesystem.failed||filesystem.frozen)return;
  if(nb_cfg.hold){                                                            // 0.110.0: put back from an image, and not caught up
   static bool said=false;nbs.again=nbs.owed=nbs.by_hand=false;if(!said&&nb_cfg.on){said=true;nb_tell("Drive C was put back from an image, and files saved since then were not all brought back. The nightly backup waits, so that the newer files stay in Z:\\BACKUP\\NIGHTLY\\LATEST.\n\nStart from the MOKI RESCUE thumb drive to bring them back, or type NIGHTLY RESUME in the Console to go on without them.");}
   return;}
  if(!nbs.again){const int64_t now=nb_local();if(!now)return;if(!nbs.owed&&(!nb_cfg.on||!nb::due(now,nb_cfg.minute,nb_cfg.ok))){nbs.bad=0;return;}
   if(nbs.bad&&int32_t(sys_now()-nbs.next)<0)return;
   if(!nbs.bad&&!smbk::up&&sys_now()<120000)return;}                         // just started: Wi-Fi and the Dell get two minutes
  nbs.again=false;nb_begin();return;}
 if(fc.on)return;                                                             // Files is copying: that comes first
 if(nbs.drops!=smbk::drops||!smbk::up){nb_run.phase=nb::Engine::IDLE;nb_let_go();nb_problem("The connection to the Dell broke.");return;}
 const bool quiet=sv_on()||timer_ticks-sv.last>300;                            // nobody touched anything for three seconds
 const unsigned was=smbk::cl.timeout_ms;smbk::cl.timeout_ms=4000;smbk::leave_keys=true;const uint64_t t=optical::now_ms();bool more=true;
 do more=nb_run.step(quiet?65536:16384);while(more&&quiet&&optical::now_ms()-t<25);
 smbk::leave_keys=false;smbk::cl.timeout_ms=was;
 if(!more)nb_over();
}
bool nb_command(int argc,char** a){
 if(!nbs.loaded)nb_load();
 const auto hold=[&]{say("IT WAITS: DRIVE C WAS PUT BACK FROM AN IMAGE, AND FILES SAVED SINCE ARE NOT ALL BACK.\nSTART FROM THE MOKI RESCUE THUMB DRIVE TO BRING THEM BACK, OR TYPE NIGHTLY RESUME TO GO ON WITHOUT THEM.\n");};
 const auto status=[&]{
  char t[160]="";
  if(!nb_cfg.on)say("THE NIGHTLY BACKUP IS OFF. NIGHTLY 3:00 AM TURNS IT ON FOR THAT TIME.\n");
  else{say("EVERY NIGHT AT ");nb_clock(nb_cfg.minute,t,sizeof t);say(t);say(", DRIVE C TO Z:\\BACKUP\\NIGHTLY ON THE DELL.\n");}
  if(nb_cfg.ok){t[0]=0;nb_when(nb_cfg.ok,t,sizeof t);say("LAST BACKUP: ");say(t);say("  (");say(nb_cfg.result);say(")\n");}else say("LAST BACKUP: NONE YET\n");
  if(nbs.on){say("WORKING ON ONE NOW: ");number(nb_run.percent());say("% (");number(nb_run.looked);say(" OF ");number(nb_run.files);say(" FILES LOOKED AT, ");number(nb_run.copied);say(" COPIED)\n");}
  else if(nbs.again)say("ONE STARTS IN A MOMENT.\n");
  else if(nbs.bad)say("THE LAST TRY DID NOT WORK. MOKI TRIES AGAIN BY ITSELF.\n");
  if(nb_cfg.hold)hold();
  if(!smbk::up)say("Z: (THE DELL) IS NOT CONNECTED RIGHT NOW.\n");};
 const auto usage=[&]{say("NIGHTLY 3:00 AM  EVERY NIGHT AT THAT TIME\nNIGHTLY NOW      ONE RIGHT AWAY\nNIGHTLY STOP     STOP THE ONE THAT IS RUNNING\nNIGHTLY OFF      NO MORE\n");};
 if(argc==1){status();usage();return true;}
 if(argc==2&&jfs::same(a[1],"OFF")){nb_cfg.on=nbs.again=nbs.owed=false;nb_stop();nbs.bad=0;if(nb_save())say("THE NIGHTLY BACKUP IS OFF. WHAT IS ON THE DELL STAYS THERE.\n");else say("COULD NOT WRITE C:\\SYSTEM\\NIGHTLY.TXT.\n");return true;}
 if(argc==2&&jfs::same(a[1],"STOP")){
  if(!nbs.on&&!nbs.again){say("NO BACKUP IS RUNNING.\n");return true;}
  nbs.again=nbs.owed=false;nb_stop();nbs.bad=1;nbs.next=sys_now()+3600000u;say("STOPPED.");say(nb_cfg.on?" IF IT IS DUE, MOKI TRIES AGAIN IN AN HOUR.\n":"\n");return true;}
 if(argc==2&&jfs::same(a[1],"RESUME")){
  if(!nb_cfg.hold){say("THE NIGHTLY BACKUP IS NOT WAITING FOR ANYTHING.\n");return true;}
  say("WHAT IS NEWER ON THE DELL THAN ON DRIVE C MOVES TO Z:\\BACKUP\\NIGHTLY\\OLDER WITH THE NEXT BACKUP. NOTHING IS LOST.\n");if(!confirm("GO ON?"))return true;
  const int64_t was=nb_cfg.hold;nb_cfg.hold=0;if(!nb_save()){nb_cfg.hold=was;say("COULD NOT WRITE C:\\SYSTEM\\NIGHTLY.TXT.\n");}else say("THE NIGHTLY BACKUP GOES ON.\n");return true;}
 if(argc==2&&jfs::same(a[1],"NOW")){
  if(nb_cfg.hold){hold();return true;}
  if(nbs.on){say("ONE IS ALREADY RUNNING. TYPE NIGHTLY TO SEE HOW FAR IT IS.\n");return true;}
  if(!smbk::up){say("Z: (THE DELL) IS NOT CONNECTED. TYPE SMB MOUNT FIRST.\n");return true;}
  nbs.again=nbs.by_hand=true;nbs.told=false;nbs.bad=0;say("IT STARTS IN A MOMENT AND RUNS BY ITSELF. A MESSAGE COMES WHEN IT IS DONE.\nIN THE FULL-SCREEN CONSOLE IT WAITS FOR THE DESKTOP.\n");return true;}
 const int m=argc<=3?nb::parse_time(a[1],argc==3?a[2]:""):-1;
 if(m<0){usage();return true;}
 nb_cfg.on=true;nb_cfg.minute=unsigned(m);nbs.bad=0;nbs.told=false;if(!nb_save()){say("COULD NOT WRITE C:\\SYSTEM\\NIGHTLY.TXT.\n");return true;}
 status();
 if(!nb_cfg.ok&&!nbs.on&&!nb_cfg.hold)say("THE FIRST ONE STARTS NOW. IT TAKES THE LONGEST, BECAUSE EVERYTHING HAS TO CROSS. YOU CAN GO ON WORKING.\n");
 if(!smbk::saved_exists())say("NOTE: THE LOGIN TO THE DELL IS NOT SAVED, SO Z: WILL NOT COME BACK AFTER A RESTART. TYPE SMB SAVE.\n");
 if(!utc_now())say("NOTE: THE CLOCK IS NOT SET, SO MOKI CANNOT TELL WHEN IT IS TIME.\n");
 return true;
}
