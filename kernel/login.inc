// 0.55.0 accounts: the login screen at boot, and the WHOAMI, MOKI, ACCOUNT and LOGOUT commands.
// Rules and file formats are in include/accounts.hpp; where each person's files live is in accounts_core.inc.
uint8_t acct_pool[32]{};uint64_t acct_stir=0;
void acct_mix(){
 smbc::Sha256 s;smbc::sha256_init(s);smbc::sha256_update(s,acct_pool,32);
 uint64_t t[2]={perf::ticks(),++acct_stir};smbc::sha256_update(s,reinterpret_cast<const uint8_t*>(t),sizeof t);
 smbc::sha256_final(s,acct_pool);
}
void acct_random(uint8_t* o,unsigned n){acct_mix();for(unsigned i=0;i<n;++i)o[i]=acct_pool[i%32];acct_mix();}
// Read one line. Secret lines show * . Escape cancels (false).
bool acct_read(char* out,unsigned cap,bool secret){
 unsigned n=0;
 for(;;){
  const char c=key();
  if(!c){asm volatile("pause");continue;}
  acct_mix();
  if(c==27){out[0]=0;say("\n");return false;}
  if(c=='\n'){out[n]=0;say("\n");return true;}
  if(c=='\b'){
   if(n&&cx){--n;--cx;cells[cy][cx]={' ',false,console_tint};draw_cell(cx,cy);}
   continue;
  }
  if(c>=32&&c<127&&n+1<cap){out[n++]=c;console_char(secret?'*':c);}
 }
}
void acct_pause(unsigned units){const uint64_t until=perf::ticks()+uint64_t(units)*1000000000ull;while(perf::ticks()<until)asm volatile("pause");}
void acct_mkdir(const char* p){const bool b=filesystem.bypass;filesystem.bypass=true;if(filesystem.resolve(p)<0)filesystem.create(p,true);filesystem.bypass=b;}
bool acct_exists(const char* p){const bool b=filesystem.bypass;filesystem.bypass=true;const bool r=filesystem.resolve(p)>=0;filesystem.bypass=b;return r;}
void acct_make_home(const char* name){
 char home[64];accounts::home_path(name,home,sizeof home);
 acct_mkdir("C:\\USERS");acct_mkdir(home);
 for(const char* f:accounts::home_folders){char p[96];size_t at=accounts::put(p,0,sizeof p,home);at=accounts::put(p,at,sizeof p,"\\");at=accounts::put(p,at,sizeof p,f);p[at]=0;acct_mkdir(p);}
}
bool acct_save(){
 static char text[4096];const size_t n=accounts::serialize(users,text,sizeof text);
 const bool b=filesystem.bypass;filesystem.bypass=true;
 acct_mkdir("C:\\SYSTEM");
 bool ok=filesystem.store_text("C:\\SYSTEM\\USERS.TXT",text,n)&&filesystem.store_text("C:\\SYSTEM\\USERS.BAK",text,n);
 filesystem.bypass=b;
 if(!ok)say("THE USER LIST COULD NOT BE SAVED. THE DISK MAY BE FULL OR READ-ONLY.\n");
 return ok;
}
// 1 loaded, 0 no list yet, -1 damaged
int acct_load(){
 static char text[4096];
 for(int pass=0;pass<2;++pass){
  const char* file=pass?"C:\\SYSTEM\\USERS.BAK":"C:\\SYSTEM\\USERS.TXT";
  const bool b=filesystem.bypass;filesystem.bypass=true;
  const int id=filesystem.resolve(file);bool ok=false;unsigned size=0;
  if(id>=0&&filesystem.entries()[id].size<sizeof text){
   jfs::File f;size=unsigned(filesystem.entries()[id].size);
   if(filesystem.open(file,f)){ok=size==0||filesystem.read_file(f,text,size);filesystem.close(f);}
  }
  filesystem.bypass=b;
  if(ok&&size&&accounts::parse(users,text,size)){if(pass)say("THE USER LIST WAS DAMAGED; THE BACKUP COPY WAS USED.\n");return 1;}
  if(id<0&&pass==0)continue;
 }
 return acct_exists("C:\\SYSTEM\\USERS.TXT")||acct_exists("C:\\SYSTEM\\USERS.BAK")?-1:0;
}
bool acct_new_password(const char* who,char* out,unsigned cap){
 for(;;){
  char again[accounts::pass_max+2];
  say("NEW PASSWORD FOR ");say(who);say(" (4 TO 32 CHARACTERS, ESC TO CANCEL): ");
  if(!acct_read(out,cap,true))return false;
  if(const char* p=accounts::password_problem(out)){say(p);say("\n");continue;}
  say("TYPE IT AGAIN: ");if(!acct_read(again,sizeof again,true))return false;
  if(!jfs::same(out,again)){say("THEY DID NOT MATCH. TRY AGAIN.\n");continue;}
  return true;
 }
}
void acct_show_key(const char* key){
 say("\nYOUR RECOVERY KEY IS:  ");say(key);
 say("\nWRITE IT DOWN AND KEEP IT SOMEWHERE SAFE. IF YOU FORGET EVERY ADMIN PASSWORD, THIS KEY IS THE ONLY WAY BACK IN.\nTHIS IS THE ONLY TIME IT IS SHOWN. PRESS ENTER WHEN YOU HAVE WRITTEN IT DOWN: ");
 char x[4];acct_read(x,sizeof x,false);
}
void acct_new_key(){
 uint8_t r[8],salt[8];acct_random(r,8);acct_random(salt,8);char key[15];accounts::make_recovery_key(r,key);
 accounts::set_recovery(users,key,salt);acct_show_key(key);
}
// The files that used to be shared in C:\SYSTEM become the first admin's own, so nothing is lost.
void acct_adopt_old_files(const char* name){
 static const char* const files[]={"SETTINGS.TXT","DESKTOP.TXT","RECENT.TXT","RUTH.TXT","LEXICON.TXT","PATH.TXT","HISTORY.TXT"};
 char home[64];accounts::home_path(name,home,sizeof home);
 for(const char* f:files){
  char from[64],to[96];size_t a=accounts::put(from,0,sizeof from,"C:\\SYSTEM\\");a=accounts::put(from,a,sizeof from,f);from[a]=0;
  a=accounts::put(to,0,sizeof to,home);a=accounts::put(to,a,sizeof to,"\\");a=accounts::put(to,a,sizeof to,f);to[a]=0;
  const bool b=filesystem.bypass;filesystem.bypass=true;
  if(filesystem.resolve(from)>=0&&filesystem.resolve(to)<0)filesystem.copy_file(from,to);
  filesystem.bypass=b;
 }
}
bool acct_first_run(bool damaged){
 say(damaged?"\nTHE USER LIST IS DAMAGED AND THERE IS NO BACKUP. LET'S MAKE A NEW ADMIN ACCOUNT.\n":"\nWELCOME TO MOKI 64. THERE ARE NO ACCOUNTS YET.\nLET'S MAKE THE FIRST ONE. IT WILL BE AN ADMIN, WITH FULL POWERS.\n");
 accounts::clear(users);
 char name[40],pw[accounts::pass_max+2];
 for(;;){
  say("YOUR NAME (LETTERS AND DIGITS, 16 MAX): ");if(!acct_read(name,sizeof name,false))continue;
  if(const char* p=accounts::name_problem(name)){say(p);say("\n");continue;}
  break;
 }
 if(!acct_new_password(name,pw,sizeof pw))return acct_first_run(damaged);
 uint8_t salt[8];acct_random(salt,8);
 if(const char* p=accounts::add(users,name,pw,accounts::Level::Admin,salt)){say(p);say("\n");return false;}
 acct_new_key();
 acct_make_home(name);
 if(!acct_save())return false;
 char up[accounts::name_max+1];accounts::copy_name(up,name);acct_adopt_old_files(up);
 return true;
}
void acct_recover(){
 char key[40];say("RECOVERY KEY (12 DIGITS): ");if(!acct_read(key,sizeof key,true))return;
 acct_pause(2);
 if(!accounts::check_recovery(users,key)){say("THAT IS NOT THE RECOVERY KEY.\n");return;}
 const char* who=nullptr;for(const auto& u:users.u)if(u.used&&u.level==accounts::Level::Admin){who=u.name;break;}
 if(!who)return;
 char name[accounts::name_max+1];accounts::copy_name(name,who);
 say("KEY ACCEPTED. YOU WILL SET A NEW PASSWORD FOR THE ADMIN ACCOUNT ");say(name);say(".\n");
 char pw[accounts::pass_max+2];if(!acct_new_password(name,pw,sizeof pw))return;
 uint8_t salt[8];acct_random(salt,8);
 if(const char* p=accounts::set_password(users,name,pw,salt)){say(p);say("\n");return;}
 acct_new_key();acct_save();say("PASSWORD CHANGED. NOW LOG IN.\n");
}
bool acct_login_loop(){
 unsigned fails=0;
 say("\nMOKI 64 LOGIN. ESC CLEARS THE LINE. TYPE RECOVER AS THE NAME IF YOU FORGOT YOUR PASSWORD.\n");
 for(;;){
  char name[40],pw[accounts::pass_max+2];
  say("NAME: ");if(!acct_read(name,sizeof name,false))continue;
  if(!name[0])continue;
  if(jfs::same(name,"RECOVER")){acct_recover();continue;}
  say("PASSWORD: ");if(!acct_read(pw,sizeof pw,true))continue;
  const int i=accounts::check(users,name,pw);
  for(auto& c:pw)c=0;
  if(i>=0){
   session.in=true;session.boosted=false;session.level=users.u[i].level;accounts::copy_name(session.name,users.u[i].name);
   return true;
  }
  ++fails;say("WRONG NAME OR PASSWORD.\n");acct_pause(fails>5?5:fails);
 }
}

// ---- the login window (0.55.1) --------------------------------------------------------------------------
// Drawn straight on the screen before the desktop starts: click a name, type the password, press Enter.
// Up/Down choose a name, Backspace erases, Esc clears, F2 (or the link) uses the recovery key in text,
// F3 switches to the plain text login.
#ifndef MOKI_HOST_TEST
namespace gui{
bool gui_login_possible(){return !console_boot()&&fb->width<=unsigned(maxw)&&fb->height<=unsigned(maxh)&&fb->width>=640&&fb->height>=480;}
bool gui_login(){
 screen=fb;width=int(fb->width);height=int(fb->height);canvas=*fb;canvas.address=buffer;canvas.pitch=uint64_t(width)*4;
 int ids[accounts::max_users];int n=0;
 for(unsigned i=0;i<accounts::max_users;++i)if(users.u[i].used)ids[n++]=int(i);
 if(!n)return false;
 int sel=0;char pw[accounts::pass_max+2]{};unsigned pn=0;const char* msg="";unsigned fails=0;
 const int pw_w=460,rows_h=n*36,ph=rows_h+242,px=(width-pw_w)/2,py=(height-ph)/2<0?0:(height-ph)/2;
 const int fy=py+84+rows_h+14,bx=px+pw_w-24-110,by=fy+90;
 const tuey::Style vs=tuey::with_size(tuey::default_style,3);
 desktop_key_input=true;drawn_x=-1;drawn_y=-1;
 auto draw=[&]{
  fb=&canvas;box(0,0,width,height,0x16222c);
  box(px,py,pw_w,ph,0x22303c);box(px,py,pw_w,3,0xf3d283);
  tu_label(px+24,py+22,"MOKI 64",0xf3d283,20);
  tu_label(px+24,py+50,"Click your name, then type your password.",0xb7c7d1,(pw_w-48)/10);
  for(int r=0;r<n;++r){
   const int y=py+84+r*36;box(px+24,y,pw_w-48,32,r==sel?0x466e83:0x2d3d4a);
   char line[48];line[0]=0;tu_cat(line,sizeof line,users.u[ids[r]].name);tu_cat(line,sizeof line,"  -  ");tu_cat(line,sizeof line,accounts::level_name(users.u[ids[r]].level));
   tu_text(px+36,y+22,vs,line,0xffffff,pw_w-72);
  }
  tu_label(px+24,fy,"Password",0xf3d283,10);
  box(px+24,fy+22,pw_w-48,34,0x0f1820);
  char stars[accounts::pass_max+2];for(unsigned i=0;i<pn;++i)stars[i]='*';stars[pn]=0;
  tu_label(px+34,fy+31,stars,0xffffff,accounts::pass_max);
  tu_label(px+24,fy+66,msg,0xff9c8a,(pw_w-48)/10);
  tu_button(bx,by,110,"Log In");
  tu_label(px+24,by+7,"Forgot password? (F2)",0xb7c7d1,22);
  fb=screen;
  for(int y=0;y<height;++y){auto dst=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(screen->address)+y*screen->pitch);const uint32_t* src=buffer+y*width;for(int x=0;x<width;++x)dst[x]=src[x];}
  drawn_x=pointer_x;drawn_y=pointer_y;paint_pointer();
 };
 auto attempt=[&]{
  const char* name=users.u[ids[sel]].name;
  const int i=accounts::check(users,name,pw);
  for(auto& c:pw)c=0;pn=0;
  if(i>=0){session.in=true;session.boosted=false;session.level=users.u[i].level;accounts::copy_name(session.name,users.u[i].name);return true;}
  ++fails;msg="That password is not right.";draw();acct_pause(fails>5?5:fails);return false;
 };
 auto recover=[&]{
  fb=screen;rect(0,0,unsigned(width),unsigned(height),0);redraw_view();
  acct_recover();
  say("PRESS ENTER TO RETURN TO THE LOGIN WINDOW.");char x[4];acct_read(x,sizeof x,false);
  msg="";drawn_x=-1;draw();
 };
 draw();
 unsigned last_gen=pointer_generation,last_btn=pointer_buttons;
 for(;;){
  const char c=key();
  bool changed=false,clicked=false;
  if(pointer_generation!=last_gen){
   last_gen=pointer_generation;
   clicked=(pointer_buttons&1)&&!(last_btn&1);last_btn=pointer_buttons;changed=true;
  }
  if(clicked){
   const int mx=pointer_x,my=pointer_y;
   for(int r=0;r<n;++r){const int y=py+84+r*36;if(mx>=px+24&&mx<px+pw_w-24&&my>=y&&my<y+32&&sel!=r){sel=r;msg="";changed=false;draw();}}
   if(mx>=bx&&mx<bx+110&&my>=by&&my<by+30&&pn){if(attempt())break;continue;}
   if(mx>=px+24&&mx<px+24+210&&my>=by&&my<by+30){recover();continue;}
  }
  if(!c){
   if(changed){restore_pointer();fb=screen;drawn_x=pointer_x;drawn_y=pointer_y;paint_pointer();}
   asm volatile("pause");continue;
  }
  acct_mix();
  if(c=='\n'){if(pn){if(attempt())break;}}
  else if(c=='\b'){if(pn){pw[--pn]=0;msg="";draw();}}
  else if(c==27){for(auto& x:pw)x=0;pn=0;msg="";draw();}
  else if(c==1){if(sel>0){--sel;msg="";draw();}}
  else if(c==2){if(sel+1<n){++sel;msg="";draw();}}
  else if(c==18){recover();}
  else if(c==19){fb=screen;rect(0,0,unsigned(width),unsigned(height),0);redraw_view();if(acct_login_loop())break;msg="";drawn_x=-1;draw();}   // F3: the text login, if this window ever misbehaves
  else if(c>32&&c<127&&pn+1<accounts::pass_max+1){pw[pn++]=c;pw[pn]=0;msg="";draw();}
 }
 desktop_key_input=false;
 return true;
}
}
#endif
void accounts_begin_session(){
 acct_mkdir("C:\\SYSTEM");acct_mkdir("C:\\USERS");acct_mkdir("C:\\SHARED");acct_mkdir("C:\\SHARED\\PHOTOS");acct_mkdir("C:\\SHARED\\MUSIC");
 acct_make_home(session.name);
 accounts_set_paths();
 // 0.66.36: a regular user's Console starts in their own folder; everyone else starts at the top of C:
 {char h[200];accounts::home_path(session.name,h,sizeof h);const bool b=filesystem.bypass;filesystem.bypass=true;const int id=filesystem.resolve(h);filesystem.bypass=b;
  filesystem.cwd=(session.level==accounts::Level::User&&id>=0)?unsigned(id):0;}
 filesystem.policy=accounts_policy;
 accounts_active=true;
 say("WELCOME, ");say(session.name);say(" (");say(accounts::level_name(session.level));say("). YOUR FILES ARE IN C:\\USERS\\");say(session.name);say("\n");
}
void accounts_boot(){
 if(!filesystem.mounted||filesystem.failed){say("ACCOUNTS: NO WRITABLE DISK, SO NOBODY IS LOGGED IN.\n");return;}
 const int state=acct_load();
 if(state<=0){
  while(!acct_first_run(state<0))say("TRY AGAIN.\n");
  const int again=acct_load();
  if(again<=0)return;
 }
 #ifdef MOKI_HOST_TEST
 if(!acct_login_loop())return;
#else
 if(!(gui::gui_login_possible()?gui::gui_login():acct_login_loop()))return;
#endif
 accounts_begin_session();
}

// ---- commands ---------------------------------------------------------------------------------------
accounts::Level acct_effective(){return !session.in||session.boosted?accounts::Level::Admin:session.level;}
bool acct_need(accounts::Level l){
 if(!session.in){say("NOBODY IS LOGGED IN.\n");return false;}
 if(acct_effective()>=l)return true;
 say(l==accounts::Level::Admin?"THAT NEEDS AN ADMIN. TRY MOKI BEFORE THE COMMAND.\n":"THAT NEEDS AN OPERATOR OR ADMIN. TRY MOKI BEFORE THE COMMAND.\n");return false;
}
char* acct_word(char*& p,char* out,unsigned cap){
 while(*p==' ')++p;unsigned n=0;while(*p&&*p!=' '){if(n+1<cap)out[n++]=*p;++p;}out[n]=0;return out;
}
void acct_list(){
 say("NAME              LEVEL\n");
 for(const auto& u:users.u){
  if(!u.used)continue;
  if(acct_effective()<accounts::Level::Admin&&!accounts::same(u.name,session.name))continue;
  say(u.name);for(size_t k=accounts::len(u.name);k<18;++k)say(" ");say(accounts::level_name(u.level));
  if(session.in&&accounts::same(u.name,session.name))say("   <- YOU");say("\n");
 }
}
bool acct_ask_admin_password(){
 char pw[accounts::pass_max+2];say("ADMIN PASSWORD: ");if(!acct_read(pw,sizeof pw,true))return false;
 bool ok=false;
 for(const auto& u:users.u){if(!u.used||u.level!=accounts::Level::Admin)continue;if(accounts::check(users,u.name,pw)>=0){ok=true;break;}}
 for(auto& c:pw)c=0;
 if(!ok){acct_pause(2);say("THAT IS NOT AN ADMIN PASSWORD.\n");}
 return ok;
}
void acct_account(char* rest){
 char sub[24],a[40],b[24];char* p=rest;acct_word(p,sub,sizeof sub);
 if(!sub[0]||accounts::same(sub,"LIST")){acct_list();return;}
 if(!session.in){say("NOBODY IS LOGGED IN, SO THERE ARE NO ACCOUNTS TO CHANGE.\n");return;}
 if(accounts::same(sub,"ADD")){
  if(!acct_need(accounts::Level::Admin))return;
  acct_word(p,a,sizeof a);acct_word(p,b,sizeof b);
  accounts::Level lv=accounts::Level::User;
  if(!a[0]||(b[0]&&!accounts::parse_level(b,lv))){say("USE ACCOUNT ADD NAME [USER, OPERATOR OR ADMIN].\n");return;}
  if(const char* e=accounts::name_problem(a)){say(e);say("\n");return;}
  if(accounts::find(users,a)>=0){say("THAT NAME IS ALREADY TAKEN.\n");return;}
  char pw[accounts::pass_max+2];if(!acct_new_password(a,pw,sizeof pw))return;
  uint8_t salt[8];acct_random(salt,8);
  if(const char* e=accounts::add(users,a,pw,lv,salt)){say(e);say("\n");return;}
  char up[accounts::name_max+1];accounts::copy_name(up,a);acct_make_home(up);
  if(acct_save()){say("ACCOUNT ");say(up);say(" CREATED AS ");say(accounts::level_name(lv));say(".\n");}
  return;
 }
 if(accounts::same(sub,"REMOVE")){
  if(!acct_need(accounts::Level::Admin))return;
  acct_word(p,a,sizeof a);if(!a[0]){say("USE ACCOUNT REMOVE NAME.\n");return;}
  if(accounts::same(a,session.name)){say("YOU CANNOT REMOVE THE ACCOUNT YOU ARE LOGGED IN AS.\n");return;}
  if(accounts::find(users,a)<0){say("NO SUCH ACCOUNT.\n");return;}
  if(!confirm("THIS REMOVES THE LOGIN. THEIR FILES ARE KEPT."))return;
  if(const char* e=accounts::remove(users,a)){say(e);say("\n");return;}
  if(acct_save())say("ACCOUNT REMOVED. THEIR FOLDER IN C:\\USERS WAS KEPT.\n");
  return;
 }
 if(accounts::same(sub,"LEVEL")){
  if(!acct_need(accounts::Level::Admin))return;
  acct_word(p,a,sizeof a);acct_word(p,b,sizeof b);accounts::Level lv;
  if(!a[0]||!accounts::parse_level(b,lv)){say("USE ACCOUNT LEVEL NAME USER, OPERATOR OR ADMIN.\n");return;}
  if(const char* e=accounts::set_level(users,a,lv)){say(e);say("\n");return;}
  if(acct_save())say("LEVEL CHANGED. IT TAKES EFFECT THE NEXT TIME THAT PERSON LOGS IN.\n");
  return;
 }
 if(accounts::same(sub,"PASSWORD")){
  acct_word(p,a,sizeof a);
  const bool other=a[0]&&!accounts::same(a,session.name);
  if(other&&!acct_need(accounts::Level::Admin))return;
  const char* who=a[0]?a:session.name;
  if(accounts::find(users,who)<0){say("NO SUCH ACCOUNT.\n");return;}
  if(!other){
   char old[accounts::pass_max+2];say("CURRENT PASSWORD: ");if(!acct_read(old,sizeof old,true))return;
   const bool ok=accounts::check(users,who,old)>=0;for(auto& c:old)c=0;
   if(!ok){acct_pause(2);say("THAT IS NOT YOUR CURRENT PASSWORD.\n");return;}
  }
  char pw[accounts::pass_max+2];if(!acct_new_password(who,pw,sizeof pw))return;
  uint8_t salt[8];acct_random(salt,8);
  if(const char* e=accounts::set_password(users,who,pw,salt)){say(e);say("\n");return;}
  if(acct_save())say("PASSWORD CHANGED.\n");
  return;
 }
 if(accounts::same(sub,"KEY")){
  if(!acct_need(accounts::Level::Admin))return;
  acct_new_key();if(acct_save())say("NEW RECOVERY KEY SAVED. THE OLD ONE NO LONGER WORKS.\n");
  return;
 }
 say("ACCOUNT          LIST THE ACCOUNTS\nACCOUNT ADD NAME [USER, OPERATOR OR ADMIN]\nACCOUNT REMOVE NAME\nACCOUNT LEVEL NAME USER, OPERATOR OR ADMIN\nACCOUNT PASSWORD [NAME]   CHANGE A PASSWORD\nACCOUNT KEY       MAKE A NEW RECOVERY KEY\nMOKI COMMAND      RUN ONE COMMAND WITH ADMIN POWERS\nWHOAMI            WHO IS LOGGED IN\nLOGOUT            LOG OUT AND LOG IN AGAIN\n");
}
// Called from command() with the whole line. True when the line was one of ours.
// 0.66.51: Log Out from the desktop (everything is saved and closed): the same as LOGOUT, but the login screen is the picture one.
bool acct_switch_user(){
 history_save();
 session=accounts::Session{};filesystem.policy=nullptr;accounts_active=false;accounts_set_paths();history_count=0;history_index=0;history_dirty=false;
 gui::wc_reset();
 clear_console();
#ifdef MOKI_HOST_TEST
 const bool ok=acct_login_loop();
#else
 const bool ok=gui::gui_login_possible()?gui::gui_login():acct_login_loop();
#endif
 if(ok){accounts_begin_session();history_load();gui::refresh();}
 return ok;
}
bool acct_line(char* line){
 char* p=line;char w[16];acct_word(p,w,sizeof w);
 if(session.in&&!session.boosted&&session.level!=accounts::Level::Admin){
  const accounts::Level need=accounts::command_level(w);
  if(session.level<need){say(need==accounts::Level::Admin?"THAT NEEDS AN ADMIN. TRY MOKI BEFORE THE COMMAND.\n":"THAT NEEDS AN OPERATOR OR ADMIN. TRY MOKI BEFORE THE COMMAND.\n");return true;}
  if(session.level<accounts::Level::Operator&&accounts::z_write(w,p,z_drive_current)){say("CHANGING FILES ON Z: (THE DELL) NEEDS AN OPERATOR OR ADMIN. TRY MOKI BEFORE THE COMMAND.\n");return true;}
 }
 if(accounts::same(w,"WHOAMI")){
  if(!session.in)say("NOBODY IS LOGGED IN.\n");
  else{say(session.name);say(", ");say(accounts::level_name(session.level));say("\n");}
  return true;
 }
 if(accounts::same(w,"ACCOUNT")||accounts::same(w,"ACCOUNTS")){acct_account(p);return true;}
 if(accounts::same(w,"MOKI")){
  while(*p==' ')++p;
  if(!*p){say("USE MOKI COMMAND, FOR EXAMPLE MOKI DIR C:\\SYSTEM. IT RUNS THAT ONE COMMAND WITH ADMIN POWERS.\n");return true;}
  if(accounts::same(p,"OFF")){session.unlocked=false;say("MOKI IS LOCKED AGAIN. THE NEXT MOKI COMMAND ASKS FOR THE PASSWORD.\n");return true;}
  if(!session.in||session.level==accounts::Level::Admin||session.boosted){command(p);return true;}
  if(!session.unlocked){
   if(!acct_ask_admin_password())return true;
   session.unlocked=true;say("(MOKI STAYS UNLOCKED UNTIL YOU LOG OUT. MOKI OFF LOCKS IT AGAIN.)\n");
  }
  session.boosted=true;command(p);session.boosted=false;
  return true;
 }
 if(accounts::same(w,"LOGOUT")){
  if(!session.in){say("NOBODY IS LOGGED IN.\n");return true;}
  if(wc_capture||pager.active){say("TO SWITCH ACCOUNTS, CHOOSE LOG OUT IN THE START MENU.\n");return true;}
  history_save();
  session=accounts::Session{};filesystem.policy=nullptr;accounts_active=false;accounts_set_paths();history_count=0;history_index=0;history_dirty=false;
  clear_console();
  if(acct_login_loop()){accounts_begin_session();history_load();gui::refresh();}   // 0.66.32: the Files window follows the new person
  return true;
 }
 return false;
}
