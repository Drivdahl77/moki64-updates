// The nightly backup (include/nightly.hpp): when it is due, and the copying with a real JoeFS disk against tests/smb_server.py.
// usage: nightly PORT ROOT MODE   (MODE: plain, nodates, cut, full, sign)
#include "nightly.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <random>
#include <functional>
#include <fstream>
#include <filesystem>
#include <ctime>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <poll.h>
namespace sf=std::filesystem;
#define CHECK(x) do{if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
struct Tcp:smb::Transport{
 int fd=-1;
 bool open(int port){fd=socket(AF_INET,SOCK_STREAM,0);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(uint16_t(port));inet_pton(AF_INET,"127.0.0.1",&a.sin_addr);return connect(fd,(sockaddr*)&a,sizeof a)==0;}
 bool send(const uint8_t* d,unsigned n) override{unsigned o=0;while(o<n){ssize_t k=::send(fd,d+o,n-o,MSG_NOSIGNAL);if(k<=0)return false;o+=unsigned(k);}return true;}
 bool all(uint8_t* p,unsigned n,unsigned ms){unsigned o=0;while(o<n){pollfd pf{fd,POLLIN,0};if(poll(&pf,1,int(ms))<=0)return false;ssize_t k=::recv(fd,p+o,n-o,0);if(k<=0)return false;o+=unsigned(k);}return true;}
 int recv(uint8_t* out,unsigned cap,unsigned ms) override{uint8_t h[4];if(!all(h,4,ms))return -1;unsigned n=(h[1]<<16)|(h[2]<<8)|h[3];if(n>cap||!all(out,n,ms))return -1;return int(n);}
 uint64_t now100ns() override{return (uint64_t(time(nullptr))+11644473600ull)*10000000ull;}
 void random(uint8_t* o,unsigned n) override{for(unsigned i=0;i<n;++i)o[i]=uint8_t(rand());}
};
struct Mem{std::vector<uint8_t> b;explicit Mem(uint64_t n):b(n*4096){}
 static bool rd(void* p,uint64_t k,void* o){auto& m=*(Mem*)p;if((k+1)*4096>m.b.size())return false;memcpy(o,&m.b[k*4096],4096);return true;}
 static bool wr(void* p,uint64_t k,const void* i){auto& m=*(Mem*)p;if((k+1)*4096>m.b.size())return false;memcpy(&m.b[k*4096],i,4096);return true;}
 static bool fl(void*){return true;}
 jfs::Device dev(){return {this,rd,wr,fl};}};
static jfs::Fs fs;static uint64_t now=1798000000;static uint64_t tick(){return now;}
static Tcp t;static smb::Client cl;static uint8_t work[70000],buf[65536];static nb::Item items[9000];static nb::Engine en;static int port;
static void login(){if(t.fd>=0)close(t.fd);cl=smb::Client{};cl.tp=&t;cl.buf=work;cl.cap=sizeof work;cl.timeout_ms=4000;CHECK(t.open(port)&&cl.negotiate()&&cl.logon("joe","S3cret pass!")&&cl.tree_connect("127.0.0.1","files"));}
static std::string slurp(const sf::path& p){std::ifstream f(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});}
static std::map<std::string,std::string> disk(){                              // what the copy should be
 std::map<std::string,std::string> r;static char p[1100];
 for(unsigned i=1;i<jfs::capacity;++i){const auto& e=fs.entries()[i];if(!e.kind)continue;CHECK(fs.path(i,p,sizeof p));std::string n=p+3;for(auto& c:n)if(c=='\\')c='/';
  if(n=="SMB.KEY"||n=="WIFI.KEY"||n=="SYSTEM/USERS.TXT"||n=="SYSTEM/USERS.BAK"||n=="SYSTEM/NIGHTLY.TXT"||n.rfind("TEMP",0)==0||n.rfind("SPARE",0)==0)continue;
  std::string s=e.kind==2?"<DIR>":std::string(e.size,'\0');if(e.kind==1&&e.size)CHECK(fs.read_at(i,0,s.data(),s.size()));r[n]=s;}
 return r;}
static std::map<std::string,std::string> tree(const sf::path& root){
 std::map<std::string,std::string> r;if(!sf::exists(root))return r;for(auto& d:sf::recursive_directory_iterator(root))r[sf::relative(d.path(),root).string()]=d.is_directory()?"<DIR>":slurp(d.path());return r;}
static unsigned runs=0;
static bool backup(unsigned piece=65536,const std::function<void()>& between={}){
 char w[32];snprintf(w,sizeof w,"2026-12-29 %06u",++runs);en.fs=&fs;en.cl=&cl;en.item=items;en.item_most=9000;en.buf=buf;en.begin(w);
 unsigned long k=0;while(en.step(piece)){if(between)between();CHECK(++k<5000000);}return !en.fatal;}
static void save(const char* p,const std::string& s){now+=3;CHECK(fs.store_text(p,s.data(),s.size()));}
int main(int argc,char** argv){
 // ---- when
 CHECK(nb::parse_time("3")==180&&nb::parse_time("3:00")==180&&nb::parse_time("3 AM")==180&&nb::parse_time("3:30","pm")==930&&nb::parse_time("12:00AM")==0&&nb::parse_time("12","PM")==720&&nb::parse_time("15:30")==930&&nb::parse_time("3 a.m.")==180&&nb::parse_time("0:05")==5);
 for(const char* x:{"","AM","25","3:7","3:60","13 PM","0 AM","3:00X","300","-3","3:000","NOW"})CHECK(nb::parse_time(x)==-1);
 const int64_t day=20000*86400ll;
 CHECK(nb::last_slot(day+4*3600,180)==day+3*3600&&nb::last_slot(day+2*3600,180)==day-86400+3*3600&&nb::last_slot(day+3*3600,180)==day+3*3600);
 CHECK(nb::due(day+2*3600,180,0));                                          // never yet: right away
 CHECK(!nb::due(day+2*3600,180,day-86400+3*3600+5)&&nb::due(day+3*3600,180,day-86400+3*3600+5));    // tonight's at 3:00, not before
 CHECK(nb::due(day+10*3600,180,day-86400+3*3600+5));                        // the laptop was off at 3:00: when it is on again
 CHECK(!nb::due(day+10*3600,180,day+9*3600));CHECK(nb::due(day,180,day+400*86400ll));     // a date from a clock that was wrong
 {nb::Config c,d;c.on=true;c.minute=1385;c.ok=1798000123;nb::put(c.result,sizeof c.result,"OK: 3 new = fine");char x[600];const unsigned l=nb::render(c,x,sizeof x);nb::parse(x,l,d);CHECK(d.on&&d.minute==1385&&d.ok==c.ok&&!strcmp(c.result,d.result));
  std::mt19937 r(5);for(int i=0;i<20000;++i){char y[600];memcpy(y,x,l);for(int k=0;k<4;++k)y[r()%l]=char(r());nb::parse(y,l,d);CHECK(d.minute<1440);}}
 if(argc<4){printf("nightly: times and settings passed\n");return 0;}
 // ---- the copying
 port=atoi(argv[1]);const sf::path root=argv[2],lat=root/"BACKUP/NIGHTLY/LATEST",old=root/"BACKUP/NIGHTLY/OLDER";const std::string mode=argv[3];
 static Mem m(32768);fs.clock=tick;CHECK(fs.format_blank(m.dev())&&fs.mount(m.dev()));login();
 for(const char* d:{"C:\\SYSTEM","C:\\TEMP","C:\\USERS\\JOE\\DOCS","C:\\EMPTY FOLDER"})CHECK(fs.make_dirs(d));
 save("C:\\SMB.KEY","secret");save("C:\\SYSTEM\\USERS.TXT","hash");save("C:\\SYSTEM\\USERS.BAK","hash");save("C:\\SYSTEM\\NIGHTLY.TXT","x");save("C:\\TEMP\\T.TXT","t");save("C:\\SYSTEM\\SETTINGS.TXT","a=1");
 save("C:\\USERS\\JOE\\EMPTY.TXT","");save("C:\\USERS\\JOE\\DOCS\\Letter to Ruth.TXT","Dear Ruth");std::string big(300001,'x');for(size_t i=0;i<big.size();++i)big[i]=char(i*7+i/999);save("C:\\USERS\\JOE\\SONG.WAV",big);
 now=0;CHECK(fs.store_text("C:\\USERS\\JOE\\NODATE.TXT","very old",8));now=1798000100;
 if(mode=="full"){CHECK(!backup());CHECK(strstr(en.fatal,"full"));CHECK(!sf::exists(root/"BACKUP/NIGHTLY/UNFINISHED.TMP"));CHECK(!sf::exists(lat/"USERS/JOE/SONG.WAV"));printf("full disk ok\n");return 0;}
 std::vector<std::string> once;                                             // every content that LATEST ever held complete
 const auto must=[&]{auto a=disk(),b=tree(lat);if(a!=b){for(auto& x:a)if(!b.count(x.first)||b[x.first]!=x.second)printf("  missing or different: %s\n",x.first.c_str());for(auto& x:b)if(!a.count(x.first))printf("  too much: %s\n",x.first.c_str());}CHECK(a==b);};
 while(!backup()){CHECK(mode=="cut");login();}
 must();CHECK(!en.failed);CHECK(!sf::exists(old));CHECK(!sf::exists(root/"BACKUP/NIGHTLY/UNFINISHED.TMP"));
 for(auto& x:tree(root))CHECK(x.second!="secret"&&x.second!="hash");
 if(mode!="cut"){
 // nothing changed: nothing copied (without dates on the Dell the contents are compared)
 CHECK(backup());CHECK(!en.copied&&!en.put_by&&!en.sent&&!en.failed);must();
 // a save of the same size, a new file, one gone, a renamed folder, a file where a folder was and the other way round
 save("C:\\USERS\\JOE\\DOCS\\Letter to Ruth.TXT","Dear Rudi");save("C:\\NEW.TXT","new");CHECK(fs.remove("C:\\USERS\\JOE\\EMPTY.TXT",false));CHECK(fs.remove("C:\\EMPTY FOLDER",true));save("C:\\EMPTY FOLDER","now a file");
 CHECK(backup());must();CHECK(!en.failed);CHECK(en.copied==3);
 {auto o=tree(old);bool ruth=false,empty=false;for(auto& x:o){ruth|=x.second=="Dear Ruth"&&x.first.find("USERS/JOE/DOCS/Letter to Ruth.TXT")!=std::string::npos;empty|=x.first.find("JOE/EMPTY.TXT")!=std::string::npos;}CHECK(ruth&&empty);}
 CHECK(fs.remove("C:\\EMPTY FOLDER",false));CHECK(fs.make_dirs("C:\\EMPTY FOLDER\\IN"));save("C:\\EMPTY FOLDER\\IN\\A.TXT","deep");CHECK(backup());must();
 // the copy was damaged by hand on the Dell: repaired
 sf::remove(lat/"NEW.TXT");sf::resize_file(lat/"USERS/JOE/SONG.WAV",1000);CHECK(backup());must();CHECK(en.copied==2);
 // a file saved while it is being copied: never a mixture
 save("C:\\USERS\\JOE\\SONG.WAV",big+"1");{int k=0;CHECK(backup(4096,[&]{if(++k==60)save("C:\\USERS\\JOE\\SONG.WAV",std::string(200000,'z'));}));}must();CHECK(!en.failed);
 // saved all the time: said, and the copy from before is still there
 save("C:\\USERS\\JOE\\SONG.WAV",big+"2");{int k=0;CHECK(backup(4096,[&]{if(++k%20==0)save("C:\\USERS\\JOE\\SONG.WAV",std::string(200000,char('a'+k/20%26)));}));}CHECK(en.failed==1&&strstr(en.why,"changed"));CHECK(slurp(lat/"USERS/JOE/SONG.WAV")==std::string(200000,'z'));
 CHECK(backup());must();
 // a name that is too long for the Dell: said, and everything else is copied
 {std::string d="C:";for(int i=0;i<4;++i)d+="\\"+std::string(60,char('A'+i));CHECK(fs.make_dirs(d.c_str()));CHECK(backup());CHECK(en.failed&&strstr(en.why,"too long"));std::string x=d;for(int i=0;i<4;++i){CHECK(fs.remove(x.c_str(),true));x.resize(x.rfind('\\'));}CHECK(backup());must();}
 }
 // many changes at random, with a broken line now and then
 std::mt19937 r(mode=="cut"?7:3);std::vector<std::string> dirs{"C:","C:\\USERS\\JOE","C:\\EMPTY FOLDER","C:\\D1","C:\\D1\\D2"};CHECK(fs.make_dirs("C:\\D1\\D2")&&fs.make_dirs("C:\\EMPTY FOLDER"));
 for(int night=0;night<60;++night){
  const auto before=tree(lat);
  for(int k=0;k<12;++k){const std::string p=dirs[r()%dirs.size()]+"\\F"+std::to_string(r()%9)+".DAT";const int id=fs.resolve(p.c_str());
   if(r()%4==0&&id>0){now+=3;CHECK(fs.remove(p.c_str(),false));}
   else if(r()%5==0&&id>0){const std::string q=dirs[r()%dirs.size()]+"\\F"+std::to_string(r()%9)+".DAT";if(fs.resolve(q.c_str())<0)CHECK(fs.rename(p.c_str(),q.c_str(),false,false));}
   else save(p.c_str(),std::string(r()%3?r()%50:r()%150000,char('a'+r()%26)));}
  int again=0;while(!backup(4096u<<(r()%5))){CHECK(mode=="cut"&&strstr(en.fatal,"stopped answering"));CHECK(++again<300);login();
   std::set<std::string> have;for(auto& x:tree(root/"BACKUP"))have.insert(x.second);for(auto& x:before)CHECK(have.count(x.second));}      // whatever broke, nothing that was backed up is gone
  must();CHECK(!en.failed);
  std::set<std::string> have;for(auto& x:tree(root/"BACKUP"))have.insert(x.second);for(auto& x:before)CHECK(have.count(x.second));}
 printf("%s: %u backups, all as they should be\n",mode.c_str(),runs);return 0;
}
