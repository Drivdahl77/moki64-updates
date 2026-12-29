// Network console commands (0.20.0): PCI, IPCONFIG, PING, NSLOOKUP, FETCH, and the network
// line in Control Panel > About This PC. Included from kernel/net.inc; tests/net_shell.cpp
// runs these same commands on the host against Linux.

// ---- the PCI device list (filled by pci_scan in kernel/net.inc) ---------------------------------
struct PciDevice{uint8_t bus,dev,fn,cls,sub,progif;uint16_t vendor,device;};
PciDevice pci_devices[64];unsigned pci_count=0;
const PciDevice* nic_pci=nullptr;
const char* net_problem="NO SUPPORTED NETWORK CARD WAS FOUND.";
void pci_scan();
unsigned kbd_leds_try(uint8_t mask,unsigned* seen);void cmd_smb(int,char**);void cmd_ssh(int,char**);void cmd_dell();void cmd_lag(bool);void cmd_battery();void cmd_bright(const char*);void cmd_backup(int,char**);namespace gui{bool nb_command(int,char**);bool im_command(int,char**);}void cmd_hda(int);void cmd_hda_tone(bool,int);void cmd_hda_mic(bool);void hda_mic_level(int);void cmd_play(const char*,int);void cmd_usb();void wifi_start(bool);void wifi_drop();void wifi_autostart();bool wifi_store_save(const uint8_t*,unsigned);unsigned wifi_store_load(uint8_t*,unsigned);void wifi_forget();void cmd_aic(unsigned);void cmd_bt(unsigned);void usb_switch();void cmd_touchpad();void touchpad_status();void cmd_nicinfo();void cmd_wifi(int mode);void cmd_disks();void cmd_diskinfo();void cmd_partitions();
namespace mp3maker{void command(int,char**);}namespace masterer{void command(int,char**);}
const char wifi_key_file[]="/WIFI.KEY";
uint8_t rescue_wifi[128];unsigned rescue_wifi_n=0;                  // 0.110.0: while drive C is put back, the Wi-Fi key lives here
bool wifi_store_save(const uint8_t* b,unsigned n){
 if(rescue_boot()){if(n>sizeof rescue_wifi)return false;for(unsigned i=0;i<n;++i)rescue_wifi[i]=b[i];rescue_wifi_n=n;return true;}
 if(!filesystem.mounted)return false;
 int id=filesystem.resolve(wifi_key_file);
 if(id<0){if(!filesystem.create(wifi_key_file))return false;id=filesystem.resolve(wifi_key_file);}
 else filesystem.set_attr(unsigned(id),0,jfs::attr_system|jfs::attr_readonly);   // (0.46.0) it is a hidden system file with a spare copy
 const bool ok=id>=0&&filesystem.rewrite(unsigned(id),n,0,b,n);
 if(ok)filesystem.set_attr(unsigned(id),jfs::attr_hidden|jfs::attr_system,0);
 return ok;
}
unsigned wifi_store_load(uint8_t* b,unsigned max){
 if(rescue_boot()&&rescue_wifi_n){for(unsigned i=0;i<rescue_wifi_n&&i<max;++i)b[i]=rescue_wifi[i];return rescue_wifi_n;}
 if(!filesystem.mounted)return 0;
 const int id=filesystem.resolve(wifi_key_file);if(id<0)return 0;
 const unsigned sz=unsigned(filesystem.entries()[id].size);
 if(sz==0||sz>max||!filesystem.read_at(unsigned(id),0,b,sz))return 0;
 if(rescue_boot())wifi_store_save(b,sz);
 return sz;
}
void wifi_forget(){
 if(!filesystem.mounted||filesystem.resolve(wifi_key_file)<0){say("NO WI-FI NETWORK IS SAVED.\n");return;}
 {const int fid=filesystem.resolve(wifi_key_file);if(fid>=0)filesystem.set_attr(unsigned(fid),0,jfs::attr_system|jfs::attr_readonly);}
 if(filesystem.remove(wifi_key_file,false))say("THE SAVED WI-FI KEY IS ERASED. WI-FI NO LONGER STARTS BY ITSELF.\n");else storage_error();
}
const char* pci_class_name(uint8_t c,uint8_t s){
 switch(c){
  case 0x01:return s==0x01?"IDE storage":s==0x06?"SATA storage":s==0x08?"NVMe storage":"Storage";
  case 0x02:return s==0x00?"Ethernet network":"Network";
  case 0x03:return "Display";
  case 0x04:return s==0x03?"Audio":"Multimedia";
  case 0x05:return "Memory";
  case 0x06:return s==0x00?"Host bridge":s==0x01?"ISA bridge":s==0x04?"PCI bridge":"Bridge";
  case 0x07:return "Communication";
  case 0x08:return "System";
  case 0x0c:return s==0x03?"USB":s==0x05?"SMBus":"Serial bus";
  case 0x0d:return "Wireless";
  default:return "Other";
 }
}
const char* pci_vendor_name(uint16_t v){
 switch(v){case 0x8086:return "Intel";case 0x1234:return "QEMU";case 0x1b36:return "Red Hat";case 0x1af4:return "VirtIO";
  case 0x10ec:return "Realtek";case 0x14e4:return "Broadcom";case 0x1022:return "AMD";case 0x10de:return "NVIDIA";
  case 0x1002:return "AMD/ATI";case 0x15ad:return "VMware";case 0x80ee:return "VirtualBox";case 0x168c:return "Qualcomm Atheros";
  default:return "";}
}

// One line for Control Panel > About This PC.
void net_summary(char* out,unsigned cap){
 auto put=[&](const char* s){unsigned n=unsigned(jfs::length(out));while(*s&&n+1<cap)out[n++]=*s++;out[n]=0;};
 out[0]=0;
 if(!net::started){put("no supported network card");return;}
 if(!net::link_up()){put("cable not connected");return;}
 if(!net::has_address()){put("waiting for an address");return;}
 char t[16];net::ip_text(*netif_ip4_addr(&net::nif),t);put(t);put(" (Intel e1000)");
}

// ---- console commands ---------------------------------------------------------------------------
// Esc or Ctrl+C stops a network command.
bool net_cancel_key(){
 const char c=key();
 return c==27||(key_ctrl&&(c=='c'||c=='C'));
}
bool net_ready(){
 if(!net::started){say(net_problem);say("\nMOKI 64 WORKS WITH INTEL E1000 CARDS (QEMU: -nic user,model=e1000).\n");return false;}
 return true;
}
bool net_need_address(){
 if(!net_ready())return false;
 if(net::has_address())return true;
 say("WAITING FOR AN ADDRESS FROM THE NETWORK (DHCP)... ESC STOPS.\n");
 const int w=net::wait([]{return net::has_address();},8000,net_cancel_key);
 if(w==net::W_DONE)return true;
 say(w==net::W_CANCEL?"STOPPED.\n":net::link_up()?"NO ADDRESS YET. IS THERE A DHCP SERVER? TRY IPCONFIG /RENEW.\n":"THE NETWORK CABLE IS NOT CONNECTED.\n");
 return false;
}
// Looks a name up (or reads a dotted address). Prints the problem and returns false on failure.
bool net_resolve(const char* name,ip_addr_t& out){
 if(!net::lookup_start(name)){say("CANNOT LOOK UP ");say(name);say(". CHECK THE NAME AND IPCONFIG.\n");return false;}
 const int w=net::wait([]{return net::lookup_state.done;},6000,net_cancel_key);
 if(w!=net::W_DONE){net::lookup_abandon();say(w==net::W_CANCEL?"STOPPED.\n":"THE NAME SERVER DID NOT ANSWER.\n");return false;}
 if(!net::lookup_state.found){say("NO SUCH HOST: ");say(name);say("\n");return false;}
 out=net::lookup_state.addr;return true;
}
void say_ip(const ip4_addr_t& a){char t[16];net::ip_text(a,t);say(t);}
void hex_text(uint32_t v,unsigned digits,char* out){for(unsigned i=0;i<digits;++i)out[i]="0123456789ABCDEF"[(v>>(4*(digits-1-i)))&15];out[digits]=0;}

void cmd_pci(){
 if(!pci_count)pci_scan();
 say("BUS:DEV.FN  VENDOR:DEVICE  TYPE\n");
 for(unsigned i=0;i<pci_count;++i){
  const PciDevice& d=pci_devices[i];char t[8];
  hex_text(d.bus,2,t);say(t);say(":");hex_text(d.dev,2,t);say(t);say(".");hex_text(d.fn,1,t);say(t);say("     ");
  hex_text(d.vendor,4,t);say(t);say(":");hex_text(d.device,4,t);say(t);say("      ");
  say(pci_class_name(d.cls,d.sub));
  const char* v=pci_vendor_name(d.vendor);if(*v){say(" (");say(v);say(")");}
  if(e1000::supported(d.vendor,d.device)||rtl8168::supported(d.vendor,d.device))say(nic_pci==&d?" - IN USE":" - SUPPORTED");
  say("\n");
 }
 number(pci_count);say(pci_count==1?" DEVICE.\n":" DEVICES.\n");
}
void cmd_ipconfig(bool renew){
 if(!net_ready())return;
 if(renew){
  say("ASKING FOR A NEW ADDRESS... ESC STOPS.\n");net::renew();
  const int w=net::wait([]{return net::from_dhcp();},10000,net_cancel_key);
  if(w==net::W_CANCEL)say("STOPPED.\n");else if(w==net::W_TIMEOUT)say("NO ANSWER FROM A DHCP SERVER.\n");
 }
 char m[20];net::mac_text(net::drv.mac,m);
 say("NETWORK CARD . . : ");say(net::drv.name);say("\n");
 say("HARDWARE ADDRESS : ");say(m);say("\n");
 say("CABLE  . . . . . : ");say(net::link_up()?"CONNECTED\n":"NOT CONNECTED\n");
 if(!net::has_address()){say("IP ADDRESS . . . : NONE YET");say(net::link_up()?" (ASKING DHCP)\n":"\n");return;}
 say("IP ADDRESS . . . : ");say_ip(*netif_ip4_addr(&net::nif));say(net::from_dhcp()?" (DHCP)\n":"\n");
 say("SUBNET MASK  . . : ");say_ip(*netif_ip4_netmask(&net::nif));say("\n");
 say("GATEWAY  . . . . : ");say_ip(*netif_ip4_gw(&net::nif));say("\n");
 for(u8_t i=0;i<DNS_MAX_SERVERS;++i){const ip_addr_t* a=dns_getserver(i);if(!a||ip_addr_isany(a))continue;say(i?"                   ":"DNS SERVERS  . . : ");say_ip(*ip_2_ip4(a));say("\n");}
 say("FRAMES IN / OUT  : ");number(net::frames_in);say(" / ");number(net::frames_out);say("\n");
}
void cmd_ping(int argc,char** a){
 const char* host=nullptr;unsigned count=4;bool forever=false;
 for(int i=1;i<argc;++i){
  if(jfs::same(a[i],"-T")||jfs::same(a[i],"/T"))forever=true;
  else if((jfs::same(a[i],"-N")||jfs::same(a[i],"/N"))&&i+1<argc){
   unsigned v=0;const char* s=a[++i];bool ok=*s!=0;for(;*s;++s){if(*s<'0'||*s>'9'||v>100000){ok=false;break;}v=v*10+unsigned(*s-'0');}
   if(!ok||!v){say("USE PING [-N COUNT] [-T] HOST.\n");return;}count=v;
  }
  else if(!host)host=a[i];
  else{say("USE PING [-N COUNT] [-T] HOST.\n");return;}
 }
 if(!host){say("USE PING [-N COUNT] [-T] HOST. EXAMPLE: PING 10.0.2.2\n");return;}
 if(!net_need_address())return;
 ip_addr_t to;if(!net_resolve(host,to))return;
 char t[16];net::ip_text(*ip_2_ip4(&to),t);
 say("PINGING ");say(host);if(!jfs::same(host,t)){say(" [");say(t);say("]");}say(" WITH 32 BYTES OF DATA:\n");
 unsigned sent=0,got=0;uint32_t least=0xffffffffu,most=0,total=0;
 for(unsigned k=0;forever||k<count;++k){
  if(k){const uint32_t start=sys_now();if(net::wait([&]{return sys_now()-start>=1000;},2000,net_cancel_key)==net::W_CANCEL)break;}
  if(!net::ping_send(to)){say("COULD NOT SEND.\n");++sent;continue;}
  ++sent;
  const int w=net::wait([]{return net::ping_state.got;},3000,net_cancel_key);
  if(w==net::W_CANCEL)break;
  if(w==net::W_TIMEOUT){say("REQUEST TIMED OUT.\n");continue;}
  ++got;const uint32_t r=net::ping_state.rtt;total+=r;if(r<least)least=r;if(r>most)most=r;
  say("REPLY FROM ");say(t);say(": BYTES=");number(net::ping_state.bytes);say(r?" TIME=":" TIME<");number(r?r:1);say("MS TTL=");number(net::ping_state.ttl);say("\n");
 }
 say("\nPING STATISTICS FOR ");say(t);say(":\n    SENT = ");number(sent);say(", RECEIVED = ");number(got);say(", LOST = ");number(sent-got);
 say(" (");number(sent?(sent-got)*100/sent:0);say("% LOSS)\n");
 if(got){say("ROUND TRIP: MINIMUM = ");number(least);say("MS, MAXIMUM = ");number(most);say("MS, AVERAGE = ");number(total/got);say("MS\n");}
}
void cmd_nslookup(const char* name){
 if(!net_need_address())return;
 if(!net::dns_count()){say("NO NAME SERVER IS SET. TRY IPCONFIG /RENEW.\n");return;}
 const ip_addr_t* server=dns_getserver(0);
 say("SERVER:  ");say_ip(*ip_2_ip4(server));say("\n");
 ip_addr_t a;if(!net_resolve(name,a))return;
 say("NAME:    ");say(name);say("\nADDRESS: ");say_ip(*ip_2_ip4(&a));say("\n");
}
// FETCH URL [FILE]: an http:// page shown on screen, or saved to a file.
uint8_t fetch_buffer[4u<<20];
void say_body(const uint8_t* d,uint32_t n){
 char line[257];unsigned k=0;
 for(uint32_t i=0;i<n;++i){
  char c=char(d[i]);
  if(c=='\r')continue;
  if(c=='\t')c=' ';
  if(c!='\n'&&(uint8_t(c)<32||uint8_t(c)>126))c='.';
  line[k++]=c;
  if(c=='\n'||k==256){line[k]=0;say(line);k=0;if(pager.active&&pager.quit)return;}
 }
 if(k){line[k]=0;say(line);say("\n");}
}
uint16_t net_https_port();   // kernel/net.inc: run.sh's secure-page helper (0.25.0), 0 if none
void cmd_fetch(const char* address,const char* file){
 net::Url u;
 if(!net::parse_url(address,u)){say("THAT IS NOT A WEB ADDRESS. EXAMPLE: FETCH http://example.com/\n");return;}
 if(u.https&&!net_https_port()){say("SECURE (https://) PAGES NEED THE HELPER THAT bash run.sh STARTS.\n");return;}
 if(file&&filesystem.resolve(file)>=0&&!confirm("REPLACE THE EXISTING FILE?"))return;
 if(!net_need_address())return;
 for(int hop=0;hop<6;++hop){
  ip_addr_t to;
  if(u.https){to=net::computer();tls::last_error=0;say("CONNECTING SECURELY TO ");}   // through run.sh's helper, which looks the name up
  else{if(!net_resolve(u.host,to))return;say("CONNECTING TO ");}
  say(u.host);if(u.port!=(u.https?443:80)){say(":");number(u.port);}say("...\n");
  if(!net::http_start(to,u,fetch_buffer,sizeof fetch_buffer,u.https?net_https_port():0)){say("COULD NOT OPEN A CONNECTION.\n");return;}
  const int w=net::wait([]{return net::http.done||net::http.failed;},30000,net_cancel_key);
  if(w!=net::W_DONE){net::http_cancel();say(w==net::W_CANCEL?"STOPPED.\n":"THE SERVER STOPPED ANSWERING.\n");return;}
  if(net::http.failed){
   if(net::http.secure&&tls::last_error){say(tls::why(tls::last_error));say(".\n");return;}
   say(!net::http.connected?(net::http.error==ERR_RST?"THE SERVER REFUSED THE CONNECTION.\n":"COULD NOT CONNECT TO THE SERVER.\n"):"THE CONNECTION BROKE.\n");return;
  }
  net::Reply r;
  if(!net::parse_reply(fetch_buffer,net::http.len,r)){say("THE SERVER'S REPLY IS NOT HTTP.\n");return;}
  if((r.status==301||r.status==302||r.status==303||r.status==307||r.status==308)&&r.location[0]){
   say("MOVED TO ");say(r.location);say("\n");
   if(r.location[0]=='/'){jfs::copy(u.path,r.location,jfs::length(r.location)+1>sizeof u.path?sizeof u.path-1:jfs::length(r.location)+1);u.path[sizeof u.path-1]=0;continue;}
   net::Url next;if(!net::parse_url(r.location,next)){say("CANNOT FOLLOW THAT ADDRESS.\n");return;}
   if(next.https&&!net_https_port()){say("THE PAGE MOVED TO A SECURE (https://) ADDRESS; THAT NEEDS THE HELPER bash run.sh STARTS.\n");return;}
   u=next;continue;
  }
  say("HTTP ");number(unsigned(r.status));say(r.status==200?" OK, ":r.status==404?" NOT FOUND, ":", ");number(r.body_len);say(" BYTES");
  if(net::http.truncated)say(" (CUT AT 4 MB)");
  say("\n");
  if(file){
   int id=filesystem.resolve(file);
   if(id<0){if(!filesystem.create(file)){storage_error();return;}id=filesystem.resolve(file);}
   if(id<0||!filesystem.rewrite(unsigned(id),r.body_len,0,fetch_buffer+r.body,r.body_len)){storage_error();return;}
   say("SAVED TO ");say(file);say("\n");
  }else say_body(fetch_buffer+r.body,r.body_len);
  return;
 }
 say("TOO MANY REDIRECTS.\n");
}
// ---- UPDATE (0.66.88): is there a newer MOKI 64? UPDATE asks for the small list latest.txt on the public GitHub page: straight from
// GitHub over a secure connection (0.78.0), and when that does not work, by way of the Dell (the update helper). UPDATE GET also downloads what the list names, checks every
// piece (size and CRC-32), and saves it in C:\UPDATE. It never touches the boot partition: installing is a later step.
const char* const update_dell="192.168.1.217:8081";
uint8_t update_kernel[24u<<20];                       // the whole new kernel, put together from its pieces (BSS: not in the kernel file)
char update_list[4096];uint32_t update_list_len=0;
// Asks the Dell for one file; on success the answer's body is in fetch_buffer at `body`, `body_len` bytes.
bool update_fetch_dell(const char* file,uint32_t& body,uint32_t& body_len){
 char address[128]="http://";unsigned k=7;
 for(const char* p=update_dell;*p&&k<60;++p)address[k++]=*p;
 const char* mid="/update/";for(const char* p=mid;*p;++p)address[k++]=*p;
 for(const char* p=file;*p&&k<120;++p)address[k++]=*p;address[k]=0;
 net::Url u;ip_addr_t to;
 if(!net::parse_url(address,u)||!net::parse_ip(u.host,to)){say("INTERNAL ERROR: BAD UPDATE ADDRESS.\n");return false;}
 if(!net::http_start(to,u,fetch_buffer,sizeof fetch_buffer,0)){say("COULD NOT OPEN A CONNECTION TO THE DELL.\n");return false;}
 const int w=net::wait([]{return net::http.done||net::http.failed;},60000,net_cancel_key);
 if(w!=net::W_DONE){net::http_cancel();say(w==net::W_CANCEL?"STOPPED.\n":"THE DELL DID NOT ANSWER. IS IT ON, AND IS THE UPDATE HELPER RUNNING?\n");return false;}
 if(net::http.failed){say("COULD NOT REACH THE DELL. IS IT ON, AND IS THE UPDATE HELPER RUNNING?\n");return false;}
 if(net::http.truncated){say("THE FILE IS TOO BIG FOR ONE DOWNLOAD.\n");return false;}
 net::Reply r;
 if(!net::parse_reply(fetch_buffer,net::http.len,r)){say("THE DELL'S ANSWER IS NOT HTTP.\n");return false;}
 if(r.status==404){say("NOT ON GITHUB YET: ");say(file);say("\n");return false;}
 if(r.status==502){say("THE DELL COULD NOT REACH GITHUB. TRY AGAIN IN A MOMENT.\n");return false;}
 if(r.status!=200){say("THE DELL ANSWERED WITH AN ERROR (");number(unsigned(r.status));say("). START THE UPDATE HELPER ON THE DELL (moki-update-helper.py).\n");return false;}
 body=r.body;body_len=r.body_len;return true;
}
const char* const update_page="https://raw.githubusercontent.com/Drivdahl77/moki64-updates/main/";
// Straight from GitHub. What arrives is only believed when the certificate is right (kernel/tls.inc) and, later, the check number.
// 1: here it is; 0: it did not work, another way may; -1: no use trying another way (stopped with Esc, or the file is not there).
int update_fetch_github(const char* file,uint32_t& body,uint32_t& body_len){
 char address[192];unsigned k=0;for(const char* p=update_page;*p&&k<120;++p)address[k++]=*p;for(const char* p=file;*p&&k<190;++p)address[k++]=*p;address[k]=0;
 net::Url u;ip_addr_t none{};
 if(!net::parse_url(address,u)||!net::secure_ops.begin)return 0;
 if(!net::http_start(none,u,fetch_buffer,sizeof fetch_buffer,0))return 0;
 const int w=net::wait([]{return net::http.done||net::http.failed;},180000,net_cancel_key);
 if(w!=net::W_DONE){net::http_cancel();if(w==net::W_CANCEL){say("STOPPED.\n");return -1;}return 0;}
 if(net::http.failed)return 0;
 if(net::http.truncated){say("THE FILE IS TOO BIG FOR ONE DOWNLOAD.\n");return -1;}
 net::Reply r;if(!net::parse_reply(fetch_buffer,net::http.len,r))return 0;
 if(r.status==404){say("NOT ON GITHUB YET: ");say(file);say("\n");return -1;}
 if(r.status!=200){say("GITHUB ANSWERED WITH AN ERROR (");number(unsigned(r.status));say(").\n");return 0;}
 body=r.body;body_len=r.body_len;return 1;
}
bool update_direct=true;                              // false once GitHub could not be reached: the rest of this update comes by way of the Dell
bool update_fetch(const char* file,uint32_t& body,uint32_t& body_len){
 if(update_direct){
  const int r=update_fetch_github(file,body,body_len);if(r)return r>0;
  say("COULD NOT FETCH FROM GITHUB DIRECTLY. TRYING THE DELL...\n");update_direct=false;
 }
 return update_fetch_dell(file,body,body_len);
}
// Saves bytes into a file on C:, replacing any old copy.
bool update_save(const char* path,const uint8_t* data,uint32_t len){
 int id=filesystem.resolve(path);
 if(id<0){if(!filesystem.create(path)){storage_error();return false;}id=filesystem.resolve(path);}
 if(id<0||!filesystem.rewrite(unsigned(id),len,0,data,len)){storage_error();return false;}
 return true;
}
void update_path(char* out,unsigned cap,const char* name){
 const char* base="C:\\UPDATE\\";unsigned k=0;
 for(const char* p=base;*p&&k+1<cap;++p)out[k++]=*p;
 for(const char* p=name;*p&&k+1<cap;++p)out[k++]=*p;out[k]=0;
}
// True when a newer version was downloaded, checked and saved. all: UPDATE ALL says the rest itself.
bool cmd_update(bool get,bool all=false){
 if(!net_need_address())return false;
 update_direct=true;say("ASKING GITHUB FOR THE NEWEST VERSION...\n");
 uint32_t body,len;
 if(!update_fetch("latest.txt",body,len)){return false;}
 if(!len||len>=sizeof update_list){say("THE UPDATE LIST IS EMPTY OR TOO BIG.\n");return false;}
 for(uint32_t i=0;i<len;++i)update_list[i]=char(fetch_buffer[body+i]);
 update_list[len]=0;update_list_len=len;
 static upd::Manifest m;const char* why;
 if(!upd::parse(update_list,len,m,why)){say(why);say("\n");return false;}
 const uint32_t newest=upd::version_key(m.version),mine=upd::version_key(MOKI_VERSION);
 say("NEWEST VERSION: ");say(m.version);say("   THIS COMPUTER: ");say(MOKI_VERSION);say("\n");
 if(newest<=mine){say(newest==mine?"YOU HAVE THE NEWEST VERSION.\n":"THIS COMPUTER IS NEWER THAN THE UPDATE PAGE.\n");return false;}
 if(!m.count){say("A NEWER VERSION IS LISTED, BUT IT HAS NO FILES YET.\n");return false;}
 if(!get){say("A NEWER VERSION IS AVAILABLE. TYPE UPDATE ALL TO GET IT AND INSTALL IT.\n");return false;}
 // download each piece and check it before anything is saved
 filesystem.create("C:\\UPDATE",true);          // fine if it already exists
 bool have_kernel=false;
 for(unsigned i=0;i<m.count;++i){
  const upd::Item& it=m.item[i];
  if(it.kernel){
   if(it.size>sizeof update_kernel){say("THE NEW KERNEL IS BIGGER THAN THIS MOKI CAN HOLD.\n");return false;}
   uint32_t have=0;
   for(unsigned k=0;k<it.pieces;++k){
    say("DOWNLOADING THE KERNEL, PIECE ");number(k+1);say(" OF ");number(it.pieces);say("...\n");
    uint32_t b,l;
    if(!update_fetch(it.piece[k],b,l))return false;
    if(l>it.size-have){say("A KERNEL PIECE IS BIGGER THAN THE LIST SAYS. NOTHING WAS SAVED.\n");return false;}
    for(uint32_t j=0;j<l;++j)update_kernel[have+j]=fetch_buffer[b+j];
    have+=l;
   }
   if(have!=it.size){say("THE KERNEL PIECES DO NOT ADD UP TO THE SIZE IN THE LIST. NOTHING WAS SAVED.\n");return false;}
   if(parts::crc32(update_kernel,it.size)!=it.crc){say("THE DOWNLOADED KERNEL IS DAMAGED (CHECK NUMBER DOES NOT MATCH). NOTHING WAS SAVED. TRY AGAIN.\n");return false;}
   if(it.size<64||update_kernel[0]!=0x7f||update_kernel[1]!='E'||update_kernel[2]!='L'||update_kernel[3]!='F'){say("THE DOWNLOADED KERNEL IS NOT AN ELF PROGRAM. NOTHING WAS SAVED.\n");return false;}
   say("KERNEL CHECKED: ");number(it.size);say(" BYTES, CHECK NUMBER MATCHES.\n");
   have_kernel=true;
  }else{
   say("DOWNLOADING ");say(it.name);say("...\n");
   uint32_t b,l;
   if(!update_fetch(it.piece[0],b,l))return false;
   if(l!=it.size||parts::crc32(fetch_buffer+b,l)!=it.crc){say(it.name);say(" IS DAMAGED OR THE WRONG SIZE. NOTHING MORE WAS SAVED. TRY AGAIN.\n");return false;}
   if(l<4||fetch_buffer[b]!=0x7f||fetch_buffer[b+1]!='E'||fetch_buffer[b+2]!='L'||fetch_buffer[b+3]!='F'){say(it.name);say(" IS NOT AN ELF PROGRAM.\n");return false;}
   char path[64];update_path(path,sizeof path,it.name);
   if(!update_save(path,fetch_buffer+b,l))return false;
   say(it.name);say(" CHECKED AND SAVED IN C:\\UPDATE.\n");
  }
 }
 if(have_kernel){
  for(unsigned i=0;i<m.count;++i)if(m.item[i].kernel){
   if(!update_save("C:\\UPDATE\\KERNEL.NEW",update_kernel,m.item[i].size))return false;
   say("KERNEL SAVED AS C:\\UPDATE\\KERNEL.NEW.\n");break;
  }
 }
 if(!update_save("C:\\UPDATE\\LIST.TXT",reinterpret_cast<const uint8_t*>(update_list),update_list_len))return false;
 if(all)return true;
 say("DONE. VERSION ");say(m.version);say(" IS DOWNLOADED AND CHECKED IN C:\\UPDATE. NOTHING ELSE WAS CHANGED.\n");
 say("TYPE UPDATE INSTALL TO PUT THE PROGRAMS IN PLACE");if(have_kernel)say(" (UPDATE KERNEL FIRST FOR THE NEW KERNEL)");say(".\n");
 return true;
}
// Reads a file on C: into `buf` (at most `cap` bytes).
bool update_read(const char* path,uint8_t* buf,uint32_t cap,uint32_t& len){
 if(!filesystem.mounted)return false;
 const int id=filesystem.resolve(path);if(id<0||filesystem.entries()[id].kind!=1)return false;
 const uint64_t n=filesystem.entries()[id].size;if(n==0||n>cap)return false;
 for(uint64_t at=0;at<n;){const unsigned c=unsigned(n-at<4096?n-at:4096);if(!filesystem.read_at(unsigned(id),at,buf+at,c))return false;at+=c;}
 len=uint32_t(n);return true;
}
// UPDATE INSTALL (0.66.89): puts the programs that UPDATE GET saved into C:\APPS. The old copy of each is kept in
// C:\UPDATE\OLD. The kernel is NOT installed by this step (it needs its own, more careful release).
// after_kernel: UPDATE ALL has just installed the new kernel, so the programs may need that one.
bool cmd_update_install(bool after_kernel=false){
 uint32_t len;
 if(!update_read("C:\\UPDATE\\LIST.TXT",update_kernel,sizeof update_list-1,len)){say("NOTHING TO INSTALL. TYPE UPDATE GET FIRST.\n");return false;}
 for(uint32_t i=0;i<len;++i)update_list[i]=char(update_kernel[i]);
 update_list[len]=0;
 static upd::Manifest m;const char* why;
 if(!upd::parse(update_list,len,m,why)){say(why);say("\n");return false;}
 if(upd::version_key(m.version)<=upd::version_key(MOKI_VERSION)){say("THE SAVED UPDATE (");say(m.version);say(") IS NOT NEWER THAN THIS MOKI (");say(MOKI_VERSION);say("). NOTHING TO INSTALL.\n");return false;}
 if(m.needs[0]&&upd::version_key(m.needs)>upd::version_key(after_kernel?m.version:MOKI_VERSION)){
  say("THESE PROGRAMS NEED MOKI ");say(m.needs);say(" OR NEWER, AND THIS IS ");say(MOKI_VERSION);say(". NOTHING WAS INSTALLED.\n");return false;}
 // check everything first, then copy
 unsigned programs=0;
 for(unsigned i=0;i<m.count;++i){
  const upd::Item& it=m.item[i];if(it.kernel)continue;
  char src[64];update_path(src,sizeof src,it.name);
  uint32_t l;
  if(it.size>sizeof fetch_buffer||!update_read(src,update_kernel,sizeof update_kernel,l)||l!=it.size||parts::crc32(update_kernel,l)!=it.crc){
   say(it.name);say(" IN C:\\UPDATE IS MISSING OR DAMAGED. NOTHING WAS INSTALLED. TYPE UPDATE GET AGAIN.\n");return false;}
  ++programs;
 }
 if(!programs){say("THE UPDATE HAS NO PROGRAMS IN IT.\n");}
 filesystem.create("C:\\UPDATE\\OLD",true);
 filesystem.create("C:\\APPS",true);
 for(unsigned i=0;i<m.count;++i){
  const upd::Item& it=m.item[i];if(it.kernel)continue;
  char dst[64]="C:\\APPS\\";unsigned k=8;for(const char* p=it.name;*p&&k+1<sizeof dst;++p)dst[k++]=*p;dst[k]=0;
  uint32_t l;
  if(update_read(dst,update_kernel,sizeof update_kernel,l)){     // keep the old copy
   char old[64]="C:\\UPDATE\\OLD\\";unsigned j=14;for(const char* p=it.name;*p&&j+1<sizeof old;++p)old[j++]=*p;old[j]=0;
   if(!update_save(old,update_kernel,l)){say("COULD NOT KEEP THE OLD ");say(it.name);say(". NOTHING MORE WAS CHANGED.\n");return false;}
  }
  char src[64];update_path(src,sizeof src,it.name);
  if(!update_read(src,update_kernel,sizeof update_kernel,l)||!update_save(dst,update_kernel,l)){say("COULD NOT WRITE ");say(dst);say(".\n");return false;}
  uint32_t back;                                               // read it back and check it
  if(!update_read(dst,update_kernel,sizeof update_kernel,back)||back!=it.size||parts::crc32(update_kernel,back)!=it.crc){
   say(it.name);say(" WAS WRITTEN BUT DID NOT READ BACK CORRECTLY. THE OLD COPY IS IN C:\\UPDATE\\OLD.\n");return false;}
  say(it.name);say(" INSTALLED.\n");
 }
 if(after_kernel){say("THE PROGRAMS ARE IN PLACE. THE OLD ONES ARE KEPT IN C:\\UPDATE\\OLD.\n");return true;}
 bool kernel=false;for(unsigned i=0;i<m.count;++i)if(m.item[i].kernel)kernel=true;
 say("DONE. RESTART TO USE THE NEW PROGRAMS. THE OLD ONES ARE KEPT IN C:\\UPDATE\\OLD.\n");
 if(kernel)say("(THE NEW KERNEL IS NOT INSTALLED BY THIS STEP. USE UPDATE KERNEL.)\n");
 return true;
}
// UPDATE KERNEL (0.66.90): puts the kernel that UPDATE GET saved on the boot partition. Only \moki64\kernel.elf is
// replaced; the kernel that works now is first copied to \moki64\kernel.old. See include/espupdate.hpp.
uint8_t update_scratch[24u<<20];
// 0.83.1: did the boot menu's "previous version" (kernel.old) start this computer?
bool started_from_old(){
 if(!file_req.response||!file_req.response->kernel_file||!file_req.response->kernel_file->path)return false;
 const char* p=file_req.response->kernel_file->path;const size_t n=jfs::length(p);
 return n>=10&&jfs::same(p+n-10,"KERNEL.OLD");
}
bool cmd_update_kernel(bool all=false){
 uint32_t len;
 if(!update_read("C:\\UPDATE\\LIST.TXT",update_kernel,sizeof update_list-1,len)){say("NOTHING TO INSTALL. TYPE UPDATE GET FIRST.\n");return false;}
 for(uint32_t i=0;i<len;++i)update_list[i]=char(update_kernel[i]);
 update_list[len]=0;
 static upd::Manifest m;const char* why;
 if(!upd::parse(update_list,len,m,why)){say(why);say("\n");return false;}
 if(upd::version_key(m.version)<=upd::version_key(MOKI_VERSION)){say("THE SAVED UPDATE (");say(m.version);say(") IS NOT NEWER THAN THIS MOKI (");say(MOKI_VERSION);say("). NOTHING TO INSTALL.\n");return false;}
 const upd::Item* k=nullptr;for(unsigned i=0;i<m.count;++i)if(m.item[i].kernel)k=&m.item[i];
 if(!k){say("THE SAVED UPDATE HAS NO NEW KERNEL.\n");return false;}
 uint32_t got=0;
 if(!update_read("C:\\UPDATE\\KERNEL.NEW",update_kernel,sizeof update_kernel,got)||got!=k->size||parts::crc32(update_kernel,got)!=k->crc){
  say("C:\\UPDATE\\KERNEL.NEW IS MISSING OR DAMAGED. TYPE UPDATE GET AGAIN. NOTHING WAS CHANGED.\n");return false;}
 if(!ahci_esp_find()){say(ahci_why());say(" NOTHING WAS CHANGED.\n");return false;}
 say("THIS REPLACES THE KERNEL ON THE BOOT PARTITION WITH VERSION ");say(m.version);say(".\n");
 say(started_from_old()?"YOU STARTED THE PREVIOUS VERSION, SO THAT ONE STAYS AS THE PREVIOUS VERSION. NOTHING ELSE ON THE DRIVE IS TOUCHED.\n":"THE KERNEL THAT WORKS NOW IS KEPT AS kernel.old. NOTHING ELSE ON THE DRIVE IS TOUCHED.\n");
 if(!all&&!confirm("INSTALL THE NEW KERNEL?"))return false;
 static fat32::Fs esp;
 esp.stamp=fat_stamp;
 const char* w="";bool ok=false;
 ahci_esp_window(true);
 if(!esp.mount(esp_device()))w="COULD NOT OPEN THE BOOT PARTITION AS FAT32.";
 else ok=espu::install(esp,update_kernel,got,k->crc,update_scratch,sizeof update_scratch,w,started_from_old());
 ahci_esp_window(false);          // always back to the MOKI64 partition only
 const bool ran=true;
 if(all){if(!ok){say(w);say("\n");}return ok;}
 if(ok&&ran){say("DONE. THE NEW KERNEL IS INSTALLED. RESTART TO USE IT, THEN TYPE UPDATE INSTALL FOR THE PROGRAMS.\n");
  say("IF IT EVER WILL NOT START, CHOOSE THE PREVIOUS VERSION IN THE BOOT MENU.\n");}
 else{say(w);say("\n");}
 return ok;
}
// UPDATE ALL (0.78.0): the whole thing in one go. It downloads and checks everything first, asks once, puts the kernel in place (the one
// that works now stays as the previous version in the boot menu), then the programs, and restarts.
void save_and_restart();
void cmd_update_all(){
 if(!cmd_update(true,true))return;                    // nothing new, or it did not all arrive
 static upd::Manifest m;const char* why;
 if(!upd::parse(update_list,update_list_len,m,why)){say(why);say("\n");return;}
 bool kernel=false;unsigned programs=0;for(unsigned i=0;i<m.count;++i){if(m.item[i].kernel)kernel=true;else ++programs;}
 if(kernel&&!ahci_esp_find()){say(ahci_why());say(" UPDATE ALL STOPPED. NOTHING WAS CHANGED.\n");return;}
 if(!kernel&&m.needs[0]&&upd::version_key(m.needs)>upd::version_key(MOKI_VERSION)){say("THESE PROGRAMS NEED MOKI ");say(m.needs);say(" OR NEWER. NOTHING WAS CHANGED.\n");return;}
 say("VERSION ");say(m.version);say(" IS DOWNLOADED AND CHECKED. THE OLD VERSION IS KEPT.\nSAVE YOUR WORK IN OTHER WINDOWS FIRST: THIS RESTARTS THE COMPUTER.\n");
 if(!confirm("INSTALL IT AND RESTART?"))return;
 if(kernel&&!cmd_update_kernel(true)){say("UPDATE ALL STOPPED. NOTHING MORE WAS CHANGED.\n");return;}
 if(programs&&!cmd_update_install(kernel)){say(kernel?"THE KERNEL IS INSTALLED BUT THE PROGRAMS ARE NOT. RESTART, THEN TYPE UPDATE INSTALL.\n":"UPDATE ALL STOPPED.\n");return;}
 save_and_restart();
}
// SPEED ADDRESS: time a download and report how fast the network moved it (0.66.68).
namespace usbx{uint64_t aic_counter(unsigned which);}
void cmd_speed(const char* address){
 net::Url u;
 if(!net::parse_url(address,u)||u.https){say("USE SPEED http://ADDRESS-OF-A-BIG-FILE. EXAMPLE: SPEED http://192.168.1.10/big.bin\n");return;}
 if(!net_need_address())return;
 ip_addr_t to;
 if(!net_resolve(u.host,to))return;
 say("DOWNLOADING FROM ");say(u.host);say("...\n");
 const uint64_t rx0=usbx::aic_counter(0),dr0=usbx::aic_counter(1),tx0=usbx::aic_counter(2),tf0=usbx::aic_counter(3);
 const uint32_t t0=sys_now();
 if(!net::http_start(to,u,fetch_buffer,sizeof fetch_buffer,0)){say("COULD NOT OPEN A CONNECTION.\n");return;}
 const int w=net::wait([]{return net::http.done||net::http.failed||net::http.total>=(8u<<20);},60000,net_cancel_key);
 const uint64_t ms=(sys_now()-t0)?(sys_now()-t0):1;
 const uint64_t bytes=net::http.total;
 if(net::http.failed){say("THE CONNECTION FAILED.\n");return;}
 if(w==net::W_CANCEL){net::http_cancel();say("STOPPED.\n");return;}
 if(w!=net::W_DONE){net::http_cancel();say("THE SERVER STOPPED ANSWERING.\n");return;}
 if(!net::http.done)net::http_cancel();   // 8 MB is enough of a sample
 say("GOT ");number(unsigned(bytes));say(" BYTES IN ");number(unsigned(ms));say(" MS = ");
 number(unsigned(bytes/ms));say(" KB/S (");number(unsigned(bytes*8/ms/1000));say(" MBIT/S)");
 say("\n");
 say("FRAMES RECEIVED ");number(unsigned(usbx::aic_counter(0)-rx0));say(", DROPPED ");number(unsigned(usbx::aic_counter(1)-dr0));
 say(". SENT ");number(unsigned(usbx::aic_counter(2)-tx0));say(", FAILED ");number(unsigned(usbx::aic_counter(3)-tf0));say(".\n");
 say("SEND THESE NUMBERS TO CLAUDE. IT STOPS AFTER 8 MB. A BIG FILE GIVES THE BEST READING.\n");
}
// ---- PRINTER (0.33.0): ask a network printer what it can do -------------------------------------
uint8_t printer_req[1024],printer_reply[16384];
void cmd_printer(const char* address){
 ip4_addr_t ip;
 if(!ip4addr_aton(address,&ip)){say("USE PRINTER ADDRESS. EXAMPLE: PRINTER 192.168.1.114\n");return;}
 if(!net_need_address())return;
 char uri[64]="ipp://";unsigned u=6;for(unsigned i=0;address[i]&&u<40;++i)uri[u++]=address[i];
 const char* tail="/ipp/print";for(unsigned i=0;tail[i];++i)uri[u++]=tail[i];uri[u]=0;
 static uint8_t body[512];printdoc::Buf ipp{body,sizeof body};
 printdoc::ipp_begin(ipp,0x000b,1);                                    // Get-Printer-Attributes
 printdoc::ipp_attr(ipp,0x45,"printer-uri",uri);
 printdoc::ipp_attr(ipp,0x44,"requested-attributes","document-format-supported");
 const char* more[]={"printer-make-and-model","printer-state","printer-is-accepting-jobs"};
 for(const char* m:more){unsigned l=0;while(m[l])++l;ipp.ch(char(0x44));ipp.u16(0);ipp.u16(l);ipp.put(m);}
 printdoc::ipp_end(ipp);
 printdoc::Buf head{printer_req,512};printdoc::http_head(head,"/ipp/print",ipp.n);
 if(ipp.full||head.full){say("INTERNAL ERROR.\n");return;}
 for(uint32_t i=0;i<ipp.n;++i)printer_req[head.n+i]=body[i];
 say("ASKING THE PRINTER AT ");say(address);say("...\n");
 ip_addr_t to;ip_addr_copy_from_ip4(to,ip);
 if(!net::http_send(to,631,printer_req,head.n+ipp.n,printer_reply,sizeof printer_reply)){say("COULD NOT OPEN A CONNECTION.\n");return;}
 const int w=net::wait([]{return net::http.done||net::http.failed;},15000,net_cancel_key);
 if(w!=net::W_DONE){net::http_cancel();say(w==net::W_CANCEL?"STOPPED.\n":"THE PRINTER DID NOT ANSWER.\n");return;}
 if(net::http.failed){say(!net::http.connected?"COULD NOT CONNECT TO THE PRINTER.\n":"THE CONNECTION BROKE.\n");return;}
 net::Reply r;
 if(!net::parse_reply(printer_reply,net::http.len,r)){say("THE PRINTER'S ANSWER IS NOT HTTP.\n");return;}
 say("HTTP ");number(unsigned(r.status));say("\n");
 if(r.status!=200)return;
 const uint8_t* b=printer_reply+r.body;const uint32_t n=r.body_len;
 const uint16_t st=printdoc::ipp_status(b,n);
 say("IPP STATUS 0x");{char t[8];hex_text(st,4,t);say(t);}say("\n");
 // list every value of the attributes asked for (extra values carry an empty name)
 uint32_t i=8;char cur[48]="";
 while(i<n){
  const uint8_t tag=b[i++];
  if(tag==0x03)break;
  if(tag<0x10)continue;
  if(i+2>n)break;
  const uint32_t nl=uint32_t(b[i]<<8|b[i+1]);i+=2;
  if(i+nl+2>n)break;
  if(nl){unsigned k=0;for(;k<nl&&k+1<sizeof cur;++k)cur[k]=char(b[i+k]);cur[k]=0;}
  i+=nl;
  const uint32_t vl=uint32_t(b[i]<<8|b[i+1]);i+=2;
  if(i+vl>n)break;
  if(jfs::same(cur,"document-format-supported")||jfs::same(cur,"printer-make-and-model")){
   if(nl)say(jfs::same(cur,"document-format-supported")?"CAN PRINT: ":"PRINTER: ");else say("           ");
   for(uint32_t k=0;k<vl&&k<60;++k){char c[2]={char(b[i+k]),0};say(c);}say("\n");
  }else if(jfs::same(cur,"printer-state")&&vl==4){say("STATE: ");number(b[i+3]);say(b[i+3]==3?" (IDLE)\n":b[i+3]==4?" (PRINTING)\n":" (STOPPED)\n");}
  else if(jfs::same(cur,"printer-is-accepting-jobs")&&vl==1){say("ACCEPTING JOBS: ");say(b[i]?"YES\n":"NO\n");}
  i+=vl;
 }
 if(st<0x100){
  // remember it: Wordsmith and Bookkeeper print straight to this printer from now on
  const char* file="C:\\SYSTEM\\PRINTER.CFG";
  char t[32];unsigned l=0;for(;address[l]&&l<20;++l)t[l]=address[l];t[l++]='\n';
  int id=filesystem.resolve(file);
  if(id<0){if(!filesystem.create(file)){storage_error();return;}id=filesystem.resolve(file);}
  if(id<0||!filesystem.rewrite(unsigned(id),l,0,reinterpret_cast<const uint8_t*>(t),l)){storage_error();return;}
  say("SAVED. WORDSMITH AND BOOKKEEPER NOW PRINT STRAIGHT TO THIS PRINTER.\n");
 }
}
// ---- NETSCAN (0.22.0): the devices on the home network ------------------------------------------
bool net_home_lan(char* out,unsigned cap);      // kernel/net.inc: what run.sh passed in, if anything
scan::Scanner netscan;
uint8_t netscan_buffer[64u*1024];
uint32_t net_own_ip(){return net::has_address()?lwip_ntohl(netif_ip4_addr(&net::nif)->addr):0;}
// Which network to scan when none is given: the one run.sh passed in, else MOKI's own
// network (on a real computer), else "" (the scanner looks for a home router).
void net_default_lan(char* out,unsigned cap){
 out[0]=0;
 if(net_home_lan(out,cap))return;
 const uint32_t ip=net_own_ip();
 if(ip&&(ip>>8)!=0x0a0002){                    // not QEMU's private 10.0.2.x network
  scan::ip_text(ip,out);unsigned n=0;while(out[n])++n;
  const uint32_t mask=lwip_ntohl(netif_ip4_netmask(&net::nif)->addr);int p=0;for(uint32_t m=mask;m&0x80000000u;m<<=1)++p;
  if(n+4<cap){out[n++]='/';if(p>=10)out[n++]=char('0'+p/10);out[n++]=char('0'+p%10);out[n]=0;}
 }
}
void say_services(const scan::Host& h){
 bool first=true;
 for(int i=0;i<scan::port_count;++i)if(h.open&(1u<<i)){say(first?"":", ");say(scan::ports[i].name);first=false;}
 if(first)say(h.pinged?"answers pings":"");
}
void cmd_netscan(const char* given){
 if(!net_need_address())return;
 char lan[40];
 if(given){uint32_t ip;int p;if(!scan::parse_net(given,ip,p)){say("USE NETSCAN [ADDRESS/BITS]. EXAMPLE: NETSCAN 192.168.1.0/24\n");return;}jfs::copy(lan,given,jfs::length(given)+1>sizeof lan?sizeof lan-1:jfs::length(given)+1);lan[sizeof lan-1]=0;}
 else net_default_lan(lan,sizeof lan);
 if(!netscan.start(lan,net_own_ip(),netscan_buffer,sizeof netscan_buffer)){say("COULD NOT START THE SCAN.\n");return;}
 if(lan[0]){say("SCANNING YOUR HOME NETWORK ");char t[16];scan::ip_text(netscan.net_base,t);say(t);say("/");number(unsigned(netscan.prefix));say(" (");number(unsigned(netscan.count));say(" ADDRESSES). ESC STOPS.\n");}
 else say("LOOKING FOR YOUR HOME NETWORK... ESC STOPS.\n");
 scan::Phase shown=scan::P_IDLE;
 static const char* steps[]={"","LOOKING FOR A HOME ROUTER...","PINGING EVERY ADDRESS...","KNOCKING ON DEVICES THAT DID NOT ANSWER...","CHECKING WHAT EACH DEVICE OFFERS...","ASKING FOR NAMES...","READING WEB PAGES...",""};
 // each step once; after the knocking, only "knocking" is new
 const int w=net::wait([&]{netscan.tick(true);if(netscan.phase!=shown){shown=netscan.phase;if(steps[shown][0]&&(!netscan.knocked||shown==scan::P_KNOCK)){say(steps[shown]);say("\n");}}return !netscan.running();},180000,net_cancel_key);
 if(w!=net::W_DONE){netscan.stop();say(w==net::W_CANCEL?"STOPPED. ":"TOOK TOO LONG. ");}
 if(netscan.status[0]&&!netscan.found()){say(netscan.status);say("\n");}
 const int n=netscan.found();
 say("\n");number(unsigned(n));say(n==1?" DEVICE FOUND":" DEVICES FOUND");
 if(n){char t[16];scan::ip_text(netscan.net_base,t);say(" ON ");say(t);say("/");number(unsigned(netscan.prefix));}
 say(" IN ");number(netscan.took/1000);say(netscan.took/1000==1?" SECOND":" SECONDS");
 say(":\n");
 if(!n){say("NOTHING ANSWERED. IN QEMU, DEVICES ARE REACHED THROUGH THIS COMPUTER; SEE HELP NETSCAN.\n");return;}
 say("ADDRESS          WHAT IT IS              NAME\n");
 for(int i=0;i<netscan.count;++i){
  const scan::Host& h=netscan.hosts[i];if(!h.alive)continue;
  char t[16];scan::ip_text(h.ip,t);say(t);for(unsigned k=unsigned(jfs::length(t));k<17;++k)say(" ");
  const char* kind=scan::kind_name(h.kind);say(kind);for(unsigned k=unsigned(jfs::length(kind));k<24;++k)say(" ");
  const char* label=scan::Scanner::label(h);say(label);say("\n");
  if(h.title[0]&&label!=h.title){say("                 ");say(h.title);say("\n");}
  say("                 ");say_services(h);say("\n");
  if(pager.active&&pager.quit)return;
 }
}
bool net_command(int argc,char** a){
 const char* c=a[0];
 if(jfs::same(c,"PCI")){if(argc!=1)say("USE PCI.\n");else cmd_pci();return true;}
 if(jfs::same(c,"PARTITIONS")||jfs::same(c,"PARTS")){if(argc!=1)say("USE PARTITIONS.\n");else cmd_partitions();return true;}
 if((jfs::same(c,"HDA")||jfs::same(c,"SOUND"))&&argc>=2&&jfs::same(a[1],"MIC")){   // 0.91.0
  if(argc==4&&jfs::same(a[2],"LEVEL")){unsigned v=0;const char* p=a[3];for(;*p>='0'&&*p<='9'&&v<100;++p)v=v*10+unsigned(*p-'0');if(*p||p==a[3]||v>50){say("USE HDA MIC LEVEL WITH A NUMBER FROM 0 TO 50 (20 AT THE START).\n");return true;}hda_mic_level(int(v));say("MICROPHONES ARE NOW MADE ");number(v);say(" DB LOUDER, IN MOKI STUDIO TOO, UNTIL MOKI 64 IS RESTARTED.\n");}
  else if(argc==2||(argc==3&&jfs::same(a[2],"JACK")))cmd_hda_mic(argc==3);
  else say("USE HDA MIC (THE BUILT-IN MICROPHONE), HDA MIC JACK (ONE THAT IS PLUGGED IN) OR HDA MIC LEVEL 20.\n");
  return true;}
 if(jfs::same(c,"HDA")||jfs::same(c,"SOUND")){
  bool bad=argc>4||(argc>=3&&!jfs::same(a[1],"TONE"));bool hp=false;int side=0;
  for(int i=2;!bad&&i<argc;++i){if(jfs::same(a[i],"HP"))hp=true;else if(jfs::same(a[i],"L"))side=1;else if(jfs::same(a[i],"R"))side=2;else bad=true;}
  if(bad)say("USE HDA, HDA MIC, HDA TONE, HDA TONE HP, HDA TONE L OR HDA TONE R (L = LEFT EAR ONLY, R = RIGHT). USE HDA 1 FOR THE FIRST CONTROLLER, HDA 2 FOR THE SECOND.\n");
  else if(argc>=2&&jfs::same(a[1],"TONE"))cmd_hda_tone(hp,side);else cmd_hda(argc==2?a[1][0]-'0':0);
  return true;}
 if(jfs::same(c,"MASTER")){masterer::command(argc,a);return true;}
 if(jfs::same(c,"MP3")){mp3maker::command(argc,a);return true;}
 if(jfs::same(c,"PLAY")){if(argc<2||argc>3||(argc==3&&!jfs::same(a[2],"HP")&&!jfs::same(a[2],"SPEAKER")))say("USE PLAY FILE.WAV, OR PLAY FILE.WAV HP OR SPEAKER. EXAMPLE: PLAY Z:\\MUSIC\\SONG.WAV\n");else cmd_play(a[1],argc==3?(jfs::same(a[2],"HP")?2:1):0);return true;}
 if(jfs::same(c,"DISKINFO")){if(argc!=1)say("USE DISKINFO.\n");else cmd_diskinfo();return true;}
 if(jfs::same(c,"DISKS")){if(argc!=1)say("USE DISKS.\n");else cmd_disks();return true;}
 if(jfs::same(c,"TOUCHPAD")){if(argc==1)cmd_touchpad();else if(argc==2&&jfs::same(a[1],"STATUS"))touchpad_status();else say("USE TOUCHPAD OR TOUCHPAD STATUS.\n");return true;}
 if(jfs::same(c,"LEDS")){
  if(argc!=2||(!jfs::same(a[1],"ON")&&!jfs::same(a[1],"OFF"))){say("USE LEDS ON OR LEDS OFF. IT SETS THE CAPS LOCK LIGHT AND SAYS WHAT THE KEYBOARD ANSWERED.\n");return true;}
  unsigned seen=0;const unsigned r=kbd_leds_try(jfs::same(a[1],"ON")?4:0,&seen);
  say(r==0?"THE KEYBOARD ACCEPTED THE LIGHT COMMAND.":r==1?"THE KEYBOARD CONTROLLER DID NOT TAKE THE COMMAND.":r==2?"THE KEYBOARD DID NOT ANSWER THE LIGHT COMMAND.":"THE KEYBOARD DID NOT ANSWER THE LIGHT PATTERN.");
  say(" LAST BYTE FROM THE KEYBOARD: ");number(seen);say("\n");return true;}
 if(jfs::same(c,"AIC")){if(argc==1)cmd_aic(0);else if(argc==2&&jfs::same(a[1],"WAKE"))cmd_aic(1);else if(argc==2&&jfs::same(a[1],"SCAN"))cmd_aic(2);else if(argc==2&&jfs::same(a[1],"JOIN"))cmd_aic(3);else if(argc==2&&jfs::same(a[1],"WIRED"))cmd_aic(4);else say("USE AIC, AIC WAKE, AIC SCAN, AIC JOIN OR AIC WIRED.\n");return true;}
 if(jfs::same(c,"SMB")){cmd_smb(argc,a);return true;}
 if(jfs::same(c,"UPDATE")){if(argc==1)cmd_update(false);else if(argc==2&&jfs::same(a[1],"GET"))cmd_update(true);else if(argc==2&&jfs::same(a[1],"INSTALL"))cmd_update_install();else if(argc==2&&jfs::same(a[1],"KERNEL"))cmd_update_kernel();else if(argc==2&&jfs::same(a[1],"ALL"))cmd_update_all();else say("USE UPDATE, UPDATE ALL, UPDATE GET, UPDATE INSTALL OR UPDATE KERNEL.\n");return true;}
 if(jfs::same(c,"BT")){if(argc==1)cmd_bt(0);else if(argc==2&&jfs::same(a[1],"PAIR"))cmd_bt(1);else if(argc==2&&jfs::same(a[1],"TONE"))cmd_bt(2);else say("USE BT, BT PAIR OR BT TONE.\n");return true;}
 if(jfs::same(c,"USB")){if(argc==1)cmd_usb();else if(argc==2&&jfs::same(a[1],"SWITCH"))usb_switch();else say("USE USB OR USB SWITCH.\n");return true;}
 if(jfs::same(c,"NICINFO")){if(argc!=1)say("USE NICINFO.\n");else cmd_nicinfo();return true;}
 if(jfs::same(c,"WIFI")){if(argc==1)cmd_wifi(0);else if(argc==2&&jfs::same(a[1],"ON"))cmd_wifi(1);else if(argc==2&&jfs::same(a[1],"FW"))cmd_wifi(2);else if(argc==2&&jfs::same(a[1],"MAC"))cmd_wifi(3);else if(argc==2&&jfs::same(a[1],"RADIO"))cmd_wifi(4);else if(argc==2&&jfs::same(a[1],"SCAN"))cmd_wifi(5);else if(argc==2&&jfs::same(a[1],"DIFF"))cmd_wifi(6);else if(argc==2&&jfs::same(a[1],"START"))wifi_start(false);else if(argc==3&&jfs::same(a[1],"START")&&jfs::same(a[2],"FORCE"))wifi_start(true);else if(argc==2&&jfs::same(a[1],"DROP")){say("DROPPING THE WI-FI LINK ON PURPOSE (A TEST). MOKI SHOULD JOIN AGAIN BY ITSELF.\n");wifi_drop();}else if(argc==2&&jfs::same(a[1],"FORGET"))wifi_forget();else say("USE WIFI, WIFI START, WIFI DROP, WIFI FORGET, WIFI ON, WIFI FW, WIFI MAC, WIFI RADIO, WIFI SCAN OR WIFI DIFF.\n");return true;}
 if(jfs::same(c,"IPCONFIG")){
  if(argc==1)cmd_ipconfig(false);else if(argc==2&&jfs::same(a[1],"/RENEW"))cmd_ipconfig(true);else say("USE IPCONFIG OR IPCONFIG /RENEW.\n");
  return true;
 }
 if(jfs::same(c,"PING")){cmd_ping(argc,a);return true;}
 if(jfs::same(c,"NSLOOKUP")){if(argc!=2)say("USE NSLOOKUP NAME. EXAMPLE: NSLOOKUP example.com\n");else cmd_nslookup(a[1]);return true;}
 if(jfs::same(c,"NETSCAN")){if(argc>2)say("USE NETSCAN [ADDRESS/BITS].\n");else cmd_netscan(argc==2?a[1]:nullptr);return true;}
 if(jfs::same(c,"PRINTER")){if(argc!=2)say("USE PRINTER ADDRESS. EXAMPLE: PRINTER 192.168.1.114\n");else cmd_printer(a[1]);return true;}
 if(jfs::same(c,"SPEED")){if(argc!=2)say("USE SPEED ADDRESS. EXAMPLE: SPEED http://192.168.1.10/big.bin\n");else cmd_speed(a[1]);return true;}
 if(jfs::same(c,"FORMAT")&&argc>=2&&jfs::same(a[1],"B:")){if(argc>3)say("USE FORMAT B: OR FORMAT B: NAME.\n");else cmd_format_b(argc==3?a[2]:"MOKI");return true;}   // 0.84.2
 if(jfs::same(c,"EJECT")&&argc==2&&jfs::same(a[1],"D:"))return optical::command(argc,a);
 if(jfs::same(c,"EJECT")){if(argc==1||(argc==2&&jfs::same(a[1],"B:")))cmd_eject();else say("USE EJECT.\n");return true;}
 if(jfs::same(c,"LAG")){if(argc==1||(argc==2&&jfs::same(a[1],"RESET")))cmd_lag(argc==2);else say("USE LAG OR LAG RESET.\n");return true;}
 if(jfs::same(c,"BATTERY")){if(argc!=1)say("USE BATTERY.\n");else cmd_battery();return true;}
 if(jfs::same(c,"BRIGHT")){if(argc>2)say("USE BRIGHT 60.\n");else cmd_bright(argc==2?a[1]:nullptr);return true;}
 if(jfs::same(c,"SSH")){cmd_ssh(argc,a);return true;}
 if(jfs::same(c,"DELL")){if(argc!=1)say("USE DELL.\n");else cmd_dell();return true;}
 if(jfs::same(c,"BACKUP")){cmd_backup(argc,a);return true;}
 if(jfs::same(c,"NIGHTLY"))return gui::nb_command(argc,a);
 if(jfs::same(c,"IMAGE"))return gui::im_command(argc,a);
 if(jfs::same(c,"HTTPS")){                                                  // FETCH, for secure addresses only
  if(argc<2||argc>3)say("USE HTTPS ADDRESS [FILE]. EXAMPLE: HTTPS https://github.com/\n");
  else if(!(a[1][0]=='h'&&a[1][1]=='t'&&a[1][2]=='t'&&a[1][3]=='p'&&a[1][4]=='s'&&a[1][5]==':'))say("THE ADDRESS MUST START WITH https://\n");
  else cmd_fetch(a[1],argc==3?a[2]:nullptr);
  return true;}
 if(jfs::same(c,"NETTIME")){
  if(!tls::times_n){say("NO SECURE FETCH YET.\n");return true;}
  say("THE LAST SECURE FETCHES: AGREEING ON KEYS, ALL OF IT (MS), BYTES\n");
  for(unsigned i=tls::times_n>8?tls::times_n-8:0;i<tls::times_n;++i){const auto& x=tls::times[i%8];say("  ");say(x.host);say(x.newer?"  TLS 1.3  ":"  TLS 1.2  ");number(x.shake);say("  ");number(x.all);say("  ");number(x.bytes);say("\n");}
  return true;}
 if(jfs::same(c,"FETCH")){if(argc<2||argc>3)say("USE FETCH ADDRESS [FILE]. EXAMPLE: FETCH http://example.com/\n");else cmd_fetch(a[1],argc==3?a[2]:nullptr);return true;}
 return false;
}
#include "smb_shell.inc"
#include "ssh.inc"
