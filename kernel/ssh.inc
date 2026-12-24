// SSH, DELL and BACKUP (0.81.0). The protocol is include/ssh2.hpp; this is the network under it and the Console in front of it.
// Computers that were trusted before are in C:\SSH\KNOWN.TXT, a line each: the name as it was typed, and the SHA-256 of the computer's key.
// Passwords are never kept.
namespace gui{void wc_back();void wc_size(unsigned&,unsigned&);bool local_now(clk::Civil&);}
namespace sshk{
ssh2::Client cl;
tcp_pcb* pcb=nullptr;bool connected=false,lost=false;pbuf* in=nullptr;uint32_t in_at=0;char host[128];
void drop_input(){if(in){pbuf_free(in);in=nullptr;}in_at=0;}
void drop(){if(pcb){tcp_arg(pcb,nullptr);tcp_recv(pcb,nullptr);tcp_sent(pcb,nullptr);tcp_err(pcb,nullptr);if(tcp_close(pcb)!=ERR_OK)tcp_abort(pcb);pcb=nullptr;}drop_input();connected=false;}
err_t on_connected(void*,tcp_pcb*,err_t e){if(e==ERR_OK)connected=true;else lost=true;return ERR_OK;}
void on_error(void*,err_t){pcb=nullptr;lost=true;}
err_t on_recv(void*,tcp_pcb*,pbuf* p,err_t){if(!p){lost=true;return ERR_OK;}if(in)pbuf_cat(in,p);else{in=p;in_at=0;}return ERR_OK;}
const char* why(){
 switch(cl.error){
  case ssh2::E_VERSION:return "THAT COMPUTER DOES NOT SPEAK SSH 2.";
  case ssh2::E_NOT_SSH:return "THAT COMPUTER ANSWERED, BUT NOT WITH SSH.";
  case ssh2::E_KEX:case ssh2::E_CIPHER:return "THAT COMPUTER AND MOKI HAVE NO WAY TO ENCRYPT IN COMMON (MOKI: curve25519-sha256, chacha20-poly1305).";
  case ssh2::E_HOSTKEY:return "THAT COMPUTER HAS NO ssh-ed25519 KEY, THE ONLY KIND MOKI CHECKS.";
  case ssh2::E_SIGNATURE:case ssh2::E_KEY:return "THAT COMPUTER COULD NOT PROVE WHO IT IS. NOT CONNECTING.";
  case ssh2::E_LOGIN:return "LOGIN REFUSED (WRONG USER NAME OR PASSWORD, OR PASSWORDS ARE NOT ALLOWED THERE).";
  case ssh2::E_NEW_PASSWORD:return "THAT COMPUTER WANTS A NEW PASSWORD. CHANGE IT THERE FIRST.";
  case ssh2::E_CHANNEL:case ssh2::E_REQUEST:return "THAT COMPUTER REFUSED TO OPEN A SESSION.";
  case ssh2::E_LEFT:return "THAT COMPUTER ENDED THE CONNECTION.";
  case ssh2::E_UNTRUSTED:return "NOT CONNECTING.";
  case ssh2::E_DAMAGED:case ssh2::E_ORDER:return "WHAT ARRIVED WAS DAMAGED OR CHANGED ON THE WAY. NOT CONNECTING.";
  default:return "THE CONNECTION CLOSED.";
 }
}
// What the other computer writes, on a Console that is not a terminal: letters, new lines, going back a place, starting the line again.
unsigned esc=0;bool returned=false;
void screen_start(){esc=0;returned=false;}
void screen(const uint8_t* p,size_t n){
 for(size_t i=0;i<n;++i){
  const uint8_t c=p[i];
  if(esc){                                                                  // colours and the like: left out
   if(esc==1)esc=c=='['?2:c==']'?3:c=='('||c==')'?4:0;
   else if(esc==2){if(c>=0x40&&c<=0x7e)esc=0;}
   else if(esc==3){if(c==7)esc=0;else if(c==27)esc=4;}
   else esc=0;
   continue;}
  if(c==27){esc=1;continue;}
  if(c=='\r'){returned=true;continue;}
  if(returned&&c!='\n'){if(wc_capture)gui::wc_erase_line();else{for(unsigned x=0;x<cols;++x){cells[cy][x]=blank_cell;draw_cell(x,cy);}cx=0;}}
  returned=false;
  if(c==8){if(wc_capture)gui::wc_back();else if(cx)--cx;continue;}
  if(c=='\n'||c=='\t'||(c>=32&&c<127))console_char(char(c));
  else if(c>=0xc0)console_char('?');                                        // a letter MOKI's font does not have (one ? for each)
 }
}
bool same_letters(const char* a,const char* b,unsigned n){for(unsigned i=0;i<n;++i){char x=a[i],y=b[i];if(x>='A'&&x<='Z')x=char(x+32);if(y>='A'&&y<='Z')y=char(y+32);if(x!=y)return false;}return true;}
uint8_t known[8192];
// 1: the key is the one saved for this name; 0: the name is not there; -1: another key is saved.
int known_look(const char* name,const char* print){
 uint32_t n=0;if(!update_read("C:\\SSH\\KNOWN.TXT",known,sizeof known-1,n))return 0;
 const unsigned l=unsigned(jfs::length(name));int found=0;
 for(uint32_t a=0;a<n;){uint32_t b=a;while(b<n&&known[b]!='\n')++b;uint32_t e=b;while(e>a&&(known[e-1]=='\r'||known[e-1]==' '))--e;
  const char* q=reinterpret_cast<const char*>(known)+a;
  if(e-a>l&&same_letters(q,name,l)&&q[l]==' '){if(e-a==l+65&&same_letters(q+l+1,print,64))return 1;found=-1;}
  a=b+1;}
 return found;
}
bool known_add(const char* name,const char* print){
 uint32_t n=0;if(!update_read("C:\\SSH\\KNOWN.TXT",known,sizeof known-1,n))n=0;
 const int old=filesystem.resolve("C:\\SSH\\KNOWN.TXT");if(old>=0&&!n&&filesystem.entries()[old].size)return false;   // it is there but could not be read: leave it alone
 if(filesystem.resolve("C:\\SSH")<0&&!filesystem.create("C:\\SSH",true))return false;
 const unsigned l=unsigned(jfs::length(name));if(n+l+70>sizeof known)return false;
 if(n&&known[n-1]!='\n')known[n++]='\n';
 for(unsigned i=0;i<l;++i)known[n++]=uint8_t(name[i]);
 known[n++]=' ';for(unsigned i=0;i<64;++i)known[n++]=uint8_t(print[i]);known[n++]='\n';
 return update_save("C:\\SSH\\KNOWN.TXT",known,n);
}
bool trusted(){
 char print[65],b64[48];const uint8_t* h=cl.host_hash;for(unsigned i=0;i<32;++i){print[2*i]="0123456789abcdef"[h[i]>>4];print[2*i+1]="0123456789abcdef"[h[i]&15];}print[64]=0;
 unsigned k=0;for(unsigned i=0;i<32;i+=3){const uint32_t v=uint32_t(h[i])<<16|(i+1<32?uint32_t(h[i+1])<<8:0)|(i+2<32?h[i+2]:0);
  for(unsigned j=0;j<4&&k<43;++j)b64[k++]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"[v>>(18-6*j)&63];}
 b64[k]=0;
 const int r=known_look(host,print);
 if(r>0)return true;
 if(r<0){
  say("STOP: THIS IS NOT THE KEY THAT COMPUTER HAD BEFORE.\nEITHER IT WAS REINSTALLED, OR SOMETHING IS PRETENDING TO BE IT. NOT CONNECTING.\nITS KEY NOW: SHA256:");say(b64);
  say("\nTO TRUST IT ON PURPOSE, DELETE THE LINE FOR THIS COMPUTER IN C:\\SSH\\KNOWN.TXT.\n");return false;}
 say("THIS IS THE FIRST TIME WITH THIS COMPUTER. ITS KEY IS:\n  SHA256:");say(b64);
 say("\nTHE SAME LINE SHOWS ON THAT COMPUTER WITH:  ssh-keygen -lf /etc/ssh/ssh_host_ed25519_key.pub\n");
 if(!confirm("TRUST THIS COMPUTER AND REMEMBER ITS KEY?"))return false;
 if(!known_add(host,print))say("(ITS KEY COULD NOT BE SAVED, SO THIS WILL BE ASKED AGAIN.)\n");
 return true;
}
// Moves bytes both ways once. False when the link is gone and everything that came has been looked at.
bool pump(){
 net::poll();
 while(in){                                                                 // hand over what arrived, as far as there is room
  const pbuf* q=in;uint32_t at=in_at;while(q&&at>=q->len){at-=q->len;q=q->next;}
  if(!q){const uint32_t all=in->tot_len;(void)all;drop_input();break;}
  const size_t k=cl.feed(static_cast<const uint8_t*>(q->payload)+at,q->len-at);if(!k)break;
  in_at+=uint32_t(k);if(pcb)tcp_recved(pcb,uint16_t(k));
 }
 const size_t before=cl.in_n;cl.step(screen);
 while(pcb&&cl.out_n){
  size_t n=tcp_sndbuf(pcb);if(n>cl.out_n)n=cl.out_n;if(n>0xffff)n=0xffff;
  if(!n||tcp_write(pcb,cl.out,uint16_t(n),TCP_WRITE_FLAG_COPY)!=ERR_OK)break;
  cl.sent(n);}
 if(pcb)tcp_output(pcb);
 return !lost||in||cl.in_n!=before;
}
// Waits until the client wants something from us. False: it ended, or nothing came for 15 seconds, or Esc.
bool until(ssh2::Client::Step s){
 uint32_t quiet=sys_now();size_t seen=0;
 while(cl.step_!=s){
  const bool more=pump();
  if(cl.step_==s)return true;
  if(cl.step_==ssh2::Client::Ended||!more){say(why());say("\n");return false;}
  if(cl.rx_seq+cl.in_n!=seen){seen=cl.rx_seq+cl.in_n;quiet=sys_now();}
  if(sys_now()-quiet>15000){say("THAT COMPUTER STOPPED ANSWERING.\n");return false;}
  if(net_cancel_key()){say("CANCELLED.\n");return false;}
 }
 return true;
}
void talk(bool shell){
 char typed[64];unsigned n=0;
 for(;;){
  const bool more=pump();
  if(cl.step_==ssh2::Client::Ended)break;
  if(!more){say("\nTHE CONNECTION CLOSED.\n");return;}
  if(cl.step_!=ssh2::Client::Running)continue;
  if(n){const size_t k=cl.write(typed,n);for(unsigned i=unsigned(k);i<n;++i)typed[i-k]=typed[i];n-=unsigned(k);}
  if(n+4>sizeof typed)continue;
  const char k=::key();if(!k)continue;
  if(k==27){say(shell?"\n(ENDED WITH ESC)\n":"\n(STOPPED WITH ESC)\n");cl.hang_up();pump();return;}
  if(!shell){if(key_ctrl&&(k=='c'||k=='C')){say("\n(STOPPED)\n");cl.hang_up();pump();return;}continue;}   // a command gets no typing
  if(k>=1&&k<=4){typed[n++]=27;typed[n++]='[';typed[n++]="ABDC"[k-1];}
  else if(k=='\n')typed[n++]='\r';
  else if(k==8)typed[n++]=127;
  else if(k=='\t')typed[n++]=k;
  else if(k>=32&&k<127){const char u=k>='a'&&k<='z'?char(k-32):k;typed[n++]=key_ctrl&&u>='A'&&u<='_'?char(u&31):k;}
 }
 if(cl.error){say("\n");say(why());say("\n");return;}
 if(!shell&&cl.status>0){say("(IT ENDED WITH ERROR ");number(unsigned(cl.status));say(")\n");}
}
void run(const char* user,const char* name,const char* command){
 if(!net_need_address())return;
 ip_addr_t to;if(!net_resolve(name,to))return;
 unsigned hn=0;for(;name[hn]&&hn+1<sizeof host;++hn)host[hn]=name[hn];host[hn]=0;
 drop();lost=false;pcb=tcp_new_ip_type(IPADDR_TYPE_V4);if(!pcb){say("OUT OF MEMORY.\n");return;}
 tcp_arg(pcb,nullptr);tcp_recv(pcb,on_recv);tcp_err(pcb,on_error);
 say("CONNECTING TO ");say(host);say(" (SSH, PORT 22)...\n");
 if(tcp_connect(pcb,&to,22,on_connected)!=ERR_OK){drop();say("COULD NOT START THE CONNECTION.\n");return;}
 const int w=net::wait([]{return connected||lost;},10000,net_cancel_key);
 if(w!=net::W_DONE||!connected){drop();say(w==net::W_CANCEL?"CANCELLED.\n":"THAT COMPUTER DID NOT ANSWER ON PORT 22. IS IT ON, AND IS SSH RUNNING THERE?\n");return;}
 tls::Seed seed;tls::fill(seed);cl.start(&seed,sizeof seed);ssh2::wipe(&seed,sizeof seed);
 char who[96],word[128];smbk::copy(who,user,sizeof who);word[0]=0;
 if(until(ssh2::Client::Trust)){
  const bool yes=trusted();cl.trust(yes);
  if(yes&&until(ssh2::Client::Login)){
   bool go=true;if(!who[0])go=smbk::ask("USER NAME: ",who,sizeof who,false)!=0;
   if(go){say("PASSWORD FOR ");say(who);say(" ON ");say(host);say(".\n");go=smbk::ask("PASSWORD (SHOWS AS STARS, NOT KEPT): ",word,sizeof word,true)!=0;}
   if(!go)say("CANCELLED.\n");
   else{
    cl.login(who,word);ssh2::wipe(word,sizeof word);
    if(until(ssh2::Client::Ready)){
     if(!command)say("LOGGED IN. ESC ENDS THE SESSION.\n");
     unsigned across=cols,down=rows;if(wc_capture)gui::wc_size(across,down);if(across<20)across=80;if(down<5)down=25;screen_start();cl.run(command,across,down);talk(!command);}}
  }
 }
 if(cl.step_!=ssh2::Client::Ended){cl.hang_up();pump();}
 ssh2::wipe(word,sizeof word);cl.forget();drop();
}
}
void cmd_ssh(int argc,char** a){
 if(argc<2){say("USE SSH USER@COMPUTER          (WORK ON THAT COMPUTER; ESC ENDS IT)\n    OR SSH USER@COMPUTER COMMAND  (RUN ONE COMMAND AND SHOW WHAT IT SAYS)\nEXAMPLE: SSH joe@192.168.1.217 uptime\n");return;}
 char user[96]={};const char* name=a[1];
 for(unsigned i=0;a[1][i];++i)if(a[1][i]=='@'){unsigned k=0;for(;k<i&&k+1<sizeof user;++k)user[k]=a[1][k];user[k]=0;name=a[1]+i+1;}
 if(!name[0]){say("NO COMPUTER NAME GIVEN.\n");return;}
 static char line[1024];unsigned n=0;
 for(int i=2;i<argc;++i){if(i>2&&n+1<sizeof line)line[n++]=' ';for(const char* p=a[i];*p;++p){if(n+1>=sizeof line){say("THAT COMMAND IS TOO LONG.\n");return;}line[n++]=*p;}}
 line[n]=0;sshk::run(user,name,n?line:nullptr);
}
// DELL: starts the update and quote helper there, when it is not running.
void cmd_dell(){
 char name[32];unsigned n=0;for(;update_dell[n]&&update_dell[n]!=':'&&n+1<sizeof name;++n)name[n]=update_dell[n];name[n]=0;
 sshk::run("drivdahl",name,"if pgrep -f moki-update-helper >/dev/null; then echo THE HELPER IS ALREADY RUNNING; elif [ ! -f ~/moki-update-helper.py ]; then echo THERE IS NO moki-update-helper.py ON THE DELL; else setsid nohup python3 ~/moki-update-helper.py >/dev/null 2>&1 </dev/null & sleep 2; if pgrep -f moki-update-helper >/dev/null; then echo THE HELPER IS STARTED; else echo THE HELPER DID NOT START; fi; fi");
}
// ---- BACKUP: a folder on C: and everything in it, to Z:\BACKUP\NAME-YEAR-MONTH-DAY
struct Backup{unsigned files=0,folders=0,failed=0;uint64_t bytes=0;bool stop=false;};
Backup bk;char bk_to[256];
void bk_failed(const char* what){++bk.failed;say("  COULD NOT COPY ");say(what);say("\n");}
bool bk_make(const char* p){return smbk::remote_is_folder(p)||smbk::cl.make_folder(p);}
bool bk_file(unsigned id,const char* p){
 const uint64_t size=filesystem.entries()[id].size;smb::FileId f;
 if(!smbk::cl.create(p,0x00120116u,5,0x40,0x80,f))return false;
 bool ok=true;
 for(uint64_t off=0;off<size&&ok;){
  const unsigned k=size-off>65536?65536:unsigned(size-off);if(!filesystem.read_at(id,off,fetch_buffer,k)){ok=false;break;}
  for(unsigned s=0;s<k&&ok;){const int w=smbk::cl.write(f,off+s,fetch_buffer+s,k-s);if(w<=0)ok=false;else s+=unsigned(w);}
  off+=k;if(net_cancel_key()){bk.stop=true;ok=false;}}
 if(!smbk::cl.close(f))ok=false;
 if(ok){++bk.files;bk.bytes+=size;}
 return ok;
}
void bk_folder(unsigned folder,unsigned at,unsigned depth){                 // bk_to[0,at) is the folder's name on Z:
 ++bk.folders;
 for(unsigned i=0;i<jfs::capacity&&!bk.stop;++i){
  const auto& e=filesystem.entries()[i];if(!e.kind||e.parent!=folder||i==folder)continue;
  const unsigned l=unsigned(jfs::length(e.name));
  if(at+l+2>=sizeof bk_to||depth>30){bk_failed(e.name);continue;}
  bk_to[at]='\\';for(unsigned k=0;k<=l;++k)bk_to[at+1+k]=e.name[k];
  if(e.kind==2){if(bk_make(bk_to))bk_folder(i,at+1+l,depth+1);else bk_failed(bk_to);}
  else if(e.kind==1&&!bk_file(i,bk_to)&&!bk.stop){bk_failed(bk_to);if(smbk::link.failed){say("THE LINK TO THE DELL IS GONE.\n");bk.stop=true;}}
  bk_to[at]=0;
  if(net_cancel_key())bk.stop=true;
 }
}
void cmd_backup(int argc,char** a){
 if(argc>2){say("USE BACKUP [FOLDER]. WITHOUT A FOLDER IT COPIES YOUR OWN FOLDER.\n");return;}
 if(!smbk::up){say("Z: (THE DELL) IS NOT CONNECTED, SO THERE IS NOWHERE TO PUT THE BACKUP. TYPE SMB MOUNT FIRST.\n");return;}
 char from[256]={};if(argc==2)smbk::copy(from,a[1],sizeof from);else{const size_t n=accounts::home_path(session.name,from,sizeof from-1);from[n<sizeof from?n:sizeof from-1]=0;}
 const int id=filesystem.resolve(from);
 if(id<0||filesystem.entries()[id].kind!=2){say(from);say(" IS NOT A FOLDER ON C:.\n");return;}
 clk::Civil now;if(!gui::local_now(now)){say("THE CLOCK IS NOT SET, SO THE BACKUP CANNOT GET ITS DATE.\n");return;}
 const char* name=id==0?"DISK":filesystem.entries()[id].name;
 unsigned n=0;const auto put=[&](const char* s){while(*s&&n+1<sizeof bk_to)bk_to[n++]=*s++;bk_to[n]=0;};
 const auto two=[&](unsigned v){const char t[3]={char('0'+v/10%10),char('0'+v%10),0};put(t);};
 put("BACKUP");if(!bk_make(bk_to)){smbk::why("COULD NOT MAKE THE FOLDER BACKUP ON Z:");return;}
 put("\\");put(name);put("-");two(unsigned(now.year/100));two(unsigned(now.year%100));put("-");two(now.month);put("-");two(now.day);
 if(!bk_make(bk_to)){smbk::why("COULD NOT MAKE THE FOLDER FOR TODAY ON Z:");return;}
 say("BACKING UP ");say(from);say(" TO Z:\\");say(bk_to);say(" ... ESC STOPS IT.\n");
 bk=Backup{};bk_folder(unsigned(id),n,0);bk_to[n]=0;
 if(bk.stop)say("STOPPED. THE BACKUP IS INCOMPLETE. ");
 else say(bk.failed?"FINISHED, BUT NOT EVERYTHING WAS COPIED. ":"DONE. ");
 number(bk.files);say(" FILES (");number((bk.bytes+1023)/1024);say(" KB) IN ");number(bk.folders);say(" FOLDERS ARE NOW IN Z:\\");say(bk_to);say(".\n");
 if(bk.failed){number(bk.failed);say(" COULD NOT BE COPIED (LISTED ABOVE).\n");}
}
