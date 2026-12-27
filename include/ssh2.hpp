// SSH 2 (RFC 4251-4254, 8731), the client's side (0.81.0): logging in to another computer over an encrypted link. No network and no screen
// here: bytes from the other computer go in with feed(), what must be sent waits in `out`, step() does the work and stops where a person has
// to answer (Trust: is this the right computer? Login: the password). tests/ssh2_test.py runs it against OpenSSH's own server.
//
// One way of doing each thing, the one every OpenSSH since 2014 has: curve25519-sha256, ssh-ed25519 host keys, chacha20-poly1305@openssh.com;
// passwords (also when the other side asks for them as a question); new keys when the other side wants them; the strict key exchange of 2023.
#pragma once
#include "ed25519.hpp"
namespace ssh2{
inline void put(uint8_t* d,const void* s,size_t n){const uint8_t* q=static_cast<const uint8_t*>(s);for(size_t i=0;i<n;++i)d[i]=q[i];}
inline void wipe(void* p,size_t n){volatile uint8_t* q=static_cast<volatile uint8_t*>(p);while(n--)*q++=0;}
inline bool same(const uint8_t* a,const uint8_t* b,size_t n){uint8_t d=0;for(size_t i=0;i<n;++i)d=uint8_t(d|(a[i]^b[i]));return !d;}
inline size_t length(const char* s){size_t n=0;while(s[n])++n;return n;}
inline uint32_t be32(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
inline void be32(uint8_t* p,uint32_t v){p[0]=uint8_t(v>>24);p[1]=uint8_t(v>>16);p[2]=uint8_t(v>>8);p[3]=uint8_t(v);}
struct Reader{
 const uint8_t* p;size_t n;bool ok=true;
 const uint8_t* take(size_t k){if(!ok||k>n){ok=false;return p;}const uint8_t* q=p;p+=k;n-=k;return q;}
 unsigned u8(){const uint8_t* q=take(1);return ok?q[0]:0;}
 uint32_t u32(){const uint8_t* q=take(4);return ok?be32(q):0;}
 const uint8_t* str(size_t& l){l=u32();const uint8_t* q=take(l);if(!ok)l=0;return q;}
 bool is(const char* s){size_t l;const uint8_t* q=str(l);if(!ok||l!=length(s))return false;for(size_t i=0;i<l;++i)if(q[i]!=uint8_t(s[i]))return false;return true;}
 bool lists(const char* s){                          // a comma-separated list that names s
  size_t l;const uint8_t* q=str(l);if(!ok)return false;const size_t sn=length(s);
  for(size_t a=0;a<=l;){size_t b=a;while(b<l&&q[b]!=',')++b;if(b-a==sn){size_t i=0;while(i<sn&&q[a+i]==uint8_t(s[i]))++i;if(i==sn)return true;}a=b+1;}
  return false;}
};
struct Writer{
 uint8_t* d;size_t cap,n=0;bool ok=true;
 Writer(uint8_t* q,size_t c):d(q),cap(c){}
 void u8(unsigned v){if(n<cap)d[n++]=uint8_t(v);else ok=false;}
 void u32(uint32_t v){for(int s=24;s>=0;s-=8)u8(v>>s&255);}
 void raw(const void* s,size_t k){if(!ok||k>cap-n){ok=false;return;}put(d+n,s,k);n+=k;}
 void str(const void* s,size_t k){u32(uint32_t(k));raw(s,k);}
 void str(const char* s){str(s,length(s));}
};
// Poly1305 (RFC 8439), 26 bits at a time. (BearSSL only has it welded to the way TLS uses it.)
inline void poly1305(const uint8_t* key,const uint8_t* m,size_t n,uint8_t* tag){
 const auto le=[](const uint8_t* q){return uint32_t(q[0])|uint32_t(q[1])<<8|uint32_t(q[2])<<16|uint32_t(q[3])<<24;};
 constexpr uint32_t M=0x3ffffff;
 const uint32_t r[5]={le(key)&0x3ffffff,(le(key+3)>>2)&0x3ffff03,(le(key+6)>>4)&0x3ffc0ff,(le(key+9)>>6)&0x3f03fff,(le(key+12)>>8)&0x00fffff};
 uint32_t h[5]={};
 while(n){
  uint8_t b[17]={};const size_t k=n<16?n:16;put(b,m,k);b[k]=1;m+=k;n-=k;
  h[0]+=le(b)&M;h[1]+=(le(b+3)>>2)&M;h[2]+=(le(b+6)>>4)&M;h[3]+=(le(b+9)>>6)&M;h[4]+=(le(b+12)>>8)|uint32_t(b[16])<<24;
  uint64_t t[5]={};for(int i=0;i<5;++i)for(int j=0;j<5;++j)t[(i+j)%5]+=uint64_t(h[i])*(i+j>=5?r[j]*5:r[j]);
  uint64_t c=0;for(int i=0;i<5;++i){t[i]+=c;h[i]=uint32_t(t[i])&M;c=t[i]>>26;}
  c=h[0]+c*5;h[0]=uint32_t(c)&M;h[1]+=uint32_t(c>>26);
 }
 for(int round=0;round<2;++round){uint32_t c=0;for(auto& x:h){x+=c;c=x>>26;x&=M;}h[0]+=c*5;}
 uint32_t g[5],c=5;for(int i=0;i<5;++i){g[i]=h[i]+c;c=g[i]>>26;g[i]&=M;}
 const uint32_t pick=0-c;for(int i=0;i<5;++i)h[i]=(h[i]&~pick)|(g[i]&pick);           // h >= 2^130-5: take h minus that
 const uint32_t w[4]={h[0]|h[1]<<26,h[1]>>6|h[2]<<20,h[2]>>12|h[3]<<14,h[3]>>18|h[4]<<8};
 uint64_t f=0;for(int i=0;i<4;++i){f+=uint64_t(w[i])+le(key+16+4*i);for(int j=0;j<4;++j)tag[4*i+j]=uint8_t(f>>(8*j));f>>=32;}
}
enum Error{E_NONE,E_VERSION,E_NOT_SSH,E_DAMAGED,E_ORDER,E_KEX,E_HOSTKEY,E_CIPHER,E_KEY,E_SIGNATURE,E_LOGIN,E_NEW_PASSWORD,E_CHANNEL,E_REQUEST,E_LEFT,E_UNTRUSTED,E_CUT};
struct Keys{uint8_t k[64];bool on=false;};           // the first half for what is said, the second for how long it is
struct Client{
 enum Step{Idle,Version,Agree,Trust,Login,LoggingIn,Opening,Ready,Starting,Running,Ended};
 Step step_=Idle;int error=0;uint32_t reason=0;
 static constexpr size_t in_max=65536,out_max=65536,packet_max=35000;
 static constexpr uint32_t window=1u<<20;
 uint8_t in[in_max];size_t in_n=0;uint8_t out[out_max];size_t out_n=0;
 uint8_t packet[packet_max+8];                        // the packet being looked at
 uint32_t have=0;                                     // its length, once that has been decrypted
 Keys rx,tx,next_rx,next_tx;uint32_t rx_seq=0,tx_seq=0;
 char theirs[256];uint8_t my_init[600];size_t my_init_n=0;br_sha256_context init_hash;
 uint8_t their_init[8192];size_t their_init_n=0;
 uint8_t session[32],host_hash[32];bool have_session=false;bool strict=false;
 bool sent_init=false,got_init=false,skip_guess=false,wait_newkeys=false;
 br_hmac_drbg_context rng;const br_ec_impl* ec=nullptr;uint8_t sk[BR_EC_KBUF_PRIV_MAX_SIZE],pub[32];br_ec_private_key key;
 char user[96],pass[128];bool asked_question=false,service=false;unsigned questions=0;
 uint32_t peer=0,peer_window=0,peer_packet=0,used=0;bool eof=false,close_sent=false;
 int status=-1;                                       // how the other computer's command ended; -1: it did not say

 bool fail(int e){if(!error)error=e;step_=Ended;forget();return false;}
 void forget(){wipe(pass,sizeof pass);wipe(sk,sizeof sk);wipe(&rx,sizeof rx);wipe(&tx,sizeof tx);wipe(&next_rx,sizeof next_rx);wipe(&next_tx,sizeof next_tx);wipe(&rng,sizeof rng);}
 // ---- packets
 static void chacha(const uint8_t* k,uint32_t seq,uint32_t block,uint8_t* d,size_t n){uint8_t iv[12]={};be32(iv+8,seq);br_chacha20_ct_run(k,iv,block,d,n);}
 bool send(const uint8_t* p,size_t n){
  const size_t unit=8,plain=1+n+(tx.on?0:4);size_t pad=unit-plain%unit;if(pad<4)pad+=unit;
  const size_t len=1+n+pad,all=4+len+(tx.on?16:0);
  if(all>out_max-out_n)return fail(E_DAMAGED);
  uint8_t* d=out+out_n;be32(d,uint32_t(len));d[4]=uint8_t(pad);put(d+5,p,n);
  if(tx.on){br_hmac_drbg_generate(&rng,d+5+n,pad);uint8_t one[32]={};chacha(tx.k,tx_seq,0,one,32);chacha(tx.k+32,tx_seq,0,d,4);chacha(tx.k,tx_seq,1,d+4,len);poly1305(one,d,4+len,d+4+len);wipe(one,32);}
  else for(size_t i=0;i<pad;++i)d[5+n+i]=0;
  ++tx_seq;out_n+=all;return true;
 }
 bool send(const Writer& w){return w.ok?send(w.d,w.n):fail(E_DAMAGED);}
 void sent(size_t n){for(size_t i=n;i<out_n;++i)out[i-n]=out[i];out_n-=n;}
 size_t feed(const uint8_t* p,size_t n){const size_t k=in_max-in_n<n?in_max-in_n:n;put(in+in_n,p,k);in_n+=k;return k;}
 void drop(size_t n){for(size_t i=n;i<in_n;++i)in[i-n]=in[i];in_n-=n;}
 // 1: `packet` holds a message of n bytes; 0: not all here yet; -1: failed.
 int take(size_t& n){
  if(!have){
   if(in_n<4)return 0;
   uint8_t l[4];put(l,in,4);if(rx.on)chacha(rx.k+32,rx_seq,0,l,4);
   have=be32(l);if(have<5||have>packet_max||(have+(rx.on?0:4))%8){fail(E_DAMAGED);return -1;}
  }
  const size_t all=4+size_t(have)+(rx.on?16:0);if(in_n<all)return 0;
  if(rx.on){uint8_t one[32]={},tag[16];chacha(rx.k,rx_seq,0,one,32);poly1305(one,in,4+have,tag);wipe(one,32);if(!same(tag,in+4+have,16)){fail(E_DAMAGED);return -1;}chacha(rx.k,rx_seq,1,in+4,have);}
  const size_t pad=in[4];if(pad<4||pad+1>=have){fail(E_DAMAGED);return -1;}
  n=have-1-pad;put(packet,in+5,n);drop(all);have=0;++rx_seq;return 1;
 }
 // ---- agreeing on keys
 void start(const void* seed,size_t seed_n){
  step_=Version;error=0;reason=0;in_n=out_n=0;have=0;rx.on=tx.on=false;rx_seq=tx_seq=0;have_session=strict=sent_init=got_init=skip_guess=wait_newkeys=false;asked_question=service=eof=close_sent=false;
  questions=0;peer=peer_window=peer_packet=used=0;status=-1;theirs[0]=0;pass[0]=0;
  br_hmac_drbg_init(&rng,&br_sha256_vtable,seed,seed_n);ec=br_ec_get_default();
  put(out,mine(),length(mine()));out_n=length(mine());out[out_n++]=13;out[out_n++]=10;send_init();
 }
 static const char* mine(){return "SSH-2.0-MOKI64_0.81";}
 bool send_init(){
  Writer w(my_init,sizeof my_init);w.u8(20);uint8_t cookie[16];br_hmac_drbg_generate(&rng,cookie,16);w.raw(cookie,16);
  w.str(have_session?"curve25519-sha256,curve25519-sha256@libssh.org":"curve25519-sha256,curve25519-sha256@libssh.org,kex-strict-c-v00@openssh.com");w.str("ssh-ed25519");
  for(int i=0;i<2;++i)w.str("chacha20-poly1305@openssh.com");
  for(int i=0;i<2;++i)w.str("hmac-sha2-256");
  for(int i=0;i<2;++i)w.str("none");
  w.str("");w.str("");w.u8(0);w.u32(0);my_init_n=w.n;sent_init=true;return send(w);
 }
 bool on_init(size_t n){
  if(got_init)return fail(E_ORDER);
  if(n>sizeof their_init)return fail(E_DAMAGED);
  if(!sent_init&&!send_init())return false;
  put(their_init,packet,n);their_init_n=n;got_init=true;
  Reader r{packet+17,n<17?0:n-17};
  Reader names=r;const bool kex=names.lists("curve25519-sha256"),kex2=Reader(r).lists("curve25519-sha256@libssh.org"),st=Reader(r).lists("kex-strict-s-v00@openssh.com");
  Reader first=r;size_t l;const uint8_t* q=first.str(l);const bool guessed_right=first.ok&&((l>=17&&same(q,reinterpret_cast<const uint8_t*>("curve25519-sha256"),17)&&(l==17||q[17]==','||q[17]=='@')));
  r.str(l);Reader hk=r;const uint8_t* q2=hk.str(l);const bool guessed_key=hk.ok&&l>=11&&same(q2,reinterpret_cast<const uint8_t*>("ssh-ed25519"),11)&&(l==11||q2[11]==',');
  const bool hostkey=r.lists("ssh-ed25519"),c1=r.lists("chacha20-poly1305@openssh.com"),c2=r.lists("chacha20-poly1305@openssh.com");
  r.str(l);r.str(l);const bool z1=r.lists("none"),z2=r.lists("none");r.str(l);r.str(l);const bool follows=r.u8();r.u32();
  if(!r.ok)return fail(E_DAMAGED);
  if(!have_session){strict=st;if(strict&&rx_seq!=1)return fail(E_ORDER);}               // strict: this had to be the very first packet
  if(!kex&&!kex2)return fail(E_KEX);
  if(!hostkey)return fail(E_HOSTKEY);
  if(!c1||!c2||!z1||!z2)return fail(E_CIPHER);
  skip_guess=follows&&!(guessed_right&&guessed_key);
  br_ec_public_key p;uint8_t b[BR_EC_KBUF_PUB_MAX_SIZE];
  if(!br_ec_keygen(&rng.vtable,ec,&key,sk,BR_EC_curve25519)||br_ec_compute_pub(ec,&p,b,&key)!=32)return fail(E_KEY);
  put(pub,b,32);uint8_t m[40];Writer w(m,sizeof m);w.u8(30);w.str(pub,32);return send(w);
 }
 static void hash_str(br_sha256_context& c,const void* s,size_t n){uint8_t l[4];be32(l,uint32_t(n));br_sha256_update(&c,l,4);br_sha256_update(&c,s,n);}
 bool on_reply(size_t n){
  if(!got_init||wait_newkeys)return fail(E_ORDER);
  Reader r{packet+1,n-1};size_t kn,qn,sn;const uint8_t* ks=r.str(kn);const uint8_t* q=r.str(qn);const uint8_t* s=r.str(sn);if(!r.ok||r.n||qn!=32)return fail(E_DAMAGED);
  Reader k{ks,kn};size_t an;if(!k.is("ssh-ed25519"))return fail(E_HOSTKEY);const uint8_t* a=k.str(an);if(!k.ok||k.n||an!=32)return fail(E_HOSTKEY);
  Reader g{s,sn};size_t gn;if(!g.is("ssh-ed25519"))return fail(E_SIGNATURE);const uint8_t* sig=g.str(gn);if(!g.ok||g.n||gn!=64)return fail(E_SIGNATURE);
  uint8_t u[33];u[0]=0;put(u+1,q,32);if(!ec->mul(u+1,32,key.x,key.xlen,BR_EC_curve25519))return fail(E_KEY);
  uint8_t any=0;for(unsigned i=1;i<33;++i)any=uint8_t(any|u[i]);if(!any)return fail(E_KEY);
  unsigned at=1;while(!u[at])++at;if(u[at]&0x80)--at;                                     // the shared secret as SSH writes whole numbers
  br_sha256_context c;br_sha256_init(&c);hash_str(c,mine(),length(mine()));hash_str(c,theirs,length(theirs));hash_str(c,my_init,my_init_n);hash_str(c,their_init,their_init_n);
  hash_str(c,ks,kn);hash_str(c,pub,32);hash_str(c,q,32);hash_str(c,u+at,33-at);uint8_t h[32];br_sha256_out(&c,h);
  if(!ed25519::verify(a,h,32,sig))return fail(E_SIGNATURE);
  uint8_t hh[32];br_sha256_init(&c);br_sha256_update(&c,ks,kn);br_sha256_out(&c,hh);
  const bool first=!have_session;
  if(first){put(session,h,32);put(host_hash,hh,32);have_session=true;}
  else if(!same(hh,host_hash,32))return fail(E_SIGNATURE);                                // new keys, but from somebody else
  for(int side=0;side<2;++side){uint8_t* o=side?next_rx.k:next_tx.k;const char x=side?'D':'C';
   br_sha256_init(&c);hash_str(c,u+at,33-at);br_sha256_update(&c,h,32);br_sha256_update(&c,&x,1);br_sha256_update(&c,session,32);br_sha256_out(&c,o);
   br_sha256_init(&c);hash_str(c,u+at,33-at);br_sha256_update(&c,h,32);br_sha256_update(&c,o,32);br_sha256_out(&c,o+32);}
  wipe(u,sizeof u);wipe(&c,sizeof c);wipe(sk,sizeof sk);wait_newkeys=true;
  if(first){step_=Trust;return true;}
  return new_keys();
 }
 bool new_keys(){const uint8_t m=21;if(!send(&m,1))return false;tx=next_tx;tx.on=true;if(strict)tx_seq=0;return true;}
 void trust(bool yes){                                                                     // the answer to step Trust
  if(step_!=Trust)return;
  if(!yes){fail(E_UNTRUSTED);return;}
  step_=Agree;new_keys();
 }
 bool on_newkeys(){
  if(!wait_newkeys)return fail(E_ORDER);
  rx=next_rx;rx.on=true;if(strict)rx_seq=0;wipe(&next_rx,sizeof next_rx);wipe(&next_tx,sizeof next_tx);wait_newkeys=got_init=sent_init=false;
  if(step_!=Agree)return true;
  uint8_t m[32];Writer w(m,sizeof m);w.u8(5);w.str("ssh-userauth");return send(w);
 }
 bool changing()const{return sent_init||got_init||wait_newkeys;}                          // only key messages may be sent now
 // ---- who you are
 void login(const char* name,const char* word){                                           // the answer to step Login
  if(step_!=Login)return;
  size_t i=0;for(;name[i]&&i+1<sizeof user;++i)user[i]=name[i];user[i]=0;for(i=0;word[i]&&i+1<sizeof pass;++i)pass[i]=word[i];pass[i]=0;
  uint8_t m[400];Writer w(m,sizeof m);w.u8(50);w.str(user);w.str("ssh-connection");w.str("password");w.u8(0);w.str(pass);step_=LoggingIn;asked_question=false;questions=0;send(w);wipe(m,sizeof m);
 }
 bool on_login(unsigned type,size_t n){
  Reader r{packet+1,n-1};
  if(type==52){wipe(pass,sizeof pass);step_=Opening;uint8_t m[40];Writer w(m,sizeof m);w.u8(90);w.str("session");w.u32(0);w.u32(window);w.u32(32768);return send(w);}
  if(type==51){
   Reader q=r;const bool ask=q.lists("keyboard-interactive"),word=Reader(r).lists("password");
   if(!asked_question&&ask&&!word){asked_question=true;uint8_t m[300];Writer w(m,sizeof m);w.u8(50);w.str(user);w.str("ssh-connection");w.str("keyboard-interactive");w.str("");w.str("");return send(w);}
   return fail(E_LOGIN);}
  if(type==60&&!asked_question)return fail(E_NEW_PASSWORD);
  if(type==60){                                                                            // questions: the password is the answer to one that is asked in secret
   size_t l;r.str(l);r.str(l);r.str(l);const uint32_t k=r.u32();if(!r.ok||k>4||++questions>4)return fail(E_LOGIN);
   uint8_t m[700];Writer w(m,sizeof m);w.u8(61);w.u32(k);for(uint32_t i=0;i<k;++i){r.str(l);w.str(r.u8()?"":pass);}
   if(!r.ok)return fail(E_DAMAGED);
   const bool ok=send(w);wipe(m,sizeof m);return ok;}
  return fail(E_ORDER);
 }
 // ---- the session
 // command: run that; nullptr: a shell on a screen of columns by rows.
 void run(const char* command,unsigned columns,unsigned rows){                              // the answer to step Ready
  if(step_!=Ready)return;
  uint8_t m[4200];Writer w(m,sizeof m);
  if(!command){w.u8(98);w.u32(peer);w.str("pty-req");w.u8(0);w.str("dumb");w.u32(columns);w.u32(rows);w.u32(0);w.u32(0);const uint8_t none=0;w.str(&none,1);if(!send(w))return;w.n=0;}
  w.u8(98);w.u32(peer);w.str(command?"exec":"shell");w.u8(1);if(command)w.str(command);
  step_=Starting;if(!w.ok){fail(E_REQUEST);return;}
  send(w);
 }
 size_t write(const void* p,size_t n){                                                     // typed keys; returns how many were taken
  if(step_!=Running||changing()||eof||close_sent)return 0;
  size_t k=n<peer_window?n:peer_window;if(k>peer_packet)k=peer_packet;if(k>1024)k=1024;if(!k||out_max-out_n<k+200)return 0;
  uint8_t m[1100];Writer w(m,sizeof m);w.u8(94);w.u32(peer);w.str(p,k);if(!send(w))return 0;peer_window-=uint32_t(k);return k;
 }
 bool ping(){if(step_!=Running||changing()||out_max-out_n<200)return false;uint8_t m[64];Writer w(m,sizeof m);w.u8(80);w.str("keepalive@openssh.com");w.u8(1);return send(w);}      // whoever is there answers, yes or no
 bool simple(unsigned type){uint8_t m[5];m[0]=uint8_t(type);be32(m+1,peer);return send(m,5);}
 void hang_up(){                                                                           // end it from this side
  if(step_==Ended||step_==Idle)return;
  if(!changing()&&tx.on){if(peer_packet&&!close_sent){close_sent=true;simple(97);}uint8_t m[40];Writer w(m,sizeof m);w.u8(1);w.u32(11);w.str("bye");w.str("");send(w);}
  step_=Ended;forget();
 }
 template<class F> bool on_message(size_t n,F screen){
  if(!n)return fail(E_DAMAGED);
  const unsigned type=packet[0];
  const bool early=!rx.on;                                                                 // before the first keys
  if(type==1){Reader r{packet+1,n-1};reason=r.u32();return fail(E_LEFT);}
  if(early&&strict&&type!=20&&type!=21&&type!=31&&type!=30)return fail(E_ORDER);
  if(type==2||type==3||type==4)return true;                                                // to be ignored
  if(type==20)return on_init(n);
  if(skip_guess){skip_guess=false;return true;}                                             // it guessed wrong what we would choose
  if(type==31)return on_reply(n);
  if(type==21)return n==1?on_newkeys():fail(E_DAMAGED);
  if(early||wait_newkeys)return fail(E_ORDER);
  if(type==7)return true;
  if(type==6){if(step_!=Agree||service)return fail(E_ORDER);service=true;step_=Login;return true;}
  if(type==53)return true;                                                                  // a greeting before the login
  if(type>=50&&type<80){if(step_!=LoggingIn)return fail(E_ORDER);return on_login(type,n);}
  Reader r{packet+1,n-1};
  if(type==80){size_t l;r.str(l);if(r.u8()){const uint8_t no=82;return send(&no,1);}return r.ok||fail(E_DAMAGED);}
  if(type==81||type==82)return true;                                                        // the answer to ping()
  if(type==90){size_t l;r.str(l);const uint32_t from=r.u32();if(!r.ok)return fail(E_DAMAGED);uint8_t m[40];Writer w(m,sizeof m);w.u8(92);w.u32(from);w.u32(1);w.str("");w.str("");return send(w);}
  if(r.u32()!=0||!r.ok)return fail(E_DAMAGED);                                              // only our own channel, number 0
  if(type==91){if(step_!=Opening)return fail(E_ORDER);peer=r.u32();peer_window=r.u32();peer_packet=r.u32();if(!r.ok||!peer_packet)return fail(E_DAMAGED);step_=Ready;return true;}
  if(type==92)return fail(E_CHANNEL);
  if(step_!=Ready&&step_!=Starting&&step_!=Running)return fail(E_ORDER);
  switch(type){
   case 93:{const uint32_t k=r.u32();if(!r.ok||k>0xffffffffu-peer_window)return fail(E_DAMAGED);peer_window+=k;return true;}
   case 94:case 95:{if(type==95)r.u32();size_t l;const uint8_t* q=r.str(l);if(!r.ok||l>window-used)return fail(E_DAMAGED);used+=uint32_t(l);if(l)screen(q,l);return true;}
   case 96:eof=true;return true;
   case 97:if(!close_sent){close_sent=true;if(!simple(97))return false;}step_=Ended;forget();return true;
   case 98:{Reader q=r;if(q.is("exit-status")){q.u8();const uint32_t s=q.u32();if(q.ok)status=int(s&0xff);return true;}
    size_t l;r.str(l);if(r.u8())return simple(100);return r.ok||fail(E_DAMAGED);}
   case 99:if(step_==Starting)step_=Running;return true;
   case 100:return step_==Starting?fail(E_REQUEST):true;
  }
  return fail(E_ORDER);
 }
 // Works through what has arrived. screen(data, n) gets what the other computer says.
 template<class F> void step(F screen){
  if(step_==Version){
   for(;;){
    size_t e=0;while(e<in_n&&in[e]!='\n')++e;
    if(e==in_n){if(in_n>=1024)fail(E_NOT_SSH);return;}
    size_t l=e;if(l&&in[l-1]=='\r')--l;
    if(l>=4&&in[0]=='S'&&in[1]=='S'&&in[2]=='H'&&in[3]=='-'){
     if(l>=sizeof theirs||l<8||!(same(in+4,reinterpret_cast<const uint8_t*>("2.0-"),4)||(l>9&&same(in+4,reinterpret_cast<const uint8_t*>("1.99-"),5)))){fail(E_VERSION);return;}
     for(size_t i=0;i<l;++i)if(!in[i]){fail(E_VERSION);return;}
     put(reinterpret_cast<uint8_t*>(theirs),in,l);theirs[l]=0;drop(e+1);step_=Agree;break;}
    drop(e+1);if(++questions>50){fail(E_NOT_SSH);return;}                                   // lines of text before it are allowed
   }
   questions=0;
  }
  while(step_!=Trust&&step_!=Ended&&step_!=Idle&&out_n<out_max/2){size_t n=0;if(take(n)<=0||!on_message(n,screen))break;}
  if(step_==Running&&used>window/2&&!changing()&&!close_sent){uint8_t m[9];m[0]=93;be32(m+1,peer);be32(m+5,used);if(send(m,9))used=0;}
 }
};
}
