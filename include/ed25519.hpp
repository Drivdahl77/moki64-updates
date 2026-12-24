// Checks Ed25519 signatures (RFC 8032), for the SSH host key (0.81.0). BearSSL has X25519 but not this. Only checking: there are no secrets
// here, so nothing has to take the same time whatever the numbers are. tests/ssh2_test.py compares it with another implementation.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "bearssl.h"
namespace ed25519{
using u64=uint64_t;using u128=unsigned __int128;
constexpr u64 low51=(u64(1)<<51)-1;
struct Fe{u64 v[5];};                                // a number modulo 2^255-19, in five parts of 51 bits
inline Fe small(u64 n){return {{n,0,0,0,0}};}
inline Fe carry(Fe a){for(int r=0;r<2;++r){u64 c=0;for(auto& x:a.v){x+=c;c=x>>51;x&=low51;}a.v[0]+=c*19;}return a;}
inline Fe add(const Fe& a,const Fe& b){Fe r;for(int i=0;i<5;++i)r.v[i]=a.v[i]+b.v[i];return carry(r);}
inline Fe sub(const Fe& a,const Fe& b){Fe r;for(int i=0;i<5;++i)r.v[i]=a.v[i]+(i?0x1ffffffffffffcull:0x1fffffffffffb4ull)-b.v[i];return carry(r);}   // + 4p, so it never goes below zero
inline Fe mul(const Fe& a,const Fe& b){
 u128 t[5]={};for(int i=0;i<5;++i)for(int j=0;j<5;++j)t[(i+j)%5]+=u128(a.v[i])*(i+j>=5?b.v[j]*19:b.v[j]);
 Fe r;u128 c=0;for(int i=0;i<5;++i){t[i]+=c;r.v[i]=u64(t[i])&low51;c=t[i]>>51;}
 const u128 x=u128(r.v[0])+c*19;r.v[0]=u64(x)&low51;r.v[1]+=u64(x>>51);return carry(r);
}
inline void bytes(const Fe& a,uint8_t* o){            // the one true form, 32 bytes, lowest first
 Fe f=carry(carry(a));u64 q=(f.v[0]+19)>>51;for(int i=1;i<5;++i)q=(f.v[i]+q)>>51;
 f.v[0]+=19*q;u64 c=0;for(auto& x:f.v){x+=c;c=x>>51;x&=low51;}
 for(int i=0;i<32;++i)o[i]=0;
 for(int i=0;i<255;++i)if(f.v[i/51]>>(i%51)&1)o[i/8]=uint8_t(o[i/8]|1u<<(i%8));
}
inline Fe number(const uint8_t* p){Fe f{};for(int i=0;i<255;++i)if(p[i/8]>>(i%8)&1)f.v[i/51]|=u64(1)<<(i%51);return f;}
inline bool same(const Fe& a,const Fe& b){uint8_t x[32],y[32];bytes(a,x);bytes(b,y);for(int i=0;i<32;++i)if(x[i]!=y[i])return false;return true;}
inline bool odd(const Fe& a){uint8_t x[32];bytes(a,x);return x[0]&1;}
// a to the power 2^bits - minus, for the few powers needed: the exponent is all ones but for its lowest bits.
inline Fe power(const Fe& a,const uint8_t* e){Fe r=small(1);for(int i=255;i>=0;--i){r=mul(r,r);if(e[i/8]>>(i%8)&1)r=mul(r,a);}return r;}
inline Fe power_ones(const Fe& a,uint8_t lowest,uint8_t highest){uint8_t e[32];e[0]=lowest;for(int i=1;i<31;++i)e[i]=0xff;e[31]=highest;return power(a,e);}
inline Fe invert(const Fe& a){return power_ones(a,0xeb,0x7f);}       // a^(p-2)
struct Point{Fe x,y,z,t;};                           // (X:Y:Z:T), x = X/Z, y = Y/Z, xy = T/Z
struct Curve{Fe d,d2,root;Point base;bool ready=false;};
inline Curve& curve(){static Curve c;return c;}
inline bool unpack(const uint8_t* s,Point& p){       // y and the lowest bit of x; false: not on the curve
 const Curve& c=curve();const Fe y=number(s),one=small(1),y2=mul(y,y),u=sub(y2,one),v=add(mul(c.d,y2),one);
 uint8_t canon[32];bytes(y,canon);for(int i=0;i<32;++i)if(canon[i]!=(i==31?s[i]&0x7f:s[i]))return false;
 const Fe v3=mul(mul(v,v),v),v7=mul(mul(v3,v3),v);Fe x=mul(mul(u,v3),power_ones(mul(u,v7),0xfd,0x0f));      // ^((p-5)/8)
 const Fe check=mul(v,mul(x,x));
 if(!same(check,u)){if(!same(check,sub(small(0),u)))return false;x=mul(x,c.root);}
 const bool sign=s[31]>>7;if(same(x,small(0))&&sign)return false;
 if(odd(x)!=sign)x=sub(small(0),x);
 p={x,y,one,mul(x,y)};return true;
}
inline void prepare(){
 Curve& c=curve();if(c.ready)return;
 c.d=mul(sub(small(0),small(121665)),invert(small(121666)));c.d2=add(c.d,c.d);
 c.root=power_ones(small(2),0xfb,0x1f);               // 2^((p-1)/4), a square root of -1
 uint8_t b[32];for(auto& x:b)x=0x66;b[0]=0x58;unpack(b,c.base);c.ready=true;
}
inline Point add(const Point& p,const Point& q){      // also right for p = q
 const Fe a=mul(sub(p.y,p.x),sub(q.y,q.x)),b=mul(add(p.y,p.x),add(q.y,q.x)),c=mul(mul(p.t,curve().d2),q.t),zz=mul(p.z,q.z),d=add(zz,zz);
 const Fe e=sub(b,a),f=sub(d,c),g=add(d,c),h=add(b,a);return {mul(e,f),mul(g,h),mul(f,g),mul(e,h)};
}
// The order of the base point: 2^252 + 27742317777372353535851937790883648493.
constexpr uint32_t order[8]={0x5cf5d3ed,0x5812631a,0xa2f79cd6,0x14def9de,0,0,0,0x10000000};
inline bool below_order(const uint32_t* a){for(int i=7;i>=0;--i)if(a[i]!=order[i])return a[i]<order[i];return false;}
inline void reduce(const uint8_t* h,uint32_t* r){     // 512 bits modulo the order, one bit at a time
 for(int i=0;i<8;++i)r[i]=0;
 for(int i=511;i>=0;--i){
  for(int k=7;k;--k)r[k]=r[k]<<1|r[k-1]>>31;
  r[0]=r[0]<<1|(h[i/8]>>(i%8)&1);
  if(!below_order(r)){u64 b=0;for(int k=0;k<8;++k){const u64 x=u64(r[k])-order[k]-b;r[k]=uint32_t(x);b=x>>63;}}}
}
inline bool verify(const uint8_t* key,const void* message,size_t n,const uint8_t* signature){
 prepare();Point a;if(!unpack(key,a))return false;
 uint32_t s[8],k[8];for(int i=0;i<8;++i){const uint8_t* q=signature+32+4*i;s[i]=uint32_t(q[0])|uint32_t(q[1])<<8|uint32_t(q[2])<<16|uint32_t(q[3])<<24;}
 if(!below_order(s))return false;
 uint8_t h[64];br_sha512_context c;br_sha512_init(&c);br_sha512_update(&c,signature,32);br_sha512_update(&c,key,32);br_sha512_update(&c,message,n);br_sha512_out(&c,h);reduce(h,k);
 a.x=sub(small(0),a.x);a.t=sub(small(0),a.t);          // s*B - k*A has to be the point R of the signature
 const Point both=add(curve().base,a);Point r={small(0),small(1),small(1),small(0)};
 for(int i=255;i>=0;--i){r=add(r,r);const bool x=s[i/32]>>(i%32)&1,y=k[i/32]>>(i%32)&1;if(x||y)r=add(r,x&&y?both:x?curve().base:a);}
 const Fe z=invert(r.z);uint8_t o[32];const Fe rx=mul(r.x,z);bytes(mul(r.y,z),o);if(odd(rx))o[31]=uint8_t(o[31]|0x80);
 for(int i=0;i<32;++i)if(o[i]!=signature[i])return false;
 return true;
}
}
