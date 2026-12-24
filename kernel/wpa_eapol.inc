// The WPA2-PSK 4-way handshake, supplicant side (0.43.0). Pure functions on byte buffers, so the host can
// test them against an authenticator written independently in Python (tests/wpa_check.py).
// An EAPOL-Key frame (starting at the 802.1X header): 0 version, 1 type(3), 2-3 length, 4 descriptor(2),
// 5-6 key info, 7-8 key length, 9-16 replay counter, 17-48 nonce, 49-64 IV, 65-72 RSC, 73-80 id, 81-96 MIC,
// 97-98 key data length, 99.. key data.
namespace wpa{
struct Hs{
 uint8_t pmk[32],aa[6],spa[6],anonce[32],snonce[32],ptk[48];
 uint8_t rsn[64];unsigned rsn_len=0;                   // the RSN information element we sent in the association request
 uint64_t replay=0;bool got1=false,got3=false;
 uint8_t gtk[32];unsigned gtk_len=0,gtk_idx=0;
};
inline unsigned be16(const uint8_t* p){return (unsigned(p[0])<<8)|p[1];}
inline uint64_t be64(const uint8_t* p){uint64_t v=0;for(unsigned i=0;i<8;++i)v=(v<<8)|p[i];return v;}
inline void put16(uint8_t* p,unsigned v){p[0]=uint8_t(v>>8);p[1]=uint8_t(v);}
inline void mic_of(const uint8_t kck[16],uint8_t* frame,unsigned n,uint8_t mic[16]){
 uint8_t save[16];for(unsigned i=0;i<16;++i){save[i]=frame[81+i];frame[81+i]=0;}
 uint8_t h[20];hmac_sha1(kck,16,frame,n,h);
 for(unsigned i=0;i<16;++i){mic[i]=h[i];frame[81+i]=save[i];}
}
// Common header of our answers. Returns the length so far (99).
inline unsigned build_head(const Hs& h,const uint8_t* in,unsigned keyinfo,unsigned keylen,const uint8_t* nonce,uint8_t* out){
 for(unsigned i=0;i<99;++i)out[i]=0;
 out[0]=in[0];out[1]=3;out[4]=2;put16(out+5,keyinfo);put16(out+7,keylen);
 for(unsigned i=0;i<8;++i)out[9+i]=in[9+i];
 if(nonce)for(unsigned i=0;i<32;++i)out[17+i]=nonce[i];
 (void)h;return 99;
}
// Message 1 (from the access point) -> message 2. Returns the length of message 2, or 0 if message 1 is not acceptable.
inline unsigned handle_msg1(Hs& h,const uint8_t* f,unsigned n,uint8_t* out){
 if(n<99||f[1]!=3||f[4]!=2)return 0;
 const unsigned ki=be16(f+5);
 if((ki&7)!=2||!(ki&0x0008)||!(ki&0x0080)||(ki&0x0100)||(ki&0x0200))return 0;     // AES/HMAC-SHA1, pairwise, ack, no MIC, no install
 for(unsigned i=0;i<32;++i)h.anonce[i]=f[17+i];
 h.replay=be64(f+9);h.got1=true;h.got3=false;
 derive_ptk(h.pmk,h.aa,h.spa,h.anonce,h.snonce,h.ptk);
 unsigned len=build_head(h,f,0x010a,16,h.snonce,out);
 put16(out+97,h.rsn_len);
 for(unsigned i=0;i<h.rsn_len;++i)out[len+i]=h.rsn[i];
 len+=h.rsn_len;put16(out+2,len-4);
 uint8_t mic[16];mic_of(h.ptk,out,len,mic);
 for(unsigned i=0;i<16;++i)out[81+i]=mic[i];
 return len;
}
// Message 3 -> message 4. Checks the MIC, unwraps the group key. Returns the length of message 4, or 0 on any problem.
inline unsigned handle_msg3(Hs& h,const uint8_t* f,unsigned n,uint8_t* out){
 if(!h.got1||n<99||f[1]!=3||f[4]!=2)return 0;
 const unsigned ki=be16(f+5),kdl=be16(f+97);
 if((ki&7)!=2||!(ki&0x0008)||!(ki&0x0040)||!(ki&0x0080)||!(ki&0x0100))return 0;   // pairwise, install, ack, MIC
 if(99+kdl>n||n>400)return 0;
 if(cmp(f+17,h.anonce,32)!=0)return 0;                                           // must be the same ANonce as message 1
 if(be64(f+9)<=h.replay)return 0;                                                // replay counter must grow
 uint8_t copy[400];for(unsigned i=0;i<n;++i)copy[i]=f[i];
 uint8_t mic[16];mic_of(h.ptk,copy,n,mic);
 uint8_t diff=0;for(unsigned i=0;i<16;++i)diff|=uint8_t(mic[i]^f[81+i]);
 if(diff)return 0;
 h.replay=be64(f+9);
 const uint8_t* kd=f+99;uint8_t plain[320];unsigned plen=kdl;
 if(ki&0x1000){                                                                  // encrypted key data
  if(kdl<24||kdl>sizeof(plain)+8)return 0;
  if(!aes_unwrap(h.ptk+16,kd,kdl,plain))return 0;
  plen=kdl-8;
 }else{for(unsigned i=0;i<kdl&&i<sizeof(plain);++i)plain[i]=kd[i];}
 h.gtk_len=0;
 for(unsigned i=0;i+2<=plen;){
  const unsigned id=plain[i],l=plain[i+1];
  if(id==0xdd&&l==0)break;                                                       // padding
  if(i+2+l>plen)break;
  if(id==0xdd&&l>=8&&plain[i+2]==0x00&&plain[i+3]==0x0f&&plain[i+4]==0xac&&plain[i+5]==1){
   const unsigned gl=l-6;
   if(gl>=16&&gl<=32){h.gtk_idx=plain[i+6]&3;h.gtk_len=gl;for(unsigned j=0;j<gl;++j)h.gtk[j]=plain[i+8+j];}
  }
  i+=2+l;
 }
 if(!h.gtk_len)return 0;
 unsigned len=build_head(h,f,0x030a,0,nullptr,out);
 put16(out+2,len-4);
 uint8_t m4[16];mic_of(h.ptk,out,len,m4);
 for(unsigned i=0;i<16;++i)out[81+i]=m4[i];
 h.got3=true;return len;
}
}
