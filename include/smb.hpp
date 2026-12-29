#pragma once
// SMB2 client (0.48.0): the Windows-style file sharing that Samba (and Windows) offers, over a TCP connection.
// Dialects 2.0.2 and 2.1, NTLMv2 logon (wrapped in SPNEGO), optional message signing (HMAC-SHA256), directory listing,
// read, write, delete, make folder. Pure code: it only needs a Transport (send bytes, receive one framed message),
// so the same code runs in the kernel (lwIP) and in the host tests (a Python server, tests/smb_server.py).
// UNVERIFIED against a real Samba or Windows server until Joe tries it.
#include "smbcrypto.hpp"
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
namespace smb{
constexpr uint32_t ST_OK=0,ST_PENDING=0x103,ST_MORE=0xC0000016u,ST_NO_MORE_FILES=0x80000006u,ST_END_OF_FILE=0xC0000011u,ST_BUFFER_OVERFLOW=0x80000005u,
 ST_LOGON_FAILURE=0xC000006Du,ST_ACCESS_DENIED=0xC0000022u,ST_NOT_FOUND=0xC0000034u,ST_PATH_NOT_FOUND=0xC000003Au,ST_BAD_SHARE=0xC00000CCu,ST_EXISTS=0xC0000035u,ST_BAD_NAME=0xC0000033u,ST_NO_ROOM=0xC000007Fu,ST_IN_USE=0xC0000043u;
enum Cmd:uint16_t{NEGOTIATE=0,SESSION_SETUP=1,LOGOFF=2,TREE_CONNECT=3,TREE_DISCONNECT=4,CREATE=5,CLOSE=6,READ=8,WRITE=9,IOCTL=11,QUERY_DIRECTORY=14,SET_INFO=17};
// ---- little byte helpers ---------------------------------------------------------------------------------------
inline void p16(uint8_t* p,uint16_t v){p[0]=uint8_t(v);p[1]=uint8_t(v>>8);}
inline void p32(uint8_t* p,uint32_t v){for(unsigned i=0;i<4;++i)p[i]=uint8_t(v>>(8*i));}
inline void p64(uint8_t* p,uint64_t v){for(unsigned i=0;i<8;++i)p[i]=uint8_t(v>>(8*i));}
inline uint16_t g16(const uint8_t* p){return uint16_t(p[0]|(p[1]<<8));}
inline uint32_t g32(const uint8_t* p){return smbc::get_le32(p);}
inline uint64_t g64(const uint8_t* p){return uint64_t(g32(p))|(uint64_t(g32(p+4))<<32);}
// UTF-8 -> UTF-16LE. Returns the number of bytes written (0 if it does not fit or the text is not valid UTF-8).
inline unsigned to_utf16(const char* s,uint8_t* out,unsigned cap){
 unsigned n=0;
 for(const uint8_t* p=(const uint8_t*)s;*p;){
  uint32_t cp=*p++;
  if(cp>=0xf0){cp=((cp&7)<<18)|((p[0]&63u)<<12)|((p[1]&63u)<<6)|(p[2]&63u);p+=3;}
  else if(cp>=0xe0){cp=((cp&15)<<12)|((p[0]&63u)<<6)|(p[1]&63u);p+=2;}
  else if(cp>=0xc0){cp=((cp&31)<<6)|(p[0]&63u);p+=1;}
  if(cp>=0x10000){if(n+4>cap)return 0;cp-=0x10000;p16(out+n,uint16_t(0xd800+(cp>>10)));p16(out+n+2,uint16_t(0xdc00+(cp&0x3ff)));n+=4;}
  else{if(n+2>cap)return 0;p16(out+n,uint16_t(cp));n+=2;}
 }
 return n;
}
inline unsigned from_utf16(const uint8_t* in,unsigned bytes,char* out,unsigned cap){
 unsigned n=0;
 for(unsigned i=0;i+1<bytes;i+=2){
  uint32_t cp=g16(in+i);
  if(cp>=0xd800&&cp<0xdc00&&i+3<bytes){const uint32_t lo=g16(in+i+2);cp=0x10000+((cp-0xd800)<<10)+(lo-0xdc00);i+=2;}
  if(cp<0x80){if(n+2>cap)break;out[n++]=char(cp);}
  else if(cp<0x800){if(n+3>cap)break;out[n++]=char(0xc0|(cp>>6));out[n++]=char(0x80|(cp&63));}
  else if(cp<0x10000){if(n+4>cap)break;out[n++]=char(0xe0|(cp>>12));out[n++]=char(0x80|((cp>>6)&63));out[n++]=char(0x80|(cp&63));}
  else{if(n+5>cap)break;out[n++]=char(0xf0|(cp>>18));out[n++]=char(0x80|((cp>>12)&63));out[n++]=char(0x80|((cp>>6)&63));out[n++]=char(0x80|(cp&63));}
 }
 out[n]=0;return n;
}
// ---- NTLMv2 (MS-NLMP) -------------------------------------------------------------------------------------------
struct NtlmChallenge{uint8_t server[8];const uint8_t* info=nullptr;unsigned info_len=0;uint32_t flags=0;uint64_t time=0;bool has_time=false;};
inline bool ntlm_find(const uint8_t* b,unsigned n,unsigned& at){
 static const uint8_t sig[8]={'N','T','L','M','S','S','P',0};
 for(unsigned i=0;i+8<=n;++i){unsigned k=0;while(k<8&&b[i+k]==sig[k])++k;if(k==8){at=i;return true;}}return false;
}
inline unsigned ntlm_negotiate(uint8_t* out){
 static const uint8_t sig[8]={'N','T','L','M','S','S','P',0};
 for(unsigned i=0;i<32;++i)out[i]=0;for(unsigned i=0;i<8;++i)out[i]=sig[i];
 p32(out+8,1);
 p32(out+12,0x00000001u|0x00000004u|0x00000010u|0x00000200u|0x00008000u|0x00080000u|0x00800000u|0x20000000u|0x80000000u);   // unicode, target, sign, ntlm, always-sign, extended security, target info, 128, 56
 return 32;
}
inline bool ntlm_parse_challenge(const uint8_t* b,unsigned n,NtlmChallenge& c){
 unsigned at;if(!ntlm_find(b,n,at))return false;b+=at;n-=at;
 if(n<48||g32(b+8)!=2)return false;
 c.flags=g32(b+20);for(unsigned i=0;i<8;++i)c.server[i]=b[24+i];
 const unsigned len=g16(b+40),off=g32(b+44);
 if(off>n||len>n-off)return false;
 c.info=b+off;c.info_len=len;c.has_time=false;
 for(unsigned i=0;i+4<=len;){const unsigned id=g16(c.info+i),l=g16(c.info+i+2);if(i+4+l>len)break;if(id==7&&l==8){c.time=g64(c.info+i+4);c.has_time=true;}if(id==0)break;i+=4+l;}
 return true;
}
// NT hash of the password: MD4 of its UTF-16LE form.
inline void nt_hash(const char* password,uint8_t out[16]){uint8_t u[512];const unsigned n=to_utf16(password,u,sizeof u);smbc::Md4::hash(u,n,out);}
inline char upper(char c){return c>='a'&&c<='z'?char(c-32):c;}
// Builds the type-3 message. Returns its length (0 on error); key = the 16-byte session base key (used for signing).
inline unsigned ntlm_authenticate(uint8_t* out,unsigned cap,const NtlmChallenge& ch,const char* user,const char* domain,const char* password,const char* workstation,const uint8_t client_chal[8],uint64_t now,uint8_t key[16],const uint8_t* nth_in=nullptr){
 uint8_t nth[16],id[256];
 if(nth_in){for(unsigned i=0;i<16;++i)nth[i]=nth_in[i];}else nt_hash(password,nth);   // (0.52.0) a saved login keeps only the hash
 // identity = UTF-16LE(UPPER(user) + domain)
 char tmp[160];unsigned t=0;for(const char* p=user;*p&&t<70;++p)tmp[t++]=upper(*p);for(const char* p=domain;*p&&t<150;++p)tmp[t++]=*p;tmp[t]=0;
 const unsigned idn=to_utf16(tmp,id,sizeof id);
 uint8_t v2[16];smbc::hmac_md5(nth,16,id,idn,v2);
 // temp (the "blob")
 const unsigned blob_len=28+ch.info_len+4;
 if(blob_len>1500)return 0;
 uint8_t blob[1600];for(unsigned i=0;i<blob_len;++i)blob[i]=0;
 blob[0]=1;blob[1]=1;p64(blob+8,ch.has_time?ch.time:now);for(unsigned i=0;i<8;++i)blob[16+i]=client_chal[i];
 for(unsigned i=0;i<ch.info_len;++i)blob[28+i]=ch.info[i];
 uint8_t buf[8+1600];for(unsigned i=0;i<8;++i)buf[i]=ch.server[i];for(unsigned i=0;i<blob_len;++i)buf[8+i]=blob[i];
 uint8_t proof[16];smbc::hmac_md5(v2,16,buf,8+blob_len,proof);
 smbc::hmac_md5(v2,16,proof,16,key);                                   // session base key
 const unsigned nt_len=16+blob_len;
 uint8_t dom[160],usr[160],wks[160];
 const unsigned dl=to_utf16(domain,dom,sizeof dom),ul=to_utf16(user,usr,sizeof usr),wl=to_utf16(workstation,wks,sizeof wks);
 const unsigned head=64,total=head+24+nt_len+dl+ul+wl;
 if(total>cap)return 0;
 for(unsigned i=0;i<head;++i)out[i]=0;
 static const uint8_t sig[8]={'N','T','L','M','S','S','P',0};for(unsigned i=0;i<8;++i)out[i]=sig[i];p32(out+8,3);
 unsigned at=head;
 auto field=[&](unsigned slot,const uint8_t* data,unsigned len){p16(out+slot,uint16_t(len));p16(out+slot+2,uint16_t(len));p32(out+slot+4,at);for(unsigned i=0;i<len;++i)out[at+i]=data?data[i]:0;at+=len;};
 field(12,nullptr,24);                                                  // LM response: zeros (a timestamp was sent in the target info)
 {const unsigned slot=20;p16(out+slot,uint16_t(nt_len));p16(out+slot+2,uint16_t(nt_len));p32(out+slot+4,at);for(unsigned i=0;i<16;++i)out[at+i]=proof[i];for(unsigned i=0;i<blob_len;++i)out[at+16+i]=blob[i];at+=nt_len;}
 field(28,dom,dl);field(36,usr,ul);field(44,wks,wl);
 field(52,nullptr,0);                                                   // no encrypted session key
 p32(out+60,0x00000001u|0x00000004u|0x00000200u|0x00008000u|0x00080000u|0x00800000u|0x20000000u|0x80000000u|(ch.flags&0x10u));
 return total;
}
// ---- SPNEGO wrappers around NTLM tokens ---------------------------------------------------------------------------
inline unsigned der_len(uint8_t* p,unsigned n){if(n<128){p[0]=uint8_t(n);return 1;}if(n<256){p[0]=0x81;p[1]=uint8_t(n);return 2;}p[0]=0x82;p[1]=uint8_t(n>>8);p[2]=uint8_t(n);return 3;}
inline unsigned der_wrap(uint8_t* out,uint8_t tag,const uint8_t* in,unsigned n){out[0]=tag;const unsigned l=der_len(out+1,n);for(unsigned i=0;i<n;++i)out[1+l+i]=in[i];return 1+l+n;}
// NegTokenInit offering NTLMSSP with the type-1 message inside.
inline unsigned spnego_init(uint8_t* out,const uint8_t* ntlm,unsigned n){
 static const uint8_t oid_spnego[]={0x06,0x06,0x2b,0x06,0x01,0x05,0x05,0x02},mech[]={0x06,0x0a,0x2b,0x06,0x01,0x04,0x01,0x82,0x37,0x02,0x02,0x0a};
 uint8_t t1[40],t2[40],t3[1700],t4[1700],t5[1700];
 unsigned l1=der_wrap(t1,0x30,mech,sizeof mech);                      // SEQUENCE { mech }
 unsigned l2=der_wrap(t2,0xa0,t1,l1);                                  // mechTypes [0]
 unsigned tk=der_wrap(t3,0x04,ntlm,n);                                 // OCTET STRING
 unsigned l3=der_wrap(t4,0xa2,t3,tk);                                  // mechToken [2]
 uint8_t body[1800];unsigned b=0;for(unsigned i=0;i<l2;++i)body[b++]=t2[i];for(unsigned i=0;i<l3;++i)body[b++]=t4[i];
 unsigned s=der_wrap(t5,0x30,body,b);                                  // NegTokenInit SEQUENCE
 uint8_t t6[1800];unsigned l4=der_wrap(t6,0xa0,t5,s);                  // [0] NegTokenInit
 uint8_t inner[1850];unsigned k=0;for(unsigned i=0;i<sizeof oid_spnego;++i)inner[k++]=oid_spnego[i];for(unsigned i=0;i<l4;++i)inner[k++]=t6[i];
 return der_wrap(out,0x60,inner,k);
}
// NegTokenResp carrying the type-3 message.
inline unsigned spnego_resp(uint8_t* out,const uint8_t* ntlm,unsigned n){
 uint8_t t1[1700],t2[1700],t3[1700];unsigned a=der_wrap(t1,0x04,ntlm,n);unsigned b=der_wrap(t2,0xa2,t1,a);unsigned c=der_wrap(t3,0x30,t2,b);
 return der_wrap(out,0xa1,t3,c);
}
// ---- SMB2 messages ------------------------------------------------------------------------------------------------------
constexpr unsigned H=64;                               // SMB2 header size
struct FileId{uint8_t b[16];};
struct DirEntry{char name[256];uint64_t size,written;uint32_t attrs;bool dir;};
struct Transport{
 virtual bool send(const uint8_t* data,unsigned n)=0;            // one complete NetBIOS-framed message
 virtual int recv(uint8_t* out,unsigned cap,unsigned ms)=0;      // one framed message body (without the 4-byte frame header); <0 on error/time-out
 virtual uint64_t now100ns()=0;                                    // FILETIME for the NTLM blob when the server sends none
 virtual void random(uint8_t* out,unsigned n)=0;
 ~Transport()=default;                     // (not virtual: nothing is deleted through the base, and the kernel has no operator delete)
};
struct Client{
 Transport* tp=nullptr;
 uint8_t* buf=nullptr;unsigned cap=0;                  // work buffer, at least 70 KB
 uint16_t dialect=0;uint32_t max_read=65536,max_write=65536;bool sign=false,signed_in=false;
 uint8_t key[16]{};uint64_t mid=0,session=0;uint32_t tree=0;uint32_t status=0;unsigned timeout_ms=8000;
 char why[96]{};
 // builds the 4-byte frame + header. Returns the offset where the command body starts (4+64).
 unsigned begin(uint16_t cmd){
  for(unsigned i=0;i<4+H;++i)buf[i]=0;
  uint8_t* h=buf+4;h[0]=0xfe;h[1]='S';h[2]='M';h[3]='B';p16(h+4,64);p16(h+6,dialect>=0x210?1:0);p16(h+12,cmd);p16(h+14,16);
  p64(h+24,mid++);p32(h+36,tree);p64(h+40,session);
  return 4+H;
 }
 bool transact(unsigned total,uint16_t cmd,unsigned& body,unsigned& body_len){
  uint8_t* h=buf+4;const unsigned msg=total-4;
  p32(buf,0);buf[1]=uint8_t(msg>>16);buf[2]=uint8_t(msg>>8);buf[3]=uint8_t(msg);
  if(sign&&signed_in&&cmd!=NEGOTIATE){
   p32(h+16,g32(h+16)|8u);for(unsigned i=0;i<16;++i)h[48+i]=0;uint8_t s[32];smbc::hmac_sha256(key,16,h,msg,s);for(unsigned i=0;i<16;++i)h[48+i]=s[i];
  }
  if(!tp->send(buf,total)){why[0]=0;status=0xffffffffu;return false;}
  for(;;){
   const int n=tp->recv(buf,cap,timeout_ms);
   if(n<int(H+2)||buf[0]!=0xfe){status=0xffffffffu;return false;}
   status=g32(buf+8);
   if(status==ST_PENDING)continue;                      // an interim reply; the real one follows
   if(cmd==SESSION_SETUP&&session==0)session=g64(buf+40);
   body=H;body_len=unsigned(n)-H;return true;
  }
 }
 bool negotiate(){
  mid=0;session=0;tree=0;dialect=0;signed_in=false;
  unsigned o=begin(NEGOTIATE);uint8_t* b=buf+o;
  for(unsigned i=0;i<36+4;++i)b[i]=0;
  p16(b,36);p16(b+2,2);p16(b+4,1);                        // two dialects, signing enabled
  tp->random(b+12,16);b[36]=0x02;b[37]=0x02;b[38]=0x10;b[39]=0x02;
  unsigned bo,bl;if(!transact(o+40,NEGOTIATE,bo,bl))return false;
  if(status!=ST_OK||bl<64){return false;}
  const uint8_t* r=buf+bo;dialect=g16(r+4);if(dialect!=0x0202&&dialect!=0x0210)return false;
  sign=(g16(r+2)&2)!=0;max_read=g32(r+32);max_write=g32(r+36);if(max_read>65536)max_read=65536;if(max_write>65536)max_write=65536;
  return true;
 }
 // blob = SPNEGO/NTLM bytes. Returns status via this->status; response token is returned in buf (offset/len).
 bool session_setup(const uint8_t* token,unsigned n,unsigned& tok_off,unsigned& tok_len){
  unsigned o=begin(SESSION_SETUP);uint8_t* b=buf+o;for(unsigned i=0;i<24;++i)b[i]=0;
  p16(b,25);b[3]=1;p16(b+12,uint16_t(H+24));p16(b+14,uint16_t(n));    // signing enabled, token follows the fixed part
  for(unsigned i=0;i<n;++i)b[24+i]=token[i];
  unsigned bo,bl;if(!transact(o+24+n,SESSION_SETUP,bo,bl))return false;
  tok_off=tok_len=0;
  if(bl>=8){const unsigned off=g16(buf+bo+4),len=g16(buf+bo+6);if(off>=H&&off+len<=bo+bl+H){tok_off=off;tok_len=len;}}
  return true;
 }
 // user: "name" or "DOMAIN\name".
 uint8_t nt_hash_used[16]{};   // the hash of the last login (what SMB SAVE keeps; the password itself is never kept)
 bool logon(const char* user_in,const char* password,const uint8_t* nth_in=nullptr){
  char user[96],domain[96];unsigned u=0,d=0;domain[0]=0;
  const char* sl=user_in;for(const char* p=user_in;*p;++p)if(*p=='\\')sl=p+1;
  if(sl!=user_in){for(const char* p=user_in;p+1<sl&&d<90;++p)domain[d++]=*p;domain[d]=0;}
  for(const char* p=sl;*p&&u<90;++p)user[u++]=*p;user[u]=0;
  uint8_t ntlm[1700],tok[1800];
  unsigned n1=ntlm_negotiate(ntlm);unsigned t1=spnego_init(tok,ntlm,n1);
  unsigned off,len;if(!session_setup(tok,t1,off,len))return false;
  if(status!=ST_MORE||!len){return false;}
  NtlmChallenge ch;if(!ntlm_parse_challenge(buf+off,len,ch))return false;
  uint8_t cc[8];tp->random(cc,8);
  uint8_t out[1700];uint8_t k[16];
  const unsigned n3=ntlm_authenticate(out,sizeof out,ch,user,domain,password,"MOKI64",cc,tp->now100ns(),k,nth_in);if(!n3)return false;
  if(nth_in){for(unsigned i=0;i<16;++i)nt_hash_used[i]=nth_in[i];}else nt_hash(password,nt_hash_used);
  unsigned t3=spnego_resp(tok,out,n3);
  for(unsigned i=0;i<16;++i)key[i]=k[i];
  if(!session_setup(tok,t3,off,len))return false;
  if(status!=ST_OK)return false;
  signed_in=true;return true;
 }
 bool tree_connect(const char* host,const char* share){
  char path[300];unsigned n=0;path[n++]='\\';path[n++]='\\';for(const char* p=host;*p&&n<150;++p)path[n++]=*p;path[n++]='\\';for(const char* p=share;*p&&n<290;++p)path[n++]=*p;path[n]=0;
  unsigned o=begin(TREE_CONNECT);uint8_t* b=buf+o;for(unsigned i=0;i<8;++i)b[i]=0;
  p16(b,9);p16(b+4,uint16_t(H+8));
  const unsigned pl=to_utf16(path,b+8,512);p16(b+6,uint16_t(pl));
  unsigned bo,bl;if(!transact(o+8+pl,TREE_CONNECT,bo,bl))return false;
  if(status!=ST_OK)return false;
  tree=g32(buf+36);return true;
 }
 // Opens a file or folder. access/disposition/options per MS-SMB2. Fills id and (optionally) the size.
 bool create(const char* path,uint32_t access,uint32_t disposition,uint32_t options,uint32_t attrs,FileId& id,uint64_t* size=nullptr){
  unsigned o=begin(CREATE);uint8_t* b=buf+o;for(unsigned i=0;i<56;++i)b[i]=0;
  p16(b,57);p32(b+4,2);p32(b+24,access);p32(b+28,attrs);p32(b+32,7);p32(b+36,disposition);p32(b+40,options);p16(b+44,uint16_t(H+56));
  char p[300];unsigned n=0;for(const char* q=path;*q&&n<290;++q)p[n++]=*q=='/'?'\\':*q;p[n]=0;
  const unsigned pl=to_utf16(p,b+56,520);p16(b+46,uint16_t(pl));if(path[n]||(n&&!pl)){status=ST_BAD_NAME;return false;}   // 0.89.0: never a name cut short (it could be another file)
  unsigned pad=0;if(!pl){b[56]=0;pad=1;}                                   // an empty name still needs one byte of buffer
  unsigned bo,bl;if(!transact(o+56+pl+pad,CREATE,bo,bl))return false;
  if(status!=ST_OK||bl<88)return false;
  const uint8_t* r=buf+bo;if(size)*size=g64(r+48);for(unsigned i=0;i<16;++i)id.b[i]=r[64+i];return true;
 }
 bool close(const FileId& id){
  unsigned o=begin(CLOSE);uint8_t* b=buf+o;for(unsigned i=0;i<24;++i)b[i]=0;p16(b,24);for(unsigned i=0;i<16;++i)b[8+i]=id.b[i];
  unsigned bo,bl;return transact(o+24,CLOSE,bo,bl)&&status==ST_OK;
 }
 // Lists a folder. cb(entry) returns false to stop. Names "." and ".." are skipped.
 template<class F> bool list(const char* path,F cb){
  FileId id;if(!create(path,0x00100081u,1,1,0,id))return false;
  bool ok=true,first=true;
  for(;;){
   unsigned o=begin(QUERY_DIRECTORY);uint8_t* b=buf+o;for(unsigned i=0;i<32;++i)b[i]=0;
   p16(b,33);b[2]=1;b[3]=first?1:0;for(unsigned i=0;i<16;++i)b[8+i]=id.b[i];
   p16(b+24,uint16_t(H+32));p16(b+26,2);p32(b+28,60000);b[32]='*';b[33]=0;
   first=false;unsigned bo,bl;
   if(!transact(o+34,QUERY_DIRECTORY,bo,bl)){ok=false;break;}
   if(status==ST_NO_MORE_FILES)break;
   if(status!=ST_OK){ok=false;break;}
   const unsigned doff=g16(buf+bo+2),dlen=g32(buf+bo+4);if(doff<H||doff+dlen>bo+bl){ok=false;break;}
   const uint8_t* e=buf+doff;unsigned left=dlen;bool go=true;
   for(;;){
    if(left<64)break;
    const unsigned next=g32(e),nl=g32(e+60);if(64+nl>left)break;
    DirEntry d;d.size=g64(e+40);d.written=g64(e+24);d.attrs=g32(e+56);d.dir=(d.attrs&0x10)!=0;from_utf16(e+64,nl,d.name,sizeof d.name);
    if(!(d.name[0]=='.'&&(!d.name[1]||(d.name[1]=='.'&&!d.name[2]))))go=cb(d);
    if(!go||!next||next>left)break;e+=next;left-=next;
   }
   if(!go)break;
  }
  close(id);return ok;
 }
 // Reads up to len bytes at offset. Returns bytes read, 0 at end, -1 on error.
 int read(const FileId& id,uint64_t off,uint8_t* out,unsigned len){
  if(len>max_read)len=max_read;
  unsigned o=begin(READ);uint8_t* b=buf+o;for(unsigned i=0;i<49;++i)b[i]=0;
  p16(b,49);p32(b+4,len);p64(b+8,off);for(unsigned i=0;i<16;++i)b[16+i]=id.b[i];b[48]=0;
  unsigned bo,bl;if(!transact(o+49,READ,bo,bl))return -1;
  if(status==ST_END_OF_FILE)return 0;
  if(status!=ST_OK||bl<16)return -1;
  const unsigned doff=buf[bo+2],dl=g32(buf+bo+4);
  const unsigned start=doff;if(start+dl>bo+bl||start+dl>cap||dl>len)return -1;
  for(unsigned i=0;i<dl;++i)out[i]=buf[start+i];return int(dl);
 }
 int write(const FileId& id,uint64_t off,const uint8_t* data,unsigned len){
  if(len>max_write)len=max_write;
  unsigned o=begin(WRITE);uint8_t* b=buf+o;for(unsigned i=0;i<48;++i)b[i]=0;
  p16(b,49);p16(b+2,uint16_t(H+48));p32(b+4,len);p64(b+8,off);for(unsigned i=0;i<16;++i)b[16+i]=id.b[i];
  for(unsigned i=0;i<len;++i)b[48+i]=data[i];
  unsigned bo,bl;if(!transact(o+48+len,WRITE,bo,bl))return -1;
  if(status!=ST_OK||bl<16)return -1;
  return int(g32(buf+bo+4));
 }
 bool tree_disconnect(){unsigned o=begin(TREE_DISCONNECT);uint8_t* b=buf+o;p16(b,4);b[2]=b[3]=0;unsigned bo,bl;const bool r=transact(o+4,TREE_DISCONNECT,bo,bl);tree=0;return r;}
 bool logoff(){unsigned o=begin(LOGOFF);uint8_t* b=buf+o;p16(b,4);b[2]=b[3]=0;unsigned bo,bl;const bool r=transact(o+4,LOGOFF,bo,bl);session=0;signed_in=false;return r;}
 bool remove(const char* path,bool folder){   // delete on close
  FileId id;if(!create(path,0x00010000u|0x00100080u,1,(folder?1u:0x40u)|0x1000u,0,id))return false;return close(id);
 }
 // 0.89.0: a new name, or another folder of the same share, for a file or a whole folder: nothing is copied. Never writes over something that is there.
 bool rename(const char* from,const char* to){
  FileId id;if(!create(from,0x00110080u,1,0,0,id))return false;       // may be deleted (what a rename asks for) + read attributes + synchronize
  unsigned o=begin(SET_INFO);uint8_t* b=buf+o;for(unsigned i=0;i<32+24;++i)b[i]=0;
  p16(b,33);b[2]=1;b[3]=10;p16(b+8,uint16_t(H+32));for(unsigned i=0;i<16;++i)b[16+i]=id.b[i];
  char p[300];unsigned n=0;for(const char* q=to;*q&&n<290;++q)p[n++]=*q=='/'?'\\':*q;p[n]=0;
  const unsigned nl=to_utf16(p,b+32+20,520);
  if(!nl||to[n]){close(id);status=ST_BAD_NAME;return false;}
  p32(b+32+16,nl);unsigned len=20+nl;while(len<24)b[32+len++]=0;p32(b+4,len);
  unsigned bo,bl;const bool sent=transact(o+32+len,SET_INFO,bo,bl);const uint32_t st=status;
  if(!sent)return false;
  close(id);if(status==0xffffffffu)return false;
  status=st;return st==ST_OK;}
 // 0.109.0: the date of the last change (FileBasicInformation), so that a copy can carry the date of its original. The file has to be open for it (0x100).
 bool set_written(const FileId& id,uint64_t when){
  unsigned o=begin(SET_INFO);uint8_t* b=buf+o;for(unsigned i=0;i<32+40;++i)b[i]=0;
  p16(b,33);b[2]=1;b[3]=4;p32(b+4,40);p16(b+8,uint16_t(H+32));for(unsigned i=0;i<16;++i)b[16+i]=id.b[i];
  p64(b+32+16,when);                                                         // zero elsewhere: leave the other dates and the attributes alone
  unsigned bo,bl;return transact(o+72,SET_INFO,bo,bl)&&status==ST_OK;}
 // 0.89.0: the server copies between two of its own files (FSCTL_SRV_COPYCHUNK), so nothing crosses the network. First the key of the open source.
 bool ioctl(const FileId& id,uint32_t code,const uint8_t* in,unsigned n,unsigned max_out,unsigned& off,unsigned& len){
  unsigned o=begin(IOCTL);uint8_t* b=buf+o;for(unsigned i=0;i<56;++i)b[i]=0;
  p16(b,57);p32(b+4,code);for(unsigned i=0;i<16;++i)b[8+i]=id.b[i];p32(b+24,n?H+56:0);p32(b+28,n);p32(b+44,max_out);p32(b+48,1);
  for(unsigned i=0;i<n;++i)b[56+i]=in[i];
  unsigned pad=0;if(!n){b[56]=0;pad=1;}
  unsigned bo,bl;if(!transact(o+56+n+pad,IOCTL,bo,bl))return false;
  if(status!=ST_OK||bl<48)return false;
  off=g32(buf+bo+32);len=g32(buf+bo+36);
  if(off<H||off>bo+bl||len>bo+bl-off){status=ST_BAD_SHARE;return false;}
  return true;}
 bool copy_key(const FileId& from,uint8_t key24[24]){
  unsigned off,len;if(!ioctl(from,0x00140078u,nullptr,0,32,off,len)||len<24)return false;
  for(unsigned i=0;i<24;++i)key24[i]=buf[off+i];return true;}
 // Up to 8 MB in pieces of 1 MB (what every server allows). Returns the bytes copied, -1 when it did not work (status says why). `to` must be open for reading and writing.
 int64_t copy_chunks(const uint8_t key24[24],const FileId& to,uint64_t at,uint64_t bytes){
  uint8_t in[32+8*24];for(auto& x:in)x=0;for(unsigned i=0;i<24;++i)in[i]=key24[i];
  if(bytes>8u<<20)bytes=8u<<20;
  unsigned n=0;for(uint64_t d=0;d<bytes;++n){const uint32_t k=bytes-d<(1u<<20)?uint32_t(bytes-d):1u<<20;p64(in+32+n*24,at+d);p64(in+32+n*24+8,at+d);p32(in+32+n*24+16,k);d+=k;}
  p32(in+24,n);
  unsigned off,len;if(!ioctl(to,0x001440F2u,in,32+n*24,12,off,len)||len<12)return -1;
  const uint32_t done=g32(buf+off+8);return done==bytes?int64_t(done):-1;}
 bool make_folder(const char* path){FileId id;if(!create(path,0x00100080u|0x2u,2,1,0x10,id))return false;return close(id);}
};
}
#pragma GCC diagnostic pop
