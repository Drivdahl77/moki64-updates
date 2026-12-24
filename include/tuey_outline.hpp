// TUEY 64 outline numbering. Pure logic on tuey::Doc, shared by the kernel and host tests.
// An outline is ordinary text: each paragraph (a line ending in a newline) is
//     <tabs for the level><label><space><text>
// so files stay plain and portable. Two label styles:
//   Traditional: I.  A.  1.  a.  (1)  (a)        Decimal: 1.  1.1  1.1.1 ...
// A run of neighbouring item paragraphs is one block; renumber() rewrites all
// labels of the block in a single undo step.
#pragma once
#include "tuey.hpp"

namespace tuey{namespace outline{

constexpr uint32_t max_level=5;               // levels 0..5
constexpr uint32_t block_max=65536;           // largest block rewritten at once
enum class Fmt:uint8_t{Traditional,Decimal};

struct Item{uint32_t start,end,level,label_start,label_end,text_start;};

inline bool is_up(uint8_t c){return c>='A'&&c<='Z';}
inline bool is_lo(uint8_t c){return c>='a'&&c<='z';}
inline bool is_dg(uint8_t c){return c>='0'&&c<='9';}

inline bool all_of(const uint8_t* t,uint32_t n,bool (*f)(uint8_t)){if(!n)return false;for(uint32_t i=0;i<n;++i)if(!f(t[i]))return false;return true;}
inline bool is_roman_c(uint8_t c){return c=='I'||c=='V'||c=='X'||c=='L'||c=='C';}

// Does the token t[0,n) look like a label of this level in either style?
inline bool shape(uint32_t level,const uint8_t* t,uint32_t n){
 if(n<2)return false;
 // Traditional
 if(level==0&&t[n-1]=='.'&&all_of(t,n-1,is_roman_c))return true;
 if(level==1&&t[n-1]=='.'&&all_of(t,n-1,is_up))return true;
 if(level==2&&t[n-1]=='.'&&all_of(t,n-1,is_dg))return true;
 if(level==3&&t[n-1]=='.'&&all_of(t,n-1,is_lo))return true;
 if(level==4&&n>=3&&t[0]=='('&&t[n-1]==')'&&all_of(t+1,n-2,is_dg))return true;
 if(level==5&&n>=3&&t[0]=='('&&t[n-1]==')'&&all_of(t+1,n-2,is_lo))return true;
 // Decimal: level+1 groups of digits joined by dots (level 0 ends with a dot)
 if(level==0)return t[n-1]=='.'&&all_of(t,n-1,is_dg);
 uint32_t groups=0,i=0;
 while(i<n){
  uint32_t s=i;while(i<n&&is_dg(t[i]))++i;
  if(i==s)return false;
  ++groups;
  if(i==n)break;
  if(t[i]!='.')return false;
  ++i;if(i==n)return false;
 }
 return groups==level+1;
}

// Parse the paragraph beginning at ps.
inline bool parse(const Doc& d,uint32_t ps,Item& it){
 uint32_t i=ps;while(i<d.len&&d.text[i]=='\t')++i;
 const uint32_t level=i-ps;
 if(level>max_level)return false;
 const uint32_t ls=i;
 while(i<d.len&&d.text[i]!=' '&&d.text[i]!='\n'&&d.text[i]!='\t')++i;
 if(!shape(level,d.text+ls,i-ls))return false;
 const uint32_t le=i;
 uint32_t e=i;while(e<d.len&&d.text[e]!='\n')++e;
 it={ps,e,level,ls,le,(le<e&&d.text[le]==' ')?le+1:le};
 return true;
}
inline uint32_t para_start(const Doc& d,uint32_t at){while(at>0&&d.text[at-1]!='\n')--at;return at;}
inline bool item_at(const Doc& d,uint32_t at,Item& it){return parse(d,para_start(d,at>d.len?d.len:at),it);}

inline uint32_t put_roman(uint8_t* o,uint32_t v){
 static const struct{uint32_t n;const char* s;}t[]={{100,"C"},{90,"XC"},{50,"L"},{40,"XL"},{10,"X"},{9,"IX"},{5,"V"},{4,"IV"},{1,"I"}};
 uint32_t k=0;if(v>399)v=399;if(!v)v=1;
 for(const auto& e:t)while(v>=e.n){for(const char* p=e.s;*p;++p)o[k++]=uint8_t(*p);v-=e.n;}
 return k;
}
inline uint32_t put_num(uint8_t* o,uint32_t v){
 char tmp[12];uint32_t n=0;if(!v)tmp[n++]='0';while(v){tmp[n++]=char('0'+v%10);v/=10;}
 for(uint32_t i=0;i<n;++i)o[i]=uint8_t(tmp[n-1-i]);
 return n;
}
inline uint32_t put_alpha(uint8_t* o,uint32_t v,uint8_t base){
 if(!v)v=1;
 const uint32_t reps=(v-1)/26+1;
 for(uint32_t i=0;i<reps;++i)o[i]=uint8_t(base+(v-1)%26);
 return reps;
}
// Label text for count values cnt[0..level]. Returns its length (at most 40).
inline uint32_t make_label(Fmt f,uint32_t level,const uint32_t* cnt,uint8_t* o){
 uint32_t k=0;
 if(f==Fmt::Decimal){
  for(uint32_t l=0;l<=level;++l){k+=put_num(o+k,cnt[l]);if(l<level||level==0)o[k++]='.';}
  return k;
 }
 switch(level){
  case 0:k=put_roman(o,cnt[0]);o[k++]='.';break;
  case 1:k=put_alpha(o,cnt[1],'A');o[k++]='.';break;
  case 2:k=put_num(o,cnt[2]);o[k++]='.';break;
  case 3:k=put_alpha(o,cnt[3],'a');o[k++]='.';break;
  case 4:o[k++]='(';k+=put_num(o+k,cnt[4]);o[k++]=')';break;
  default:o[k++]='(';k+=put_alpha(o+k,cnt[5],'a');o[k++]=')';break;
 }
 return k;
}

inline bool item_at_ok(const Doc& d){Item it{};return item_at(d,d.cursor,it);}

struct Scratch{uint8_t t[block_max];Style a[block_max];};
inline Scratch& scratch(){static Scratch s;return s;}

enum class Mode:uint8_t{Renumber,Strip};

// Rewrite the labels of the block around `at`. delta moves the paragraph at `at`
// one level in (+1) or out (-1). Strip removes the labels (keeps indentation).
// One undo step. False when nothing changed, `at` is not in an item, or the
// block is too large.
inline bool rewrite(Doc& d,Fmt f,uint32_t at,int delta=0,Mode mode=Mode::Renumber){
 Item cur{};if(!item_at(d,at,cur))return false;
 uint32_t bs=cur.start,be=cur.end;
 for(;;){                                  // grow upwards
  if(bs==0)break;
  Item p{};const uint32_t ps=para_start(d,bs-1);
  if(!parse(d,ps,p))break;
  bs=ps;
 }
 for(;;){                                  // grow downwards
  if(be>=d.len)break;
  Item n{};if(!parse(d,be+1,n))break;
  be=n.end;
 }
 if(be-bs>block_max/2)return false;
 Scratch& sc=scratch();
 uint32_t n=0,cnt[max_level+1]={0};
 int prev_level=-1;
 const bool track=!d.has_selection();
 uint32_t new_cursor=d.cursor;
 uint32_t ps=bs;
 for(;;){
  Item it{};if(!parse(d,ps,it))return false;
  int lvl=int(it.level);
  if(ps==cur.start&&delta){
   const int want=lvl+delta;
   if(want>=0&&want<=int(max_level)&&want<=prev_level+1)lvl=want;
  }
  const uint32_t np=n;
  const Style la=d.attr[it.label_start<d.len?it.label_start:ps];
  uint8_t lab[48];uint32_t ll=0;
  if(mode==Mode::Renumber){
   ++cnt[lvl];
   for(int k=0;k<lvl;++k)if(!cnt[k])cnt[k]=1;
   for(uint32_t k=uint32_t(lvl)+1;k<=max_level;++k)cnt[k]=0;
   ll=make_label(f,uint32_t(lvl),cnt,lab);
  }
  const bool has_text=it.text_start<it.end;
  const bool space=mode==Mode::Renumber&&(has_text||it.text_start>it.label_end);
  const uint32_t body=(mode==Mode::Renumber?uint32_t(lvl)+ll+(space?1u:0u):uint32_t(lvl))+(it.end-it.text_start);
  if(n+body+1>block_max)return false;
  for(int k=0;k<lvl;++k){sc.t[n]='\t';sc.a[n++]=la;}
  for(uint32_t k=0;k<ll;++k){sc.t[n]=lab[k];sc.a[n++]=la;}
  if(space){sc.t[n]=' ';sc.a[n++]=la;}
  for(uint32_t k=it.text_start;k<it.end;++k){sc.t[n]=d.text[k];sc.a[n++]=d.attr[k];}
  if(track&&d.cursor>=ps&&d.cursor<=it.end){
   const uint32_t c=d.cursor;
   if(c<=it.start+it.level)new_cursor=bs+np+(c-it.start<uint32_t(lvl)?c-it.start:uint32_t(lvl));
   else if(c<=it.label_end)new_cursor=bs+np+uint32_t(lvl)+ll;
   else new_cursor=bs+np+uint32_t(lvl)+ll+(c-it.label_end);
   if(mode==Mode::Strip)new_cursor=bs+np+uint32_t(lvl)+(c>=it.text_start?c-it.text_start:0);
  }
  prev_level=lvl;
  if(it.end>=be)break;
  sc.t[n]='\n';sc.a[n++]=d.attr[it.end];
  ps=it.end+1;
 }
 // Replace only the part that differs.
 const uint32_t old_len=be-bs;
 uint32_t pre=0;while(pre<old_len&&pre<n&&d.text[bs+pre]==sc.t[pre]&&d.attr[bs+pre]==sc.a[pre])++pre;
 uint32_t suf=0;while(suf<old_len-pre&&suf<n-pre&&d.text[be-1-suf]==sc.t[n-1-suf]&&d.attr[be-1-suf]==sc.a[n-1-suf])++suf;
 if(pre==old_len&&pre==n)return false;
 if(!d.edit(bs+pre,old_len-pre-suf,sc.t+pre,n-pre-suf,Kind::Other,sc.a+pre))return false;
 if(track){d.cursor=d.anchor=new_cursor>d.len?d.len:new_cursor;d.goal=none;d.sync_typing();}
 return true;
}

inline bool renumber(Doc& d,Fmt f,uint32_t at){return rewrite(d,f,at,0,Mode::Renumber);}
inline bool strip(Doc& d,uint32_t at){return rewrite(d,Fmt::Traditional,at,0,Mode::Strip);}
inline bool shift_level(Doc& d,Fmt f,int delta){return rewrite(d,f,d.cursor,delta,Mode::Renumber);}

// Put an item label on the caret's paragraph (keeps its leading tabs) and number
// the block. Used to start an outline. False when it already is an item or the
// paragraph is indented too deeply.
inline bool start(Doc& d,Fmt f){
 Item it{};if(item_at(d,d.cursor,it))return false;
 const uint32_t ps=para_start(d,d.cursor);
 uint32_t i=ps;while(i<d.len&&d.text[i]=='\t')++i;
 if(i-ps>max_level)return false;
 const uint32_t level=i-ps;
 uint32_t cnt[max_level+1];for(auto& c:cnt)c=1;
 uint8_t lab[48];uint32_t ll=make_label(f,level,cnt,lab);lab[ll++]=' ';
 const uint32_t c=d.cursor;
 d.anchor=d.cursor;
 if(!d.edit(i,0,lab,ll,Kind::Other))return false;
 d.cursor=d.anchor=c>=i?c+ll:c;d.goal=none;d.sync_typing();
 renumber(d,f,d.cursor);
 return true;
}

// Enter inside an item: start the next item. On an empty item, move it out one
// level, or end the list at level 0. False when the caret is not in an item's
// text (the caller then types a plain newline).
inline bool enter(Doc& d,Fmt f){
 if(d.has_selection())return false;
 Item it{};if(!item_at(d,d.cursor,it))return false;
 if(d.cursor<it.text_start)return false;
 if(it.text_start>=it.end){                  // empty item
  if(it.level>0)return shift_level(d,f,-1);
  const uint32_t at=it.start,n=it.end-it.start;
  if(!d.edit(at,n,nullptr,0,Kind::Other))return false;
  d.cursor=d.anchor=at;d.goal=none;d.sync_typing();return true;
 }
 uint8_t buf[64];uint32_t k=0;
 buf[k++]='\n';for(uint32_t i=0;i<it.level;++i)buf[k++]='\t';
 uint32_t cnt[max_level+1];for(auto& c:cnt)c=1;
 k+=make_label(f,it.level,cnt,buf+k);buf[k++]=' ';
 if(!d.insert(buf,k,Kind::Other))return false;
 renumber(d,f,d.cursor);
 return true;
}

// Backspace at the start of an item's text: move the item out one level, or
// take its label off at level 0. False when it does not apply.
inline bool backspace(Doc& d,Fmt f){
 if(d.has_selection())return false;
 Item it{};if(!item_at(d,d.cursor,it))return false;
 if(d.cursor!=it.text_start)return false;
 if(it.level>0)return shift_level(d,f,-1);
 if(!d.edit(it.start,it.text_start-it.start,nullptr,0,Kind::Other))return false;
 d.cursor=d.anchor=it.start;d.goal=none;d.sync_typing();
 return true;
}

}}
