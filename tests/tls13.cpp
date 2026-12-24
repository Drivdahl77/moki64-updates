// Host test for include/tls13.hpp: a small client for tests/tls13_test.py.
//   tls13 PORT NAME anchors.der KEY ... : see main. Prints: ERROR n   or   OK bytes fnv-of-the-page suite
#include "tls13.hpp"
#include <arpa/inet.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>
#include <vector>
static std::vector<unsigned char> dn,key_a,key_b;
static br_x509_trust_anchor anchor(const char* file){
 std::vector<unsigned char> der(65536);FILE* f=fopen(file,"rb");der.resize(fread(der.data(),1,der.size(),f));fclose(f);
 br_x509_decoder_context d;br_x509_decoder_init(&d,[](void*,const void* p,size_t n){dn.insert(dn.end(),(const unsigned char*)p,(const unsigned char*)p+n);},nullptr);
 br_x509_decoder_push(&d,der.data(),der.size());br_x509_pkey* k=br_x509_decoder_get_pkey(&d);
 br_x509_trust_anchor t{};t.dn.data=dn.data();t.dn.len=dn.size();t.flags=BR_X509_TA_CA;t.pkey=*k;
 if(k->key_type==BR_KEYTYPE_RSA){key_a.assign(k->key.rsa.n,k->key.rsa.n+k->key.rsa.nlen);key_b.assign(k->key.rsa.e,k->key.rsa.e+k->key.rsa.elen);t.pkey.key.rsa.n=key_a.data();t.pkey.key.rsa.e=key_b.data();}
 else{key_a.assign(k->key.ec.q,k->key.ec.q+k->key.ec.qlen);t.pkey.key.ec.q=key_a.data();}
 return t;
}
int main(int argc,char** argv){
 // PORT NAME ANCHOR REQUEST [chunk: read this many bytes at a time] [flip: spoil the byte at this place in what the site sends]
 if(argc<5)return 2;
 const int chunk=argc>5?atoi(argv[5]):65536;const long flip=argc>6?atol(argv[6]):-1;
 br_x509_trust_anchor t=anchor(argv[3]);
 static tls13::Client c;unsigned char seed[64];if(getrandom(seed,64,0)!=64)return 2;
 const time_t now=time(nullptr);c.start(argv[2],&t,1,uint32_t(now/86400+719528),uint32_t(now%86400),seed,64);
 int s=socket(AF_INET,SOCK_STREAM,0);sockaddr_in a{};a.sin_family=AF_INET;a.sin_port=htons(uint16_t(atoi(argv[1])));a.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
 if(connect(s,(sockaddr*)&a,sizeof a)){printf("ERROR connect\n");return 1;}
 timeval wait{2,0};setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&wait,sizeof wait);                 // a spoiled length: both sides wait for each other
 std::string req=std::string("GET ")+argv[4]+" HTTP/1.0\r\n\r\n";size_t asked=0,got=0;uint64_t sum=14695981039346656037ull;long at=0;std::vector<unsigned char> buf(size_t(chunk)+0);
 auto page=[&](const uint8_t* p,size_t n){got+=n;for(size_t i=0;i<n;++i)sum=(sum^p[i])*1099511628211ull;};
 for(;;){
  while(asked<req.size()){const size_t k=c.write(req.data()+asked,req.size()-asked);if(!k)break;asked+=k;}
  while(c.out_n){const ssize_t k=send(s,c.out,c.out_n,MSG_NOSIGNAL);if(k<=0)break;c.sent(size_t(k));}
  if(c.step==tls13::Client::Closed)break;
  const ssize_t k=recv(s,buf.data(),buf.size(),0);if(k<0){if(!c.error)c.error=-1;break;}
  if(!k)break;
  if(flip>=at&&flip<at+k)buf[size_t(flip-at)]^=1;
  at+=k;
  c.feed(buf.data(),size_t(k),page);
 }
 close(s);
 if(c.error||!asked)printf("ERROR %d after %zu\n",c.error,got);else printf("OK %zu %016llx %x %s\n",got,(unsigned long long)sum,c.suite,c.step==tls13::Client::Closed?"closed":"cut");
 return 0;
}
