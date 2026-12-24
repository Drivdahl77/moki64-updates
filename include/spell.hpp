// MOKI 64 0.66.22: spelling for Wordsmith. Pure logic, like tuey.hpp: no allocation, no libc, no kernel calls.
// The word list is assets/dict/english.bin (scripts/make_dict.py), copied into the program by the kernel and indexed here.
// What it does: tells which words are not in the list, suggests words close to a misspelled one, and corrects common typing slips
// (teh -> the) as a word is finished.
#pragma once
#include <stdint.h>
namespace spell{
constexpr uint32_t max_word=40,max_suggest=8;
inline char lower(char c){return c>='A'&&c<='Z'?char(c+32):c;}
inline char upper(char c){return c>='a'&&c<='z'?char(c-32):c;}
inline bool is_letter(uint8_t c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z');}
inline bool is_space(uint8_t c){return c==' '||c=='\n'||c=='\t'||c=='\r';}
struct Span{uint32_t s,e;};
// ---- which chunks of text are not words to check (numbers, addresses, file names, abbreviations like e.g.) ----
inline bool chunk_skipped(const uint8_t* t,uint32_t a,uint32_t b){
 for(uint32_t i=a;i<b;++i){
  const uint8_t c=t[i];
  if((c>='0'&&c<='9')||c=='@'||c=='/'||c=='\\'||c=='_')return true;
  if(c==':'&&i+2<b&&t[i+1]=='/')return true;
  if(c=='.'&&i>a&&i+1<b&&is_letter(t[i-1])&&is_letter(t[i+1]))return true;   // example.com, e.g., U.S.A.
 }
 return false;
}
// The next word at or after `from` (a chunk start is found by looking back). false when there is none.
inline bool next_word(const uint8_t* t,uint32_t len,uint32_t from,Span& out){
 uint32_t i=from;
 while(i>0&&!is_space(t[i-1]))--i;                                 // back to the start of the chunk
 while(i<len){
  while(i<len&&is_space(t[i]))++i;
  if(i>=len)return false;
  uint32_t a=i;while(i<len&&!is_space(t[i]))++i;
  const uint32_t b=i;
  if(chunk_skipped(t,a,b))continue;
  uint32_t k=a;
  while(k<b){
   while(k<b&&!is_letter(t[k]))++k;
   if(k>=b)break;
   const uint32_t s=k;
   while(k<b&&(is_letter(t[k])||(t[k]=='\''&&k>s&&k+1<b&&is_letter(t[k+1]))))++k;
   if(k>from){out={s,k};return true;}
  }
 }
 return false;
}
struct Dict{
 const uint8_t* main=nullptr;const uint8_t* nos=nullptr;uint32_t main_len=0,nos_len=0;
 uint32_t* mi=nullptr;uint32_t* ni=nullptr;uint32_t mn=0,nn=0;
 bool loaded=false;
 char mine[4096];uint32_t mine_len=0;      // the person's own words (kept in a file), NUL separated
 char skip[2048];uint32_t skip_len=0;      // words to ignore until the program closes
 static uint32_t rd(const uint8_t* p){return uint32_t(p[0])|uint32_t(p[1])<<8|uint32_t(p[2])<<16|uint32_t(p[3])<<24;}
 static uint32_t index(const uint8_t* sec,uint32_t len,uint32_t* idx,uint32_t cap){
  uint32_t n=0;
  for(uint32_t i=0;i<len;){if(n>=cap)return 0xffffffffu;idx[n++]=i;while(i<len&&sec[i])++i;++i;}
  return n;
 }
 // blob: 'MKDC', u32 main_len, u32 nosuggest_len, the two lists.
 bool load(const uint8_t* blob,uint32_t n,uint32_t* main_index,uint32_t main_cap,uint32_t* nos_index,uint32_t nos_cap){
  loaded=false;
  if(n<12||blob[0]!='M'||blob[1]!='K'||blob[2]!='D'||blob[3]!='C')return false;
  main_len=rd(blob+4);nos_len=rd(blob+8);
  if(uint64_t(12)+main_len+nos_len>n)return false;
  main=blob+12;nos=main+main_len;mi=main_index;ni=nos_index;
  mn=index(main,main_len,mi,main_cap);nn=index(nos,nos_len,ni,nos_cap);
  if(mn==0xffffffffu||nn==0xffffffffu)return false;
  loaded=true;return true;
 }
 static int cmp(const uint8_t* e,const char* w,uint32_t n){
  uint32_t i=0;
  for(;i<n;++i){if(e[i]==0)return -1;if(e[i]!=uint8_t(w[i]))return e[i]<uint8_t(w[i])?-1:1;}
  return e[i]==0?0:1;
 }
 static bool find(const uint8_t* sec,const uint32_t* idx,uint32_t cnt,const char* w,uint32_t n){
  uint32_t lo=0,hi=cnt;
  while(lo<hi){const uint32_t mid=(lo+hi)/2;const int c=cmp(sec+idx[mid],w,n);if(c==0)return true;if(c<0)lo=mid+1;else hi=mid;}
  return false;
 }
 bool in_list(const char* w,uint32_t n)const{return find(main,mi,mn,w,n)||find(nos,ni,nn,w,n);}
 static bool in_words(const char* list,uint32_t len,const char* w,uint32_t n){
  for(uint32_t i=0;i<len;){
   uint32_t j=i;bool same=true;uint32_t k=0;
   while(j<len&&list[j]){if(k>=n||lower(list[j])!=lower(w[k]))same=false;++j;++k;}
   if(same&&k==n)return true;
   i=j+1;
  }
  return false;
 }
 // Is this word fine? Lower case words must be in the list as they are; Capitalised words may also be their lower case form;
 // ALL CAPS words (acronyms), one letter words and words with capitals in the middle (iPhone, McNally) are left alone.
 bool known(const char* w,uint32_t n)const{
  if(n<=1||n>=max_word)return true;
  uint32_t ups=0;for(uint32_t i=0;i<n;++i)if(w[i]>='A'&&w[i]<='Z')++ups;
  if(ups==n)return true;
  if(ups>1||(ups==1&&!(w[0]>='A'&&w[0]<='Z')))return true;
  if(!loaded)return true;
  if(in_list(w,n))return true;
  if(ups==1){char l[max_word];for(uint32_t i=0;i<n;++i)l[i]=lower(w[i]);if(in_list(l,n))return true;}
  return in_words(mine,mine_len,w,n)||in_words(skip,skip_len,w,n);
 }
// A strict check for suggestions: a word of the list, or Capitalised, or one of the person's own.
 bool word_ok(const char* w,uint32_t n)const{
  if(in_list(w,n))return true;
  if(w[0]>='A'&&w[0]<='Z'){char l[max_word];for(uint32_t i=0;i<n;++i)l[i]=i?w[i]:lower(w[i]);for(uint32_t i=1;i<n;++i)if(w[i]>='A'&&w[i]<='Z')return false;if(in_list(l,n))return true;}
  return in_words(mine,mine_len,w,n);
 }
 bool known_text(const uint8_t* t,const Span& s)const{
  char w[max_word];const uint32_t n=s.e-s.s;if(n>=max_word)return true;
  for(uint32_t i=0;i<n;++i)w[i]=char(t[s.s+i]);w[n]=0;return known(w,n);
 }
 bool add_to(char* list,uint32_t cap,uint32_t& len,const char* w,uint32_t n){
  if(len+n+1>cap)return false;
  for(uint32_t i=0;i<n;++i)list[len+i]=w[i];list[len+n]=0;len+=n+1;return true;
 }
 bool add_mine(const char* w,uint32_t n){return in_words(mine,mine_len,w,n)||add_to(mine,sizeof mine,mine_len,w,n);}
 bool ignore(const char* w,uint32_t n){return in_words(skip,skip_len,w,n)||add_to(skip,sizeof skip,skip_len,w,n);}
 // Misspelled words overlapping text[a,b), found by looking at whole chunks.
 uint32_t bad_words(const uint8_t* t,uint32_t len,uint32_t a,uint32_t b,Span* out,uint32_t cap)const{
  uint32_t n=0,from=a;Span s;
  while(n<cap&&from<b&&next_word(t,len,from,s)){
   if(s.s>=b)break;
   if(!known_text(t,s))out[n++]=s;
   from=s.e;
  }
  return n;
 }
 // ---- suggestions: words one slip away (a letter missing, extra, wrong or two swapped); two slips if there are none -----
 struct Cand{char w[max_word];int score;};
 static bool same(const char* a,const char* b){uint32_t i=0;while(a[i]&&a[i]==b[i])++i;return a[i]==b[i];}
 static bool nosuggest(const Dict& d,const char* w,uint32_t n){return find(d.nos,d.ni,d.nn,w,n);}
 void offer(Cand* c,uint32_t& cnt,uint32_t cap,const char* w,uint32_t n,int score,const char* orig)const{
  if(n<2||n>=max_word||cnt>=cap)return;
  if(!word_ok(w,n))return;
  char l[max_word];for(uint32_t i=0;i<n;++i)l[i]=lower(w[i]);
  if(find(nos,ni,nn,w,n)||find(nos,ni,nn,l,n))return;
  if(in_words(mine,mine_len,w,n)&&!in_list(w,n)){}                      // the person's own words may be suggested
  for(uint32_t i=0;i<cnt;++i)if(same(c[i].w,w))return;
  if(same(w,orig))return;
  for(uint32_t i=0;i<n;++i)c[cnt].w[i]=w[i];c[cnt].w[n]=0;c[cnt].score=score;++cnt;
 }
 static bool vowel(char c){c=lower(c);return c=='a'||c=='e'||c=='i'||c=='o'||c=='u';}
 // Scores: smaller is a likelier slip (two letters swapped, a doubled letter missing, a vowel missing ...); a slip in the first letter is rarer.
 void edits1(Cand* c,uint32_t& cnt,uint32_t cap,const char* w,uint32_t n,int extra,const char* orig)const{
  char b[max_word+2];
  const char* alpha="abcdefghijklmnopqrstuvwxyz'";
  for(uint32_t i=0;i+1<n;++i){                                         // two letters swapped
   for(uint32_t k=0;k<n;++k)b[k]=w[k];b[i]=w[i+1];b[i+1]=w[i];offer(c,cnt,cap,b,n,extra+(i==0?4:0),orig);
  }
  for(uint32_t i=0;i<n;++i){                                           // a letter too many
   uint32_t m=0;for(uint32_t k=0;k<n;++k)if(k!=i)b[m++]=w[k];
   const bool twin=(i>0&&lower(w[i])==lower(w[i-1]))||(i+1<n&&lower(w[i])==lower(w[i+1]));
   offer(c,cnt,cap,b,m,extra+(twin?3:4)+(i==0?4:0),orig);
  }
  for(uint32_t i=0;i<n;++i)for(const char* a=alpha;*a;++a){            // a letter wrong
   if(*a==lower(w[i]))continue;
   for(uint32_t k=0;k<n;++k)b[k]=w[k];b[i]=*a;
   if(i==0&&w[0]>='A'&&w[0]<='Z')b[0]=upper(*a);
   offer(c,cnt,cap,b,n,extra+(vowel(*a)&&vowel(w[i])?5:6)+(*a=='\''?4:0)+(i==0?4:0),orig);
  }
  if(n+1<max_word)for(uint32_t i=0;i<=n;++i)for(const char* a=alpha;*a;++a){   // a letter missing
   uint32_t m=0;for(uint32_t k=0;k<=n;++k){if(k==i)b[m++]=*a;if(k<n)b[m++]=w[k];}
   const bool twin=(i>0&&*a==lower(w[i-1]))||(i<n&&*a==lower(w[i]));
   offer(c,cnt,cap,b,n+1,extra+(twin?2:vowel(*a)?3:4)+(*a=='\''?4:0)+(i==0?4:0),orig);
  }
 }
 uint32_t suggest(const char* w,uint32_t n,char out[][max_word],uint32_t max)const{
  if(!loaded||n==0||n>=max_word-2)return 0;
  static Cand c[96];uint32_t cnt=0;const uint32_t cap=96;
  edits1(c,cnt,cap,w,n,0,w);
  if(cnt==0&&n>=4&&n<=12){                                              // nothing one slip away: try two
   static Cand first[96];uint32_t fc=0;
   edits1Plain(first,fc,w,n);
   for(uint32_t i=0;i<fc&&cnt<cap;++i)edits1(c,cnt,cap,first[i].w,uint32_t(len(first[i].w)),10,w);
  }
  for(uint32_t i=1;i<cnt;++i){Cand x=c[i];uint32_t j=i;while(j>0&&c[j-1].score>x.score){c[j]=c[j-1];--j;}c[j]=x;}
  uint32_t m=0;
  for(uint32_t i=0;i<cnt&&m<max;++i){
   for(uint32_t k=0;k<max_word;++k)out[m][k]=c[i].w[k];
   m++;
  }
  return m;
 }
 static uint32_t len(const char* s){uint32_t n=0;while(s[n])++n;return n;}
 // The strings one slip away from w, whether or not they are words (the first step of a two slip search).
 void edits1Plain(Cand* c,uint32_t& cnt,const char* w,uint32_t n)const{
  char b[max_word+2];const char* alpha="abcdefghijklmnopqrstuvwxyz";const uint32_t cap=96;
  auto add=[&](const char* s,uint32_t m){if(cnt>=cap||m==0||m>=max_word-1)return;for(uint32_t i=0;i<m;++i)c[cnt].w[i]=s[i];c[cnt].w[m]=0;c[cnt].score=0;++cnt;};
  for(uint32_t i=0;i+1<n;++i){for(uint32_t k=0;k<n;++k)b[k]=w[k];b[i]=w[i+1];b[i+1]=w[i];add(b,n);}
  for(uint32_t i=0;i<n;++i){uint32_t m=0;for(uint32_t k=0;k<n;++k)if(k!=i)b[m++]=w[k];add(b,m);}
  for(uint32_t i=1;i<n;++i)for(const char* a=alpha;*a;++a){if(*a==w[i])continue;for(uint32_t k=0;k<n;++k)b[k]=w[k];b[i]=*a;add(b,n);}
 }
};
// Capital letters the way the typed word had them: Word -> Suggestion, WORD -> SUGGESTION.
inline void match_case(const char* typed,uint32_t n,char* s){
 if(n==0)return;
 uint32_t ups=0;for(uint32_t i=0;i<n;++i)if(typed[i]>='A'&&typed[i]<='Z')++ups;
 if(ups==n&&n>=2){for(uint32_t i=0;s[i];++i)s[i]=upper(s[i]);}
 else if(typed[0]>='A'&&typed[0]<='Z')s[0]=upper(s[0]);
}
// ---- autocorrect: slips people make often, fixed when the word is finished ----
struct Fix{const char* wrong;const char* right;};
inline const Fix* fixes(uint32_t& n);
inline bool autocorrect(const char* w,uint32_t n,char* out,uint32_t cap){
 if(n==0||n>=max_word)return false;
 char l[max_word];for(uint32_t i=0;i<n;++i)l[i]=lower(w[i]);l[n]=0;
 const char* r=nullptr;
 if(l[0]=='i'&&(n==1||l[1]=='\'')){                                    // i, i'm, i'll, i've, i'd
  if(n==1)r="I";
  else if(w[0]=='i'){uint32_t k=0;out[0]='I';for(k=1;k<n&&k+1<cap;++k)out[k]=w[k];out[k]=0;return true;}
  else return false;
 }
 if(!r){
  uint32_t cnt;const Fix* f=fixes(cnt);
  for(uint32_t i=0;i<cnt;++i){uint32_t k=0;while(f[i].wrong[k]&&f[i].wrong[k]==l[k])++k;if(!f[i].wrong[k]&&k==n){r=f[i].right;break;}}
 }
 if(!r)return false;
 uint32_t k=0;for(;r[k]&&k+1<cap;++k)out[k]=r[k];out[k]=0;
 if(n==1&&w[0]=='I')return false;
 if(!(r[0]=='I'&&r[1]==0)&&!(r[0]=='I'&&r[1]=='\''))match_case(w,n,out);
 return true;
}
inline const Fix* fixes(uint32_t& n){
 static const Fix t[]={
  {"teh","the"},{"hte","the"},{"thier","their"},{"thiers","theirs"},{"adn","and"},{"nad","and"},{"taht","that"},{"thta","that"},{"wich","which"},{"whcih","which"},
  {"waht","what"},{"whta","what"},{"wiht","with"},{"wtih","with"},{"yuo","you"},{"yoru","your"},{"youre","you're"},{"jsut","just"},
  {"ot","to"},{"tihs","this"},{"thsi","this"},{"tehy","they"},{"thye","they"},
  {"recieve","receive"},{"recieved","received"},{"recieving","receiving"},{"reciept","receipt"},{"beleive","believe"},{"beleived","believed"},{"belive","believe"},
  {"acheive","achieve"},{"acheived","achieved"},{"wierd","weird"},{"freind","friend"},{"freinds","friends"},{"feild","field"},{"cheif","chief"},
  {"seperate","separate"},{"seperately","separately"},{"definately","definitely"},{"definatly","definitely"},
  {"occured","occurred"},{"occurence","occurrence"},{"occuring","occurring"},{"ocurred","occurred"},{"occassion","occasion"},{"occassionally","occasionally"},
  {"untill","until"},{"unitl","until"},{"alot","a lot"},{"becuase","because"},{"becasue","because"},{"beacuse","because"},{"bcause","because"},
  {"accomodate","accommodate"},{"acommodate","accommodate"},{"adress","address"},{"addres","address"},{"agressive","aggressive"},{"apparant","apparent"},
  {"appearence","appearance"},{"arguement","argument"},{"basicly","basically"},{"begining","beginning"},{"buisness","business"},{"busines","business"},
  {"catagory","category"},{"collegue","colleague"},{"comming","coming"},{"commited","committed"},{"comittee","committee"},
  {"completly","completely"},{"concious","conscious"},{"curiousity","curiosity"},{"decison","decision"},{"desparate","desperate"},{"diffrent","different"},
  {"dissapear","disappear"},{"dissapoint","disappoint"},{"embarass","embarrass"},{"enviroment","environment"},{"equiptment","equipment"},{"excercise","exercise"},
  {"existance","existence"},{"experiance","experience"},{"familar","familiar"},{"finaly","finally"},{"foriegn","foreign"},{"fourty","forty"},
  {"futher","further"},{"gaurd","guard"},{"goverment","government"},{"grammer","grammar"},{"gratefull","grateful"},{"happend","happened"},{"harrass","harass"},
  {"heigth","height"},{"hieght","height"},{"humerous","humorous"},{"immediatly","immediately"},{"independant","independent"},{"intresting","interesting"},
  {"interupt","interrupt"},{"knowlege","knowledge"},{"libary","library"},{"liason","liaison"},{"lisence","license"},{"maintainance","maintenance"},
  {"managment","management"},{"millenium","millennium"},{"miniture","miniature"},{"mispell","misspell"},{"neccessary","necessary"},{"necesary","necessary"},
  {"neice","niece"},{"noticable","noticeable"},{"offical","official"},{"oppurtunity","opportunity"},{"orignal","original"},
  {"paralell","parallel"},{"parliment","parliament"},{"persistant","persistent"},{"posession","possession"},{"possable","possible"},{"prefered","preferred"},
  {"presance","presence"},{"probly","probably"},{"proffesional","professional"},{"promiss","promise"},{"pronounciation","pronunciation"},{"publically","publicly"},
  {"realy","really"},{"recomend","recommend"},{"refered","referred"},{"relevent","relevant"},{"religous","religious"},{"remeber","remember"},{"repitition","repetition"},
  {"resistence","resistance"},{"responsability","responsibility"},{"rythm","rhythm"},{"sence","sense"},{"sieze","seize"},{"similiar","similar"},{"sincerly","sincerely"},
  {"speach","speech"},{"succesful","successful"},{"succesfully","successfully"},{"sucess","success"},{"suprise","surprise"},{"tendancy","tendency"},
  {"threshhold","threshold"},{"tommorow","tomorrow"},{"tommorrow","tomorrow"},{"tomorow","tomorrow"},{"tounge","tongue"},{"truely","truly"},{"tyrany","tyranny"},
  {"unforseen","unforeseen"},{"unfortunatly","unfortunately"},{"usualy","usually"},{"vaccum","vacuum"},{"vegatable","vegetable"},
  {"visable","visible"},{"wellcome","welcome"},{"wendsday","Wednesday"},{"wensday","Wednesday"},{"writting","writing"},{"wriet","write"},
  {"dont","don't"},{"cant","can't"},{"wont","won't"},{"isnt","isn't"},{"arent","aren't"},{"wasnt","wasn't"},{"werent","weren't"},{"doesnt","doesn't"},
  {"didnt","didn't"},{"couldnt","couldn't"},{"shouldnt","shouldn't"},{"wouldnt","wouldn't"},{"havent","haven't"},{"hasnt","hasn't"},{"hadnt","hadn't"},
  {"thats","that's"},{"theres","there's"},{"whats","what's"},{"heres","here's"},{"im","I'm"},{"ive","I've"},{"theyre","they're"},{"theyve","they've"},
  {"weve","we've"},{"youve","you've"},{"youll","you'll"},{"theyll","they'll"},
  {"abotu","about"},{"aobut","about"},{"anbd","and"},{"ahve","have"},{"hvae","have"},{"haev","have"},{"ahd","had"},{"hda","had"},{"wsa","was"},
  {"cna","can"},{"tiem","time"},{"timne","time"},{"peice","piece"},{"peopel","people"},{"poeple","people"},{"pepole","people"},{"becomming","becoming"},
  {"somthing","something"},{"somethign","something"},{"anythign","anything"},{"everthing","everything"},{"eveything","everything"},{"thign","thing"},{"thigns","things"},
  {"moeny","money"},{"mroe","more"},{"wnat","want"},{"wnats","wants"},{"gonig","going"},{"goign","going"},
  {"doign","doing"},{"coudl","could"},{"woudl","would"},{"shoudl","should"},{"wokr","work"},{"wrok","work"},{"owrk","work"},{"yera","year"},{"yeras","years"},
  {"frist","first"},{"firts","first"},{"lcoal","local"},{"conection","connection"},{"internt","internet"},{"printr","printer"},{"progam","program"},{"prgram","program"},
  {"documnet","document"},{"docuemnt","document"},{"spreadhseet","spreadsheet"},{"speadsheet","spreadsheet"},{"wordsmtih","Wordsmith"},
 };
 n=sizeof t/sizeof t[0];return t;
}
}
