// MD4, MD5, HMAC-MD5, SHA-256, HMAC-SHA256 against standard vectors and Python's hashlib/hmac (the test prints, Python compares).
#include "smbcrypto.hpp"
#include <cstdio>
#include <cstring>
#include <string>
static void hex(const uint8_t* p,unsigned n){for(unsigned i=0;i<n;++i)std::printf("%02x",p[i]);}
int main(){
 const char* msgs[]={"","abc","The quick brown fox jumps over the lazy dog","12345678901234567890123456789012345678901234567890123456789012345678901234567890"};
 for(const char* m:msgs){
  uint8_t o[32];std::printf("md4 %zu ",strlen(m));smbc::Md4::hash((const uint8_t*)m,strlen(m),o);hex(o,16);std::printf("\n");
  std::printf("md5 %zu ",strlen(m));smbc::Md5::hash((const uint8_t*)m,strlen(m),o);hex(o,16);std::printf("\n");
  smbc::Sha256 s;smbc::sha256_init(s);smbc::sha256_update(s,(const uint8_t*)m,strlen(m));smbc::sha256_final(s,o);std::printf("sha256 %zu ",strlen(m));hex(o,32);std::printf("\n");
  smbc::hmac_md5((const uint8_t*)"Jefe",4,(const uint8_t*)m,strlen(m),o);std::printf("hmacmd5 %zu ",strlen(m));hex(o,16);std::printf("\n");
  smbc::hmac_sha256((const uint8_t*)"Jefe",4,(const uint8_t*)m,strlen(m),o);std::printf("hmacsha256 %zu ",strlen(m));hex(o,32);std::printf("\n");
 }
 std::string big(300,'k'),data(1000,'d');uint8_t o[32];
 smbc::hmac_md5((const uint8_t*)big.data(),big.size(),(const uint8_t*)data.data(),data.size(),o);std::printf("hmacmd5long ");hex(o,16);std::printf("\n");
 smbc::hmac_sha256((const uint8_t*)big.data(),big.size(),(const uint8_t*)data.data(),data.size(),o);std::printf("hmacsha256long ");hex(o,32);std::printf("\n");
 return 0;
}
