// Saved Wi-Fi key (0.45.0). The 32-byte network key (made from the password; the password itself is never kept) is
// scrambled with a key made from this computer's own details, so a copy of the file does not work on another machine.
// It hides the key from a casual look; it cannot stop someone who has the whole laptop and MOKI's code (the machine
// details are readable). Pure functions, host-tested (tests/wifikey.cpp). Needs wpa.inc.
namespace wifikey{
constexpr unsigned SIZE=4+1+32+8+32+8;     // "MKW1", ssid length, ssid, salt, scrambled key, check
inline void machine_key(const char* a,const char* b,uint32_t sig,uint8_t out[20]){
 uint8_t buf[200];unsigned n=0;
 for(unsigned i=0;a&&a[i]&&n<90;++i)buf[n++]=uint8_t(a[i]);
 buf[n++]='|';
 for(unsigned i=0;b&&b[i]&&n<190;++i)buf[n++]=uint8_t(b[i]);
 buf[n++]='|';for(unsigned i=0;i<4;++i)buf[n++]=uint8_t(sig>>(8*i));
 static const uint8_t k[]={'M','O','K','I','6','4','-','W','I','F','I'};
 wpa::hmac_sha1(k,sizeof k,buf,n,out);
}
inline void stream(const uint8_t key[20],const uint8_t* salt,const uint8_t* ssid,unsigned slen,uint8_t out[32]){
 for(unsigned blk=0;blk<2;++blk){
  uint8_t in[1+8+32+1];unsigned n=0;in[n++]='E';for(unsigned i=0;i<8;++i)in[n++]=salt[i];
  for(unsigned i=0;i<slen;++i)in[n++]=ssid[i];
  in[n++]=uint8_t(blk);
  uint8_t h[20];wpa::hmac_sha1(key,20,in,n,h);
  for(unsigned i=0;i<16;++i)out[blk*16+i]=h[i];
 }
}
inline void check(const uint8_t key[20],const uint8_t* blob,uint8_t out[8]){
 uint8_t in[1+SIZE-8];in[0]='T';for(unsigned i=0;i<SIZE-8;++i)in[1+i]=blob[i];
 uint8_t h[20];wpa::hmac_sha1(key,20,in,sizeof in,h);for(unsigned i=0;i<8;++i)out[i]=h[i];
}
inline bool seal(const uint8_t key[20],const char* ssid,unsigned slen,const uint8_t pmk[32],const uint8_t salt[8],uint8_t* out){
 if(slen==0||slen>32)return false;
 for(unsigned i=0;i<SIZE;++i)out[i]=0;
 out[0]='M';out[1]='K';out[2]='W';out[3]='1';out[4]=uint8_t(slen);
 for(unsigned i=0;i<slen;++i)out[5+i]=uint8_t(ssid[i]);
 for(unsigned i=0;i<8;++i)out[37+i]=salt[i];
 uint8_t ks[32];stream(key,salt,reinterpret_cast<const uint8_t*>(ssid),slen,ks);
 for(unsigned i=0;i<32;++i)out[45+i]=pmk[i]^ks[i];
 check(key,out,out+77);
 return true;
}
// 0 = fine, 1 = not a saved key, 2 = does not belong to this computer (or was damaged)
inline unsigned open(const uint8_t key[20],const uint8_t* blob,unsigned n,char ssid[33],uint8_t pmk[32]){
 if(n!=SIZE||blob[0]!='M'||blob[1]!='K'||blob[2]!='W'||blob[3]!='1'||blob[4]==0||blob[4]>32)return 1;
 uint8_t c[8];check(key,blob,c);unsigned d=0;for(unsigned i=0;i<8;++i)d|=c[i]^blob[77+i];
 if(d)return 2;
 const unsigned slen=blob[4];uint8_t ks[32];stream(key,blob+37,blob+5,slen,ks);
 for(unsigned i=0;i<32;++i)pmk[i]=blob[45+i]^ks[i];
 for(unsigned i=0;i<slen;++i)ssid[i]=char(blob[5+i]);
 ssid[slen]=0;
 return 0;
}
}
