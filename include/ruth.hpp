#pragma once
// Ruth (MOKI 64 0.27.0): what she understands. Turns a sentence ("take a letter to John",
// "show the documents I wrote on November 3rd", "what is 12 times 7") into an Intent, and turns
// dictated speech into text for Wordsmith ("dear john comma" -> "Dear John,").
//
// Named for Ruth, who designed the MOKI 64 logo.
//
// Freestanding: no library calls, no floating point, so the kernel and the host tests share it.
// Nothing here touches files, windows or the network; kernel/ruth.inc does that.
#include <stdint.h>
#include <stddef.h>
#include "ruth_about.hpp"

namespace ruth {

// ---- small text helpers ---------------------------------------------------------------------
inline unsigned len(const char* s){unsigned n=0;while(s[n])++n;return n;}
inline char low(char c){return c>='A'&&c<='Z'?char(c+32):c;}
inline char up(char c){return c>='a'&&c<='z'?char(c-32):c;}
inline bool alpha(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z');}
inline bool digit(char c){return c>='0'&&c<='9';}
inline bool eq(const char* a,const char* b){while(*a&&*b){if(low(*a)!=low(*b))return false;++a;++b;}return *a==*b;}
inline void put(char* out,unsigned cap,const char* s){unsigned i=0;while(s[i]&&i+1<cap){out[i]=s[i];++i;}out[i]=0;}
inline void cat(char* out,unsigned cap,const char* s){unsigned n=len(out);while(*s&&n+1<cap)out[n++]=*s++;out[n]=0;}
inline void cat_num(char* out,unsigned cap,uint64_t v){char t[24];unsigned k=0;do{t[k++]=char('0'+v%10);v/=10;}while(v);char r[24];unsigned j=0;while(k)r[j++]=t[--k];r[j]=0;cat(out,cap,r);}
inline bool has(const char* hay,const char* needle){   // case-insensitive substring
 const unsigned n=len(needle);if(!n)return true;
 for(const char* p=hay;*p;++p){unsigned i=0;while(i<n&&p[i]&&low(p[i])==low(needle[i]))++i;if(i==n)return true;}
 return false;
}

// ---- words ------------------------------------------------------------------------------------
// A sentence split into lower-case words. Letters, digits and ' / : . - inside a word are kept
// ("o'clock", "11/3", "3:30", "3.5", "2026-11-03", "example.com"); other punctuation separates.
constexpr unsigned max_words=64,word_len=48;
struct Words {
 char w[max_words][word_len];unsigned n=0;
 const char* operator[](unsigned i)const{return i<n?w[i]:"";}
 bool is(unsigned i,const char* s)const{return i<n&&eq(w[i],s);}
 // True when words i.. spell `phrase` ("take a letter").
 bool at(unsigned i,const char* phrase)const{
  unsigned k=i;const char* p=phrase;
  while(*p){
   while(*p==' ')++p;
   if(!*p)break;
   if(k>=n)return false;
   const char* q=w[k];while(*p&&*p!=' '&&*q){if(low(*p)!=*q)return false;++p;++q;}
   if(*q||(*p&&*p!=' '))return false;
   ++k;
  }
  return true;
 }
 unsigned count(const char* phrase)const{unsigned c=0;const char* p=phrase;while(*p){while(*p==' ')++p;if(!*p)break;++c;while(*p&&*p!=' ')++p;}return c;}
 int find(const char* phrase,unsigned from=0)const{for(unsigned i=from;i<n;++i)if(at(i,phrase))return int(i);return -1;}
 // Words from..to-1 joined with spaces.
 void join(unsigned from,unsigned to,char* out,unsigned cap)const{out[0]=0;for(unsigned i=from;i<to&&i<n;++i){if(out[0])cat(out,cap," ");cat(out,cap,w[i]);}}
 void drop(unsigned i,unsigned k=1){if(i>=n)return;if(i+k>n)k=n-i;for(unsigned j=i;j+k<n;++j)for(unsigned c=0;c<word_len;++c)w[j][c]=w[j+k][c];n-=k;}
};
inline bool keep_inside(char c){return c=='\''||c=='/'||c==':'||c=='.'||c=='-';}
inline bool keep_at(const char* s){return (keep_inside(*s)&&(alpha(s[1])||digit(s[1])))||(*s==','&&digit(s[1])&&digit(s[2])&&digit(s[3])&&!digit(s[4]));}
inline void split(const char* s,Words& out){
 out.n=0;
 while(*s&&out.n<max_words){
  while(*s&&!(alpha(*s)||digit(*s)||(uint8_t)*s>=0x80))++s;
  if(!*s)break;
  char* d=out.w[out.n];unsigned k=0;
  while(*s&&(alpha(*s)||digit(*s)||(uint8_t)*s>=0x80||keep_at(s))){
   char c=*s=='\xe2'?'\'':low(*s);           // curly apostrophes arrive as UTF-8 (e2 80 99)
   if(*s=='\xe2'&&s[1]&&s[2]){s+=3;if(k+1<word_len)d[k++]='\'';continue;}
   if(k+1<word_len)d[k++]=c;
   ++s;
  }
  while(k&&(d[k-1]=='.'||d[k-1]=='-'||d[k-1]=='\''))--k;   // "end." -> "end"
  d[k]=0;if(k)++out.n;
 }
}

// ---- numbers ---------------------------------------------------------------------------------
inline int small_number(const char* w){
 static const char* ones[]={"zero","one","two","three","four","five","six","seven","eight","nine","ten","eleven","twelve","thirteen","fourteen","fifteen","sixteen","seventeen","eighteen","nineteen"};
 for(int i=0;i<20;++i)if(eq(w,ones[i]))return i;
 static const char* tens[]={"twenty","thirty","forty","fifty","sixty","seventy","eighty","ninety"};
 for(int i=0;i<8;++i)if(eq(w,tens[i]))return 20+10*i;
 if(eq(w,"a")||eq(w,"an"))return 1;
 return -1;
}
inline int ordinal_word(const char* w){
 static const char* ord[]={"","first","second","third","fourth","fifth","sixth","seventh","eighth","ninth","tenth","eleventh","twelfth","thirteenth","fourteenth","fifteenth","sixteenth","seventeenth","eighteenth","nineteenth","twentieth"};
 for(int i=1;i<=20;++i)if(eq(w,ord[i]))return i;
 if(eq(w,"thirtieth"))return 30;
 return -1;
}
// "12", "3rd", "1st" -> the number; -1 when the word is not one.
inline int64_t plain_number(const char* w,bool* ordinal=nullptr){
 if(ordinal)*ordinal=false;
 if(!digit(w[0]))return -1;
 int64_t v=0;unsigned i=0;
 for(;digit(w[i]);++i){v=v*10+(w[i]-'0');if(v>1000000000000LL)return -1;}
 if(!w[i])return v;
 if((eq(w+i,"st")||eq(w+i,"nd")||eq(w+i,"rd")||eq(w+i,"th"))){if(ordinal)*ordinal=true;return v;}
 return -1;
}
// Reads a number starting at word i ("25", "twenty five", "a hundred", "3rd", "twenty first").
// Returns the number of words used (0 if none) and the value in v.
inline unsigned read_number(const Words& ws,unsigned i,int64_t& v,bool* ordinal=nullptr){
 bool ord=false;
 const int64_t p=plain_number(ws[i],&ord);
 if(p>=0){v=p;if(ordinal)*ordinal=ord;return 1;}
 int o=ordinal_word(ws[i]);if(o>0){v=o;if(ordinal)*ordinal=true;return 1;}
 int s=small_number(ws[i]);if(s<0)return 0;
 if((eq(ws[i],"a")||eq(ws[i],"an"))&&!(ws.is(i+1,"hundred")||ws.is(i+1,"thousand")||ws.is(i+1,"minute")||ws.is(i+1,"hour")||ws.is(i+1,"second")||ws.is(i+1,"day")||ws.is(i+1,"week")))return 0;
 unsigned used=1;int64_t total=0,cur=s;
 if(s>=20&&s%10==0){int t=small_number(ws[i+1]);if(t>0&&t<10){cur+=t;++used;}else{int od=ordinal_word(ws[i+1]);if(od>0&&od<10){cur+=od;++used;if(ordinal)*ordinal=true;}}}
 for(;;){
  if(ws.is(i+used,"hundred")){cur*=100;++used;if(ws.is(i+used,"and"))++used;int t=small_number(ws[i+used]);if(t>0){cur+=t;++used;if(t>=20&&t%10==0){int u=small_number(ws[i+used]);if(u>0&&u<10){cur+=u;++used;}}}continue;}
  if(ws.is(i+used,"thousand")){total+=cur*1000;cur=0;++used;int t=small_number(ws[i+used]);if(t>0){cur=t;++used;}continue;}
  break;
 }
 v=total+cur;if(ordinal&&!*ordinal)*ordinal=false;return used;
}

// ---- dates -------------------------------------------------------------------------------------
// Days are counted from 1970-01-01 in local time.
inline int64_t days_from_civil(int64_t y,unsigned m,unsigned d){
 y-=m<=2;const int64_t era=(y>=0?y:y-399)/400;const unsigned yoe=unsigned(y-era*400);
 const unsigned doy=(153*(m+(m>2?-3:9))+2)/5+d-1;const unsigned doe=yoe*365+yoe/4-yoe/100+doy;
 return era*146097+int64_t(doe)-719468;
}
struct Civil{int y;unsigned m,d;};
inline Civil civil_from_days(int64_t z){
 z+=719468;const int64_t era=(z>=0?z:z-146096)/146097;const unsigned doe=unsigned(z-era*146097);
 const unsigned yoe=(doe-doe/1460+doe/36524-doe/146096)/365;const int64_t y=int64_t(yoe)+era*400;
 const unsigned doy=doe-(365*yoe+yoe/4-yoe/100);const unsigned mp=(5*doy+2)/153;
 const unsigned d=doy-(153*mp+2)/5+1;const unsigned m=mp<10?mp+3:mp-9;
 return {int(y+(m<=2)),m,d};
}
inline unsigned weekday(int64_t day){int64_t w=(day+4)%7;if(w<0)w+=7;return unsigned(w);}   // 0 Sunday
inline unsigned month_days(int y,unsigned m){static const unsigned d[]={31,28,31,30,31,30,31,31,30,31,30,31};return d[m-1]+(m==2&&((y%4==0&&y%100!=0)||y%400==0));}
inline const char* month_name(unsigned m){static const char* n[]={"January","February","March","April","May","June","July","August","September","October","November","December"};return m>=1&&m<=12?n[m-1]:"";}
inline const char* day_name(unsigned w){static const char* n[]={"Sunday","Monday","Tuesday","Wednesday","Thursday","Friday","Saturday"};return n[w%7];}
inline int month_word(const char* w,bool loose){
 static const char* full[]={"january","february","march","april","may","june","july","august","september","october","november","december"};
 static const char* abbr[]={"jan","feb","mar","apr","may","jun","jul","aug","sep","oct","nov","dec"};
 for(int i=0;i<12;++i)if(eq(w,full[i]))return i+1;
 if(loose){for(int i=0;i<12;++i)if(eq(w,abbr[i]))return i+1;if(eq(w,"sept"))return 9;}
 return 0;
}
inline int weekday_word(const char* w){
 static const char* n[]={"sunday","monday","tuesday","wednesday","thursday","friday","saturday"};
 for(int i=0;i<7;++i){if(eq(w,n[i]))return i;char p[16];put(p,sizeof p,n[i]);unsigned k=len(p);if(k+1<sizeof p){p[k]='s';p[k+1]=0;if(eq(w,p))return i;}}
 return -1;
}
// A span of days [from,to). Empty when from>=to.
struct Range{int64_t from=0,to=0;bool set=false;};
// "the 3rd 2026" etc.: day d of month m; a month/day with no year means the latest one not in the future.
inline int64_t pick_day(int64_t today,int y,unsigned m,unsigned d,bool year_given){
 const Civil t=civil_from_days(today);
 if(!year_given){y=t.y;if(days_from_civil(y,m,1)>today)--y;}
 if(d<1||d>month_days(y,m))return -1;
 int64_t day=days_from_civil(y,m,d);
 if(!year_given&&day>today)day=days_from_civil(y-1,m,d<=month_days(y-1,m)?d:month_days(y-1,m));
 return day;
}
// Reads one date expression at word i. Returns words used, or 0.
inline unsigned read_date(const Words& ws,unsigned i,int64_t today,Range& r){
 const Civil t=civil_from_days(today);
 auto one=[&](int64_t a,int64_t b){r.from=a;r.to=b;r.set=true;};
 if(ws.is(i,"today")){one(today,today+1);return 1;}
 if(ws.is(i,"yesterday")){one(today-1,today);return 1;}
 if(ws.at(i,"the day before yesterday")){one(today-2,today-1);return 4;}
 const unsigned wd=weekday(today);
 if(ws.at(i,"this week")){one(today-wd,today+1);return 2;}
 if(ws.at(i,"last week")||ws.at(i,"the last week")){unsigned k=ws.at(i,"the last week")?3:2;one(today-wd-7,today-wd);return k;}
 if(ws.at(i,"this month")){one(days_from_civil(t.y,t.m,1),today+1);return 2;}
 if(ws.at(i,"last month")){int y=t.y;unsigned m=t.m-1;if(!m){m=12;--y;}one(days_from_civil(y,m,1),days_from_civil(t.y,t.m,1));return 2;}
 if(ws.at(i,"this year")){one(days_from_civil(t.y,1,1),today+1);return 2;}
 if(ws.at(i,"last year")){one(days_from_civil(t.y-1,1,1),days_from_civil(t.y,1,1));return 2;}
 // "3 days ago", "a week ago", "the past 5 days", "the last 2 weeks"
 {unsigned k=i;bool span=false;if(ws.is(k,"the"))++k;if(ws.is(k,"past")||ws.is(k,"last")){span=true;++k;}
  int64_t n=0;unsigned used=read_number(ws,k,n);
  if(used&&n>0&&n<100000){
   unsigned u=k+used;int64_t mult=0;
   if(ws.is(u,"day")||ws.is(u,"days"))mult=1;else if(ws.is(u,"week")||ws.is(u,"weeks"))mult=7;else if(ws.is(u,"month")||ws.is(u,"months"))mult=30;
   if(mult){
    if(!span&&ws.is(u+1,"ago")){one(today-n*mult,today-n*mult+1);if(mult>1)r.to=today-n*mult+mult;return u+2-i;}
    if(span){one(today-n*mult+1,today+1);return u+1-i;}
   }
  }
 }
 // weekday names: "monday", "last monday", "on friday"
 {unsigned k=i;bool last=false;if(ws.is(k,"last")){last=true;++k;}else if(ws.is(k,"this"))++k;
  const int w=weekday_word(ws[k]);
  if(w>=0){int64_t back=(int64_t(wd)-w+7)%7;if(last&&!back)back=7;one(today-back,today-back+1);return k+1-i;}
 }
 // numeric forms: 11/3, 11/3/2026, 11/3/26, 2026-11-03
 {const char* s=ws[i];int part[3]={0,0,0};unsigned np=0;unsigned digits[3]={0,0,0};char sep=0;bool ok=digit(s[0]);
  for(unsigned k=0;s[k]&&ok;++k){if(digit(s[k])){part[np]=part[np]*10+(s[k]-'0');++digits[np];if(digits[np]>4)ok=false;}else if((s[k]=='/'||s[k]=='-')&&np<2&&(!sep||sep==s[k])){sep=s[k];++np;}else ok=false;}
  if(ok&&np>=1&&sep){
   int y=0;unsigned m,d;bool yg=false;
   if(sep=='-'&&np==2&&digits[0]==4){y=part[0];m=unsigned(part[1]);d=unsigned(part[2]);yg=true;}
   else {m=unsigned(part[0]);d=unsigned(part[1]);if(np==2){y=part[2];if(digits[2]<=2)y+=2000;yg=true;}}
   if(m>=1&&m<=12&&d>=1&&d<=31){const int64_t day=pick_day(today,y,m,d,yg);if(day>=0){one(day,day+1);return 1;}}
  }
 }
 // "november 3rd (2026)", "nov 3", "november the 3rd", "in november (2026)", "november"
 {unsigned k=i;if(ws.is(k,"in")||ws.is(k,"during"))++k;
  const int m=month_word(ws[k],true);
  if(m&&!(eq(ws[k],"may")&&!(digit(ws[k+1][0])||ordinal_word(ws[k+1])>0||ws.is(k+1,"the"))&&k==i&&!(ws.is(i-1,"in")||ws.is(i-1,"on")||ws.is(i-1,"from")||ws.is(i-1,"during")||ws.is(i-1,"since")||ws.is(i-1,"before")||ws.is(i-1,"after")))){
   unsigned u=k+1;if(ws.is(u,"the"))++u;
   int64_t d=0;unsigned used=read_number(ws,u,d);
   if(used&&d>=1&&d<=31){
    u+=used;int64_t y=0;bool yg=false;if(ws.is(u,"of"))++u;
    if(plain_number(ws[u])>=1980&&plain_number(ws[u])<=2107){y=plain_number(ws[u]);yg=true;++u;}
    const int64_t day=pick_day(today,int(y),unsigned(m),unsigned(d),yg);
    if(day>=0){one(day,day+1);return u-i;}
   }
   // the whole month
   int y=t.y;bool yg=false;unsigned u2=k+1;
   if(plain_number(ws[u2])>=1980&&plain_number(ws[u2])<=2107){y=int(plain_number(ws[u2]));yg=true;++u2;}
   if(!yg&&days_from_civil(y,unsigned(m),1)>today)--y;
   one(days_from_civil(y,unsigned(m),1),days_from_civil(y,unsigned(m),1)+month_days(y,unsigned(m)));return u2-i;
  }
 }
 // "3rd of november", "the 3rd (of november)", "the 3rd" = this month
 {unsigned k=i;if(ws.is(k,"the"))++k;
  int64_t d=0;bool ord=false;unsigned used=read_number(ws,k,d,&ord);
  if(used&&ord&&d>=1&&d<=31){
   unsigned u=k+used;if(ws.is(u,"of"))++u;
   const int m=month_word(ws[u],true);
   if(m){++u;int64_t y=0;bool yg=false;if(plain_number(ws[u])>=1980&&plain_number(ws[u])<=2107){y=plain_number(ws[u]);yg=true;++u;}
    const int64_t day=pick_day(today,int(y),unsigned(m),unsigned(d),yg);if(day>=0){one(day,day+1);return u-i;}}
   else {const int64_t day=pick_day(today,t.y,t.m,unsigned(d),false);if(day>=0){one(day,day+1);return k+used-i;}}
  }
 }
 return 0;
}
// Finds a date anywhere in the words, with since / before / after / between. Marks used words.
inline bool find_date(const Words& ws,int64_t today,Range& r,bool* used_words){
 for(unsigned i=0;i<ws.n;++i){
  unsigned k=i;enum{ON,SINCE,BEFORE,AFTER,BETWEEN}mode=ON;
  if(ws.is(k,"since")){mode=SINCE;++k;}else if(ws.is(k,"before")){mode=BEFORE;++k;}else if(ws.is(k,"after")){mode=AFTER;++k;}
  else if(ws.is(k,"between")){mode=BETWEEN;++k;}else if(ws.is(k,"on")||ws.is(k,"from")||ws.is(k,"during"))++k;
  Range a;const unsigned u=read_date(ws,k,today,a);
  if(!u)continue;
  unsigned end=k+u;
  switch(mode){
   case ON:r=a;break;
   case SINCE:r.from=a.from;r.to=today+1;r.set=true;break;
   case BEFORE:r.from=-1000000;r.to=a.from;r.set=true;break;
   case AFTER:r.from=a.to;r.to=today+1;r.set=true;break;
   case BETWEEN:{Range b;unsigned k2=end;if(ws.is(k2,"and"))++k2;const unsigned u2=read_date(ws,k2,today,b);r.from=a.from;r.to=u2?b.to:a.to;r.set=true;if(u2)end=k2+u2;break;}
  }
  if(used_words)for(unsigned j=i;j<end&&j<max_words;++j)used_words[j]=true;
  return true;
 }
 return false;
}
// "November 3, 2026" / "November 2026" / "the last 7 days" as text, for Ruth's replies.
inline void range_text(const Range& r,int64_t today,char* out,unsigned cap){
 out[0]=0;
 auto date=[&](int64_t day){const Civil c=civil_from_days(day);cat(out,cap,month_name(c.m));cat(out,cap," ");cat_num(out,cap,c.d);cat(out,cap,", ");cat_num(out,cap,uint64_t(c.y));};
 if(r.to-r.from==1){
  if(r.from==today){cat(out,cap,"today");return;}
  if(r.from==today-1){cat(out,cap,"yesterday");return;}
  cat(out,cap,day_name(weekday(r.from)));cat(out,cap,", ");date(r.from);return;
 }
 if(r.from<-900000){cat(out,cap,"before ");date(r.to);return;}
 const Civil a=civil_from_days(r.from);
 if(a.d==1&&r.to-r.from==int64_t(month_days(a.y,a.m))){cat(out,cap,month_name(a.m));cat(out,cap," ");cat_num(out,cap,uint64_t(a.y));return;}
 if(r.to==today+1){cat(out,cap,"since ");date(r.from);return;}
 cat(out,cap,"from ");date(r.from);cat(out,cap," to ");date(r.to-1);
}

// ---- programs ----------------------------------------------------------------------------------
enum App:uint8_t{APP_NONE,APP_WORDSMITH,APP_BOOKKEEPER,APP_CALCULATOR,APP_BROWSER,APP_FILES,APP_NETWORK,APP_CONTROL,APP_CONSOLE,APP_RUTH};
inline const char* app_name(App a){
 switch(a){case APP_WORDSMITH:return "Wordsmith";case APP_BOOKKEEPER:return "Bookkeeper";case APP_CALCULATOR:return "Calculator";case APP_BROWSER:return "the Browser";
  case APP_FILES:return "Files";case APP_NETWORK:return "My Network";case APP_CONTROL:return "the Control Panel";case APP_CONSOLE:return "the Console";case APP_RUTH:return "Ruth";default:return "";}
}
// Reads a program name at word i (after "the", "my"). Returns words used.
inline unsigned read_app(const Words& ws,unsigned i,App& a){
 unsigned k=i;while(ws.is(k,"the")||ws.is(k,"my")||ws.is(k,"a"))++k;
 struct N{const char* p;App a;};
 static const N names[]={
  {"word processor",APP_WORDSMITH},{"wordsmith",APP_WORDSMITH},{"word smith",APP_WORDSMITH},{"tuey",APP_WORDSMITH},{"typewriter",APP_WORDSMITH},{"writer",APP_WORDSMITH},
  {"bookkeeper",APP_BOOKKEEPER},{"book keeper",APP_BOOKKEEPER},{"spreadsheet",APP_BOOKKEEPER},{"spread sheet",APP_BOOKKEEPER},{"ledger",APP_BOOKKEEPER},
  {"calculator",APP_CALCULATOR},{"calc",APP_CALCULATOR},
  {"web browser",APP_BROWSER},{"browser",APP_BROWSER},{"internet",APP_BROWSER},{"web",APP_BROWSER},
  {"file manager",APP_FILES},{"files",APP_FILES},{"explorer",APP_FILES},{"computer",APP_FILES},{"navigator",APP_FILES},
  {"network",APP_NETWORK},{"control panel",APP_CONTROL},{"settings",APP_CONTROL},{"clock settings",APP_CONTROL},
  {"command prompt",APP_CONSOLE},{"command line",APP_CONSOLE},{"console",APP_CONSOLE},{"terminal",APP_CONSOLE},{"ruth",APP_RUTH}};
 for(const auto& n:names)if(ws.at(k,n.p)){const unsigned c=ws.count(n.p);if(k+c==ws.n||ws.is(k+c,"please")||ws.is(k+c,"window")||ws.is(k+c,"program")||ws.is(k+c,"app")){a=n.a;unsigned e=k+c;if(ws.is(e,"window")||ws.is(e,"program")||ws.is(e,"app"))++e;return e-i;}}
 return 0;
}

// ---- what Ruth was asked ------------------------------------------------------------------------
enum Kind:uint8_t{
 K_NONE,K_ABOUT,K_HELP,K_GREETING,K_THANKS,K_WHO,K_STOP,K_REPEAT,
 K_LETTER,K_MEMO,K_DICTATE,K_DICTATE_STOP,K_NEW_DOC,
 K_FIND,K_OPEN_RESULT,K_OPEN_LAST,K_OPEN_NAME,K_LAUNCH,K_CLOSE,
 K_TIME,K_DATE,K_MATH,K_WEB_SEARCH,K_WEB_GO,
 K_REMIND,K_LIST_REMINDERS,K_CANCEL_REMINDERS,K_NOTE,K_SHOW_NOTES,
 K_SAVE,K_PRINT,K_READ_BACK,K_SIGN,K_BACKUP,K_COPY_TO_B,K_FREE_SPACE,K_SCAN_NETWORK,
 K_VOICE_ON,K_VOICE_OFF,K_MY_NAME,K_RUTH_SETTINGS,
 // 0.28.1: the search path
 K_PATH_SHOW,K_PATH_ADD,K_PATH_REMOVE,K_PATH_RESET,K_PATH_CLEAR,K_PATH_SETTINGS,
 // the 0.27.0 lexicon: conversions, dates and holidays, money, writing help, fun and facts
 K_CONVERT,K_DAYS_UNTIL,K_DAY_OF,K_DATE_OFFSET,K_TIME_UNTIL,K_TIP,K_SPLIT,K_WORD_COUNT,K_INSERT,
 K_COIN,K_DICE,K_PICK_NUMBER,K_JOKE,K_VERSION,K_IP,K_WHAT_NAME,K_WHAT_ADDRESS,K_DEFINE,K_YES,K_NO,K_BYE,
 K_LEXICON,  // 0.28.5: "open your lexicon" (the file of extra words Joe can edit)
 K_ASK_AI,    // 0.28.9: "ask ChatGPT ..." (Intent::text is the question)
 K_REMEMBER,  // 0.28.9: "remember that answer": keep the last ChatGPT answer in her lexicon
 K_EDIT,     // 0.28.4: a Wordsmith command (undo, find, erase a line...); Intent::edit says which
 K_QUESTION   // a question she cannot answer (she offers to look it up)
};
// What K_EDIT asks Wordsmith to do. number: how many words/lines (default 1); text: what to find;
// name: what to put in its place.
enum EditCmd:uint8_t{
 E_NONE,E_UNDO,E_REDO,E_FIND,E_FIND_NEXT,E_FIND_PREV,E_REPLACE,E_REPLACE_ALL,
 E_ERASE_LINE,E_DEL_WORDS_BACK,E_DEL_WORDS_FWD,E_DEL_SENTENCE,E_DEL_PARAGRAPH,
 E_SELECT_ALL,E_COPY,E_CUT,E_PASTE,E_BOLD,E_ITALIC,E_UNDERLINE,E_BIGGER,E_SMALLER,E_TOP,E_END,
 E_SORT_UP,E_SORT_DOWN,E_INS_ROW,E_INS_COL,E_DEL_ROW,E_DEL_COL,   // 0.28.7: Bookkeeper only
 E_GOTO,E_PUT,E_CLEAR_CELLS,E_TOTAL,E_READ_CELL,E_FORMAT           // 0.28.8: cells, totals and looks
};
// What E_FORMAT does (Intent::sub); Intent::arg is a colour's palette number.
enum SheetFmt:uint8_t{SF_NONE,SF_CURRENCY,SF_PERCENT,SF_COMMA,SF_NUMBER,SF_GENERAL,SF_MORE_DEC,SF_LESS_DEC,SF_LEFT,SF_CENTER,SF_RIGHT,
 SF_WIDER,SF_NARROWER,SF_FIT,SF_TEXT_COLOR,SF_FILL_COLOR,SF_CLEAR_FMT};
constexpr int sheet_rows=2048,sheet_cols=64;   // Bookkeeper's size
enum DocType:uint8_t{DT_DOCUMENTS,DT_SHEETS,DT_ALL};
enum DateField:uint8_t{DF_ANY,DF_CREATED,DF_MODIFIED};
struct MathTok{uint8_t kind;char text[24];};   // kind: 'n' number, '+' '-' '*' '/' '^' '(' ')', 'f' function (text: sqrt square cube), '%' percent-of
struct Intent{
 Kind kind=K_NONE;
 EditCmd edit=E_NONE;
 App app=APP_NONE;
 char text[256]{};        // free text: note, search words, reminder, sign-off name, letter recipient
 char name[128]{};        // a file name ("save as Smith letter", "named budget")
 char contains[96]{};     // find: words the file must contain
 char drive=0;            // 'B' or 'C' when said
 int64_t number=0;        // open number N
 Range when;              // find: the dates
 DocType type=DT_DOCUMENTS;DateField field=DF_ANY;
 int64_t delay=0;         // reminder: seconds from now (when > 0)
 int64_t at_day=-1;int at_minute=-1;   // reminder at a clock time (local)
 MathTok math[32]{};unsigned math_n=0;
 // the 0.27.0 lexicon
 char value[32]{};        // a number as said ("5", "2.5", "-40")
 int16_t unit_from=-1,unit_to=-1;   // conversions: rows of units[]
 int64_t day=-1;          // a day (dates and holidays)
 char what[64]{};         // what the day is called ("Christmas", "November 3")
 int64_t lo=0,hi=0;       // a range of numbers; dice: how many
 // 0.28.8: cells in a sheet. has_range: r1..r2, c1..c2 are zero-based (a whole column spans every row).
 bool has_range=false;int16_t r1=0,c1=0,r2=0,c2=0;uint8_t sub=0,arg=0;
};

// ---- units (conversions) ----------------------------------------------------------------------
// kind: 0 length (metres), 1 weight (kilograms), 2 volume (litres), 3 temperature, 4 speed (km/h).
// names: what people say, most specific first, separated by |.
struct Unit{const char* names;uint8_t kind;const char* factor;const char* one;const char* many;};
constexpr Unit units[]={
 {"millimeters|millimetres|millimeter|millimetre|mm",0,"0.001","millimeter","millimeters"},
 {"centimeters|centimetres|centimeter|centimetre|cm",0,"0.01","centimeter","centimeters"},
 {"kilometers|kilometres|kilometer|kilometre|km|kms",0,"1000","kilometer","kilometers"},
 {"meters|metres|meter|metre|m",0,"1","meter","meters"},
 {"inches|inch|in",0,"0.0254","inch","inches"},
 {"feet|foot|ft",0,"0.3048","foot","feet"},
 {"yards|yard|yd",0,"0.9144","yard","yards"},
 {"miles|mile|mi",0,"1609.344","mile","miles"},
 {"milligrams|milligram|mg",1,"0.000001","milligram","milligrams"},
 {"kilograms|kilogram|kilos|kilo|kg|kgs",1,"1","kilogram","kilograms"},
 {"grams|gram|g",1,"0.001","gram","grams"},
 {"fluid ounces|fluid ounce|fl oz",2,"0.0295735295625","fluid ounce","fluid ounces"},
 {"ounces|ounce|oz",1,"0.028349523125","ounce","ounces"},
 {"pounds|pound|lbs|lb",1,"0.45359237","pound","pounds"},
 {"stones|stone",1,"6.35029318","stone","stone"},
 {"tons|ton",1,"907.18474","ton","tons"},
 {"teaspoons|teaspoon|tsp",2,"0.00492892159375","teaspoon","teaspoons"},
 {"tablespoons|tablespoon|tbsp",2,"0.01478676478125","tablespoon","tablespoons"},
 {"cups|cup",2,"0.2365882365","cup","cups"},
 {"pints|pint|pt",2,"0.473176473","pint","pints"},
 {"quarts|quart|qt",2,"0.946352946","quart","quarts"},
 {"gallons|gallon|gal",2,"3.785411784","gallon","gallons"},
 {"milliliters|millilitres|milliliter|millilitre|ml",2,"0.001","milliliter","milliliters"},
 {"liters|litres|liter|litre|l",2,"1","liter","liters"},
 {"degrees fahrenheit|degree fahrenheit|fahrenheit|f",3,"F","degree Fahrenheit","degrees Fahrenheit"},
 {"degrees celsius|degree celsius|degrees centigrade|celsius|centigrade|c",3,"C","degree Celsius","degrees Celsius"},
 {"kelvin|kelvins|k",3,"K","kelvin","kelvin"},
 {"miles per hour|miles an hour|mph",4,"1.609344","mile per hour","miles per hour"},
 {"kilometers per hour|kilometres per hour|kilometers an hour|kph|km/h",4,"1","kilometer per hour","kilometers per hour"},
};
constexpr int unit_count=int(sizeof units/sizeof units[0]);
// Reads a unit name at word i (single letters only when `short_ok`). Returns words used.
inline unsigned read_unit(const Words& ws,unsigned i,int& unit,bool short_ok){
 unsigned k=i;if(ws.is(k,"a")||ws.is(k,"an")||ws.is(k,"the"))++k;
 unsigned best=0;
 for(int u=0;u<unit_count;++u){
  const char* p=units[u].names;
  while(*p){
   char name[32];unsigned n=0;while(*p&&*p!='|'&&n+1<sizeof name)name[n++]=*p++;name[n]=0;if(*p=='|')++p;
   if(!short_ok&&n<=2&&!eq(name,"km")&&!eq(name,"mm")&&!eq(name,"cm")&&!eq(name,"kg")&&!eq(name,"oz")&&!eq(name,"lb")&&!eq(name,"ml")&&!eq(name,"mi")&&!eq(name,"ft")&&!eq(name,"in")&&!eq(name,"qt")&&!eq(name,"pt")&&!eq(name,"yd")&&!eq(name,"mg"))continue;
   const unsigned c=ws.count(name);
   if(c>best&&ws.at(k,name)){best=c;unit=u;}
  }
 }
 return best?k+best-i:0;
}
// A number as text: "5", "2.5", "1,250", "-40", "five", "twenty five", "a", "half", "one and a half".
inline unsigned read_value(const Words& ws,unsigned i,char* out,unsigned cap){
 out[0]=0;const char* w=ws[i];
 if(digit(w[0])||((w[0]=='-'||w[0]=='.')&&digit(w[1]))){
  unsigned n=0;for(unsigned c=0;w[c];++c){if(digit(w[c])||w[c]=='.'||(c==0&&w[c]=='-')){if(n+1<cap)out[n++]=w[c];}else if(w[c]!=',')return 0;}
  out[n]=0;return 1;
 }
 if(eq(w,"minus")||eq(w,"negative")){unsigned u=read_value(ws,i+1,out+1,cap-1);if(!u)return 0;out[0]='-';return u+1;}
 if(eq(w,"half")||ws.at(i,"a half")){put(out,cap,"0.5");return eq(w,"half")?1:2;}
 int64_t v=0;const unsigned u=read_number(ws,i,v);
 if(!u)return 0;
 out[0]=0;cat_num(out,cap,uint64_t(v));
 if(ws.at(i+u,"and a half")){cat(out,cap,".5");return u+3;}
 if(ws.is(i+u,"point")){unsigned k=i+u+1;bool any=false;while(k<ws.n){const int d=small_number(ws[k]);if(d<0||d>9)break;if(!any)cat(out,cap,".");char dd[2]={char('0'+d),0};cat(out,cap,dd);any=true;++k;}if(any)return k-i;}
 return u;
}

// ---- holidays (US) ---------------------------------------------------------------------------------
inline int64_t nth_weekday(int y,unsigned m,unsigned wd,unsigned n){   // n-th weekday wd of a month (n=5: the last)
 if(n==5){const int64_t last=days_from_civil(y,m,month_days(y,m));return last-int64_t((weekday(last)+7-wd)%7);}
 const int64_t first=days_from_civil(y,m,1);return first+int64_t((wd+7-weekday(first))%7)+7*int64_t(n-1);
}
inline int64_t easter(int y){
 const int a=y%19,b=y/100,c=y%100,d=b/4,e=b%4,f=(b+8)/25,g=(b-f+1)/3,h=(19*a+b-d-g+15)%30,i=c/4,k=c%4,l=(32+2*e+2*i-h-k)%7,m=(a+11*h+22*l)/451;
 const unsigned month=unsigned((h+l-7*m+114)/31),day=unsigned((h+l-7*m+114)%31+1);
 return days_from_civil(y,month,day);
}
struct Holiday{const char* names;const char* title;unsigned m,d;uint8_t rule;};   // rule: 0 fixed, else computed
constexpr Holiday holidays[]={
 {"christmas eve",          "Christmas Eve",12,24,0},
 {"christmas day|christmas|xmas","Christmas",12,25,0},
 {"new year's eve|new years eve|new year eve","New Year's Eve",12,31,0},
 {"new year's day|new years day|new year's|new years|new year","New Year's Day",1,1,0},
 {"valentine's day|valentines day|valentine's|valentines","Valentine's Day",2,14,0},
 {"saint patrick's day|st patrick's day|st. patrick's day|st patricks day|saint patricks day|patrick's day","St. Patrick's Day",3,17,0},
 {"independence day|the fourth of july|fourth of july|july fourth|the 4th of july|4th of july","Independence Day",7,4,0},
 {"halloween","Halloween",10,31,0},
 {"veterans day|veteran's day|veterans' day","Veterans Day",11,11,0},
 {"groundhog day","Groundhog Day",2,2,0},
 {"thanksgiving day|thanksgiving","Thanksgiving",11,0,1},
 {"easter sunday|easter","Easter",0,0,2},
 {"mother's day|mothers day","Mother's Day",5,0,3},
 {"father's day|fathers day","Father's Day",6,0,4},
 {"memorial day","Memorial Day",5,0,5},
 {"labor day|labour day","Labor Day",9,0,6},
 {"martin luther king day|martin luther king jr day|mlk day","Martin Luther King Jr. Day",1,0,7},
 {"presidents day|president's day|presidents' day|washington's birthday","Presidents' Day",2,0,8},
};
inline int64_t holiday_day(const Holiday& h,int y){
 switch(h.rule){
  case 0:return days_from_civil(y,h.m,h.d);case 1:return nth_weekday(y,11,4,4);case 2:return easter(y);
  case 3:return nth_weekday(y,5,0,2);case 4:return nth_weekday(y,6,0,3);case 5:return nth_weekday(y,5,1,5);
  case 6:return nth_weekday(y,9,1,1);case 7:return nth_weekday(y,1,1,3);case 8:return nth_weekday(y,2,1,3);
 }
 return 0;
}
// A holiday at word i: the next one (today counts), or the last one when `past`. Returns words used.
inline unsigned read_holiday(const Words& ws,unsigned i,int64_t today,bool past,int64_t& day,char* title,unsigned cap){
 unsigned k=i;if(ws.is(k,"this")||ws.is(k,"next")||ws.is(k,"last"))++k;
 const bool last=ws.is(i,"last");if(last)past=true;
 for(const auto& h:holidays){
  const char* p=h.names;
  while(*p){
   char name[48];unsigned n=0;while(*p&&*p!='|'&&n+1<sizeof name)name[n++]=*p++;name[n]=0;if(*p=='|')++p;
   if(!ws.at(k,name))continue;
   const int y=civil_from_days(today).y;
   int64_t d=holiday_day(h,y);
   if(past){if(d>today||(last&&d==today))d=holiday_day(h,y-1);}
   else if(d<today)d=holiday_day(h,y+1);
   day=d;put(title,cap,h.title);return k+ws.count(name)-i;
  }
 }
 return 0;
}
// A day ahead (or behind, with `past`): a holiday, tomorrow, a date, a weekday. Returns words used.
inline unsigned read_day(const Words& ws,unsigned i,int64_t today,bool past,int64_t& day,char* title,unsigned cap){
 title[0]=0;
 if(const unsigned u=read_holiday(ws,i,today,past,day,title,cap))return u;
 if(ws.is(i,"tomorrow")){day=today+1;put(title,cap,"tomorrow");return 1;}
 if(ws.is(i,"today")){day=today;put(title,cap,"today");return 1;}
 unsigned k=i;if(ws.is(k,"next")&&weekday_word(ws[k+1])>=0){const int w=weekday_word(ws[k+1]);int64_t ahead=(w+7-int64_t(weekday(today)))%7;if(!ahead)ahead=7;day=today+ahead;put(title,cap,day_name(unsigned(w)));return 2;}
 Range r;const unsigned u=read_date(ws,i,today,r);
 if(!u||r.to-r.from!=1)return 0;
 day=r.from;
 bool year=false,wd=false;for(unsigned j=i;j<i+u;++j){if(plain_number(ws[j])>=1980)year=true;if(weekday_word(ws[j])>=0)wd=true;for(const char* c=ws[j];*c;++c)if(*c=='/'&&c[1]&&ws[j][0])year=year||false;}
 if(!past&&!year&&day<today){
  if(wd)day+=7;
  else {const Civil c=civil_from_days(day);int64_t next=days_from_civil(c.y+1,c.m,c.d<=month_days(c.y+1,c.m)?c.d:month_days(c.y+1,c.m));
   // read_date picked last year's date for one that is still to come this year
   const int64_t same=days_from_civil(civil_from_days(today).y,c.m,c.d<=month_days(civil_from_days(today).y,c.m)?c.d:1);
   day=same>=today?same:next;}
 }
 if(wd){put(title,cap,day_name(weekday(day)));}
 else {const Civil c=civil_from_days(day);put(title,cap,month_name(c.m));cat(title,cap," ");cat_num(title,cap,c.d);}
 return u;
}

inline unsigned read_when(const Words& ws,unsigned i,int64_t today,int now_minute,Intent& in);
// The 0.27.0 lexicon. Returns true when it understood the sentence.
inline bool understand_more(const Words& ws,int64_t today,int now_minute,Intent& in){
 auto only=[&](const char* p){return ws.at(0,p)&&ws.count(p)==ws.n;};
 // -- goodbyes, yes and no
 {static const char* bye[]={"goodbye","good bye","bye","bye bye","good night","goodnight","see you later","see you","talk to you later","i'm done","that's all for now","i'm going to bed","night night"};
  for(const char* p:bye)if(only(p)){in.kind=K_BYE;put(in.text,sizeof in.text,p);return true;}
  static const char* yes[]={"yes","yeah","yep","yes please","sure","ok","okay","go ahead","please do","do it","yes do","yes ruth","sure thing","alright","all right","please"};
  for(const char* p:yes)if(only(p)){in.kind=K_YES;return true;}
  static const char* no[]={"no","nope","no thanks","no thank you","don't","do not","not now","nah"};
  for(const char* p:no)if(only(p)){in.kind=K_NO;return true;}
  // looser: "yes please look it up", "sure go ahead", "no don't bother" (short sentences only;
  // "yes take a letter" is left to the rest of understand(), which reads it without the "yes")
  static const char* yes_lead[]={"yes","yeah","yep","yup","sure","absolutely","definitely","certainly","please","alright"};
  static const char* yes_any[]={"look it up","go ahead","search for it","search it","do that","go for it","find out","please do"};
  static const char* no_lead[]={"no","nope","nah"};
  if(ws.n<=7){
   for(const char* p:no_lead)if(ws.is(0,p)){in.kind=K_NO;return true;}
   for(const char* p:yes_any)if(ws.find(p)>=0&&ws.find("don't")<0&&ws.find("not")<0){in.kind=K_YES;return true;}
   for(const char* p:yes_lead)if(ws.is(0,p)&&ws.n<=3){in.kind=K_YES;return true;}
  }}
 // -- facts
 if(only("what's my name")||only("what is my name")||only("whats my name")||only("who am i")||only("do you know my name")){in.kind=K_WHAT_NAME;return true;}
 if(only("what's my address")||only("what is my address")||only("whats my address")||only("where do i live")){in.kind=K_WHAT_ADDRESS;return true;}
 if(only("what version is this")||only("what version are you")||only("which version is this")||only("what version of moki is this")||only("what version")||only("about moki")||only("about moki 64")){in.kind=K_VERSION;return true;}
 if(ws.find("ip")>=0&&ws.find("address")>=0&&(ws.is(0,"what's")||ws.is(0,"what")||ws.is(0,"whats")||ws.is(0,"show")||ws.is(0,"tell"))){in.kind=K_IP;return true;}
 // -- fun
 if(ws.find("joke")>=0&&(ws.is(0,"tell")||ws.is(0,"say")||ws.is(0,"know")||ws.at(0,"do you know")||ws.at(0,"got")||ws.at(0,"another")||ws.at(0,"give")||ws.n<=2)){in.kind=K_JOKE;return true;}
 if(ws.find("make me laugh")>=0){in.kind=K_JOKE;return true;}
 if((ws.find("flip")>=0||ws.find("toss")>=0)&&ws.find("coin")>=0){in.kind=K_COIN;return true;}
 if(only("heads or tails")){in.kind=K_COIN;return true;}
 if(ws.find("roll")>=0&&(ws.find("die")>=0||ws.find("dice")>=0||ws.find("a die")>=0)){
  in.kind=K_DICE;in.hi=1;for(unsigned i=0;i<ws.n;++i){int64_t v=0;if(read_number(ws,i,v)&&!(ws.is(i,"a")||ws.is(i,"an"))&&v>=1&&v<=10){in.hi=v;break;}}
  if(ws.find("dice")>=0&&in.hi==1&&ws.find("a dice")<0)in.hi=2;
  return true;}
 if((ws.at(0,"pick a number")||ws.at(0,"choose a number")||ws.at(0,"give me a number")||ws.at(0,"pick a random number")||ws.at(0,"give me a random number")||ws.at(0,"random number"))){
  in.kind=K_PICK_NUMBER;in.lo=1;in.hi=10;const int b=ws.find("between"),f=ws.find("from");const int at=b>=0?b:f;
  if(at>=0){int64_t a=0,c=0;unsigned k=unsigned(at)+1;const unsigned u=read_number(ws,k,a);if(u){k+=u;if(ws.is(k,"and")||ws.is(k,"to"))++k;if(read_number(ws,k,c)){in.lo=a<c?a:c;in.hi=a<c?c:a;}}}
  else {const int t=ws.find("to");if(t>=0){int64_t c=0;if(read_number(ws,unsigned(t)+1,c)&&c>1)in.hi=c;}}
  return true;}
 // -- writing help
 if((ws.find("words")>=0||ws.find("word")>=0||ws.find("characters")>=0||ws.find("paragraphs")>=0)&&(ws.is(0,"how")||ws.at(0,"word count")||ws.at(0,"count the words")||ws.is(0,"what's")||ws.at(0,"what is"))&&(ws.at(0,"word count")||ws.find("count")>=0||ws.at(0,"how many")||ws.at(0,"how long"))){in.kind=K_WORD_COUNT;return true;}
 if(ws.at(0,"how long is my letter")||ws.at(0,"how long is this letter")||ws.at(0,"how long is the letter")||ws.at(0,"how long is the document")||ws.at(0,"how long is my document")){in.kind=K_WORD_COUNT;return true;}
 if(ws.is(0,"insert")||ws.at(0,"type the")||ws.at(0,"type my")||ws.at(0,"type today's")||ws.at(0,"put in the")||ws.at(0,"put in my")||ws.at(0,"add the date")||ws.at(0,"add today's date")||ws.at(0,"add the time")||ws.at(0,"add my address")){
  const char* what=ws.find("address")>=0?"address":ws.find("name")>=0?"name":ws.find("time")>=0?"time":ws.find("date")>=0?"date":ws.find("day")>=0?"date":"";
  if(what[0]){in.kind=K_INSERT;put(in.text,sizeof in.text,what);return true;}
 }
 // -- looking things up
 {unsigned k=0;
  if(ws.is(0,"define"))k=1;else if(ws.at(0,"what's the definition of")||ws.at(0,"what is the definition of"))k=5;else if(ws.at(0,"look up the word"))k=4;else if(ws.at(0,"what is the meaning of")||ws.at(0,"what's the meaning of"))k=5;
  if(k&&k<ws.n){in.kind=K_DEFINE;ws.join(k,ws.n,in.text,sizeof in.text);return true;}
  if((ws.at(0,"what does")||ws.at(0,"what do"))&&ws.n>=4&&(ws.is(ws.n-1,"mean")||ws.is(ws.n-1,"means"))){in.kind=K_DEFINE;ws.join(2,ws.n-1,in.text,sizeof in.text);return true;}
 }
 // -- days until, what day, dates ahead and behind
 {unsigned k=0;
  if(ws.at(0,"how many days until")||ws.at(0,"how many days till")||ws.at(0,"how many days to")||ws.at(0,"how many days before")||ws.at(0,"how many days left until")||ws.at(0,"how many more days until")||ws.at(0,"how many more days till"))k=ws.find("until")>=0?unsigned(ws.find("until"))+1:ws.find("till")>=0?unsigned(ws.find("till"))+1:ws.find("before")>=0?unsigned(ws.find("before"))+1:4;
  else if(ws.at(0,"how long until")||ws.at(0,"how long till")||ws.at(0,"how long before")||ws.at(0,"how much longer until")||ws.at(0,"how long is it until")||ws.at(0,"how long to"))k=unsigned(ws.find(ws.find("until")>=0?"until":ws.find("till")>=0?"till":ws.find("before")>=0?"before":"to"))+1;
  else if(ws.at(0,"when is")||ws.at(0,"when's"))k=ws.at(0,"when is")?2:1;
  if(k){
   if(ws.at(0,"how long")){   // a clock time: "how long until 5 pm"
    Intent t;const unsigned u=ws.is(k,"at")?read_when(ws,k,today,now_minute,t):0;
    Words w2=ws;
    if(!u){// read_when wants "at": add it
     char line[400];put(line,sizeof line,"at ");char rest[300];ws.join(k,ws.n,rest,sizeof rest);cat(line,sizeof line,rest);split(line,w2);
     if(read_when(w2,0,today,now_minute,t)&&t.at_minute>=0){in.kind=K_TIME_UNTIL;in.at_day=t.at_day;in.at_minute=t.at_minute;return true;}
    }else if(t.at_minute>=0){in.kind=K_TIME_UNTIL;in.at_day=t.at_day;in.at_minute=t.at_minute;return true;}
   }
   int64_t d;char title[64];const unsigned u=read_day(ws,k,today,false,d,title,sizeof title);
   if(u){in.kind=ws.at(0,"when")?K_DAY_OF:K_DAYS_UNTIL;in.day=d;put(in.what,sizeof in.what,title);return true;}
  }
 }
 {// "what day is christmas", "what day of the week is november 3", "what day was july 4"
  unsigned k=0;bool past=false;
  if(ws.at(0,"what day of the week")||ws.at(0,"which day of the week"))k=5;else if(ws.at(0,"what day")||ws.at(0,"which day"))k=2;
  if(k&&(ws.is(k,"is")||ws.is(k,"was")||ws.is(k,"will")||ws.is(k,"does"))){
   past=ws.is(k,"was");++k;
   int64_t d;char title[64];const unsigned u=read_day(ws,k,today,past,d,title,sizeof title);
   if(u){in.kind=K_DAY_OF;in.day=d;put(in.what,sizeof in.what,title);return true;}
  }
 }
 {// "what's the date in 3 weeks", "what will the date be in 10 days", "what was the date 5 days ago", "what's 30 days from today"
  int at=-1;bool ago=ws.find("ago")>=0;
  if(ws.find("date")>=0||ws.find("day")>=0||ws.find("from today")>=0||ws.find("from now")>=0){
   for(unsigned i=0;i<ws.n;++i){int64_t n=0;const unsigned u=read_number(ws,i,n);if(!u||(ws.is(i,"a")&&!(ws.is(i+1,"week")||ws.is(i+1,"month"))))continue;unsigned j=i+u;
    int64_t mult=ws.is(j,"day")||ws.is(j,"days")?1:ws.is(j,"week")||ws.is(j,"weeks")?7:ws.is(j,"month")||ws.is(j,"months")?30:ws.is(j,"year")||ws.is(j,"years")?365:0;
    if(mult&&(ago||ws.is(i-1,"in")||ws.is(j+1,"from")||ws.is(j+1,"after"))){at=int(i);
     // months and years by the calendar
     const Civil c=civil_from_days(today);int64_t d=0;
     if(mult==30){int y=c.y;int m=int(c.m)+(ago?-int(n):int(n));while(m<1){m+=12;--y;}while(m>12){m-=12;++y;}unsigned dd=c.d<=month_days(y,unsigned(m))?c.d:month_days(y,unsigned(m));d=days_from_civil(y,unsigned(m),dd);}
     else if(mult==365){const int y=c.y+(ago?-int(n):int(n));d=days_from_civil(y,c.m,c.d<=month_days(y,c.m)?c.d:month_days(y,c.m));}
     else d=today+(ago?-n*mult:n*mult);
     in.kind=K_DATE_OFFSET;in.day=d;in.number=ago?-1:1;return true;}
   }
  }
  (void)at;
 }
 // -- money: tips and splitting
 if(ws.find("tip")>=0&&(ws.find("percent")>=0||ws.find("%")>=0||ws.at(0,"what's a")||ws.at(0,"what is a")||ws.at(0,"calculate")||ws.at(0,"how much")||ws.find("on")>=0)){
  // the percentage is the number before "percent"; the bill is the other number
  char pct[32]="",bill[32]="";
  for(unsigned i=0;i<ws.n;++i){char v[32];const unsigned u=read_value(ws,i,v,sizeof v);if(!u||((ws.is(i,"a")||ws.is(i,"an"))))continue;
   if(ws.is(i+u,"percent")||ws.is(i+u,"%")||(ws.is(i+u,"per")&&ws.is(i+u+1,"cent")))put(pct,sizeof pct,v);else if(!bill[0])put(bill,sizeof bill,v);i+=u-1;}
  if(bill[0]){if(!pct[0])put(pct,sizeof pct,"20");in.kind=K_TIP;put(in.value,sizeof in.value,bill);put(in.text,sizeof in.text,pct);return true;}
 }
 if(ws.is(0,"split")||ws.at(0,"divide")){
  char bill[32]="";int64_t ways=0;
  for(unsigned i=1;i<ws.n;++i){char v[32];const unsigned u=read_value(ws,i,v,sizeof v);if(!u||ws.is(i,"a"))continue;
   if(ws.is(i+u,"ways")||ws.is(i+u,"way")||ws.is(i+u,"people")||ws.is(i+u,"persons")||ws.is(i-1,"between")||ws.is(i-1,"among")||ws.is(i-1,"by")){int64_t n=0;if(read_number(ws,i,n))ways=n;}
   else if(!bill[0])put(bill,sizeof bill,v);
   i+=u-1;}
  if(bill[0]&&ways>0){in.kind=K_SPLIT;put(in.value,sizeof in.value,bill);in.hi=ways;return true;}
 }
 // -- conversions: "convert 5 miles to kilometers", "how many ounces in a pound", "72 fahrenheit in celsius"
 {unsigned k=0;
  if(ws.is(0,"convert"))k=1;else if(ws.at(0,"what is")||ws.at(0,"how much is")||ws.at(0,"how many is"))k=2;else if(ws.is(0,"what's")||ws.is(0,"whats"))k=1;
  if(ws.at(0,"how many")||ws.at(0,"how much")){
   // how many UNIT (are) in (a|N) UNIT
   int to=-1,from=-1;unsigned u=read_unit(ws,2,to,true);
   if(u){unsigned j=2+u;if(ws.is(j,"are")||ws.is(j,"is"))++j;if(ws.is(j,"there"))++j;if(ws.is(j,"in")){++j;char v[32];unsigned uv=read_value(ws,j,v,sizeof v);if(!uv&&(ws.is(j,"a")||ws.is(j,"an")||ws.is(j,"one"))){put(v,sizeof v,"1");uv=1;}
     if(uv){const unsigned uf=read_unit(ws,j+uv,from,true);if(uf&&units[from].kind==units[to].kind&&from!=to){in.kind=K_CONVERT;put(in.value,sizeof in.value,v);in.unit_from=int16_t(from);in.unit_to=int16_t(to);return true;}}
     else {const unsigned uf=read_unit(ws,j,from,true);if(uf&&units[from].kind==units[to].kind&&from!=to){in.kind=K_CONVERT;put(in.value,sizeof in.value,"1");in.unit_from=int16_t(from);in.unit_to=int16_t(to);return true;}}}
    // how many UNIT is N UNIT
    if(ws.is(j,"is")||ws.is(j,"are")){}
   }
  }
  // [convert|what is] N UNIT (to|in|into|as) UNIT
  char v[32];const unsigned uv=read_value(ws,k,v,sizeof v);
  if(uv){int from=-1,to=-1;unsigned j=k+uv;if(ws.is(j,"degrees")&&!ws.at(j,"degrees fahrenheit")&&!ws.at(j,"degrees celsius")&&!ws.at(j,"degrees centigrade"))++j;
   const unsigned uf=read_unit(ws,j,from,true);
   if(uf){j+=uf;if(ws.is(j,"to")||ws.is(j,"in")||ws.is(j,"into")||ws.is(j,"as")){++j;if(ws.is(j,"degrees")&&!ws.at(j,"degrees fahrenheit")&&!ws.at(j,"degrees celsius"))++j;
     const unsigned ut=read_unit(ws,j,to,true);
     if(ut&&j+ut>=ws.n-0&&units[from].kind==units[to].kind&&from!=to){in.kind=K_CONVERT;put(in.value,sizeof in.value,v);in.unit_from=int16_t(from);in.unit_to=int16_t(to);return true;}}}
  }
 }
 (void)now_minute;
 return false;
}

// Removes "ruth", "hey ruth", "please", "could you", "can you", "would you", "i want to", "for me".
inline void tidy(Words& ws){
 for(bool again=true;again&&ws.n;){
  again=false;
  static const char* lead[]={"hey ruth","ok ruth","okay ruth","hi ruth","hello ruth","ruth","hey","okay","ok","please","could you please","could you","can you please","can you","would you please","would you","will you","i'd like you to","i would like you to","i want you to","i'd like to","i would like to","i want to","i need to","i need you to","let's","lets","go ahead and","now","and","so","um","uh","well"};
  for(const char* p:lead){const unsigned c=ws.count(p);if(ws.at(0,p)&&ws.n>c){ws.drop(0,c);again=true;break;}}
 }
 for(bool again=true;again&&ws.n>1;){
  again=false;
  static const char* tail[]={"please","for me","thank you","thanks","ruth","now"};
  for(const char* p:tail){const unsigned c=ws.count(p);if(ws.n>c&&ws.at(ws.n-c,p)){ws.n-=c;again=true;break;}}
 }
}

// Math: "12 times 7", "what is 15 percent of 80", "square root of 2", "3 squared plus 4 squared".
inline bool read_math(const Words& ws,unsigned i,Intent& in){
 in.math_n=0;bool ops=false,numbers=false;int pending_fn=-1;   // a function said before its number
 static const char* fn_names[]={"sqrt","square","cube"};
 auto push=[&](uint8_t k,const char* t){if(in.math_n>=32)return false;in.math[in.math_n].kind=k;put(in.math[in.math_n].text,24,t);++in.math_n;return true;};
 unsigned k=i;
 while(k<ws.n){
  const char* w=ws[k];
  if(ws.at(k,"square root of")){pending_fn=0;k+=3;ops=true;continue;}
  if(ws.at(k,"the square root of")){pending_fn=0;k+=4;ops=true;continue;}
  if(ws.at(k,"square root")){pending_fn=0;k+=2;ops=true;continue;}
  if(eq(w,"the")||(eq(w,"of")&&!numbers)){++k;continue;}
  // a number: digits (with . and ,) or words
  bool isnum=digit(w[0])||(w[0]=='.'&&digit(w[1]))||(w[0]=='-'&&digit(w[1])&&!numbers);
  if(isnum){
   char t[24];unsigned n=0;bool ok=true;
   for(unsigned c=0;w[c];++c){if(digit(w[c])||w[c]=='.'||(c==0&&w[c]=='-')){if(n+1<sizeof t)t[n++]=w[c];}else if(w[c]==','){}else if(w[c]=='%'){}else {ok=false;break;}}
   t[n]=0;if(!ok)return false;
   if(!push('n',t))return false;
   numbers=true;++k;
   if(pending_fn>=0){push('f',fn_names[pending_fn]);pending_fn=-1;}
   continue;
  }
  int64_t v=0;const unsigned used=read_number(ws,k,v);
  if(used&&!(eq(w,"a")||eq(w,"an"))){char t[24];t[0]=0;cat_num(t,sizeof t,uint64_t(v));
   // "point five"
   unsigned u=k+used;if(ws.is(u,"point")){cat(t,sizeof t,".");++u;while(u<ws.n){const int d=small_number(ws[u]);if(d<0||d>9)break;char dd[2]={char('0'+d),0};cat(t,sizeof t,dd);++u;}}
   if(!push('n',t))return false;
   numbers=true;k=u;
   if(pending_fn>=0){push('f',fn_names[pending_fn]);pending_fn=-1;}
   continue;
  }
  if(eq(w,"plus")||eq(w,"add")||eq(w,"+")||(eq(w,"and")&&numbers)){push('+',"");ops=true;++k;continue;}
  if(eq(w,"minus")||eq(w,"-")||ws.at(k,"take away")){push('-',"");ops=true;k+=ws.at(k,"take away")?2:1;continue;}
  if(eq(w,"times")||eq(w,"x")||eq(w,"*")||ws.at(k,"multiplied by")){push('*',"");ops=true;k+=ws.at(k,"multiplied by")?2:1;continue;}
  if(ws.at(k,"divided by")||eq(w,"over")||eq(w,"/")){push('/',"");ops=true;k+=ws.at(k,"divided by")?2:1;continue;}
  if(ws.at(k,"to the power of")){push('^',"");ops=true;k+=4;continue;}
  if(ws.at(k,"to the")){int64_t p=0;const unsigned u=read_number(ws,k+2,p);if(u){push('^',"");char t[24];t[0]=0;cat_num(t,sizeof t,uint64_t(p));push('n',t);ops=true;k+=2+u;if(ws.is(k,"power"))++k;continue;}}
  if(eq(w,"squared")){push('f',"square");ops=true;++k;continue;}
  if(eq(w,"cubed")){push('f',"cube");ops=true;++k;continue;}
  if(eq(w,"percent")||eq(w,"%")||(eq(w,"per")&&ws.is(k+1,"cent"))){k+=eq(w,"per")?2:1;if(ws.is(k,"of")){push('%',"");++k;}else {push('/',"");push('n',"100");}ops=true;continue;}
  if(eq(w,"open")&&ws.is(k+1,"bracket")){push('(',"");k+=2;continue;}
  if(eq(w,"close")&&ws.is(k+1,"bracket")){push(')',"");k+=2;continue;}
  if(eq(w,"equals")||eq(w,"equal")||(eq(w,"is")&&k+1==ws.n)){++k;continue;}
  return false;
 }
 // "% of": X percent of Y -> X / 100 * Y
 for(unsigned j=0;j<in.math_n;++j)if(in.math[j].kind=='%'){
  if(in.math_n+2>32)return false;
  for(unsigned m=in.math_n+1;m>j+2;--m)in.math[m]=in.math[m-2];
  in.math[j].kind='/';in.math[j].text[0]=0;in.math[j+1].kind='n';put(in.math[j+1].text,24,"100");in.math[j+2].kind='*';in.math[j+2].text[0]=0;in.math_n+=2;
 }
 return numbers&&ops&&in.math[in.math_n-1].kind!='+'&&in.math[in.math_n-1].kind!='-'&&in.math[in.math_n-1].kind!='*'&&in.math[in.math_n-1].kind!='/'&&in.math[in.math_n-1].kind!='^';
}

// Reminder times: "in 10 minutes", "in an hour", "in half an hour", "at 3 pm", "at 3:30",
// "at noon", "tomorrow at 9 am". Returns words used (0 if none).
inline unsigned read_when(const Words& ws,unsigned i,int64_t today,int now_minute,Intent& in){
 unsigned k=i;
 if(ws.is(k,"in")||ws.is(k,"for")){
  ++k;
  if(ws.at(k,"half an hour")||ws.at(k,"a half hour")){in.delay=1800;return k+3-i;}
  int64_t total=0;unsigned start=k;
  for(;;){
   int64_t n=0;unsigned u=read_number(ws,k,n);if(!u)break;
   unsigned j=k+u;bool half=false;if(ws.at(j,"and a half")){half=true;j+=3;}
   int64_t unit=0;
   if(ws.is(j,"second")||ws.is(j,"seconds")||ws.is(j,"sec")||ws.is(j,"secs"))unit=1;
   else if(ws.is(j,"minute")||ws.is(j,"minutes")||ws.is(j,"min")||ws.is(j,"mins"))unit=60;
   else if(ws.is(j,"hour")||ws.is(j,"hours")||ws.is(j,"hr")||ws.is(j,"hrs"))unit=3600;
   else if(ws.is(j,"day")||ws.is(j,"days"))unit=86400;
   if(!unit)break;
   total+=n*unit+(half?unit/2:0);k=j+1;if(ws.at(k,"and a half")){total+=unit/2;k+=3;}
   if(ws.is(k,"and"))++k;
  }
  if(total>0){in.delay=total;return k-i;}
  k=start-1;
 }
 // [tomorrow] at H[:MM] [am|pm] / at noon / at midnight
 k=i;int64_t day=today;bool tomorrow=false;
 if(ws.is(k,"tomorrow")){tomorrow=true;day=today+1;++k;if(ws.is(k,"morning")){in.at_day=day;in.at_minute=9*60;return k+1-i;}}
 if(ws.is(k,"tonight")){++k;if(!ws.is(k,"at")){in.at_day=today;in.at_minute=20*60;return k-i;}}
 if(ws.is(k,"at")){
  ++k;
  if(ws.is(k,"noon")||ws.is(k,"midday")){in.at_day=day;in.at_minute=12*60;return k+1-i;}
  if(ws.is(k,"midnight")){in.at_day=day+(tomorrow?0:1);in.at_minute=0;return k+1-i;}
  const char* w=ws[k];int h=-1,m=0;unsigned used=0;
  if(digit(w[0])){h=0;unsigned c=0;for(;digit(w[c]);++c)h=h*10+(w[c]-'0');if(w[c]==':'){++c;for(;digit(w[c]);++c)m=m*10+(w[c]-'0');}
   if(eq(w+c,"am")||eq(w+c,"a.m")){used=1;if(h==12)h=0;goto set;}if(eq(w+c,"pm")||eq(w+c,"p.m")){used=1;if(h<12)h+=12;goto set;}
   if(w[c])return 0;
   used=1;}
  else {int64_t v=0;used=read_number(ws,k,v);if(!used)return 0;h=int(v);int64_t mm=0;const unsigned u2=read_number(ws,k+used,mm);if(u2&&mm<60&&!(ws.is(k+used,"a")||ws.is(k+used,"an"))){m=int(mm);used+=u2;}}
  if(ws.is(k+used,"o'clock"))++used;
  if(ws.is(k+used,"am")||ws.at(k+used,"a.m")||ws.at(k+used,"in the morning")){if(h==12)h=0;used+=ws.at(k+used,"in the morning")?3:1;}
  else if(ws.is(k+used,"pm")||ws.at(k+used,"p.m")||ws.at(k+used,"in the afternoon")||ws.at(k+used,"in the evening")||ws.is(k+used,"tonight")){if(h<12)h+=12;used+=ws.is(k+used,"pm")||ws.is(k+used,"tonight")||ws.at(k+used,"p.m")?1:3;}
  else if(h>=1&&h<12&&!tomorrow&&h*60+m<=now_minute&&(h+12)*60+m>now_minute){h+=12;}   // "at 9" after 9 a.m.: 9 p.m.
  set:
  if(h<0||h>23||m<0||m>59)return 0;
  if(!tomorrow&&h*60+m<=now_minute)day=today+1;                 // already past: tomorrow
  in.at_day=day;in.at_minute=h*60+m;return k+used-i;
 }
 return 0;
}

// The words after `from` as text, but with the reminder-time words taken out.
inline void rest_text(const Words& ws,unsigned from,unsigned to,const bool* skip,char* out,unsigned cap){
 out[0]=0;for(unsigned i=from;i<to&&i<ws.n;++i){if(skip&&skip[i])continue;if(out[0])cat(out,cap," ");cat(out,cap,ws[i]);}
}
inline bool find_drive(const Words& ws,char& drive,bool* used){
 for(unsigned i=0;i<ws.n;++i){
  unsigned k=i;if(ws.is(k,"on")||ws.is(k,"to")||ws.is(k,"from")||ws.is(k,"onto")||ws.is(k,"in"))++k;
  if(ws.is(k,"the"))++k;
  if(ws.is(k,"drive")&&(ws.is(k+1,"b")||ws.is(k+1,"b:")||ws.is(k+1,"c")||ws.is(k+1,"c:")||ws.is(k+1,"bee")||ws.is(k+1,"be")||ws.is(k+1,"see")||ws.is(k+1,"sea"))){
   const char* d=ws[k+1];drive=d[0]=='b'?'B':'C';if(used)for(unsigned j=i;j<=k+1;++j)used[j]=true;return true;}
  if((ws.is(k,"b")||ws.is(k,"b:"))&&ws.is(k+1,"drive")){drive='B';if(used)for(unsigned j=i;j<=k+1;++j)used[j]=true;return true;}
  if((ws.is(k,"c")||ws.is(k,"c:"))&&ws.is(k+1,"drive")){drive='C';if(used)for(unsigned j=i;j<=k+1;++j)used[j]=true;return true;}
 }
 return false;
}

// What does this sentence ask for? `today` is the local day number, `now_minute` minutes past
// local midnight. Never fails: K_NONE means "I didn't understand".
// ---- file names and the search path (0.28.1) -------------------------------------------------------
// Speech gives "guitars dot bks" (or "dot b k s"): make it "guitars.bks".
inline void join_dots(Words& ws){
 for(unsigned i=1;i+1<ws.n;++i){
  if(!ws.is(i,"dot"))continue;
  char ext[8];unsigned k=0,j=i+1;
  while(j<ws.n&&ws[j][0]&&!ws[j][1]&&(alpha(ws[j][0])||digit(ws[j][0]))&&k<5){ext[k++]=ws[j][0];++j;}   // b k s
  if(!k){const char* w=ws[j];unsigned l=0;while(w[l]&&(alpha(w[l])||digit(w[l])))++l;if(!l||l>5||w[l])continue;for(unsigned q=0;q<l;++q)ext[k++]=w[q];++j;}
  ext[k]=0;
  char joined[word_len];unsigned o=0;const char* a=ws[i-1];
  while(*a&&o+1<word_len)joined[o++]=*a++;
  if(o+1+k+1>word_len)continue;
  joined[o++]='.';for(unsigned q=0;q<k;++q)joined[o++]=ext[q];joined[o]=0;
  for(unsigned q=0;q<=o;++q)ws.w[i-1][q]=joined[q];
  ws.drop(i,j-i);
 }
}
// The file types Ruth knows a program for.
inline bool known_type(const char* w){return eq(w,"bks")||eq(w,"csv")||eq(w,"tui")||eq(w,"txt")||eq(w,"htm")||eq(w,"html");}
// Case-blind search in the sentence as typed (the words lose backslashes, so paths come from here).
inline int find_ci(const char* s,const char* w,int from=0){for(int i=from;s[i];++i){int k=0;while(w[k]&&s[i+k]&&low(s[i+k])==w[k])++k;if(!w[k])return i;}return -1;}
inline int rfind_ci(const char* s,const char* w){int last=-1;for(int at=find_ci(s,w);at>=0;at=find_ci(s,w,at+1))last=at;return last;}
// The folder between the verb ("add ") and the end ("to my search path"), as typed: "C:\GUITARS", "the guitars folder".
inline void path_words(const char* s,const char* verb,const char* const* ends,unsigned ne,char* out,unsigned cap){
 out[0]=0;int a=find_ci(s,verb);if(a<0)return;a+=int(len(verb));
 int b=-1;for(unsigned i=0;i<ne;++i){const int e=rfind_ci(s,ends[i]);if(e>=a&&(b<0||e<b))b=e;}
 if(b<0)return;
 while(a<b&&(s[a]==' '||s[a]==','))++a;
 while(b>a&&(s[b-1]==' '||s[b-1]==','||s[b-1]=='.'))--b;
 unsigned k=0;for(int i=a;i<b&&k+1<cap;++i)out[k++]=s[i];out[k]=0;
 // "the guitars folder" -> "guitars"
 static const char* lead[]={"the ","my ","folder ","directory "};
 for(bool again=true;again;){again=false;for(const char* l:lead){const unsigned n=len(l);if(find_ci(out,l)==0&&len(out)>n){unsigned i=0;while(out[i+n]){out[i]=out[i+n];++i;}out[i]=0;again=true;}}}
 static const char* tail[]={" folder"," directory"};
 for(const char* t:tail){const unsigned n=len(t),l=len(out);if(l>n&&rfind_ci(out,t)==int(l-n))out[l-n]=0;}
}
inline bool understand_path(const char* sentence,const Words& ws,Intent& in){
 const bool says_path=ws.find("search path")>=0||ws.find("my path")>=0||ws.find("the path")>=0||ws.find("search folders")>=0;
 if(!says_path)return false;
 static const char* settings[]={"open search path settings","search path settings","open the search path settings","change my search path","edit my search path","set my search path","set up my search path","set up a search path","set up the search path","change the search path","edit the search path","open my search path"};
 for(const char* p:settings)if(ws.at(0,p)){in.kind=K_PATH_SETTINGS;return true;}
 if((ws.is(0,"reset")||ws.is(0,"restore"))){in.kind=K_PATH_RESET;return true;}
 if(ws.is(0,"clear")||ws.is(0,"empty")||ws.at(0,"erase")){in.kind=K_PATH_CLEAR;return true;}
 static const char* to_ends[]={" to my search path"," to the search path"," to search path"," to my path"," to the path"," in my search path"," in the search path"," into my search path"," into the search path"," on my search path"," on the search path"};
 static const char* from_ends[]={" from my search path"," from the search path"," from search path"," from my path"," from the path"," out of my search path"," out of the search path"," off my search path"," off the search path"};
 static const char* add_verbs[]={"add ","put ","include ","append "};
 static const char* remove_verbs[]={"remove ","delete ","drop ","take ","forget "};
 for(const char* v:add_verbs){char vb[16];unsigned l=0;while(v[l]&&v[l]!=' ')vb[l]=v[l],++l;vb[l]=0;
  if(ws.is(0,vb)){path_words(sentence,v,to_ends,sizeof to_ends/sizeof to_ends[0],in.text,sizeof in.text);if(in.text[0]){in.kind=K_PATH_ADD;return true;}}}
 for(const char* v:remove_verbs){char vb[16];unsigned l=0;while(v[l]&&v[l]!=' ')vb[l]=v[l],++l;vb[l]=0;
  if(ws.is(0,vb)){path_words(sentence,v,from_ends,sizeof from_ends/sizeof from_ends[0],in.text,sizeof in.text);if(in.text[0]){in.kind=K_PATH_REMOVE;return true;}}}
 // anything else that names the search path asks what it is
 in.kind=K_PATH_SHOW;return true;
}

// ---- the user's own lexicon (0.28.5) --------------------------------------------------------------------
// C:\SYSTEM\LEXICON.TXT: lines of  say: what you say | what Ruth answers
//                                  define: word | its meaning
//                                  joke: a joke she can tell
// Blank lines and lines starting with # are ignored. Keys are compared as words (case, punctuation and
// "please" do not matter), so "say: What's the wifi password?" matches "whats the wifi password".
struct UserLex{
 static constexpr unsigned max_entries=256;
 struct Entry{char kind;char key[80];char text[400];};   // kind: 's' say, 'd' define, 'j' joke
 Entry list[max_entries];unsigned n=0,bad=0;
 void clear(){n=0;bad=0;}
 static void key_of(const char* s,char* out,unsigned cap){
  Words ws;split(s,ws);tidy(ws);ws.join(0,ws.n,out,cap);
  unsigned o=0;for(unsigned i=0;out[i];++i)if(out[i]!='\'')out[o++]=out[i];out[o]=0;   // what's = whats
 }
 static const char* trim(char* p){while(*p==' '||*p=='\t')++p;char* e=p;while(*e)++e;while(e>p&&(e[-1]==' '||e[-1]=='\t'||e[-1]=='\r'))*--e=0;return p;}
 // Reads the file's text (modified in place). Returns how many entries it understood.
 unsigned parse(char* t){
  clear();
  if((uint8_t)t[0]==0xEF&&(uint8_t)t[1]==0xBB&&(uint8_t)t[2]==0xBF)t+=3;   // a byte-order mark some editors add
  for(char* p=t;*p;){
   char* e=p;while(*e&&*e!='\n')++e;const bool more=*e!=0;*e=0;
   char* line=const_cast<char*>(trim(p));
   p=more?e+1:e;
   if(!*line||*line=='#')continue;
   char* sep=line;while(*sep&&*sep!=':'&&*sep!='=')++sep;
   if(!*sep){++bad;continue;}
   *sep=0;char* word=const_cast<char*>(trim(line));char* rest=const_cast<char*>(trim(sep+1));
   for(char* c=word;*c;++c)*c=low(*c);
   char kind=0;
   if(eq(word,"say")||eq(word,"answer")||eq(word,"reply"))kind='s';
   else if(eq(word,"do")||eq(word,"action")||eq(word,"run"))kind='a';   // 0.28.10: what Ruth does
   else if(eq(word,"define")||eq(word,"definition")||eq(word,"meaning"))kind='d';
   else if(eq(word,"joke"))kind='j';
   if(!kind||n>=max_entries){++bad;continue;}
   Entry& en=list[n];en.kind=kind;en.key[0]=0;
   if(kind=='j'){if(!*rest){++bad;continue;}put(en.text,sizeof en.text,rest);++n;continue;}
   char* bar=rest;while(*bar&&*bar!='|')++bar;
   if(!*bar){++bad;continue;}
   *bar=0;const char* k=trim(rest);const char* v=trim(bar+1);
   key_of(k,en.key,sizeof en.key);
   if(!en.key[0]||!*v){++bad;continue;}
   put(en.text,sizeof en.text,v);++n;
  }
  return n;
 }
 // The answer for a sentence (kind 's') or a word being defined (kind 'd'); null if none.
 // The main words only, run together: "what is the Wi-Fi password?" and "whats the wifi password" both give "wifipassword".
 static void loose_of(const char* s,char* out,unsigned cap){
  static const char* skip[]={"what","whats","is","are","the","a","an","please","tell","me","can","you","could","do","does"};
  Words ws;split(s,ws);tidy(ws);unsigned o=0;out[0]=0;
  for(unsigned i=0;i<ws.n;++i){
   char w[word_len];unsigned k=0;for(const char* c=ws.w[i];*c;++c)if(alpha(*c)||digit(*c))w[k++]=low(*c);w[k]=0;
   if(!k)continue;
   bool stop=false;for(const char* x:skip)if(eq(w,x)){stop=true;break;}
   if(stop)continue;
   for(unsigned j=0;j<k&&o+1<cap;++j)out[o++]=w[j];
  }
  out[o]=0;
 }
 const Entry* find(char kind,const char* sentence)const{
  char k[80];key_of(sentence,k,sizeof k);if(!k[0])return nullptr;
  for(unsigned i=0;i<n;++i)if(list[i].kind==kind&&eq(list[i].key,k))return &list[i];
  // not word for word: the same main words (so "what is" finds "what's", "wifi" finds "wi-fi")
  char a[80];loose_of(sentence,a,sizeof a);
  if(a[0]&&jfs_len(a)>=3)for(unsigned i=0;i<n;++i){
   if(list[i].kind!=kind||list[i].kind=='j')continue;
   char b[80];loose_of(list[i].key,b,sizeof b);if(eq(a,b))return &list[i];
  }
  return nullptr;
 }
 static unsigned jfs_len(const char* s){unsigned c=0;while(s[c])++c;return c;}
 unsigned count(char kind)const{unsigned c=0;for(unsigned i=0;i<n;++i)if(list[i].kind==kind)++c;return c;}
 const Entry* nth(char kind,unsigned i)const{for(unsigned k=0;k<n;++k)if(list[k].kind==kind){if(i==0)return &list[k];--i;}return nullptr;}
};
// What a new LEXICON.TXT starts with.
constexpr const char* lexicon_template=
 "# Ruth's own words. Edit this file, save it, and she uses it right away.\n"
 "# Lines starting with # are ignored. Three kinds of line:\n"
 "#\n"
 "#   say: what you say | what Ruth answers\n"
 "#   define: a word | what it means\n"
 "#   joke: a joke for her to tell\n"
 "#   do: what you say | what Ruth does (use commands she knows; separate steps with ;)\n"
 "#\n"
 "# Examples (remove the # to use them):\n"
 "# say: what's the wifi password | The wifi password is on the fridge.\n"
 "# say: where are my glasses | Probably on your head.\n"
 "# define: serendipity | Finding something good by happy accident.\n"
 "# joke: Why did the scarecrow win an award? He was outstanding in his field.\n"
 "# do: print my letter | print it\n"
 "# do: finish up | save it; print it\n"
 "# do: swap names | replace all Smith with Jones\n";

// ---- Wordsmith commands (0.28.4) -----------------------------------------------------------------
// "undo", "find next", "replace cat with dog", "erase the line", "delete the last three words".
// Whole sentences only, so ordinary dictation and ordinary file questions are left alone.
inline unsigned edit_tail(Words& w){   // drops "in the document" style endings; returns true-ish if "all" was implied
 static const char* tails[]={"in the whole document","in the entire document","throughout the document","in the document","in this document","in my document","in the letter","in this letter","in my letter","in the text","in this text","in wordsmith","in this file","on this page","in the sheet","in this sheet","in the spreadsheet","in this spreadsheet","in bookkeeper","in the doc","in this doc","everywhere","throughout"};
 for(const char* t:tails){const unsigned c=w.count(t);if(w.n>c&&w.at(w.n-c,t)){w.n-=c;return 1;}}
 return 0;
}
inline int edit_count(const Words& w,unsigned k){
 if(k>=w.n)return -1;
 const int64_t d=plain_number(w[k]);if(d>0&&d<1000)return int(d);
 const int v=small_number(w[k]);return v>0?v:-1;
}
// Trim spaces, end punctuation and quote marks from s[a..b); copy to out.
inline void edit_slice(const char* s,int a,int b,char* out,unsigned cap){
 while(a<b&&(s[a]==' '||s[a]==','||s[a]=='"'||s[a]=='\''||s[a]==':'))++a;
 while(b>a&&(s[b-1]==' '||s[b-1]==','||s[b-1]=='.'||s[b-1]=='!'||s[b-1]=='?'||s[b-1]=='"'||s[b-1]=='\''))--b;
 unsigned k=0;for(int i=a;i<b&&k+1<cap;++i)out[k++]=s[i];out[k]=0;
}
// The sentence as typed with a doc-tail removed (for pulling out original-case words).
inline int edit_sentence_end(const char* s){
 int e=int(len(s));
 static const char* tails[]={" in the whole document"," in the entire document"," throughout the document"," in the document"," in this document"," in my document"," in the letter"," in this letter"," in my letter"," in the text"," in this text"," in wordsmith"," in this file"," on this page"," in the sheet"," in this sheet"," in the spreadsheet"," in this spreadsheet"," in bookkeeper"," in the doc"," in this doc"," everywhere"," throughout"};
 for(bool again=true;again;){
  again=false;
  while(e>0&&(s[e-1]==' '||s[e-1]=='.'||s[e-1]=='!'||s[e-1]=='?'||s[e-1]==','))--e;
  for(const char* t:tails){const int n=int(len(t));if(e>=n){bool m=true;for(int i=0;i<n&&m;++i)if(low(s[e-n+i])!=t[i])m=false;if(m){e-=n;again=true;break;}}}
 }
 return e;
}
// ---- cells in a sheet, as said (0.28.8): "b7", "b 7", "b-7", "b seven", "b2 to c5", "column b", "row 3" ----
inline int sheet_number(const Words& w,unsigned k,unsigned& used){
 used=0;if(k>=w.n)return -1;
 const int64_t d=plain_number(w[k]);if(d>0&&d<=sheet_rows&&!w.is(k,"a")){used=1;return int(d);}
 if(w.is(k,"a")||w.is(k,"an"))return -1;
 const int v=small_number(w[k]);if(v<=0)return -1;
 used=1;
 if(v>=20&&v%10==0&&k+1<w.n){const int o=small_number(w[k+1]);if(o>0&&o<10){used=2;return v+o;}}
 return v;
}
// A column letter or two ("b", "aa") from a word; -1 if it isn't one.
inline int sheet_col_word(const char* s){
 int c=0;unsigned l=0;while(alpha(s[l])&&l<2){c=c*26+(low(s[l])-'a'+1);++l;}
 if(!l||s[l]||c<1||c>sheet_cols)return -1;
 return c-1;
}
// One cell at word k. Returns the words used (0 = not a cell).
inline unsigned sheet_cell(const Words& w,unsigned k,int& col,int& row){
 if(k>=w.n)return 0;
 const char* s=w[k];unsigned i=0;int c=0,l=0;
 while(alpha(s[i])&&l<2){c=c*26+(low(s[i])-'a'+1);++i;++l;}
 if(!l||alpha(s[i]))return 0;
 if(c<1||c>sheet_cols)return 0;
 if(s[i]=='-')++i;
 if(digit(s[i])){                       // "b7" or "b-7"
  long r=0;while(digit(s[i])){r=r*10+(s[i]-'0');++i;if(r>100000)return 0;}
  if(s[i]||r<1||r>sheet_rows)return 0;
  col=c-1;row=int(r)-1;return 1;
 }
 if(s[i]||l!=1||k+1>=w.n)return 0;      // "b" then the number as the next word(s)
 unsigned u=0;const int r=sheet_number(w,k+1,u);if(r<1)return 0;
 col=c-1;row=r-1;return 1+u;
}
// A cell, a block ("b2 to c5", "b2:c5") or a whole column or row, starting exactly at word k.
inline unsigned sheet_range_at(const Words& w,unsigned k,Intent& in){
 int c1,r1,c2,r2;
 if(w.is(k,"column")||w.is(k,"columns")){
  const int a=k+1<w.n?sheet_col_word(w[k+1]):-1;if(a<0)return 0;
  unsigned u=2;int b=a;
  if((w.is(k+2,"to")||w.is(k+2,"through")||w.is(k+2,"thru")||w.is(k+2,"and"))&&k+3<w.n){const int x=sheet_col_word(w[k+3]);if(x>=0){b=x;u=4;}}
  in.has_range=true;in.c1=int16_t(a<b?a:b);in.c2=int16_t(a<b?b:a);in.r1=0;in.r2=int16_t(sheet_rows-1);return u;
 }
 if(w.is(k,"row")||w.is(k,"rows")){
  unsigned u1=0;const int a=sheet_number(w,k+1,u1);if(a<1)return 0;
  unsigned u=1+u1;int b=a;
  if((w.is(k+u,"to")||w.is(k+u,"through")||w.is(k+u,"thru")||w.is(k+u,"and"))&&k+u+1<w.n){unsigned u2=0;const int x=sheet_number(w,k+u+1,u2);if(x>0){b=x;u+=1+u2;}}
  in.has_range=true;in.r1=int16_t((a<b?a:b)-1);in.r2=int16_t((a<b?b:a)-1);in.c1=0;in.c2=int16_t(sheet_cols-1);return u;
 }
 // "b2:c5" arrives as one word
 {
  const char* s=w[k];unsigned colon=0;while(s[colon]&&s[colon]!=':')++colon;
  if(s[colon]==':'){
   Words t;t.n=2;unsigned i=0;for(;i<colon&&i<word_len-1;++i)t.w[0][i]=s[i];t.w[0][i]=0;
   unsigned j=0;for(const char* q=s+colon+1;*q&&j<word_len-1;++q)t.w[1][j++]=*q;t.w[1][j]=0;
   if(sheet_cell(t,0,c1,r1)==1&&sheet_cell(t,1,c2,r2)==1){in.has_range=true;in.r1=int16_t(r1<r2?r1:r2);in.r2=int16_t(r1<r2?r2:r1);in.c1=int16_t(c1<c2?c1:c2);in.c2=int16_t(c1<c2?c2:c1);return 1;}
   return 0;
  }
 }
 const unsigned a=sheet_cell(w,k,c1,r1);if(!a)return 0;
 unsigned u=a;c2=c1;r2=r1;
 if((w.is(k+u,"to")||w.is(k+u,"through")||w.is(k+u,"thru")||w.is(k+u,"and")||w.is(k+u,"till")||w.is(k+u,"until"))&&k+u+1<w.n){
  int cc,rr;const unsigned b=sheet_cell(w,k+u+1,cc,rr);if(b){c2=cc;r2=rr;u+=1+b;}
 }
 in.has_range=true;in.r1=int16_t(r1<r2?r1:r2);in.r2=int16_t(r1<r2?r2:r1);in.c1=int16_t(c1<c2?c1:c2);in.c2=int16_t(c1<c2?c2:c1);
 return u;
}
// The first cell, block, column or row said anywhere from word `from`.
inline bool sheet_range_scan(const Words& w,unsigned from,Intent& in){
 for(unsigned k=from;k<w.n;++k)if(sheet_range_at(w,k,in))return true;
 return false;
}
// A colour name -> palette numbers (text, fill). 255 when it is not a colour.
inline bool sheet_colour(const Words& w,uint8_t& text,uint8_t& fill){
 struct C{const char* n;uint8_t t,f;};
 static const C cs[]={{"red",2,4},{"orange",3,5},{"yellow",4,1},{"gold",4,8},{"green",5,2},{"teal",6,13},{"blue",7,3},{"purple",8,6},{"violet",8,6},
  {"gray",9,7},{"grey",9,7},{"pink",14,11},{"black",0,15},{"white",1,0},{"brown",13,14},{"navy",12,10},{"tan",13,14}};
 for(unsigned k=0;k<w.n;++k)for(const C& c:cs)if(w.is(k,c.n)){text=c.t;fill=c.f;return true;}
 return false;
}
// 0.28.9: how ChatGPT is said: "chatgpt", "chat gpt", "chat g p t", "chat gbt", "open ai", "openai", "gpt". Words used (0 = not a name).
inline unsigned ai_name(const Words& w,unsigned k){
 if(w.is(k,"chatgpt")||w.is(k,"openai")||w.is(k,"gpt")||w.is(k,"chatgbt")||w.is(k,"chatgtp"))return 1;
 if(w.is(k,"chat")&&(w.is(k+1,"gpt")||w.is(k+1,"gbt")||w.is(k+1,"gtp")||w.is(k+1,"gpd")||w.is(k+1,"jpt")))return 2;
 if(w.is(k,"chat")&&w.is(k+1,"g")&&w.is(k+2,"p")&&w.is(k+3,"t"))return 4;
 if(w.is(k,"chat")&&w.is(k+1,"gp")&&w.is(k+2,"t"))return 3;
 if(w.is(k,"open")&&w.is(k+1,"ai"))return 2;
 return 0;
}
inline bool understand_ai(const Words& ws,Intent& in){
 // keep the answer she just got
 {
  static const char* keep[]={"remember that answer","remember the answer","remember that one","keep that answer","keep the answer","keep that one","remember this answer","remember what chatgpt said","remember that","remember it","remember this","keep that","keep it","keep this","yes remember that","yes remember it","yes keep it","yes keep that","please remember that","please keep that"};
  for(const char* p:keep)if(ws.at(0,p)&&ws.count(p)==ws.n){in.kind=K_REMEMBER;return true;}
 }
 unsigned k=0;
 if(ws.is(0,"ask"))k=1;else if(ws.at(0,"please ask")||ws.at(0,"go ask")||ws.at(0,"can you ask")||ws.at(0,"could you ask")||ws.at(0,"now ask"))k=ws.count(ws.at(0,"please ask")?"please ask":ws.at(0,"go ask")?"go ask":ws.at(0,"can you ask")?"can you ask":ws.at(0,"could you ask")?"could you ask":"now ask");
 if(!k)return false;
 const unsigned u=ai_name(ws,k);
 if(!u)return false;
 k+=u;
 if(ws.is(k,"to")&&ws.is(k+1,"tell")&&ws.is(k+2,"me"))k+=3;       // "ask chatgpt to tell me about..."
 if(k+1>=ws.n)return false;                                         // needs something to ask
 ws.join(k,ws.n,in.text,sizeof in.text);
 in.kind=K_ASK_AI;return true;
}
inline bool understand_edit(const char* sentence,const Words& ws0,Intent& in){
 if(!ws0.n||ws0.n>24)return false;
 const bool says_sheet=ws0.find("in the sheet")>=0||ws0.find("in this sheet")>=0||ws0.find("in the spreadsheet")>=0||ws0.find("in this spreadsheet")>=0||ws0.find("in bookkeeper")>=0||ws0.find("in the worksheet")>=0||ws0.find("on this sheet")>=0||ws0.find("in my sheet")>=0||ws0.find("in my spreadsheet")>=0;
 const bool says_doc=ws0.find("in the document")>=0||ws0.find("in this document")>=0||ws0.find("in my document")>=0||ws0.find("in wordsmith")>=0||ws0.find("in the letter")>=0||ws0.find("in this letter")>=0;
 auto set=[&](EditCmd c,int64_t n=1){in.kind=K_EDIT;in.edit=c;in.number=n;in.app=says_sheet?APP_BOOKKEEPER:says_doc?APP_WORDSMITH:APP_NONE;return true;};
 auto only=[&](const char* p){return ws0.at(0,p)&&ws0.count(p)==ws0.n;};
 auto any=[&](const char* const* list,unsigned n){for(unsigned i=0;i<n;++i)if(only(list[i]))return true;return false;};
 #define EDIT_LIST(...) ([&]{static const char* l[]={__VA_ARGS__};return any(l,sizeof l/sizeof l[0]);}())
 // -- undo / redo
 if(EDIT_LIST("undo","undo that","undo it","undo this","undo the last change","undo last change","undo my last change","undo the last thing","undo the last edit","undo that change","undo the change","go back one step"))return set(E_UNDO);
 if(ws0.is(0,"undo")&&ws0.n==3&&edit_count(ws0,1)>0&&(ws0.is(2,"times")||ws0.is(2,"changes")||ws0.is(2,"steps")))return set(E_UNDO,edit_count(ws0,1));
 if(EDIT_LIST("redo","redo that","redo it","redo this","redo the last change","redo last change","redo that change","put that back","put it back","bring that back","bring it back"))return set(E_REDO);
 if(ws0.is(0,"redo")&&ws0.n==3&&edit_count(ws0,1)>0&&(ws0.is(2,"times")||ws0.is(2,"changes")||ws0.is(2,"steps")))return set(E_REDO,edit_count(ws0,1));
 // -- find again / find the one before
 if(EDIT_LIST("find next","find again","find next one","find the next one","find the next match","next match","next one","search again","find next match","go to the next match","go to next match","next occurrence","find the next"))return set(E_FIND_NEXT);
 if(EDIT_LIST("find previous","find the previous one","find the previous match","previous match","find previous match","go to the previous match","find last","find the last one","previous occurrence","find the previous"))return set(E_FIND_PREV);
 // -- clipboard and selection
 if(EDIT_LIST("select all","select everything","select all text","select the whole document","select the entire document","select the document","select all of it"))return set(E_SELECT_ALL);
 if(EDIT_LIST("copy","copy that","copy it","copy this","copy the selection","copy selection","copy the selected text","copy selected text"))return set(E_COPY);
 if(EDIT_LIST("cut","cut that","cut it","cut this","cut the selection","cut selection","cut the selected text"))return set(E_CUT);
 if(EDIT_LIST("paste","paste it","paste that","paste this","paste here","paste the clipboard","paste it here","paste that here"))return set(E_PASTE);
 // -- looks
 if(EDIT_LIST("bold","bold it","bold that","bold this","make it bold","make that bold","make this bold","make the selection bold","make the text bold","make selected text bold"))return set(E_BOLD);
 if(EDIT_LIST("italic","italics","italic it","italicize","italicize it","italicize that","make it italic","make that italic","make it italics","make that italics","make the selection italic","make the text italic"))return set(E_ITALIC);
 if(EDIT_LIST("underline","underline it","underline that","underline this","make it underlined","make that underlined","underline the selection","underline the text"))return set(E_UNDERLINE);
 if(EDIT_LIST("bigger","larger","make it bigger","make that bigger","make it larger","make that larger","make the text bigger","make the text larger","increase the size","increase the text size","increase the font size","bigger text","larger text","make the font bigger","make the font larger"))return set(E_BIGGER);
 if(EDIT_LIST("smaller","make it smaller","make that smaller","make the text smaller","decrease the size","decrease the text size","decrease the font size","smaller text","make the font smaller","reduce the size","reduce the text size"))return set(E_SMALLER);
 // -- moving
 if(EDIT_LIST("go to the top","go to the start","go to the beginning","go to the top of the document","go to the start of the document","go to the beginning of the document","top of the document","start of the document","go to top","go to the first page"))return set(E_TOP);
 if(EDIT_LIST("go to the end","go to the bottom","go to the end of the document","go to the bottom of the document","end of the document","bottom of the document","go to end","go to the last page"))return set(E_END);

 // -- Bookkeeper: sorting
 if(ws0.is(0,"sort")||ws0.at(0,"sort the")||ws0.at(0,"please sort")){
  const bool za=ws0.find("z to a")>=0||ws0.find("z through a")>=0||ws0.find("descending")>=0||ws0.find("backwards")>=0||ws0.find("reverse")>=0||ws0.find("high to low")>=0||ws0.find("largest first")>=0||ws0.find("biggest first")>=0||ws0.find("newest first")>=0;
  const bool az=ws0.find("a to z")>=0||ws0.find("a through z")>=0||ws0.find("ascending")>=0||ws0.find("alphabetical")>=0||ws0.find("low to high")>=0||ws0.find("smallest first")>=0||ws0.find("oldest first")>=0;
  if(ws0.n<=12&&(za||az||only("sort")||only("sort this")||only("sort it")||only("sort the column")||only("sort this column")||only("sort the sheet")||only("sort this sheet")||only("sort the list")||only("sort this list")||only("sort the spreadsheet")))
   return set(za?E_SORT_DOWN:E_SORT_UP);
 }
 // -- Bookkeeper: insert and delete rows and columns
 {
  Words w=ws0;edit_tail(w);
  const bool ins=w.is(0,"insert")||w.is(0,"add");
  const bool del=w.is(0,"delete")||w.is(0,"remove")||w.is(0,"erase");
  if((ins||del)&&w.n>=2&&w.n<=8){
   unsigned k=1;int cnt=1;
   while(k<w.n&&(w.is(k,"a")||w.is(k,"an")||w.is(k,"the")||w.is(k,"this")||w.is(k,"that")||w.is(k,"one")||w.is(k,"new")||w.is(k,"blank")||w.is(k,"empty")||w.is(k,"another")))++k;
   {const int v=edit_count(w,k);if(v>0&&k+1<w.n){cnt=v;++k;}}
   if(k<w.n&&(w.is(k,"new")||w.is(k,"blank")||w.is(k,"empty")))++k;
   if(k<w.n){
    const bool row=w.is(k,"row")||w.is(k,"rows"),col=w.is(k,"column")||w.is(k,"columns");
    if((row||col)&&k+1>=w.n)return set(ins?(row?E_INS_ROW:E_INS_COL):(row?E_DEL_ROW:E_DEL_COL),cnt);
    // "insert a row above/below/here", "delete this row here"
    if((row||col)&&ins&&k+1<w.n&&(w.is(k+1,"above")||w.is(k+1,"below")||w.is(k+1,"here")||w.is(k+1,"before")))return set(row?E_INS_ROW:E_INS_COL,cnt);
    if((row||col)&&del&&k+1<w.n&&w.is(k+1,"here"))return set(row?E_DEL_ROW:E_DEL_COL,cnt);
   }
  }
 }

 // -- Bookkeeper cells (0.28.8)
 {
  Words w=ws0;edit_tail(w);
  const unsigned n=w.n;
  auto rest=[&](unsigned k){return k<n;};
  // go to B7 / select B2 to C5 / select column B
  if(n>=2&&(w.at(0,"go to")||w.at(0,"jump to")||w.at(0,"move to")||w.at(0,"select")||w.at(0,"take me to")||w.at(0,"show me")||w.at(0,"navigate to"))){
   unsigned k=w.at(0,"take me to")||w.at(0,"show me")?3u:(w.at(0,"select")?1u:2u);
   const bool picking=w.is(0,"select");
   while(k<n&&(w.is(k,"cell")||w.is(k,"cells")||w.is(k,"the")))++k;
   Intent t;const unsigned u=rest(k)?sheet_range_at(w,k,t):0;
   if(u&&k+u==n){in.has_range=t.has_range;in.r1=t.r1;in.c1=t.c1;in.r2=t.r2;in.c2=t.c2;(void)picking;return set(E_GOTO);}
  }
  // put 50 in B3 / type hello in A1 / enter 12.50 in C2 / set B3 to 50
  if(n>=3&&(w.is(0,"put")||w.is(0,"type")||w.is(0,"enter")||w.is(0,"write")||w.is(0,"set")||w.is(0,"fill")||w.is(0,"make"))){
   const bool setto=w.is(0,"set")||w.is(0,"make");
   const char* sep=setto?" to ":" in ";
   const int v0=find_ci(sentence,w.is(0,"put")?"put ":w.is(0,"type")?"type ":w.is(0,"enter")?"enter ":w.is(0,"write")?"write ":w.is(0,"fill")?"fill ":w.is(0,"set")?"set ":"make ");
   if(v0>=0){
    const unsigned vl=len(w.is(0,"put")?"put ":w.is(0,"type")?"type ":w.is(0,"enter")?"enter ":w.is(0,"write")?"write ":w.is(0,"fill")?"fill ":w.is(0,"set")?"set ":"make ");
    const int end=edit_sentence_end(sentence);
    int at=-1;
    if(setto){at=find_ci(sentence,sep,v0);}
    else{for(int a=find_ci(sentence,sep,v0);a>=0&&a<end;a=find_ci(sentence,sep,a+1))at=a;}   // the last " in ": the value may contain one
    if(at>0&&at<end){
     char head[256],tail[128];
     edit_slice(sentence,v0+int(vl),at,head,sizeof head);
     edit_slice(sentence,at+int(len(sep)),end,tail,sizeof tail);
     // "set B3 to 50": the cell comes first; "put 50 in B3": the cell comes last
     Words cw;Intent t;bool ok=false;
     const char* cell_text=setto?head:tail;const char* value_text=setto?tail:head;
     split(cell_text,cw);unsigned k=0;
     while(k<cw.n&&(cw.is(k,"cell")||cw.is(k,"the")||cw.is(k,"into")))++k;
     if(k<cw.n){const unsigned u=sheet_range_at(cw,k,t);ok=u&&k+u==cw.n&&t.r1==t.r2&&t.c1==t.c2&&t.r1>=0&&t.r2<sheet_rows-0&&!cw.is(k,"column")&&!cw.is(k,"columns")&&!cw.is(k,"row")&&!cw.is(k,"rows");}
     if(ok&&value_text[0]){
      static const char* lead[]={"the number ","the word ","the text ","the value ","the formula ","number ","text ","value "};
      char val[256];put(val,sizeof val,value_text);
      for(const char* ld:lead){const unsigned m=len(ld);if(find_ci(val,ld)==0&&len(val)>m){unsigned i=0;while(val[i+m]){val[i]=val[i+m];++i;}val[i]=0;break;}}
      in.has_range=true;in.r1=in.r2=t.r1;in.c1=in.c2=t.c1;put(in.text,sizeof in.text,val);
      return set(E_PUT);
     }
    }
   }
  }
  // total this column / total column B / total B2 to B5 / add up B2 to B5 / sum the selection
  if(n>=1&&(w.is(0,"total")||w.is(0,"sum")||w.is(0,"autosum")||w.at(0,"add up")||w.at(0,"add them")||w.at(0,"add these")||w.at(0,"add those")||w.at(0,"please total"))){
   Intent t;
   if(n==1||ws0.find("column")>=0||ws0.find("row")>=0||ws0.find("selection")>=0||ws0.find("selected")>=0||ws0.find("these")>=0||ws0.find("this")>=0||ws0.find("them")>=0||ws0.find("it")>=0||ws0.find("up")>=0||sheet_range_scan(w,1,t)||ws0.find("the numbers")>=0||ws0.find("the cells")>=0){
    const bool named=sheet_range_scan(w,1,t);
    if(named){in.has_range=true;in.r1=t.r1;in.c1=t.c1;in.r2=t.r2;in.c2=t.c2;}
    // "total this column" / "total the column" without a letter: the selected column
    return set(E_TOTAL);
   }
  }
  // what's in B3 / read B3 / what is in cell B3
  if(n>=2&&(w.at(0,"what's in")||w.at(0,"whats in")||w.at(0,"what is in")||w.at(0,"read")||w.at(0,"tell me what's in")||w.at(0,"tell me whats in")||w.at(0,"what does")||w.at(0,"what's the value of")||w.at(0,"what is the value of"))){
   unsigned k=1;while(k<n&&(w.is(k,"in")||w.is(k,"is")||w.is(k,"the")||w.is(k,"cell")||w.is(k,"me")||w.is(k,"what's")||w.is(k,"whats")||w.is(k,"what")||w.is(k,"value")||w.is(k,"of")))++k;
   Intent t;const unsigned u=sheet_range_at(w,k,t);
   if(u&&t.r1==t.r2&&t.c1==t.c2&&!w.is(k,"column")&&!w.is(k,"row")){in.has_range=true;in.r1=in.r2=t.r1;in.c1=in.c2=t.c1;return set(E_READ_CELL);}
  }
  // clear B3 / clear A1 to B5 / clear this cell / clear the selection
  if(n>=2&&(w.is(0,"clear")||w.is(0,"empty")||w.is(0,"wipe")||w.is(0,"blank")||w.is(0,"erase")||w.is(0,"delete"))&&ws0.find("format")<0&&ws0.find("fill")<0){
   unsigned k=1;while(k<n&&(w.is(k,"the")||w.is(k,"cell")||w.is(k,"cells")||w.is(k,"out")))++k;
   Intent t;
   const bool ref=k<n&&sheet_range_at(w,k,t)&&true;
   unsigned u=ref?sheet_range_at(w,k,t):0;
   if(ref&&k+u==n){in.has_range=t.has_range;in.r1=t.r1;in.c1=t.c1;in.r2=t.r2;in.c2=t.c2;return set(E_CLEAR_CELLS);}
   if(w.at(1,"this cell")||w.at(1,"the cell")||w.at(1,"the selection")||w.at(1,"selection")||w.at(1,"the selected cells")||w.at(1,"selected cells")||w.at(1,"these cells")||w.at(1,"this selection")||w.at(1,"the selected")||w.at(1,"the cells")||w.at(1,"this cell out")||w.at(1,"the cell out")||(w.is(0,"empty")&&w.at(1,"this cell")))
    return set(E_CLEAR_CELLS);
  }
  // looks: currency, percent, decimals, alignment, width, colours
  {
   const char* f0=w[0];
   static const char* starts[]={"format","make","set","show","display","change","turn","center","centre","align","left","right","currency","percent","percentage","dollars","money","widen","narrow","narrower","wider","fit","autofit","auto","more","fewer","less","add","fill","shade","highlight","colour","color","paint","text","red","orange","yellow","green","blue","purple","gray","grey","pink","black","white","brown","no","remove","clear","reset","comma","commas","number","general","decimal","decimals","one","another","increase","decrease","drop","reduce","best","please","justify","bold"};
   bool starts_ok=false;for(const char* st:starts)if(eq(f0,st)){starts_ok=true;break;}
   if(starts_ok&&n>=1&&n<=14){
    auto has=[&](const char* x){return w.find(x)>=0;};
    uint8_t sub=0,arg=0,ct=0,cf=0;
    const bool colour=sheet_colour(w,ct,cf);
    const bool fillish=has("fill")||has("background")||has("highlight")||has("shade")||has("shaded")||has("paint")||has("highlighted");
    const bool textish=has("text")||has("font")||has("letters")||has("writing")||has("lettering");
    const bool decimals=has("decimal")||has("decimals");
    if(has("formatting")||has("formats")||(has("format")&&(has("clear")||has("remove")||has("reset")||has("plain"))))sub=SF_CLEAR_FMT;
    else if(decimals&&(has("more")||has("add")||has("another")||has("increase")||has("extra")))sub=SF_MORE_DEC;
    else if(decimals&&(has("fewer")||has("less")||has("remove")||has("decrease")||has("drop")||has("reduce")))sub=SF_LESS_DEC;
    else if(has("currency")||has("dollars")||has("dollar")||has("money"))sub=SF_CURRENCY;
    else if(has("percent")||has("percentage"))sub=SF_PERCENT;
    else if(has("comma")||has("commas")||has("thousands"))sub=SF_COMMA;
    else if(has("general")&&(has("format")||has("as")||has("back")||has("to")))sub=SF_GENERAL;
    else if(has("number")&&(has("as")||has("format")||has("into")||has("to"))&&!has("open"))sub=SF_NUMBER;
    else if(has("justify")||has("align")||has("aligned")||w.is(0,"center")||w.is(0,"centre")||w.is(0,"left")||w.is(0,"right")||has("centered")||has("centre")||has("center")){
     if(has("center")||has("centre")||has("centered")||has("middle"))sub=SF_CENTER;
     else if(has("left"))sub=SF_LEFT;
     else if(has("right"))sub=SF_RIGHT;
    }
    else if(has("wider")||has("widen")||has("wide"))sub=SF_WIDER;
    else if(has("narrower")||has("narrow")||has("shrink"))sub=SF_NARROWER;
    else if(has("autofit")||has("auto fit")||has("best fit")||(has("fit")&&(has("column")||has("columns")||has("text")||has("contents")||has("content")||has("it"))))sub=SF_FIT;
    else if((has("no")||has("remove")||has("clear"))&&(has("fill")||has("highlight")||has("background")||has("shading"))&&!colour){sub=SF_FILL_COLOR;arg=0;}
    else if(colour&&(fillish||(!textish&&!has("it")&&w.n<=3&&false))){sub=SF_FILL_COLOR;arg=cf;}
    else if(colour&&(textish||has("it")||has("this")||has("that")||has("them")||has("cell")||has("cells")||has("column")||has("row")||w.n<=2||has("make")||has("turn")||has("set")||has("color")||has("colour"))){
     sub=SF_TEXT_COLOR;arg=ct;
     if(has("fill")==false&&(has("background")))sub=SF_FILL_COLOR;
    }
    if(sub){
     Intent t;if(sheet_range_scan(w,1,t)){in.has_range=true;in.r1=t.r1;in.c1=t.c1;in.r2=t.r2;in.c2=t.c2;}
     if(sub==SF_FILL_COLOR&&!arg&&colour&&fillish)arg=cf;
     in.sub=sub;in.arg=arg;
     return set(E_FORMAT);
    }
   }
  }
 }
 // -- erasing
 if(ws0.is(0,"delete")||ws0.is(0,"erase")||ws0.is(0,"remove")||ws0.is(0,"kill")||ws0.at(0,"take out")||ws0.at(0,"get rid of")){
  Words w=ws0;edit_tail(w);
  unsigned k=(w.at(0,"take out")||w.at(0,"get rid of"))?(w.at(0,"take out")?2u:3u):1u;
  auto skip=[&]{while(k<w.n&&(w.is(k,"the")||w.is(k,"that")||w.is(k,"this")||w.is(k,"my")||w.is(k,"your")))++k;};
  skip();
  bool back=true;
  if(k<w.n&&(w.is(k,"last")||w.is(k,"previous")||w.is(k,"final")||w.is(k,"preceding"))){++k;}
  else if(k<w.n&&(w.is(k,"next")||w.is(k,"following"))){back=false;++k;}
  else if(k<w.n&&(w.is(k,"current")||w.is(k,"whole")||w.is(k,"entire")))++k;
  int cnt=1;
  {const int v=edit_count(w,k);if(v>0&&k+1<w.n){cnt=v;++k;}}
  if(k+1==w.n){
   if(w.is(k,"word")||w.is(k,"words"))return set(back?E_DEL_WORDS_BACK:E_DEL_WORDS_FWD,cnt);
   if(w.is(k,"line")||w.is(k,"lines"))return set(E_ERASE_LINE,cnt);
   if(w.is(k,"sentence")||w.is(k,"sentences"))return set(E_DEL_SENTENCE,cnt);
   if(w.is(k,"paragraph")||w.is(k,"paragraphs"))return set(E_DEL_PARAGRAPH,cnt);
  }
  return false;
 }
 // -- find (only when she is told it is in the document, so "find my letter to Bob" still searches files)
 {
  static const char* verbs[]={"find ","search for ","look for ","highlight "};
  const bool names_doc=ws0.find("in the document")>=0||ws0.find("in this document")>=0||ws0.find("in my document")>=0||ws0.find("in the letter")>=0||ws0.find("in this letter")>=0||ws0.find("in my letter")>=0||ws0.find("in wordsmith")>=0||ws0.find("in the text")>=0||ws0.find("in this text")>=0||ws0.find("on this page")>=0||ws0.find("in the doc")>=0||ws0.find("in this doc")>=0||ws0.find("in this file")>=0||ws0.find("in the sheet")>=0||ws0.find("in this sheet")>=0||ws0.find("in the spreadsheet")>=0||ws0.find("in this spreadsheet")>=0||ws0.find("in bookkeeper")>=0||ws0.find("in the worksheet")>=0||ws0.find("on this sheet")>=0||ws0.find("in my sheet")>=0||ws0.find("in my spreadsheet")>=0;
  const bool and_replace=ws0.find("replace")>=0||ws0.find("change")>=0;
  if(names_doc&&!and_replace){
   for(const char* v:verbs){
    char vb[16];unsigned l=0;while(v[l]&&v[l]!=' ')vb[l]=v[l],++l;
    vb[l]=0;
    if(ws0.at(0,vb)&&ws0.n>ws0.count(v)){
     const int a=find_ci(sentence,v);if(a<0)continue;
     const int b=edit_sentence_end(sentence);
     edit_slice(sentence,a+int(len(v)),b,in.text,sizeof in.text);
     // "the word cat" -> "cat"
     static const char* lead[]={"the word ","the words ","the phrase ","the text ","word ","phrase ","for "};
     for(const char* ld:lead){const unsigned n=len(ld);if(find_ci(in.text,ld)==0&&len(in.text)>n){unsigned i=0;while(in.text[i+n]){in.text[i]=in.text[i+n];++i;}in.text[i]=0;break;}}
     if(in.text[0])return set(E_FIND);
    }
   }
  }
  // "search the document for X"
  static const char* sd[]={"search the sheet for ","search the spreadsheet for ","search this sheet for ","look in the sheet for ","search the document for ","search this document for ","search my document for ","search the letter for ","search this letter for ","look in the document for ","look through the document for "};
  for(const char* v:sd){
   if(find_ci(sentence,v)==0){edit_slice(sentence,int(len(v)),int(len(sentence)),in.text,sizeof in.text);if(in.text[0])return set(E_FIND);}
  }
  // "find the word X"
  if(ws0.at(0,"find the word")||ws0.at(0,"find the phrase")||ws0.at(0,"find the words")){
   const int a=find_ci(sentence,"find the ");int a2=a;
   a2+=int(len("find the "));while(sentence[a2]&&sentence[a2]!=' ')++a2;
   edit_slice(sentence,a2,int(len(sentence)),in.text,sizeof in.text);
   if(in.text[0])return set(E_FIND);
  }
 }
 // -- replace
 {
  const bool rep=ws0.is(0,"replace");
  const bool chg=ws0.is(0,"change")&&(ws0.is(1,"all")||ws0.is(1,"every")||ws0.is(1,"each"));
  if(rep||chg){
   const char* sep=rep?" with ":" to ";
   const int s0=find_ci(sentence,rep?"replace ":"change ");
   const int end=edit_sentence_end(sentence);
   const int at=find_ci(sentence,sep,s0);
   if(s0<0||at<0||at>=end)return false;
   char pat[256],rp[128];
   edit_slice(sentence,s0+int(len(rep?"replace ":"change ")),at,pat,sizeof pat);
   edit_slice(sentence,at+int(len(sep)),end,rp,sizeof rp);
   bool all=chg;
   // "all" / "every" / "each" / "everywhere" / "throughout" make it a replace-all
   Words w=ws0;
   edit_tail(w);
   if(ws0.find("everywhere")>=0||ws0.find("throughout")>=0||ws0.find("whole document")>=0||ws0.find("entire document")>=0)all=true;
   if(w.is(1,"all")||w.is(1,"every")||w.is(1,"each"))all=true;
   static const char* lead[]={"all of the ","all the ","all ","every ","each ","every occurrence of ","all occurrences of ","every instance of ","all instances of ","every time ","the word ","the words ","the phrase ","occurrences of ","instances of "};
   for(bool again=true;again;){again=false;for(const char* ld:lead){const unsigned n=len(ld);if(find_ci(pat,ld)==0&&len(pat)>n){unsigned i=0;while(pat[i+n]){pat[i]=pat[i+n];++i;}pat[i]=0;again=true;break;}}}
   static const char* rlead[]={"the word ","the words ","the phrase "};
   for(bool again=true;again;){again=false;for(const char* ld:rlead){const unsigned n=len(ld);if(find_ci(rp,ld)==0&&len(rp)>n){unsigned i=0;while(rp[i+n]){rp[i]=rp[i+n];++i;}rp[i]=0;again=true;break;}}}
   if(!pat[0]||(!rp[0]&&!rep))return false;
   put(in.text,sizeof in.text,pat);put(in.name,sizeof in.name,rp);
   return set(all?E_REPLACE_ALL:E_REPLACE);
  }
 }
 #undef EDIT_LIST
 return false;
}


// "Explain MOKI 64", "tell me about Wordsmith", "who made this operating system": in.sub is the topic.
inline bool understand_about(const Words& ws,Intent& in){
 const bool lead=ws.is(0,"explain")||ws.is(0,"describe")||ws.at(0,"tell me about")||ws.at(0,"tell me everything about")||ws.at(0,"tell me all about")||ws.at(0,"talk about")||ws.at(0,"talk to me about")||ws.at(0,"what is")||ws.at(0,"what's")||ws.at(0,"whats")||ws.at(0,"what are")||ws.at(0,"who made")||ws.at(0,"who wrote")||ws.at(0,"who created")||ws.at(0,"who built")||ws.at(0,"who designed")||ws.at(0,"who is the author")||ws.at(0,"who is the creator")||ws.at(0,"how does")||ws.at(0,"how do i run")||ws.at(0,"how do i build")||ws.at(0,"walk me through")||ws.at(0,"what can")||ws.at(0,"what does")||ws.at(0,"what programs")||ws.at(0,"what apps")||ws.at(0,"which programs")||ws.at(0,"what drives")||ws.at(0,"what keys")||ws.at(0,"what shortcuts");
 if(!lead||ws.n>14)return false;
 const bool explain=ws.is(0,"explain")||ws.is(0,"describe")||ws.at(0,"tell me about")||ws.at(0,"tell me everything about")||ws.at(0,"tell me all about")||ws.at(0,"talk about")||ws.at(0,"talk to me about")||ws.at(0,"walk me through");
 const bool moki=ws.find("moki")>=0||ws.find("moki64")>=0||ws.find("moki-64")>=0||ws.find("joe os")>=0||ws.find("operating system")>=0||ws.find("this os")>=0||ws.find("the os")>=0;
 const bool all=ws.find("everything")>=0||ws.find("all about")>=0||ws.find("in detail")>=0||ws.find("in depth")>=0||ws.find("full")>=0||ws.find("whole")>=0||ws.find("complete")>=0||ws.find("all of it")>=0;
 uint8_t t=255;
 if(ws.find("wordsmith")>=0||ws.find("tuey")>=0)t=AB_WORDSMITH;
 else if(ws.find("bookkeeper")>=0||ws.find("bubba")>=0)t=AB_BOOKKEEPER;
 else if(ws.find("navigator")>=0||ws.find("file manager")>=0)t=AB_NAVIGATOR;
 else if(ws.find("my network")>=0)t=AB_NETWORK;
 else if(explain&&(ws.find("console")>=0||ws.find("command line")>=0||ws.find("command prompt")>=0))t=AB_CONSOLE;
 else if(explain&&ws.find("browser")>=0)t=AB_BROWSER;
 else if(explain&&ws.find("calculator")>=0)t=AB_CALCULATOR;
 else if(explain&&ws.find("ruth")>=0&&ws.find("yourself")<0)t=AB_RUTH;
 else if(!moki&&!explain)return false;
 if(t==255){
  if(!moki)return false;
  if(ws.find("multitask")>=0||ws.find("multitasking")>=0||ws.find("multi-tasking")>=0||ws.find("multi tasking")>=0)t=AB_MULTITASK;
  else if(ws.find("who")>=0&&(ws.find("made")>=0||ws.find("wrote")>=0||ws.find("created")>=0||ws.find("built")>=0||ws.find("designed")>=0||ws.find("author")>=0||ws.find("creator")>=0||ws.find("owns")>=0))t=AB_MAKER;
  else if(ws.find("shortcuts")>=0||ws.find("keys")>=0||ws.find("shortcut")>=0)t=AB_KEYS;
  else if(ws.find("print")>=0||ws.find("printing")>=0)t=AB_PRINTING;
  else if(ws.find("drives")>=0||ws.find("drive")>=0||ws.find("file system")>=0||ws.find("joefs")>=0||ws.find("fat32")>=0||ws.find("disk")>=0||ws.find("files")>=0)t=AB_FILES;
  else if(ws.find("network")>=0||ws.find("networking")>=0||ws.find("internet")>=0||ws.find("lwip")>=0)t=AB_NETWORKING;
  else if(ws.find("programs")>=0||ws.find("apps")>=0||ws.find("applications")>=0||ws.find("software")>=0||ws.find("come with")>=0||ws.find("comes with")>=0)t=AB_PROGRAMS;
  else if(ws.find("boot")>=0||ws.find("written in")>=0||ws.find("language")>=0||ws.find("inside")>=0||ws.find("work")>=0||ws.find("works")>=0||ws.find("built")>=0||ws.find("kernel")>=0||ws.find("architecture")>=0)t=AB_INSIDE;
  else if(ws.find("run")>=0||ws.find("install")>=0||ws.find("build")>=0||ws.find("requirements")>=0||ws.find("hardware")>=0||ws.find("qemu")>=0)t=AB_RUNNING;
  else if(ws.find("name")>=0||ws.find("called")>=0||ws.find("stand")>=0||ws.find("slogan")>=0)t=AB_NAME;
  else if(ws.find("do")>=0||ws.find("does")>=0||ws.find("can")>=0)t=AB_PROGRAMS;
  else t=AB_OVERVIEW;
  if(all)t=AB_EVERYTHING;
 }
 // "what is the console?" and similar without "explain" are left to the ordinary answers.
 in.kind=K_ABOUT;in.sub=t;return true;
}

inline Intent understand(const char* sentence,int64_t today,int now_minute){
 Intent in;Words ws;split(sentence,ws);tidy(ws);join_dots(ws);
 if(!ws.n)return in;
 if(ws.n>3&&(ws.is(0,"yes")||ws.is(0,"yeah")||ws.is(0,"sure"))){   // "yes, take a letter to John"
  char rest[400];ws.join(1,ws.n,rest,sizeof rest);
  Intent r=understand(rest,today,now_minute);if(r.kind!=K_NONE&&r.kind!=K_QUESTION)return r;
 }
 const char* w0=ws[0];
 if(ws.n<=7&&(ws.find("lexicon")>=0||ws.at(0,"teach you")||ws.at(0,"i want to teach you")||ws.at(0,"let me teach you")||ws.at(0,"teach ruth"))){in.kind=K_LEXICON;return in;}
 if(understand_ai(ws,in))return in;
 if(understand_about(ws,in))return in;
 if(understand_edit(sentence,ws,in))return in;
 // -- conversation
 if(understand_more(ws,today,now_minute,in))return in;
 if(ws.n<=3&&(ws.is(0,"hello")||ws.is(0,"hi")||ws.at(0,"good morning")||ws.at(0,"good afternoon")||ws.at(0,"good evening")||ws.is(0,"hey"))){in.kind=K_GREETING;return in;}
 if(ws.is(0,"thanks")||ws.at(0,"thank you")||ws.at(0,"thank u")||ws.is(0,"cheers")){in.kind=K_THANKS;return in;}
 if(ws.at(0,"who are you")||ws.at(0,"what is your name")||ws.at(0,"what's your name")||ws.at(0,"whats your name")||ws.at(0,"why are you called ruth")||ws.at(0,"who is ruth")||ws.at(0,"tell me about yourself")){in.kind=K_WHO;return in;}
 if(ws.is(0,"help")||ws.at(0,"what can you do")||ws.at(0,"what can i say")||ws.at(0,"what do you do")||ws.is(0,"commands")||ws.at(0,"show me what you can do")){in.kind=K_HELP;return in;}
 if(ws.n<=3&&ws.find("reminder")<0&&ws.find("reminders")<0&&ws.find("timer")<0&&ws.find("timers")<0&&(ws.is(0,"stop")||ws.is(0,"cancel")||ws.at(0,"never mind")||ws.is(0,"nevermind")||ws.is(0,"quiet")||ws.at(0,"be quiet")||ws.at(0,"stop talking")||ws.at(0,"shut up")||ws.at(0,"forget it"))&&!ws.at(0,"stop dictation")){in.kind=K_STOP;return in;}
 {static const char* off[]={"voice off","turn off voice","turn off your voice","turn voice off","turn the voice off","mute","mute yourself","stop listening","turn off the microphone","microphone off","mic off"};
  static const char* on[]={"voice on","turn on voice","turn on your voice","turn voice on","turn the voice on","unmute","start listening","turn on the microphone","microphone on","mic on"};
  for(const char* p:off)if(ws.at(0,p)&&ws.count(p)==ws.n){in.kind=K_VOICE_OFF;return in;}
  for(const char* p:on)if(ws.at(0,p)&&ws.count(p)==ws.n){in.kind=K_VOICE_ON;return in;}}
 {static const char* st[]={"settings","your settings","open your settings","show your settings","change your settings","show me your settings","ruth's settings","open ruth's settings","voice settings","your voice settings"};
  for(const char* p:st)if(ws.at(0,p)&&ws.count(p)==ws.n){in.kind=K_RUTH_SETTINGS;return in;}}
 if(understand_path(sentence,ws,in))return in;
 if(ws.at(0,"where do you look for files")||ws.at(0,"where do you look")||ws.at(0,"where do you search")){in.kind=K_PATH_SHOW;return in;}
 if((ws.at(0,"my name is")&&ws.n>3)||(ws.at(0,"call me")&&ws.n>2)||(ws.at(0,"sign my letters")&&ws.n>3)){
  const unsigned k=ws.at(0,"call me")?2:3;unsigned e=ws.n;if(ws.is(e-1,"please"))--e;ws.join(k,e,in.text,sizeof in.text);in.kind=K_MY_NAME;return in;}
 if(ws.at(0,"say that again")||ws.at(0,"repeat that")||ws.at(0,"what did you say")||ws.at(0,"come again")||ws.is(0,"pardon")){in.kind=K_REPEAT;return in;}
 // -- letters, memos and dictation
 {static const char* letter[]={"take a letter","write a letter","start a letter","begin a letter","dictate a letter","new letter","compose a letter","type a letter","draft a letter","take down a letter","make a letter"};
  for(const char* p:letter)if(ws.at(0,p)){in.kind=K_LETTER;unsigned k=ws.count(p);if(ws.is(k,"to")||ws.is(k,"for")){++k;}else k=ws.n;ws.join(k,ws.n,in.text,sizeof in.text);return in;}
  static const char* memo[]={"take a memo","write a memo","start a memo","new memo","dictate a memo","take a memorandum","draft a memo"};
  for(const char* p:memo)if(ws.at(0,p)){in.kind=K_MEMO;unsigned k=ws.count(p);if(ws.is(k,"to")||ws.is(k,"for")){++k;ws.join(k,ws.n,in.text,sizeof in.text);}return in;}
  static const char* dict[]={"take dictation","start dictation","begin dictation","start dictating","dictation","take a dictation","type what i say","write what i say","take this down","take down what i say","dictate"};
  for(const char* p:dict)if(ws.at(0,p)&&ws.count(p)==ws.n){in.kind=K_DICTATE;return in;}
  static const char* stop[]={"stop dictation","end dictation","stop dictating","stop taking dictation","finish dictation","end of dictation","end of letter","end letter","end the letter","that's all","that is all","that'll be all","end of memo","end memo","stop typing","stop listening"};
  for(const char* p:stop)if(ws.at(0,p)){in.kind=K_DICTATE_STOP;return in;}
  if(ws.at(0,"new document")||ws.at(0,"start a new document")||ws.at(0,"new page")||ws.at(0,"blank document")||ws.at(0,"start a document")||ws.at(0,"create a document")||ws.at(0,"create a new document")||ws.at(0,"open a new document")){in.kind=K_NEW_DOC;return in;}
 }
 // -- saving, printing, reading back, signing
 if(ws.is(0,"save")){
  bool used[max_words]{};char d=0;if(find_drive(ws,d,used))in.drive=d;
  in.kind=K_SAVE;unsigned k=1;while(k<ws.n&&(ws.is(k,"it")||ws.is(k,"this")||ws.is(k,"that")||ws.is(k,"the")||ws.is(k,"my")||ws.is(k,"letter")||ws.is(k,"document")||ws.is(k,"memo")||ws.is(k,"file")))++k;
  if(ws.is(k,"as")||ws.is(k,"under")||(ws.is(k,"with")&&ws.at(k+1,"the name"))){k+=ws.is(k,"with")?3:1;if(ws.is(k,"name")||ws.is(k,"called"))++k;char t[128];t[0]=0;for(unsigned i=k;i<ws.n;++i){if(used[i])continue;if(t[0])cat(t,sizeof t," ");cat(t,sizeof t,ws[i]);}put(in.name,sizeof in.name,t);}
  return in;
 }
 if(ws.is(0,"print")&&ws.n<=6){   // 0.28.12: "print the spreadsheet", "print this sheet", "print my letter", "print it"
  in.kind=K_PRINT;
  if(ws.find("sheet")>=0||ws.find("spreadsheet")>=0||ws.find("worksheet")>=0||ws.find("workbook")>=0||ws.find("bookkeeper")>=0||ws.find("page")>=0||ws.find("budget")>=0)in.app=APP_BOOKKEEPER;
  else if(ws.find("document")>=0||ws.find("letter")>=0||ws.find("memo")>=0||ws.find("wordsmith")>=0||ws.find("essay")>=0)in.app=APP_WORDSMITH;
  return in;
 }
 if(ws.at(0,"read it back")||ws.at(0,"read that back")||ws.at(0,"read back")||ws.at(0,"read it to me")||ws.at(0,"read me the letter")||ws.at(0,"read the letter")||ws.at(0,"read the document")||ws.at(0,"read it")||ws.at(0,"read me what i wrote")||ws.at(0,"read what i wrote")||ws.at(0,"read this")){in.kind=K_READ_BACK;return in;}
 if(ws.at(0,"sign it")||ws.at(0,"sign the letter")||ws.at(0,"sign off")||ws.at(0,"close the letter")||ws.at(0,"add my signature")){in.kind=K_SIGN;unsigned k=2;if(ws.at(0,"sign the letter")||ws.at(0,"close the letter")||ws.at(0,"add my signature"))k=3;if(ws.is(k,"as")||ws.is(k,"from")||ws.is(k,"with"))++k;ws.join(k,ws.n,in.text,sizeof in.text);return in;}
 // -- reminders and timers
 if(ws.at(0,"remind me")||ws.at(0,"set a reminder")||ws.at(0,"set a timer")||ws.at(0,"start a timer")||ws.at(0,"timer for")||ws.at(0,"set timer")||ws.at(0,"wake me")||ws.at(0,"alert me")||ws.at(0,"set an alarm")){
  in.kind=K_REMIND;bool used[max_words]{};unsigned start=2;
  if(ws.at(0,"set a reminder")||ws.at(0,"set a timer")||ws.at(0,"start a timer")||ws.at(0,"set an alarm"))start=3;
  if(ws.at(0,"timer for")||ws.at(0,"set timer"))start=ws.at(0,"set timer")?2:1;
  for(unsigned i=start;i<ws.n;++i){unsigned u=read_when(ws,i,today,now_minute,in);if(u){for(unsigned j=i;j<i+u;++j)used[j]=true;break;}}
  if(in.delay<=0&&in.at_minute<0){in.kind=K_NONE;put(in.text,sizeof in.text,"when");return in;}
  unsigned k=start;if(ws.is(k,"to")||ws.is(k,"that")||ws.is(k,"about")||ws.is(k,"for"))++k;
  char t[256];rest_text(ws,k,ws.n,used,t,sizeof t);
  // a trailing "to"/"that" left by "remind me in 5 minutes to call bob"
  Words rest;split(t,rest);if(rest.is(0,"to")||rest.is(0,"that")||rest.is(0,"about"))rest.drop(0);rest.join(0,rest.n,in.text,sizeof in.text);
  return in;
 }
 if(ws.at(0,"what are my reminders")||ws.at(0,"list my reminders")||ws.at(0,"list reminders")||ws.at(0,"show my reminders")||ws.at(0,"show reminders")||ws.at(0,"any reminders")||ws.at(0,"do i have any reminders")||ws.at(0,"what reminders")||ws.at(0,"how long is left")||ws.at(0,"how much time is left")){in.kind=K_LIST_REMINDERS;return in;}
 if((ws.is(0,"cancel")||ws.is(0,"clear")||ws.is(0,"delete")||ws.is(0,"stop")||ws.is(0,"remove"))&&(ws.find("reminder")>=0||ws.find("reminders")>=0||ws.find("timer")>=0||ws.find("timers")>=0||ws.find("alarm")>=0)){in.kind=K_CANCEL_REMINDERS;return in;}
 // -- notes
 if(ws.at(0,"make a note")||ws.at(0,"take a note")||ws.at(0,"note that")||ws.at(0,"write down")||ws.at(0,"jot down")||ws.at(0,"add a note")||ws.at(0,"remember that")||ws.at(0,"remember to")||ws.at(0,"note")){
  unsigned k=ws.at(0,"note")&&!ws.at(0,"note that")?1:2;if(ws.at(0,"make a note")||ws.at(0,"take a note")||ws.at(0,"add a note"))k=3;
  if(ws.is(k,"that")||ws.is(k,"of")||(ws.is(k,"to")&&ws.at(0,"add a note")))++k;
  if(ws.at(0,"remember to")){k=0;}
  ws.join(k,ws.n,in.text,sizeof in.text);
  if(in.text[0]){in.kind=K_NOTE;return in;}
 }
 if(ws.at(0,"show my notes")||ws.at(0,"read my notes")||ws.at(0,"open my notes")||ws.at(0,"what are my notes")||ws.at(0,"show notes")||ws.at(0,"show me my notes")||ws.at(0,"my notes")){in.kind=K_SHOW_NOTES;return in;}
 // -- the time and the date
 if(ws.at(0,"what time is it")||ws.at(0,"what's the time")||ws.at(0,"whats the time")||ws.at(0,"what is the time")||ws.at(0,"tell me the time")||ws.at(0,"the time")||(ws.is(0,"time")&&ws.n==1)||ws.at(0,"do you have the time")){in.kind=K_TIME;return in;}
 if(ws.at(0,"what's the date")||ws.at(0,"whats the date")||ws.at(0,"what is the date")||ws.at(0,"what's today's date")||ws.at(0,"what is today's date")||ws.at(0,"what day is it")||ws.at(0,"what day is today")||ws.at(0,"what's today")||ws.at(0,"what is today")||ws.at(0,"today's date")||ws.at(0,"tell me the date")||ws.at(0,"what's the day")||(ws.is(0,"date")&&ws.n==1)){in.kind=K_DATE;return in;}
 // -- free space, network, backups
 if((ws.find("space")>=0&&(ws.is(0,"how")||ws.is(0,"what's")||ws.is(0,"check")))||ws.at(0,"how full")||ws.at(0,"disk space")||ws.at(0,"free space")){in.kind=K_FREE_SPACE;return in;}
 if(ws.at(0,"scan the network")||ws.at(0,"scan my network")||ws.at(0,"scan network")||ws.at(0,"what's on my network")||ws.at(0,"what is on my network")||ws.at(0,"find my printer")||ws.at(0,"find the printer")||ws.at(0,"find printers")||ws.at(0,"find my printers")){in.kind=K_SCAN_NETWORK;return in;}
 if(ws.at(0,"back up")||ws.is(0,"backup")||ws.at(0,"make a backup")){in.kind=K_BACKUP;bool u[max_words]{};char d=0;find_drive(ws,d,u);in.type=ws.find("sheets")>=0||ws.find("spreadsheets")>=0?DT_SHEETS:(ws.find("everything")>=0||ws.find("files")>=0?DT_ALL:DT_DOCUMENTS);return in;}
 if(ws.is(0,"copy")){
  bool used[max_words]{};char d=0;
  if(find_drive(ws,d,used)&&d=='B'){
   if(ws.find("documents")>=0||ws.find("letters")>=0||ws.at(1,"everything")||ws.at(1,"all my files")){in.kind=K_BACKUP;in.type=ws.find("everything")>=0||ws.find("files")>=0?DT_ALL:DT_DOCUMENTS;return in;}
   in.kind=K_COPY_TO_B;char t[128];t[0]=0;for(unsigned i=1;i<ws.n;++i){if(used[i])continue;if(ws.is(i,"the")&&!t[0])continue;if(ws.is(i,"file")&&!t[0])continue;if(ws.is(i,"document")&&!t[0])continue;if(t[0])cat(t,sizeof t," ");cat(t,sizeof t,ws[i]);}
   put(in.name,sizeof in.name,t);return in;
  }
 }
 // -- the web
 {static const char* search[]={"search the web for","search the internet for","search online for","search for","look up","google","search the web","search online","web search for","find on the web","find online"};
  for(const char* p:search)if(ws.at(0,p)){const unsigned c=ws.count(p);if(c<ws.n&&!(ws.find("document")>=0||ws.find("documents")>=0||ws.find("files")>=0||ws.find("letters")>=0||ws.find("file")>=0)){in.kind=K_WEB_SEARCH;ws.join(c,ws.n,in.text,sizeof in.text);return in;}}
  // "go to example.com", "open the website example dot com", "browse to ..."
  unsigned k=0;bool site=false;
  if(ws.at(0,"go to")||ws.at(0,"browse to")||ws.at(0,"navigate to")){k=2;site=true;}
  else if(ws.at(0,"open the website")||ws.at(0,"open website")||ws.at(0,"visit")||ws.at(0,"open the web page")||ws.at(0,"open the page")){k=ws.at(0,"visit")?1:ws.at(0,"open website")?2:3;if(ws.at(0,"open the web page"))k=4;site=true;}
  else if(ws.is(0,"open")||ws.is(0,"show"))k=1;
  char url[256];url[0]=0;bool dotted=false;
  for(unsigned i=k;i<ws.n;++i){
   if(ws.is(i,"dot")&&i+1<ws.n){cat(url,sizeof url,".");dotted=true;continue;}
   if(ws.is(i,"slash")){cat(url,sizeof url,"/");continue;}
   if(ws.is(i,"colon")){cat(url,sizeof url,":");continue;}
   cat(url,sizeof url,ws[i]);
   for(const char* q=ws[i];*q;++q)if(*q=='.')dotted=true;
  }
  const bool looks=dotted&&(has(url,".com")||has(url,".org")||has(url,".net")||has(url,".edu")||has(url,".gov")||has(url,".io")||has(url,".uk")||has(url,".us")||has(url,".ca")||has(url,".info")||has(url,"http")||has(url,"www."));
  if((site&&url[0])||(k&&looks)){in.kind=K_WEB_GO;put(in.text,sizeof in.text,url);return in;}
 }
 // -- closing a program
 if(ws.is(0,"close")||ws.is(0,"quit")||ws.is(0,"exit")||ws.is(0,"shut")){
  unsigned k=1;if(ws.is(0,"shut")&&ws.is(1,"down"))k=2;App a=APP_NONE;if(read_app(ws,k,a)){in.kind=K_CLOSE;in.app=a;return in;}
 }
 // -- finding documents
 {
  const bool asks=ws.is(0,"find")||ws.is(0,"show")||ws.is(0,"list")||ws.is(0,"search")||ws.is(0,"display")||ws.is(0,"which")||ws.is(0,"what")||ws.is(0,"get")||ws.is(0,"look")||ws.is(0,"where")||ws.is(0,"give")||ws.is(0,"locate")||ws.is(0,"bring")||ws.is(0,"did")||ws.is(0,"have");
  int noun=-1;DocType type=DT_DOCUMENTS;
  static const char* docs[]={"documents","document","docs","letters","letter","memos","memo","files","file","sheets","sheet","spreadsheets","spreadsheet","work","everything","anything","things","stuff","notes","writing"};
  for(unsigned i=0;i<ws.n&&noun<0;++i)for(const char* d:docs)if(ws.is(i,d)){noun=int(i);
   if(eq(d,"files")||eq(d,"file")||eq(d,"everything")||eq(d,"anything")||eq(d,"things")||eq(d,"stuff"))type=DT_ALL;
   if(eq(d,"sheets")||eq(d,"sheet")||eq(d,"spreadsheets")||eq(d,"spreadsheet"))type=DT_SHEETS;
   break;}
  const bool wrote=ws.find("wrote")>=0||ws.find("written")>=0||ws.find("worked")>=0||ws.find("typed")>=0||ws.find("made")>=0||ws.find("created")>=0||ws.find("saved")>=0||ws.find("edited")>=0||ws.find("changed")>=0||ws.find("modified")>=0;
  if(asks&&(noun>=0||wrote)&&!(ws.is(0,"what")&&ws.n<=2)){
   in.kind=K_FIND;in.type=type;
   if(ws.find("created")>=0||ws.find("made")>=0||ws.find("wrote")>=0||ws.find("written")>=0||ws.find("started")>=0||ws.find("typed")>=0)in.field=DF_CREATED;
   if(ws.find("work on")>=0||ws.find("modified")>=0||ws.find("changed")>=0||ws.find("edited")>=0||ws.find("updated")>=0||ws.find("saved")>=0||ws.find("worked")>=0||ws.find("last touched")>=0)in.field=DF_MODIFIED;
   bool used[max_words]{};
   char d=0;if(find_drive(ws,d,used))in.drive=d;
   find_date(ws,today,in.when,used);
   // named X / called X / titled X; containing X / about X / mentioning X / to X (letters)
   for(unsigned i=0;i<ws.n;++i){
    if(used[i])continue;
    const bool name=ws.is(i,"named")||ws.is(i,"called")||ws.is(i,"titled")||ws.at(i,"with the name")||ws.at(i,"whose name has");
    const bool text=ws.is(i,"containing")||ws.is(i,"contains")||ws.is(i,"mentioning")||ws.is(i,"mention")||ws.is(i,"about")||ws.at(i,"with the word")||ws.at(i,"that say")||ws.at(i,"that says")||ws.at(i,"with the words")||(ws.is(i,"to")&&noun>=0&&(has(ws[noun],"letter")||has(ws[noun],"memo"))&&int(i)>noun);
    if(!name&&!text)continue;
    unsigned k=i+1;if(ws.at(i,"with the name")||ws.at(i,"with the word")||ws.at(i,"with the words")||ws.at(i,"whose name has"))k=i+3;if(ws.at(i,"that say")||ws.at(i,"that says"))k=i+2;
    if(ws.is(k,"the")&&ws.is(i,"about"))++k;
    unsigned e=k;while(e<ws.n&&!used[e]&&!(ws.is(e,"on")||ws.is(e,"from")||ws.is(e,"since")||ws.is(e,"before")||ws.is(e,"after")||ws.is(e,"in")||ws.is(e,"that")||ws.is(e,"which")||ws.is(e,"i")||ws.is(e,"created")||ws.is(e,"made")||ws.is(e,"written")||ws.is(e,"saved")))++e;
    char t[128];ws.join(k,e,t,sizeof t);
    if(name)put(in.name,sizeof in.name,t);else put(in.contains,sizeof in.contains,t);
    for(unsigned j=i;j<e;++j)used[j]=true;
   }
   return in;
  }
 }
 // -- opening: a result by number, the last document, a program, a file or folder
 if(ws.is(0,"open")||ws.is(0,"start")||ws.is(0,"launch")||ws.is(0,"run")||ws.is(0,"show")||ws.at(0,"bring up")||ws.at(0,"pull up")||ws.is(0,"load")||ws.is(0,"continue")||ws.is(0,"resume")||ws.is(0,"number")||ws.is(0,"the")||ws.is(0,"go")){
  unsigned k=ws.at(0,"bring up")||ws.at(0,"pull up")?2:ws.is(0,"number")||ws.is(0,"the")?0:1;
  if(ws.is(0,"go")){if(!ws.is(1,"to"))goto not_open;k=2;}
  // number N / the second one / N
  {unsigned j=k;if(ws.is(j,"up"))++j;if(ws.is(j,"the"))++j;if(ws.is(j,"number")||ws.is(j,"result")||ws.is(j,"item")||ws.is(j,"no"))++j;
   int64_t v=0;bool ord=false;const unsigned u=read_number(ws,j,v,&ord);
   if(u&&v>0&&v<1000&&(j+u==ws.n||ws.is(j+u,"one")||ws.is(j+u,"file")||ws.is(j+u,"document")||ws.is(j+u,"result"))&&!(ws.is(j+u,"one")&&!ord&&false)){in.kind=K_OPEN_RESULT;in.number=v;return in;}
   if(ws.is(j,"last")&&(ws.is(j+1,"one")||j+1==ws.n)&&ws.find("letter")<0&&ws.find("document")<0){in.kind=K_OPEN_RESULT;in.number=-1;return in;}
  }
  if(ws.is(0,"number")||ws.is(0,"the"))goto not_open;
  App a=APP_NONE;if(read_app(ws,k,a)){in.kind=K_LAUNCH;in.app=a;return in;}
  // the last / latest / most recent letter, what I was working on
  if(ws.find("last")>=0||ws.find("latest")>=0||ws.find("recent")>=0||ws.find("newest")>=0||ws.at(k,"what i was working on")||ws.at(k,"where i left off")||ws.is(0,"continue")||ws.is(0,"resume")){
   in.kind=K_OPEN_LAST;in.type=ws.find("sheet")>=0||ws.find("spreadsheet")>=0?DT_SHEETS:DT_DOCUMENTS;return in;
  }
  bool used[max_words]{};char d=0;if(find_drive(ws,d,used))in.drive=d;
  char t[128];t[0]=0;
  for(unsigned i=k;i<ws.n;++i){if(used[i])continue;if(!t[0]&&(ws.is(i,"the")||ws.is(i,"my")||ws.is(i,"file")||ws.is(i,"document")||ws.is(i,"folder")||ws.is(i,"called")||ws.is(i,"named")))continue;if(t[0])cat(t,sizeof t," ");cat(t,sizeof t,ws[i]);}
  // 0.28.1: "guitars bks" is guitars.bks; a name with a type loses apostrophes ("guitar's.bks")
  {unsigned l=len(t);bool dot=false;for(unsigned i=0;i<l;++i)if(t[i]=='.')dot=true;
   if(!dot){int sp=-1;for(unsigned i=0;i<l;++i)if(t[i]==' ')sp=int(i);if(sp>0&&known_type(t+sp+1)){t[sp]='.';dot=true;}}
   if(dot){unsigned o=0;for(unsigned i=0;t[i];++i)if(t[i]!='\'')t[o++]=t[i];t[o]=0;}}
  if(t[0]||in.drive){in.kind=K_OPEN_NAME;put(in.name,sizeof in.name,t);return in;}
 }
 not_open:
 // -- arithmetic: "what is 12 times 7", "calculate 15% of 80", "12 x 7"
 {unsigned k=0;
  if(ws.at(0,"what is")||ws.at(0,"how much is")||ws.at(0,"work out"))k=2;else if(ws.is(0,"what's")||ws.is(0,"whats")||ws.is(0,"calculate")||ws.is(0,"compute")||ws.is(0,"solve"))k=1;
  if(read_math(ws,k,in)){in.kind=K_MATH;return in;}
  in.math_n=0;
 }
 (void)w0;
 // a question she has no answer for: she offers to look it up on the web
 if(ws.is(0,"what")||ws.is(0,"what's")||ws.is(0,"whats")||ws.is(0,"who")||ws.is(0,"who's")||ws.is(0,"where")||ws.is(0,"when")||ws.is(0,"why")||ws.is(0,"how")||ws.is(0,"which")||ws.is(0,"is")||ws.is(0,"are")||ws.is(0,"does")||ws.is(0,"do")||ws.is(0,"can")||ws.is(0,"tell")){
  if(ws.n>=3){in.kind=K_QUESTION;ws.join(0,ws.n,in.text,sizeof in.text);}
 }
 return in;
}

// ---- dictation ---------------------------------------------------------------------------------
// While Ruth takes dictation, a sentence is either a command (new paragraph, scratch that, stop
// dictation, save it as...) or words for the document.
enum DictCmd:uint8_t{D_TEXT,D_NEW_PARAGRAPH,D_NEW_LINE,D_SCRATCH,D_STOP,D_COMMAND};
// D_COMMAND: hand the sentence to understand() (save, print, read it back, sign it, what time...).
inline DictCmd dictation_command(const char* sentence){
 Words ws;split(sentence,ws);tidy(ws);
 if(!ws.n)return D_TEXT;
 auto only=[&](const char* p){return ws.at(0,p)&&ws.count(p)==ws.n;};
 if(only("new paragraph")||only("next paragraph")||only("paragraph")||only("start a new paragraph"))return D_NEW_PARAGRAPH;
 if(only("new line")||only("next line")||only("line break"))return D_NEW_LINE;
 if(only("scratch that")||only("delete that")||only("undo that")||only("take that out")||only("strike that")||only("erase that")||only("remove that")||only("undo"))return D_SCRATCH;
 static const char* stop[]={"stop dictation","end dictation","stop dictating","stop taking dictation","finish dictation","end of dictation","end of letter","end letter","end the letter","that's all","that is all","that'll be all","end of memo","end memo","stop typing","stop listening"};
 for(const char* p:stop)if(only(p))return D_STOP;
 {Intent e;if(understand_edit(sentence,ws,e))return D_COMMAND;}
 if((ws.is(0,"insert")&&ws.n<=4)||ws.at(0,"type the date")||ws.at(0,"type today's date")||ws.at(0,"put in the date")||ws.at(0,"put in the time")||ws.at(0,"put in my address")||only("word count")||ws.at(0,"how many words"))return D_COMMAND;
 if(ws.is(0,"save")||only("print it")||only("print")||only("print the letter")||only("print the document")||ws.at(0,"read it back")||only("read that back")||only("read back")||ws.at(0,"sign it")||ws.at(0,"sign the letter")||only("what time is it"))return D_COMMAND;
 return D_TEXT;
}
// Spoken punctuation -> characters. `cap` says the next word starts a sentence; `fresh` says the
// text starts at the beginning of a line (no space before it). Writes the text to `out`.
inline void dictate(const char* sentence,char* out,unsigned cap_out,bool& cap,bool fresh){
 out[0]=0;unsigned n=0;
 auto emit=[&](char c){if(n+1<cap_out){out[n++]=c;out[n]=0;}};
 bool space_before=!fresh;bool open_quote=false;
 // Walk the sentence keeping its own punctuation (speech recognisers often add it).
 const char* s=sentence;
 struct P{const char* words;char c;bool attach;bool ends;};   // attach: no space before
 static const P marks[]={
  {"exclamation point",'!',true,true},{"exclamation mark",'!',true,true},{"question mark",'?',true,true},{"full stop",'.',true,true},{"period",'.',true,true},
  {"comma",',',true,false},{"colon",':',true,false},{"semicolon",';',true,false},{"semi colon",';',true,false},{"dash",'-',false,false},{"hyphen",'-',true,false},
  {"open quote",'"',false,false},{"close quote",'"',true,false},{"unquote",'"',true,false},{"end quote",'"',true,false},{"open paren",'(',false,false},{"close paren",')',true,false},
  {"open bracket",'(',false,false},{"close bracket",')',true,false},{"apostrophe",'\'',true,false},{"ellipsis",'.',true,false},{"dot dot dot",'.',true,false},
  {"new line",'\n',true,false},{"new paragraph",'\r',true,false}};
 while(*s){
  while(*s==' '||*s=='\t')++s;
  if(!*s)break;
  // a spoken mark?
  bool done=false;
  for(const P& m:marks){
   const unsigned L=len(m.words);unsigned i=0;while(i<L&&s[i]&&low(s[i])==m.words[i])++i;
   if(i==L&&(!s[L]||s[L]==' '||s[L]==','||s[L]=='.'||s[L]=='!'||s[L]=='?')){
    // "period" etc. as a real word ("a period of time") is rare in dictation; accept it.
    while(n&&out[n-1]==' ')out[--n]=0;
    if(m.c=='\r'){emit('\n');emit('\n');cap=true;space_before=false;}
    else if(m.c=='\n'){emit('\n');space_before=false;}
    else if(m.c=='"'&&!m.attach){if(space_before)emit(' ');emit('"');open_quote=true;space_before=false;}
    else if(eq(m.words,"ellipsis")||eq(m.words,"dot dot dot")){emit('.');emit('.');emit('.');space_before=true;}
    else {if(!m.attach&&space_before)emit(' ');emit(m.c);space_before=m.c!='('&&m.c!='-'?true:m.c=='-';if(m.c=='-')space_before=true;if(m.ends)cap=true;}
    s+=L;while(*s==','||*s=='.')++s;   // a recogniser may add its own mark after the word
    done=true;break;
   }
  }
  if(done)continue;
  // an ordinary word, with any punctuation the recogniser attached
  const char* e=s;while(*e&&*e!=' '&&*e!='\t')++e;
  if(space_before&&(!n||(out[n-1]!='\n'&&!(out[n-1]=='"'&&open_quote))))emit(' ');
  open_quote=false;
  bool first=true;
  for(const char* p=s;p<e;++p){
   char c=*p;
   if(first&&(alpha(c))){if(cap)c=up(c);cap=false;first=false;}
   else if(alpha(c))first=false;
   emit(c);
  }
  // days and months are names (not "may" or "march", which are also ordinary words)
  {unsigned st=n-unsigned(e-s);char wd[16];unsigned k=0;for(const char* p=s;p<e&&alpha(*p)&&k+1<sizeof wd;++p)wd[k++]=low(*p);wd[k]=0;
   if(k>=3&&(weekday_word(wd)>=0||(month_word(wd,false)&&!eq(wd,"may")&&!eq(wd,"march"))))out[st]=up(out[st]);}
  // a lone "i" (and i'm, i'll, i've, i'd) is always a capital
  {unsigned st=n-unsigned(e-s);if(n>=st+1&&(out[st]=='i')&&(e-s==1||(s[1]=='\''))&&(st==0||!alpha(out[st-1])))out[st]='I';}
  const char last=e>s?e[-1]:0;
  if(last=='.'||last=='!'||last=='?')cap=true;
  space_before=true;s=e;
 }
}

}  // namespace ruth
