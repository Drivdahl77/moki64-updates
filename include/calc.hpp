// MOKI 64 Calculator (0.24.0): the engine. Pure logic, no libc, no allocation.
//
// The kernel is built with -mgeneral-regs-only, so C++ cannot use floating point. Numbers
// here are x87 80-bit extended reals (about 19 significant digits, exponents to 10^4932)
// worked on with x87 instructions in inline assembly: fsin, fpatan, fyl2x, f2xm1 and the
// rest. Nothing else in MOKI 64 uses the x87 unit. calc::fpu_init() turns it on (once).
// The same code runs on the host in tests/calc.cpp.
//
// The calculator itself: numbers typed digit by digit, + - * / and powers with the usual
// precedence and brackets, functions that act at once on the number shown (sin, sqrt, n!...),
// %, memory, and = that repeats the last operation when pressed again.
#pragma once
#include <stdint.h>

namespace calc {

// ---- numbers ------------------------------------------------------------------------------------
struct X{uint64_t m=0;uint16_t se=0;uint16_t pad[3]{};};   // the x87 80-bit format, padded to 16 bytes
inline bool finite(const X& a){return (a.se&0x7fff)!=0x7fff;}
inline bool negative(const X& a){return (a.se&0x8000)!=0;}
inline bool zero(const X& a){return a.m==0&&(a.se&0x7fff)==0;}
inline bool same(const X& a,const X& b){return a.m==b.m&&a.se==b.se;}

// Turns the x87 unit on: CR0.EM off, CR0.MP on, CR0.TS off, then FNINIT (round to nearest,
// 64-bit precision, every exception masked). In the kernel only; the host has it on already.
inline void fpu_init_kernel(){
 uint64_t cr0;asm volatile("mov %%cr0,%0":"=r"(cr0));
 cr0&=~((1ull<<2)|(1ull<<3));cr0|=(1ull<<1);
 asm volatile("mov %0,%%cr0"::"r"(cr0));
 asm volatile("fninit");
}

inline X from_int(int64_t v){X r;asm("fildq %1\n\tfstpt %0":"=m"(r):"m"(v));return r;}
// Rounds to the nearest whole number. False when it does not fit in 64 bits.
inline bool to_int(const X& a,int64_t& v){
 if(!finite(a))return false;
 const int e=int(a.se&0x7fff)-16383;
 if(e>=62)return false;
 asm("fldt %1\n\tfistpq %0":"=m"(v):"m"(a));
 return true;
}
inline bool whole(const X& a){int64_t v;if(!to_int(a,v))return finite(a)&&int(a.se&0x7fff)-16383>=63;return same(from_int(v),a)||(v==0&&zero(a));}
inline X add(X a,X b){X r;asm("fldt %1\n\tfldt %2\n\tfaddp\n\tfstpt %0":"=m"(r):"m"(a),"m"(b));return r;}
inline X mul(X a,X b){X r;asm("fldt %1\n\tfldt %2\n\tfmulp\n\tfstpt %0":"=m"(r):"m"(a),"m"(b));return r;}
// a - b and a / b: b is loaded first, so a is st(0) and st(0) is the destination.
inline X sub(X a,X b){X r;asm("fldt %2\n\tfldt %1\n\tfsub %%st(1),%%st\n\tfstpt %0\n\tfstp %%st(0)":"=m"(r):"m"(a),"m"(b));return r;}
inline X div(X a,X b){X r;asm("fldt %2\n\tfldt %1\n\tfdiv %%st(1),%%st\n\tfstpt %0\n\tfstp %%st(0)":"=m"(r):"m"(a),"m"(b));return r;}
inline X neg(X a){a.se^=0x8000;return a;}
inline X absx(X a){a.se&=0x7fff;return a;}
inline bool less(X a,X b){return negative(sub(a,b))&&!zero(sub(a,b));}
inline X sqrt(X a){X r;asm("fldt %1\n\tfsqrt\n\tfstpt %0":"=m"(r):"m"(a));return r;}
inline X pi(){X r;asm("fldpi\n\tfstpt %0":"=m"(r));return r;}
inline X one(){return from_int(1);}
// 2^t for any t: 2^frac with f2xm1, then scaled by 2^int.
inline X pow2(X t){
 X r;
 asm("fldt %1\n\t"            // t
     "fld %%st(0)\n\t"        // t t
     "frndint\n\t"            // i t
     "fxch\n\t"               // t i
     "fsub %%st(1),%%st\n\t"  // f=t-i i
     "f2xm1\n\t"              // 2^f-1 i
     "fld1\n\t"
     "faddp\n\t"              // 2^f i
     "fscale\n\t"             // 2^f*2^i i
     "fstp %%st(1)\n\t"       // result
     "fstpt %0":"=m"(r):"m"(t));
 return r;
}
// log2(a) for a > 0.
inline X log2(X a){X r;asm("fld1\n\tfldt %1\n\tfyl2x\n\tfstpt %0":"=m"(r):"m"(a));return r;}
inline X ln(X a){X r;asm("fldln2\n\tfldt %1\n\tfyl2x\n\tfstpt %0":"=m"(r):"m"(a));return r;}
inline X log10(X a){X r;asm("fldlg2\n\tfldt %1\n\tfyl2x\n\tfstpt %0":"=m"(r):"m"(a));return r;}
inline X exp(X a){X l;asm("fldl2e\n\tfstpt %0":"=m"(l));return pow2(mul(a,l));}
inline X exp10(X a){X l;asm("fldl2t\n\tfstpt %0":"=m"(l));return pow2(mul(a,l));}
// atan2(y,x): fpatan works out st(1)/st(0) = y/x in the right quadrant.
inline X atan2(X y,X x){X r;asm("fldt %1\n\tfldt %2\n\tfpatan\n\tfstpt %0":"=m"(r):"m"(y),"m"(x));return r;}
// sin, cos, tan for |a| < 2^62 (fsin and friends leave C2 set otherwise; checked by the caller).
inline X sin_raw(X a){X r;asm("fldt %1\n\tfsin\n\tfstpt %0":"=m"(r):"m"(a));return r;}
inline X cos_raw(X a){X r;asm("fldt %1\n\tfcos\n\tfstpt %0":"=m"(r):"m"(a));return r;}
inline X tan_raw(X a){X r;asm("fldt %1\n\tfptan\n\tfstp %%st(0)\n\tfstpt %0":"=m"(r):"m"(a));return r;}

// 10^k exactly for 0 <= k <= 18, and closely for any k.
inline X pow10(int k){
 static const int64_t p[19]={1,10,100,1000,10000,100000,1000000,10000000,100000000,1000000000,10000000000ll,
  100000000000ll,1000000000000ll,10000000000000ll,100000000000000ll,1000000000000000ll,10000000000000000ll,
  100000000000000000ll,1000000000000000000ll};
 if(k>=0&&k<=18)return from_int(p[k]);
 if(k<0&&k>=-18)return div(one(),from_int(p[-k]));
 X r=one();const X big=from_int(p[18]);
 int n=k<0?-k:k;
 while(n>=18){r=mul(r,big);n-=18;}
 r=mul(r,from_int(p[n]));
 return k<0?div(one(),r):r;
}

// ---- text ---------------------------------------------------------------------------------------
constexpr int digits=12;   // significant digits shown
// Writes a as people expect to read it: 12 significant digits, no trailing zeros, and
// 1.5e+20 style when it is very large or small. out needs 32 bytes. Returns the length.
inline uint32_t format(const X& a,char* out){
 uint32_t n=0;
 auto put=[&](char c){out[n++]=c;};
 if(!finite(a)){const char* e="Error";while(*e)put(*e++);out[n]=0;return n;}
 if(zero(a)){put('0');out[n]=0;return n;}
 const X v=absx(a);
 // e = floor(log10 v), corrected below when log10 is a hair off
 int64_t e;to_int(log10(v),e);
 if(less(v,pow10(int(e))))--e;                          // floor, not nearest
 int64_t m=0;
 for(int tries=0;tries<4;++tries){
  // m = v * 10^(digits-1-e), rounded: 12 digits when e is right
  to_int(mul(v,pow10(int(digits-1-e))),m);
  if(m>=1000000000000ll){++e;continue;}
  if(m<100000000000ll){--e;continue;}
  break;
 }
 if(m>=1000000000000ll){m/=10;++e;}
 if(negative(a))put('-');
 char d[12];for(int i=11;i>=0;--i){d[i]=char('0'+m%10);m/=10;}
 int last=11;while(last>0&&d[last]=='0')--last;         // the last digit that matters
 if(e>=digits||e<-9){                                    // 1.23456789e+15
  put(d[0]);if(last>0){put('.');for(int i=1;i<=last;++i)put(d[i]);}
  put('e');put(e<0?'-':'+');
  int64_t ae=e<0?-e:e;char t[8];int k=0;do{t[k++]=char('0'+ae%10);ae/=10;}while(ae);while(k)put(t[--k]);
 }else if(e>=0){                                          // 1234.5
  for(int i=0;i<=e;++i)put(d[i]);
  if(last>e){put('.');for(int i=int(e)+1;i<=last;++i)put(d[i]);}
 }else{                                                   // 0.00012
  put('0');put('.');for(int64_t i=0;i<-e-1;++i)put('0');for(int i=0;i<=last;++i)put(d[i]);
 }
 out[n]=0;return n;
}
// Reads what was typed: digits, at most one '.', then optionally 'e' and a signed exponent.
inline bool parse(const char* s,X& out){
 bool negm=false;uint32_t i=0;
 if(s[i]=='-'){negm=true;++i;}
 uint64_t m=0;int sig=0,scale=0;bool any=false,point=false;
 for(;s[i]&&s[i]!='e';++i){
  const char c=s[i];
  if(c=='.'){if(point)return false;point=true;continue;}
  if(c<'0'||c>'9')return false;
  any=true;
  if(sig<18){if(m||c!='0'){m=m*10+uint64_t(c-'0');++sig;}if(point)--scale;}
  else if(!point)++scale;                                 // digits past 18 only move the point
 }
 if(!any)return false;
 if(s[i]=='e'){
  ++i;bool nege=false;if(s[i]=='-'){nege=true;++i;}else if(s[i]=='+')++i;
  int e=0;bool ed=false;for(;s[i]>='0'&&s[i]<='9';++i){ed=true;if(e<100000)e=e*10+(s[i]-'0');}
  if(s[i])return false;
  if(ed)scale+=nege?-e:e;
 }
 X v=from_int(int64_t(m));
 if(scale)v=scale>0?mul(v,pow10(scale)):div(v,pow10(-scale));
 out=negm?neg(v):v;
 return finite(out);
}

// ---- functions ----------------------------------------------------------------------------------
enum Fn:uint8_t{F_SQRT,F_SQUARE,F_CUBE,F_RECIP,F_NEGATE,F_SIN,F_COS,F_TAN,F_ASIN,F_ACOS,F_ATAN,F_LN,F_LOG,F_EXP,F_EXP10,F_FACT,F_ABS};
// Applies f to a. False (and nothing changed) when a is outside f's domain.
inline bool apply(Fn f,X a,bool degrees,X& out){
 const X d2r=div(pi(),from_int(180));
 if(!finite(a))return false;
 switch(f){
  case F_SQRT:if(negative(a)&&!zero(a))return false;out=sqrt(a);break;
  case F_SQUARE:out=mul(a,a);break;
  case F_CUBE:out=mul(mul(a,a),a);break;
  case F_RECIP:if(zero(a))return false;out=div(one(),a);break;
  case F_NEGATE:out=zero(a)?a:neg(a);break;
  case F_ABS:out=absx(a);break;
  case F_SIN:case F_COS:case F_TAN:{
   X t=a;
   if(degrees){
    // exact answers at multiples of 90 degrees: reduce modulo 360 first
    int64_t k;
    if(whole(a)&&to_int(a,k)){
     k%=360;if(k<0)k+=360;
     if(k%90==0){
      const int q=int(k/90);   // 0, 90, 180, 270
      if(f==F_SIN){static const int s[4]={0,1,0,-1};out=from_int(s[q]);return true;}
      if(f==F_COS){static const int c[4]={1,0,-1,0};out=from_int(c[q]);return true;}
      if(q==1||q==3)return false;
      out=from_int(0);return true;
     }
     t=from_int(k);
    }
    t=mul(t,d2r);
   }
   if(less(from_int(int64_t(1)<<62),absx(t)))return false;
   out=f==F_SIN?sin_raw(t):f==F_COS?cos_raw(t):tan_raw(t);
   if(less(absx(out),pow10(-16)))out=from_int(0);          // sin(pi) is 0, not 1e-20
   if(!finite(out)||less(pow10(16),absx(out)))return false;  // tan(90)
   break;
  }
  case F_ASIN:case F_ACOS:{
   if(less(one(),absx(a)))return false;
   const X c=sqrt(sub(one(),mul(a,a)));
   out=f==F_ASIN?atan2(a,c):atan2(c,a);
   if(degrees)out=div(out,d2r);
   break;
  }
  case F_ATAN:out=atan2(a,one());if(degrees)out=div(out,d2r);break;
  case F_LN:if(negative(a)||zero(a))return false;out=ln(a);break;
  case F_LOG:if(negative(a)||zero(a))return false;out=log10(a);break;
  case F_EXP:out=exp(a);break;
  case F_EXP10:{int64_t k;if(whole(a)&&to_int(a,k)&&k>=-4000&&k<=4000){out=pow10(int(k));break;}out=exp10(a);break;}
  case F_FACT:{
   int64_t n;
   if(!whole(a)||!to_int(a,n)||n<0||n>1700)return false;
   X r=one();for(int64_t i=2;i<=n;++i)r=mul(r,from_int(i));out=r;break;
  }
 }
 return finite(out);
}
// x^y. False for 0^negative, a negative number to a fractional power, and overflow.
inline bool power(X x,X y,X& out){
 if(zero(y)){out=one();return true;}
 if(zero(x)){if(negative(y))return false;out=from_int(0);return true;}
 int64_t k;
 const bool int_y=whole(y)&&to_int(y,k);
 if(int_y&&k>=-64&&k<=64){                                  // exact for small whole powers
  X r=one(),b=x;uint64_t n=uint64_t(k<0?-k:k);
  while(n){if(n&1)r=mul(r,b);b=mul(b,b);n>>=1;}
  out=k<0?div(one(),r):r;return finite(out);
 }
 if(negative(x)){
  if(!int_y)return false;
  out=pow2(mul(y,log2(absx(x))));
  if(k&1)out=neg(out);
  return finite(out);
 }
 out=pow2(mul(y,log2(x)));
 return finite(out);
}
// The y-th root of x. Odd roots of negative numbers are allowed.
inline bool root(X x,X y,X& out){
 if(zero(y))return false;
 int64_t k;
 if(negative(x)&&!zero(x)){
  if(!whole(y)||!to_int(y,k)||!(k&1))return false;
  if(!power(absx(x),div(one(),y),out))return false;
  out=neg(out);return true;
 }
 return power(x,div(one(),y),out);
}

// ---- the calculator -------------------------------------------------------------------------------
enum Op:uint8_t{OP_NONE,OP_ADD,OP_SUB,OP_MUL,OP_DIV,OP_POW,OP_ROOT,OP_LPAREN};
inline int prec(Op o){return o==OP_ADD||o==OP_SUB?1:o==OP_MUL||o==OP_DIV?2:o==OP_POW||o==OP_ROOT?3:0;}
inline const char* op_text(Op o){return o==OP_ADD?" + ":o==OP_SUB?" - ":o==OP_MUL?" x ":o==OP_DIV?" / ":o==OP_POW?" ^ ":o==OP_ROOT?" yroot ":"(";}
inline bool binary(Op o,X a,X b,X& r){
 switch(o){
  case OP_ADD:r=add(a,b);break;case OP_SUB:r=sub(a,b);break;case OP_MUL:r=mul(a,b);break;
  case OP_DIV:if(zero(b))return false;r=div(a,b);break;
  case OP_POW:return power(a,b,r);
  case OP_ROOT:return root(a,b,r);
  default:return false;
 }
 return finite(r);
}

struct Calc{
 static constexpr int depth=32;
 // No constructor runs x87 code: a Calc is all zeros (showing 0) until used, so one can be a
 // global in the kernel before the x87 unit is turned on.
 X vals[depth];Op ops[depth]{};int nv=0,no=0;
 char entry[40]{};int elen=0;bool typing=false;  // digits being typed
 X shown;                                       // the number on display when not typing
 bool error=false;char error_text[40]{};
 bool degrees=true;
 X memory;bool has_memory=false;
 Op last_op=OP_NONE;X last_operand;              // = again repeats this
 bool after_equals=false;
 char expr[200]{};int xlen=0;                      // what has been entered so far, shown above
 bool expr_value=false;                          // expr ends with the shown number (after a function)
 int vstart=0;                                   // where that number's text starts in expr
 int pstart[depth]{};int np=0;                     // where each open bracket's text starts

 void clear_all(){op_len=0;np=0;vstart=0;nv=no=0;elen=0;entry[0]=0;typing=false;shown=from_int(0);error=false;last_op=OP_NONE;after_equals=false;xlen=0;expr[0]=0;expr_value=false;}
 int op_len=0;                                   // length of an operator's text at the end of expr
 static uint32_t slen(const char* s){uint32_t n=0;while(s[n])++n;return n;}
 void xadd(const char* s){op_len=0;while(*s&&xlen+1<int(sizeof expr)){expr[xlen++]=*s++;}expr[xlen]=0;}
 void fail(const char* why){
  error=true;int i=0;while(why[i]&&i<39){error_text[i]=why[i];++i;}error_text[i]=0;
  nv=no=np=0;typing=false;elen=0;entry[0]=0;
 }
 // The number currently showing (what an operator or function acts on).
 X value(){if(typing){X v;if(parse(entry,v))return v;}return shown;}
 // What the display shows.
 uint32_t display(char* out){
  if(error){uint32_t i=0;while(error_text[i]){out[i]=error_text[i];++i;}out[i]=0;return i;}
  if(typing){uint32_t i=0;while(entry[i]){out[i]=entry[i];++i;}if(!i){out[0]='0';i=1;}out[i]=0;return i;}
  return format(shown,out);
 }
 void begin_key(){if(error)clear_all();}
 void start_entry(){
  if(!typing){
   if(after_equals){nv=no=0;xlen=0;expr[0]=0;after_equals=false;}
   if(expr_value){drop_value_text();}
   typing=true;elen=0;entry[0]=0;
  }
 }
 void drop_value_text(){
  // forget the function text at the end of expr (a new number replaces it)
  if(vstart<=xlen)xlen=vstart;
  expr[xlen]=0;expr_value=false;
 }
 void digit(char c){
  begin_key();start_entry();
  // at most 15 significant digits typed, plus the exponent
  int sig=0;bool in_exp=false;for(int i=0;i<elen;++i){if(entry[i]=='e')in_exp=true;if(!in_exp&&entry[i]>='0'&&entry[i]<='9')++sig;}
  if(!in_exp&&sig>=15)return;
  if(in_exp){int ed=0;for(int i=elen-1;i>=0&&entry[i]!='e';--i)if(entry[i]>='0'&&entry[i]<='9')++ed;if(ed>=4)return;}
  if(elen==1&&entry[0]=='0'&&c!='.'){elen=0;}
  if(elen==2&&entry[0]=='-'&&entry[1]=='0'){elen=1;}
  if(elen+1<int(sizeof entry)){
   entry[elen++]=c;entry[elen]=0;
   X t;if(!parse(entry,t))entry[--elen]=0;                 // an exponent too big for any number
  }
 }
 void point(){
  begin_key();start_entry();
  for(int i=0;i<elen;++i)if(entry[i]=='.'||entry[i]=='e')return;
  if(!elen||(elen==1&&entry[0]=='-')){entry[elen++]='0';}
  entry[elen++]='.';entry[elen]=0;
 }
 // EE: the exponent of 10 comes next (1.5 EE 3 is 1500).
 void exponent(){
  begin_key();
  if(!typing){start_entry();entry[elen++]='1';}
  for(int i=0;i<elen;++i)if(entry[i]=='e')return;
  entry[elen++]='e';entry[elen]=0;
 }
 void backspace(){
  if(error){clear_all();return;}
  if(!typing)return;
  if(elen)entry[--elen]=0;
  if(elen==1&&entry[0]=='-')entry[--elen]=0;
 }
 void clear_entry(){if(error){clear_all();return;}typing=false;elen=0;entry[0]=0;shown=from_int(0);if(expr_value)drop_value_text();}
 void negate(){
  begin_key();
  if(typing){
   // the sign of the exponent if one is being typed, else of the number
   for(int i=elen-1;i>=0;--i)if(entry[i]=='e'){
    if(entry[i+1]=='-'){for(int k=i+1;k<elen;++k)entry[k]=entry[k+1];--elen;}
    else{for(int k=elen;k>i;--k)entry[k+1]=entry[k];entry[i+1]='-';++elen;}
    return;
   }
   if(entry[0]=='-'){for(int k=0;k<elen;++k)entry[k]=entry[k+1];--elen;}
   else if(elen&&!(elen==1&&entry[0]=='0')){for(int k=elen;k>=0;--k)entry[k+1]=entry[k];entry[0]='-';++elen;}
   return;
  }
  shown=zero(shown)?shown:neg(shown);
 }
 void constant(X v,const char* name){
  begin_key();
  if(after_equals){nv=no=0;xlen=0;expr[0]=0;after_equals=false;}
  if(expr_value)drop_value_text();
  typing=false;shown=v;vstart=xlen;xadd(name);expr_value=true;
 }
 // Runs operators on the stacks while the top one binds at least as tightly as `min`.
 bool reduce(int min){
  while(no>0&&ops[no-1]!=OP_LPAREN&&prec(ops[no-1])>=min){
   // ^ is right-associative: a^b^c is a^(b^c)
   if(nv<2)return false;
   const Op o=ops[--no];const X b=vals[--nv],a=vals[--nv];X r;
   if(!binary(o,a,b,r)){fail(o==OP_DIV&&zero(b)?"Cannot divide by 0":"Invalid input");return false;}
   vals[nv++]=r;
  }
  return true;
 }
 void push_value(){
  const X v=value();
  if(!expr_value){char t[40];format(v,t);if(negative(v)&&!zero(v)){xadd("(");xadd(t);xadd(")");}else xadd(t);}
  expr_value=false;
  if(nv<depth)vals[nv++]=v;
  typing=false;shown=v;
 }
 void op(Op o){
  begin_key();if(error)return;
  if(after_equals){nv=no=0;np=0;xlen=0;expr[0]=0;after_equals=false;char t[40];format(shown,t);vstart=0;xadd(t);expr_value=true;}
  // an operator straight after another one replaces it
  if(!typing&&!expr_value&&op_len&&no>0&&ops[no-1]!=OP_LPAREN){
   ops[no-1]=o;xlen-=op_len;expr[xlen]=0;xadd(op_text(o));op_len=int(slen(op_text(o)));return;
  }
  push_value();
  const int p=prec(o);
  if(!reduce(o==OP_POW||o==OP_ROOT?p+1:p))return;
  if(no<depth)ops[no++]=o;
  shown=vals[nv-1];
  xadd(op_text(o));op_len=int(slen(op_text(o)));
 }
 void lparen(){
  begin_key();
  if(after_equals){nv=no=0;xlen=0;expr[0]=0;after_equals=false;}
  if(typing||expr_value)return;   // "3(" is not taken as 3 x (
  if(no<depth&&np<depth){ops[no++]=OP_LPAREN;pstart[np++]=xlen;xadd("(");}
 }
 void rparen(){
  begin_key();if(error)return;
  int open=0;for(int i=0;i<no;++i)if(ops[i]==OP_LPAREN)++open;
  if(!open)return;
  push_value();
  if(!reduce(1))return;
  if(no>0&&ops[no-1]==OP_LPAREN)--no;
  vstart=np>0?pstart[--np]:0;
  shown=vals[--nv];xadd(")");expr_value=true;
 }
 void equals(){
  begin_key();if(error)return;
  if(after_equals){
   if(last_op==OP_NONE)return;
   X r;if(!binary(last_op,shown,last_operand,r)){fail("Invalid input");return;}
   char a[40],b[40];format(shown,a);format(last_operand,b);
   xlen=0;expr[0]=0;xadd(a);xadd(op_text(last_op));xadd(b);xadd(" =");
   shown=r;return;
  }
  // remember the last operation for = again
  const X v=value();
  if(no>0&&ops[no-1]!=OP_LPAREN){last_op=ops[no-1];last_operand=v;}else last_op=OP_NONE;
  push_value();
  while(no>0&&ops[no-1]==OP_LPAREN){--no;if(np)--np;xadd(")");}   // close what was left open
  for(;;){
   if(!reduce(1))return;
   if(no>0&&ops[no-1]==OP_LPAREN){--no;if(np)--np;xadd(")");continue;}
   break;
  }
  shown=nv?vals[nv-1]:v;nv=no=0;np=0;
  xadd(" =");after_equals=true;
 }
 void function(Fn f,const char* name){
  begin_key();if(error)return;
  if(after_equals){nv=no=0;xlen=0;expr[0]=0;after_equals=false;}
  const X v=value();X r;
  if(!apply(f,v,degrees,r)){fail(f==F_RECIP?"Cannot divide by 0":"Invalid input");return;}
  // the text: name(value), wrapping what was there if this follows another function
  char t[40];format(v,t);
  if(expr_value){
   const int s=vstart<=xlen?vstart:xlen;
   static char inner[200];int k=0;for(int i=s;i<xlen;++i)inner[k++]=expr[i];inner[k]=0;
   xlen=s;expr[xlen]=0;xadd(name);xadd("(");xadd(inner);xadd(")");
  }else{vstart=xlen;xadd(name);xadd("(");xadd(t);xadd(")");}
  expr_value=true;typing=false;shown=r;
 }
 // x% : with + or - pending, that percentage of the number before it; else x/100.
 void percent(){
  begin_key();if(error)return;
  const X v=value();X r=div(v,from_int(100));
  if(no>0&&(ops[no-1]==OP_ADD||ops[no-1]==OP_SUB)&&nv>0)r=mul(vals[nv-1],r);
  char t[40];format(r,t);if(expr_value)drop_value_text();vstart=xlen;xadd(t);expr_value=true;
  typing=false;shown=r;
 }
 void memory_clear(){has_memory=false;memory=from_int(0);}
 void memory_recall(){if(!has_memory)return;char t[40];format(memory,t);constant(memory,t);}
 void memory_add(bool minus){if(error)return;const X v=value();memory=has_memory?(minus?sub(memory,v):add(memory,v)):(minus?neg(v):v);has_memory=true;typing=false;shown=v;}
 void memory_store(){if(error)return;memory=value();has_memory=true;typing=false;shown=memory;}
};

} // namespace calc
