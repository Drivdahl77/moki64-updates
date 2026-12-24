// The update list (0.66.88). latest.txt on the update page is a small text file:
//
//   0.66.88
//   kernel 11029168 1a2b3c4d k-0.66.88.0 k-0.66.88.1 k-0.66.88.2 k-0.66.88.3
//   app CALC.APP 41896 deadbeef calc-0.66.88.app
//   needs 0.66.88            (optional: the oldest kernel these programs work with)
//
// Line 1 is the version. "kernel" gives the whole kernel's size, its CRC-32 (hex) and the names of the
// pieces (each at most 3 MB so the Dell helper can pass them on) in order. "app NAME size crc file" is one
// program for C:\APPS. Pure functions, no hardware: tested on the host (tests/update.cpp).
#pragma once
#include <stdint.h>
namespace upd{
constexpr unsigned max_items=16,max_pieces=8,name_len=40;
struct Item{
 bool kernel=false;char name[16]={};uint32_t size=0,crc=0;
 unsigned pieces=0;char piece[max_pieces][name_len]={};
};
struct Manifest{char version[24]={};char needs[24]={};unsigned count=0;Item item[max_items];};   // needs: the oldest kernel version these programs work with ("" = any)
// "0.66.88" -> 66088; 0 if it is not a version. Parts above 999 are refused.
inline uint32_t version_key(const char* t){
 uint32_t part[3]={0,0,0};unsigned n=0;bool any=false;
 for(;*t;++t){
  if(*t>='0'&&*t<='9'){part[n]=part[n]*10+uint32_t(*t-'0');any=true;if(part[n]>999)return 0;}
  else if(*t=='.'&&any&&n<2){++n;any=false;}
  else break;
 }
 if(n!=2||!any)return 0;
 return part[0]*1000000+part[1]*1000+part[2];
}
// A file name that is safe to ask for: letters, digits, dot, dash, underscore; not starting with a dot.
inline bool good_file(const char* s){
 unsigned n=0;
 for(;s[n];++n){
  const char c=s[n];
  if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='.'||c=='-'||c=='_'))return false;
  if(n>=name_len-1)return false;
 }
 return n&&s[0]!='.';
}
// An app name for C:\APPS: letters and digits, one dot, at most 15 characters.
inline bool good_app(const char* s){
 unsigned n=0,dots=0;
 for(;s[n];++n){
  const char c=s[n];
  if(c=='.')++dots;
  else if(!((c>='A'&&c<='Z')||(c>='0'&&c<='9')))return false;
  if(n>=15)return false;
 }
 return n>2&&dots==1&&s[0]!='.'&&s[n-1]!='.';
}
inline bool dec(const char* s,uint32_t& out){
 if(!*s)return false;
 uint64_t v=0;
 for(;*s;++s){if(*s<'0'||*s>'9')return false;v=v*10+uint32_t(*s-'0');if(v>0xffffffffull)return false;}
 out=uint32_t(v);return true;
}
inline bool hex(const char* s,uint32_t& out){
 unsigned n=0;uint32_t v=0;
 for(;s[n];++n){
  const char c=s[n];unsigned d;
  if(c>='0'&&c<='9')d=unsigned(c-'0');else if(c>='a'&&c<='f')d=unsigned(c-'a'+10);else if(c>='A'&&c<='F')d=unsigned(c-'A'+10);else return false;
  if(n>=8)return false;
  v=v<<4|d;
 }
 if(!n)return false;
 out=v;
 return true;
}
// Splits one line into words (at most `max`), in place-free: copies into words[i][0..39].
inline unsigned words(const char* line,unsigned len,char (*w)[name_len],unsigned max){
 unsigned n=0,i=0;
 while(i<len){
  while(i<len&&(line[i]==' '||line[i]=='\t'))++i;
  if(i>=len)break;
  if(n==max)return max+1;                                     // too many words
  unsigned k=0;
  while(i<len&&line[i]!=' '&&line[i]!='\t'){if(k+1>=name_len)return max+1;w[n][k++]=line[i++];}
  w[n][k]=0;++n;
 }
 return n;
}
// Returns false (with `why`) when the text is not a list this version understands.
inline bool parse(const char* text,uint32_t len,Manifest& m,const char*& why){
 m=Manifest{};why="";
 uint32_t at=0;unsigned line=0;
 while(at<len){
  uint32_t e=at;while(e<len&&text[e]!='\n'&&text[e]!='\r')++e;
  const uint32_t l=e-at;const char* s=text+at;
  at=e;while(at<len&&(text[at]=='\n'||text[at]=='\r'))++at;
  char w[max_pieces+4][name_len];
  const unsigned n=words(s,l,w,max_pieces+3);
  if(n==0)continue;
  if(n>max_pieces+3){why="A LINE OF THE LIST IS TOO LONG.";return false;}
  if(line==0){
   if(n!=1||!version_key(w[0])){why="THE LIST DOES NOT START WITH A VERSION NUMBER.";return false;}
   unsigned k=0;for(;w[0][k]&&k<sizeof m.version-1;++k)m.version[k]=w[0][k];m.version[k]=0;
   ++line;continue;
  }
  ++line;
  if(w[0][0]=='n'&&w[0][1]=='e'&&w[0][2]=='e'&&w[0][3]=='d'&&w[0][4]=='s'&&!w[0][5]){
   if(n!=2||!version_key(w[1])||m.needs[0]){why="THE needs LINE IS BROKEN.";return false;}
   unsigned k=0;for(;w[1][k]&&k<sizeof m.needs-1;++k)m.needs[k]=w[1][k];m.needs[k]=0;
   continue;
  }
  if(m.count>=max_items){why="THE LIST HAS TOO MANY ITEMS.";return false;}
  Item& it=m.item[m.count];
  if(w[0][0]=='k'&&w[0][1]=='e'&&w[0][2]=='r'&&w[0][3]=='n'&&w[0][4]=='e'&&w[0][5]=='l'&&!w[0][6]){
   if(n<4||!dec(w[1],it.size)||!it.size||!hex(w[2],it.crc)){why="THE KERNEL LINE IS BROKEN.";return false;}
   it.kernel=true;it.name[0]=0;
   for(unsigned i=3;i<n;++i){
    if(!good_file(w[i])){why="A KERNEL PIECE HAS A BAD FILE NAME.";return false;}
    unsigned k=0;for(;w[i][k];++k)it.piece[it.pieces][k]=w[i][k];it.piece[it.pieces][k]=0;++it.pieces;
   }
  }else if(w[0][0]=='a'&&w[0][1]=='p'&&w[0][2]=='p'&&!w[0][3]){
   if(n!=5||!good_app(w[1])||!dec(w[2],it.size)||!it.size||!hex(w[3],it.crc)||!good_file(w[4])){why="AN APP LINE IS BROKEN.";return false;}
   unsigned k=0;for(;w[1][k];++k)it.name[k]=w[1][k];it.name[k]=0;
   k=0;for(;w[4][k];++k)it.piece[0][k]=w[4][k];it.piece[0][k]=0;it.pieces=1;
  }else{why="THE LIST HAS A LINE THIS MOKI DOES NOT UNDERSTAND.";return false;}
  ++m.count;
 }
 if(!m.version[0]){why="THE LIST IS EMPTY.";return false;}
 return true;
}
}
