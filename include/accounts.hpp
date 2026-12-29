// MOKI64 accounts (0.55.0). Pure logic: no allocation, no kernel calls, so the same header runs in the
// kernel and in the host tests (tests/accounts.cpp).
//
// Three levels: User, Operator, Admin. Passwords are stored as PBKDF2-HMAC-SHA256 with a per-user salt.
// A recovery key (12 digits, shown once) can reset the admin password. Path rules decide who may read or
// write which part of drive C:. The file system calls allowed() through Fs::policy.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "smbcrypto.hpp"

namespace accounts{

enum class Level:uint8_t{User=0,Operator=1,Admin=2};
constexpr unsigned max_users=8,name_max=16,pass_min=4,pass_max=32,iterations=4000;

struct User{bool used;char name[name_max+1];Level level;uint8_t salt[8];uint8_t hash[32];};
struct Store{User u[max_users];bool recovery_set;uint8_t rec_salt[8];uint8_t rec_hash[32];};

// The person at the keyboard. `boosted` is set only while one `moki` command runs.
struct Session{bool in=false;bool boosted=false;bool unlocked=false;char name[name_max+1]{};Level level=Level::User;};

inline char up(char c){return c>='a'&&c<='z'?char(c-32):c;}
inline bool same(const char* a,const char* b){while(*a&&up(*a)==up(*b)){++a;++b;}return *a==*b;}
inline size_t len(const char* s){size_t n=0;while(s[n])++n;return n;}
inline void copy_name(char* d,const char* s){size_t i=0;for(;s[i]&&i<name_max;++i)d[i]=up(s[i]);d[i]=0;}

inline const char* level_name(Level l){return l==Level::Admin?"ADMIN":l==Level::Operator?"OPERATOR":"USER";}
inline bool parse_level(const char* s,Level& out){
 if(same(s,"ADMIN")){out=Level::Admin;return true;}
 if(same(s,"OPERATOR")){out=Level::Operator;return true;}
 if(same(s,"USER")){out=Level::User;return true;}
 return false;
}

// Names: 1 to 16 letters, digits, "_" or "-". Not a reserved word.
inline bool name_ok(const char* s){
 const size_t n=len(s);if(!n||n>name_max)return false;
 for(size_t i=0;i<n;++i){const char c=s[i];if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return false;}
 return !same(s,"RECOVER")&&!same(s,"SYSTEM")&&!same(s,"SHARED")&&!same(s,"USERS");
}
inline const char* name_problem(const char* s){
 if(!len(s))return "TYPE A NAME.";
 if(len(s)>name_max)return "A NAME CAN BE 16 LETTERS OR LESS.";
 if(!name_ok(s))return "USE LETTERS, DIGITS, - OR _ ONLY, AND NOT A RESERVED WORD.";
 return nullptr;
}
inline const char* password_problem(const char* s){
 const size_t n=len(s);
 if(n<pass_min)return "THE PASSWORD NEEDS AT LEAST 4 CHARACTERS.";
 if(n>pass_max)return "THE PASSWORD CAN BE 32 CHARACTERS OR LESS.";
 for(size_t i=0;i<n;++i)if(s[i]<33||s[i]>126)return "USE LETTERS, DIGITS AND SYMBOLS WITHOUT SPACES.";
 return nullptr;
}

// ---- password hashing ----------------------------------------------------------------------------
// PBKDF2-HMAC-SHA256, one 32-byte block (RFC 8018).
inline void derive(const char* password,const uint8_t salt[8],uint8_t out[32]){
 const uint8_t* key=reinterpret_cast<const uint8_t*>(password);const size_t kl=len(password);
 uint8_t first[12];for(unsigned i=0;i<8;++i)first[i]=salt[i];first[8]=0;first[9]=0;first[10]=0;first[11]=1;
 uint8_t u[32],t[32];smbc::hmac_sha256(key,kl,first,12,u);
 for(unsigned i=0;i<32;++i)t[i]=u[i];
 for(unsigned r=1;r<iterations;++r){uint8_t v[32];smbc::hmac_sha256(key,kl,u,32,v);for(unsigned i=0;i<32;++i){u[i]=v[i];t[i]^=v[i];}}
 for(unsigned i=0;i<32;++i)out[i]=t[i];
}
inline bool equal32(const uint8_t* a,const uint8_t* b){uint8_t d=0;for(unsigned i=0;i<32;++i)d|=uint8_t(a[i]^b[i]);return d==0;}

// ---- the user list -------------------------------------------------------------------------------
inline void clear(Store& s){for(auto& u:s.u){u.used=false;u.name[0]=0;u.level=Level::User;for(auto& b:u.salt)b=0;for(auto& b:u.hash)b=0;}s.recovery_set=false;for(auto& b:s.rec_salt)b=0;for(auto& b:s.rec_hash)b=0;}
inline int find(const Store& s,const char* name){for(unsigned i=0;i<max_users;++i)if(s.u[i].used&&same(s.u[i].name,name))return int(i);return -1;}
inline unsigned count(const Store& s){unsigned n=0;for(const auto& u:s.u)if(u.used)++n;return n;}
inline unsigned admins(const Store& s){unsigned n=0;for(const auto& u:s.u)if(u.used&&u.level==Level::Admin)++n;return n;}

inline const char* add(Store& s,const char* name,const char* password,Level level,const uint8_t salt[8]){
 if(const char* p=name_problem(name))return p;
 if(const char* p=password_problem(password))return p;
 if(find(s,name)>=0)return "THAT NAME IS ALREADY TAKEN.";
 for(auto& u:s.u)if(!u.used){
  u.used=true;copy_name(u.name,name);u.level=level;
  for(unsigned i=0;i<8;++i)u.salt[i]=salt[i];
  derive(password,u.salt,u.hash);
  return nullptr;
 }
 return "THE LIST IS FULL (8 ACCOUNTS).";
}
inline int check(const Store& s,const char* name,const char* password){
 const int i=find(s,name);
 uint8_t h[32];
 if(i<0){const uint8_t z[8]={0};derive(password,z,h);return -1;}   // same work whether or not the name exists
 derive(password,s.u[i].salt,h);return equal32(h,s.u[i].hash)?i:-1;
}
inline const char* set_password(Store& s,const char* name,const char* password,const uint8_t salt[8]){
 const int i=find(s,name);if(i<0)return "NO SUCH ACCOUNT.";
 if(const char* p=password_problem(password))return p;
 for(unsigned k=0;k<8;++k)s.u[i].salt[k]=salt[k];
 derive(password,s.u[i].salt,s.u[i].hash);
 return nullptr;
}
inline const char* set_level(Store& s,const char* name,Level level){
 const int i=find(s,name);if(i<0)return "NO SUCH ACCOUNT.";
 if(s.u[i].level==Level::Admin&&level!=Level::Admin&&admins(s)<=1)return "THERE MUST ALWAYS BE AT LEAST ONE ADMIN.";
 s.u[i].level=level;return nullptr;
}
inline const char* remove(Store& s,const char* name){
 const int i=find(s,name);if(i<0)return "NO SUCH ACCOUNT.";
 if(s.u[i].level==Level::Admin&&admins(s)<=1)return "THERE MUST ALWAYS BE AT LEAST ONE ADMIN.";
 s.u[i].used=false;s.u[i].name[0]=0;return nullptr;
}

// ---- recovery key --------------------------------------------------------------------------------
// 12 digits. Shown as 1234-5678-9012; the dashes are optional when typing it.
inline void make_recovery_key(const uint8_t random[8],char out[15]){
 uint64_t v=0;for(unsigned i=0;i<8;++i)v=(v<<8)|random[i];
 uint64_t d=v%1000000000000ull;char digits[12];
 for(int i=11;i>=0;--i){digits[i]=char('0'+d%10);d/=10;}
 unsigned k=0;for(unsigned i=0;i<12;++i){if(i&&i%4==0)out[k++]='-';out[k++]=digits[i];}out[k]=0;
}
inline bool normalize_key(const char* in,char out[13]){
 unsigned n=0;for(;*in;++in){if(*in=='-'||*in==' ')continue;if(*in<'0'||*in>'9'||n==12)return false;out[n++]=*in;}
 out[n]=0;return n==12;
}
inline bool set_recovery(Store& s,const char* key,const uint8_t salt[8]){
 char k[13];if(!normalize_key(key,k))return false;
 for(unsigned i=0;i<8;++i)s.rec_salt[i]=salt[i];
 derive(k,s.rec_salt,s.rec_hash);
 s.recovery_set=true;
 return true;
}
inline bool check_recovery(const Store& s,const char* key){
 char k[13];if(!s.recovery_set||!normalize_key(key,k))return false;
 uint8_t h[32];derive(k,s.rec_salt,h);return equal32(h,s.rec_hash);
}

// ---- the file C:\SYSTEM\USERS.TXT --------------------------------------------------------------
//   MOKI-USERS 1
//   USER JOE ADMIN <16 hex salt> <64 hex hash>
//   RECOVERY <16 hex salt> <64 hex hash>
inline char hexd(unsigned v){return char(v<10?'0'+v:'a'+v-10);}
inline int unhex(char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;}
inline size_t put(char* o,size_t at,size_t cap,const char* s){while(*s&&at+1<cap)o[at++]=*s++;return at;}
inline size_t put_hex(char* o,size_t at,size_t cap,const uint8_t* b,unsigned n){for(unsigned i=0;i<n&&at+2<cap;++i){o[at++]=hexd(b[i]>>4);o[at++]=hexd(b[i]&15);}return at;}
inline size_t serialize(const Store& s,char* out,size_t cap){
 size_t at=put(out,0,cap,"MOKI-USERS 1\n");
 for(const auto& u:s.u){if(!u.used)continue;
  at=put(out,at,cap,"USER ");at=put(out,at,cap,u.name);at=put(out,at,cap," ");at=put(out,at,cap,level_name(u.level));at=put(out,at,cap," ");
  at=put_hex(out,at,cap,u.salt,8);at=put(out,at,cap," ");at=put_hex(out,at,cap,u.hash,32);at=put(out,at,cap,"\n");}
 if(s.recovery_set){at=put(out,at,cap,"RECOVERY ");at=put_hex(out,at,cap,s.rec_salt,8);at=put(out,at,cap," ");at=put_hex(out,at,cap,s.rec_hash,32);at=put(out,at,cap,"\n");}
 if(cap)out[at<cap?at:cap-1]=0;
 return at;
}
inline bool read_hex(const char*& p,uint8_t* out,unsigned n){
 for(unsigned i=0;i<n;++i){const int a=unhex(p[0]);if(a<0)return false;const int b=unhex(p[1]);if(b<0)return false;out[i]=uint8_t(a*16+b);p+=2;}return true;
}
inline bool word(const char*& p,char* out,size_t cap){
 while(*p==' '){++p;}size_t n=0;while(*p&&*p!=' '&&*p!='\n'&&*p!='\r'){if(n+1>=cap)return false;out[n++]=*p++;}out[n]=0;return n>0;
}
// False when the file is damaged. A damaged file is never half-loaded.
inline bool parse(Store& s,const char* text,size_t n){
 Store t;clear(t);
 // Work on a NUL-terminated copy of at most 4 KiB.
 char buf[4096];if(n>=sizeof buf)return false;for(size_t i=0;i<n;++i)buf[i]=text[i];buf[n]=0;
 const char* p=buf;char w[40];
 {const char* q=p;if(!word(q,w,sizeof w)||!same(w,"MOKI-USERS"))return false;if(!word(q,w,sizeof w)||!same(w,"1"))return false;p=q;}
 for(;;){
  while(*p=='\n'||*p=='\r'||*p==' '){++p;}if(!*p)break;
  if(!word(p,w,sizeof w))return false;
  if(same(w,"USER")){
   char nm[40],lv[40];if(!word(p,nm,sizeof nm)||!word(p,lv,sizeof lv))return false;
   Level level;if(!name_ok(nm)||!parse_level(lv,level)||find(t,nm)>=0)return false;
   while(*p==' '){++p;}uint8_t salt[8],hash[32];if(!read_hex(p,salt,8))return false;while(*p==' '){++p;}if(!read_hex(p,hash,32))return false;
   bool placed=false;for(auto& u:t.u)if(!u.used){u.used=true;copy_name(u.name,nm);u.level=level;for(unsigned i=0;i<8;++i)u.salt[i]=salt[i];for(unsigned i=0;i<32;++i)u.hash[i]=hash[i];placed=true;break;}
   if(!placed)return false;
  }else if(same(w,"RECOVERY")){
   while(*p==' '){++p;}if(!read_hex(p,t.rec_salt,8))return false;while(*p==' '){++p;}if(!read_hex(p,t.rec_hash,32))return false;t.recovery_set=true;
  }else return false;
 }
 if(admins(t)==0)return false;
 s=t;return true;
}

// ---- who may touch what on drive C: --------------------------------------------------------------
//   C:\SYSTEM     everyone reads; Operators and Admins write. USERS.TXT is Admin only.
//   C:\USERS      everyone lists it; only Admins add or remove homes. A home is for its owner and Admins.
//   everything else on C: is open (C:\DOCS, C:\SHARED, ...). Other drives are not checked here.
inline const char* component(const char* p,char* out,size_t cap,const char** rest){
 while(*p=='\\'||*p=='/'){++p;}size_t n=0;
 while(*p&&*p!='\\'&&*p!='/'){if(n+1<cap)out[n++]=*p;++p;}out[n]=0;*rest=p;return out;
}
inline bool allowed(const Session* s,const char* path,bool write){
 if(!s||!s->in)return true;
 const Level lv=s->boosted?Level::Admin:s->level;
 if(lv==Level::Admin)return true;
 const char* p=path;
 if(p[0]&&p[1]==':'){if(up(p[0])!='C')return true;p+=2;}
 char a[160],b[160];const char* rest;
 component(p,a,sizeof a,&rest);
 if(!a[0])return lv!=Level::User;   // 0.66.34: the top of C: is not for a regular user to list
 if(same(a,"SYSTEM")){
  component(rest,b,sizeof b,&rest);
  if(same(b,"USERS.TXT")||same(b,"USERS.BAK"))return false;
  return !write||lv==Level::Operator;
 }
 if(same(a,"USERS")){
  component(rest,b,sizeof b,&rest);
  if(!b[0])return lv!=Level::User&&!write;   // 0.66.34: a regular user does not list who else has an account
  return same(b,s->name);
 }
 // 0.66.32: programs, games, BASIC, shared documents and Studio can be read and run by a regular user, but not changed
 if(lv==Level::User&&(same(a,"APPS")||same(a,"BASIC")||same(a,"DOCS")||same(a,"GAMES")||same(a,"PROGRAMS")||same(a,"STUDIO")))return !write;
 if(same(a,"SHARED"))return true;
 return lv!=Level::User;   // 0.66.34: any other top folder (BIN, SPARE, TEMP...) is not for a regular user

}

// ---- which Console commands need which level (0.56.0) -----------------------------------------------
// Admin: disk repair and attribute tools. Operator: the network, USB, SMB (the Dell), printer and hardware tools.
inline Level command_level(const char* w){
 static const char* const admin[]={"FORMAT","CHECKDISK","SPARE","ATTRIB","RETENTION","GROW","PERF","NIGHTLY","IMAGE"};
 static const char* const op[]={"SSH","DELL","BACKUP","WIFI","AIC","BT","USB","SMB","PRINTER","NETSCAN","DISKS","DISKINFO","PARTITIONS","PARTS","PCI","NICINFO","LEDS","TOUCHPAD","HDA","SOUND","UPDATE"};
 for(const char* a:admin)if(same(w,a))return Level::Admin;
 for(const char* o:op)if(same(w,o))return Level::Operator;
 return Level::User;
}
inline bool on_z(const char* t,bool z_current){
 while(*t=='"')++t;
 if(t[0]&&t[1]==':')return up(t[0])=='Z';
 return z_current;
}
// True when `rest` (the arguments after the command word) would change something on Z:, the Dell.
inline bool z_write(const char* word,const char* rest,bool z_current){
 static const char* const writes[]={"DEL","DELETE","ERASE","REN","RENAME","MOVE","MD","MKDIR","RD","RMDIR","COPY","XCOPY"};
 bool is=false;for(const char* x:writes)if(same(word,x))is=true;
 if(!is)return false;
 const bool copy=same(word,"COPY")||same(word,"XCOPY");
 char last[160]="";bool any=false;
 const char* p=rest;
 for(;;){
  while(*p==' '){++p;}
  if(!*p)break;
  char tok[160];size_t n=0;while(*p&&*p!=' '){if(n+1<sizeof tok)tok[n++]=*p;++p;}tok[n]=0;
  if(tok[0]=='/')continue;
  any=true;
  if(copy){for(size_t i=0;i<=n;++i)last[i]=tok[i];}
  else if(on_z(tok,z_current))return true;
 }
 if(copy)return any&&on_z(last,z_current);
 return !any&&z_current;
}

// ---- where a person's own files live ----------------------------------------------------------------
inline size_t home_path(const char* name,char* out,size_t cap){size_t at=put(out,0,cap,"C:\\USERS\\");at=put(out,at,cap,name);out[at<cap?at:cap-1]=0;return at;}
// "C:\USERS\JOE\SETTINGS.TXT", or the system copy when nobody is logged in.
inline size_t personal_file(const Session* s,const char* file,char* out,size_t cap){
 size_t at;
 if(s&&s->in){at=home_path(s->name,out,cap);at=put(out,at,cap,"\\");}else at=put(out,0,cap,"C:\\SYSTEM\\");
 at=put(out,at,cap,file);out[at<cap?at:cap-1]=0;return at;
}
constexpr const char* home_folders[]={"DOCUMENTS","PHOTOS","MUSIC"};

}
