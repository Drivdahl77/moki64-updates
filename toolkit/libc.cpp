// The MOKI 64 toolkit: the ordinary C functions (string.h, stdlib.h, stdio.h, math.h), our own work. tests/toolkit_libc.cpp compares them with Linux'.
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include <stdint.h>
#include "moki.h"
extern "C" {
// ---- string.h ----
void* memcpy(void* d,const void* s,size_t n){void* r=d;__asm__ volatile("rep movsb":"+D"(d),"+S"(s),"+c"(n)::"memory");return r;}
void* memmove(void* d,const void* s,size_t n){
 if(uintptr_t(d)-uintptr_t(s)>=n)return memcpy(d,s,n);
 unsigned char* a=static_cast<unsigned char*>(d)+n-1;const unsigned char* b=static_cast<const unsigned char*>(s)+n-1;__asm__ volatile("std;rep movsb;cld":"+D"(a),"+S"(b),"+c"(n)::"memory","cc");return d;}
void* memset(void* d,int v,size_t n){void* r=d;__asm__ volatile("rep stosb":"+D"(d),"+c"(n):"a"(v):"memory");return r;}
int memcmp(const void* a,const void* b,size_t n){const unsigned char *x=static_cast<const unsigned char*>(a),*y=static_cast<const unsigned char*>(b);for(;n;--n,++x,++y)if(*x!=*y)return *x<*y?-1:1;return 0;}
void* memchr(const void* s,int c,size_t n){const unsigned char* x=static_cast<const unsigned char*>(s);for(;n;--n,++x)if(*x==static_cast<unsigned char>(c))return const_cast<unsigned char*>(x);return nullptr;}
size_t strlen(const char* s){const char* p=s;while(*p)++p;return size_t(p-s);}
size_t strnlen(const char* s,size_t n){size_t k=0;while(k<n&&s[k])++k;return k;}
char* strcpy(char* d,const char* s){char* r=d;while((*d++=*s++)){}return r;}
char* strncpy(char* d,const char* s,size_t n){size_t i=0;for(;i<n&&s[i];++i)d[i]=s[i];for(;i<n;++i)d[i]=0;return d;}
char* strcat(char* d,const char* s){strcpy(d+strlen(d),s);return d;}
char* strncat(char* d,const char* s,size_t n){char* e=d+strlen(d);while(n--&&*s)*e++=*s++;*e=0;return d;}
size_t strlcpy(char* d,const char* s,size_t cap){size_t n=strlen(s);if(cap){const size_t k=n<cap?n:cap-1;memcpy(d,s,k);d[k]=0;}return n;}
size_t strlcat(char* d,const char* s,size_t cap){const size_t k=strnlen(d,cap);return k==cap?cap+strlen(s):k+strlcpy(d+k,s,cap-k);}
int strcmp(const char* a,const char* b){while(*a&&*a==*b){++a;++b;}return int(static_cast<unsigned char>(*a))-int(static_cast<unsigned char>(*b));}
int strncmp(const char* a,const char* b,size_t n){for(;n;--n,++a,++b){if(*a!=*b)return int(static_cast<unsigned char>(*a))-int(static_cast<unsigned char>(*b));if(!*a)break;}return 0;}
int strcasecmp(const char* a,const char* b){while(*a&&tolower(*a)==tolower(*b)){++a;++b;}return tolower(static_cast<unsigned char>(*a))-tolower(static_cast<unsigned char>(*b));}
int strncasecmp(const char* a,const char* b,size_t n){for(;n;--n,++a,++b){const int x=tolower(static_cast<unsigned char>(*a)),y=tolower(static_cast<unsigned char>(*b));if(x!=y)return x-y;if(!x)break;}return 0;}
char* strchr(const char* s,int c){for(;;++s){if(*s==char(c))return const_cast<char*>(s);if(!*s)return nullptr;}}
char* strrchr(const char* s,int c){const char* r=nullptr;for(;;++s){if(*s==char(c))r=s;if(!*s)return const_cast<char*>(r);}}
char* strstr(const char* s,const char* w){const size_t n=strlen(w);if(!n)return const_cast<char*>(s);for(;*s;++s)if(*s==*w&&!strncmp(s,w,n))return const_cast<char*>(s);return nullptr;}
size_t strspn(const char* s,const char* a){size_t n=0;while(s[n]&&strchr(a,s[n]))++n;return n;}
size_t strcspn(const char* s,const char* a){size_t n=0;while(s[n]&&!strchr(a,s[n]))++n;return n;}
char* strtok(char* s,const char* sep){static char* next;if(!s)s=next;if(!s)return nullptr;s+=strspn(s,sep);if(!*s){next=nullptr;return nullptr;}char* e=s+strcspn(s,sep);if(*e){*e=0;next=e+1;}else next=nullptr;return s;}
char* strdup(const char* s){const size_t n=strlen(s)+1;char* d=static_cast<char*>(malloc(n));if(d)memcpy(d,s,n);return d;}

// ---- memory: 48 MB that only become real when they are used. Pieces lie one after the other, each with a head of 16 bytes: its size, and whether it is in use ----
struct Piece{size_t size;size_t used;};                                  // size: with the head, a multiple of 16
constexpr size_t arena_size=48u<<20;
alignas(16) static unsigned char arena[arena_size];static size_t arena_end,look_from;
static Piece* piece(size_t at){return reinterpret_cast<Piece*>(arena+at);}
void* malloc(size_t n){
 if(n>arena_size-64)return nullptr;const size_t need=((n?n:1)+15&~size_t(15))+16;
 for(size_t at=look_from;at<arena_end;){
  Piece* p=piece(at);
  if(!p->used){
   while(at+p->size<arena_end&&!piece(at+p->size)->used)p->size+=piece(at+p->size)->size;                 // join free neighbors
   if(at+p->size==arena_end){arena_end=at;if(look_from>arena_end)look_from=arena_end;break;}
   if(p->size>=need){
    if(p->size-need>=32){Piece* q=piece(at+need);q->size=p->size-need;q->used=0;p->size=need;}
    p->used=1;if(at==look_from)look_from=at+p->size;return p+1;}}
  else if(at==look_from)look_from=at+p->size;
  at+=p->size;}
 if(arena_size-arena_end<need)return nullptr;
 Piece* p=piece(arena_end);p->size=need;p->used=1;arena_end+=need;return p+1;}
void free(void* v){if(!v)return;Piece* p=static_cast<Piece*>(v)-1;const size_t at=size_t(reinterpret_cast<unsigned char*>(p)-arena);if(at>=arena_end||p->used!=1){mk_log("free: that was not from malloc, or it was given back before");return;}p->used=0;if(at<look_from)look_from=at;}
void* calloc(size_t a,size_t b){if(b&&a>arena_size/b)return nullptr;void* p=malloc(a*b);if(p)memset(p,0,a*b);return p;}
void* realloc(void* v,size_t n){
 if(!v)return malloc(n);if(!n){free(v);return nullptr;}Piece* p=static_cast<Piece*>(v)-1;if(p->size-16>=n)return v;
 void* q=malloc(n);if(!q)return nullptr;memcpy(q,v,p->size-16);free(v);return q;}

// ---- numbers ----
int abs(int v){return v<0?-v:v;}
long labs(long v){return v<0?-v:v;}
static unsigned long digits(const char* s,char** end,int base,bool& neg,bool& over){
 const char* p=s;while(isspace(static_cast<unsigned char>(*p)))++p;neg=false;over=false;if(*p=='-'||*p=='+')neg=*p++=='-';
 if((base==0||base==16)&&p[0]=='0'&&(p[1]|32)=='x'&&isxdigit(p[2])){p+=2;base=16;}else if(!base)base=*p=='0'?8:10;
 unsigned long v=0;bool any=false;
 for(;;++p){const int c=*p;int d;if(isdigit(c))d=c-'0';else if(isalpha(c))d=(c|32)-'a'+10;else break;if(d>=base)break;any=true;if(v>(~0ul-unsigned(d))/unsigned(base))over=true;else v=v*unsigned(base)+unsigned(d);}
 if(end)*end=const_cast<char*>(any?p:s);return v;}
long strtol(const char* s,char** e,int base){bool n,o;const unsigned long v=digits(s,e,base,n,o);const unsigned long top=~0ul>>1;if(n)return o||v>top+1?-long(top)-1:long(0-v);return o||v>top?long(top):long(v);}
unsigned long strtoul(const char* s,char** e,int base){bool n,o;const unsigned long v=digits(s,e,base,n,o);return o?~0ul:n?0-v:v;}
int atoi(const char* s){return int(strtol(s,nullptr,10));}
long atol(const char* s){return strtol(s,nullptr,10);}
static long double ten(int e){long double r=1,b=10;for(unsigned n=unsigned(e<0?-e:e);n;n>>=1,b*=b)if(n&1)r*=b;return r;}
long double strtold(const char* s,char** end){
 const char* p=s;while(isspace(static_cast<unsigned char>(*p)))++p;bool neg=false;if(*p=='-'||*p=='+')neg=*p++=='-';
 unsigned long m=0;int e=0;bool any=false,dot=false;
 for(;;++p){if(*p=='.'&&!dot){dot=true;continue;}if(!isdigit(*p))break;any=true;if(m<1000000000000000000ul){m=m*10+unsigned(*p-'0');if(dot)--e;}else if(!dot)++e;}
 if(!any){if(end)*end=const_cast<char*>(s);return 0;}
 if((*p|32)=='e'){const char* q=p+1;bool en=false;if(*q=='-'||*q=='+')en=*q++=='-';if(isdigit(*q)){int x=0;while(isdigit(*q)){if(x<10000)x=x*10+*q-'0';++q;}e+=en?-x:x;p=q;}}
 if(end)*end=const_cast<char*>(p);
 long double v=static_cast<long double>(m);if(m){if(e<-4900)v=0;else if(e<0)v/=ten(e);else v*=ten(e>4900?4900:e);}
 return neg?-v:v;}
double strtod(const char* s,char** end){return double(strtold(s,end));}
float strtof(const char* s,char** end){return float(strtold(s,end));}
double atof(const char* s){return strtod(s,nullptr);}
static void swap_bytes(unsigned char* a,unsigned char* b,size_t n){while(n--){const unsigned char t=*a;*a++=*b;*b++=t;}}
void qsort(void* base,size_t n,size_t size,int(*cmp)(const void*,const void*)){                        // heap sort: never slow, needs no room
 unsigned char* a=static_cast<unsigned char*>(base);if(n<2||!size)return;
 const auto sink=[&](size_t i,size_t end){for(;;){size_t c=2*i+1;if(c>=end)return;if(c+1<end&&cmp(a+c*size,a+(c+1)*size)<0)++c;if(cmp(a+i*size,a+c*size)>=0)return;swap_bytes(a+i*size,a+c*size,size);i=c;}};
 for(size_t i=n/2;i-->0;)sink(i,n);for(size_t e=n;e-->1;){swap_bytes(a,a+e*size,size);sink(0,e);}}
void* bsearch(const void* k,const void* base,size_t n,size_t size,int(*cmp)(const void*,const void*)){const unsigned char* a=static_cast<const unsigned char*>(base);while(n){const size_t h=n/2;const unsigned char* m=a+h*size;const int c=cmp(k,m);if(!c)return const_cast<unsigned char*>(m);if(c>0){a=m+size;n-=h+1;}else n=h;}return nullptr;}
static uint64_t chance;static bool sown;
void srand(unsigned s){chance=s;sown=true;}
int rand(void){if(!sown){uint32_t lo,hi;__asm__ volatile("rdtsc":"=a"(lo),"=d"(hi));chance=(uint64_t(hi)<<32)|lo;sown=true;}uint64_t z=chance+=0x9e3779b97f4a7c15ull;z=(z^z>>30)*0xbf58476d1ce4e5b9ull;z=(z^z>>27)*0x94d049bb133111ebull;return int((z^z>>31)>>33);}

// ---- math.h: the processor's own functions (x87), which work with 64 bits where a double keeps 53 ----
double sqrt(double x){double r;__asm__("sqrtsd %1,%0":"=x"(r):"x"(x));return r;}
double fabs(double x){return __builtin_fabs(x);}
static long double around(long double x,unsigned short mode){unsigned short was,now;__asm__ volatile("fnstcw %0":"=m"(was));now=static_cast<unsigned short>((was&0xf3ff)|mode);__asm__ volatile("fldcw %0"::"m"(now));__asm__ volatile("frndint":"+t"(x));__asm__ volatile("fldcw %0"::"m"(was));return x;}
double floor(double x){return double(around(x,0x400));}
double ceil(double x){return double(around(x,0x800));}
double trunc(double x){return double(around(x,0xc00));}
double round(double x){const double t=trunc(x);return fabs(x-t)>=0.5?t+(x<0?-1:1):t;}
double fmod(double x,double y){long double r=x;const long double d=y;unsigned short st;do{__asm__ volatile("fprem;fnstsw %1":"+t"(r),"=a"(st):"u"(d):"cc");}while(st&0x400);return double(r);}
static long double small(long double x){const long double two=6.283185307179586476925286766559L;if(x>1e5L||x<-1e5L)x-=around(x/two,0)*two;return x;}
double sin(double x){long double r;__asm__("fsin":"=t"(r):"0"(small(x)));return double(r);}
double cos(double x){long double r;__asm__("fcos":"=t"(r):"0"(small(x)));return double(r);}
double tan(double x){long double s,c;__asm__("fsincos":"=t"(c),"=u"(s):"0"(small(x)));return double(s/c);}
static long double arc(long double y,long double x){long double r;__asm__("fpatan":"=t"(r):"0"(x),"u"(y):"st(1)");return r;}
double atan2(double y,double x){return double(arc(y,x));}
double atan(double x){return double(arc(x,1));}
static long double root(long double x){__asm__("fsqrt":"+t"(x));return x;}
double asin(double x){return double(arc(x,root((1-static_cast<long double>(x))*(1+static_cast<long double>(x)))));}
double acos(double x){return double(arc(root((1-static_cast<long double>(x))*(1+static_cast<long double>(x))),x));}
double hypot(double x,double y){return double(root(static_cast<long double>(x)*x+static_cast<long double>(y)*y));}
static long double by_log2(long double x,long double y){long double r;__asm__("fyl2x":"=t"(r):"0"(x),"u"(y):"st(1)");return r;}          // y * log2(x)
static long double two_to(long double e){if(e>16400)return __builtin_huge_vall();if(e<-16500)return 0;if(e!=e)return e;const long double w=around(e,0);long double f=e-w;__asm__("f2xm1":"+t"(f));f+=1;__asm__("fscale":"+t"(f):"u"(w));return f;}
double log(double x){long double k;__asm__("fldln2":"=t"(k));return double(by_log2(x,k));}
double log10(double x){long double k;__asm__("fldlg2":"=t"(k));return double(by_log2(x,k));}
double log2(double x){return double(by_log2(x,1));}
double exp(double x){long double k;__asm__("fldl2e":"=t"(k));const long double hi=around(static_cast<long double>(x)*k,0);const long double l=0.693147180559945309417232121458176568L;return double(two_to((static_cast<long double>(x)-hi*l)*k)*two_to(hi));}
double pow(double x,double y){
 if(y==0||x==1)return 1;if(x!=x||y!=y)return x+y;const bool whole=trunc(y)==y,odd=whole&&fabs(y)<9e15&&(static_cast<long>(y)&1);
 if(x==0)return y>0?(odd?x:0):(odd?1/x:__builtin_huge_val());
 if(whole&&fabs(y)<=64){long double r=1,b=x;for(unsigned n=unsigned(fabs(y));n;n>>=1,b*=b)if(n&1)r*=b;return double(y<0?1/r:r);}
 if(x<0&&!whole)return __builtin_nan("");const long double v=two_to(by_log2(x<0?-static_cast<long double>(x):x,y));return double(odd&&x<0?-v:v);}

// ---- printing into text ----
struct Out{char* to;size_t cap,n;void put(char c){if(n+1<cap)to[n]=c;++n;}};
static void padded(Out& o,const char* sign,const char* s,int len,int zeros,int width,bool left,bool zero){
 const int sl=int(strlen(sign));int pad=width-sl-len-zeros;if(pad<0)pad=0;if(!left&&!zero)while(pad){o.put(' ');--pad;}while(*sign)o.put(*sign++);if(!left&&zero)while(pad){o.put('0');--pad;}while(zeros-->0)o.put('0');for(int i=0;i<len;++i)o.put(s[i]);while(pad-->0)o.put(' ');}
// All the digits of v (not negative), exactly: d[0] is the lowest, `cut` of them stand after the point. The number is taken apart in pieces of nine digits.
static char d[1500];static int len,cut;
static void take_apart(double v){
 static uint32_t big[160];int n=0;const auto times=[&](uint32_t m){uint64_t c=0;for(int i=0;i<n;++i){c+=uint64_t(big[i])*m;big[i]=uint32_t(c%1000000000u);c/=1000000000u;}if(c&&n<160)big[n++]=uint32_t(c);};
 union{double d;uint64_t u;}b;b.d=v;int e=int(b.u>>52&2047);uint64_t m=b.u&((1ull<<52)-1);if(e)m|=1ull<<52;else e=1;e-=1075;if(!m)e=0;
 while(e<0&&!(m&1)){m>>=1;++e;}                                          // v = m * 2^e. With e negative: m * 5^-e / 10^-e
 while(m){big[n++]=uint32_t(m%1000000000u);m/=1000000000u;}
 cut=0;if(e>=0){for(;e>=20;e-=20)times(1u<<20);times(1u<<e);}else{cut=-e;int k=cut;for(;k>=12;k-=12)times(244140625u);uint32_t f=1;while(k--)f*=5;times(f);}
 len=0;for(int i=0;i<n;++i){uint32_t x=big[i];for(int k=0;k<9;++k){d[len++]=char('0'+x%10);x/=10;}}while(len>cut+1&&d[len-1]=='0')--len;while(len<=cut)d[len++]='0';}
// Rounds the lowest `drop` digits away: to the nearest, a tie to the even one
static void round_off(int drop){
 if(drop<=0)return;if(drop>len){for(int i=0;i<len;++i)d[i]='0';return;}
 bool up=d[drop-1]>'5';if(d[drop-1]=='5'){for(int i=0;i<drop-1&&!up;++i)up=d[i]!='0';if(!up)up=drop<len&&(d[drop]-'0')&1;}for(int i=0;i<drop;++i)d[i]='0';
 if(up){int i=drop;for(;i<len;++i){if(d[i]!='9'){++d[i];return;}d[i]='0';}d[len++]='1';}}
static int fixed_digits(double v,int places,char* s,int cap){
 take_apart(v);round_off(cut-places);int k=0;for(int i=len-1;i>=cut&&k+1<cap;--i)s[k++]=d[i];if(places&&k+1<cap)s[k++]='.';for(int i=0;i<places&&k+1<cap;++i)s[k++]=cut-1-i>=0?d[cut-1-i]:'0';s[k]=0;return k;}
// d.ddd with `places` after the point; returns the exponent
static int science(double v,int places,char* s,int cap){
 take_apart(v);int top=len-1;while(top>0&&d[top]=='0')--top;const int was=len;round_off(top-places);if(len>was)top=len-1;else if(top+1<len&&d[top+1]!='0')++top;
 int k=0;for(int i=0;i<=places&&k+2<cap;++i){s[k++]=top-i>=0?d[top-i]:'0';if(!i&&places)s[k++]='.';}s[k]=0;return v>0?top-cut:0;}
static int add_exponent(char* s,int k,int x){s[k++]='e';s[k++]=x<0?'-':'+';if(x<0)x=-x;if(x>=100)s[k++]=char('0'+x/100);s[k++]=char('0'+x/10%10);s[k++]=char('0'+x%10);s[k]=0;return k;}
int vsnprintf(char* to,size_t cap,const char* f,va_list a){
 Out o{to,cap,0};static char num[1600];
 for(;*f;++f){
  if(*f!='%'){o.put(*f);continue;}
  bool left=false,zero=false,plus=false,space=false,alt=false;for(++f;;++f){if(*f=='-')left=true;else if(*f=='0')zero=true;else if(*f=='+')plus=true;else if(*f==' ')space=true;else if(*f=='#')alt=true;else break;}
  int width=0,prec=-1;if(*f=='*'){width=va_arg(a,int);if(width<0){left=true;width=-width;}++f;}else while(isdigit(*f))width=width*10+*f++-'0';
  if(*f=='.'){prec=0;++f;if(*f=='*'){prec=va_arg(a,int);++f;}else while(isdigit(*f))prec=prec*10+*f++-'0';}
  int size=0;for(;;++f){if(*f=='l'||*f=='z'||*f=='t'||*f=='j')size=2;else if(*f=='h')--size;else break;}
  const char c=*f;if(!c)break;
  if(c=='%'){o.put('%');continue;}
  if(c=='c'){const char ch=char(va_arg(a,int));padded(o,"",&ch,1,0,width,left,false);continue;}
  if(c=='s'){const char* s=va_arg(a,const char*);if(!s)s="(null)";padded(o,"",s,int(prec>=0?strnlen(s,size_t(prec)):strlen(s)),0,width,left,false);continue;}
  if(c=='d'||c=='i'||c=='u'||c=='x'||c=='X'||c=='o'||c=='p'){
   const bool sig=c=='d'||c=='i';uint64_t v;bool neg=false;
   if(c=='p')v=uint64_t(va_arg(a,void*));else if(size==2)v=va_arg(a,unsigned long);else if(sig){long x=va_arg(a,int);if(size==-1)x=short(x);if(size<-1)x=static_cast<signed char>(x);v=uint64_t(x);}else{v=va_arg(a,unsigned);if(size==-1)v&=0xffff;if(size<-1)v&=0xff;}
   if(sig&&int64_t(v)<0){neg=true;v=0-v;}
   const unsigned base=c=='x'||c=='X'||c=='p'?16:c=='o'?8:10;const char* set=c=='X'?"0123456789ABCDEF":"0123456789abcdef";int k=80;num[k]=0;const bool none=!v;
   while(v){num[--k]=set[v%base];v/=base;}if(none&&prec!=0)num[--k]='0';
   const int len=80-k;const char* sign=c=='p'?"0x":alt&&base==16&&!none?(c=='X'?"0X":"0x"):neg?"-":sig&&plus?"+":sig&&space?" ":"";
   padded(o,sign,num+k,len,prec>len?prec-len:0,width,left,zero&&prec<0);continue;}
  if(c=='f'||c=='F'||c=='e'||c=='E'||c=='g'||c=='G'){
   double v=va_arg(a,double);const bool neg=__builtin_signbit(v);if(neg)v=-v;const char* sign=neg?"-":plus?"+":space?" ":"";
   if(v!=v||v>1.7976931348623157e308){padded(o,sign,v!=v?"nan":"inf",3,0,width,left,false);continue;}
   if(prec<0)prec=6;if(prec>200)prec=200;int k;
   if(c=='f'||c=='F')k=fixed_digits(v,prec,num,sizeof num);
   else if((c|32)=='e'){const int x=science(v,prec,num,sizeof num-8);k=add_exponent(num,int(strlen(num)),x);}
   else{if(!prec)prec=1;const int x=science(v,prec-1,num,sizeof num-8);const bool e=x<-4||x>=prec;if(!e)fixed_digits(v,prec-1-x,num,sizeof num);k=int(strlen(num));if(!alt&&strchr(num,'.')){while(num[k-1]=='0')--k;if(num[k-1]=='.')--k;num[k]=0;}if(e)k=add_exponent(num,k,x);}
   if(c<'a')for(int i=0;i<k;++i)num[i]=char(toupper(num[i]));
   padded(o,sign,num,k,0,width,left,zero);continue;}
  o.put('%');o.put(c);}
 if(cap)to[o.n<cap?o.n:cap-1]=0;return int(o.n);}
int snprintf(char* to,size_t cap,const char* f,...){va_list a;va_start(a,f);const int n=vsnprintf(to,cap,f,a);va_end(a);return n;}
int sprintf(char* to,const char* f,...){va_list a;va_start(a,f);const int n=vsnprintf(to,size_t(1)<<30,f,a);va_end(a);return n;}
// printf, puts, putchar and fprintf(stdout,...) go to MOKI's log, or to the window of a program with main() (toolkit/code/main.c), which sets mk_printer.
void (*mk_printer)(const char*);
static void show(const char* t){if(mk_printer)mk_printer(t);else mk_log(t);}
int vprintf(const char* f,va_list a){va_list b;va_copy(b,a);char t[400];const int n=vsnprintf(t,sizeof t,f,a);if(n<int(sizeof t))show(t);else if(char* l=static_cast<char*>(malloc(size_t(n)+1))){vsnprintf(l,size_t(n)+1,f,b);show(l);free(l);}va_end(b);return n;}
int printf(const char* f,...){va_list a;va_start(a,f);const int n=vprintf(f,a);va_end(a);return n;}
int putchar(int c){const char t[2]={char(c),0};show(t);return c;}
int puts(const char* s){show(s);if(mk_printer)show("\n");return 0;}

// ---- files ----
static mk_FILE* const screen_of[2]={reinterpret_cast<mk_FILE*>(1),reinterpret_cast<mk_FILE*>(2)};
FILE* stdout=screen_of[0];FILE* stderr=screen_of[1];
static bool is_screen(FILE* f){return f==screen_of[0]||f==screen_of[1];}
struct mk_FILE{char* name;unsigned char* d;size_t n,cap,at;bool write,append,bad,end;};
static bool grow(FILE* f,size_t n){if(n<=f->cap)return true;size_t c=f->cap?f->cap*2:4096;while(c<n)c*=2;void* d=realloc(f->d,c);if(!d)return false;f->d=static_cast<unsigned char*>(d);f->cap=c;return true;}
static void drop(FILE* f){free(f->name);free(f->d);free(f);}
FILE* fopen(const char* name,const char* mode){
 FILE* f=static_cast<FILE*>(calloc(1,sizeof(FILE)));if(!f)return nullptr;f->name=strdup(name);f->write=mode[0]!='r'||strchr(mode,'+');f->append=mode[0]=='a';if(!f->name){drop(f);return nullptr;}
 if(mode[0]!='w'){size_t cap=16384;for(;;){if(!grow(f,cap)){drop(f);return nullptr;}const long n=mk_load(name,f->d,long(f->cap));if(n>=0){f->n=size_t(n);break;}if(n==-2&&cap<(32u<<20)){cap*=4;continue;}if(n==-1&&f->append)break;drop(f);return nullptr;}}
 return f;}
int fclose(FILE* f){if(!f)return EOF;if(is_screen(f))return 0;const bool ok=!f->write||(!f->bad&&mk_save(f->name,f->d?reinterpret_cast<const char*>(f->d):"",long(f->n)));drop(f);return ok?0:EOF;}
size_t fread(void* to,size_t size,size_t n,FILE* f){if(!size||!n)return 0;const size_t left=(f->n-f->at)/size;if(left<n){n=left;f->end=true;}memcpy(to,f->d+f->at,n*size);f->at+=n*size;return n;}
size_t fwrite(const void* from,size_t size,size_t n,FILE* f){const size_t k=size*n;if(!k)return 0;
 if(is_screen(f)){char t[256];const char* s=static_cast<const char*>(from);for(size_t i=0;i<k;){const size_t m=k-i<255?k-i:255;memcpy(t,s+i,m);t[m]=0;show(t);i+=m;}return n;}
 if(f->append)f->at=f->n;if(!f->write||!grow(f,f->at+k)){f->bad=true;return 0;}memcpy(f->d+f->at,from,k);f->at+=k;if(f->at>f->n)f->n=f->at;return n;}
int fgetc(FILE* f){if(f->at>=f->n){f->end=true;return EOF;}return f->d[f->at++];}
char* fgets(char* s,int cap,FILE* f){int n=0;while(n+1<cap){const int c=fgetc(f);if(c==EOF)break;s[n++]=char(c);if(c=='\n')break;}if(!n)return nullptr;s[n]=0;return s;}
int fputc(int c,FILE* f){const unsigned char b=static_cast<unsigned char>(c);return fwrite(&b,1,1,f)?b:EOF;}
int fputs(const char* s,FILE* f){const size_t n=strlen(s);return n&&!fwrite(s,1,n,f)?EOF:0;}
int fprintf(FILE* f,const char* fm,...){va_list a,b;va_start(a,fm);va_copy(b,a);const int n=vsnprintf(nullptr,0,fm,a);va_end(a);char* t=static_cast<char*>(malloc(size_t(n)+1));int r=EOF;if(t){vsnprintf(t,size_t(n)+1,fm,b);if(!n||fwrite(t,1,size_t(n),f))r=n;free(t);}va_end(b);return r;}
int fflush(FILE*){return 0;}
int feof(FILE* f){return f->end;}
long ftell(FILE* f){return long(f->at);}
int fseek(FILE* f,long by,int from){const long to=by+(from==SEEK_SET?0:from==SEEK_CUR?long(f->at):long(f->n));if(to<0||to>long(f->n))return -1;f->at=size_t(to);f->end=false;return 0;}
}
