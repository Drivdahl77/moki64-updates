// Host checks for include/calc.hpp (the Calculator, 0.24.0): the x87 arithmetic against the
// C library's math, number text both ways, and the calculator driven key by key.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include "calc.hpp"
using namespace calc;

static int failures=0,checks=0;
#define CHECK(c) do{++checks;if(!(c)){std::printf("FAIL %s:%d %s\n",__FILE__,__LINE__,#c);++failures;}}while(0)

static X D(double d){X r;long double l=d;std::memcpy(static_cast<void*>(&r),&l,10);r.pad[0]=r.pad[1]=r.pad[2]=0;return r;}
static long double L(const X& x){long double l;std::memcpy(&l,&x,10);return l;}
static std::string F(const X& x){char t[40];format(x,t);return t;}
static bool near(long double a,long double b,long double rel=1e-15L){return std::fabs(double(a-b))<=double(rel*(std::fabs(double(b))+1e-300L));}

// Presses keys: digits . e(EE) + - * / ^ r(yroot) ( ) = % n(negate) b(backspace) c(C) k(CE)
// and named functions in [brackets].
static std::string press(Calc& c,const char* keys){
 for(const char* k=keys;*k;++k){
  const char ch=*k;
  if(ch>='0'&&ch<='9')c.digit(ch);
  else if(ch=='.')c.point();
  else if(ch=='e')c.exponent();
  else if(ch=='+')c.op(OP_ADD);else if(ch=='-')c.op(OP_SUB);else if(ch=='*')c.op(OP_MUL);else if(ch=='/')c.op(OP_DIV);
  else if(ch=='^')c.op(OP_POW);else if(ch=='r')c.op(OP_ROOT);
  else if(ch=='(')c.lparen();else if(ch==')')c.rparen();else if(ch=='=')c.equals();else if(ch=='%')c.percent();
  else if(ch=='n')c.negate();else if(ch=='b')c.backspace();else if(ch=='c')c.clear_all();else if(ch=='k')c.clear_entry();
  else if(ch=='['){
   std::string name;++k;while(*k&&*k!=']')name+=*k++;
   static const struct{const char* n;Fn f;}fns[]={{"sqrt",F_SQRT},{"sqr",F_SQUARE},{"cube",F_CUBE},{"1/x",F_RECIP},{"sin",F_SIN},{"cos",F_COS},{"tan",F_TAN},
    {"asin",F_ASIN},{"acos",F_ACOS},{"atan",F_ATAN},{"ln",F_LN},{"log",F_LOG},{"exp",F_EXP},{"10^",F_EXP10},{"fact",F_FACT},{"abs",F_ABS}};
   bool done=false;
   for(auto& f:fns)if(name==f.n){c.function(f.f,f.n);done=true;}
   if(name=="pi"){c.constant(pi(),"pi");done=true;}
   if(name=="ms"){c.memory_store();done=true;}if(name=="mr"){c.memory_recall();done=true;}
   if(name=="m+"){c.memory_add(false);done=true;}if(name=="m-"){c.memory_add(true);done=true;}if(name=="mc"){c.memory_clear();done=true;}
   if(name=="rad"){c.degrees=false;done=true;}if(name=="deg"){c.degrees=true;done=true;}
   if(!done){std::printf("unknown key [%s]\n",name.c_str());++failures;}
  }
 }
 char t[64];c.display(t);return t;
}
static std::string run(const char* keys){Calc c;return press(c,keys);}
#define KEYS(k,want) do{const std::string got=run(k);++checks;if(got!=want){std::printf("FAIL %s:%d keys \"%s\" gave \"%s\", want \"%s\"\n",__FILE__,__LINE__,k,got.c_str(),want);++failures;}}while(0)

int main(){
 // ---- arithmetic against long double --------------------------------------------------------------
 srand(5);
 for(int i=0;i<20000;++i){
  const double a=(rand()-RAND_MAX/2)*std::pow(10.0,rand()%40-20)/1e6,b=(rand()-RAND_MAX/2)*std::pow(10.0,rand()%40-20)/1e6+1e-3;
  CHECK(L(add(D(a),D(b)))==(long double)a+(long double)b);
  CHECK(L(sub(D(a),D(b)))==(long double)a-(long double)b);
  CHECK(L(mul(D(a),D(b)))==(long double)a*(long double)b);
  CHECK(L(div(D(a),D(b)))==(long double)a/(long double)b);
  const double p=std::fabs(a)+1e-9;
  CHECK(near(L(sqrt(D(p))),sqrtl(p)));
  CHECK(near(L(ln(D(p))),logl(p),1e-17L));
  CHECK(near(L(log10(D(p))),log10l(p),1e-17L));
  const double t=std::fmod(a,700.0);
  CHECK(near(L(exp(D(t))),expl(t),1e-16L));
  const double s=std::fmod(a,1000.0);
  CHECK(near(L(sin_raw(D(s))),sinl(s),1e-15L)||std::fabs(double(L(sin_raw(D(s)))-sinl(s)))<1e-17);
  CHECK(near(L(cos_raw(D(s))),cosl(s),1e-15L)||std::fabs(double(L(cos_raw(D(s)))-cosl(s)))<1e-17);
  CHECK(near(L(atan2(D(a),D(b))),atan2l(a,b),1e-17L));
 }
 CHECK(L(pow2(D(10)))==1024.0L&&L(pow2(D(-3)))==0.125L&&near(L(pow2(D(0.5))),sqrtl(2.0L),1e-18L));
 CHECK(near(L(exp10(D(2.5))),powl(10.0L,2.5L),1e-17L));
 for(int k=-30;k<=30;++k)CHECK(near(L(pow10(k)),powl(10.0L,k),1e-18L));
 CHECK(whole(D(3))&&!whole(D(3.5))&&whole(D(-7))&&whole(D(0))&&whole(D(1e30)));
 { int64_t v;CHECK(to_int(D(-41.6),v)&&v==-42);CHECK(!to_int(D(1e30),v));}
 CHECK(less(D(1),D(2))&&!less(D(2),D(1))&&!less(D(2),D(2))&&less(D(-3),D(-2)));

 // ---- text -----------------------------------------------------------------------------------------
 CHECK(F(D(0))=="0");CHECK(F(D(1))=="1");CHECK(F(D(-2.5))=="-2.5");CHECK(F(D(1234567.125))=="1234567.125");
 CHECK(F(D(0.1))=="0.1");CHECK(F(add(D(0.1),D(0.2)))=="0.3");CHECK(F(div(D(1),D(3)))=="0.333333333333");
 CHECK(F(div(D(2),D(3)))=="0.666666666667");CHECK(F(D(1e12))=="1e+12");CHECK(F(D(999999999999.0))=="999999999999");
 CHECK(F(D(1.5e-7))=="0.00000015");CHECK(F(D(1.5e-10))=="1.5e-10");CHECK(F(D(-6.02214076e23))=="-6.02214076e+23");
 CHECK(F(D(9.9999999999999e5))=="1000000");CHECK(F(pi())=="3.14159265359");
 CHECK(F(mul(pow10(300),D(4)))=="4e+300");CHECK(F(div(D(1),D(0)))=="Error");
 { X v;CHECK(parse("12.5",v)&&L(v)==12.5L);CHECK(parse("-0.001",v)&&F(v)=="-0.001");CHECK(parse("1.5e3",v)&&F(v)=="1500");
   CHECK(parse("2e-5",v)&&F(v)=="0.00002");CHECK(parse("1e",v)&&F(v)=="1");CHECK(!parse("1.2.3",v));CHECK(!parse("",v));CHECK(!parse(".",v));
   CHECK(parse("123456789012345678901234",v)&&F(v)=="1.23456789012e+23");}
 for(int i=0;i<5000;++i){   // format, then parse back: the same to 12 digits
  const double a=(rand()-RAND_MAX/2)*std::pow(10.0,rand()%60-30);
  X v;const std::string t=F(D(a));CHECK(parse(t.c_str(),v));CHECK(F(v)==t);
  CHECK(near(L(v),a,6e-12L));
 }

 // ---- functions ------------------------------------------------------------------------------------
 X r;
 CHECK(apply(F_SIN,D(30),true,r)&&F(r)=="0.5");CHECK(apply(F_SIN,D(180),true,r)&&F(r)=="0");CHECK(apply(F_COS,D(90),true,r)&&F(r)=="0");
 CHECK(apply(F_COS,D(-180),true,r)&&F(r)=="-1");CHECK(apply(F_SIN,D(270),true,r)&&F(r)=="-1");CHECK(apply(F_TAN,D(45),true,r)&&F(r)=="1");
 CHECK(!apply(F_TAN,D(90),true,r));CHECK(!apply(F_TAN,D(-270),true,r));CHECK(apply(F_SIN,D(390),true,r)&&F(r)=="0.5");
 CHECK(apply(F_SIN,pi(),false,r)&&F(r)=="0");CHECK(apply(F_COS,pi(),false,r)&&F(r)=="-1");
 CHECK(apply(F_ASIN,D(0.5),true,r)&&F(r)=="30");CHECK(apply(F_ACOS,D(-1),true,r)&&F(r)=="180");CHECK(apply(F_ATAN,D(1),true,r)&&F(r)=="45");
 CHECK(apply(F_ASIN,D(1),false,r)&&F(r)=="1.57079632679");CHECK(!apply(F_ASIN,D(1.5),true,r));
 CHECK(apply(F_LN,D(1),true,r)&&F(r)=="0");CHECK(apply(F_LOG,D(1000),true,r)&&F(r)=="3");CHECK(!apply(F_LN,D(0),true,r));CHECK(!apply(F_LOG,D(-1),true,r));
 CHECK(apply(F_EXP,D(1),true,r)&&F(r)=="2.71828182846");CHECK(apply(F_EXP10,D(3),true,r)&&F(r)=="1000");CHECK(apply(F_EXP10,D(-2),true,r)&&F(r)=="0.01");
 CHECK(apply(F_FACT,D(0),true,r)&&F(r)=="1");CHECK(apply(F_FACT,D(10),true,r)&&F(r)=="3628800");CHECK(apply(F_FACT,D(20),true,r)&&F(r)=="2.43290200818e+18");
 CHECK(apply(F_FACT,D(170),true,r)&&F(r)=="7.25741561531e+306");CHECK(!apply(F_FACT,D(2.5),true,r));CHECK(!apply(F_FACT,D(-1),true,r));
 CHECK(apply(F_SQRT,D(2),true,r)&&F(r)=="1.41421356237");CHECK(!apply(F_SQRT,D(-4),true,r));CHECK(apply(F_SQRT,D(0),true,r)&&F(r)=="0");
 CHECK(apply(F_RECIP,D(4),true,r)&&F(r)=="0.25");CHECK(!apply(F_RECIP,D(0),true,r));
 CHECK(power(D(2),D(10),r)&&F(r)=="1024");CHECK(power(D(-2),D(3),r)&&F(r)=="-8");CHECK(power(D(2),D(-2),r)&&F(r)=="0.25");
 CHECK(power(D(9),D(0.5),r)&&F(r)=="3");CHECK(!power(D(-8),D(0.5),r));CHECK(!power(D(0),D(-1),r));CHECK(power(D(0),D(0),r)&&F(r)=="1");
 CHECK(power(D(-2),D(101),r)&&negative(r));CHECK(power(D(1.0001),D(10000),r)&&near(L(r),powl((long double)1.0001,10000.0L),1e-14L));CHECK(!power(D(10),D(1e6),r));
 CHECK(root(D(27),D(3),r)&&F(r)=="3");CHECK(root(D(-27),D(3),r)&&F(r)=="-3");CHECK(!root(D(-16),D(4),r));CHECK(!root(D(5),D(0),r));

 // ---- the calculator, key by key -------------------------------------------------------------------
 KEYS("","0");KEYS("12","12");KEYS("007","7");KEYS("1.5.2","1.52");KEYS(".5",
 "0.5");KEYS("12+7=","19");KEYS("2+3*4=","14");KEYS("(2+3)*4=","20");KEYS("10-2-3=","5");KEYS("100/4/5=","5");
 KEYS("2^3^2=","512");KEYS("2*3^2=","18");KEYS("27r3=","3");KEYS("1/3=","0.333333333333");KEYS("1/3*3=","1");
 KEYS("0.1+0.2=","0.3");KEYS("5/0=","Cannot divide by 0");KEYS("5/0=7","7");KEYS("5/0=c","0");
 KEYS("2+=","4");KEYS("2+3==","8");KEYS("2*3===","54");KEYS("10-1===","7");
 KEYS("2+*3=","6");KEYS("9-+2=","11");
 KEYS("200+10%","20");KEYS("200+10%=","220");KEYS("200-10%=","180");KEYS("50*10%=","5");KEYS("25%","0.25");
 KEYS("12n","-12");KEYS("12nn","12");KEYS("0n","0");KEYS("3+5n=","-2");KEYS("1.5e3","1.5e3");KEYS("1.5e3=","1500");KEYS("1.5e3n=","0.0015");
 KEYS("123b","12");KEYS("123bbb","0");KEYS("12+34k","0");KEYS("12+34k5=","17");
 KEYS("9[sqrt]","3");KEYS("9[sqrt]+1=","4");KEYS("2+9[sqrt]=","5");KEYS("2[sqr][sqr]","16");KEYS("4[1/x]","0.25");KEYS("0[1/x]","Cannot divide by 0");
 KEYS("30[sin]","0.5");KEYS("[rad][pi][sin]","0");KEYS("[pi]*2=","6.28318530718");KEYS("[pi]5","5");KEYS("5[fact]","120");KEYS("2.5[fact]","Invalid input");
 KEYS("100[log]","2");KEYS("1[exp][ln]","1");KEYS("1[ln]","0");KEYS("1000[log]+1=","4");KEYS("2*(3+4)=","14");KEYS("2*(3+4","4");
 KEYS("(((1+2)))=","3");KEYS("2*(3+4=","14");KEYS("((2+3)*(4+5))=","45");KEYS(")","0");KEYS("3(4","34");
 KEYS("5[ms]c[mr]","5");KEYS("5[m+]3[m+][mr]","8");KEYS("5[m+]3[m-][mr]","2");KEYS("5[ms][mc][mr]","5");KEYS("5[ms][mc]c[mr]","0");KEYS("5[ms]2+[mr]=","7");
 KEYS("1e300*1e300=","1e+600");KEYS("1e4000*1e4000=","Invalid input");KEYS("1234567890123456789","123456789012345");KEYS("1e12345","1e1234");KEYS("1e9999","1e999");KEYS("2e4931","2e4931");KEYS("2e4932","2e493");
 KEYS("5=","5");KEYS("12+7=3","3");KEYS("12+7=*2=","38");KEYS("12+7=[sqrt]","4.35889894354");
 // the line above the number
 { Calc c;press(c,"12+7*");CHECK(std::string(c.expr)=="12 + 7 x ");press(c,"2=");CHECK(std::string(c.expr)=="12 + 7 x 2 =");
   press(c,"c9[sqrt]");CHECK(std::string(c.expr)=="sqrt(9)");press(c,"[sqr]");CHECK(std::string(c.expr)=="sqr(sqrt(9))");
   press(c,"+");CHECK(std::string(c.expr)=="sqr(sqrt(9)) + ");press(c,"-");CHECK(std::string(c.expr)=="sqr(sqrt(9)) - ");
   press(c,"(");CHECK(std::string(c.expr)=="sqr(sqrt(9)) - (");press(c,"2n");CHECK(std::string(c.expr)=="sqr(sqrt(9)) - (");
   press(c,")");CHECK(std::string(c.expr)=="sqr(sqrt(9)) - ((-2))");press(c,"=");char t[64];c.display(t);CHECK(std::string(t)=="11");}
 // never overruns: long sequences of everything
 { Calc c;const char* keys="0123456789.e+-*/^r()=%nbck";
   srand(9);for(int i=0;i<200000;++i){const char k[2]={keys[rand()%26],0};press(c,k);char t[64];CHECK(c.display(t)<40);CHECK(c.xlen<int(sizeof c.expr));CHECK(c.nv<=Calc::depth&&c.no<=Calc::depth);}
   for(int i=0;i<200;++i)press(c,"(");
   press(c,"1=");}

 if(failures)std::printf("calc tests: %d FAILED\n",failures);else std::printf("Calculator tests passed: %d checks\n",checks);
 return failures?1:0;
}
