// WPA2-PSK (CCMP) maths for the Wi-Fi join, 0.43.0: SHA-1, HMAC-SHA-1, PBKDF2, the 802.11 PRF,
// AES-128 (decrypt only) and AES key unwrap. Plain portable code, no libraries. Tested on the host
// against standard test vectors (tests/wpa.cpp). Not constant-time: this is a hobby OS, not a server.
namespace wpa{
struct Sha1{uint32_t h[5];uint64_t len;uint8_t buf[64];unsigned n;};
inline uint32_t rol(uint32_t x,unsigned s){return (x<<s)|(x>>(32-s));}
inline void sha1_block(uint32_t h[5],const uint8_t* p){
 uint32_t w[80];
 for(unsigned i=0;i<16;++i)w[i]=(uint32_t(p[4*i])<<24)|(uint32_t(p[4*i+1])<<16)|(uint32_t(p[4*i+2])<<8)|p[4*i+3];
 for(unsigned i=16;i<80;++i)w[i]=rol(w[i-3]^w[i-8]^w[i-14]^w[i-16],1);
 uint32_t a=h[0],b=h[1],c=h[2],d=h[3],e=h[4];
 for(unsigned i=0;i<80;++i){
  uint32_t f,k;
  if(i<20){f=(b&c)|(~b&d);k=0x5A827999;}else if(i<40){f=b^c^d;k=0x6ED9EBA1;}
  else if(i<60){f=(b&c)|(b&d)|(c&d);k=0x8F1BBCDC;}else{f=b^c^d;k=0xCA62C1D6;}
  const uint32_t t=rol(a,5)+f+e+k+w[i];e=d;d=c;c=rol(b,30);b=a;a=t;
 }
 h[0]+=a;h[1]+=b;h[2]+=c;h[3]+=d;h[4]+=e;
}
inline void sha1_init(Sha1& s){s.h[0]=0x67452301;s.h[1]=0xEFCDAB89;s.h[2]=0x98BADCFE;s.h[3]=0x10325476;s.h[4]=0xC3D2E1F0;s.len=0;s.n=0;}
inline void sha1_update(Sha1& s,const uint8_t* p,unsigned n){
 s.len+=n;
 while(n){unsigned t=64-s.n;if(t>n)t=n;for(unsigned i=0;i<t;++i)s.buf[s.n+i]=p[i];s.n+=t;p+=t;n-=t;if(s.n==64){sha1_block(s.h,s.buf);s.n=0;}}
}
inline void sha1_final(Sha1& s,uint8_t out[20]){
 const uint64_t bits=s.len*8;
 uint8_t pad=0x80;sha1_update(s,&pad,1);pad=0;while(s.n!=56)sha1_update(s,&pad,1);
 uint8_t l[8];for(unsigned i=0;i<8;++i)l[i]=uint8_t(bits>>(56-8*i));
 sha1_update(s,l,8);
 for(unsigned i=0;i<5;++i){out[4*i]=uint8_t(s.h[i]>>24);out[4*i+1]=uint8_t(s.h[i]>>16);out[4*i+2]=uint8_t(s.h[i]>>8);out[4*i+3]=uint8_t(s.h[i]);}
}
// HMAC with the key pads already absorbed (so PBKDF2 does not redo them 8192 times).
struct Hmac{Sha1 in,out;};
inline void hmac_start(Hmac& m,const uint8_t* key,unsigned klen){
 uint8_t k[64];for(unsigned i=0;i<64;++i)k[i]=0;
 if(klen>64){Sha1 t;sha1_init(t);sha1_update(t,key,klen);sha1_final(t,k);}else for(unsigned i=0;i<klen;++i)k[i]=key[i];
 uint8_t ip[64],op[64];for(unsigned i=0;i<64;++i){ip[i]=k[i]^0x36;op[i]=k[i]^0x5c;}
 sha1_init(m.in);sha1_update(m.in,ip,64);sha1_init(m.out);sha1_update(m.out,op,64);
}
inline void hmac_run(const Hmac& m,const uint8_t* a,unsigned an,uint8_t out[20]){
 Sha1 i=m.in;sha1_update(i,a,an);uint8_t d[20];sha1_final(i,d);
 Sha1 o=m.out;sha1_update(o,d,20);sha1_final(o,out);
}
inline void hmac_sha1(const uint8_t* key,unsigned klen,const uint8_t* data,unsigned n,uint8_t out[20]){Hmac m;hmac_start(m,key,klen);hmac_run(m,data,n,out);}
// PBKDF2-HMAC-SHA1 with 4096 rounds, 32 byte result: the WPA2 passphrase -> PMK step.
inline void pbkdf2_psk(const char* pass,unsigned plen,const uint8_t* ssid,unsigned slen,uint8_t out[32]){
 Hmac m;hmac_start(m,reinterpret_cast<const uint8_t*>(pass),plen);
 for(unsigned blk=1;blk<=2;++blk){
  uint8_t s[40];for(unsigned i=0;i<slen&&i<32;++i)s[i]=ssid[i];
  s[slen]=0;s[slen+1]=0;s[slen+2]=0;s[slen+3]=uint8_t(blk);
  uint8_t u[20],t[20];hmac_run(m,s,slen+4,u);for(unsigned i=0;i<20;++i)t[i]=u[i];
  for(unsigned r=1;r<4096;++r){uint8_t v[20];hmac_run(m,u,20,v);for(unsigned i=0;i<20;++i){u[i]=v[i];t[i]^=v[i];}}
  for(unsigned i=0;i<20;++i){const unsigned o=(blk-1)*20+i;if(o<32)out[o]=t[i];}
 }
}
// 802.11 PRF: label || 0 || data || counter, as many HMAC blocks as needed.
inline void prf(const uint8_t* key,unsigned klen,const char* label,const uint8_t* data,unsigned dlen,uint8_t* out,unsigned outlen){
 uint8_t buf[160];unsigned n=0;
 for(const char* p=label;*p;++p)buf[n++]=uint8_t(*p);
 buf[n++]=0;for(unsigned i=0;i<dlen;++i)buf[n++]=data[i];
 const unsigned ctr=n;buf[n++]=0;
 Hmac m;hmac_start(m,key,klen);
 for(unsigned got=0,i=0;got<outlen;++i){
  buf[ctr]=uint8_t(i);uint8_t h[20];hmac_run(m,buf,n,h);
  for(unsigned j=0;j<20&&got<outlen;++j)out[got++]=h[j];
 }
}
// PTK = PRF-384(PMK, "Pairwise key expansion", min(AA,SPA)|max(AA,SPA)|min(ANonce,SNonce)|max(ANonce,SNonce))
inline int cmp(const uint8_t* a,const uint8_t* b,unsigned n){for(unsigned i=0;i<n;++i)if(a[i]!=b[i])return a[i]<b[i]?-1:1;return 0;}
inline void derive_ptk(const uint8_t pmk[32],const uint8_t aa[6],const uint8_t spa[6],const uint8_t anonce[32],const uint8_t snonce[32],uint8_t ptk[48]){
 uint8_t d[76];unsigned n=0;
 const uint8_t* lo=cmp(aa,spa,6)<0?aa:spa;const uint8_t* hi=lo==aa?spa:aa;
 for(unsigned i=0;i<6;++i)d[n++]=lo[i];
 for(unsigned i=0;i<6;++i)d[n++]=hi[i];
 const uint8_t* nl=cmp(anonce,snonce,32)<0?anonce:snonce;const uint8_t* nh=nl==anonce?snonce:anonce;
 for(unsigned i=0;i<32;++i)d[n++]=nl[i];
 for(unsigned i=0;i<32;++i)d[n++]=nh[i];
 prf(pmk,32,"Pairwise key expansion",d,n,ptk,48);
}
// ---- AES-128, decrypt direction only (all the key unwrap needs) ----
struct Aes{uint8_t rk[176];uint8_t sbox[256],inv[256];bool ready;};
inline uint8_t xt(uint8_t x){return uint8_t((x<<1)^((x&0x80)?0x1b:0));}
inline uint8_t gmul(uint8_t a,uint8_t b){uint8_t r=0;while(b){if(b&1)r^=a;a=xt(a);b>>=1;}return r;}
inline void aes_tables(Aes& a){
 uint8_t p=1,q=1;
 do{
  p=uint8_t(p^(p<<1)^((p&0x80)?0x1b:0));
  q^=uint8_t(q<<1);q^=uint8_t(q<<2);q^=uint8_t(q<<4);if(q&0x80)q^=0x09;
  const uint8_t x=uint8_t(q^((q<<1)|(q>>7))^((q<<2)|(q>>6))^((q<<3)|(q>>5))^((q<<4)|(q>>4)));
  a.sbox[p]=uint8_t(x^0x63);
 }while(p!=1);
 a.sbox[0]=0x63;
 for(unsigned i=0;i<256;++i)a.inv[a.sbox[i]]=uint8_t(i);
}
inline void aes_key(Aes& a,const uint8_t key[16]){
 aes_tables(a);
 for(unsigned i=0;i<16;++i)a.rk[i]=key[i];
 uint8_t rc=1;
 for(unsigned i=16;i<176;i+=4){
  uint8_t t[4]={a.rk[i-4],a.rk[i-3],a.rk[i-2],a.rk[i-1]};
  if(i%16==0){const uint8_t x=t[0];t[0]=uint8_t(a.sbox[t[1]]^rc);t[1]=a.sbox[t[2]];t[2]=a.sbox[t[3]];t[3]=a.sbox[x];rc=xt(rc);}
  for(unsigned j=0;j<4;++j)a.rk[i+j]=uint8_t(a.rk[i-16+j]^t[j]);
 }
 a.ready=true;
}
inline void aes_decrypt(const Aes& a,const uint8_t in[16],uint8_t out[16]){
 uint8_t s[16];for(unsigned i=0;i<16;++i)s[i]=uint8_t(in[i]^a.rk[160+i]);
 for(int round=9;round>=0;--round){
  uint8_t t[16];                                   // inverse shift rows
  for(unsigned c=0;c<4;++c)for(unsigned r=0;r<4;++r)t[4*((c+r)%4)+r]=s[4*c+r];
  for(unsigned i=0;i<16;++i)s[i]=uint8_t(a.inv[t[i]]^a.rk[16*round+i]);
  if(round>0){
   for(unsigned c=0;c<4;++c){
    const uint8_t b0=s[4*c],b1=s[4*c+1],b2=s[4*c+2],b3=s[4*c+3];
    s[4*c]=uint8_t(gmul(b0,14)^gmul(b1,11)^gmul(b2,13)^gmul(b3,9));
    s[4*c+1]=uint8_t(gmul(b0,9)^gmul(b1,14)^gmul(b2,11)^gmul(b3,13));
    s[4*c+2]=uint8_t(gmul(b0,13)^gmul(b1,9)^gmul(b2,14)^gmul(b3,11));
    s[4*c+3]=uint8_t(gmul(b0,11)^gmul(b1,13)^gmul(b2,9)^gmul(b3,14));
   }
  }
 }
 for(unsigned i=0;i<16;++i)out[i]=s[i];
}
// RFC 3394 AES key unwrap. `in` is n*8+8 bytes, `out` gets n*8. Returns false if the integrity check fails.
inline bool aes_unwrap(const uint8_t kek[16],const uint8_t* in,unsigned inlen,uint8_t* out){
 if(inlen<24||inlen%8||inlen>512)return false;
 Aes a;aes_key(a,kek);
 const unsigned n=inlen/8-1;
 uint8_t A[8];for(unsigned i=0;i<8;++i)A[i]=in[i];
 for(unsigned i=0;i<n*8;++i)out[i]=in[8+i];
 for(int j=5;j>=0;--j)for(unsigned i=n;i>=1;--i){
  const unsigned t=n*unsigned(j)+i;
  uint8_t b[16];for(unsigned k=0;k<8;++k)b[k]=A[k];
  b[7]^=uint8_t(t);b[6]^=uint8_t(t>>8);b[5]^=uint8_t(t>>16);b[4]^=uint8_t(t>>24);
  for(unsigned k=0;k<8;++k)b[8+k]=out[(i-1)*8+k];
  uint8_t o[16];aes_decrypt(a,b,o);
  for(unsigned k=0;k<8;++k){A[k]=o[k];out[(i-1)*8+k]=o[8+k];}
 }
 for(unsigned i=0;i<8;++i)if(A[i]!=0xA6)return false;
 return true;
}
}
