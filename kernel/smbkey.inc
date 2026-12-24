// Saved Dell login (0.52.0). Keeps host, share, user name and the 16-byte NT hash of the password (never the
// password itself), with the hash scrambled by a key made from this computer, like the saved Wi-Fi key
// (wifikey.inc). It hides the login from a casual look and from another computer; it cannot stop someone who has
// the whole laptop and MOKI's code. Pure functions, host-tested (tests/smbkey.cpp). Needs smbcrypto.hpp (hmac_sha256).
namespace smbkey{
constexpr unsigned SIZE=4+96+64+64+8+16+8;     // "MKS1", host, share, user (NUL padded), salt, scrambled hash, check
inline void machine_key(const char* a,const char* b,uint32_t sig,uint8_t out[20]){
 uint8_t buf[200];unsigned n=0;
 for(unsigned i=0;a&&a[i]&&n<90;++i)buf[n++]=uint8_t(a[i]);
 buf[n++]='|';
 for(unsigned i=0;b&&b[i]&&n<190;++i)buf[n++]=uint8_t(b[i]);
 buf[n++]='|';for(unsigned i=0;i<4;++i)buf[n++]=uint8_t(sig>>(8*i));
 static const uint8_t k[]={'M','O','K','I','6','4','-','S','M','B'};
 uint8_t h[32];smbc::hmac_sha256(k,sizeof k,buf,n,h);for(unsigned i=0;i<20;++i)out[i]=h[i];
}
inline void stream(const uint8_t key[20],const uint8_t* blob,uint8_t out[16]){
 uint8_t in[1+8+96+64+64];unsigned n=0;in[n++]='S';
 for(unsigned i=0;i<8;++i)in[n++]=blob[4+96+64+64+i];                   // salt
 for(unsigned i=0;i<96+64+64;++i)in[n++]=blob[4+i];                      // host, share, user
 uint8_t h[32];smbc::hmac_sha256(key,20,in,n,h);
 for(unsigned i=0;i<16;++i)out[i]=h[i];
}
inline void check(const uint8_t key[20],const uint8_t* blob,uint8_t out[8]){
 uint8_t in[1+SIZE-8];in[0]='T';for(unsigned i=0;i<SIZE-8;++i)in[1+i]=blob[i];
 uint8_t h[32];smbc::hmac_sha256(key,20,in,sizeof in,h);for(unsigned i=0;i<8;++i)out[i]=h[i];
}
inline unsigned len(const char* s){unsigned n=0;while(s&&s[n])++n;return n;}
inline bool seal(const uint8_t key[20],const char* host,const char* share,const char* user,const uint8_t nth[16],const uint8_t salt[8],uint8_t* out){
 if(!len(host)||len(host)>95||!len(share)||len(share)>63||!len(user)||len(user)>63)return false;
 for(unsigned i=0;i<SIZE;++i)out[i]=0;
 out[0]='M';out[1]='K';out[2]='S';out[3]='1';
 for(unsigned i=0;host[i];++i)out[4+i]=uint8_t(host[i]);
 for(unsigned i=0;share[i];++i)out[100+i]=uint8_t(share[i]);
 for(unsigned i=0;user[i];++i)out[164+i]=uint8_t(user[i]);
 for(unsigned i=0;i<8;++i)out[228+i]=salt[i];
 uint8_t ks[16];stream(key,out,ks);
 for(unsigned i=0;i<16;++i)out[236+i]=nth[i]^ks[i];
 check(key,out,out+252);
 return true;
}
// 0 = fine, 1 = not a saved login, 2 = does not belong to this computer (or was damaged)
inline unsigned open(const uint8_t key[20],const uint8_t* blob,unsigned n,char host[96],char share[64],char user[64],uint8_t nth[16]){
 if(n!=SIZE||blob[0]!='M'||blob[1]!='K'||blob[2]!='S'||blob[3]!='1')return 1;
 uint8_t c[8];check(key,blob,c);unsigned d=0;for(unsigned i=0;i<8;++i)d|=c[i]^blob[252+i];
 if(d)return 2;
 uint8_t ks[16];stream(key,blob,ks);
 for(unsigned i=0;i<16;++i)nth[i]=blob[236+i]^ks[i];
 for(unsigned i=0;i<96;++i)host[i]=char(blob[4+i]);
 host[95]=0;
 for(unsigned i=0;i<64;++i){share[i]=char(blob[100+i]);user[i]=char(blob[164+i]);}
 share[63]=0;
 user[63]=0;
 return 0;
}
}
