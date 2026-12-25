// Host test client for include/smb.hpp: talks to tests/smb_server.py over a real TCP socket.
// usage: smb_host PORT USER PASSWORD
#include "smb.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <ctime>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <poll.h>
static int bad=0;
#define CHECK(c) do{if(!(c)){std::printf("FAIL line %d: %s (status %08x)\n",__LINE__,#c,cl.status);++bad;}}while(0)
struct Tcp:smb::Transport{
 int fd=-1;
 bool open(int port){fd=socket(AF_INET,SOCK_STREAM,0);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(uint16_t(port));inet_pton(AF_INET,"127.0.0.1",&a.sin_addr);return connect(fd,(sockaddr*)&a,sizeof a)==0;}
 bool send(const uint8_t* d,unsigned n) override{unsigned o=0;while(o<n){ssize_t k=::send(fd,d+o,n-o,0);if(k<=0)return false;o+=unsigned(k);}return true;}
 bool all(uint8_t* p,unsigned n,unsigned ms){unsigned o=0;while(o<n){pollfd pf{fd,POLLIN,0};if(poll(&pf,1,int(ms))<=0)return false;ssize_t k=::recv(fd,p+o,n-o,0);if(k<=0)return false;o+=unsigned(k);}return true;}
 int recv(uint8_t* out,unsigned cap,unsigned ms) override{uint8_t h[4];if(!all(h,4,ms))return -1;unsigned n=(h[1]<<16)|(h[2]<<8)|h[3];if(n>cap)return -1;if(!all(out,n,ms))return -1;return int(n);}
 uint64_t now100ns() override{return (uint64_t(time(nullptr))+11644473600ull)*10000000ull;}
 void random(uint8_t* o,unsigned n) override{for(unsigned i=0;i<n;++i)o[i]=uint8_t(rand());}
};
int main(int argc,char** argv){(void)argc;
 const int port=atoi(argv[1]);const char* user=argv[2];const char* pass=argv[3];
 static uint8_t work[70000];
 // wrong password first
 {Tcp t;smb::Client cl;cl.tp=&t;cl.buf=work;cl.cap=sizeof work;CHECK(t.open(port));CHECK(cl.negotiate());CHECK(cl.dialect==0x210);
  CHECK(!cl.logon(user,"not-the-password"));CHECK(cl.status==smb::ST_LOGON_FAILURE);close(t.fd);}
 Tcp t;smb::Client cl;cl.tp=&t;cl.buf=work;cl.cap=sizeof work;
 CHECK(t.open(port));CHECK(cl.negotiate());CHECK(cl.logon(user,pass));CHECK(cl.tree_connect("127.0.0.1","nope")==false&&cl.status==smb::ST_BAD_SHARE);
 CHECK(cl.tree_connect("127.0.0.1","files"));
 // list the root
 std::vector<std::string> names;
 CHECK(cl.list("",[&](const smb::DirEntry& d){names.push_back(std::string(d.dir?"[":"")+d.name+(d.dir?"]":"")+" "+std::to_string(d.size));return true;}));
 for(auto& n:names)std::printf("LIST %s\n",n.c_str());
 // read a file in pieces
 smb::FileId id;uint64_t size=0;
 CHECK(cl.create("hello.txt",0x00120089u,1,0x40,0,id,&size));std::printf("SIZE hello.txt %llu\n",(unsigned long long)size);
 std::string got;uint8_t blk[70000];for(;;){int n=cl.read(id,got.size(),blk,20000);if(n<=0){CHECK(n==0);break;}got.append((char*)blk,size_t(n));}
 CHECK(cl.close(id));std::printf("READ %zu %s\n",got.size(),got.substr(0,12).c_str());
 // missing file
 CHECK(!cl.create("absent.txt",0x00120089u,1,0x40,0,id)&&cl.status==smb::ST_NOT_FOUND);
 // write a new file (200000 bytes, written in max_write pieces) and a unicode name
 std::string payload;for(unsigned i=0;i<200000;++i)payload+=char('A'+i%26);
 CHECK(cl.create("new \xc3\xa9.bin",0x00120116u,5,0x40,0x80,id));
 for(size_t off=0;off<payload.size();){int n=cl.write(id,off,(const uint8_t*)payload.data()+off,unsigned(payload.size()-off));if(n<=0){CHECK(n>0);break;}off+=size_t(n);}
 CHECK(cl.close(id));
 // folders
 CHECK(cl.make_folder("sub"));CHECK(cl.make_folder("sub/inner"));
 names.clear();CHECK(cl.list("sub",[&](const smb::DirEntry& d){names.push_back(d.name);return true;}));std::printf("SUB %zu %s\n",names.size(),names.empty()?"":names[0].c_str());
 CHECK(cl.remove("sub/inner",true));CHECK(cl.remove("sub",true));
 // 0.89.0: new names, other folders, and copies the server makes itself
 CHECK(cl.make_folder("a"));CHECK(cl.make_folder("b"));
 {auto make=[&](const char* n,size_t k){smb::FileId f;CHECK(cl.create(n,0x00120116u,5,0x40,0x80,f));for(size_t o=0;o<k;){int w=cl.write(f,o,(const uint8_t*)payload.data()+o%1000,unsigned(k-o>65536?65536:k-o));CHECK(w>0);if(w<=0)break;o+=size_t(w);}CHECK(cl.close(f));};
  make("a/one.wav",3500001);make("a/two.wav",10);
  CHECK(!cl.rename("a/one.wav","a/two.wav")&&cl.status==smb::ST_EXISTS);
  CHECK(!cl.rename("a/none.wav","a/x.wav")&&cl.status==smb::ST_NOT_FOUND);
  CHECK(cl.rename("a/two.wav","b/\xc3\xa9 two.wav"));CHECK(cl.rename("a/one.wav","a/One.wav"));CHECK(cl.rename("a/One.wav","a/1"));
  std::string longest(400,'n');CHECK(!cl.rename("a/1",longest.c_str())&&cl.status==smb::ST_BAD_NAME);CHECK(!cl.create(longest.c_str(),0x00120089u,1,0x40,0,id)&&cl.status==smb::ST_BAD_NAME);
  smb::FileId x,y;uint64_t n=0,at=0;uint8_t key24[24];CHECK(cl.create("a/1",0x00120089u,1,0x40,0,x,&n)&&n==3500001);CHECK(cl.create("b/copy",0x0012019Fu,2,0x40,0x80,y));
  if(argc>4){CHECK(!cl.copy_key(x,key24));CHECK(cl.status!=0xffffffffu);CHECK(cl.read(x,0,blk,10)==10);}   // a server that cannot: the connection lives on
  else{CHECK(cl.copy_key(x,key24));while(at<n){int64_t k=cl.copy_chunks(key24,y,at,n-at);CHECK(k>0);if(k<=0)break;at+=uint64_t(k);}}
  CHECK(cl.close(x));CHECK(cl.close(y));CHECK(!cl.create("b/copy",0x0012019Fu,2,0x40,0x80,y)&&cl.status==smb::ST_EXISTS);
  if(argc<=4){std::string p1,p2;for(auto f:{"a/1","b/copy"}){auto& p=p1.empty()?p1:p2;CHECK(cl.create(f,0x00120089u,1,0x40,0,x,&n)&&n==3500001);for(;;){int k=cl.read(x,p.size(),blk,65536);if(k<=0)break;p.append((char*)blk,size_t(k));}cl.close(x);}CHECK(p1==p2&&p1.size()==3500001);}
  CHECK(cl.rename("a","b/inside"));CHECK(cl.remove("b/inside/1",false));CHECK(cl.remove("b/inside",true));CHECK(cl.remove("b/copy",false));CHECK(cl.remove("b/\xc3\xa9 two.wav",false));CHECK(cl.remove("b",true));}
 CHECK(cl.remove("hello.txt",false));
 CHECK(cl.tree_disconnect());CHECK(cl.logoff());close(t.fd);
 std::printf(bad?"SMB host test FAILED\n":"SMB host test finished\n");return bad;
}
