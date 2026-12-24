// MOKI 64 0.66.55: scripts. A script is a text file of Console commands (C:\SCRIPTS\NAME.MOKI) that RUN NAME runs one after another.
// Lines: a command; # or REM (a comment); ECHO text; REPEAT n ... END; IF EXISTS path command; IF NOT EXISTS path command; STOP.
// %1 to %9 become the words typed after the name (RUN NAME a b), %% is a percent sign. This file only decides what to run next;
// the kernel (kernel/main.cpp) supplies the three things it needs in Host: run a command, ask if a file is there, say something.
#pragma once
#include <stdint.h>
namespace script{
struct Host{void(*exec)(char* line);bool(*exists)(const char* path);void(*say)(const char* text);};
constexpr unsigned max_steps=5000,max_lines=400,max_line=240,max_nest=6;
inline char low(char c){return c>='A'&&c<='Z'?char(c+32):c;}
// True if the line starts with the word (not case sensitive) followed by a space or the end; rest points past it.
inline bool word(const char* s,const char* w,const char*& rest){
 while(*w){if(low(*s)!=*w)return false;++s;++w;}
 if(*s&&*s!=' '&&*s!='\t')return false;
 while(*s==' '||*s=='\t')++s;
 rest=s;return true;
}
inline void number_text(unsigned v,char* o){char t[12];unsigned k=0;do{t[k++]=char('0'+v%10);v/=10;}while(v);for(unsigned i=0;i<k;++i)o[i]=t[k-1-i];o[k]=0;}
// Runs the text. Returns false if it stopped because of a mistake (the reason has been said), true if it finished or met STOP.
inline bool run(const char* t,unsigned n,const char* const* argv,unsigned argc,const Host& h){
 unsigned start[max_lines],len[max_lines],lines=0;
 for(unsigned at=0;at<n&&lines<max_lines;){
  unsigned e=at;while(e<n&&t[e]!='\n')++e;
  unsigned l=e-at;while(l&&(t[at+l-1]=='\r'||t[at+l-1]==' '||t[at+l-1]=='\t'))--l;
  start[lines]=at;len[lines]=l;++lines;at=e+1;
 }
 if(lines==max_lines&&n&&start[lines-1]+len[lines-1]+2<n){h.say("SCRIPT TOO LONG (400 LINES AT MOST).\n");return false;}
 struct Loop{unsigned back;unsigned left;};Loop loops[max_nest];unsigned depth=0;
 unsigned steps=0;
 auto fail=[&](unsigned pc,const char* why){char num[12];number_text(pc+1,num);h.say("SCRIPT STOPPED AT LINE ");h.say(num);h.say(": ");h.say(why);h.say("\n");return false;};
 auto starts=[&](unsigned pc,const char* w){const char* r;char tmp[16];unsigned i=0;const unsigned l=len[pc];while(i<l&&i<15){tmp[i]=t[start[pc]+i];++i;}tmp[i]=0;return word(tmp,w,r);};
 // Fills out with the line, %1..%9 replaced. False if it does not fit.
 auto expand=[&](const char* s,unsigned l,char* out)->bool{
  unsigned o=0;
  for(unsigned i=0;i<l;++i){
   char c=s[i];
   if(c=='%'&&i+1<l){const char d=s[i+1];
    if(d=='%'){c='%';++i;}
    else if(d>='1'&&d<='9'){const unsigned a=unsigned(d-'1');++i;if(a<argc)for(const char* p=argv[a];*p;++p){if(o+1>=max_line)return false;out[o++]=*p;}continue;}
   }
   if(o+1>=max_line)return false;
   out[o++]=c;
  }
  out[o]=0;return true;
 };
 for(unsigned pc=0;pc<lines;){
  if(++steps>max_steps){return fail(pc,"TOO MANY STEPS (5000). A REPEAT THAT NEVER ENDS?");}
  char line[max_line+1];
  if(!expand(t+start[pc],len[pc],line))return fail(pc,"THE LINE IS TOO LONG.");
  const char* s=line;while(*s==' '||*s=='\t')++s;
  const char* rest;
  if(!*s||*s=='#'||word(s,"rem",rest)){++pc;continue;}
  if(word(s,"stop",rest))return true;
  if(word(s,"echo",rest)){h.say(rest);h.say("\n");++pc;continue;}
  if(word(s,"repeat",rest)){
   unsigned c=0;const char* p=rest;if(*p<'0'||*p>'9')return fail(pc,"REPEAT NEEDS A NUMBER, LIKE REPEAT 3.");
   while(*p>='0'&&*p<='9'&&c<100000){c=c*10+unsigned(*p-'0');++p;}
   if(c==0){   // skip to the matching END
    unsigned nest=1,q=pc+1;
    for(;q<lines&&nest;++q){if(starts(q,"repeat"))++nest;else if(starts(q,"end"))--nest;}
    if(nest)return fail(pc,"REPEAT HAS NO END.");
    pc=q;continue;
   }
   if(depth==max_nest)return fail(pc,"REPEATS INSIDE REPEATS ARE TOO DEEP (6).");
   loops[depth++]={pc+1,c};++pc;continue;
  }
  if(word(s,"end",rest)){
   if(!depth)return fail(pc,"END WITHOUT REPEAT.");
   if(--loops[depth-1].left>0)pc=loops[depth-1].back;else{--depth;++pc;}
   continue;
  }
  if(word(s,"if",rest)){
   bool want=true;const char* r2;
   if(word(rest,"not",r2)){want=false;rest=r2;}
   if(!word(rest,"exists",r2))return fail(pc,"USE IF EXISTS PATH COMMAND (OR IF NOT EXISTS PATH COMMAND).");
   char path[128];unsigned k=0;const char* p=r2;while(*p&&*p!=' '&&*p!='\t'&&k+1<sizeof path)path[k++]=*p++;path[k]=0;
   while(*p==' '||*p=='\t')++p;
   if(!k||!*p)return fail(pc,"USE IF EXISTS PATH COMMAND.");
   if(h.exists(path)==want){char cmd[max_line+1];unsigned i=0;while(p[i]&&i<max_line){cmd[i]=p[i];++i;}cmd[i]=0;const char* er;if(word(cmd,"echo",er)){h.say(er);h.say("\n");}else if(word(cmd,"stop",er))return true;else h.exec(cmd);}
   ++pc;continue;
  }
  h.exec(const_cast<char*>(s));++pc;
 }
 if(depth)return fail(lines?lines-1:0,"REPEAT HAS NO END.");
 return true;
}
}
