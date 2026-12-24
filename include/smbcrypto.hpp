#pragma once
// MD4, MD5, SHA-256 and the HMACs that SMB2 needs (0.48.0): NTLMv2 logon and SMB2 message signing. Freestanding, no tables
// beyond the constants. Tested against standard vectors and Python's hashlib (tests/smbcrypto.cpp).
#include <stdint.h>
#include <stddef.h>
namespace smbc{
inline uint32_t rol(uint32_t x,unsigned n){return (x<<n)|(x>>(32-n));}
inline uint32_t ror(uint32_t x,unsigned n){return (x>>n)|(x<<(32-n));}
inline void put_le32(uint8_t* p,uint32_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);p[2]=uint8_t(v>>16);p[3]=uint8_t(v>>24);}
inline uint32_t get_le32(const uint8_t* p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
// ---- MD4 / MD5 share the 64-byte little-endian block layout ----------------------------------------------
struct Md{uint32_t h[4];uint64_t len;uint8_t buf[64];unsigned n;};
inline void md4_block(uint32_t h[4],const uint8_t* p){
 uint32_t x[16];for(unsigned i=0;i<16;++i)x[i]=get_le32(p+4*i);
 uint32_t a=h[0],b=h[1],c=h[2],d=h[3];
 auto F=[](uint32_t x,uint32_t y,uint32_t z){return (x&y)|(~x&z);};
 auto G=[](uint32_t x,uint32_t y,uint32_t z){return (x&y)|(x&z)|(y&z);};
 auto H=[](uint32_t x,uint32_t y,uint32_t z){return x^y^z;};
 const unsigned s1[4]={3,7,11,19},s2[4]={3,5,9,13},s3[4]={3,9,11,15};
 for(unsigned i=0;i<16;++i){uint32_t t=a+F(b,c,d)+x[i];t=rol(t,s1[i%4]);a=d;d=c;c=b;b=t;}
 const unsigned o2[16]={0,4,8,12,1,5,9,13,2,6,10,14,3,7,11,15};
 for(unsigned i=0;i<16;++i){uint32_t t=a+G(b,c,d)+x[o2[i]]+0x5a827999u;t=rol(t,s2[i%4]);a=d;d=c;c=b;b=t;}
 const unsigned o3[16]={0,8,4,12,2,10,6,14,1,9,5,13,3,11,7,15};
 for(unsigned i=0;i<16;++i){uint32_t t=a+H(b,c,d)+x[o3[i]]+0x6ed9eba1u;t=rol(t,s3[i%4]);a=d;d=c;c=b;b=t;}
 h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;
}
inline void md5_block(uint32_t h[4],const uint8_t* p){
 static const uint32_t K[64]={0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
  0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
  0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
  0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391};
 static const unsigned S[64]={7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21};
 uint32_t m[16];for(unsigned i=0;i<16;++i)m[i]=get_le32(p+4*i);
 uint32_t a=h[0],b=h[1],c=h[2],d=h[3];
 for(unsigned i=0;i<64;++i){
  uint32_t f;unsigned g;
  if(i<16){f=(b&c)|(~b&d);g=i;}else if(i<32){f=(d&b)|(~d&c);g=(5*i+1)%16;}else if(i<48){f=b^c^d;g=(3*i+5)%16;}else{f=c^(b|~d);g=(7*i)%16;}
  const uint32_t t=d;d=c;c=b;b=b+rol(a+f+K[i]+m[g],S[i]);a=t;
 }
 h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;
}
template<void(*Block)(uint32_t*,const uint8_t*)> struct MdT{
 static void init(Md& s){s.h[0]=0x67452301u;s.h[1]=0xefcdab89u;s.h[2]=0x98badcfeu;s.h[3]=0x10325476u;s.len=0;s.n=0;}
 static void update(Md& s,const uint8_t* p,size_t n){
  s.len+=n;while(n){size_t t=64-s.n;if(t>n)t=n;for(size_t i=0;i<t;++i)s.buf[s.n+i]=p[i];s.n+=unsigned(t);p+=t;n-=t;if(s.n==64){Block(s.h,s.buf);s.n=0;}}
 }
 static void final(Md& s,uint8_t out[16]){
  const uint64_t bits=s.len*8;const uint8_t one=0x80,zero=0;update(s,&one,1);while(s.n!=56)update(s,&zero,1);
  uint8_t l[8];for(unsigned i=0;i<8;++i)l[i]=uint8_t(bits>>(8*i));update(s,l,8);
  for(unsigned i=0;i<4;++i)put_le32(out+4*i,s.h[i]);
 }
 static void hash(const uint8_t* p,size_t n,uint8_t out[16]){Md s;init(s);update(s,p,n);final(s,out);}
};
using Md4=MdT<md4_block>;using Md5=MdT<md5_block>;
// HMAC-MD5 (RFC 2104)
inline void hmac_md5(const uint8_t* key,size_t klen,const uint8_t* data,size_t n,uint8_t out[16]){
 uint8_t k[64]={0};if(klen>64){Md5::hash(key,klen,k);klen=16;}else for(size_t i=0;i<klen;++i)k[i]=key[i];
 uint8_t ip[64],op[64];for(unsigned i=0;i<64;++i){ip[i]=k[i]^0x36;op[i]=k[i]^0x5c;}
 Md s;uint8_t inner[16];Md5::init(s);Md5::update(s,ip,64);Md5::update(s,data,n);Md5::final(s,inner);
 Md5::init(s);Md5::update(s,op,64);Md5::update(s,inner,16);Md5::final(s,out);
}
// ---- SHA-256 + HMAC-SHA256 (SMB 2.x message signing) ----------------------------------------------------
struct Sha256{uint32_t h[8];uint64_t len;uint8_t buf[64];unsigned n;};
inline void sha256_block(uint32_t h[8],const uint8_t* p){
 static const uint32_t K[64]={0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
  0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
  0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
  0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
 uint32_t w[64];for(unsigned i=0;i<16;++i)w[i]=(uint32_t(p[4*i])<<24)|(uint32_t(p[4*i+1])<<16)|(uint32_t(p[4*i+2])<<8)|p[4*i+3];
 for(unsigned i=16;i<64;++i){const uint32_t s0=ror(w[i-15],7)^ror(w[i-15],18)^(w[i-15]>>3),s1=ror(w[i-2],17)^ror(w[i-2],19)^(w[i-2]>>10);w[i]=w[i-16]+s0+w[i-7]+s1;}
 uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4],f=h[5],g=h[6],hh=h[7];
 for(unsigned i=0;i<64;++i){
  const uint32_t S1=ror(e,6)^ror(e,11)^ror(e,25),ch=(e&f)^(~e&g),t1=hh+S1+ch+K[i]+w[i],S0=ror(a,2)^ror(a,13)^ror(a,22),mj=(a&b)^(a&c)^(b&c),t2=S0+mj;
  hh=g;g=f;f=e;e=d+t1;d=c;c=b;b=a;a=t1+t2;
 }
 h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;h[5]+=f;h[6]+=g;h[7]+=hh;
}
inline void sha256_init(Sha256& s){static const uint32_t i[8]={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};for(unsigned k=0;k<8;++k)s.h[k]=i[k];s.len=0;s.n=0;}
inline void sha256_update(Sha256& s,const uint8_t* p,size_t n){s.len+=n;while(n){size_t t=64-s.n;if(t>n)t=n;for(size_t i=0;i<t;++i)s.buf[s.n+i]=p[i];s.n+=unsigned(t);p+=t;n-=t;if(s.n==64){sha256_block(s.h,s.buf);s.n=0;}}}
inline void sha256_final(Sha256& s,uint8_t out[32]){
 const uint64_t bits=s.len*8;const uint8_t one=0x80,zero=0;sha256_update(s,&one,1);while(s.n!=56)sha256_update(s,&zero,1);
 uint8_t l[8];for(unsigned i=0;i<8;++i)l[i]=uint8_t(bits>>(56-8*i));sha256_update(s,l,8);
 for(unsigned i=0;i<8;++i){out[4*i]=uint8_t(s.h[i]>>24);out[4*i+1]=uint8_t(s.h[i]>>16);out[4*i+2]=uint8_t(s.h[i]>>8);out[4*i+3]=uint8_t(s.h[i]);}
}
inline void hmac_sha256(const uint8_t* key,size_t klen,const uint8_t* data,size_t n,uint8_t out[32]){
 uint8_t k[64]={0};if(klen>64){Sha256 s;sha256_init(s);sha256_update(s,key,klen);sha256_final(s,k);klen=32;}else for(size_t i=0;i<klen;++i)k[i]=key[i];
 uint8_t ip[64],op[64];for(unsigned i=0;i<64;++i){ip[i]=k[i]^0x36;op[i]=k[i]^0x5c;}
 Sha256 s;uint8_t inner[32];sha256_init(s);sha256_update(s,ip,64);sha256_update(s,data,n);sha256_final(s,inner);
 sha256_init(s);sha256_update(s,op,64);sha256_update(s,inner,32);sha256_final(s,out);
}
}
