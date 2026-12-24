// Host tests for the Bookkeeper core (include/book_num.hpp, include/book.hpp).
// Build: g++ -std=c++20 -O2 -Wall -Wextra -Werror -Iinclude tests/book.cpp -o build/book-tests
#include "book.hpp"
#include "book_vectors.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

static unsigned checks=0;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"FAILED line %d: %s\n",__LINE__,#x);abort();}}while(0)
#define CHECK_EQ(a,b) do{++checks;const std::string _a=(a),_b=(b);if(_a!=_b){fprintf(stderr,"FAILED line %d: %s\n  got      %s\n  expected %s\n",__LINE__,#a,_a.c_str(),_b.c_str());abort();}}while(0)
static uint64_t rng_state=0x2545f4914f6cdd1dull;
static uint32_t rnd(uint32_t n){rng_state^=rng_state<<13;rng_state^=rng_state>>7;rng_state^=rng_state<<17;return uint32_t(rng_state%n);}

using book::i128;
static std::string fx(i128 v,int places=12){char b[80];book::format_fixed(v,places,false,b);return b;}
static i128 num(const char* s){i128 v=0;const uint32_t n=uint32_t(strlen(s));CHECK(book::parse_plain(s,n,v)==n);return v;}

static void number_basics(){
 using namespace book;
 CHECK_EQ(fx(num("0.1")+num("0.2")),"0.300000000000");
 CHECK(num("0.1")+num("0.2")==num("0.3"));
 CHECK_EQ(fx(num("1234.5"),2),"1234.50");
 char b[80];
 format_fixed(num("1234567.891"),2,true,b);CHECK_EQ(b,"1,234,567.89");
 format_fixed(num("-0.004"),2,false,b);CHECK_EQ(b,"0.00");              // rounds to zero: no minus sign
 format_fixed(num("-0.005"),2,false,b);CHECK_EQ(b,"-0.01");             // half away from zero
 format_fixed(num("999.995"),2,true,b);CHECK_EQ(b,"1,000.00");
 format_general(num("3"),b);CHECK_EQ(b,"3");
 format_general(num("-2.50"),b);CHECK_EQ(b,"-2.5");
 format_general(num("0.000000000001"),b);CHECK_EQ(b,"0");                 // General shows 10 decimals
 { i128 third;CHECK(div(one,from_int(3),third));i128 back;CHECK(mul(third,from_int(3),back));
   format_general(back,b);CHECK_EQ(b,"1");CHECK_EQ(fx(back),"0.999999999999");}
 // parsing
 i128 v;
 CHECK(parse_plain("12abc",5,v)==2&&v==from_int(12));
 CHECK(parse_plain("-.5",3,v)==3&&v==-one/2);
 CHECK(parse_plain("+7.",3,v)==3&&v==from_int(7));
 CHECK(parse_plain(".",1,v)==0&&parse_plain("-",1,v)==0&&parse_plain("abc",3,v)==0&&parse_plain("",0,v)==0);
 CHECK(parse_plain("1e3",3,v)==3&&v==from_int(1000));
 CHECK(parse_plain("2.5E-2",6,v)==6&&v==num("0.025"));
 CHECK(parse_plain("1e",2,v)==1&&v==one);                                 // "e" without digits is not part of it
 CHECK(parse_plain("0.0000000000005",15,v)==15&&v==1);                    // rounds to one unit
 CHECK(parse_plain("0.0000000000004",15,v)==15&&v==0);
 CHECK(parse_plain("000123.4500",11,v)==11&&v==num("123.45"));
 CHECK(parse_plain("100000000000000000000000000",27,v)==27);             // 10^26 itself is the largest value
 CHECK(parse_plain("100000000000000000000000000.000000000001",40,v)==0);  // one unit more is too large
 CHECK(parse_plain("99999999999999999999999999",26,v)==26);
 CHECK(parse_plain("1e30",4,v)==0);
 CHECK(parse_plain("1e-30",5,v)==5&&v==0);
 // errors
 CHECK(!div(one,0,v));
 CHECK(!mul(num("99999999999999999999999999"),from_int(10),v));
 CHECK(!add(num("99999999999999999999999999"),num("99999999999999999999999999"),v));
 CHECK(!sqrt(-one,v));
 CHECK(sqrt(from_int(2),v)&&fx(v)=="1.414213562373");
 CHECK(sqrt(0,v)&&v==0);
 CHECK(mod(from_int(-7),from_int(3),v)&&v==from_int(2));
 CHECK(mod(from_int(7),from_int(-3),v)&&v==from_int(-2));
 CHECK(mod(num("5.5"),from_int(2),v)&&v==num("1.5"));
 CHECK(floor_int(num("-2.5"),v)&&v==from_int(-3));
 CHECK(floor_int(num("2.999999999999"),v)&&v==from_int(2));
 CHECK(round_to(num("2.5"),0,v)&&v==from_int(3)&&round_to(num("-2.5"),0,v)&&v==from_int(-3));
 CHECK(round_to(num("1234"),-2,v)&&v==from_int(1200));
 CHECK(power_int(from_int(2),10,v)&&v==from_int(1024));
 CHECK(power_int(from_int(2),-2,v)&&v==num("0.25"));
 CHECK(!power_int(0,-1,v));
 CHECK(power_int(num("123.45"),0,v)&&v==one);
 CHECK(is_whole(from_int(5))&&!is_whole(num("5.1")));
 CHECK(to_int(num("-3.9"))==-3&&to_int(num("42.2"))==42);
}

static void number_vectors(){
 using namespace book;
 unsigned n=0,fails=0;
 for(const auto& t:book_vectors){
  const i128 a=num(t.a),b=num(t.b);i128 r=0;bool ok=false;
  switch(t.op){
   case '+':ok=add(a,b,r);break;
   case '-':ok=sub(a,b,r);break;
   case '*':ok=mul(a,b,r);break;
   case '/':ok=div(a,b,r);break;
   case '%':ok=mod(a,b,r);break;
   case 'r':ok=round_to(a,int(to_int(b)),r);break;
   case 's':ok=sqrt(a,r);break;
   case 'q':ok=power_int(a,to_int(b),r);break;
  }
  ++n;
  if(!t.expect){if(ok){++fails;fprintf(stderr,"%c %s %s: expected failure, got %s\n",t.op,t.a,t.b,fx(r).c_str());}}
  else if(!ok||fx(r)!=t.expect){++fails;fprintf(stderr,"%c %s %s: got %s, expected %s\n",t.op,t.a,t.b,ok?fx(r).c_str():"failure",t.expect);}
  ++checks;
 }
 CHECK(fails==0);CHECK(n==6000);
 // Format and parse round trip on random values.
 for(int i=0;i<20000;++i){
  i128 v=(i128(rnd(1u<<31))<<64)|(i128(rnd(1u<<31))<<32)|rnd(1u<<31);if(rnd(2))v=-v;
  while(!in_range(v))v/=7;
  char b[80];const uint32_t len=format_fixed(v,12,false,b);i128 back;
  CHECK(parse_plain(b,len,back)==len&&back==v);
  const uint32_t gl=format_general(v,b);CHECK(parse_plain(b,gl,back)==gl);
  i128 r10=0;CHECK(round_to(v,10,r10));CHECK(back==r10);
 }
}

// ============================== the sheet ==============================
static book::Sheet S;
static std::string show(uint32_t r,uint32_t c){char b[400];S.display(r,c,b);return b;}
// "B3" -> (2,1)
static void rc(const char* name,uint32_t& r,uint32_t& c){book::Ref ref;bool ok;CHECK(book::parse_ref(name,uint32_t(strlen(name)),ref,ok)&&ok);r=uint32_t(ref.row);c=uint32_t(ref.col);}
static void put(const char* name,const char* text){uint32_t r,c;rc(name,r,c);CHECK(S.set_input(r,c,text,uint32_t(strlen(text))));}
static std::string val(const char* name){uint32_t r,c;rc(name,r,c);return show(r,c);}
static std::string input(const char* name){uint32_t r,c;rc(name,r,c);const book::Cell* x=S.at(r,c);return x?std::string(x->in,x->in_len):std::string();}

static void names_and_refs(){
 using namespace book;
 char b[16];
 col_letters(0,b);CHECK(b[0]=='A');
 CHECK(col_letters(25,b)==1&&b[0]=='Z');CHECK(col_letters(26,b)==2&&b[0]=='A'&&b[1]=='A');
 CHECK(col_letters(63,b)==2&&b[0]=='B'&&b[1]=='L');CHECK(col_letters(701,b)==2&&b[0]=='Z'&&b[1]=='Z');CHECK(col_letters(702,b)==3);
 cell_name(0,0,b);CHECK_EQ(b,"A1");cell_name(2047,63,b);CHECK_EQ(b,"BL2048");
 Ref r;bool ok;
 CHECK(parse_ref("$B$12+1",7,r,ok)==5&&ok&&r.row==11&&r.col==1&&r.abs_row&&r.abs_col);
 CHECK(parse_ref("bl2048",6,r,ok)==6&&ok&&r.row==2047&&r.col==63);
 CHECK(parse_ref("BM1",3,r,ok)==3&&!ok);                 // column 65: outside the sheet
 CHECK(parse_ref("A2049",5,r,ok)==5&&!ok);
 CHECK(parse_ref("A0",2,r,ok)==2&&!ok);
 CHECK(parse_ref("SUM(",4,r,ok)==0&&parse_ref("A1B",3,r,ok)==0&&parse_ref("LOG10(",6,r,ok)==0&&parse_ref("A",1,r,ok)==0&&parse_ref("12",2,r,ok)==0);
 for(uint32_t c=0;c<max_cols;++c)for(uint32_t row=0;row<max_rows;row+=97){char n[16];const uint32_t l=cell_name(row,c,n);CHECK(parse_ref(n,l,r,ok)==l&&ok&&uint32_t(r.row)==row&&uint32_t(r.col)==c);}
}

static void formulas(){
 S.clear();
 put("A1","10");put("A2","20");put("A3","30.5");put("B1","=A1+A2*2");
 CHECK_EQ(val("B1"),"50");
 put("B2","=(A1+A2)*2");CHECK_EQ(val("B2"),"60");
 put("B3","=-2^2");CHECK_EQ(val("B3"),"4");                    // unary minus binds tighter, as in other spreadsheets
 put("B4","=2^3^2");CHECK_EQ(val("B4"),"64");                   // ^ is left to right
 put("B5","=50%");CHECK_EQ(val("B5"),"0.5");
 put("B6","=A1/4");CHECK_EQ(val("B6"),"2.5");
 put("B7","=1/3");CHECK_EQ(val("B7"),"0.3333333333");
 put("B8","=0.1+0.2=0.3");CHECK_EQ(val("B8"),"TRUE");           // exact decimals
 put("B9","=\"Total: \"&A1&\" items\"");CHECK_EQ(val("B9"),"Total: 10 items");
 put("B10","=\"say \"\"hi\"\"\"");CHECK_EQ(val("B10"),"say \"hi\"");
 put("C1","=SUM(A1:A3)");CHECK_EQ(val("C1"),"60.5");
 put("C2","=AVERAGE(A1:A3)");CHECK_EQ(val("C2"),"20.1666666667");
 put("C3","=MIN(A1:A3,5)");CHECK_EQ(val("C3"),"5");
 put("C4","=MAX(A1:A3)");CHECK_EQ(val("C4"),"30.5");
 put("C5","=COUNT(A1:A5)");CHECK_EQ(val("C5"),"3");
 put("A4","words");put("C6","=COUNTA(A1:A5)");CHECK_EQ(val("C6"),"4");
 CHECK_EQ(val("C1"),"60.5");                                       // text in a range is skipped by SUM
 put("C7","=ROUND(2.345,2)");CHECK_EQ(val("C7"),"2.35");
 put("C8","=ROUND(-2.5)");CHECK_EQ(val("C8"),"-3");
 put("C9","=ROUND(1234.5,-2)");CHECK_EQ(val("C9"),"1200");
 put("C10","=ABS(-7)+INT(-2.5)+MOD(-7,3)");CHECK_EQ(val("C10"),"6");   // 7 + (-3) + 2
 put("C11","=SQRT(16)+POWER(2,10)+4^0.5");CHECK_EQ(val("C11"),"1030");
 put("C12","=IF(A1>5,\"big\",\"small\")");CHECK_EQ(val("C12"),"big");
 put("C13","=IF(A1>50,\"big\")");CHECK_EQ(val("C13"),"FALSE");
 put("C14","=AND(A1>5,A2>5)");CHECK_EQ(val("C14"),"TRUE");
 put("C15","=OR(A1>50,FALSE)");CHECK_EQ(val("C15"),"FALSE");
 put("C16","=NOT(A1)");CHECK_EQ(val("C16"),"FALSE");
 put("C17","=LEN(A4)&UPPER(\"x\")&LOWER(\"Y\")");CHECK_EQ(val("C17"),"5Xy");
 put("C18","=sum(a1:a2)");CHECK_EQ(val("C18"),"30");              // names are not case sensitive
 put("C19","=  SUM ( A1 , A2 )  ");CHECK_EQ(val("C19"),"30");
 put("C20","=A2:A1");CHECK_EQ(val("C20"),"#VALUE!");              // a range is not one value
 put("C21","=SUM(A3:A1)");CHECK_EQ(val("C21"),"60.5");            // reversed corners work
 put("C22","=\"5\"+1");CHECK_EQ(val("C22"),"6");                  // text that looks like a number
 put("C23","=TRUE+TRUE");CHECK_EQ(val("C23"),"2");
 put("C24","=Z99+1");CHECK_EQ(val("C24"),"1");                      // empty cells are 0
 put("C25","=\"a\"<\"B\"");CHECK_EQ(val("C25"),"TRUE");            // text compares without case
 put("C26","=1<\"a\"");CHECK_EQ(val("C26"),"TRUE");                 // numbers sort before text
 put("C27","=Z99=0");CHECK_EQ(val("C27"),"TRUE");
 put("C28","=Z99=\"\"");CHECK_EQ(val("C28"),"TRUE");
 // errors
 put("D1","=1/0");CHECK_EQ(val("D1"),"#DIV/0!");
 put("D2","=D1+1");CHECK_EQ(val("D2"),"#DIV/0!");                  // errors pass along
 put("D3","=SUM(A1:A3,D1)");CHECK_EQ(val("D3"),"#DIV/0!");
 put("D4","=\"x\"*2");CHECK_EQ(val("D4"),"#VALUE!");
 put("D5","=NOPE(1)");CHECK_EQ(val("D5"),"#NAME?");
 put("D6","=total+1");CHECK_EQ(val("D6"),"#NAME?");
 put("D7","=1+");CHECK_EQ(val("D7"),"#ERROR!");
 put("D8","=(1+2");CHECK_EQ(val("D8"),"#ERROR!");
 put("D9","=SUM()");CHECK_EQ(val("D9"),"#ERROR!");
 put("D10","=ROUND(1,2,3)");CHECK_EQ(val("D10"),"#ERROR!");
 put("D11","=SQRT(-1)");CHECK_EQ(val("D11"),"#NUM!");
 put("D12","=99999999999999999999999999*10");CHECK_EQ(val("D12"),"#NUM!");
 put("D13","=AVERAGE(A4)");CHECK_EQ(val("D13"),"#DIV/0!");
 put("D14","=BM1");CHECK_EQ(val("D14"),"#REF!");
 put("D15","=#REF!+1");CHECK_EQ(val("D15"),"#REF!");
 put("D16","=2^0.3");CHECK_EQ(val("D16"),"#NUM!");
 put("D17","=MOD(1,0)");CHECK_EQ(val("D17"),"#DIV/0!");
 put("D18","=IF(TRUE,1,1/0)");CHECK_EQ(val("D18"),"1");             // the unused branch does not matter
 put("D19","=\"unterminated");CHECK_EQ(val("D19"),"#ERROR!");
 put("D20","=");CHECK_EQ(val("D20"),"=");                           // a lone "=" is text
 put("D21","=1 2");CHECK_EQ(val("D21"),"#ERROR!");
 put("D22","=SUM(1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20)");CHECK_EQ(val("D22"),"210");
 { std::string deep="=";for(int i=0;i<30;++i)deep+="(";deep+="1";for(int i=0;i<30;++i)deep+=")";put("D23",deep.c_str());CHECK_EQ(val("D23"),"#ERROR!");}  // too deep
 { std::string ok="=";for(int i=0;i<20;++i)ok+="(";ok+="1";for(int i=0;i<20;++i)ok+=")";put("D24",ok.c_str());CHECK_EQ(val("D24"),"1");}
 { std::string longf="=1";while(longf.size()<250)longf+="+1";put("D25",longf.c_str());CHECK_EQ(val("D25"),std::to_string((longf.size()-1)/2+1));}
 // literals
 put("E1","'123");CHECK_EQ(val("E1"),"123");
 { uint32_t r,c;rc("E1",r,c);CHECK(S.at(r,c)->val.k==book::VK::Text);}
 put("E2","true");CHECK_EQ(val("E2"),"TRUE");
 put("E3","1e3");CHECK_EQ(val("E3"),"1000");
 put("E4","12 apples");CHECK_EQ(val("E4"),"12 apples");
 put("E5","");CHECK(S.at(4,4)==nullptr);
}

static void recognised_input(){
 using namespace book;
 S.clear();
 put("A1","$1,234.50");CHECK_EQ(input("A1"),"1234.50");CHECK_EQ(val("A1"),"$1,234.50");CHECK(S.fmt_at(0,0).num==NF_CURRENCY&&S.fmt_at(0,0).dec==2);
 put("A2","-$5");CHECK_EQ(val("A2"),"-$5");
 put("A3","12.5%");CHECK_EQ(input("A3"),"0.125");CHECK_EQ(val("A3"),"12.5%");
 put("A4","1,500");CHECK_EQ(val("A4"),"1,500");CHECK(S.fmt_at(3,0).num==NF_COMMA);
 put("A5","1,50");CHECK_EQ(val("A5"),"1,50");                       // not a grouped number: text
 put("A6","$abc");CHECK_EQ(val("A6"),"$abc");
 put("A7","=A1*2");CHECK_EQ(val("A7"),"2469");                     // the formula cell keeps General
 // Once a cell has a format, typed numbers just take it.
 put("A1","99");CHECK_EQ(val("A1"),"$99.00");
 // Number formats
 Fmt f=default_fmt;char b[100];
 f.num=NF_NUMBER;f.dec=3;format_number(num("-1234.5"),f,b);CHECK_EQ(b,"-1234.500");
 f.num=NF_COMMA;f.dec=0;format_number(num("1234567.5"),f,b);CHECK_EQ(b,"1,234,568");
 f.num=NF_CURRENCY;f.dec=2;format_number(num("-0.005"),f,b);CHECK_EQ(b,"-$0.01");
 f.num=NF_PERCENT;f.dec=1;format_number(num("0.4567"),f,b);CHECK_EQ(b,"45.7%");
 f.num=NF_GENERAL;format_number(num("2.50"),f,b);CHECK_EQ(b,"2.5");
}

static void recalculation(){
 S.clear();
 // A long chain written bottom-up: each cell reads the one below it.
 const int n=2000;
 for(int i=n;i>=1;--i){char nm[16],f[32];snprintf(nm,sizeof nm,"A%d",i);
  if(i==n)snprintf(f,sizeof f,"1");else snprintf(f,sizeof f,"=A%d+1",i+1);put(nm,f);}
 CHECK_EQ(val("A1"),std::to_string(n));
 put("A2000","100");CHECK_EQ(val("A1"),std::to_string(100+n-1));
 // Cycles
 S.clear();
 put("A1","=B1+1");put("B1","=C1+1");put("C1","=A1+1");
 CHECK_EQ(val("A1"),"#CYCLE!");CHECK_EQ(val("B1"),"#CYCLE!");CHECK_EQ(val("C1"),"#CYCLE!");
 put("D1","=A1*2");CHECK_EQ(val("D1"),"#CYCLE!");                   // reads a cycle
 put("C1","5");CHECK_EQ(val("A1"),"7");CHECK_EQ(val("D1"),"14");
 put("E1","=E1");CHECK_EQ(val("E1"),"#CYCLE!");
 put("F1","=SUM(F2:F5)");put("F3","=F1");CHECK_EQ(val("F1"),"#CYCLE!");
 // Large ranges and many formulas
 S.clear();
 for(int i=1;i<=500;++i){char nm[16],v[16];snprintf(nm,sizeof nm,"B%d",i);snprintf(v,sizeof v,"%d",i);put(nm,v);}
 put("C1","=SUM(A1:BL2048)");CHECK_EQ(val("C1"),"#CYCLE!");         // the whole sheet includes C1 itself
 put("C1","=SUM(B1:B500)");CHECK_EQ(val("C1"),"125250");
 put("D1","=SUM(A1:BL2048)");CHECK_EQ(val("D1"),"#CYCLE!");         // it includes itself
 put("D1","=SUM(B1:B2048)*2");CHECK_EQ(val("D1"),"250500");
 for(int i=1;i<=300;++i){char nm[16],f[40];snprintf(nm,sizeof nm,"E%d",i);snprintf(f,sizeof f,"=SUM(B$1:B%d)",i);put(nm,f);}
 CHECK_EQ(val("E300"),"45150");CHECK_EQ(val("E1"),"1");
 put("B1","1001");CHECK_EQ(val("E300"),"46150");
 // Random sheets: values match a direct reference model (no formulas reading later rows).
 for(int iter=0;iter<200;++iter){
  S.clear();std::vector<long long> model(40,0);
  for(int i=0;i<40;++i){
   char nm[16];snprintf(nm,sizeof nm,"A%d",i+1);
   if(i<5||rnd(3)==0){const long long v=(long long)rnd(2000)-1000;model[size_t(i)]=v;put(nm,std::to_string(v).c_str());}
   else{const int a=int(rnd(uint32_t(i))),b=int(rnd(uint32_t(i)));const int op=int(rnd(3));
    char f[64];snprintf(f,sizeof f,"=A%d%cA%d",a+1,op==0?'+':op==1?'-':'*',b+1);
    long long r=op==0?model[size_t(a)]+model[size_t(b)]:op==1?model[size_t(a)]-model[size_t(b)]:model[size_t(a)]*model[size_t(b)];
    if(r>1000000000LL||r<-1000000000LL){r=0;snprintf(f,sizeof f,"0");}
    model[size_t(i)]=r;put(nm,f);}
  }
  for(int i=0;i<40;++i){char nm[16];snprintf(nm,sizeof nm,"A%d",i+1);CHECK_EQ(val(nm),std::to_string(model[size_t(i)]));}
 }
}

static void copy_paste_fill(){
 using namespace book;
 char out[300];
 CHECK(shift_formula("A1+$B$2+C$3+$D4",15,2,1,out)==15&&std::string(out,15)=="B3+$B$2+D$3+$D6");
 CHECK(shift_formula("SUM(A1:B2)",10,1,1,out)==10&&std::string(out,10)=="SUM(B2:C3)");
 CHECK(shift_formula("\"A1\"&A1",7,1,0,out)==7&&std::string(out,7)=="\"A1\"&A2");   // text in quotes stays
 { const uint32_t l=shift_formula("A1+B2",5,-1,0,out);CHECK(std::string(out,l)=="#REF!+B1");}
 { const uint32_t l=shift_formula("BL1",3,0,1,out);CHECK(std::string(out,l)=="#REF!");}
 { const uint32_t l=shift_formula("sum(a1)",7,1,0,out);CHECK(std::string(out,l)=="sum(A2)");}
 S.clear();
 put("A1","1");put("A2","2");put("B1","=A1*10");put("B2","=$A$1+A2");
 CHECK(S.copy_range(0,1,1,1,false));                              // B1:B2
 CHECK(S.paste(0,2));                                              // to C1
 CHECK_EQ(input("C1"),"=B1*10");CHECK_EQ(input("C2"),"=$A$1+B2");
 CHECK(S.paste(4,1));                                              // to B5
 CHECK_EQ(input("B5"),"=A5*10");CHECK_EQ(input("B6"),"=$A$1+A6");
 CHECK(S.paste(0,63));                                             // to BL1: references fall off to the right? no: they move left-to-right
 CHECK_EQ(input("BL1"),"=BK1*10");
 // One cell copied over a larger selection fills it.
 CHECK(S.copy_range(0,1,0,1,false));CHECK(S.paste(9,1,11,2));
 CHECK_EQ(input("B10"),"=A10*10");CHECK_EQ(input("C12"),"=B12*10");
 // Cut moves without changing the formula, and empties the source.
 put("E1","=A1+A2");CHECK(S.copy_range(0,4,0,4,true));CHECK(!S.at(0,4));
 CHECK(S.paste(5,5));CHECK_EQ(input("F6"),"=A1+A2");CHECK_EQ(val("F6"),"3");
 CHECK(S.paste(6,5));CHECK_EQ(input("F7"),"=A2+A3");              // a second paste copies
 // Formats travel with the cells.
 S.format_range(0,0,0,0,[](Fmt& f){f.flags|=FL_BOLD;});
 CHECK(S.copy_range(0,0,0,0,false));CHECK(S.paste(20,0));CHECK(S.fmt_at(20,0).flags&FL_BOLD);
 // Fill down and right.
 S.clear();
 put("A1","5");put("B1","=A1*2");put("C1","=$A$1+B1");
 CHECK(S.fill(0,0,4,2,true));
 CHECK_EQ(input("A5"),"5");CHECK_EQ(input("B5"),"=A5*2");CHECK_EQ(input("C5"),"=$A$1+B5");
 CHECK_EQ(val("C5"),"15");
 put("A10","=A9+1");CHECK(S.fill(9,0,9,3,false));CHECK_EQ(input("D10"),"=D9+1");
 // Pasting so far right that a reference would leave the sheet gives #REF!.
 S.clear();put("B1","=A1");CHECK(S.copy_range(0,1,0,1,false));CHECK(S.paste(0,0));CHECK_EQ(input("A1"),"=#REF!");CHECK_EQ(val("A1"),"#REF!");
}

static void undo_rules(){
 using namespace book;
 S.clear();
 uint32_t r1,c1,r2,c2;
 put("A1","1");put("A2","2");put("A3","=A1+A2");CHECK_EQ(val("A3"),"3");
 CHECK(S.undo(r1,c1,r2,c2)&&r1==2&&c1==0&&!S.at(2,0));
 CHECK(S.undo(r1,c1,r2,c2));CHECK(!S.at(1,0));
 put("A2","5");put("A3","=A1+A2");
 S.format_range(0,0,2,0,[](Fmt& f){f.flags|=FL_BOLD;f.num=NF_CURRENCY;});
 CHECK(S.fmt_at(1,0).flags&FL_BOLD);
 CHECK(S.undo(r1,c1,r2,c2)&&r1==0&&r2==2);CHECK(!(S.fmt_at(1,0).flags&FL_BOLD));     // one step for the whole range
 S.clear_range(0,0,2,0);CHECK(!S.at(0,0)&&!S.at(2,0));
 CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(val("A3"),"6");
 S.set_width(2,150);CHECK(S.width[2]==150);CHECK(S.undo(r1,c1,r2,c2)&&S.width[2]==default_width);
 const int ch=S.add_chart(CHART_BAR,0,0,2,0,5,5);CHECK(ch>=0&&S.charts[ch].used);
 Chart moved=S.charts[ch];moved.row=10;S.change_chart(uint32_t(ch),moved);CHECK(S.charts[ch].row==10);
 CHECK(S.undo(r1,c1,r2,c2)&&S.charts[ch].row==5);CHECK(S.undo(r1,c1,r2,c2)&&!S.charts[ch].used);
 // Paste and fill are single steps.
 put("B1","=A1");S.copy_range(0,1,0,1,false);S.paste(0,2,5,3);CHECK(S.at(5,3));
 CHECK(S.undo(r1,c1,r2,c2));CHECK(!S.at(5,3)&&!S.at(0,2));
 // Property: undo walks back through states that really existed.
 for(int run=0;run<60;++run){
  S.clear();std::vector<std::string> states;
  auto state=[&]{std::string st;for(uint32_t r=0;r<6;++r)for(uint32_t c=0;c<4;++c){const Cell* x=S.at(r,c);st+=x?std::string(x->in,x->in_len)+char('0'+x->fmt.flags)+char('a'+x->fmt.num):"";st+='|';}
   for(uint32_t c=0;c<4;++c)st+=std::to_string(S.width[c])+",";
   for(auto& chh:S.charts)st+=chh.used?std::to_string(chh.row):"-";
   return st;};
  states.push_back(state());
  for(int i=0;i<40;++i){
   const std::string before=state();const uint32_t op=rnd(9);const uint32_t r=rnd(6),c=rnd(4);
   if(op<3){const char* in[]={"1","=A1+1","x","$5","=SUM(A1:B3)",""};put((std::string(1,char('A'+c))+std::to_string(r+1)).c_str(),in[rnd(6)]);}
   else if(op==3)S.format_range(r,c,r+rnd(2),c,[&](Fmt& f){f.flags^=FL_ITALIC;});
   else if(op==4)S.clear_range(r,c,r+1,c+1);
   else if(op==5){const uint32_t rr=r+rnd(2);const bool cut=rnd(4)==0;S.copy_range(r,c,rr,c,cut);if(state()!=states.back())states.push_back(state());   // a cut is its own undo step
    const uint32_t pr=rnd(6),pc=rnd(4);S.paste(pr,pc);}
   else if(op==6)S.fill(r,c,r+2,c,true);
   else if(op==7)S.set_width(c,uint16_t(20+rnd(200)));
   else{if(rnd(2))S.add_chart(CHART_LINE,0,0,1,1,r,c);else{for(uint32_t k=0;k<max_charts;++k)if(S.charts[k].used){S.delete_chart(k);break;}}}
   if(state()!=states.back())states.push_back(state());
  }
  int index=int(states.size())-1;
  while(S.can_undo()){CHECK(S.undo(r1,c1,r2,c2));const std::string now=state();int found=-1;for(int k=index;k>=0;--k)if(states[size_t(k)]==now){found=k;break;}CHECK(found>=0);index=found;}
  CHECK(index==0);
 }
 // The undo history trims old steps instead of failing.
 S.clear();for(int i=0;i<30000;++i){char v[16];snprintf(v,sizeof v,"%d",i);put("A1",v);}
 CHECK(S.urec_count<=undo_recs);int steps=0;while(S.can_undo()){S.undo(r1,c1,r2,c2);++steps;}CHECK(steps>1000);
 // Many chart changes never reuse a chart snapshot that is still needed.
 S.clear();const int k=S.add_chart(CHART_BAR,0,0,1,1,0,0);
 for(int i=1;i<1500;++i){Chart c=S.charts[k];c.row=uint16_t(i%2000);S.change_chart(uint32_t(k),c);}
 int prev=S.charts[k].row;bool ordered=true;
 while(S.can_undo()){S.undo(r1,c1,r2,c2);if(!S.charts[k].used)break;if(S.charts[k].row!=prev-1)ordered=false;prev=S.charts[k].row;}
 CHECK(ordered);
}

static void limits(){
 S.clear();
 // The sheet holds max_cells cells; past that, typing is refused cleanly.
 uint32_t placed=0;
 for(uint32_t r=0;r<book::max_rows&&placed<book::max_cells;++r)for(uint32_t c=0;c<book::max_cols&&placed<book::max_cells;++c){CHECK(S.set_input(r,c,"1",1));++placed;}
 CHECK(!S.set_input(book::max_rows-1,book::max_cols-1,"1",1));
 S.clear();
 std::string long_text(300,'x');put("A1",long_text.c_str());CHECK(S.at(0,0)->in_len==book::max_input);
 CHECK(!S.set_input(book::max_rows,0,"1",1)&&!S.set_input(0,book::max_cols,"1",1));
}

// ============================== files and charts ==============================
static book::Sheet S2;
static uint8_t filebuf[book::file_buffer];
static std::string sheet_state(const book::Sheet& sh){
 std::string st="cur"+std::to_string(sh.cur)+";";
 for(uint32_t p=0;p<sh.pages.count;++p){
 st+="[page "+std::string(sh.pages.name[p],sh.pages.len[p])+"]";
 for(uint32_t c=0;c<book::max_cols;++c)st+=std::to_string(sh.widths_of(p)[c])+" ";
 for(uint32_t r=0;r<book::max_rows;++r)for(uint32_t c=0;c<book::max_cols;++c){const book::Cell* x=sh.at_page(p,r,c);if(!x)continue;
  char b[400];b[sh.display_value(x->val,x->fmt,b)]=0;
  st+=std::to_string(r)+","+std::to_string(c)+":"+std::string(x->in,x->in_len)+"="+b+"/"+std::to_string(x->fmt.num)+std::to_string(x->fmt.dec)+std::to_string(x->fmt.align)+std::to_string(x->fmt.family)+std::to_string(x->fmt.flags)+std::to_string(x->fmt.fg)+std::to_string(x->fmt.bg)+"s"+std::to_string(x->fmt.size)+";";}
 }
 for(const auto& ch:sh.charts)if(ch.used)st+="C"+std::to_string(ch.page)+"."+std::to_string(ch.type)+std::to_string(ch.r1)+std::to_string(ch.c2)+std::to_string(ch.row)+std::to_string(ch.w);
 return st;
}
static void random_sheet(book::Sheet& sh){
 using namespace book;
 sh.clear();
 const char* inputs[]={"12","-3.25","=A1*2","hello, \"world\"","'=not a formula","=SUM(A1:C5)","TRUE","=1/0","$4.50","  spaced  ","=B2&\"x\"","0.000000000001","=A9+1"};
 // sometimes more pages, with formulas between them
 const char* page_names[]={"Rent 2026","Q2","Totals"};
 for(int k=0,extra=int(rnd(3));k<extra;++k)sh.add_page(sh.pages.count,page_names[k],uint32_t(strlen(page_names[k])));
 const char* cross[]={"=Page1!A1+1","='Rent 2026'!B2*3","=SUM(Q2!A1:C5)","=Totals!A1&\"!\"","=Nowhere!A1"};
 for(int k=0;k<60;++k){
  sh.set_page(rnd(sh.pages.count));
  const uint32_t r=rnd(30),c=rnd(10);const char* in=rnd(5)?inputs[rnd(13)]:cross[rnd(5)];sh.set_input(r,c,in,uint32_t(strlen(in)));
 }
 for(int k=0;k<10;++k){const uint32_t r=rnd(30),c=rnd(10);sh.format_range(r,c,r+rnd(3),c+rnd(2),[&](Fmt& f){f.flags=uint8_t(rnd(8));f.fg=uint8_t(rnd(16));f.bg=uint8_t(rnd(16));f.family=uint8_t(rnd(11));f.num=uint8_t(rnd(5));f.dec=uint8_t(rnd(6));f.align=uint8_t(rnd(4));if(rnd(2))f.size=uint8_t(rnd(9));});}
 for(int k=0;k<5;++k)sh.set_width(rnd(64),uint16_t(min_width+rnd(400)));
 for(int k=0;k<int(rnd(4));++k){sh.set_page(rnd(sh.pages.count));sh.add_chart(uint8_t(rnd(2)),0,0,4,2,rnd(40),rnd(20));}
 sh.set_page(rnd(sh.pages.count));
}

static void native_files(){
 using namespace book;
 for(int iter=0;iter<200;++iter){
  random_sheet(S);const std::string want=sheet_state(S);
  const uint32_t n=save_bks(S,filebuf);CHECK(n<=bks_max&&is_bks(filebuf,n));
  CHECK(!load_bks(S2,filebuf,n));CHECK_EQ(sheet_state(S2),want);CHECK(!S2.modified&&!S2.can_undo());
  CHECK(save_bks(S2,filebuf)==n);                                        // saving again gives the same bytes
 }
 // Every truncation and random damage is refused without touching the open sheet.
 random_sheet(S);const uint32_t n=save_bks(S,filebuf);std::vector<uint8_t> good(filebuf,filebuf+n);
 random_sheet(S2);const std::string keep=sheet_state(S2);
 std::vector<uint8_t> keep_file(filebuf,filebuf+save_bks(S2,filebuf));
 for(uint32_t cut=0;cut<n;++cut){CHECK(load_bks(S2,good.data(),cut)!=nullptr);}
 CHECK_EQ(sheet_state(S2),keep);
 unsigned loaded=0;
 for(int iter=0;iter<5000;++iter){
  std::vector<uint8_t> bad=good;for(int k=0;k<1+int(rnd(3));++k)bad[rnd(uint32_t(bad.size()))]=uint8_t(rnd(256));
  const char* err=load_bks(S2,bad.data(),uint32_t(bad.size()));
  if(err){CHECK_EQ(sheet_state(S2),keep);}
  else{++loaded;CHECK(!load_bks(S2,keep_file.data(),uint32_t(keep_file.size())));}   // a change that is still a valid file: put the sheet back
 }
 CHECK(loaded<5000);
 // The largest possible workbook fits the buffer: every page, long names, every cell full.
 S.clear();std::string big(max_input,'w');
 Fmt big_fmt=default_fmt;set_size_index(big_fmt,7);                   // 36 pt: the larger (version 3) cell records
 for(uint32_t p=0;p<max_pages;++p){char nm[40];snprintf(nm,sizeof nm,"Page number %02u with a long name",p);CHECK(strlen(nm)==max_page_name);
  if(p)CHECK(S.add_page(p,nm,max_page_name)==int(p));else CHECK(!S.rename_page(0,nm,max_page_name));}
 { uint32_t placed=0;
   for(uint32_t p=0;p<max_pages;++p){S.set_page(p);
    for(uint32_t r=0;r<max_rows&&placed<(p+1)*(max_cells/max_pages);++r)for(uint32_t c=0;c<max_cols&&placed<(p+1)*(max_cells/max_pages);++c,++placed)S.raw_set(r,c,big.c_str(),max_input,big_fmt);}
   CHECK(placed==max_cells);}
 for(uint32_t k=0;k<max_charts;++k){S.set_page(k%max_pages);S.add_chart(CHART_BAR,0,0,1,1,k,0);}
 { const uint32_t m=save_bks(S,filebuf);CHECK(m==bks_max&&m<=file_buffer);CHECK(!load_bks(S2,filebuf,m));CHECK(S2.used_count==max_cells);}
}

static std::string csv_of(const book::Sheet& sh){const uint32_t n=book::save_csv(sh,filebuf,book::file_buffer);return std::string((const char*)filebuf,n);}
static void load_csv_text(const std::string& t,book::CsvInfo* info=nullptr){const book::CsvInfo i=book::load_csv(S,(const uint8_t*)t.data(),uint32_t(t.size()));if(info)*info=i;}
static void csv_files(){
 using namespace book;
 S.clear();
 put("A1","Name");put("B1","Amount");put("C1","Note");
 put("A2","Tea");put("B2","2.50");put("C2","hot, sweet");
 put("A3","Cake");put("B3","=B2*2");put("C3","said \"yum\"");
 put("A4","  pad");put("B4","=1/3");put("D5","TRUE");
 CHECK_EQ(csv_of(S),"Name,Amount,Note,\r\nTea,2.5,\"hot, sweet\",\r\nCake,5,\"said \"\"yum\"\"\",\r\n\"  pad\",0.333333333333,,\r\n,,,TRUE\r\n");
 S.clear();CHECK_EQ(csv_of(S),"");
 // Import: quotes, commas and line breaks inside quotes, every kind of line ending, a BOM.
 CsvInfo info;
 load_csv_text("\xEF\xBB\xBFItem,Price\r\n\"Tea, green\",\"2.50\"\n\"two\nlines\",\"$1,234.50\"\rlast,15%",&info);
 CHECK(info.rows==4&&info.cols==2&&!info.cut_rows&&!info.cut_cols);
 CHECK_EQ(val("A1"),"Item");CHECK_EQ(val("A2"),"Tea, green");CHECK_EQ(val("B2"),"2.5");
 CHECK_EQ(val("A3"),"two?lines");                                       // line breaks inside a cell show as ?
 CHECK_EQ(val("B3"),"$1,234.50");CHECK_EQ(val("B4"),"15%");CHECK_EQ(val("A4"),"last");
 CHECK(!S.modified&&!S.can_undo());
 // Opening a CSV never makes formulas.
 load_csv_text("=1+1,'quoted,=HYPERLINK(\"x\")\n");
 CHECK_EQ(val("A1"),"=1+1");CHECK_EQ(input("A1"),"'=1+1");CHECK_EQ(val("B1"),"'quoted");CHECK_EQ(input("B1"),"''quoted");
 CHECK_EQ(val("C1"),"=HYPERLINK(\"x\")");
 // Empty fields, trailing commas, empty lines.
 load_csv_text("a,,c,\n\n,b\n");CHECK_EQ(val("A1"),"a");CHECK(!S.at(0,1));CHECK_EQ(val("C1"),"c");CHECK(!S.at(1,0));CHECK_EQ(val("B3"),"b");
 // Unterminated quote: the rest of the file is the field.
 load_csv_text("x,\"open field, never closed\n");CHECK_EQ(val("B1"),"open field, never closed?");
 // Too big: flagged, not crashed.
 { std::string wide;for(int c=0;c<70;++c)wide+="1,";wide+="\n";load_csv_text(wide,&info);CHECK(info.cut_cols&&info.cols==max_cols);}
 { std::string tall;for(int r=0;r<2100;++r)tall+="1\n";load_csv_text(tall,&info);CHECK(info.cut_rows&&info.rows==max_rows);}
 { std::string lng="\""+std::string(400,'z')+"\"\n";load_csv_text(lng,&info);CHECK(info.cut_text&&S.at(0,0)->in_len==max_input);}
 // Export then import gives the same values for sheets of plain values.
 for(int iter=0;iter<200;++iter){
  S.clear();
  for(int k=0;k<40;++k){const uint32_t r=rnd(15),c=rnd(6);std::string in;
   switch(rnd(5)){case 0:in=std::to_string((long long)rnd(1000000)-500000)+"."+std::to_string(rnd(1000));break;
    case 1:in="text "+std::to_string(rnd(99));break;case 2:in="with, comma";break;case 3:in="q\"uote";break;default:in="  edge ";}
   S.set_input(r,c,in.c_str(),uint32_t(in.size()));}
  std::vector<std::string> want;for(uint32_t r=0;r<15;++r)for(uint32_t c=0;c<6;++c)want.push_back(show(r,c));
  const std::string text=csv_of(S);load_csv_text(text);
  size_t k=0;for(uint32_t r=0;r<15;++r)for(uint32_t c=0;c<6;++c){CHECK_EQ(show(r,c),want[k]);++k;}
 }
 // Random bytes never crash the reader.
 for(int iter=0;iter<3000;++iter){std::string junk;for(uint32_t k=rnd(300);k>0;--k)junk+=char(rnd(256));load_csv_text(junk);CHECK(S.used_count<=max_cells);}
 // The export buffer limit is honoured.
 S.clear();put("A1","x");CHECK(save_csv(S,filebuf,2)==0&&save_csv(S,filebuf,3)==3);
}

static void charts(){
 using namespace book;
 i128 lo,hi,step;
 nice_axis(from_int(3),from_int(87),true,lo,hi,step);CHECK(lo==0&&step==from_int(20)&&hi==from_int(100));
 nice_axis(from_int(-35),from_int(12),true,lo,hi,step);CHECK(lo==from_int(-40)&&hi==from_int(20)&&step==from_int(10));
 nice_axis(num("0.12"),num("0.97"),false,lo,hi,step);CHECK(step==num("0.2")&&lo==0&&hi==one);
 nice_axis(from_int(1000),from_int(1000),false,lo,hi,step);CHECK(lo<=from_int(1000)&&hi>from_int(1000)-1&&hi>lo);
 nice_axis(0,0,true,lo,hi,step);CHECK(lo==0&&hi>0);
 nice_axis(num("99999999999999999999999999"),num("99999999999999999999999999"),true,lo,hi,step);CHECK(hi>lo&&step>0);
 for(int i=0;i<2000;++i){
  i128 a=from_int(int64_t(rnd(2000000))-1000000)/i128(1+rnd(1000)),b=a+from_int(rnd(5000))/i128(1+rnd(50));
  nice_axis(a,b,rnd(2),lo,hi,step);
  CHECK(lo<=a&&hi>=b&&step>0&&lo<hi);
  CHECK((hi-lo)/step<=12);                                              // never too many gridlines
 }
 CHECK(scale_to(from_int(50),0,from_int(100),200)==100&&scale_to(-one,0,one,10)==0&&scale_to(from_int(5),0,one,10)==10);
 // Series and labels
 S.clear();
 put("A1","Month");put("B1","Sales");put("C1","Costs");
 put("A2","Jan");put("B2","100");put("C2","80");
 put("A3","Feb");put("B3","150");put("C3","90");
 put("A4","Mar");put("B4","=B3+30");put("C4","n/a");
 ChartData d;Chart ch{true,CHART_BAR,0,0,3,2,0,4,420,260,0};
 chart_data(S,ch,d);
 CHECK(d.series==2&&d.points==3&&!d.rows_are_series);
 CHECK_EQ(d.name[0],"Sales");CHECK_EQ(d.name[1],"Costs");CHECK_EQ(d.label[0],"Jan");CHECK_EQ(d.label[2],"Mar");
 CHECK(d.v[0][2]==from_int(180)&&d.has[1][1]&&!d.has[1][2]);
 CHECK(d.lo==0&&d.hi==from_int(200));
 // A wide table: series are rows.
 S.clear();put("A1","");put("B1","Q1");put("C1","Q2");put("D1","Q3");put("E1","Q4");put("A2","North");put("B2","5");put("C2","7");put("D2","6");put("E2","9");
 ch={true,CHART_LINE,0,0,1,4,0,6,420,260,0};chart_data(S,ch,d);
 CHECK(d.rows_are_series&&d.series==1&&d.points==4);CHECK_EQ(d.name[0],"North");CHECK_EQ(d.label[3],"Q4");CHECK(d.v[0][3]==from_int(9));
 // Plain numbers: default names.
 S.clear();put("A1","1");put("A2","2");put("A3","3");ch={true,CHART_BAR,0,0,2,0,0,2,420,260,0};chart_data(S,ch,d);
 CHECK(d.series==1&&d.points==3);CHECK_EQ(d.name[0],"Series 1");CHECK_EQ(d.label[1],"2");
 // Huge ranges are cut to 8 series and 64 points.
 S.clear();ch={true,CHART_BAR,0,0,500,20,0,22,420,260,0};chart_data(S,ch,d);CHECK(d.series<=chart_series&&d.points<=chart_points);
}


// ---- the functions added in 0.17.3 -------------------------------------------------------------------
static unsigned function_failures=0;
static void f(const char* formula,const char* expect){
 put("Z100",formula);const std::string got=val("Z100");++checks;
 if(got!=expect){fprintf(stderr,"%s gave %s, expected %s\n",formula,got.c_str(),expect);++function_failures;}
}
static void more_functions(){
 S.clear();
 // A small ledger: A item, B category, C amount, D quantity
 const char* rows[][4]={{"Item","Category","Amount","Qty"},{"Paper","Office","12.5","4"},{"Ink","Office","30","2"},
  {"Stamps","Post","1250","10"},{"Lunch","Meals","18.75","1"},{"Toner","Office","89.99","1"},{"Parcel","Post","7.2","3"}};
 const char cols[]="ABCD";
 for(int r=0;r<7;++r)for(int c=0;c<4;++c){char ref[16];snprintf(ref,sizeof ref,"%c%d",cols[c],r+1);put(ref,rows[r][c]);}
 // Math
 f("=PRODUCT(2,3,4)","24");f("=PRODUCT(D2:D4)","80");f("=PRODUCT(A1:A3)","0");
 f("=SUMSQ(3,4)","25");f("=SUMPRODUCT(C2:C4,D2:D4)","12610");f("=SUMPRODUCT(C2:C3,D2:D4)","#VALUE!");
 f("=ROUNDUP(3.14159,2)","3.15");f("=ROUNDUP(-3.14159,1)","-3.2");f("=ROUNDUP(31415,-2)","31500");
 f("=ROUNDDOWN(3.14159,3)","3.141");f("=ROUNDDOWN(-3.9,0)","-3");f("=TRUNC(8.9)","8");f("=TRUNC(-8.9)","-8");f("=TRUNC(3.14159,2)","3.14");
 f("=CEILING(2.5,1)","3");f("=CEILING(-2.5,2)","-2");f("=CEILING(-2.5,-2)","-4");f("=CEILING(1.5,0.1)","1.5");f("=CEILING(0.234,0.01)","0.24");
 f("=CEILING(2.5,-1)","#NUM!");f("=CEILING(4.42,0.05)","4.45");f("=CEILING(10,0)","0");
 f("=FLOOR(2.5,1)","2");f("=FLOOR(-2.5,-2)","-2");f("=FLOOR(-2.5,2)","-4");f("=FLOOR(1.58,0.1)","1.5");f("=FLOOR(0.234,0.01)","0.23");
 f("=EVEN(1.5)","2");f("=EVEN(3)","4");f("=EVEN(2)","2");f("=EVEN(-1)","-2");f("=EVEN(0)","0");
 f("=ODD(1.5)","3");f("=ODD(3)","3");f("=ODD(2)","3");f("=ODD(-1)","-1");f("=ODD(0)","1");
 f("=SIGN(10)","1");f("=SIGN(-0.001)","-1");f("=SIGN(0)","0");
 f("=QUOTIENT(5,2)","2");f("=QUOTIENT(-10,3)","-3");f("=QUOTIENT(4.5,3.1)","1");f("=QUOTIENT(1,0)","#DIV/0!");
 f("=FACT(5)","120");f("=FACT(0)","1");f("=FACT(1.9)","1");f("=FACT(-1)","#NUM!");f("=FACT(25)","15511210043330985984000000");f("=FACT(26)","#NUM!");
 f("=PI()","3.1415926536");f("=ROUND(PI()*2,4)","6.2832");f("=PI(1)","#ERROR!");
 // Statistics
 f("=MEDIAN(1,2,3,4,5)","3");f("=MEDIAN(1,2,3,4,5,6)","3.5");f("=MEDIAN(C2:C7)","24.375");f("=MEDIAN(A1:A3)","#NUM!");
 f("=MODE(5.6,4,4,3,2,4)","4");f("=MODE(1,2,3)","#N/A");f("=MODE(3,1,1,3)","3");
 f("=LARGE(C2:C7,1)","1250");f("=LARGE(C2:C7,2)","89.99");f("=SMALL(C2:C7,1)","7.2");f("=SMALL(C2:C7,7)","#NUM!");f("=SMALL(C2:C7,0)","#NUM!");
 f("=RANK(30,C2:C7)","3");f("=RANK(30,C2:C7,1)","4");f("=RANK(31,C2:C7)","#N/A");
 f("=VAR(2,4,4,4,5,5,7,9)","4.5714285714");f("=VARP(2,4,4,4,5,5,7,9)","4");f("=STDEVP(2,4,4,4,5,5,7,9)","2");
 f("=ROUND(STDEV(2,4,4,4,5,5,7,9),6)","2.13809");f("=STDEV(5)","#DIV/0!");
 f("=COUNTBLANK(A1:E7)","7");f("=COUNTBLANK(A1)","0");
 // Conditional
 f("=SUMIF(B2:B7,\"Office\",C2:C7)","132.49");f("=SUMIF(C2:C7,\">20\")","1369.99");f("=SUMIF(C2:C7,\"<=12.5\")","19.7");
 f("=SUMIF(B2:B7,\"o*\",C2:C7)","132.49");f("=SUMIF(B2:B7,\"P?st\",D2:D7)","13");f("=SUMIF(B2:B7,\"<>Office\",C2:C7)","1275.95");
 f("=COUNTIF(B2:B7,\"Office\")","3");f("=COUNTIF(C2:C7,\">=30\")","3");f("=COUNTIF(D2:D7,1)","2");f("=COUNTIF(A1:E7,\"\")","7");
 f("=COUNTIF(A2:A7,\"*er*\")","2");f("=COUNTIF(B2:B7,\"<>Post\")","4");f("=COUNTIF(C2:C7,\">$50\")","2");
 f("=AVERAGEIF(B2:B7,\"Post\",C2:C7)","628.6");f("=AVERAGEIF(B2:B7,\"Nothing\",C2:C7)","#DIV/0!");
 f("=SUMIFS(C2:C7,B2:B7,\"Office\",D2:D7,\">1\")","42.5");f("=COUNTIFS(B2:B7,\"Office\",C2:C7,\"<50\")","2");
 f("=AVERAGEIFS(C2:C7,B2:B7,\"Post\",D2:D7,\">5\")","1250");f("=MAXIFS(C2:C7,B2:B7,\"Office\")","89.99");f("=MINIFS(C2:C7,B2:B7,\"Office\")","12.5");
 f("=MAXIFS(C2:C7,B2:B7,\"None\")","0");f("=SUMIFS(C2:C7,B2:B6,\"Office\")","#VALUE!");f("=COUNTIFS(B2:B7)","#ERROR!");
 put("F1","Office");f("=SUMIF(B2:B7,F1,C2:C7)","132.49");put("F1","");
 // Logic and information
 f("=IFERROR(1/0,\"none\")","none");f("=IFERROR(10/4,0)","2.5");f("=IFNA(MATCH(\"X\",A2:A7,0),\"missing\")","missing");f("=IFNA(1/0,5)","#DIV/0!");
 f("=CHOOSE(2,\"a\",\"b\",\"c\")","b");f("=CHOOSE(4,\"a\",\"b\",\"c\")","#VALUE!");f("=CHOOSE(1,C2:C2)","12.5");
 f("=ISBLANK(F9)","TRUE");f("=ISBLANK(A1)","FALSE");f("=ISNUMBER(C2)","TRUE");f("=ISNUMBER(A2)","FALSE");f("=ISTEXT(A2)","TRUE");
 f("=ISERROR(1/0)","TRUE");f("=ISERROR(1)","FALSE");f("=ISNA(MATCH(9,D2:D7,0))","TRUE");f("=ISLOGICAL(1>0)","TRUE");f("=ISLOGICAL(1)","FALSE");
 // Lookup
 f("=VLOOKUP(\"Ink\",A2:D7,3,FALSE)","30");f("=VLOOKUP(\"stamps\",A2:D7,4,FALSE)","10");f("=VLOOKUP(\"T*\",A2:D7,3,FALSE)","89.99");
 f("=VLOOKUP(\"Nope\",A2:D7,3,FALSE)","#N/A");f("=VLOOKUP(\"Ink\",A2:D7,5,FALSE)","#REF!");f("=VLOOKUP(\"Ink\",A2:D7,0,FALSE)","#VALUE!");
 put("H1","0");put("I1","Low");put("H2","100");put("I2","Mid");put("H3","1000");put("I3","High");
 f("=VLOOKUP(250,H1:I3,2)","Mid");f("=VLOOKUP(1000,H1:I3,2,TRUE)","High");f("=VLOOKUP(5000,H1:I3,2)","High");f("=VLOOKUP(-1,H1:I3,2)","#N/A");
 f("=HLOOKUP(\"Amount\",A1:D7,3,FALSE)","30");f("=HLOOKUP(\"Qty\",A1:D7,7,FALSE)","3");
 f("=MATCH(\"Toner\",A1:A7,0)","6");f("=MATCH(250,H1:H3)","2");f("=MATCH(250,H1:H3,1)","2");f("=MATCH(5,H1:H3,0)","#N/A");
 put("J1","50");put("J2","20");put("J3","10");f("=MATCH(15,J1:J3,-1)","2");f("=MATCH(\"Qty\",A1:D1,0)","4");f("=MATCH(1,A1:B2,0)","#N/A");
 f("=INDEX(A1:D7,3,1)","Ink");f("=INDEX(C2:C7,4)","18.75");f("=INDEX(A1:D1,2)","Category");f("=INDEX(A1:D7,8,1)","#REF!");f("=INDEX(A1:D7,2)","#VALUE!");
 f("=INDEX(C1:C7,MATCH(\"Lunch\",A1:A7,0))","18.75");
 f("=XLOOKUP(\"Parcel\",A2:A7,C2:C7)","7.2");f("=XLOOKUP(\"Nope\",A2:A7,C2:C7,\"not found\")","not found");f("=XLOOKUP(\"Nope\",A2:A7,C2:C7)","#N/A");
 f("=XLOOKUP(250,H1:H3,I1:I3,\"\",-1)","Mid");f("=XLOOKUP(250,H1:H3,I1:I3,\"\",1)","High");f("=XLOOKUP(\"S*\",A2:A7,D2:D7,0,2)","10");
 f("=XLOOKUP(\"Qty\",A1:D1,A2:D2)","4");f("=XLOOKUP(\"Ink\",A2:A7,C2:C6)","#VALUE!");
 // Text
 f("=LEFT(\"Bookkeeper\",4)","Book");f("=LEFT(\"Bookkeeper\")","B");f("=RIGHT(\"Bookkeeper\",6)","keeper");f("=LEFT(\"ab\",9)","ab");f("=LEFT(\"ab\",-1)","#VALUE!");
 f("=MID(\"Bookkeeper\",5,4)","keep");f("=MID(\"abc\",5,2)","");f("=MID(\"abc\",0,2)","#VALUE!");
 f("=TRIM(\"  too   many  spaces \")","too many spaces");f("=PROPER(\"mary o'neil-SMITH 2nd\")","Mary O'neil-Smith 2nd");
 f("=CONCAT(\"a\",1,TRUE)","a1TRUE");f("=CONCAT(A2:A4)","PaperInkStamps");f("=CONCATENATE(A2,\" & \",A3)","Paper & Ink");
 f("=FIND(\"k\",\"Bookkeeper\")","4");f("=FIND(\"K\",\"Bookkeeper\")","#VALUE!");f("=FIND(\"e\",\"Bookkeeper\",7)","7");f("=FIND(\"e\",\"Bookkeeper\",8)","9");
 f("=SEARCH(\"K\",\"Bookkeeper\")","4");f("=SEARCH(\"k?e\",\"Bookkeeper\")","4");f("=SEARCH(\"p*r\",\"Bookkeeper\")","8");
 f("=SUBSTITUTE(\"a-b-c\",\"-\",\"+\")","a+b+c");f("=SUBSTITUTE(\"a-b-c\",\"-\",\"+\",2)","a-b+c");f("=SUBSTITUTE(\"aaa\",\"aa\",\"b\")","ba");f("=SUBSTITUTE(\"abc\",\"\",\"x\")","abc");
 f("=REPLACE(\"2026-11\",1,4,\"1999\")","1999-11");f("=REPLACE(\"abc\",2,0,\"XY\")","aXYbc");
 f("=REPT(\"=\",5)","=====");f("=REPT(\"ab\",0)","");f("=REPT(\"x\",300)","#VALUE!");
 f("=EXACT(\"Word\",\"word\")","FALSE");f("=EXACT(\"word\",\"word\")","TRUE");
 f("=VALUE(\"$1,234.50\")","1234.5");f("=VALUE(\"15%\")","0.15");f("=VALUE(\" 42 \")","42");f("=VALUE(\"abc\")","#VALUE!");f("=VALUE(C2)*2","25");
 f("=TEXT(1234.5,\"$#,##0.00\")","$1,234.50");f("=TEXT(-1234.5,\"$#,##0.00\")","-$1,234.50");f("=TEXT(0.256,\"0.0%\")","25.6%");
 f("=TEXT(3.14159,\"0.00\")","3.14");f("=TEXT(1234567,\"#,##0\")","1,234,567");f("=TEXT(7,\"0\")&\" items\"","7 items");f("=TEXT(5,\"0 USD\")","5 USD");
 f("=TEXT(12.5,\"@\")","12.5");f("=TEXT(1,\"hello\")","#VALUE!");
 f("=FIXED(1234.567)","1,234.57");f("=FIXED(1234.567,1,TRUE)","1234.6");f("=FIXED(1234.567,-2)","1,200");
 f("=DOLLAR(1234.567)","$1,234.57");f("=DOLLAR(-0.5,0)","-$1");
 f("=CHAR(65)","A");f("=CHAR(7)","#VALUE!");f("=CODE(\"apple\")","97");f("=CODE(\"\")","#VALUE!");
 // Money (examples from the spreadsheet documentation)
 f("=ROUND(PMT(0.08/12,10,10000),2)","-1037.03");f("=ROUND(PMT(0.08/12,10,10000,0,1),2)","-1030.16");
 f("=ROUND(PMT(0.06/12,18*12,0,50000),2)","-129.08");f("=ROUND(PMT(0.05/12,360,200000),2)","-1073.64");
 f("=PMT(0,10,1000)","-100");f("=PMT(0.1,0,1000)","#NUM!");f("=PMT(0.1,2.5,1000)","#NUM!");
 f("=ROUND(FV(0.06/12,10,-200,-500,1),2)","2581.4");f("=ROUND(FV(0.12/12,12,-1000),2)","12682.5");f("=FV(0,12,-100)","1200");
 f("=ROUND(PV(0.08/12,12*20,500),2)","-59777.15");f("=ROUND(PV(0.1,5,0,1000),2)","-620.92");
 f("=ROUND(NPV(0.1,-10000,3000,4200,6800),2)","1188.44");put("K1","8000");put("K2","9200");put("K3","10000");put("K4","12000");put("K5","14500");
 f("=ROUND(NPV(0.08,K2:K5)-K1,2)","29275.83");
 f("=ROUND(IPMT(0.1/12,1,3*12,8000),2)","-66.67");f("=ROUND(IPMT(0.1,3,3,8000),2)","-292.45");
 f("=ROUND(PPMT(0.1/12,1,2*12,2000),2)","-75.62");f("=ROUND(PPMT(0.08,10,10,200000),2)","-27598.05");
 f("=ROUND(IPMT(0.1,1,3,8000,0,1),2)","0");f("=IPMT(0.1,4,3,8000)","#NUM!");
 f("=ROUND(IPMT(0.1/12,6,36,8000)+PPMT(0.1/12,6,36,8000),6)=ROUND(PMT(0.1/12,36,8000),6)","TRUE");
 // Every function has a name, a syntax line and a group
 for(int i=0;i<book::F_COUNT_FN;++i){CHECK(book::functions[i].name[0]);CHECK(book::fn_help[i].syntax[0]);CHECK(book::fn_help[i].about[0]);CHECK(book::fn_help[i].group<book::FG_COUNT);
  const char* n=book::functions[i].name;const char* sy=book::fn_help[i].syntax;size_t k=0;while(n[k]&&n[k]==sy[k])++k;CHECK(!n[k]&&sy[k]=='(');}
 CHECK(book::F_COUNT_FN==90);
 // Old sheets keep working: the first 19 functions keep their numbers
 CHECK(book::F_LOWER==18&&std::string(book::functions[book::F_SUM].name)=="SUM");
 // Big ranges stay quick and correct: a whole column
 f("=COUNTIF(C:C,\">0\")","#NAME?");                     // whole-column references (C:C) are not supported
 f("=SUMIF(A1:A2048,\"Ink\",C1:C2048)","30");f("=COUNTBLANK(A1:A2048)","2041");
 CHECK(function_failures==0);
 S.clear();
}

// ---- pages (0.17.4) -------------------------------------------------------------------------------------------
static std::string pname(uint32_t p){return std::string(S.pages.name[p],S.pages.len[p]);}
static void pages(){
 using namespace book;
 S.clear();
 CHECK(S.pages.count==1&&pname(0)=="Page1"&&S.cur==0);
 put("A1","100");put("A2","250");
 CHECK(S.add_page(1)==1&&pname(1)=="Page2"&&S.cur==0);                  // a new page does not take you there
 S.set_page(1);CHECK(S.cur==1&&val("A1")=="");                           // each page has its own cells
 put("A1","=Page1!A1*2");CHECK_EQ(val("A1"),"200");
 put("A2","=SUM(page1!A1:A2)");CHECK_EQ(val("A2"),"350");                // any case
 put("A3","=A1+1");CHECK_EQ(val("A3"),"201");                            // unqualified: this page
 put("A4","=Nowhere!A1");CHECK_EQ(val("A4"),"#REF!");
 put("A5","=Page1!");CHECK_EQ(val("A5"),"#ERROR!");
 S.set_page(0);put("A1","5");S.set_page(1);CHECK_EQ(val("A1"),"10");CHECK_EQ(val("A2"),"255");   // changes flow across pages
 // names with spaces need quotes
 CHECK(S.add_page(2,"Rent 2026",9)==2);S.set_page(2);put("B2","1200");S.set_page(1);
 put("B1","='Rent 2026'!B2/12");CHECK_EQ(val("B1"),"100");
 put("B2","=Rent 2026!B2");CHECK(val("B2")[0]=='#');              // unquoted names with spaces do not work
 // a page created later makes a waiting reference work
 put("B3","=Later!A1+1");CHECK_EQ(val("B3"),"#REF!");
 CHECK(S.add_page(3,"Later",5)==3);CHECK_EQ(val("B3"),"1");
 // names: rules and duplicates
 CHECK(S.add_page(4,"page1",5)==-1);CHECK(S.add_page(4," x",2)==-1);CHECK(S.add_page(4,"a!b",3)==-1);CHECK(S.add_page(4,"",0)==-1);
 CHECK(S.page_name_problem("Rent 2026",9,2)==nullptr&&S.page_name_problem("RENT 2026",9,1)!=nullptr);
 { char b[40];CHECK_EQ(std::string(b,write_page_prefix("Q2",2,b)),"Q2!");CHECK_EQ(std::string(b,write_page_prefix("Rent 2026",9,b)),"'Rent 2026'!");
   CHECK_EQ(std::string(b,write_page_prefix("2026",4,b)),"'2026'!");CHECK_EQ(std::string(b,write_page_prefix("a-b",3,b)),"'a-b'!");}
 S.set_page(3);put("A1","=2026!A1");CHECK(val("A1")[0]=='#');
 put("A1","='2026'!A1");CHECK_EQ(val("A1"),"#REF!");
 // renaming rewrites the formulas that use the old name
 CHECK(S.rename_page(2,"Rent",4)==nullptr);S.set_page(1);CHECK_EQ(input("B1"),"=Rent!B2/12");CHECK_EQ(val("B1"),"100");
 CHECK(S.rename_page(0,"Money In",8)==nullptr);CHECK_EQ(input("A1"),"='Money In'!A1*2");CHECK_EQ(input("A2"),"=SUM('Money In'!A1:A2)");CHECK_EQ(val("A2"),"255");
 CHECK(S.rename_page(0,"Rent",4)!=nullptr&&S.rename_page(9,"x",1)!=nullptr);
 put("C1","=\"Rent!A1\"&Rent!B2");CHECK(S.rename_page(2,"Lease",5)==nullptr);CHECK_EQ(input("C1"),"=\"Rent!A1\"&Lease!B2");   // text in quotes is left alone
 // moving pages keeps formulas pointing at the same pages
 CHECK(S.move_page(1,-1));CHECK(pname(0)=="Page2"&&pname(1)=="Money In"&&S.cur==0);
 CHECK_EQ(val("A1"),"10");CHECK_EQ(val("B1"),"100");
 CHECK(!S.move_page(0,-1)&&!S.move_page(3,1));
 CHECK(S.move_page(0,1));CHECK(pname(1)=="Page2"&&S.cur==1);
 // deleting a page turns references to it into #REF!; its cells are freed
 const uint32_t before=S.used_count;
 S.set_page(2);CHECK(pname(2)=="Lease");CHECK(S.delete_page(2));
 CHECK(S.pages.count==3&&pname(2)=="Later"&&S.cur==2);
 S.set_page(1);CHECK_EQ(input("B1"),"=#REF!/12");CHECK_EQ(val("B1"),"#REF!");CHECK_EQ(input("C1"),"=\"Rent!A1\"&#REF!");
 CHECK(S.used_count==before-1);
 S.set_page(0);put("A9","=SUM(Page2!A1:A2)+Later!A1");
 CHECK(S.delete_page(1));CHECK_EQ(input("A9"),"=SUM(#REF!)+Later!A1");
 CHECK(S.delete_page(1));CHECK(S.pages.count==1&&!S.delete_page(0));
 CHECK_EQ(input("A9"),"=SUM(#REF!)+#REF!");
 // the most pages
 S.clear();for(uint32_t k=1;k<max_pages;++k)CHECK(S.add_page(k)==int(k));CHECK(S.add_page(max_pages)==-1);
 CHECK(pname(max_pages-1)=="Page16");
 // cycles across pages
 S.clear();S.add_page(1);put("A1","=Page2!A1");S.set_page(1);put("A1","=Page1!A1");CHECK_EQ(val("A1"),"#CYCLE!");
 // a big range on another page
 S.clear();S.add_page(1);for(int r=1;r<=50;++r){char a[16];snprintf(a,sizeof a,"Z%d",r*40);put(a,"2");}
 S.set_page(1);put("B1","=SUM(Page1!A1:BL2048)");CHECK_EQ(val("B1"),"100");put("B2","=COUNTIF(Page1!Z1:Z2048,2)");CHECK_EQ(val("B2"),"50");
 put("B3","=VLOOKUP(2,Page1!Z1:Z2048,1,FALSE)");CHECK_EQ(val("B3"),"2");
 // editing, clearing, copying and extent work on the current page only
 S.clear();S.add_page(1);put("A1","1");put("B2","2");S.set_page(1);put("A1","x");
 { int lr,lc;S.extent(lr,lc);CHECK(lr==0&&lc==0);}
 S.clear_range(0,0,10,10);CHECK(!S.at(0,0));S.set_page(0);CHECK_EQ(val("A1"),"1");
 put("C1","=A1+B2");CHECK(S.copy_range(0,0,1,2,false));S.set_page(1);CHECK(S.paste(4,0));
 CHECK_EQ(input("C5"),"=A5+B6");CHECK_EQ(val("A5"),"1");S.set_page(0);CHECK_EQ(val("A5"),"");
 // undo goes back to the page it changes
 S.set_page(1);put("D1","7");S.set_page(0);uint32_t a,b,c,d;CHECK(S.undo(a,b,c,d));CHECK(S.cur==1&&val("D1")=="");
 S.set_width(3,200);S.set_page(0);CHECK(S.width[3]==default_width);CHECK(S.undo(a,b,c,d));CHECK(S.cur==1&&S.width[3]==default_width);
 // page changes clear the undo history
 put("D2","1");CHECK(S.can_undo());S.add_page(2);CHECK(!S.can_undo());
 // widths are kept per page
 S.set_page(0);S.set_width(0,300);S.set_page(1);CHECK(S.width[0]==default_width);S.set_page(0);CHECK(S.width[0]==300);
 // charts belong to the page they are on
 S.set_page(1);CHECK(S.add_chart(CHART_BAR,0,0,4,1,0,3)==0&&S.charts[0].page==1);
 { Chart ch=S.charts[0];ch.page=0;ch.w=300;S.change_chart(0,ch);CHECK(S.charts[0].page==1&&S.charts[0].w==300);}
 S.set_page(1);put("A1","3");put("A2","4");{ChartData cd;chart_data(S,S.charts[0],cd);S.set_page(0);ChartData cd2;chart_data(S,S.charts[0],cd2);CHECK(cd.has[0][0]==cd2.has[0][0]&&cd.v[0][0]==cd2.v[0][0]);}
 CHECK(S.move_page(1,-1)&&S.charts[0].page==0);
 CHECK(S.delete_page(0)&&!S.charts[0].used);
 // CSV exports the current page
 S.clear();put("A1","one");S.add_page(1);S.set_page(1);put("A1","two");
 { const uint32_t n=save_csv(S,filebuf,file_buffer);CHECK_EQ(std::string((const char*)filebuf,n),"two\r\n");}
 // files from 0.17.3 and earlier (version 1) still open, as one page
 { std::vector<uint8_t> f={0,'B','O','O','K','K','P','1',64,0};
   for(uint32_t c=0;c<max_cols;++c){f.push_back(c==1?150:default_width);f.push_back(0);}
   const uint8_t cells[]={2,0,0,0,                                                // two cells
    0,0, 0,0, NF_GENERAL,2,AL_AUTO,default_family,0,0,0, 2,0,'4','2',
    0,0, 1,0, NF_GENERAL,2,AL_AUTO,default_family,0,0,0, 5,0,'=','A','1','*','2'};
   f.insert(f.end(),cells,cells+sizeof cells);
   f.push_back(1);const uint8_t ch[]={CHART_LINE,0,0,0,0,0,0,0,0,0,0,3,0,164,1,4,1};f.insert(f.end(),ch,ch+sizeof ch);
   CHECK(!load_bks(S,f.data(),uint32_t(f.size())));
   CHECK(S.pages.count==1&&pname(0)=="Page1"&&S.width[1]==150);CHECK_EQ(val("A1"),"42");CHECK_EQ(val("B1"),"84");
   CHECK(S.charts[0].used&&S.charts[0].type==CHART_LINE&&S.charts[0].page==0&&S.charts[0].w==420);
   // and save as version 2
   const uint32_t n=save_bks(S,filebuf);CHECK(bks_version(filebuf,n)==2);}
 S.clear();
}

// ---- plain text in and out, for the desktop clipboard (0.19.0) ------------------------------------------------
static void clipboard_text(){
 using namespace book;
 S.clear();
 put("A1","Item");put("B1","Cost");put("A2","Paper");put("B2","$12.50");put("A3","Ink");put("B3","=B2*2");put("D3","x");put("A5","last");
 char out[1000];
 auto text=[&](uint32_t r1,uint32_t c1,uint32_t r2,uint32_t c2){const uint32_t n=S.copy_text(r1,c1,r2,c2,out,sizeof out);return std::string(out,n);};
 CHECK_EQ(text(0,0,1,1),"Item\tCost\nPaper\t$12.50\n");
 CHECK_EQ(text(0,0,4,3),"Item\tCost\nPaper\t$12.50\nInk\t25\t\tx\n\nlast\n");    // empty rows stay, trailing gaps go
 CHECK_EQ(text(0,0,max_rows-1,max_cols-1),text(0,0,4,3));                             // whole sheet: only what is used
 CHECK(S.copy_text(0,0,4,3,out,10)==0);                                                // too long for the buffer
 S.clear();CHECK(S.copy_text(0,0,10,10,out,sizeof out)==0);
 // pasting text: lines are rows, tabs are columns, each field read as typed
 uint32_t rows,cols;
 const std::string in="Item\tCost\r\nTea\t$2.50\nTax\t15%\n\t=B2*2\n";
 CHECK(S.paste_text(1,1,in.data(),uint32_t(in.size()),rows,cols));CHECK(rows==4&&cols==2);
 CHECK_EQ(val("B2"),"Item");CHECK_EQ(val("C3"),"$2.50");CHECK_EQ(val("C4"),"15%");CHECK_EQ(input("C4"),"0.15");CHECK_EQ(val("B5"),"");
 CHECK_EQ(input("C5"),"=B2*2");CHECK_EQ(val("C5"),"#VALUE!");
 put("B2","4");CHECK_EQ(val("C5"),"8");
 // one undo step takes the whole paste away
 uint32_t a,b,c,d;CHECK(S.undo(a,b,c,d));CHECK_EQ(val("B2"),"Item");CHECK(S.undo(a,b,c,d));CHECK(!S.at(1,1)&&!S.at(2,2)&&!S.at(4,2));
 // empty fields clear what was there
 put("A1","old");put("B1","old");{const std::string t2="\tnew";CHECK(S.paste_text(0,0,t2.data(),uint32_t(t2.size()),rows,cols));}
 CHECK(!S.at(0,0)&&val("B1")=="new"&&rows==1&&cols==2);
 // too long, off the edge, empty
 { std::string longf(300,'x');CHECK(!S.paste_text(0,0,longf.data(),300,rows,cols));CHECK(input("A1").size()==max_input);}
 { const std::string edge="1\t2\t3";CHECK(!S.paste_text(0,max_cols-2,edge.data(),uint32_t(edge.size()),rows,cols));CHECK(S.at(0,max_cols-1)&&rows==1&&cols==3);}
 CHECK(S.paste_text(0,0,"",0,rows,cols)&&rows==0&&cols==0);
 CHECK(S.paste_text(0,0,"\n\n",2,rows,cols)&&rows==0);
 // what Bookkeeper copies, it pastes back the same
 S.clear();put("A1","1");put("B1","two");put("A2","$3.00");put("C2","=A1+2");
 { const uint32_t n=S.copy_text(0,0,1,2,out,sizeof out);S.set_page(0);CHECK(S.paste_text(5,0,out,n,rows,cols));
   CHECK_EQ(val("A6"),"1");CHECK_EQ(val("B6"),"two");CHECK_EQ(val("A7"),"$3.00");CHECK_EQ(input("C7"),"3");}   // values, not formulas
 S.clear();
}
// 0.19.2: font sizes per cell, rows that grow, and the version 3 file.
static void font_sizes(){
 using namespace book;
 // the size field: 0 is the default 11 pt, so a zeroed format is still 11 pt
 Fmt f=default_fmt;CHECK(size_index(f)==2&&points(f)==11&&f.size==0);
 set_size_index(f,7);CHECK(points(f)==36&&f.size==8&&fmt_valid(f));
 set_size_index(f,2);CHECK(f.size==0&&f==default_fmt);
 set_size_index(f,200);CHECK(points(f)==36);
 Fmt bad=default_fmt;bad.size=9;CHECK(!fmt_valid(bad));
 CHECK(size_for_points(11)==2&&size_for_points(1)==0&&size_for_points(20)==5&&size_for_points(99)==7&&size_for_points(13)==3);
 // row_size: the largest size in the row, on the current page only
 S.clear();CHECK(S.row_size(0)==2);
 S.set_input(3,5,"big",3);S.format_range(3,5,3,5,[](Fmt& x){set_size_index(x,6);});
 S.format_range(3,1,3,1,[](Fmt& x){set_size_index(x,0);});           // a small empty cell in the same row
 CHECK(S.row_size(3)==6&&S.row_size(2)==2&&S.row_size(4)==2);
 S.format_range(3,5,3,5,[](Fmt& x){set_size_index(x,4);});CHECK(S.row_size(3)==4);
 {uint32_t a,b,c,d;CHECK(S.can_undo()&&S.undo(a,b,c,d));}CHECK(S.row_size(3)==6);
 S.add_page(1,"Other",5);S.set_page(1);CHECK(S.row_size(3)==2);S.set_page(0);CHECK(S.row_size(3)==6);
 // files: a sized cell makes a version 3 file; none gives version 2, which older Bookkeepers read
 uint32_t n=save_bks(S,filebuf);CHECK(bks_version(filebuf,n)==3);
 const std::string want=sheet_state(S);book::Sheet* T=new book::Sheet;
 CHECK(!load_bks(*T,filebuf,n));CHECK_EQ(sheet_state(*T),want);CHECK(T->row_size(3)==6);
 S.clear();S.set_input(0,0,"plain",5);S.format_range(0,0,0,0,[](Fmt& x){x.flags=FL_BOLD;});
 n=save_bks(S,filebuf);CHECK(bks_version(filebuf,n)==2);CHECK(!load_bks(*T,filebuf,n));CHECK_EQ(sheet_state(*T),sheet_state(S));
 // a version 3 file with a size byte out of range is damaged
 S.format_range(0,0,0,0,[](Fmt& x){set_size_index(x,5);});n=save_bks(S,filebuf);CHECK(bks_version(filebuf,n)==3);
 bool found=false;for(uint32_t i=0;i+1<n;++i)if(filebuf[i]==6&&filebuf[i+1]==5&&!found){filebuf[i]=9;found=true;CHECK(load_bks(*T,filebuf,n)!=nullptr);filebuf[i]=6;}
 CHECK(found);CHECK(!load_bks(*T,filebuf,n));CHECK(points(T->fmt_at(0,0))==18);
 // copy and paste keep the size
 CHECK(S.copy_range(0,0,0,0,false));CHECK(S.paste(7,3));CHECK(points(S.fmt_at(7,3))==18&&S.row_size(7)==5);
 delete T;
}

// ---- inserting, deleting and sorting (0.28.5) -------------------------------------------
static void bands(){
 using namespace book;
 char out[300];bool ch=false;PageNames pn{};pn.count=2;pn.name[0][0]='P';pn.len[0]=1;pn.name[1][0]='Q';pn.len[1]=1;
 auto rw=[&](const char* f,uint8_t home,uint8_t target,bool rows,int at,int delta){const uint32_t l=rewrite_band(f,uint32_t(strlen(f)),home,pn,target,rows,at,delta,out,ch);return std::string(out,l);};
 CHECK_EQ(rw("A5+A1",0,0,true,2,1),"A6+A1");                 // insert one row at row 3 (index 2)
 CHECK_EQ(rw("SUM(A1:A5)",0,0,true,2,2),"SUM(A1:A7)");       // inserting inside a range stretches it
 CHECK_EQ(rw("SUM(A3:A5)",0,0,true,2,1),"SUM(A4:A6)");       // inserting at its top moves it
 CHECK_EQ(rw("$B$4",0,0,true,0,1),"$B$5");                   // absolute references move too
 CHECK_EQ(rw("a5",0,0,true,9,1),"a5");CHECK(!ch);            // untouched stays as typed
 CHECK_EQ(rw("A3+A4",0,0,true,2,-1),"#REF!+A3");             // delete row 3: reference lost, the next moves up
 CHECK_EQ(rw("SUM(A1:A5)",0,0,true,1,-2),"SUM(A1:A3)");      // deleting inside a range trims it
 CHECK_EQ(rw("SUM(A2:A3)",0,0,true,1,-2),"SUM(#REF!)");      // a range deleted completely
 CHECK_EQ(rw("C1+D1",0,0,false,2,1),"D1+E1");                // columns
 CHECK_EQ(rw("Q!A5+A5",0,0,true,2,1),"Q!A5+A6");             // another page's cells do not move
 CHECK_EQ(rw("Q!A5+A5",0,1,true,2,1),"Q!A6+A5");
 CHECK_EQ(rw("\"A5\"&A5",0,0,true,2,1),"\"A5\"&A6");         // text stays
 CHECK_EQ(rw("A2048",0,0,true,0,1),"#REF!");                 // pushed off the sheet
 // rows
 S.clear();put("A1","1");put("A2","2");put("A3","3");put("A4","=SUM(A1:A3)");put("B3","=A3*2");
 CHECK(S.change_band(true,1,1,true)==Sheet::BAND_OK);       // insert a row before row 2
 CHECK_EQ(input("A1"),"1");CHECK_EQ(input("A2"),"");CHECK_EQ(input("A3"),"2");CHECK_EQ(input("A4"),"3");
 CHECK_EQ(input("A5"),"=SUM(A1:A4)");CHECK_EQ(val("A5"),"6");CHECK_EQ(input("B4"),"=A4*2");CHECK_EQ(val("B4"),"6");
 { uint32_t r1,c1,r2,c2;CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(input("A2"),"2");CHECK_EQ(input("A4"),"=SUM(A1:A3)");CHECK_EQ(input("B3"),"=A3*2");CHECK_EQ(input("B4"),"");CHECK_EQ(val("A4"),"6");CHECK(!S.at(4,0)); }
 CHECK(S.change_band(true,1,1,false)==Sheet::BAND_OK);      // delete row 2
 CHECK_EQ(input("A1"),"1");CHECK_EQ(input("A2"),"3");CHECK_EQ(input("A3"),"=SUM(A1:A2)");CHECK_EQ(val("A3"),"4");CHECK_EQ(input("B2"),"=A2*2");
 { uint32_t r1,c1,r2,c2;CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(input("A2"),"2");CHECK_EQ(input("A3"),"3");CHECK_EQ(input("A4"),"=SUM(A1:A3)"); }
 put("B1","=A3*2");
 CHECK(S.change_band(true,2,1,false)==Sheet::BAND_OK);      // delete the row a formula points at
 CHECK_EQ(input("B1"),"=#REF!*2");CHECK_EQ(val("B1"),"#REF!");
 // columns, widths and formats
 S.clear();put("A1","1");put("B1","2");put("C1","=A1+B1");S.set_width(2,150);
 { Fmt f=default_fmt;f.flags=1;S.begin();S.remember_cell(0,1);S.raw_set(0,1,"2",1,f);S.end(); }
 CHECK(S.change_band(false,1,2,true)==Sheet::BAND_OK);      // two columns before B
 CHECK_EQ(input("A1"),"1");CHECK_EQ(input("B1"),"");CHECK_EQ(input("D1"),"2");CHECK_EQ(input("E1"),"=A1+D1");CHECK_EQ(val("E1"),"3");
 CHECK(S.fmt_at(0,3).flags==1&&S.width[4]==150&&S.width[2]==default_width);
 { uint32_t r1,c1,r2,c2;CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(input("B1"),"2");CHECK_EQ(input("C1"),"=A1+B1");CHECK(S.width[2]==150&&S.width[4]==default_width);CHECK(S.fmt_at(0,1).flags==1); }
 CHECK(S.change_band(false,0,1,false)==Sheet::BAND_OK);     // delete column A
 CHECK_EQ(input("A1"),"2");CHECK_EQ(input("B1"),"=#REF!+A1");CHECK(S.width[1]==150);
 // a formula on another page that points here follows the move
 S.clear();put("A1","5");put("A2","6");
 { const int p=S.add_page(1);CHECK(p==1);S.set_page(1);put("A1","=Page1!A2+Page1!A1");S.set_page(0); }
 CHECK(S.change_band(true,0,1,true)==Sheet::BAND_OK);
 { S.set_page(1);CHECK_EQ(input("A1"),"=Page1!A3+Page1!A2");CHECK_EQ(val("A1"),"11");S.set_page(0); }
 // a chart follows its data
 S.clear();put("A1","1");put("A2","2");put("A3","3");
 { const int c=S.add_chart(CHART_BAR,0,0,2,0,5,3);CHECK(c>=0);
   CHECK(S.change_band(true,1,1,true)==Sheet::BAND_OK);CHECK(S.charts[c].r1==0&&S.charts[c].r2==3&&S.charts[c].row==6);
   uint32_t r1,c1,r2,c2;CHECK(S.undo(r1,c1,r2,c2));CHECK(S.charts[c].r2==2&&S.charts[c].row==5); }
 // refusals
 S.clear();put("A2048","x");CHECK(S.change_band(true,0,1,true)==Sheet::BAND_OFF_SHEET);CHECK_EQ(input("A2048"),"x");
 CHECK(S.change_band(true,5000,1,true)==Sheet::BAND_BAD&&S.change_band(true,0,0,true)==Sheet::BAND_BAD);
 // a big sheet still undoes completely
 S.clear();for(uint32_t r=0;r<500;++r){char b[40];snprintf(b,sizeof b,"A%u",r+1);char v[40];snprintf(v,sizeof v,"%u",r);put(b,v);snprintf(b,sizeof b,"B%u",r+1);snprintf(v,sizeof v,"=A%u*2",r+1);put(b,v);}
 CHECK(S.change_band(true,10,3,true)==Sheet::BAND_OK);CHECK_EQ(val("B503"),"998");CHECK_EQ(input("B503"),"=A503*2");
 { uint32_t r1,c1,r2,c2;CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(val("B500"),"998");CHECK_EQ(input("B500"),"=A500*2");CHECK(!S.at(502,0)); }
}
static void sorting(){
 using namespace book;
 S.clear();
 const char* names[]={"pear","Apple","fig","banana","apple"};const char* qty[]={"3","10","2","","7"};
 put("A1","Fruit");put("B1","Qty");
 for(int i=0;i<5;++i){char a[24],b[24];snprintf(a,24,"A%d",i+2);snprintf(b,24,"B%d",i+2);put(a,names[i]);if(qty[i][0])put(b,qty[i]);}
 put("C2","=B2*2");put("C3","=B3*2");
 CHECK(S.sort_rows(1,0,5,2,0,true)==Sheet::BAND_OK);                // by name, header row left alone
 CHECK_EQ(input("A1"),"Fruit");CHECK_EQ(input("A2"),"Apple");CHECK_EQ(input("A3"),"apple");CHECK_EQ(input("A4"),"banana");CHECK_EQ(input("A5"),"fig");CHECK_EQ(input("A6"),"pear");
 CHECK_EQ(input("B2"),"10");CHECK_EQ(input("B3"),"7");CHECK_EQ(input("B4"),"");CHECK_EQ(input("B6"),"3");   // rows stayed together
 CHECK_EQ(input("C6"),"=B6*2");CHECK_EQ(val("C6"),"6");CHECK_EQ(input("C2"),"=B2*2");CHECK_EQ(val("C2"),"20");                           // pear's formula moved with it
 { uint32_t r1,c1,r2,c2;CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(input("A2"),"pear");CHECK_EQ(input("C2"),"=B2*2");CHECK_EQ(input("C3"),"=B3*2");CHECK_EQ(input("C6"),""); }
 CHECK(S.sort_rows(1,0,5,2,1,true)==Sheet::BAND_OK);                // by quantity: numbers ascending, empty last
 CHECK_EQ(input("B2"),"2");CHECK_EQ(input("B3"),"3");CHECK_EQ(input("B4"),"7");CHECK_EQ(input("B5"),"10");CHECK_EQ(input("B6"),"");
 CHECK(S.sort_rows(1,0,5,2,1,false)==Sheet::BAND_OK);               // descending: empty still last
 CHECK_EQ(input("B2"),"10");CHECK_EQ(input("B3"),"7");CHECK_EQ(input("B4"),"3");CHECK_EQ(input("B5"),"2");CHECK_EQ(input("B6"),"");
 CHECK(S.sort_rows(1,0,5,2,1,false)==Sheet::BAND_NOOP);             // already in order: nothing happens
 { const uint32_t before=S.urec_count;CHECK(S.sort_rows(1,0,5,2,1,false)==Sheet::BAND_NOOP&&S.urec_count==before); }
 // stable: equal keys keep their order
 S.clear();put("A1","b");put("B1","1");put("A2","a");put("B2","2");put("A3","b");put("B3","3");put("A4","a");put("B4","4");
 CHECK(S.sort_rows(0,0,3,1,0,true)==Sheet::BAND_OK);
 CHECK_EQ(input("B1"),"2");CHECK_EQ(input("B2"),"4");CHECK_EQ(input("B3"),"1");CHECK_EQ(input("B4"),"3");
 // formats move with the cells
 S.clear();put("A1","2");put("A2","1");{Fmt f=default_fmt;f.flags=1;S.begin();S.remember_cell(0,0);S.raw_set(0,0,"2",1,f);S.end();}
 CHECK(S.sort_rows(0,0,1,0,0,true)==Sheet::BAND_OK);CHECK_EQ(input("A1"),"1");CHECK_EQ(input("A2"),"2");CHECK(S.fmt_at(1,0).flags==1&&S.fmt_at(0,0).flags==0);
 S.clear();put("A1","Name");put("B1","Qty");put("A2","x");put("B2","5");put("A3","y");put("B3","2");
 CHECK(S.sort_has_header(0,0,2,1)&&!S.sort_has_header(1,0,2,1)&&!S.sort_has_header(0,0,0,1));
 S.clear();put("A1","3");put("A2","1");CHECK(!S.sort_has_header(0,0,1,0));
 S.clear();put("A1","h");put("B1","i");put("A2","1");put("B3","2");put("A5","9");put("D2","z");
 { uint32_t a,b,c,d;CHECK(S.current_region(1,0,a,b,c,d)&&a==0&&b==0&&c==2&&d==1);CHECK(S.current_region(4,0,a,b,c,d)&&a==4&&c==4&&b==0&&d==0);CHECK(!S.current_region(3,0,a,b,c,d));CHECK(!S.current_region(9,9,a,b,c,d)); }
 CHECK(S.sort_rows(0,0,0,0,0,true)==Sheet::BAND_NOOP&&S.sort_rows(5,0,3,0,0,true)==Sheet::BAND_BAD);
}

// ---- redo, find and replace (0.28.5) ---------------------------------------------------------
static void redo_and_find(){
 using namespace book;
 uint32_t r1,c1,r2,c2;
 // redo basics
 S.clear();CHECK(!S.can_redo());put("A1","1");put("A1","2");put("B1","x");
 CHECK(S.undo(r1,c1,r2,c2)&&!input("B1").size()&&S.can_redo());
 CHECK(S.redo(r1,c1,r2,c2)&&input("B1")=="x"&&!S.can_redo()&&r1==0&&c1==1);
 CHECK(S.undo(r1,c1,r2,c2)&&S.undo(r1,c1,r2,c2));CHECK_EQ(input("A1"),"1");
 CHECK(S.redo(r1,c1,r2,c2)&&input("A1")=="2");CHECK(S.redo(r1,c1,r2,c2)&&input("B1")=="x");CHECK(!S.redo(r1,c1,r2,c2));
 CHECK(S.undo(r1,c1,r2,c2)&&S.undo(r1,c1,r2,c2)&&S.undo(r1,c1,r2,c2)&&input("A1")=="");   // all the way back
 CHECK(S.redo(r1,c1,r2,c2)&&S.redo(r1,c1,r2,c2)&&S.redo(r1,c1,r2,c2)&&input("A1")=="2"&&input("B1")=="x");
 // a new edit ends the redo history
 CHECK(S.undo(r1,c1,r2,c2)&&S.can_redo());put("C1","new");CHECK(!S.can_redo()&&!S.redo(r1,c1,r2,c2));
 // redo, then undo again, then redo again: always the same
 S.clear();put("A1","a");put("A2","b");
 for(int k=0;k<3;++k){CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(input("A2"),"");CHECK(S.redo(r1,c1,r2,c2));CHECK_EQ(input("A2"),"b");}
 // one step that touched many cells, and a formula that depends on them
 S.clear();put("A1","1");put("A2","2");put("A3","3");put("B1","=SUM(A1:A3)");
 CHECK(S.change_band(true,1,1,true)==Sheet::BAND_OK);CHECK_EQ(input("B1"),"=SUM(A1:A4)");
 CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(input("B1"),"=SUM(A1:A3)");CHECK_EQ(input("A3"),"3");
 CHECK(S.redo(r1,c1,r2,c2));CHECK_EQ(input("B1"),"=SUM(A1:A4)");CHECK_EQ(input("A4"),"3");CHECK_EQ(input("A2"),"");CHECK_EQ(val("B1"),"6");
 CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(input("A3"),"3");CHECK_EQ(val("B1"),"6");
 // a sort
 S.clear();put("A1","b");put("A2","a");put("A3","c");CHECK(S.sort_rows(0,0,2,0,0,true)==Sheet::BAND_OK);
 CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(input("A1"),"b");CHECK(S.redo(r1,c1,r2,c2));CHECK_EQ(input("A1"),"a");CHECK_EQ(input("A3"),"c");
 // widths and charts
 S.clear();put("A1","1");put("A2","2");S.set_width(0,200);CHECK(S.undo(r1,c1,r2,c2)&&S.width[0]==default_width);CHECK(S.redo(r1,c1,r2,c2)&&S.width[0]==200);
 { const int ch=S.add_chart(CHART_BAR,0,0,1,0,4,3);CHECK(ch>=0);CHECK(S.undo(r1,c1,r2,c2)&&!S.charts[ch].used);CHECK(S.redo(r1,c1,r2,c2)&&S.charts[ch].used&&S.charts[ch].r2==1);
   CHECK(S.undo(r1,c1,r2,c2)&&!S.charts[ch].used&&S.can_undo()); }
 // a page change forgets both
 S.clear();put("A1","x");CHECK(S.undo(r1,c1,r2,c2)&&S.can_redo());CHECK(S.add_page(1)>=0);CHECK(!S.can_redo()&&!S.can_undo());
 // paste is one step
 S.clear();put("A1","1");put("B1","2");CHECK(S.copy_range(0,0,0,1,false)&&S.paste(3,0));CHECK_EQ(input("B4"),"2");
 CHECK(S.undo(r1,c1,r2,c2)&&input("A4")==""&&S.redo(r1,c1,r2,c2)&&input("A4")=="1"&&input("B4")=="2");
 // many undo/redo cycles on a big sheet keep everything
 S.clear();for(uint32_t r=0;r<300;++r){char b[24],v[24];snprintf(b,sizeof b,"A%u",r+1);snprintf(v,sizeof v,"%u",r*7);put(b,v);}
 for(int k=0;k<250;++k){CHECK(S.undo(r1,c1,r2,c2));}
 CHECK_EQ(input("A50"),"343");CHECK_EQ(input("A51"),"");
 for(int k=0;k<250;++k){CHECK(S.redo(r1,c1,r2,c2));}
 CHECK_EQ(input("A300"),"2093");CHECK(!S.can_redo());

 // ---- find ----
 S.clear();put("A1","Apple pie");put("B1","apple");put("C2","=A1&\"!\"");put("A3","1250");S.set_input(2,1,"7",1);
 { Fmt f=default_fmt;f.num=NF_CURRENCY;S.begin();S.remember_cell(2,0);S.raw_set(2,0,"1250",4,f);S.end(); }
 bool w;uint32_t r,c;
 CHECK(Sheet::find_text("Hello World",11,"world",5,0,false)==6&&Sheet::find_text("Hello World",11,"world",5,0,true)==-1&&Sheet::find_text("aaa",3,"aa",2,1,false)==1&&Sheet::find_text("abc",3,"",0,0,false)==-1);
 CHECK(S.find_cell("apple",5,false,-1,-1,true,r,c,w)&&r==0&&c==0&&!w);                 // from the very start
 CHECK(S.find_cell("apple",5,false,0,0,true,r,c,w)&&r==0&&c==1&&!w);                   // next is B1
 CHECK(S.find_cell("apple",5,false,0,1,true,r,c,w)&&r==1&&c==2&&!w);                   // a formula whose result shows "Apple pie!"
 CHECK(S.find_cell("apple",5,false,1,2,true,r,c,w)&&r==0&&c==0&&w);                    // wraps to the top
 CHECK(S.find_cell("apple",5,false,0,0,false,r,c,w)&&r==1&&c==2&&w);                   // backwards from the first: wraps to the last
 CHECK(S.find_cell("apple",5,false,1,2,false,r,c,w)&&r==0&&c==1&&!w);
 CHECK(S.find_cell("apple",5,true,-1,-1,true,r,c,w)&&r==0&&c==1);                      // match case: only "apple"
 CHECK(S.find_cell("1,250",5,false,-1,-1,true,r,c,w)&&r==2&&c==0);                     // what the cell shows (currency)
 CHECK(S.find_cell("1250",4,false,-1,-1,true,r,c,w)&&r==2&&c==0);                      // what was typed
 CHECK(!S.find_cell("zebra",5,false,0,0,true,r,c,w)&&!w&&!S.find_cell("",0,false,0,0,true,r,c,w));
 CHECK(S.find_cell("pie",3,false,0,0,true,r,c,w)&&r==1&&c==2&&!w);
 CHECK(S.find_cell("pie",3,false,1,2,true,r,c,w)&&r==0&&c==0&&w);                      // the only other match is A1: wrapped
 CHECK(S.find_cell("Apple pie!",10,false,-1,-1,true,r,c,w)&&r==1&&c==2);
 CHECK(S.count_matching_cells("apple",5,false)==3&&S.count_matching_cells("apple",5,true)==1&&S.count_matching_cells("",0,false)==0);
 CHECK(S.find_cell("pie",3,false,0,0,true,r,c,w)&&r==1);S.set_page(0);
 // a match on another page is not found here
 { CHECK(S.add_page(1)>=0);S.set_page(1);put("A1","zebra");CHECK(S.find_cell("zebra",5,false,-1,-1,true,r,c,w));S.set_page(0);CHECK(!S.find_cell("zebra",5,false,-1,-1,true,r,c,w)); }

 // ---- replace ----
 S.clear();put("A1","cat and cat");put("B1","Concatenate");put("A2","dog");put("A3","=\"cat\"&\"s\"");put("A4","cats");
 CHECK(S.replace_in_cell(0,0,"cat",3,"fish",4,false)==1&&input("A1")=="fish and fish");
 CHECK(S.undo(r1,c1,r2,c2)&&input("A1")=="cat and cat");CHECK(S.redo(r1,c1,r2,c2)&&input("A1")=="fish and fish");CHECK(S.undo(r1,c1,r2,c2));
 CHECK(S.replace_in_cell(1,0,"cat",3,"x",1,false)==0&&S.replace_in_cell(5,5,"cat",3,"x",1,false)==0);
 { uint32_t sk;
   const uint32_t n=S.replace_all("cat",3,"fish",4,false,0,0,max_rows-1,max_cols-1,sk);
   CHECK(n==4&&sk==0);CHECK_EQ(input("A1"),"fish and fish");CHECK_EQ(input("B1"),"Confishenate");CHECK_EQ(input("A3"),"=\"fish\"&\"s\"");CHECK_EQ(input("A4"),"fishs");CHECK_EQ(val("A3"),"fishs");
   CHECK(S.undo(r1,c1,r2,c2));CHECK_EQ(input("A1"),"cat and cat");CHECK_EQ(input("B1"),"Concatenate");CHECK_EQ(input("A3"),"=\"cat\"&\"s\"");CHECK_EQ(input("A4"),"cats");CHECK_EQ(val("A3"),"cats");   // one step
   CHECK(S.redo(r1,c1,r2,c2));CHECK_EQ(input("A4"),"fishs");CHECK(S.undo(r1,c1,r2,c2));
   // only inside a block
   CHECK(S.replace_all("cat",3,"X",1,false,0,0,0,0,sk)==1&&input("A1")=="X and X"&&input("B1")=="Concatenate");CHECK(S.undo(r1,c1,r2,c2));
   // match case
   CHECK(S.replace_all("CAT",3,"X",1,true,0,0,max_rows-1,max_cols-1,sk)==0&&S.replace_all("CAT",3,"X",1,false,0,0,max_rows-1,max_cols-1,sk)==4);CHECK(S.undo(r1,c1,r2,c2));
   // replace with nothing, and a cell that becomes empty
   put("A5","cat");CHECK(S.replace_all("cat",3,"",0,false,4,0,4,0,sk)==1&&!S.at(4,0));CHECK(S.undo(r1,c1,r2,c2)&&input("A5")=="cat");
   // too long for a cell: skipped, not damaged
   std::string big(200,'z');put("A6","cat cat");
   CHECK(S.replace_all("cat",3,big.c_str(),200,false,5,0,5,0,sk)==0&&sk==1&&input("A6")=="cat cat");
   CHECK(S.replace_in_cell(5,0,"cat",3,big.c_str(),200,false)==2&&input("A6")=="cat cat");
   // typing a number in place of text makes a number
   put("A7","abc");CHECK(S.replace_all("abc",3,"42",2,false,6,0,6,0,sk)==1&&val("A7")=="42");
   // formats stay
   { Fmt f=default_fmt;f.flags=1;S.begin();S.remember_cell(7,0);S.raw_set(7,0,"hello",5,f);S.end(); }
   CHECK(S.replace_all("hello",5,"bye",3,false,7,0,7,0,sk)==1&&S.fmt_at(7,0).flags==1&&input("A8")=="bye");
 }
}

int main(){
 number_basics();
 number_vectors();
 names_and_refs();
 formulas();
 recognised_input();
 recalculation();
 copy_paste_fill();
 undo_rules();
 limits();
 native_files();
 csv_files();
 charts();
 more_functions();
 pages();
 clipboard_text();
 font_sizes();
 bands();
 sorting();
 redo_and_find();
 printf("Bookkeeper core tests passed: %u checks\n",checks);
}
