// toolkit/libc.cpp beside Linux' C library. Built by test-toolkit.sh: libc.cpp is compiled with every name changed to t_name (tests/toolkit_names.h).
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <cstdarg>
#include <vector>
#include <map>
#include <string>
extern "C"{int t_snprintf(char*,size_t,const char*,...);double t_strtod(const char*,char**);long t_strtol(const char*,char**,int);void* t_malloc(size_t);void t_free(void*);void* t_realloc(void*,size_t);void* t_memmove(void*,const void*,size_t);
void t_qsort(void*,size_t,size_t,int(*)(const void*,const void*));char* t_strstr(const char*,const char*);char* t_strtok(char*,const char*);int t_strcmp(const char*,const char*);int t_strcasecmp(const char*,const char*);
double t_sin(double);double t_cos(double);double t_tan(double);double t_atan2(double,double);double t_exp(double);double t_log(double);double t_pow(double,double);double t_floor(double);double t_ceil(double);double t_round(double);double t_fmod(double,double);double t_sqrt(double);double t_asin(double);double t_acos(double);double t_log10(double);
struct mk_FILE;mk_FILE* t_fopen(const char*,const char*);int t_fclose(mk_FILE*);int t_fprintf(mk_FILE*,const char*,...);char* t_fgets(char*,int,mk_FILE*);int t_feof(mk_FILE*);
std::map<std::string,std::string> disk;bool full=false;
void mk_log(const char*){}
long mk_load(const char* n,void* to,long room){auto i=disk.find(n);if(i==disk.end())return -1;if(long(i->second.size())>room)return -2;memcpy(to,i->second.data(),i->second.size());return long(i->second.size());}
int mk_save(const char* n,const void* p,long k){if(full)return 0;disk[n]=std::string(static_cast<const char*>(p),size_t(k));return 1;}}
static long checks;
#define CHECK(x) do{++checks;if(!(x)){printf("FAILED line %d: %s\n",__LINE__,#x);return 1;}}while(0)
#define SAME(...) do{char a[2000],b[2000];const int n=snprintf(a,sizeof a,__VA_ARGS__),m=t_snprintf(b,sizeof b,__VA_ARGS__);++checks;if(n!=m||strcmp(a,b)){printf("FAILED line %d: Linux \"%s\" ours \"%s\"\n",__LINE__,a,b);return 1;}}while(0)
static double any(){union{unsigned long u;double d;}x;do x.u=(unsigned long)random()<<42^(unsigned long)random()<<21^(unsigned long)random();while(!std::isfinite(x.d));return x.d;}
static double some(double r){return (double(random())/2147483647.0*2-1)*r;}
static int cmp(const void* a,const void* b){const int x=*(const int*)a,y=*(const int*)b;return x<y?-1:x>y;}
static bool near_(double a,double b,double ulps){if(a==b||(a!=a&&b!=b))return true;return fabs(a-b)<=ulps*fabs(b)*2.3e-16;}
#pragma GCC diagnostic ignored "-Wformat"
int main(){srandom(7);
 SAME("%d|%5d|%-5d|%05d|%+d|% d|%.3d|%8.3d",42,42,42,42,42,42,42,-42);SAME("%u %x %X %o %#x %lu %ld",4000000000u,255,255,8,255,~0ul,-5l);SAME("%s|%10s|%-10s|%.2s|%c%%",  "abc","abc","abc","abc",'z');SAME("%*d %.*f",6,7,2,3.14159);SAME("%d",-2147483647-1);SAME("%.0d|%hhd %hd",0,300,70000);
 for(double v:{0.0,-0.0,0.5,1.5,2.5,0.125,2.675,1e15,123456789.987654321,1e300,5e-324,0.1,99.9999999,9.5,0.05,1.0/3}){for(int p=0;p<9;++p){SAME("%.*f",p,v);SAME("%.*e",p,v);SAME("%.*g",p,v);}SAME("%10.2f|%-10.2f|%010.2f|%+.1f",v,v,v,v);}
 for(int i=0;i<200000;++i){const double v=i&1?any():some(1e6);const int p=int(random()%7),q=int(random()%20)+1;SAME("%.*f",p,v);SAME("%.*g",q,v);SAME("%.*e",q,v);SAME("%.15e",v);}
 {char a[8];CHECK(t_snprintf(a,sizeof a,"%s","longer than that")==16&&!strcmp(a,"longer "));}
 for(int i=0;i<200000;++i){char s[80];const double v=i&1?any():some(1e4);snprintf(s,sizeof s,i%3?"%.17g":"%.6g",v);char *e,*f;const double x=t_strtod(s,&e),y=strtod(s,&f);CHECK(e==f&&near_(x,y,1.01));}
 for(const char* s:{"  -12x","0x1Fz","077","99999999999999999999","-99999999999999999999","","+","abc"})for(int b:{0,10,16}){char *e,*f;const long x=t_strtol(s,&e,b),y=strtol(s,&f,b);CHECK(x==y&&e==f);}
 for(int i=0;i<300000;++i){const double x=some(i%4?20:1000),y=some(20),p=fabs(x)+1e-9;CHECK(fabs(t_sin(x)-sin(x))<3e-16&&fabs(t_cos(x)-cos(x))<3e-16);CHECK(near_(t_atan2(y,x),atan2(y,x),1.5));CHECK(near_(t_exp(x),exp(x),2));CHECK(near_(t_log(p),log(p),2)&&near_(t_log10(p),log10(p),2.5));CHECK(near_(t_pow(p,y),pow(p,y),4));CHECK(t_floor(x)==floor(x)&&t_ceil(x)==ceil(x)&&t_round(x)==round(x)&&t_fmod(x,y)==fmod(x,y)&&t_sqrt(p)==sqrt(p));
  const double u=some(1);CHECK(near_(t_asin(u),asin(u),2)&&near_(t_acos(u),acos(u),2));}
 CHECK(t_pow(-2,3)==-8&&t_pow(2,0.5)==sqrt(2)&&t_pow(0,2)==0&&t_pow(-2,.5)!=t_pow(-2,.5)&&t_pow(10,-2)==0.01);
 // memory: pieces of all sizes, each filled with its own mark
 {struct P{unsigned char* p;size_t n;unsigned char m;};std::vector<P> v;size_t now=0;
  for(int i=0;i<300000;++i){
   if(v.empty()||(random()%100<52&&now<30000000)){const size_t n=random()%10?size_t(random()%400):size_t(random()%200000);auto* p=static_cast<unsigned char*>(t_malloc(n));CHECK(p&&!(size_t(p)&15));const unsigned char m=(unsigned char)random();memset(p,m,n);v.push_back({p,n,m});now+=n;}
   else{const size_t k=size_t(random())%v.size();P& q=v[k];CHECK(!q.n||(q.p[0]==q.m&&q.p[q.n-1]==q.m&&q.p[q.n/2]==q.m));if(random()%4==0){const size_t n=size_t(random()%5000)+1;auto* p=static_cast<unsigned char*>(t_realloc(q.p,n));CHECK(p);for(size_t j=0;j<(n<q.n?n:q.n);j+=37)CHECK(p[j]==q.m);now+=n-q.n;memset(p,q.m,n);q.p=p;q.n=n;}else{t_free(q.p);now-=q.n;v[k]=v.back();v.pop_back();}}}
  for(auto& q:v)t_free(q.p);void* all=t_malloc((48u<<20)-64);CHECK(all);CHECK(!t_malloc(1000));t_free(all);CHECK(t_malloc(1000));}
 for(int i=0;i<3000;++i){std::vector<int> a(size_t(random()%200)+1),b;for(auto& x:a)x=int(random()%100);b=a;qsort(a.data(),a.size(),4,cmp);t_qsort(b.data(),b.size(),4,cmp);CHECK(a==b);
  char s[64],t[64];for(int j=0;j<63;++j)s[j]=char('a'+random()%3);s[63]=0;memcpy(t,s,64);const int f=int(random()%30),g=int(random()%30),n=int(random()%33);memmove(s+f,s+g,size_t(n));t_memmove(t+f,t+g,size_t(n));CHECK(!memcmp(s,t,64));char w[4]={char('a'+random()%3),char('a'+random()%3),char('a'+random()%3),0};CHECK(t_strstr(s,w)==strstr(s,w));CHECK((t_strcmp(s,t+1)<0)==(strcmp(s,t+1)<0));}
 {char s[]=",one,,two;three";CHECK(!strcmp(t_strtok(s,",;"),"one")&&!strcmp(t_strtok(nullptr,",;"),"two")&&!strcmp(t_strtok(nullptr,",;"),"three")&&!t_strtok(nullptr,",;"));CHECK(!t_strcasecmp("MoKi","mOkI")&&t_strcasecmp("a","b")<0);}
 {auto* f=t_fopen("list","w");CHECK(f);for(int i=0;i<5000;++i)CHECK(t_fprintf(f,"line %d\n",i)>0);CHECK(!t_fclose(f));f=t_fopen("list","a");t_fprintf(f,"last");CHECK(!t_fclose(f));f=t_fopen("list","r");char l[40];int n=0;while(t_fgets(l,sizeof l,f)){char w[40];snprintf(w,sizeof w,n<5000?"line %d\n":"last",n);CHECK(!strcmp(l,w));++n;}CHECK(n==5001&&t_feof(f));CHECK(!t_fclose(f));CHECK(!t_fopen("none","r"));full=true;f=t_fopen("x","w");t_fprintf(f,"a");CHECK(t_fclose(f)==-1);}
 printf("toolkit C functions: %ld checks PASS\n",checks);}
