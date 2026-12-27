// What was typed in the Browser's address box: an address, or words to search for (0.98.0)?
#pragma once
#include <stdint.h>
namespace websearch{
inline constexpr char engine[]="http://frogfind.com/?q=";                          // plain pages, no secure connection needed; Ruth uses it too
inline char low(char c){return c>='A'&&c<='Z'?char(c+32):c;}
inline bool letter(char c){c=low(c);return c>='a'&&c<='z';}
inline bool digit(char c){return c>='0'&&c<='9';}
inline bool same(const char* a,unsigned n,const char* b){for(unsigned i=0;i<n;++i)if(!b[i]||low(a[i])!=b[i])return false;return !b[n];}
// t: no spaces at its ends. Anything that may be an address stays one: a scheme, about:, a drive letter, a slash or port after one word, name.com, 10.0.0.5
inline bool is_words(const char* t){
 unsigned n=0;while(t[n])++n;if(!n||same(t,n,"home")||same(t,n,"localhost"))return false;
 if(letter(t[0])&&t[1]==':'&&(!t[2]||t[2]=='\\'||t[2]=='/'))return false;                       // C:\PAGE.HTM
 {unsigned i=0;while(letter(t[i])||digit(t[i])||t[i]=='+'||t[i]=='-')++i;if(i>1&&t[i]==':'&&((t[i+1]=='/'&&t[i+2]=='/')||same(t,i,"about")||same(t,i,"data")||same(t,i,"mailto")||same(t,i,"javascript")||same(t,i,"file")))return false;}
 unsigned h=0;while(t[h]&&t[h]!='/'&&t[h]!='?'&&t[h]!='#'&&t[h]!=':')++h;                        // the name of the computer, if it is one
 unsigned dots=0,last=0;bool numbers=true;
 if(!h)return true;
 for(unsigned i=0;i<h;++i){const char c=t[i];
  if(c=='.'){if(i==0||t[i-1]=='.')return true;++dots;last=i+1;continue;}
  if(!digit(c))numbers=false;
  if(!letter(c)&&!digit(c)&&c!='-'&&c!='_'&&uint8_t(c)<128)return true;}                         // a space, a quote, @ ...
 if(t[h]==':'&&!digit(t[h+1]))return true;                                                       // "recipe:soup"
 if(!dots)return !(t[h]=='/'||t[h]==':');                                                        // one word; "dell/" and "dell:8080" are computers at home
 if(last==h)return !(t[h]=='/'||dots>1||t[h]==':');                                              // ends in a dot
 if(numbers)return dots!=3;                                                                      // 3.14 or 10.0.0.5
 return h-last<2||digit(t[last]);}                                                               // name.com; "v0.9" is not one
// The address that searches for t. False: no room.
inline bool address(const char* t,char* out,unsigned cap){
 unsigned n=0;for(const char* p=engine;*p;++p){if(n+1>=cap)return false;out[n++]=*p;}
 for(;*t;++t){const char c=*t;
  if(n+4>=cap)return false;
  if(letter(c)||digit(c)||c=='-'||c=='.'||c=='_')out[n++]=c;else if(c==' ')out[n++]='+';
  else{const char* x="0123456789ABCDEF";out[n++]='%';out[n++]=x[uint8_t(c)>>4];out[n++]=x[c&15];}}
 out[n]=0;return true;}
}
