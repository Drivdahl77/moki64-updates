// The real network console commands (kernel/net_commands.inc) run on the host against Linux
// over a TAP interface (0.20.0): IPCONFIG, PING, NSLOOKUP, FETCH (shown and saved) and PCI,
// through the real storage shell for saving files. scripts/net_tap_test.py runs this with
// the TAP interface and the DHCP, DNS and web servers. Writes the console transcript to
// build/net-console-transcript.txt.
#define main original_storage_tests
#include "storage.cpp"
#undef main
#include "ata.hpp"
#include "fat32.hpp"
#include "more.hpp"
#include <cstdlib>
static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\nOutput so far:\n%s\n",__LINE__,#x,output.c_str());abort();}}while(0)
unsigned cols=80,rows=25;
void console_size(unsigned& c,unsigned& r){c=cols;r=rows;}
std::string output,keys,transcript;
char key();
extern "C" uint32_t sys_now(void);
bool key_ctrl=false;
more::Pager pager;
// As console_char: output goes through the | MORE pager when it is on.
void say(const char*s){
 for(;*s;++s){
  if(pager.active&&!pager.put(*s,[]{output+="-- MORE --";char k=0;const uint32_t give_up=sys_now()+10000;
   while(!(k=key()))if(sys_now()>give_up){fprintf(stderr,"FAILED: -- MORE -- waited for a key that never came\n");abort();}return k;}))continue;
  output+=*s;
 }
}
void say_path_with_bold_filename(const char* path){say(path);}
void number(uint64_t n){output+=std::to_string(n);}
void log(const char*){}
void hex(uint64_t){}
uint8_t rtc_index=0;
void out(uint16_t p,uint8_t v){if(p==0x70)rtc_index=v;}
uint8_t in(uint16_t p){if(p!=0x71)return 0;switch(rtc_index){case 4:return 0x12;case 7:return 0x17;case 8:return 0x11;case 9:return 0x26;case 11:return 2;default:return 0;}}
#include "net_sim.hpp"
// The keyboard: queued keys first; otherwise the network runs (as in the kernel's key()).
unsigned key_delay_ms=0;uint32_t key_after=0;
char key(){
 net::poll();pump(1);
 if(keys.empty())return 0;
 if(key_delay_ms){if(!key_after)key_after=sys_now()+key_delay_ms;if(sys_now()<key_after)return 0;key_after=0;}
 const char c=keys.front();keys.erase(0,1);return c;
}
[[noreturn]] void halt(){abort();}
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#include "../kernel/storage_shell.inc"
#pragma GCC diagnostic pop
#include "netscan.hpp"
std::string fake_lan;       // what run.sh would pass in
// run.sh's secure-page helper: scripts/net_tap_test.py puts one on 10.0.2.2 and names its port
uint16_t net_https_port(){const char* p=getenv("MOKI_TEST_HTTPS_HELPER");return p?uint16_t(atoi(p)):0;}
bool net_home_lan(char* out,unsigned cap){if(fake_lan.empty())return false;snprintf(out,cap,"%s",fake_lan.c_str());return true;}
#include "../kernel/net_commands.inc"
void cmd_partitions(){say("PARTITIONS: HOST TEST.\n");}
void cmd_diskinfo(){say("DISKINFO: HOST TEST.\n");}
void cmd_disks(){say("DISKS: HOST TEST.\n");}
void cmd_wifi(int mode){say(mode==6?"WIFI DIFF: HOST TEST.\n":mode==5?"WIFI SCAN: HOST TEST.\n":mode==4?"WIFI RADIO: HOST TEST.\n":mode==3?"WIFI MAC: HOST TEST.\n":mode==2?"WIFI FW: HOST TEST.\n":mode==1?"WIFI ON: HOST TEST.\n":"WIFI: HOST TEST.\n");}
void cmd_nicinfo(){say("NICINFO: HOST TEST.\n");}
void cmd_usb(){say("USB: HOST TEST HAS NO CONTROLLER.\n");}
void usb_switch(){say("USB: HOST TEST HAS NO CONTROLLER.\n");}
void cmd_aic(unsigned){}
void wifi_start(){}
unsigned kbd_leds_try(uint8_t,unsigned*){return 0;}
void cmd_touchpad(){say("TOUCHPAD: HOST TEST HAS NO CONTROLLER.\n");}
void touchpad_status(){say("TOUCHPAD: HOST TEST HAS NO CONTROLLER.\n");}
void touchpad_tick(){}
void power_off(){}void power_reboot(){}
bool ahci_storage_init(){return false;}bool ahci_active(){return false;}jfs::Device ahci_device(){return {};}const char* ahci_model(){return "";}
// The PCI bus of QEMU's q35 machine with an e1000 card, as the kernel's scan finds it.
void pci_scan(){
 pci_count=0;
 const PciDevice q35[]={{0,0,0,6,0,0,0x8086,0x29c0},{0,1,0,3,0,0,0x1234,0x1111},{0,2,0,2,0,0,0x8086,0x100e},
  {0,0x1f,0,6,1,0,0x8086,0x2918},{0,0x1f,2,1,6,1,0x8086,0x2922},{0,0x1f,3,0x0c,5,0,0x8086,0x2930}};
 for(const auto& d:q35)pci_devices[pci_count++]=d;
 nic_pci=&pci_devices[2];
}

static void run(const std::string& cmd){
 char line[1024];strcpy(line,cmd.c_str());char* a[9];static char spill[64];
 const int n=command_arguments(line,a,spill);output.clear();
 CHECK(n>0);
 if(getenv("NET_SHELL_TRACE")){fprintf(stderr,"  > %s\n",cmd.c_str());}
 if(!zdrive_command(n,a)&&!net_command(n,a))CHECK(storage_command(n,a));
 transcript+="C:\\> "+cmd+"\n"+output+"\n";
}
static bool has(const char* s){return output.find(s)!=std::string::npos;}

int main(int argc,char** argv){
 CHECK(argc>1);
 auto m=std::make_unique<Memory>();CHECK(filesystem.format_blank(m->device()));
 // before the card is started: a clear message
 run("IPCONFIG");CHECK(has("NO SUPPORTED NETWORK CARD")&&has("E1000"));
 tap_start(argv[1]);
 run("IPCONFIG");CHECK(has("CABLE  . . . . . : CONNECTED"));                 // no address yet, or already one
 run("PING 10.0.2.2");                                                       // waits for DHCP first
 CHECK(has("REPLY FROM 10.0.2.2: BYTES=32")&&has("SENT = 4, RECEIVED = 4, LOST = 0 (0% LOSS)")&&has("ROUND TRIP"));
 run("IPCONFIG");
 CHECK(has("IP ADDRESS . . . : 10.0.2.15 (DHCP)")&&has("SUBNET MASK  . . : 255.255.255.0")&&has("GATEWAY  . . . . : 10.0.2.2")&&has("DNS SERVERS  . . : 10.0.2.2"));
 CHECK(has("HARDWARE ADDRESS : 52-54-00-12-34-56")&&has("Intel PRO/1000 (e1000)"));
 run("PING -n 2 moki.test");CHECK(has("PINGING moki.test [10.0.2.2]")&&has("SENT = 2, RECEIVED = 2"));
 run("PING /N 2 10.0.2.77");CHECK(has("REQUEST TIMED OUT.")&&has("SENT = 2, RECEIVED = 0, LOST = 2 (100% LOSS)")&&!has("ROUND TRIP"));
 run("PING nowhere.test");CHECK(has("NO SUCH HOST: nowhere.test"));
 run("PING");CHECK(has("USE PING"));run("PING -n x 10.0.2.2");CHECK(has("USE PING"));run("PING -n 0 10.0.2.2");CHECK(has("USE PING"));
 // -T keeps going until Esc
 keys="\x1b";key_delay_ms=3500;run("PING -t 10.0.2.2");key_delay_ms=0;
 CHECK(has("REPLY FROM 10.0.2.2")&&has("PING STATISTICS")&&keys.empty());
 run("NSLOOKUP moki.test");CHECK(has("SERVER:  10.0.2.2")&&has("NAME:    moki.test")&&has("ADDRESS: 10.0.2.2"));
 run("NSLOOKUP nowhere.test");CHECK(has("NO SUCH HOST"));
 run("NSLOOKUP");CHECK(has("USE NSLOOKUP"));
 // web pages
 run("FETCH http://moki.test:8080/hello.txt");CHECK(has("CONNECTING TO moki.test:8080")&&has("HTTP 200 OK, 29 BYTES")&&has("Hello from Linux to MOKI 64!"));

 // 0.48.0: SMB2 file server (the Dell's Samba) on 10.0.2.2, started by scripts/net_tap_test.py
 if(getenv("MOKI_TEST_SMB_DIR")){
  printf("  SMB: login (wrong and right password), DIR, TYPE, GET, PUT, MD, DEL, RD over the real network stack\n");
  // the connection wait reads keys to watch for Esc, so the typed keys are held back until the password prompt
  key_delay_ms=250;
  keys="wrong\n";run("SMB CONNECT 10.0.2.2 files joe");CHECK(has("WRONG USER NAME OR PASSWORD"));
  keys="secret\n";run("SMB CONNECT 10.0.2.2 files joe");key_delay_ms=0;CHECK(has("CONNECTED: \\\\10.0.2.2\\files AS joe"));
  run("SMB DIR");CHECK(has("hello.txt")||has("HELLO.TXT"));
  run("SMB TYPE hello.txt");CHECK(has("Hello from the Dell share!"));
  run("SMB GET hello.txt C:\\FROMDELL.TXT");CHECK(has("SAVED 27 BYTES"));CHECK(contents(filesystem,"/FROMDELL.TXT")=="Hello from the Dell share!\n");
  run("SMB CD sub");run("SMB TYPE inner.txt");CHECK(has("inside sub"));
  run("SMB CD \\");CHECK(has("\\\\10.0.2.2\\files\\\n"));
  run("SMB PUT C:\\FROMDELL.TXT back.txt");CHECK(has("SENT 27 BYTES"));
  { FILE* f=fopen((std::string(getenv("MOKI_TEST_SMB_DIR"))+"/back.txt").c_str(),"rb");CHECK(f!=nullptr);if(f){char b[64]={0};size_t n=fread(b,1,63,f);fclose(f);CHECK(n==27&&std::string(b,n)=="Hello from the Dell share!\n");}}
  run("SMB MD newdir");CHECK(has("OK."));
  keys="yes\n";run("SMB DEL back.txt");CHECK(has("OK."));
  keys="yes\n";run("SMB RD newdir");CHECK(has("OK."));
  // 0.51.0: Z: is the Dell; the ordinary commands work on it, and files can be bigger than 4 MB
  run("DIR Z:");CHECK(has("hello.txt")&&has("<DIR>"));
  run("DIR Z:*.TXT");CHECK(has("hello.txt")&&!has("<DIR>")&&has("1 FILES"));
  run("Z:");CHECK(has("Z:\\"));
  output.clear();prompt();CHECK(has("Z:\\> "));   // 0.51.1: the prompt shows Z:
  run("DIR");CHECK(has("hello.txt"));
  run("TYPE hello.txt");CHECK(has("Hello from the Dell share!"));
  run("CD sub");CHECK(has("\\sub"));output.clear();prompt();CHECK(has("Z:\\sub> "));
  run("TYPE inner.txt");CHECK(has("inside sub"));
  run("CD ..");run("DIR");CHECK(has("hello.txt"));
  run("C:");output.clear();prompt();CHECK(!has("Z:"));run("TYPE Z:hello.txt");CHECK(has("Hello from the Dell share!"));
  run("COPY Z:hello.txt C:\\ZCOPY.TXT");CHECK(has("SAVED 27 BYTES")&&contents(filesystem,"/ZCOPY.TXT")=="Hello from the Dell share!\n");
  { std::string big(5u<<20,'\0');uint32_t x=777;for(auto& c:big){x=x*1103515245u+12345u;c=char(x>>16);}
    CHECK(filesystem.store_text("/BIG5.BIN",big.data(),big.size()));
    run("COPY C:\\BIG5.BIN Z:big5.bin");CHECK(has("SENT 5,242,880")||has("SENT 5242880"));
    { FILE* f=fopen((std::string(getenv("MOKI_TEST_SMB_DIR"))+"/big5.bin").c_str(),"rb");CHECK(f!=nullptr);if(f){std::string got(big.size(),'\0');const size_t n=fread(&got[0],1,got.size(),f);fclose(f);CHECK(n==big.size()&&got==big);}}
    run("COPY Z:big5.bin C:\\BACK5.BIN");CHECK(has("SAVED 5242880")||has("SAVED 5,242,880"));
    CHECK(contents(filesystem,"/BACK5.BIN")==big);
    keys="yes\n";run("DELETE Z:big5.bin");CHECK(has("OK."));
  }
  run("MD Z:zdir");CHECK(has("OK."));
  run("COPY C:\\ZCOPY.TXT Z:zdir");CHECK(has("SENT 27 BYTES"));
  run("DIR Z:zdir");CHECK(has("ZCOPY.TXT")||has("zcopy.txt")||has("ZCOPY"));
  keys="yes\n";run("DELETE Z:zdir\\ZCOPY.TXT");CHECK(has("OK."));
  keys="yes\n";run("RD Z:zdir");CHECK(has("OK."));
  // 0.52.0: the same Z: seen by Navigator and the Wordsmith/Bookkeeper Open and Save dialogs
  { CHECK(z_mounted()&&is_b_path("Z:\\x")&&is_z_path("z:\\x"));
    CHECK(b_kind("Z:\\hello.txt")==1&&b_kind("Z:\\sub")==2&&b_kind("Z:\\")==2&&b_kind("Z:\\nothing.txt")==0);
    static uint8_t buf[1024];uint64_t got=0;CHECK(b_read_all("Z:\\hello.txt",buf,sizeof buf,got)==nullptr&&got==27&&memcmp(buf,"Hello from the Dell share!\n",27)==0);
    CHECK(b_read_all("Z:\\hello.txt",buf,10,got)!=nullptr);   // too big for the caller's buffer
    unsigned names=0;bool saw_sub=false,saw_hello=false;
    CHECK(b_list("Z:\\",[&](const char* n,bool d,uint32_t sz){++names;if(d&&jfs::same(n,"sub"))saw_sub=true;if(!d&&jfs::same(n,"hello.txt")&&sz==27)saw_hello=true;return true;})&&saw_sub&&saw_hello&&names>=2);
    CHECK(b_write_all("Z:\\saved.txt","a document saved from Wordsmith",31)==nullptr);
    { FILE* f=fopen((std::string(getenv("MOKI_TEST_SMB_DIR"))+"/saved.txt").c_str(),"rb");CHECK(f!=nullptr);if(f){char b[64]={0};const size_t n=fread(b,1,63,f);fclose(f);CHECK(n==31&&std::string(b,n)=="a document saved from Wordsmith");}}
    CHECK(b_write_all("Z:\\saved.txt","shorter",7)==nullptr);   // saving again replaces, not appends
    CHECK(b_read_all("Z:\\saved.txt",buf,sizeof buf,got)==nullptr&&got==7);
    CHECK(zhooks.make_dir("Z:\\fromgui")==nullptr&&b_kind("Z:\\fromgui")==2);
    CHECK(zhooks.remove("Z:\\fromgui",true)==nullptr&&b_kind("Z:\\fromgui")==0);
    CHECK(zhooks.remove("Z:\\saved.txt",false)==nullptr&&b_kind("Z:\\saved.txt")==0);
    CHECK(zhooks.remove("Z:\\nothing.txt",false)!=nullptr);
  }
  // 0.52.0: a saved login: SMB SAVE keeps host, share, user and a scrambled password hash (never the password)
  { CHECK(filesystem.resolve("/SMB.KEY")<0);
    run("SMB SAVE");CHECK(has("SAVED: \\\\10.0.2.2\\files AS joe"));
    const int kid=filesystem.resolve("/SMB.KEY");CHECK(kid>=0&&(jfs::attrs(filesystem.entries()[kid])&jfs::attr_hidden)&&(jfs::attrs(filesystem.entries()[kid])&jfs::attr_system));
    { uint8_t blob[400];const unsigned n=unsigned(filesystem.entries()[kid].size);CHECK(n==smbkey::SIZE&&filesystem.read_at(unsigned(kid),0,blob,n));
      CHECK(memmem(blob,n,"secret",6)==nullptr);}   // the password is nowhere in the file
    run("SMB UNMOUNT");CHECK(has("DISCONNECTED"));run("DIR Z:");CHECK(has("NOT CONNECTED"));
    key_delay_ms=0;keys="";run("SMB MOUNT");CHECK(has("USING THE SAVED LOGIN FOR joe")&&has("CONNECTED: \\\\10.0.2.2\\files AS joe"));   // nothing typed
    run("DIR Z:");CHECK(has("hello.txt"));
    run("SMB FORGET");CHECK(has("ERASED")&&filesystem.resolve("/SMB.KEY")<0);
    run("SMB MOUNT");CHECK(has("NO DELL LOGIN IS SAVED"));
  }
  run("REN Z:hello.txt x.txt");CHECK(has("DOES NOT WORK ON Z:"));
  run("DRIVE");CHECK(has("Z: \\\\10.0.2.2\\files"));
  run("SMB DISCONNECT");CHECK(has("DISCONNECTED."));
  run("DIR Z:");CHECK(has("NOT CONNECTED"));
  // 0.52.1: the documented command, with the drive letter (a mistake in 0.52.0 refused it)
  run("SMB MOUNT B: 10.0.2.2 files joe");CHECK(has("ONLY Z: IS FOR THE DELL"));
  key_delay_ms=250;keys="secret\n";run("SMB MOUNT Z: 10.0.2.2 files joe");key_delay_ms=0;CHECK(has("CONNECTED: \\\\10.0.2.2\\files AS joe"));
  run("DIR Z:");CHECK(has("hello.txt"));
  run("SMB UNMOUNT");CHECK(has("DISCONNECTED"));
  key_delay_ms=250;keys="secret\n";run("SMB MOUNT 10.0.2.2 files joe");key_delay_ms=0;CHECK(has("CONNECTED: \\\\10.0.2.2\\files AS joe"));   // the letter is optional
  run("SMB DISCONNECT");CHECK(has("DISCONNECTED."));
  run("FETCH http://moki.test:8080/smb-off");
 }
 run("FETCH moki.test:8080/old");CHECK(has("MOVED TO /hello.txt")&&has("HTTP 200 OK")&&has("Hello from Linux"));
 run("FETCH http://moki.test:8080/chunked");CHECK(has("This reply came in three chunks."));
 run("FETCH http://moki.test:8080/missing");CHECK(has("HTTP 404 NOT FOUND"));
 run("FETCH http://moki.test:8080/big.bin C:\\BIG.BIN");CHECK(has("HTTP 200 OK, 3145728 BYTES")&&has("SAVED TO C:\\BIG.BIN"));
 { std::string want(3u<<20,'\0');uint32_t x=12345;for(auto& c:want){x=x*1103515245u+12345u;c=char(x>>16);}
   CHECK(contents(filesystem,"/BIG.BIN")==want);}
 run("DIR C:\\BIG.BIN");CHECK(has("3,145,728")||has("3145728"));
 keys="no\n";run("FETCH http://moki.test:8080/hello.txt C:\\BIG.BIN");CHECK(has("REPLACE THE EXISTING FILE?")&&!has("CONNECTING"));
 keys="yes\n";run("FETCH http://moki.test:8080/hello.txt C:\\BIG.BIN");CHECK(has("SAVED TO"));CHECK(contents(filesystem,"/BIG.BIN")=="Hello from Linux to MOKI 64!\n");
 if(getenv("MOKI_TEST_HTTPS_GOOD")){
  const std::string good=getenv("MOKI_TEST_HTTPS_GOOD"),bad=getenv("MOKI_TEST_HTTPS_BAD");
  run(("FETCH https://localhost:"+good+"/secure.html").c_str());CHECK(has(("CONNECTING SECURELY TO localhost:"+good).c_str())&&has("HTTP 200 OK")&&has("A secure test page"));
  run(("FETCH https://localhost:"+good+"/moved").c_str());CHECK(has(("MOVED TO https://localhost:"+good+"/secure.html").c_str())&&has("A secure test page"));
  run(("FETCH https://localhost:"+bad+"/").c_str());CHECK(has("HTTP 502")&&has("did not show a valid certificate"));
  run("FETCH https://nowhere.invalid/");CHECK(has("HTTP 502")&&has("could not find a server"));
  printf("  FETCH https://: a trusted page, a redirect, an untrusted certificate refused\n");
 }else{run("FETCH https://moki.test/");CHECK(has("NEED THE HELPER"));}
 run("FETCH ftp://moki.test/");CHECK(has("THAT IS NOT A WEB ADDRESS"));
 run("FETCH http://10.0.2.2:9/");CHECK(has("THE SERVER REFUSED THE CONNECTION"));
 run("FETCH http://nowhere.test/");CHECK(has("NO SUCH HOST"));
 run("FETCH");CHECK(has("USE FETCH"));
 // Esc stops a download half way; the next one works
 keys="\x1b";key_delay_ms=1;run("FETCH http://moki.test:8080/big.bin");key_delay_ms=0;CHECK(has("STOPPED.")||has("HTTP 200"));
 run("FETCH http://moki.test:8080/hello.txt");CHECK(has("Hello from Linux"));
 // | MORE: Q stops the page part way
 { unsigned c,r;console_size(c,r);pager.begin(c,r);keys="q";key_delay_ms=1500;run("FETCH http://moki.test:8080/big.bin");pager.end();key_delay_ms=0;CHECK(has("HTTP 200 OK")&&has("-- MORE --")&&output.size()<20000);}
 run("IPCONFIG /RENEW");CHECK(has("ASKING FOR A NEW ADDRESS")&&has("IP ADDRESS . . . : 10.0.2.15 (DHCP)"));
 run("IPCONFIG /X");CHECK(has("USE IPCONFIG"));
 run("PCI");CHECK(has("00:02.0     8086:100E      Ethernet network (Intel) - IN USE")&&has("6 DEVICES."));
 // NETSCAN: the pretend home network on the cable (router 10.0.2.2, printer .30, desktop .40)
 run("NETSCAN 10.0.2.0/24");
 CHECK(has("SCANNING YOUR HOME NETWORK 10.0.2.0/24 (254 ADDRESSES)")&&has("PINGING EVERY ADDRESS")&&has("3 DEVICES FOUND ON 10.0.2.0/24 IN "));
 CHECK(output.find("CHECKING WHAT EACH DEVICE OFFERS")==output.rfind("CHECKING WHAT EACH DEVICE OFFERS"));   // each step once
 CHECK(has("10.0.2.2         Router                  router")&&has("10.0.2.30        Printer                 LaserJet-Office")&&has("10.0.2.40        Windows computer        desktop-pc"));
 CHECK(has("raw printing")&&has("IPP printing")&&has("Windows file sharing")&&has("SSH")&&has("DNS"));
 CHECK(!has("10.0.2.15 "));                                                  // not MOKI itself
 { const scan::Host& p=netscan.hosts[29];CHECK(p.ip==0x0a00021e&&std::string(p.title)=="HP LaserJet Pro M404dn & Scanner"&&std::string(p.server).find("LaserJet")!=std::string::npos);}
 fake_lan="10.0.2.77/24";run("NETSCAN");CHECK(has("SCANNING YOUR HOME NETWORK 10.0.2.0/24")&&has("3 DEVICES FOUND"));
 fake_lan="";run("NETSCAN");CHECK(has("LOOKING FOR YOUR HOME NETWORK")&&has("Could not find your home network"));
 run("NETSCAN 10.0.2.0/33");CHECK(has("USE NETSCAN"));run("NETSCAN 300.1.1.1");CHECK(has("USE NETSCAN"));
 keys="\x1b";key_delay_ms=800;run("NETSCAN 10.0.2.0/24");key_delay_ms=0;CHECK(has("STOPPED."));
 run("HELP NETSCAN");CHECK(has("Example: NETSCAN"));
 run("HELP FETCH");CHECK(has("Example: FETCH http://example.com/")&&has("ONLY http://"));
 // Control Panel's line
 { char line[80];net_summary(line,sizeof line);CHECK(std::string(line)=="10.0.2.15 (Intel e1000)");}
 // write the transcript (evidence)
 if(FILE* f=fopen("build/net-console-transcript.txt","w")){
  for(char c:transcript)if(c!='\r')fputc((c>=32&&c<127)||c=='\n'?c:'.',f);
  fclose(f);
 }
 printf("Network console commands over TAP passed: %u checks\n",checks);
 return 0;
}
