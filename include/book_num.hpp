// Bookkeeper: exact decimal numbers. Pure logic, no allocation, no libc, no
// floating point (the kernel is built with -mgeneral-regs-only) and no libgcc
// helpers (the kernel links with -nostdlib): 128-bit products are built from
// 64-bit multiplies and every division goes through one `divq` instruction.
//
// A number is a signed 128-bit integer counting 10^-12 units: 12 decimal places,
// magnitudes up to 10^26. Arithmetic is exact except where a result needs more
// than 12 decimals (division, square root), which round half away from zero.
// For money that means 0.1 + 0.2 is exactly 0.3.
#pragma once
#include <stdint.h>
#include <stddef.h>

namespace book {

using i128=__int128;
using u128=unsigned __int128;
constexpr int frac_digits=12;
constexpr uint64_t scale=1000000000000ull;                 // 10^12
constexpr i128 one=i128(scale);
// Largest magnitude a value may have: 10^26 (stored as 10^38 < 2^127).
constexpr i128 max_value=i128(10000000000000000000ull)*i128(10000000000000000000ull);  // 10^38

// q = (hi:lo) / d, r = remainder. Requires hi < d so the quotient fits 64 bits.
inline uint64_t div_step(uint64_t hi,uint64_t lo,uint64_t d,uint64_t& r){
 uint64_t q,rem;
 asm("divq %4":"=a"(q),"=d"(rem):"a"(lo),"d"(hi),"rm"(d):"cc");
 r=rem;return q;
}
// n / d for a 64-bit d.
inline u128 udiv64(u128 n,uint64_t d,uint64_t& rem){
 uint64_t r;
 const uint64_t qh=div_step(0,uint64_t(n>>64),d,r);
 const uint64_t ql=div_step(r,uint64_t(n),d,r);
 rem=r;return (u128(qh)<<64)|ql;
}
// 256-bit unsigned numbers as four 64-bit limbs, least significant first.
struct U256{uint64_t w[4];};
inline U256 mul128(u128 a,u128 b){
 const uint64_t a0=uint64_t(a),a1=uint64_t(a>>64),b0=uint64_t(b),b1=uint64_t(b>>64);
 const u128 p00=u128(a0)*b0,p01=u128(a0)*b1,p10=u128(a1)*b0,p11=u128(a1)*b1;
 U256 r{};
 r.w[0]=uint64_t(p00);
 u128 mid=(p00>>64)+uint64_t(p01)+uint64_t(p10);
 r.w[1]=uint64_t(mid);
 u128 hi=(mid>>64)+(p01>>64)+(p10>>64)+uint64_t(p11);
 r.w[2]=uint64_t(hi);
 r.w[3]=uint64_t((hi>>64)+(p11>>64));
 return r;
}
// n / d for a 64-bit d; returns false if the quotient does not fit 128 bits.
inline bool div256_64(const U256& n,uint64_t d,u128& q,uint64_t& rem){
 uint64_t r=0,qw[4];
 for(int i=3;i>=0;--i)qw[i]=div_step(r,n.w[i],d,r);
 if(qw[3]||qw[2])return false;
 q=(u128(qw[1])<<64)|qw[0];rem=r;return true;
}
inline U256 widen(u128 v){U256 n{};n.w[0]=uint64_t(v);n.w[1]=uint64_t(v>>64);return n;}
// n / d for a 128-bit d (bit by bit); quotient must fit 128 bits.
inline bool div256_128(const U256& n,u128 d,u128& q,u128& rem){
 if(!(d>>64)){uint64_t r;if(!div256_64(n,uint64_t(d),q,r))return false;rem=r;return true;}
 if(n.w[3]||(n.w[2]>>63))return false;                   // quotient would not fit
 u128 r=0;q=0;
 for(int bit=255;bit>=0;--bit){
  const bool top=bool(r>>127);
  r=(r<<1)|((n.w[bit/64]>>(bit%64))&1);
  q<<=1;
  if(top||r>=d){r-=d;q|=1;}
 }
 rem=r;return true;
}

// Results that would leave the representable range report false.
inline bool in_range(i128 v){return v<=max_value&&v>=-max_value;}
inline u128 magnitude(i128 v){return v<0?u128(0)-u128(v):u128(v);}
inline bool add(i128 a,i128 b,i128& out){if(__builtin_add_overflow(a,b,&out))return false;return in_range(out);}
inline bool sub(i128 a,i128 b,i128& out){if(__builtin_sub_overflow(a,b,&out))return false;return in_range(out);}
inline bool mul(i128 a,i128 b,i128& out){
 const bool neg=(a<0)!=(b<0);
 const U256 p=mul128(magnitude(a),magnitude(b));
 u128 q;uint64_t r;
 if(!div256_64(p,scale,q,r))return false;
 if(r>=scale-r)++q;                                      // round half away from zero
 if(q>u128(max_value))return false;
 out=neg?-i128(q):i128(q);return true;
}
// Fails on division by zero as well as overflow.
inline bool div(i128 a,i128 b,i128& out){
 if(!b)return false;
 const bool neg=(a<0)!=(b<0);
 const u128 d=magnitude(b);
 const U256 p=mul128(magnitude(a),scale);
 u128 q,r;
 if(!div256_128(p,d,q,r))return false;
 if(r>=d-r)++q;
 if(q>u128(max_value))return false;
 out=neg?-i128(q):i128(q);return true;
}
inline i128 from_int(int64_t v){return i128(v)*one;}
// Round to `places` decimals (-25..12; negative rounds to tens, hundreds...),
// half away from zero.
inline bool round_to(i128 v,int places,i128& out){
 if(places>=frac_digits){out=v;return true;}
 if(places<-25){out=0;return true;}
 u128 unit=1;for(int i=0;i<frac_digits-places;++i)unit*=10;
 u128 q,r;
 if(!div256_128(widen(magnitude(v)),unit,q,r))return false;
 if(r>=unit-r)++q;
 const U256 big=mul128(q,unit);
 if(big.w[2]||big.w[3])return false;
 const u128 res=(u128(big.w[1])<<64)|big.w[0];
 if(res>u128(max_value))return false;
 out=v<0?-i128(res):i128(res);return true;
}
// Largest whole number not above v (INT).
inline bool floor_int(i128 v,i128& out){
 uint64_t r;const u128 q=udiv64(magnitude(v),scale,r);
 u128 m=q*scale;
 if(v<0&&r)m+=scale;
 if(m>u128(max_value))return false;
 out=v<0?-i128(m):i128(m);return true;
}
// a - b*floor(a/b): the remainder with the sign of b (MOD). Exact.
inline bool mod(i128 a,i128 b,i128& out){
 if(!b)return false;
 u128 q,r;
 if(!div256_128(widen(magnitude(a)),magnitude(b),q,r))return false;
 i128 rt=a<0?-i128(r):i128(r);                          // the truncated remainder
 if(rt!=0&&((rt<0)!=(b<0)))rt+=b;
 out=rt;return true;
}
// Square root of a non-negative value, rounded to 12 decimals.
inline bool sqrt(i128 v,i128& out){
 if(v<0)return false;
 const U256 target=mul128(u128(v),scale);              // sqrt(v*10^12) in units of 10^-12
 u128 lo=0,hi=u128(1)<<107;                              // sqrt(10^50) < 2^84; generous bound
 auto le=[&](u128 x){const U256 s=mul128(x,x);
  for(int i=3;i>=0;--i){if(s.w[i]!=target.w[i])return s.w[i]<target.w[i];}return true;};
 while(lo<hi){const u128 mid=lo+(hi-lo+1)/2;if(le(mid))lo=mid;else hi=mid-1;}
 // round: compare (lo+0.5)^2 with target, i.e. 4*lo^2+4*lo+1 <= 4*target
 const U256 a=mul128(2*lo+1,2*lo+1);
 U256 t4=target;uint64_t carry=0;
 for(int i=0;i<4;++i){const u128 x=(u128(t4.w[i])<<2)+carry;t4.w[i]=uint64_t(x);carry=uint64_t(x>>64);}
 bool up=true;for(int i=3;i>=0;--i){if(a.w[i]!=t4.w[i]){up=a.w[i]<t4.w[i];break;}}
 out=i128(lo+(up?1:0));return true;
}
// v^n for a whole number n (|n| <= 4096), by repeated squaring.
inline bool power_int(i128 v,int64_t n,i128& out){
 if(n<-4096||n>4096)return false;
 const bool inv=n<0;if(inv)n=-n;
 i128 result=one,base=v;
 while(n){
  if(n&1){if(!mul(result,base,result))return false;}
  n>>=1;
  if(n&&!mul(base,base,base))return false;
 }
 if(inv)return div(one,result,out);
 out=result;return true;
}
inline bool is_whole(i128 v){uint64_t r;udiv64(magnitude(v),scale,r);return r==0;}
// The whole-number part as int64 (truncating), clamped.
inline int64_t to_int(i128 v){uint64_t r;const u128 q=udiv64(magnitude(v),scale,r);
 const int64_t m=q>u128(INT64_MAX)?INT64_MAX:int64_t(q);return v<0?-m:m;}

// ---- text ------------------------------------------------------------------------
inline bool is_digit(char c){return c>='0'&&c<='9';}
// Parse a plain decimal number: [+-]digits[.digits][e[+-]digits]. Digits past the
// 12th decimal round half away from zero. Returns the number of characters used
// (0 if there is no number there or it is too large).
inline uint32_t parse_plain(const char* s,uint32_t n,i128& out){
 uint32_t i=0;bool neg=false;
 if(i<n&&(s[i]=='+'||s[i]=='-')){neg=s[i]=='-';++i;}
 constexpr int max_digits=80;
 char dg[max_digits];int nd=0,point=-1;bool any=false,lost=false;
 int int_digits=0;                                       // significant digits before the point
 int lead_frac_zeros=0;                                  // zeros right after the point, before any significant digit
 for(;i<n;++i){
  if(is_digit(s[i])){
   any=true;
   if(nd==0&&s[i]=='0'){if(point>=0)++lead_frac_zeros;continue;}
   if(nd<max_digits){dg[nd++]=s[i];if(point<0)++int_digits;}
   else{if(point<0)++int_digits;else lost=true;}
  }else if(s[i]=='.'&&point<0){point=nd;if(i+1>=n||!is_digit(s[i+1])){if(!any){return 0;}}}
  else break;
 }
 (void)lost;
 if(!any)return 0;
 if(point<0)point=nd;
 // digits after the point that were before any significant digit count too ("0.005")
 int exp10=0;
 if(i<n&&(s[i]=='e'||s[i]=='E')){
  uint32_t j=i+1;bool en=false;
  if(j<n&&(s[j]=='+'||s[j]=='-')){en=s[j]=='-';++j;}
  if(j<n&&is_digit(s[j])){int e=0;while(j<n&&is_digit(s[j])){if(e<10000)e=e*10+(s[j]-'0');++j;}exp10=en?-e:e;i=j;}
 }
 // dg holds the significant digits; the decimal point sits after int_digits of them
 // (int_digits may be 0 with zeros skipped after the point: count those).
 // value = 0.dg * 10^(int_digits - lead_frac_zeros + exp10); units of 10^-12
 const int whole=int_digits-lead_frac_zeros+exp10;        // digits of dg before the point
 if(whole>27)return 0;                                     // beyond 10^26
 const int keep=whole+frac_digits;                         // digits of dg that make the units
 u128 units=0;
 for(int k=0;k<keep&&k<nd;++k)units=units*10+uint32_t(dg[k]-'0');
 for(int k=nd;k<keep;++k)units*=10;
 if(keep>=0&&keep<nd&&dg[keep]>='5')++units;
 if(keep<0)units=0;
 if(units>u128(max_value))return 0;
 out=neg?-i128(units):i128(units);return i;
}
// Write v with exactly `places` decimals (0..12, rounding half away from zero),
// optionally with thousands separators. Returns the length (out holds >= 64 bytes).
inline uint32_t format_fixed(i128 v,int places,bool thousands,char* out){
 if(places<0)places=0;
 if(places>frac_digits)places=frac_digits;
 i128 r;if(!round_to(v,places,r))r=v;
 const bool neg=r<0;u128 m=magnitude(r);
 uint64_t frac;const u128 whole=udiv64(m,scale,frac);
 char digits[48];int nd=0;u128 w=whole;
 do{uint64_t d;w=udiv64(w,10,d);digits[nd++]=char('0'+d);}while(w);
 uint32_t o=0;
 bool zero=!whole&&!frac;
 if(neg&&!zero)out[o++]='-';
 for(int k=nd-1;k>=0;--k){out[o++]=digits[k];if(thousands&&k&&k%3==0)out[o++]=',';}
 if(places>0){
  out[o++]='.';
  uint64_t f=frac;char fd[12];
  for(int k=11;k>=0;--k){fd[k]=char('0'+f%10);f/=10;}
  for(int k=0;k<places;++k)out[o++]=fd[k];
 }
 out[o]=0;return o;
}
// The shortest form with up to 10 decimals (spreadsheet "General").
inline uint32_t format_general(i128 v,char* out){
 uint32_t n=format_fixed(v,10,false,out);
 bool dot=false;for(uint32_t i=0;i<n;++i)if(out[i]=='.')dot=true;
 if(dot){while(n&&out[n-1]=='0')--n;if(n&&out[n-1]=='.')--n;}
 if(n==2&&out[0]=='-'&&out[1]=='0')n=1,out[0]='0';
 out[n]=0;return n;
}

}
