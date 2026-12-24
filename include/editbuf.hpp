// MOKI 64 0.66.0: the text buffer behind Edit. No drawing and no operating system in here, so the same file is
// tested on the host and used by the kernel. Text is plain bytes with '\n' between lines.
#pragma once
#include <stdint.h>
namespace edt{
#ifndef EDT_CAP
#define EDT_CAP 131072u
#endif
#ifndef EDT_LOG
#define EDT_LOG 262144u
#endif
#ifndef EDT_OPS
#define EDT_OPS 8192u
#endif
constexpr uint32_t cap=EDT_CAP;          // the biggest file Edit opens (128 KB)
constexpr uint32_t log_cap=EDT_LOG;      // room to remember what was typed, for Undo
constexpr uint32_t tab_width=4;
struct Op{uint32_t pos,len,at;bool ins;uint32_t group;};   // one insert or erase; `at` is where its bytes sit in the log
constexpr uint32_t max_ops=EDT_OPS;
struct Buf{
 char text[cap];uint32_t len;
 char logbytes[log_cap];uint32_t log_used;
 Op ops[max_ops];uint32_t nops,undo_at;     // ops[0..undo_at) are applied; the rest can be redone
 uint32_t group,last_group_kind;bool grouping_open;
 void clear(){len=0;log_used=0;nops=0;undo_at=0;group=1;last_group_kind=0;grouping_open=false;}
 // --- plain editing (not remembered) ---
 bool raw_insert(uint32_t pos,const char* s,uint32_t n){
  if(pos>len||n>cap-len)return false;
  for(uint32_t i=len;i>pos;--i)text[i+n-1]=text[i-1];
  for(uint32_t i=0;i<n;++i)text[pos+i]=s[i];
  len+=n;return true;
 }
 void raw_erase(uint32_t pos,uint32_t n){
  if(pos>=len)return;
  if(n>len-pos)n=len-pos;
  for(uint32_t i=pos;i+n<len;++i)text[i]=text[i+n];
  len-=n;
 }
 // --- remembered editing: kind 1 typing, 2 deleting backwards, 3 deleting forwards, 4 anything else (a new group each time) ---
 void begin(uint32_t kind){
  if(kind==4||!grouping_open||kind!=last_group_kind)++group;
  grouping_open=true;last_group_kind=kind;
 }
 void end_group(){grouping_open=false;}          // moving the cursor ends a burst of typing
 bool forget_redo(){nops=undo_at;return true;}
 bool log_add(uint32_t pos,const char* s,uint32_t n,bool ins){
  if(nops>=max_ops||n>log_cap-log_used){                      // history is full: start it afresh rather than lose track
   nops=0;undo_at=0;log_used=0;
   if(n>log_cap)return false;
  }
  Op& o=ops[nops++];o.pos=pos;o.len=n;o.at=log_used;o.ins=ins;o.group=group;
  for(uint32_t i=0;i<n;++i)logbytes[log_used+i]=s[i];
  log_used+=n;undo_at=nops;return true;
 }
 bool insert(uint32_t pos,const char* s,uint32_t n,uint32_t kind=1){
  if(n==0)return true;
  if(!raw_insert(pos,s,n))return false;
  nops=undo_at;begin(kind);log_add(pos,s,n,true);return true;
 }
 bool erase(uint32_t pos,uint32_t n,uint32_t kind=3){
  if(pos>=len||n==0)return true;
  if(n>len-pos)n=len-pos;
  nops=undo_at;begin(kind);
  char tmp[64];
  if(n<=sizeof tmp){for(uint32_t i=0;i<n;++i)tmp[i]=text[pos+i];log_add(pos,tmp,n,false);}
  else{                                                        // a big erase: log it in pieces
   uint32_t done=0;while(done<n){const uint32_t piece=n-done<sizeof tmp?n-done:uint32_t(sizeof tmp);
    for(uint32_t i=0;i<piece;++i){tmp[i]=text[pos+done+i];}
    log_add(pos+done,tmp,piece,false);done+=piece;}
  }
  raw_erase(pos,n);return true;
 }
 bool can_undo()const{return undo_at>0;}
 bool can_redo()const{return undo_at<nops;}
 // Undo one whole group; returns where the cursor should go (or UINT32_MAX when nothing was undone).
 uint32_t undo(){
  if(undo_at==0)return 0xffffffffu;
  const uint32_t g=ops[undo_at-1].group;uint32_t where=0;
  while(undo_at>0&&ops[undo_at-1].group==g){
   const Op& o=ops[undo_at-1];
   if(o.ins){raw_erase(o.pos,o.len);where=o.pos;}
   else{raw_insert(o.pos,logbytes+o.at,o.len);where=o.pos+o.len;}
   --undo_at;
  }
  grouping_open=false;return where;
 }
 uint32_t redo(){
  if(undo_at>=nops)return 0xffffffffu;
  const uint32_t g=ops[undo_at].group;uint32_t where=0;
  while(undo_at<nops&&ops[undo_at].group==g){
   const Op& o=ops[undo_at];
   if(o.ins){raw_insert(o.pos,logbytes+o.at,o.len);where=o.pos+o.len;}
   else{raw_erase(o.pos,o.len);where=o.pos;}
   ++undo_at;
  }
  grouping_open=false;return where;
 }
 // --- lines ---
 uint32_t line_start(uint32_t pos)const{while(pos>0&&text[pos-1]!='\n')--pos;return pos;}
 uint32_t line_end(uint32_t pos)const{while(pos<len&&text[pos]!='\n')++pos;return pos;}
 uint32_t line_count()const{uint32_t n=1;for(uint32_t i=0;i<len;++i)if(text[i]=='\n')++n;return n;}
 uint32_t line_of(uint32_t pos)const{uint32_t n=0;for(uint32_t i=0;i<pos&&i<len;++i)if(text[i]=='\n')++n;return n;}   // 0-based
 uint32_t start_of_line(uint32_t line)const{uint32_t p=0;while(line>0&&p<len){const uint32_t e=line_end(p);if(e>=len)return len;p=e+1;--line;}return p;}
 // the column a position sits at, with tabs stretching to the next stop
 uint32_t column_of(uint32_t pos)const{uint32_t c=0;for(uint32_t i=line_start(pos);i<pos;++i)c=text[i]=='\t'?(c/tab_width+1)*tab_width:c+1;return c;}
 // the position in a line that is nearest to a column
 uint32_t pos_at_column(uint32_t line_pos,uint32_t col)const{
  uint32_t c=0,i=line_pos;
  while(i<len&&text[i]!='\n'){const uint32_t next=text[i]=='\t'?(c/tab_width+1)*tab_width:c+1;if(next>col&&(col-c)*2<next-c)break;if(next>col)break;c=next;++i;}
  return i;
 }
 // --- finding ---
 static char fold(char c){return c>='a'&&c<='z'?char(c-32):c;}
 bool find(const char* pat,uint32_t n,uint32_t from,bool forward,uint32_t& at)const{
  if(n==0||n>len)return false;
  if(forward){for(uint32_t s=from;s+n<=len;++s){uint32_t k=0;while(k<n&&fold(text[s+k])==fold(pat[k]))++k;if(k==n){at=s;return true;}}
   for(uint32_t s=0;s<from&&s+n<=len;++s){uint32_t k=0;while(k<n&&fold(text[s+k])==fold(pat[k]))++k;if(k==n){at=s;return true;}}
  }else{
   for(uint32_t s=from;s-->0;){if(s+n>len)continue;uint32_t k=0;while(k<n&&fold(text[s+k])==fold(pat[k]))++k;if(k==n){at=s;return true;}}
   for(uint32_t s=len;s-->from;){if(s+n>len)continue;uint32_t k=0;while(k<n&&fold(text[s+k])==fold(pat[k]))++k;if(k==n){at=s;return true;}}
  }
  return false;
 }
};
}
