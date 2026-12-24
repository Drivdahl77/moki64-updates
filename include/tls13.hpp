// TLS 1.3 (RFC 8446), the client's side, for secure pages (0.80.0). BearSSL has TLS 1.2 only; its cryptography is used here (curves, hashes,
// ciphers, certificates) and the protocol is this file. Nothing about networks: bytes from the site go in with feed(), what must be sent waits
// in `out`, and the page's bytes come out through a callback. tests/tls13.cpp runs it against OpenSSL.
//
// What it does: X25519 and P-256 key exchange, ChaCha20-Poly1305 and AES-GCM, sites with RSA (PSS) and ECDSA certificates, key updates.
// What it leaves out: tickets for a quicker second visit, sending early data, client certificates (it says it has none), HelloRetryRequest
// (it offers both curves at once, so a site has no ordinary reason to ask again).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "bearssl.h"
namespace tls13{
enum Error{                                      // besides BearSSL's own numbers (certificates: BR_ERR_X509_...) and 256 + an alert from the site
 E_NONE=0,E_OLD=1000,                            // E_OLD: the site answered with an older TLS
 E_FORMAT,E_ORDER,E_RETRY,E_SIGNATURE,E_FINISHED,E_RECORD,E_TOO_BIG,E_KEY,E_NAME,E_CLOSED
};
inline void put(uint8_t* d,const void* s,size_t n){const uint8_t* q=static_cast<const uint8_t*>(s);for(size_t i=0;i<n;++i)d[i]=q[i];}
inline void wipe(void* p,size_t n){volatile uint8_t* q=static_cast<volatile uint8_t*>(p);while(n--)*q++=0;}
inline bool same(const void* a,const void* b,size_t n){const uint8_t* x=static_cast<const uint8_t*>(a);const uint8_t* y=static_cast<const uint8_t*>(b);uint8_t d=0;for(size_t i=0;i<n;++i)d=uint8_t(d|(x[i]^y[i]));return !d;}
// Reads numbers and pieces from a message without ever going past its end.
struct Reader{
 const uint8_t* p;size_t n;bool ok=true;
 Reader(const uint8_t* q,size_t l):p(q),n(l){}
 const uint8_t* take(size_t k){if(!ok||k>n){ok=false;return p;}const uint8_t* q=p;p+=k;n-=k;return q;}
 unsigned u8(){const uint8_t* q=take(1);return ok?q[0]:0;}
 unsigned u16(){const uint8_t* q=take(2);return ok?unsigned(q[0]<<8|q[1]):0;}
 unsigned u24(){const uint8_t* q=take(3);return ok?unsigned(q[0]<<16|q[1]<<8|q[2]):0;}
 Reader part(size_t k){const uint8_t* q=take(k);return ok?Reader(q,k):Reader(p,0);}
};
struct Writer{
 uint8_t* d;size_t cap,n=0;bool ok=true;
 Writer(uint8_t* q,size_t c):d(q),cap(c){}
 void u8(unsigned v){if(n<cap)d[n++]=uint8_t(v);else ok=false;}
 void u16(unsigned v){u8(v>>8);u8(v&255);}
 void bytes(const void* s,size_t k){if(k>cap-n){ok=false;return;}put(d+n,s,k);n+=k;}
 size_t open(unsigned width){const size_t at=n;for(unsigned i=0;i<width;++i)u8(0);return at;}
 void close(size_t at,unsigned width){if(!ok)return;const size_t l=n-at-width;for(unsigned i=0;i<width;++i)d[at+i]=uint8_t(l>>(8*(width-1-i)));}
};
enum Suite:unsigned{AES128=0x1301,AES256=0x1302,CHACHA=0x1303};
struct Keys{                                     // one direction
 uint8_t secret[48],key[32],iv[12];uint64_t seq=0;bool on=false;br_aes_ct64_ctr_keys aes;
};
struct Client{
 enum Step{Idle,WantHello,WantExtensions,WantCertificate,WantVerify,WantFinished,Open,Closed};
 Step step=Idle;int error=0;
 static constexpr size_t record_max=16384+256,message_max=65536;
 uint8_t rec[5+record_max];size_t rec_n=0;       // the record that is arriving
 uint8_t msg[message_max];size_t msg_n=0;        // handshake messages that are not whole yet
 uint8_t out[5+record_max+1200];size_t out_n=0;  // to be sent
 char host[256];uint8_t session[32];
 br_sha256_context h256;br_sha384_context h384;const br_hash_class* hc=nullptr;size_t hn=0;unsigned suite=0;
 br_hmac_drbg_context rng;
 const br_ec_impl* ec=nullptr;uint8_t sk_x[BR_EC_KBUF_PRIV_MAX_SIZE],sk_p[BR_EC_KBUF_PRIV_MAX_SIZE];br_ec_private_key key_x,key_p;
 uint8_t master[48],client_hs[48],server_hs[48];Keys in,outk;
 bool opened=false;                              // the site has said something
 bool asked_cert=false;uint8_t cert_context[255];unsigned cert_context_n=0;unsigned updates=0;
 br_x509_minimal_context x509;const br_x509_pkey* site_key=nullptr;unsigned usages=0;

 // ---- hashes and keys
 void note(const void* p,size_t n){br_sha256_update(&h256,p,n);br_sha384_update(&h384,p,n);}      // the transcript: every handshake message
 void transcript(uint8_t* o){if(hn==48)br_sha384_out(&h384,o);else br_sha256_out(&h256,o);}
 void hmac(const uint8_t* key,size_t kn,const uint8_t* a,size_t an,const uint8_t* b,size_t bn,uint8_t* o){
  br_hmac_key_context k;br_hmac_context c;br_hmac_key_init(&k,hc,key,kn);br_hmac_init(&c,&k,0);br_hmac_update(&c,a,an);if(bn)br_hmac_update(&c,b,bn);br_hmac_out(&c,o);
  wipe(&k,sizeof k);wipe(&c,sizeof c);
 }
 // HKDF-Expand-Label. Every length asked for here fits in one block of the hash.
 void expand(const uint8_t* secret,const char* label,const uint8_t* context,size_t cn,uint8_t* o,size_t n){
  uint8_t info[80],block[64];Writer w(info,sizeof info);w.u16(unsigned(n));const size_t a=w.open(1);w.bytes("tls13 ",6);size_t l=0;while(label[l])++l;w.bytes(label,l);w.close(a,1);
  const size_t b=w.open(1);w.bytes(context,cn);w.close(b,1);w.u8(1);
  hmac(secret,hn,info,w.n,nullptr,0,block);put(o,block,n);wipe(block,sizeof block);
 }
 void derive(const uint8_t* secret,const char* label,uint8_t* o){uint8_t t[64];transcript(t);expand(secret,label,t,hn,o,hn);}
 void derive_empty(const uint8_t* secret,uint8_t* o){                                             // "derived", over no messages at all
  uint8_t t[64];if(hn==48){br_sha384_context c;br_sha384_init(&c);br_sha384_out(&c,t);}else{br_sha256_context c;br_sha256_init(&c);br_sha256_out(&c,t);}
  expand(secret,"derived",t,hn,o,hn);
 }
 void use(Keys& k,const uint8_t* secret){
  const size_t kn=suite==AES128?16:32;uint8_t s[48];put(s,secret,hn);put(k.secret,s,hn);expand(s,"key",nullptr,0,k.key,kn);expand(s,"iv",nullptr,0,k.iv,12);
  if(suite!=CHACHA)br_aes_ct64_ctr_init(&k.aes,k.key,kn);
  k.seq=0;k.on=true;wipe(s,sizeof s);
 }
 // ---- records
 void seal_open(Keys& k,bool encrypt,const uint8_t* head,uint8_t* data,size_t n,uint8_t* tag){
  uint8_t nonce[12];put(nonce,k.iv,12);for(unsigned i=0;i<8;++i)nonce[11-i]=uint8_t(nonce[11-i]^(k.seq>>(8*i)));
  ++k.seq;
  if(suite==CHACHA)br_poly1305_ctmul_run(k.key,nonce,data,n,head,5,tag,br_chacha20_ct_run,encrypt);
  else{br_gcm_context g;br_gcm_init(&g,&k.aes.vtable,br_ghash_ctmul64);br_gcm_reset(&g,nonce,12);br_gcm_aad_inject(&g,head,5);br_gcm_flip(&g);br_gcm_run(&g,encrypt,data,n);br_gcm_get_tag(&g,tag);wipe(&g,sizeof g);}
 }
 bool send(unsigned type,const void* p,size_t n){                                                 // one record into `out`
  const size_t body=outk.on?n+1+16:n;
  if(n>16384||out_n+5+body>sizeof out)return false;
  uint8_t* r=out+out_n;r[0]=outk.on?23:uint8_t(type);r[1]=3;r[2]=3;r[3]=uint8_t(body>>8);r[4]=uint8_t(body);put(r+5,p,n);
  if(outk.on){r[5+n]=uint8_t(type);seal_open(outk,true,r,r+5,n+1,r+5+n+1);}
  out_n+=5+body;return true;
 }
 void sent(size_t n){for(size_t i=n;i<out_n;++i)out[i-n]=out[i];out_n-=n;}                        // the network took n bytes of `out`
 bool fail(int e,unsigned alert=0){
  if(!error){error=e;if(alert){const uint8_t a[2]={2,uint8_t(alert)};send(21,a,2);}}
  forget();step=Closed;return false;
 }
 void forget(){
  wipe(&in,sizeof in);wipe(&outk,sizeof outk);wipe(master,48);wipe(client_hs,48);wipe(server_hs,48);wipe(sk_x,sizeof sk_x);wipe(sk_p,sizeof sk_p);wipe(&rng,sizeof rng);
 }
 // ---- the handshake
 // days, seconds: the date as BearSSL wants it (days since January 1 of year 0). seed: bytes nobody can guess.
 void start(const char* name,const br_x509_trust_anchor* anchors,size_t anchors_n,uint32_t days,uint32_t seconds,const void* seed,size_t seed_n){
  step=WantHello;error=0;rec_n=msg_n=out_n=0;asked_cert=false;cert_context_n=0;updates=0;site_key=nullptr;hc=nullptr;hn=0;suite=0;in.on=outk.on=false;in.seq=outk.seq=0;opened=false;
  unsigned hl=0;while(name[hl]&&hl<255){host[hl]=name[hl];++hl;}host[hl]=0;
  br_sha256_init(&h256);br_sha384_init(&h384);br_hmac_drbg_init(&rng,&br_sha256_vtable,seed,seed_n);
  br_x509_minimal_init_full(&x509,anchors,anchors_n);if(days)br_x509_minimal_set_time(&x509,days,seconds);
  ec=br_ec_get_default();
  uint8_t px[BR_EC_KBUF_PUB_MAX_SIZE],pp[BR_EC_KBUF_PUB_MAX_SIZE];br_ec_public_key qx,qp;
  if(!br_ec_keygen(&rng.vtable,ec,&key_x,sk_x,BR_EC_curve25519)||!br_ec_keygen(&rng.vtable,ec,&key_p,sk_p,BR_EC_secp256r1)
     ||br_ec_compute_pub(ec,&qx,px,&key_x)!=32||br_ec_compute_pub(ec,&qp,pp,&key_p)!=65){fail(E_KEY);return;}
  uint8_t random[32];br_hmac_drbg_generate(&rng,random,32);br_hmac_drbg_generate(&rng,session,32);
  uint8_t m[1024];Writer w(m,sizeof m);
  w.u8(1);const size_t all=w.open(3);w.u16(0x0303);w.bytes(random,32);w.u8(32);w.bytes(session,32);
  w.u16(6);w.u16(CHACHA);w.u16(AES128);w.u16(AES256);w.u8(1);w.u8(0);
  const size_t ext=w.open(2);
  bool number=true;for(unsigned i=0;i<hl;++i)if(!((host[i]>='0'&&host[i]<='9')||host[i]=='.'))number=false;
  if(!number){w.u16(0);const size_t a=w.open(2),b=w.open(2);w.u8(0);w.u16(hl);w.bytes(host,hl);w.close(b,2);w.close(a,2);}   // the site's name
  w.u16(10);w.u16(6);w.u16(4);w.u16(29);w.u16(23);                                               // curves: X25519, P-256
  static constexpr uint16_t sigs[]={0x0403,0x0804,0x0503,0x0805,0x0806,0x0603,0x0401,0x0501,0x0601};   // the last three: only inside certificates
  w.u16(13);w.u16(2+sizeof sigs);w.u16(sizeof sigs);for(auto s:sigs)w.u16(s);
  w.u16(43);w.u16(3);w.u8(2);w.u16(0x0304);                                                      // TLS 1.3 and nothing older
  w.u16(51);const size_t ks=w.open(2),kl=w.open(2);w.u16(29);w.u16(32);w.bytes(px,32);w.u16(23);w.u16(65);w.bytes(pp,65);w.close(kl,2);w.close(ks,2);
  w.close(ext,2);w.close(all,3);
  if(!w.ok){fail(E_NAME);return;}
  note(m,w.n);send(22,m,w.n);out[2]=1;                                                           // (the first record says 0x0301, for old equipment on the way)
 }
 bool on_hello(const uint8_t* p,size_t n,const uint8_t* whole,size_t whole_n){
  static constexpr uint8_t retry[32]={0xCF,0x21,0xAD,0x74,0xE5,0x9A,0x61,0x11,0xBE,0x1D,0x8C,0x02,0x1E,0x65,0xB8,0x91,0xC2,0xA2,0x11,0x16,0x7A,0xBB,0x8C,0x5E,0x07,0x9E,0x09,0xE2,0xC8,0xA8,0x33,0x9C};
  Reader r(p,n);const unsigned legacy=r.u16();const uint8_t* random=r.take(32);const unsigned sn=r.u8();const uint8_t* sid=r.take(sn);const unsigned cs=r.u16(),comp=r.u8();
  if(!r.ok)return fail(E_FORMAT,50);
  Reader e=r.n?r.part(r.u16()):Reader(p,0);if(!r.ok)return fail(E_FORMAT,50);
  unsigned version=0,group=0;Reader share(p,0);
  while(e.n){const unsigned type=e.u16();Reader x=e.part(e.u16());if(!e.ok)return fail(E_FORMAT,50);
   if(type==43){version=x.u16();if(!x.ok||x.n)return fail(E_FORMAT,50);}
   else if(type==51){group=x.u16();if(x.n>=2)share=x.part(x.u16());}}
  if(version==0)return fail(E_OLD,70);
  if(legacy!=0x0303||version!=0x0304||comp||sn!=32||!same(sid,session,32))return fail(E_FORMAT,47);
  if(same(random,retry,32))return fail(E_RETRY,40);
  if(cs!=AES128&&cs!=AES256&&cs!=CHACHA)return fail(E_FORMAT,47);
  suite=cs;hc=cs==AES256?&br_sha384_vtable:&br_sha256_vtable;hn=cs==AES256?48:32;
  uint8_t secret[32];
  if(group==29&&share.n==32){
   uint8_t u[32];put(u,share.p,32);if(!ec->mul(u,32,key_x.x,key_x.xlen,BR_EC_curve25519))return fail(E_KEY,47);
   uint8_t any=0;for(auto b:u)any=uint8_t(any|b);if(!any)return fail(E_KEY,47);put(secret,u,32);wipe(u,32);
  }else if(group==23&&share.n==65&&share.p[0]==4){
   uint8_t u[65];put(u,share.p,65);if(!ec->mul(u,65,key_p.x,key_p.xlen,BR_EC_secp256r1))return fail(E_KEY,47);put(secret,u+1,32);wipe(u,65);
  }else return fail(E_KEY,47);
  note(whole,whole_n);
  uint8_t zero[48]={},early[48],t[48],hs[48];
  hmac(zero,hn,zero,hn,nullptr,0,early);derive_empty(early,t);hmac(t,hn,secret,32,nullptr,0,hs);
  derive(hs,"c hs traffic",client_hs);derive(hs,"s hs traffic",server_hs);
  derive_empty(hs,t);hmac(t,hn,zero,hn,nullptr,0,master);
  use(in,server_hs);use(outk,client_hs);
  wipe(secret,32);wipe(t,48);wipe(hs,48);wipe(sk_x,sizeof sk_x);wipe(sk_p,sizeof sk_p);
  step=WantExtensions;return true;
 }
 bool on_certificate(const uint8_t* p,size_t n){
  Reader r(p,n);if(r.u8())return fail(E_FORMAT,50);
  Reader l=r.part(r.u24());if(!r.ok||r.n||!l.n)return fail(E_FORMAT,50);
  const br_x509_class** x=&x509.vtable;(*x)->start_chain(x,host);
  while(l.n){Reader c=l.part(l.u24());l.part(l.u16());if(!l.ok||!c.n)return fail(E_FORMAT,50);
   (*x)->start_cert(x,uint32_t(c.n));(*x)->append(x,c.p,c.n);(*x)->end_cert(x);}
  const unsigned e=(*x)->end_chain(x);if(e)return fail(int(e),e==BR_ERR_X509_EXPIRED?45:e==BR_ERR_X509_NOT_TRUSTED?48:42);
  site_key=(*x)->get_pkey(x,&usages);if(!site_key||!(usages&BR_KEYTYPE_SIGN))return fail(E_SIGNATURE,43);
  return true;
 }
 // The site proves that the certificate is its own: a signature over everything said so far.
 bool on_verify(const uint8_t* p,size_t n){
  Reader r(p,n);const unsigned alg=r.u16();Reader s=r.part(r.u16());if(!r.ok||r.n)return fail(E_FORMAT,50);
  uint8_t t[64];transcript(t);
  uint8_t text[64+34+48];for(unsigned i=0;i<64;++i)text[i]=0x20;put(text+64,"TLS 1.3, server CertificateVerify",34);put(text+98,t,hn);
  const br_hash_class* h;size_t dn;uint8_t d[64];int curve=0;
  switch(alg){
   case 0x0403:h=&br_sha256_vtable;dn=32;curve=BR_EC_secp256r1;break;case 0x0503:h=&br_sha384_vtable;dn=48;curve=BR_EC_secp384r1;break;case 0x0603:h=&br_sha512_vtable;dn=64;curve=BR_EC_secp521r1;break;
   case 0x0804:h=&br_sha256_vtable;dn=32;break;case 0x0805:h=&br_sha384_vtable;dn=48;break;case 0x0806:h=&br_sha512_vtable;dn=64;break;
   default:return fail(E_SIGNATURE,47);
  }
  br_hash_compat_context c;h->init(&c.vtable);h->update(&c.vtable,text,98+hn);h->out(&c.vtable,d);
  bool good=false;
  if(curve){if(site_key->key_type==BR_KEYTYPE_EC&&site_key->key.ec.curve==curve)good=br_ecdsa_vrfy_asn1_get_default()(ec,d,dn,&site_key->key.ec,s.p,s.n)==1;}
  else if(site_key->key_type==BR_KEYTYPE_RSA)good=br_rsa_pss_vrfy_get_default()(s.p,s.n,h,h,d,dn,&site_key->key.rsa)==1;
  return good||fail(E_SIGNATURE,51);
 }
 void finished(const uint8_t* secret,uint8_t* o){uint8_t k[48],t[64];expand(secret,"finished",nullptr,0,k,hn);transcript(t);hmac(k,hn,t,hn,nullptr,0,o);wipe(k,48);}
 bool on_finished(const uint8_t* p,size_t n,const uint8_t* whole,size_t whole_n){
  uint8_t want[64];finished(server_hs,want);if(n!=hn||!same(p,want,hn))return fail(E_FINISHED,51);
  note(whole,whole_n);
  uint8_t client_ap[48],server_ap[48];derive(master,"c ap traffic",client_ap);derive(master,"s ap traffic",server_ap);
  const uint8_t ccs=1;outk.on=false;send(20,&ccs,1);outk.on=true;                                  // means nothing in TLS 1.3; for old equipment on the way
  if(asked_cert){uint8_t m[4+1+255+3];Writer w(m,sizeof m);w.u8(11);const size_t a=w.open(3);w.u8(cert_context_n);w.bytes(cert_context,cert_context_n);w.u8(0);w.u16(0);w.close(a,3);note(m,w.n);send(22,m,w.n);}
  uint8_t f[4+48];f[0]=20;f[1]=f[2]=0;f[3]=uint8_t(hn);finished(client_hs,f+4);send(22,f,4+hn);
  use(in,server_ap);use(outk,client_ap);wipe(client_ap,48);wipe(server_ap,48);wipe(client_hs,48);wipe(server_hs,48);wipe(master,48);
  step=Open;return true;
 }
 bool renew(Keys& k){uint8_t s[48];expand(k.secret,"traffic upd",nullptr,0,s,hn);use(k,s);wipe(s,48);return true;}
 bool on_message(unsigned type,const uint8_t* p,size_t n,const uint8_t* whole,size_t whole_n,bool last){       // last: nothing follows it in the buffer
  if(step==WantHello){if(type!=2)return fail(E_ORDER,10);if(!last)return fail(E_ORDER,10);return on_hello(p,n,whole,whole_n);}
  if(step==WantExtensions){if(type!=8)return fail(E_ORDER,10);Reader r(p,n);Reader e=r.part(r.u16());if(!r.ok||r.n)return fail(E_FORMAT,50);
   while(e.n){e.u16();e.part(e.u16());if(!e.ok)return fail(E_FORMAT,50);}
   note(whole,whole_n);step=WantCertificate;return true;}
  if(step==WantCertificate){
   if(type==13&&!asked_cert){Reader r(p,n);cert_context_n=r.u8();put(cert_context,r.take(cert_context_n),r.ok?cert_context_n:0);if(!r.ok)return fail(E_FORMAT,50);asked_cert=true;note(whole,whole_n);return true;}
   if(type!=11)return fail(E_ORDER,10);
   if(!on_certificate(p,n))return false;
   note(whole,whole_n);step=WantVerify;return true;}
  if(step==WantVerify){if(type!=15)return fail(E_ORDER,10);if(!on_verify(p,n))return false;note(whole,whole_n);step=WantFinished;return true;}
  if(step==WantFinished){if(type!=20||!last)return fail(E_ORDER,10);return on_finished(p,n,whole,whole_n);}
  if(type==4)return true;                                                                         // a ticket for next time: not used
  if(type==24){
   if(n!=1||p[0]>1||!last||++updates>1000)return fail(E_FORMAT,47);
   renew(in);if(p[0]==1){const uint8_t m[5]={24,0,0,1,0};if(!send(22,m,5))return fail(E_TOO_BIG,80);renew(outk);}
   return true;}
  return fail(E_ORDER,10);
 }
 bool on_handshake(const uint8_t* p,size_t n){
  if(!n)return fail(E_FORMAT,10);
  if(n>sizeof msg-msg_n)return fail(E_TOO_BIG,50);
  put(msg+msg_n,p,n);msg_n+=n;
  size_t at=0;
  while(msg_n-at>=4){
   const size_t l=size_t(msg[at+1])<<16|size_t(msg[at+2])<<8|msg[at+3];
   if(l>sizeof msg-4)return fail(E_TOO_BIG,50);
   if(msg_n-at<4+l)break;
   if(!on_message(msg[at],msg+at+4,l,msg+at,4+l,at+4+l==msg_n))return false;
   at+=4+l;
  }
  for(size_t i=at;i<msg_n;++i)msg[i-at]=msg[i];
  msg_n-=at;return true;
 }
 // Bytes from the site. page(data, n) gets what it says once the connection is open. False: closed or failed (`error`).
 template<class F> bool feed(const uint8_t* p,size_t n,F page){
  while(n){
   if(step==Closed||step==Idle)return false;
   if(rec_n<5){rec[rec_n++]=*p++;--n;
    if(rec_n<5)continue;
    const size_t l=size_t(rec[3])<<8|rec[4];
    if(rec[1]!=3||rec[0]<20||rec[0]>23)return fail(E_RECORD,10);
    if(l>record_max||(!in.on&&l>16384)||!l)return fail(E_RECORD,22);}
   const size_t need=5+(size_t(rec[3])<<8|rec[4]);const size_t k=need-rec_n<n?need-rec_n:n;put(rec+rec_n,p,k);rec_n+=k;p+=k;n-=k;
   if(rec_n<need)return true;
   rec_n=0;if(!on_record(need-5,page))return false;
  }
  return step!=Closed;
 }
 template<class F> bool on_record(size_t l,F page){
  unsigned type=rec[0];uint8_t* d=rec+5;
  if(type==20){if(step==Open||step==WantHello||l!=1||d[0]!=1){if(step==WantHello&&l==1&&d[0]==1)return true;return fail(E_RECORD,10);}return true;}   // see on_finished: ignored
  if(in.on){
   if(type!=23)return fail(E_RECORD,10);
   if(l<17)return fail(E_RECORD,50);
   l-=16;uint8_t tag[16];seal_open(in,false,rec,d,l,tag);if(!same(tag,d+l,16))return fail(E_RECORD,20);
   while(l&&!d[l-1])--l;                                                                          // padding
   if(!l)return fail(E_RECORD,10);
   type=d[--l];if(l>16384)return fail(E_RECORD,22);
  }else if(type==23)return fail(E_RECORD,10);
  if(type==21){
   if(l!=2)return fail(E_FORMAT,50);
   if(d[1]==0){forget();step=Closed;if(!opened)error=E_CLOSED;return false;}
   return fail(256+d[1]);}
  if(type==22)return on_handshake(d,l);
  if(msg_n)return fail(E_ORDER,10);                                                               // a message was cut in two by something else
  if(type==23&&step==Open){opened=true;if(l)page(d,l);return true;}
  return fail(E_ORDER,10);
 }
 // Something for the site; as much as fits in one record and in `out`. Returns how much it took.
 size_t write(const void* p,size_t n){if(step!=Open)return 0;const size_t room=sizeof out-out_n;if(room<=5+17+300)return 0;size_t k=room-5-17-300;if(k>16384)k=16384;if(k>n)k=n;if(k&&!send(23,p,k))return 0;return k;}
 void close(){if(step==Open){const uint8_t a[2]={1,0};send(21,a,2);}if(step!=Closed){forget();step=Closed;}}
};
}
