// MOKI 64 0.66.28: the parts of include/net.hpp that need no network stack: splitting a web address and reading an HTTP reply.
// Shared by the kernel (include/net.hpp) and the Browser program (apps/user/web_app.cpp).
#pragma once
#include <stdint.h>
namespace net {
// URLs ------------------------------------------------------------------------------------------------
struct Url{char host[256];uint16_t port=80;char path[2048];bool https=false;};
// Splits http://host[:port][/path]. "http://" may be left out. False if it is not a web address.
inline bool parse_url(const char* s,Url& u){
 u.host[0]=0;u.path[0]='/';u.path[1]=0;u.port=80;u.https=false;
 auto lower=[](char c){return c>='A'&&c<='Z'?char(c+32):c;};
 auto starts=[&](const char* a,const char* b){for(;*b;++a,++b)if(lower(*a)!=*b)return false;return true;};
 if(starts(s,"https://")){u.https=true;u.port=443;s+=8;}
 else if(starts(s,"http://"))s+=7;
 else{for(const char* q=s;*q&&*q!='/';++q)if(*q==':'&&q[1]=='/'&&q[2]=='/')return false;}   // another scheme
 uint32_t n=0;
 while(*s&&*s!='/'&&*s!=':'&&*s!='?'&&*s!='#'){if(n+1>=sizeof u.host)return false;u.host[n++]=lower(*s++);}
 u.host[n]=0;if(!n)return false;
 for(uint32_t i=0;i<n;++i){const char c=u.host[i];if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='.'||c=='_'))return false;}
 if(*s==':'){++s;uint32_t p=0,digits=0;while(*s>='0'&&*s<='9'){p=p*10+uint32_t(*s++-'0');if(++digits>5)return false;}if(!digits||!p||p>65535)return false;u.port=uint16_t(p);}
 uint32_t m=0;
 if(*s=='?'){u.path[m++]='/';}
 while(*s&&*s!='#'){if(m+1>=sizeof u.path)return false;const char c=*s++;if(c==' '||c<32||c>126)return false;u.path[m++]=c;}
 if(m){u.path[m]=0;}
 return *s==0||*s=='#';
}

// The parts of an HTTP reply.
struct Reply{int status=0;uint32_t body=0,body_len=0;int64_t length=-1;char location[1024]{};char type[64]{};char server[96]{};bool chunked=false;};
inline bool header_is(const char* line,uint32_t n,const char* name,uint32_t& value_at){
 uint32_t i=0;
 for(;name[i];++i){if(i>=n)return false;char c=line[i];if(c>='A'&&c<='Z')c=char(c+32);if(c!=name[i])return false;}
 if(i>=n||line[i]!=':')return false;
 ++i;while(i<n&&(line[i]==' '||line[i]=='\t'))++i;
 value_at=i;return true;
}
// Reads the status line and headers of data[0..len). False if they are not complete or valid.
// A chunked body is decoded in place.
inline bool parse_reply(uint8_t* data,uint32_t len,Reply& r,bool decode=true){
 r=Reply{};
 const char* s=reinterpret_cast<const char*>(data);
 if(len<12||s[0]!='H'||s[1]!='T'||s[2]!='T'||s[3]!='P'||s[4]!='/')return false;
 uint32_t i=5;while(i<len&&s[i]!=' ')++i;
 if(i+4>len)return false;
 ++i;int code=0;for(int k=0;k<3;++k){if(s[i+uint32_t(k)]<'0'||s[i+uint32_t(k)]>'9')return false;code=code*10+(s[i+uint32_t(k)]-'0');}
 r.status=code;
 // headers: lines until an empty one
 while(i<len&&s[i]!='\n')++i;
 if(i>=len)return false;
 ++i;
 int64_t content_length=-1;
 for(;;){
  uint32_t e=i;while(e<len&&s[e]!='\n')++e;
  if(e>=len)return false;
  uint32_t n=e-i;if(n&&s[i+n-1]=='\r')--n;
  if(!n){r.body=e+1;break;}
  uint32_t v=0;
  if(header_is(s+i,n,"location",v)){uint32_t k=0;while(v<n&&k+1<sizeof r.location)r.location[k++]=s[i+v++];r.location[k]=0;}
  else if(header_is(s+i,n,"server",v)){uint32_t k=0;while(v<n&&k+1<sizeof r.server)r.server[k++]=s[i+v++];r.server[k]=0;}
  else if(header_is(s+i,n,"content-type",v)){uint32_t k=0;while(v<n&&s[i+v]!=';'&&s[i+v]!=' '&&k+1<sizeof r.type){char c=s[i+v++];if(c>='A'&&c<='Z')c=char(c+32);r.type[k++]=c;}r.type[k]=0;}
  else if(header_is(s+i,n,"transfer-encoding",v)){const char* t=s+i+v;r.chunked=(n-v>=7)&&(t[0]=='c'||t[0]=='C')&&(t[1]=='h'||t[1]=='H');}
  else if(header_is(s+i,n,"content-length",v)){int64_t c=0;bool any=false;while(v<n&&s[i+v]>='0'&&s[i+v]<='9'){c=c*10+(s[i+v]-'0');any=true;++v;if(c>(int64_t(1)<<40))break;}if(any)content_length=c;}
  i=e+1;
 }
 r.body_len=len-r.body;r.length=content_length;
 if(r.chunked&&decode){
  // decode chunk by chunk, moving data down over the chunk headers
  uint32_t in=r.body,out=r.body;
  for(;;){
   uint64_t size=0;uint32_t digits=0;
   while(in<len){const char c=char(data[in]);int d=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;if(d<0)break;size=size*16+uint64_t(d);++in;if(++digits>8)return false;}
   if(!digits)break;                                            // cut short: keep what there is
   while(in<len&&data[in]!='\n')++in;                           // chunk extensions
   if(in>=len)break;
   ++in;
   if(!size)break;
   uint64_t take=size;if(in+take>len)take=len-in;
   for(uint64_t k=0;k<take;++k)data[out++]=data[in++];
   if(take<size)break;
   if(in<len&&data[in]=='\r')++in;
   if(in<len&&data[in]=='\n')++in;
  }
  r.body_len=out-r.body;
 }else if(!r.chunked&&content_length>=0&&uint64_t(content_length)<r.body_len)r.body_len=uint32_t(content_length);
 return true;
}

} // namespace net
