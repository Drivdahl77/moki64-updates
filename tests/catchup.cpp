// After an image: the newer files from the nightly backup (include/catchup.hpp), with real JoeFS disks against tests/smb_server.py.
// usage: catchup PORT ROOT MODE   (MODE: plain, sign, cut)
#include "catchup.hpp"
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
static unsigned runs=0;
static bool backup(unsigned piece=65536,const std::function<void()>& between={}){
 char w[32];snprintf(w,sizeof w,"2026-12-29 %06u",++runs);en.fs=&fs;en.cl=&cl;en.item=items;en.item_most=9000;en.buf=buf;en.begin(w,now);
 unsigned long k=0;while(en.step(piece)){if(between)between();CHECK(++k<5000000);}return !en.fatal;}
static void save(const char* p,const std::string& s){now+=3;CHECK(fs.store_text(p,s.data(),s.size()));}

static nb::CatchUp cu;static nb::Node nodes[8000];static nb::Item its[9000];static uint8_t cbuf[65536];
struct Cut{Mem* m;long left=-1;};                                             // the power goes after so many writes
static bool crd(void* p,uint64_t k,void* o){return Mem::rd(((Cut*)p)->m,k,o);}
static bool cwr(void* p,uint64_t k,const void* i){auto& c=*(Cut*)p;if(c.left==0)return false;if(c.left>0)--c.left;return Mem::wr(c.m,k,i);}
static bool cfl(void* p){return ((Cut*)p)->left!=0;}
static bool pass(uint64_t made,bool bring){cu.fs=&fs;cu.cl=&cl;cu.item=its;cu.item_most=9000;cu.node=nodes;cu.node_most=8000;cu.buf=cbuf;return cu.look(made)&&cu.run(bring,[]{});}
static std::map<std::string,std::string> all(){std::map<std::string,std::string> r;static char p[1100];for(unsigned i=1;i<jfs::capacity;++i){const auto& e=fs.entries()[i];if(e.kind!=1)continue;CHECK(fs.path(i,p,sizeof p));std::string n=p+3;for(auto& c:n)if(c=='\\')c='/';std::string s(e.size,'\0');if(e.size)CHECK(fs.read_at(i,0,s.data(),s.size()));r[n]=s;}return r;}
int main(int argc,char** argv){
 if(argc<4)return 2;
 port=atoi(argv[1]);const sf::path root=argv[2],lat=root/"BACKUP/NIGHTLY/LATEST";const std::string mode=argv[3];const bool cut=mode=="cut";std::mt19937 r(11);
 static Mem m(32768);static Cut c{&m};const jfs::Device dev{&c,crd,cwr,cfl};fs.clock=tick;CHECK(fs.format_blank(dev)&&fs.mount(dev));login();
 const auto night=[&]{while(!backup()){CHECK(cut);login();}};
 const auto relog=[&]{CHECK(cut);login();};
 const auto count=[&](uint64_t made){while(!pass(made,false))relog();return cu.files;};
 const auto bring=[&](uint64_t made){while(!pass(made,true))relog();return cu.files;};
 CHECK(count(now)==0&&!cu.failed);                                            // no nightly backup at all
 for(const char* d:{"C:\\SYSTEM","C:\\USERS\\JOE\\BOOK","C:\\TEMP","C:\\D"})CHECK(fs.make_dirs(d));
 save("C:\\SYSTEM\\USERS.TXT","accounts");save("C:\\SMB.KEY","key");save("C:\\USERS\\JOE\\BOOK\\One.TXT","first");save("C:\\USERS\\JOE\\BOOK\\Two.TXT","second");save("C:\\GONE.TXT","deleted before the image");night();
 // deleted and changed after the nightly backup, before the image: the image knows better
 CHECK(fs.remove("C:\\GONE.TXT",false));save("C:\\USERS\\JOE\\BOOK\\Two.TXT","second, better");now+=50;uint64_t made=now;std::vector<uint8_t> image=m.b;now+=50;
 CHECK(count(made)==0);
 // no whole nightly backup after the image, but one that was stopped: what it has that is younger comes
 {save("C:\\YOUNG.TXT","young");en.fs=&fs;while(true){en.begin("2026-12-29 x",now);en.cl=&cl;while(en.step(65536)&&en.phase!=nb::Engine::MARK);if(!en.fatal)break;relog();}
  m.b=image;CHECK(fs.mount(dev));CHECK(bring(made)==1);CHECK(all()["YOUNG.TXT"]=="young");CHECK(all().count("GONE.TXT")==0);m.b=image;CHECK(fs.mount(dev));}
 // days go by
 save("C:\\USERS\\JOE\\BOOK\\One.TXT","first, changed");save("C:\\USERS\\JOE\\BOOK\\Three.TXT","new");save("C:\\USERS\\JOE\\NEW FOLDER.TXT","x");CHECK(fs.make_dirs("C:\\USERS\\JOE\\DEEP\\DEEPER\\DEEPEST"));save("C:\\USERS\\JOE\\DEEP\\DEEPER\\DEEPEST\\Song.WAV",std::string(700001,'s'));save("C:\\USERS\\JOE\\EMPTY.TXT","");
 CHECK(fs.rename("C:\\USERS\\JOE\\BOOK\\Two.TXT","C:\\USERS\\JOE\\BOOK\\Renamed.TXT",false,false));night();const auto want=all();
 if(!sf::exists(lat/"SYSTEM"))sf::create_directories(lat/"SYSTEM");
 for(const char* f:{"SYSTEM/USERS.TXT","SMB.KEY","SYSTEM/NIGHTLY.TXT"}){std::ofstream(lat/f)<<"planted";}
 sf::create_directories(lat/"TEMP");std::ofstream(lat/"TEMP/X.TXT")<<"planted";
 m.b=image;CHECK(fs.mount(dev));const auto old=all();
 const unsigned n=count(made);CHECK(n==6&&!cu.failed);CHECK(all()==old);      // counting changes nothing
 // the power goes at any place: always a drive that mounts, each file whole, old or new; then once more
 for(int k=0;k<(cut?40:150);++k){m.b=image;c.left=-1;CHECK(fs.mount(dev));c.left=long(r()%450);pass(made,true);if(cl.status==0xffffffffu)relog();c.left=-1;CHECK(fs.mount(dev));
  for(auto& x:all()){const bool a=old.count(x.first)&&old.at(x.first)==x.second,b=want.count(x.first)&&want.at(x.first)==x.second;CHECK(a||b);}
  bring(made);CHECK(!cu.failed);auto h=all();for(auto& x:want)CHECK(h.count(x.first)&&h[x.first]==x.second);
  CHECK(h.size()==want.size()+1&&h["USERS/JOE/BOOK/Two.TXT"]=="second, better");CHECK(h["SYSTEM/USERS.TXT"]=="accounts"&&h["SMB.KEY"]=="key");CHECK(count(made)==0);}
 CHECK(fs.clock==tick);
 sf::remove(lat/"SYSTEM/USERS.TXT");sf::remove(lat/"SMB.KEY");sf::remove(lat/"SYSTEM/NIGHTLY.TXT");sf::remove_all(lat/"TEMP");
 // the nightly backup after it: the dates are right, so only the old name that came with the image is new to it
 night();if(!cut)CHECK(en.copied==1&&!en.put_by&&!en.failed);
 // a folder where a file should go, and a drive that is full: said, and nothing else is hurt
 m.b=image;CHECK(fs.mount(dev));CHECK(fs.make_dirs("C:\\USERS\\JOE\\EMPTY.TXT"));bring(made);CHECK(cu.failed==1&&strstr(cu.why,"folder with its name"));CHECK(all().count("USERS/JOE/DEEP/DEEPER/DEEPEST/Song.WAV"));
 m.b=image;CHECK(fs.mount(dev));{int k=0;while(fs.store_text(("C:\\D\\F"+std::to_string(k++)).c_str(),std::string(400000,'f').data(),400000));}
 bring(made);CHECK(cu.failed>=1);CHECK(all()["USERS/JOE/BOOK/One.TXT"]=="first, changed"||cu.failed>1);CHECK(fs.mount(dev));
 // at random: image somewhere, nights after it, and the result is LATEST plus what the image alone has
 for(int g=0;g<(cut?6:25);++g){
  std::fill(m.b.begin(),m.b.end(),0);CHECK(fs.format_blank(dev)&&fs.mount(dev));sf::remove_all(root/"BACKUP");const std::vector<std::string> dirs{"C:","C:\\A","C:\\A\\B"};CHECK(fs.make_dirs("C:\\A\\B"));uint64_t mk=0;std::vector<uint8_t> im;
  const auto stir=[&]{for(int k=0;k<15;++k){const std::string p=dirs[r()%3]+"\\F"+std::to_string(r()%12)+".DAT";if(r()%4==0&&fs.resolve(p.c_str())>0){now+=3;CHECK(fs.remove(p.c_str(),false));}else save(p.c_str(),std::string(r()%90000,char('a'+r()%26)));}now+=10;};
  stir();night();now+=10;stir();mk=now;im=m.b;now+=10;for(int k=0;k<3;++k){stir();night();now+=10;}
  const auto end=all();m.b=im;CHECK(fs.mount(dev));const auto start=all();bring(mk);CHECK(!cu.failed);const auto h=all();
  for(auto& x:end)CHECK(h.count(x.first)&&h.at(x.first)==x.second);for(auto& x:h)CHECK(end.count(x.first)||(start.count(x.first)&&start.at(x.first)==x.second));}
 printf("%s: the newer files are back, whole and with their dates\n",mode.c_str());return 0;
}
