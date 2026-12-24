#pragma once
// "| MORE": shows a command's output a screen at a time, as MS-DOS MORE does.
// At the "-- MORE --" prompt: Space shows the next screen, Enter one more line, Q or Esc stops
// (the rest of the output is dropped). Used by kernel/main.cpp and tests/more.cpp.
namespace more {

// Looks for an unquoted '|'. Returns 0 if there is none, 1 for "<command> | MORE" (the line is
// cut at the '|', trailing spaces removed), and -1 for anything else after a '|'.
inline int split(char* line){
 bool quoted=false;
 for(char* p=line;*p;++p){
  if(*p=='"'){quoted=!quoted;continue;}
  if(*p!='|'||quoted)continue;
  const char* s=p+1;while(*s==' ')++s;
  const char* w="MORE";while(*w&&(*s==*w||*s==*w+32)){++s;++w;}
  if(*w)return -1;
  while(*s==' ')++s;
  if(*s)return -1;
  *p=0;while(p>line&&p[-1]==' ')*--p=0;
  return 1;
 }
 return 0;
}

struct Pager {
 bool active=false,quit=false;
 unsigned cols=80,rows=25,col=0,lines=0;
 void begin(unsigned c,unsigned r){active=true;quit=false;cols=c<8?8:c;rows=r<3?3:r;col=0;lines=0;}
 void end(){active=false;quit=false;}
 // Called before each character is shown. Returns false if it should be dropped.
 // ask() shows the prompt, waits for a key, removes the prompt and returns the key.
 template<class Ask> bool put(char c,Ask ask){
  if(!active)return true;
  if(quit)return false;
  if(lines>=rows-1){                       // the screen is full: the last row is for the prompt
   const char k=ask();
   if(k=='q'||k=='Q'||k==27){quit=true;return false;}
   lines=k=='\n'?rows-2:0;
  }
  if(c=='\n'){++lines;col=0;}
  else if(c=='\t'){col+=8-col%8;if(col>=cols){++lines;col=0;}}
  else if(++col>=cols){++lines;col=0;}     // the console wraps long lines
  return true;
 }
};

}  // namespace more
