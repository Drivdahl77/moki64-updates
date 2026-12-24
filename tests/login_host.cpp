// Runs kernel/login.inc on the host with a scripted keyboard and an in-memory JoeFS.
#define MOKI_HOST_TEST 1
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>
#include <memory>
#include "joefs64.hpp"
#include "perf.hpp"
#include "accounts.hpp"
struct Memory{
 std::vector<uint8_t> bytes=std::vector<uint8_t>(jfs::disk_blocks*jfs::block_size);
 static bool read(void* p,uint64_t b,void* out){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(out,m.bytes.data()+b*4096,4096);return true;}
 static bool write(void* p,uint64_t b,const void* in){auto& m=*(Memory*)p;if(b>=jfs::disk_blocks)return false;memcpy(m.bytes.data()+b*4096,in,4096);return true;}
 static bool flush(void*){return true;}
 jfs::Device device(){return {this,read,write,flush};}
};
static int bad=0,checks=0;
#define CK(c) do{++checks;if(!(c)){++bad;printf("FAIL line %d: %s\n",__LINE__,#c);}}while(0)
static jfs::Fs filesystem;
static std::string out,input;static size_t ip=0;
static unsigned cx=1,cy=0;struct Cell{char c;bool b;uint8_t t;};static Cell cells[4][80];static uint8_t console_tint=0;
static bool z_drive_current=false;static bool wc_capture=false;struct Pager{bool active=false;}pager;
static char history_lines[50][1024];static unsigned history_count=0,history_index=0;static bool history_dirty=false;
static std::vector<std::string> ran;
static void say(const char* s){out+=s;}
static void console_char(char c,bool=false){out+=c;}
static void draw_cell(unsigned,unsigned){}
static void clear_console(){}
static char key(){if(ip>=input.size()){puts("KEYBOARD RAN OUT");++bad;throw 1;}return input[ip++];}
static bool confirm(const char*){return true;}
static void history_save(){}
static void history_load(){}
static void command(char* l);
#include "accounts_core.inc"
namespace gui{void wc_reset(){}bool gui_login_possible(){return false;}bool gui_login(){return false;}void refresh(){}}
#include "login.inc"
static void command(char* l){ran.push_back(l);}
static void type(const char* s){input+=s;}
int main(){
 auto mem=std::make_unique<Memory>();CK(filesystem.format_blank(mem->device()));

 auto boot=[&](const char* keys){out.clear();input=keys;ip=0;session=accounts::Session{};filesystem.policy=nullptr;accounts_active=false;accounts::clear(users);accounts_boot();};
 // The old shared files are adopted by the first admin.
 filesystem.create("C:\\SYSTEM",true);filesystem.store_text("C:\\SYSTEM\\SETTINGS.TXT","zone=7\n",7);
 boot("joe\nsecret1\nsecret1\n\njoe\nsecret1\n");
 CK(session.in&&!strcmp(session.name,"JOE")&&session.level==accounts::Level::Admin);
 CK(out.find("RECOVERY KEY IS:")!=std::string::npos&&out.find("WELCOME, JOE")!=std::string::npos);
 CK(!strcmp(settings_file,"C:\\USERS\\JOE\\SETTINGS.TXT")&&filesystem.resolve("C:\\USERS\\JOE\\SETTINGS.TXT")>=0);
 CK(filesystem.resolve("C:\\USERS\\JOE\\DOCUMENTS")>=0&&filesystem.resolve("C:\\SHARED\\MUSIC")>=0);
 // grab the recovery key from the screen
 size_t k=out.find("RECOVERY KEY IS:  ");std::string key=out.substr(k+18,14);CK(key.size()==14&&key[4]=='-');
 // second boot: wrong password, wrong name, then right
 boot("joe\nnope\nbob\nsecret1\njoe\nsecret1\n");
 CK(session.in&&!strcmp(session.name,"JOE"));CK(out.find("WRONG NAME OR PASSWORD")!=std::string::npos);
 // admin adds ann (user) and a helper; commands
 type("");auto run=[&](const char* line,const char* keys=""){out.clear();input=keys;ip=0;char b[256];strcpy(b,line);CK(acct_line(b));};
 run("ACCOUNT ADD ann","pw12\npw12\n");CK(out.find("ACCOUNT ANN CREATED AS USER")!=std::string::npos);
 CK(filesystem.resolve("C:\\USERS\\ANN\\PHOTOS")>=0);
 run("ACCOUNT ADD ann","pw12\npw12\n");CK(out.find("ALREADY TAKEN")!=std::string::npos);
 run("ACCOUNT");CK(out.find("ANN")!=std::string::npos&&out.find("JOE")!=std::string::npos);
 run("WHOAMI");CK(out.find("JOE, ADMIN")!=std::string::npos);
 run("ACCOUNT LEVEL ann operator");CK(out.find("LEVEL CHANGED")!=std::string::npos);
 run("ACCOUNT LEVEL joe user");CK(out.find("AT LEAST ONE ADMIN")!=std::string::npos);
 // reboot as ann (operator now), try admin things
 boot("ann\npw12\n");CK(session.in&&session.level==accounts::Level::Operator);
 CK(!strcmp(history_file,"C:\\USERS\\ANN\\HISTORY.TXT"));
 jfs::File f;
 CK(!filesystem.open("C:\\USERS\\JOE\\SETTINGS.TXT",f));
 CK(!filesystem.open("C:\\SYSTEM\\USERS.TXT",f));
 CK(filesystem.store_text("C:\\USERS\\ANN\\DOCUMENTS\\A.TXT","hi",2));
 run("ACCOUNT ADD bob","x\nx\n");CK(out.find("NEEDS AN ADMIN")!=std::string::npos);
 // moki with a wrong then right password
 ran.clear();run("MOKI DIR","wrongpass\n");CK(ran.empty()&&!session.boosted&&out.find("NOT AN ADMIN PASSWORD")!=std::string::npos);
 ran.clear();run("MOKI DIR C:\\SYSTEM","secret1\n");CK(ran.size()==1&&ran[0]=="DIR C:\\SYSTEM"&&!session.boosted);
 // once unlocked, the next MOKI command does not ask again, until MOKI OFF
 CK(session.unlocked);
 ran.clear();run("MOKI DIR C:\\USERS","");CK(ran.size()==1&&ran[0]=="DIR C:\\USERS"&&out.find("PASSWORD")==std::string::npos);
 run("MOKI OFF","");CK(!session.unlocked&&out.find("LOCKED AGAIN")!=std::string::npos);
 ran.clear();run("MOKI DIR","wrongpass\n");CK(ran.empty()&&!session.unlocked);
 ran.clear();run("MOKI DIR C:\\SYSTEM","secret1\n");CK(ran.size()==1);
 // command levels: ann is an operator
 auto line=[&](const char* l){out.clear();char b[256];strcpy(b,l);return acct_line(b);};
 CK(!line("WIFI")&&!line("DIR C:\\")&&!line("COPY A.TXT Z:\\B.TXT"));
 CK(line("FORMAT YES")&&out.find("NEEDS AN ADMIN")!=std::string::npos);
 // a plain user is stopped at the operator tools and at changing Z:
 { accounts::Session keep=session;session.level=accounts::Level::User;
   CK(line("WIFI")&&out.find("OPERATOR OR ADMIN")!=std::string::npos);
   CK(line("SMB CONNECT x")&&line("FORMAT")&&!line("DIR")&&!line("PING 1.1.1.1")&&!line("COPY Z:\\A C:\\B"));
   CK(line("DEL Z:\\A")&&out.find("Z:")!=std::string::npos);
   CK(line("COPY C:\\A Z:\\B")&&out.find("Z:")!=std::string::npos);
   z_drive_current=true;CK(line("DEL A.TXT"));z_drive_current=false;
   session.boosted=true;CK(!line("WIFI")&&!line("DEL Z:\\A"));session.boosted=false;
   session=keep; }
 // own password change
 run("ACCOUNT PASSWORD","pw12\nnewpw\nnewpw\n");CK(out.find("PASSWORD CHANGED")!=std::string::npos);
 boot("ann\npw12\nann\nnewpw\n");CK(session.in&&out.find("WRONG NAME OR PASSWORD")!=std::string::npos);
 // forgotten admin password: RECOVER
 std::string rk=key;
 boot((std::string("RECOVER\n")+rk+"\nfresh1\nfresh1\n\njoe\nfresh1\n").c_str());
 CK(session.in&&!strcmp(session.name,"JOE")&&out.find("PASSWORD CHANGED. NOW LOG IN.")!=std::string::npos);
 // the old recovery key is spent
 boot((std::string("RECOVER\n")+rk+"\njoe\nfresh1\n").c_str());CK(out.find("NOT THE RECOVERY KEY")!=std::string::npos&&session.in);
 // damaged list: the backup is used
 filesystem.bypass=true;filesystem.store_text("C:\\SYSTEM\\USERS.TXT","garbage",7);filesystem.bypass=false;
 boot("joe\nfresh1\n");CK(session.in&&out.find("BACKUP COPY WAS USED")!=std::string::npos);
 // remove ann
 run("ACCOUNT REMOVE ann");CK(out.find("ACCOUNT REMOVED")!=std::string::npos&&filesystem.resolve("C:\\USERS\\ANN")>=0);
 run("ACCOUNT REMOVE joe");CK(out.find("CANNOT REMOVE THE ACCOUNT YOU ARE")!=std::string::npos);
 puts(out.c_str());
 printf("%d checks, %d bad\n",checks,bad);return bad?1:0;
}
