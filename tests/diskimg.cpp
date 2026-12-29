// Images of drive C (include/diskimg.hpp): a real JoeFS disk, an image over SMB against tests/smb_server.py, and put back on another disk that sits
// between two pieces of somebody else's drive, which must not change.   usage: diskimg PORT ROOT MODE   (MODE: plain, sign, full, cut)
#include "diskimg.hpp"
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
static jfs::Fs fs,two;static uint64_t now=1798000000;static uint64_t tick(){return now;}
static Tcp t;static smb::Client cl;static uint8_t work[70000],buf[65536],back[65536];static di::Maker mk;static di::Restorer rs;static int port;static std::vector<uint8_t> table;static sf::path root;static std::string mode;
static bool login(){if(t.fd>=0)close(t.fd);t.fd=-1;cl=smb::Client{};cl.tp=&t;cl.buf=work;cl.cap=sizeof work;cl.timeout_ms=4000;return t.open(port)&&cl.negotiate()&&cl.logon("joe","S3cret pass!")&&cl.tree_connect("127.0.0.1","files");}
static void sure_login(){for(int i=0;i<200;++i)if(login())return;CHECK(!"no login");}
static std::string slurp(const sf::path& p){std::ifstream f(p,std::ios::binary);return std::string(std::istreambuf_iterator<char>(f),{});}
static void spit(const sf::path& p,const std::string& s){std::ofstream f(p,std::ios::binary);f<<s;}
template<class F> std::map<std::string,std::string> all(F& f){std::map<std::string,std::string> r;static char p[1100];
 for(unsigned i=1;i<jfs::capacity;++i){const auto& e=f.entries()[i];if(!e.kind)continue;CHECK(f.path(i,p,sizeof p));std::string s=e.kind==2?"<DIR>":std::string(e.size,'\0');if(e.kind==1&&e.size)CHECK(f.read_at(i,0,s.data(),s.size()));s+="|"+std::string((const char*)e.reserved,32);r[p]=s;}
 return r;}
static bool make(const char* name,unsigned bytes=65536){
 fs.frozen=true;const uint64_t n=mk.look(&fs);table.assign(n+16,0xAA);mk.cl=&cl;mk.buf=buf;mk.begin(table.data(),name,now,"Tue Dec 29, 2:15 PM","0.110.0","TEST");unsigned last=0;
 while(mk.step(bytes)){CHECK(mk.percent()>=last&&mk.percent()<=100);last=mk.percent();}
 for(unsigned i=0;i<16;++i)CHECK(table[n+i]==0xAA);fs.frozen=false;return !mk.fatal;}
// The target: a drive with other people's data before and after the part that is drive C. Any touch outside is a failure.
struct Part{std::vector<uint8_t> b;uint64_t first,n;long left=-1;long writes=0;bool lie=false;
 Part(uint64_t f,uint64_t k,uint64_t behind):b((f+k+behind)*4096),first(f),n(k){std::mt19937_64 r(9);for(size_t i=0;i+8<=b.size();i+=8){uint64_t v=r();memcpy(&b[i],&v,8);}}
 std::string outside()const{return std::string(b.begin(),b.begin()+long(first*4096))+std::string(b.begin()+long((first+n)*4096),b.end());}
 static bool rd(void* p,uint64_t k,void* o){auto& m=*(Part*)p;CHECK(k<m.n);memcpy(o,&m.b[(m.first+k)*4096],4096);return true;}
 static bool wr(void* p,uint64_t k,const void* i){auto& m=*(Part*)p;CHECK(k<m.n);++m.writes;if(m.left>=0&&m.left--==0)return m.left=0,false;memcpy(&m.b[(m.first+k)*4096],i,4096);if(m.lie&&m.writes==40)m.b[(m.first+k)*4096+5]^=1;return true;}
 static bool fl(void*){return true;}
 static bool rn(void* p,uint64_t k,unsigned c,void* o){CHECK(c<=16);for(unsigned i=0;i<c;++i)if(!rd(p,k+i,(uint8_t*)o+i*4096))return false;return true;}
 static bool wn(void* p,uint64_t k,unsigned c,const void* o){CHECK(c<=16);for(unsigned i=0;i<c;++i)if(!wr(p,k+i,(const uint8_t*)o+i*4096))return false;return true;}
 jfs::Device dev(){return {this,rd,wr,fl,rn,wn};}};
static std::vector<uint8_t> table2;static int breaks=0;
static bool open_image(const std::string& f,Part& p){rs.cl=&cl;rs.buf=buf;rs.back=back;rs.fatal=nullptr;rs.phase=di::Restorer::IDLE;if(!rs.head(f.c_str()))return false;table2.assign(rs.h.table_bytes,0);return rs.begin(f.c_str(),table2.data(),p.dev(),p.n);}
static bool restore(const std::string& f,Part& p){
 const auto go=[&]{for(;;){while(rs.step()){}if(!rs.fatal)return true;if(!strstr(rs.fatal,"stopped answering"))return false;++breaks;do sure_login();while(!rs.again()&&strstr(rs.fatal,"stopped answering"));if(rs.fatal)return false;}};
 while(!open_image(f,p)){if(!strstr(rs.fatal,"stopped answering"))return false;++breaks;sure_login();}
 CHECK(!p.writes);if(!go())return false;CHECK(rs.ready_to_write()&&!p.writes);return go()&&rs.phase==di::Restorer::DONE;}
static void save(const std::string& p,const std::string& s){now+=3;CHECK(fs.store_text(p.c_str(),s.data(),s.size()));}
int main(int argc,char** argv){
 CHECK(argc==4);port=atoi(argv[1]);root=argv[2];mode=argv[3];
 static Mem m(40000);fs.clock=tick;CHECK(fs.format_blank(m.dev())&&fs.mount(m.dev()));std::mt19937 r(11);
 CHECK(fs.grow(38000)&&fs.more_files());
 for(int d=0;d<8;++d)CHECK(fs.make_dirs(("C:\\D"+std::to_string(d)+"\\IN").c_str()));
 for(int i=0;i<500;++i){std::string s(r()%60000,'\0');for(auto& c:s)c=char(r());save("C:\\D"+std::to_string(r()%8)+"\\F"+std::to_string(i%330),s);if(i%5==0){std::string v="C:\\D"+std::to_string(r()%8)+"\\F"+std::to_string(r()%330);if(fs.resolve(v.c_str())>0)CHECK(fs.protected_delete(v.c_str(),now)||strstr(fs.error,"FULL"));}
  if(i==250){now+=20*86400;CHECK(fs.cleanup(now));}}
 now+=20*86400;CHECK(fs.cleanup(now));for(int i=0;i<40;i+=2){for(int d=0;d<8;++d){const std::string v="C:\\D"+std::to_string(d)+"\\F"+std::to_string(i);if(fs.resolve(v.c_str())>0){now+=5;CHECK(fs.protected_delete(v.c_str(),now));break;}}if(i==18){now+=20*86400;CHECK(fs.cleanup(now));}}      // some that can still be brought back, and some with only a note left
 sure_login();const auto want=all(fs);
 if(mode=="full"){CHECK(!make("A.IMG"));CHECK(strstr(mk.fatal,"full"));CHECK(sf::is_empty(root/"BACKUP/IMAGES"));printf("a full disk is said, nothing stays behind\n");return 0;}
 int tries=1;while(!make("A.IMG",16384)){CHECK(mode=="cut"&&strstr(mk.fatal,"stopped answering"));CHECK(!sf::exists(root/"BACKUP/IMAGES/A.IMG"));++tries;CHECK(tries<400);sure_login();}
 const std::string file="BACKUP\\IMAGES\\A.IMG";const sf::path real=root/"BACKUP/IMAGES/A.IMG";CHECK(sf::exists(real)&&!sf::exists(root/"BACKUP/IMAGES/UNFINISHED.TMP"));CHECK(all(fs)==want);
 // while it is made nothing may change
 fs.frozen=true;CHECK(!fs.store_text("C:\\X","x",1)&&strstr(fs.error,"HOLDS STILL"));CHECK(!fs.make_dirs("C:\\Y")&&!fs.remove("C:\\D1\\IN",true)&&!fs.grow(39000)&&!fs.cleanup(now+9999999));fs.frozen=false;CHECK(all(fs)==want);
 {Part p(700,39000,300);const auto around=p.outside();const long before=long(p.b.size());CHECK(restore(file,p));CHECK(p.outside()==around&&long(p.b.size())==before);CHECK(two.mount(p.dev()));CHECK(all(two)==want);
  for(unsigned k=0;k<2;++k)CHECK(two.valid[k]&&two.super_valid[k]);
  unsigned rec=0;for(unsigned i=0;i<jfs::recovery_capacity;++i){const auto& a=fs.recovery()[i];const auto& b=two.recovery()[i];CHECK(!memcmp(&a,&b,sizeof a));if(a.file.kind){++rec;for(uint64_t k=0;k<a.file.blocks;++k){uint8_t x[4096],y[4096];CHECK(fs.read(a.file.start+k,x)&&two.read(a.file.start+k,y)&&!memcmp(x,y,4096));}}}CHECK(rec>5);
  unsigned old=0;for(unsigned i=0;i<jfs::tomb_capacity;++i){jfs::Tomb o;if(fs.tomb_info(i,o)&&fs.tomb_intact(o)){++old;for(uint64_t k=0;k<o.blocks;++k){uint8_t x[4096],y[4096];CHECK(fs.read(o.start+k,x)&&two.read(o.start+k,y)&&!memcmp(x,y,4096));}}}CHECK(old>0);
  two.clock=tick;CHECK(two.store_text("C:\\NEW","new",3));                 // and it is a drive one can go on with
  printf("%s: made after %d tries, put back with %d broken lines; %llu of %llu blocks, %u deleted and %u older files too\n",mode.c_str(),tries,breaks,(unsigned long long)rs.h.used,(unsigned long long)rs.h.disk_blocks,rec,old);}
 if(mode!="plain")return 0;
 // the drive fails, or the power goes, after any number of blocks: it is never taken for a good drive, and doing it again works
 for(long k:{0l,1l,2l,3l,50l,777l,long(rs.h.used)-1,long(rs.h.used),long(rs.h.used)+1,long(rs.h.used)+2,long(rs.h.used)+3}){Part p(10,38000,10);const auto around=p.outside();std::copy(m.b.begin(),m.b.begin()+38000l*4096,p.b.begin()+10*4096);
  p.left=k;const bool ok=restore(file,p);const bool mounts=two.mount(p.dev());p.left=-1;
  if(ok)CHECK(all(two)==want);else if(mounts)CHECK(all(two)==want);        // either not a drive at all, or a whole one
  p.writes=0;CHECK(restore(file,p)&&two.mount(p.dev())&&all(two)==want&&p.outside()==around);}
 {Part p(10,38000,10);p.lie=true;CHECK(!restore(file,p)&&strstr(rs.fatal,"did not take"));}
 {Part p(10,37999,10);CHECK(!restore(file,p)&&strstr(rs.fatal,"smaller")&&!p.writes);}
 // damaged images: found before anything is written
 const std::string good=slurp(real);int found=0;for(int i=0;i<60;++i){std::string x=good;const size_t at=i<20?r()%4096:i<30?x.size()-1-r()%200:r()%x.size();x[at]=char(x[at]^(1+r()%255));spit(real,x);Part p(5,38000,5);if(!restore(file,p)){++found;CHECK(!p.writes);}else CHECK(two.mount(p.dev())&&all(two)==want);}CHECK(found==60);
 for(size_t cut:{size_t(0),size_t(100),size_t(4096),good.size()/2,good.size()-1}){spit(real,good.substr(0,cut));Part p(5,38000,5);CHECK(!restore(file,p)&&!p.writes);}
 {std::string x=good;di::Head h;memcpy(&h,x.data(),4096);h.whole=0;h.crc=di::head_crc(h);memcpy(x.data(),&h,4096);spit(real,x);Part p(5,38000,5);CHECK(!restore(file,p)&&strstr(rs.fatal,"never finished"));}
 // an image that lies about where things go, with every checksum right
 for(int k=0;k<4;++k){std::string x=good;di::Head h;memcpy(&h,x.data(),4096);auto* q=(di::Run*)(void*)&x[h.table_at];if(k==0)q[1].start=1ull<<40;if(k==1)q[1].start=0;if(k==2)q[0].start=1;if(k==3)q[h.runs-1].count=~0ull;h.table_crc=jfs::crc(q,h.table_bytes);h.crc=di::head_crc(h);memcpy(x.data(),&h,4096);spit(real,x);Part p(5,38000,5);CHECK(!restore(file,p)&&!p.writes);}
 printf("damaged, short, unfinished and lying images refused before a byte is written; stopped anywhere, never a bad drive\n");return 0;}
