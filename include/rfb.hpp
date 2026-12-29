// The screen of another computer (0.99.0): the client's side of RFB 3.8, what VNC speaks (RFC 6143, and the Tight encoding). No network and
// no screen here: bytes from the other computer go in with feed(), what must be sent waits in `out`, the picture is in `px`.
// Everything that comes in is treated as possibly wrong: every size is checked, and a mistake ends the session (error says what).
// The caller gives the memory (Room). tests/rfb.cpp runs it against x11vnc and against damaged data.
#pragma once
#include "image.hpp"
namespace rfb{
inline uint32_t be16(const uint8_t* p){return uint32_t(p[0])<<8|p[1];}
inline uint32_t be32(const uint8_t* p){return uint32_t(p[0])<<24|uint32_t(p[1])<<16|uint32_t(p[2])<<8|p[3];}
constexpr uint32_t max_w=1920,max_h=1080,in_cap=(5u<<20),flat_cap=max_w*max_h*3+4096;
struct Room{uint32_t px[max_w*max_h];uint8_t in[in_cap],flat[flat_cap];int16_t coef[1u<<20];uint8_t strip[1u<<18],row[8192*4];uint32_t tile[1u<<18];};
// ---- inflate that remembers what came before (RFC 1951). Each piece ends where the other side flushed: at a whole byte, between blocks.
struct Tree{uint16_t quick[512];uint16_t count[16],symbol[288];};                                   // quick: symbol<<4 | length, 0: longer than 9
struct Stream{uint8_t window[32768];uint32_t at=0,total=0;bool started=false;};
struct Inflate{
 const uint8_t* p;uint32_t n,i=0;uint64_t buf=0;int cnt=0;bool bad=false;
 uint8_t* out;uint32_t cap,o=0;Stream& s;Tree lit,dist;
 Inflate(Stream& st,const uint8_t* q,uint32_t k,uint8_t* to,uint32_t room):p(q),n(k),out(to),cap(room),s(st){}
 void fill(){while(cnt<=48&&i<n){buf|=uint64_t(p[i++])<<cnt;cnt+=8;}}
 uint32_t bits(int k){if(cnt<k){fill();if(cnt<k){bad=true;return 0;}}const uint32_t v=uint32_t(buf&((1ull<<k)-1));buf>>=k;cnt-=k;return v;}
 static bool make(Tree& t,const uint8_t* len,int k){
  for(auto& c:t.count)c=0;for(auto& q:t.quick)q=0;
  for(int a=0;a<k;++a)++t.count[len[a]];
  t.count[0]=0;int left=1;for(int l=1;l<16;++l){left=left*2-t.count[l];if(left<0)return false;}
  uint16_t offs[16];offs[1]=0;for(int l=1;l<15;++l)offs[l+1]=uint16_t(offs[l]+t.count[l]);
  for(int a=0;a<k;++a)if(len[a])t.symbol[offs[len[a]]++]=uint16_t(a);
  uint32_t code=0;int idx=0;
  for(int l=1;l<=9;++l){
   for(int c=0;c<t.count[l];++c,++code,++idx){
    uint32_t r=0;for(int b=0;b<l;++b)if(code>>b&1)r|=1u<<(l-1-b);
    for(uint32_t q=r;q<512;q+=1u<<l)t.quick[q]=uint16_t(t.symbol[idx]<<4|l);}
   code<<=1;}
  return true;}
 int symbol(const Tree& t){
  if(cnt<15)fill();
  const uint16_t q=t.quick[buf&511];if(q){const int l=q&15;if(l>cnt){bad=true;return 0;}buf>>=l;cnt-=l;return q>>4;}
  int code=0,first=0,index=0;
  for(int l=1;l<16;++l){if(cnt<l){bad=true;return 0;}code|=int(buf>>(l-1)&1);const int c=t.count[l];if(code-c<first){buf>>=l;cnt-=l;return t.symbol[index+(code-first)];}index+=c;first=(first+c)<<1;code<<=1;}
  bad=true;return 0;}
 void put(uint8_t b){if(o>=cap){bad=true;return;}out[o++]=b;s.window[s.at]=b;s.at=(s.at+1)&32767;if(s.total<32768)++s.total;}
 bool block(bool fixed){
  if(fixed){uint8_t l[288];int a=0;for(;a<144;++a)l[a]=8;for(;a<256;++a)l[a]=9;for(;a<280;++a)l[a]=7;for(;a<288;++a)l[a]=8;make(lit,l,288);for(a=0;a<30;++a)l[a]=5;make(dist,l,30);}
  else{
   const int nl=int(bits(5))+257,nd=int(bits(5))+1,nc=int(bits(4))+4;if(bad||nl>286||nd>30)return false;
   static const uint8_t ord[19]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};uint8_t l[320]={};
   for(int a=0;a<nc;++a)l[ord[a]]=uint8_t(bits(3));
   if(bad||!make(lit,l,19))return false;
   uint8_t v[320]={};int a=0;
   while(a<nl+nd){const int c=symbol(lit);if(bad)return false;
    if(c<16){v[a++]=uint8_t(c);continue;}
    uint8_t what=0;int rep;if(c==16){if(!a)return false;what=v[a-1];rep=3+int(bits(2));}else if(c==17)rep=3+int(bits(3));else rep=11+int(bits(7));
    if(bad||a+rep>nl+nd)return false;
    while(rep--)v[a++]=what;}
   if(!v[256]||!make(lit,v,nl)||!make(dist,v+nl,nd))return false;}
  static const uint16_t lb[29]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};static const uint8_t lx[29]={0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0};
  static const uint16_t db[30]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};static const uint8_t dx[30]={0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13};
  for(;;){
   const int c=symbol(lit);if(bad)return false;
   if(c<256){put(uint8_t(c));if(bad)return false;continue;}
   if(c==256)return true;
   if(c>285)return false;
   uint32_t len=lb[c-257]+bits(lx[c-257]);const int d=symbol(dist);if(bad||d>29)return false;
   const uint32_t back=db[d]+bits(dx[d]);if(bad||back>s.total||len>cap-o)return false;
   for(uint32_t from=(s.at-back)&32767;len--;from=(from+1)&32767)put(s.window[from]);}}
 // True: exactly `cap` bytes came out and the piece is used up.
 bool run(){
  if(!s.started){if(n<2||(p[0]&15)!=8||(uint32_t(p[0])*256+p[1])%31||(p[1]&32))return false;i=2;s.started=true;}
  while(!bad){
   fill();if(cnt<3)break;                                                                               // nothing (or the filling of the last byte) is left
   const uint32_t last=bits(1),type=bits(2);
   if(type==3)return false;
   if(type==0){
    const int skip=cnt&7;buf>>=skip;cnt-=skip;const uint32_t l=bits(16),m=bits(16);if(bad||(l^m)!=0xffff)return false;
    for(uint32_t k=0;k<l;++k){const uint8_t b=uint8_t(bits(8));if(bad)return false;put(b);if(bad)return false;}
   }else if(!block(type==1))return false;
   if(last)return false;                                                                                // a stream that ends: Tight never does
  }
  return !bad&&o==cap;}
};
struct Client{
 enum State{Version,Security,Result,Init,Running,Failed};
 State state=Version;const char* error=nullptr;
 Room* r=nullptr;uint32_t n=0,at=0;                                                                     // bytes waiting in r->in: [at,n)
 uint32_t w=0,h=0;char name[64]={};
 uint8_t out[24576];uint32_t out_n=0;bool out_full=false;
 uint32_t rects=0;bool in_update=false;                                                                 // rectangles still to come of this update
 uint32_t raw_y=0;                                                                                      // rows done of a rectangle that comes plain
 bool changed=false,asked=false,resized=false,bell=false,whole=true;uint32_t updates=0;
 uint32_t hx0=~0u,hy0=~0u,hx1=0,hy1=0;                                                                  // 0.102.0: the part that changed since fresh()
 void hurt(uint32_t x,uint32_t y,uint32_t a,uint32_t b){if(!a||!b)return;if(x<hx0)hx0=x;if(y<hy0)hy0=y;if(x+a>hx1)hx1=x+a;if(y+b>hy1)hy1=y+b;}
 void fresh(){hx0=hy0=~0u;hx1=hy1=0;}
 uint32_t want_w=0,want_h=0;                                                                            // the part that is asked for; 0: all
 Stream z[4];
 char clip[65536];uint32_t clip_n=0;bool clip_new=false;
 void start(Room* room){
  state=Version;error=nullptr;r=room;n=at=0;w=h=0;out_n=0;out_full=false;rects=0;in_update=false;raw_y=0;changed=asked=resized=bell=false;whole=true;updates=0;want_w=want_h=0;clip_n=0;clip_new=false;name[0]=0;
  for(auto& s:z){s.at=s.total=0;s.started=false;}}
 bool fail(const char* e){if(state!=Failed){state=Failed;error=e;}return false;}
 // ---- what we say
 void say(const void* p,uint32_t k){if(k>sizeof out-out_n){out_full=true;return;}const uint8_t* q=static_cast<const uint8_t*>(p);for(uint32_t i=0;i<k;++i)out[out_n++]=q[i];}
 void sent(uint32_t k){for(uint32_t i=k;i<out_n;++i)out[i-k]=out[i];out_n-=k;}
 void ask(bool all){if(sizeof out-out_n<10)return;                                                             // no room: it is still to be asked
  const uint32_t a=want_w&&want_w<w?want_w:w,b=want_h&&want_h<h?want_h:h;const uint8_t m[10]={3,uint8_t(!all),0,0,0,0,uint8_t(a>>8),uint8_t(a),uint8_t(b>>8),uint8_t(b)};say(m,10);asked=true;whole=false;}
 void pointer(uint32_t x,uint32_t y,unsigned buttons){if(state!=Running||!w||!h)return;if(x>=w)x=w-1;if(y>=h)y=h-1;const uint8_t m[6]={5,uint8_t(buttons),uint8_t(x>>8),uint8_t(x),uint8_t(y>>8),uint8_t(y)};say(m,6);}
 void key(uint32_t sym,bool down){if(state!=Running)return;const uint8_t m[8]={4,uint8_t(down),0,0,uint8_t(sym>>24),uint8_t(sym>>16),uint8_t(sym>>8),uint8_t(sym)};say(m,8);}
 void clipboard(const char* t,uint32_t k){if(state!=Running||k+8>sizeof out-out_n)return;const uint8_t m[8]={6,0,0,0,uint8_t(k>>24),uint8_t(k>>16),uint8_t(k>>8),uint8_t(k)};say(m,8);say(t,k);}
 // ---- what they say
 uint32_t feed(const uint8_t* p,uint32_t k){
  if(at&&(at==n||in_cap-n<k)){for(uint32_t i=at;i<n;++i)r->in[i-at]=r->in[i];n-=at;at=0;}
  if(k>in_cap-n)k=in_cap-n;
  for(uint32_t i=0;i<k;++i)r->in[n+i]=p[i];
  n+=k;return k;}
 bool have(uint32_t k)const{return n-at>=k;}
 const uint8_t* p()const{return r->in+at;}
 // Works through what has come. False: the session is over.
 bool step(){while(state!=Failed&&one()){}if(state!=Failed&&n-at>=in_cap)return fail("Something too large was sent.");return state!=Failed;}
 bool one(){                                                                                            // one piece; false: more has to come first (or it failed)
  const uint8_t* q=p();
  switch(state){
   case Version:if(!have(12))return false;if(q[0]!='R'||q[1]!='F'||q[2]!='B'||q[3]!=' ')return fail("That is not a shared screen.");
    if(q[6]!='3'||q[10]<'8')return fail("The screen sharing there is too old.");
    at+=12;say("RFB 003.008\n",12);state=Security;return true;
   case Security:{if(!have(1))return false;const uint32_t k=q[0];if(!k)return fail("The Dell refused to share its screen.");if(!have(1+k))return false;
    bool none=false;for(uint32_t i=0;i<k;++i)if(q[1+i]==1)none=true;if(!none)return fail("The screen there wants a password of its own.");
    at+=1+k;const uint8_t one=1;say(&one,1);state=Result;return true;}
   case Result:{if(!have(4))return false;if(be32(q))return fail("The Dell refused to share its screen.");at+=4;const uint8_t shared=1;say(&shared,1);state=Init;return true;}
   case Init:{if(!have(24))return false;const uint32_t l=be32(q+20);if(l>4096)return fail("The screen there has a damaged name.");if(!have(24+l))return false;
    if(!size(be16(q),be16(q+2)))return false;
    uint32_t i=0;for(;i<l&&i+1<sizeof name;++i)name[i]=q[24+i]>=32&&q[24+i]<127?char(q[24+i]):'?';name[i]=0;at+=24+l;state=Running;
    const uint8_t format[20]={0,0,0,0,32,24,0,1,0,255,0,255,0,255,16,8,0,0,0,0};say(format,20);              // 0x00RRGGBB, the way MOKI keeps a picture
    const int32_t kinds[]={7,1,0,-26,-250,-224,-223,-239};                                                     // Tight, copy, plain; good pictures; quick squeezing; last, size, pointer
    uint8_t m[4+4*8]={2,0,0,8};for(int k=0;k<8;++k){const uint32_t v=uint32_t(kinds[k]);m[4+4*k]=uint8_t(v>>24);m[5+4*k]=uint8_t(v>>16);m[6+4*k]=uint8_t(v>>8);m[7+4*k]=uint8_t(v);}
    say(m,sizeof m);return true;}
   case Running:break;
   default:return false;
  }
  if(rects)return rect();
  if(!have(1))return false;
  switch(q[0]){
   case 0:if(!have(4))return false;rects=be16(q+2);at+=4;in_update=true;raw_y=0;if(!rects)done();return true;
   case 1:{if(!have(6))return false;const uint32_t k=6+be16(q+4)*6;if(!have(k))return false;at+=k;return true;}
   case 2:++at;bell=true;return true;
   case 3:{if(!have(8))return false;const uint32_t k=be32(q+4);if(k>(1u<<20))return fail("Too much was copied over there.");if(!have(8+k))return false;
    clip_n=0;for(uint32_t i=0;i<k&&clip_n+1<sizeof clip;++i){const uint8_t c=q[8+i];if(c=='\r')continue;clip[clip_n++]=c=='\n'||c=='\t'||(c>=32&&c<127)?char(c):'?';}clip[clip_n]=0;clip_new=true;at+=8+k;return true;}
   default:return fail("What came from the Dell was damaged.");
  }}
 bool size(uint32_t a,uint32_t b){if(!a||!b||a>max_w||b>max_h)return fail("The screen there is larger than MOKI can show.");w=a;h=b;for(uint32_t i=0;i<w*h;++i)r->px[i]=0;resized=whole=true;fresh();hurt(0,0,w,h);return true;}
 void done(){in_update=false;rects=0;changed=true;asked=false;++updates;}
 void next(){at+=0;raw_y=0;if(!--rects)done();}
 bool rect(){
  if(!have(12))return false;
  const uint8_t* q=p();const uint32_t x=be16(q),y=be16(q+2),a=be16(q+4),b=be16(q+6);const int32_t kind=int32_t(be32(q+8));
  if(kind==-224){at+=12;done();return true;}                                                                  // that was all
  if(kind==-223){at+=12;if(!size(a,b))return false;next();return true;}
  if(kind==-239){const uint32_t k=a*b*4+(a+7)/8*b;if(a>256||b>256)return fail("What came from the Dell was damaged.");if(!have(12+k))return false;at+=12+k;next();return true;}   // the pointer's look: MOKI has its own
  if(x+a>w||y+b>h)return fail("What came from the Dell was damaged.");
  hurt(x,y,a,b);
  if(kind==0){                                                                                               // plain, row by row
   if(!a||!b){at+=12;next();return true;}
   const uint32_t line=a*4;const uint32_t rows=(n-at-12)/line;if(!rows)return false;
   uint32_t k=rows<b-raw_y?rows:b-raw_y;const uint8_t* s=q+12;
   for(uint32_t j=0;j<k;++j,++raw_y){uint32_t* d=r->px+(y+raw_y)*w+x;for(uint32_t i=0;i<a;++i,s+=4)d[i]=uint32_t(s[0])|uint32_t(s[1])<<8|uint32_t(s[2])<<16;}
   if(raw_y==b){at+=12+k*line;next();return true;}
   uint8_t head[12];for(int i=0;i<12;++i)head[i]=q[i];at+=k*line;for(int i=0;i<12;++i)r->in[at+uint32_t(i)]=head[i];return true;}      // the head goes on in front of the rest
  if(kind==1){if(!have(16))return false;const uint32_t sx=be16(q+12),sy=be16(q+14);if(sx+a>w||sy+b>h)return fail("What came from the Dell was damaged.");
   for(uint32_t j=0;j<b;++j){const uint32_t k=sy<y?b-1-j:j;uint32_t* d=r->px+(y+k)*w+x;const uint32_t* s=r->px+(sy+k)*w+sx;if(sx<x)for(uint32_t i=a;i--;)d[i]=s[i];else for(uint32_t i=0;i<a;++i)d[i]=s[i];}
   at+=16;next();return true;}
  if(kind!=7)return fail("What came from the Dell was damaged.");
  return tight(x,y,a,b);}
 // The length in front of squeezed data: 7 bits a byte. 0: not here yet
 int length(uint32_t from,uint32_t& v)const{v=0;for(int i=0;i<3;++i){if(!have(from+uint32_t(i)+1))return 0;const uint8_t c=p()[from+uint32_t(i)];v|=uint32_t(i==2?c:c&127)<<(7*i);if(i==2||!(c&128))return i+1;}return 0;}
 bool tight(uint32_t x,uint32_t y,uint32_t a,uint32_t b){
  if(!have(13))return false;
  const uint8_t* q=p();const uint8_t c=q[12];const unsigned type=c>>4;uint32_t k=13;
  const auto clean=[&]{for(int i=0;i<4;++i)if(c>>i&1){z[i].at=z[i].total=0;z[i].started=false;}};
  if(type==8){if(!have(16))return false;clean();const uint32_t v=uint32_t(q[13])<<16|uint32_t(q[14])<<8|q[15];for(uint32_t j=0;j<b;++j){uint32_t* d=r->px+(y+j)*w+x;for(uint32_t i=0;i<a;++i)d[i]=v;}at+=16;next();return true;}
  if(type==9){uint32_t l;const int m=length(k,l);if(!m)return false;k+=uint32_t(m);if(!have(k+l))return false;clean();
   if(a*b>sizeof r->tile/4)return fail("What came from the Dell was damaged.");
   img::Work wk;wk.coef=r->coef;wk.coef_cap=sizeof r->coef/2;wk.strip=r->strip;wk.strip_cap=sizeof r->strip;wk.row=r->row;wk.row_cap=sizeof r->row;img::Image im;im.px=r->tile;im.cap=sizeof r->tile/4;
   if(!img::is_jpeg(q+k,l)||!img::jpeg_decode(q+k,l,wk,im)||uint32_t(im.w)!=a||uint32_t(im.h)!=b)return fail("A picture from the Dell was damaged.");
   for(uint32_t j=0;j<b;++j){uint32_t* d=r->px+(y+j)*w+x;const uint32_t* s=r->tile+j*a;for(uint32_t i=0;i<a;++i)d[i]=s[i]&0xffffff;}
   at+=k+l;next();return true;}
  if(type>7)return fail("What came from the Dell was damaged.");
  unsigned filter=0;if(type&4){if(!have(14))return false;filter=q[13];k=14;}
  if(filter>2)return fail("What came from the Dell was damaged.");
  uint32_t colors=0;const uint8_t* table=nullptr;
  if(filter==1){if(!have(k+1))return false;colors=uint32_t(q[k])+1;if(colors<2)return fail("What came from the Dell was damaged.");++k;if(!have(k+colors*3))return false;table=q+k;k+=colors*3;}
  const uint32_t line=filter==1?(colors==2?(a+7)/8:a):a*3,all=line*b;if(all>flat_cap)return fail("What came from the Dell was damaged.");
  const uint8_t* s;
  if(all<12){if(!have(k+all))return false;clean();s=q+k;k+=all;}
  else{uint32_t l;const int m=length(k,l);if(!m)return false;k+=uint32_t(m);if(!have(k+l))return false;clean();
   Inflate f(z[type&3],q+k,l,r->flat,all);if(!f.run())return fail("What came from the Dell was damaged.");s=r->flat;k+=l;}
  const auto color=[](const uint8_t* t){return uint32_t(t[0])<<16|uint32_t(t[1])<<8|t[2];};
  for(uint32_t j=0;j<b;++j){
   uint32_t* d=r->px+(y+j)*w+x;const uint8_t* t=s+j*line;
   if(filter==1){
    if(colors==2)for(uint32_t i=0;i<a;++i)d[i]=color(table+(t[i>>3]>>(7-(i&7))&1)*3);
    else for(uint32_t i=0;i<a;++i){if(t[i]>=colors)return fail("What came from the Dell was damaged.");d[i]=color(table+t[i]*3);}
   }else if(filter==0)for(uint32_t i=0;i<a;++i)d[i]=color(t+i*3);
   else for(uint32_t i=0;i<a;++i){                                                                            // the difference to what the neighbors promise
    uint32_t v=0;for(int e=0;e<3;++e){const int sh=16-8*e;const int up=j?int(d[int(i)-int(w)]>>sh&255):0,left=i?int(d[int(i)-1]>>sh&255):0,corner=i&&j?int(d[int(i)-1-int(w)]>>sh&255):0;int g=up+left-corner;g=g<0?0:g>255?255:g;v|=uint32_t(uint8_t(t[i*3+uint32_t(e)]+g))<<sh;}
    d[i]=v;}
  }
  at+=k;next();return true;}
};
// The pieces that tools/dell/moki_web.py sends (its first lines say what they are).
struct Link{
 Client* c=nullptr;Room* room=nullptr;uint8_t head[4];uint32_t head_n=0,left=0;char text[200]={};uint32_t text_n=0;bool said=false,over=false;uint32_t sharings=0;
 void start(Client* k,Room* r){c=k;room=r;head_n=left=text_n=0;text[0]=0;said=over=false;sharings=0;c->start(room);}
 bool take(const uint8_t* p,uint32_t n){                                                                  // false: it is over (over: they said why; else c->error)
  while(n){
   if(head_n<4){head[head_n++]=*p++;--n;if(head_n<4)continue;
    left=uint32_t(head[1])<<16|uint32_t(head[2])<<8|head[3];text_n=0;
    if(head[0]>3)return c->fail("What came from the Dell was damaged.");
    if(head[0]==1){c->start(room);++sharings;const uint8_t m[4]={0xf0,2,0,0};c->say(m,4);}
    if(!left){head_n=0;continue;}
    if(!n)return true;}                                                                                  // 0.108.1: the head was the last of what came. That is no mistake: the rest comes next time
   uint32_t k=left<n?left:n;
   if(head[0]==0){if(!sharings)return c->fail("What came from the Dell was damaged.");k=c->feed(p,k);if(!c->step())return false;if(!k)return c->fail("What came from the Dell was damaged.");}
   else if(head[0]>=2)for(uint32_t i=0;i<k&&text_n+1<sizeof text;++i)text[text_n++]=p[i]>=32&&p[i]<127?char(p[i]):'?';
   p+=k;n-=k;left-=k;
   if(!left){head_n=0;if(head[0]>=2){text[text_n]=0;said=true;if(head[0]==3){over=true;return false;}}}}
  return true;}
 void size(uint32_t w,uint32_t h){const uint8_t m[8]={0xf0,1,0,4,uint8_t(w>>8),uint8_t(w),uint8_t(h>>8),uint8_t(h)};c->say(m,8);}
};
}
