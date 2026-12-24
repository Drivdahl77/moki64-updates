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
 CHECK(cl.remove("hello.txt",false));
 CHECK(cl.tree_disconnect());CHECK(cl.logoff());close(t.fd);
 std::printf(bad?"SMB host test FAILED\n":"SMB host test finished\n");return bad;
}
