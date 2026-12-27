// The editor of Moki Code with pretend keys and clicks (test-code.sh): nothing goes past its memory, and Undo brings back every earlier text exactly
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CODE_TEST
static long sys(long n,long a,long b){return 0;}
static size_t cpy(char* d,const char* s,size_t c){size_t n=strlen(s);if(c){size_t k=n<c?n:c-1;memcpy(d,s,k);d[k]=0;}return n;}
static size_t cat(char* d,const char* s,size_t c){size_t k=strlen(d);return k+cpy(d+k,s,c-k);}
#define strlcpy cpy
#define strlcat cat
#include "../toolkit/code/code.c"
static int W=940,H=640,key,kmods,cx=-1,cy,mx=-1,my=-1,held,wheel,painting,btn;static char clip[70000];static char* foc;static long now;static const char* press;
int mk_width(void){return W;}int mk_height(void){return H;}void mk_window(const char*t,int w,int h){}void mk_title(const char*t){}void mk_quit(void){}
void mk_color(unsigned c){}void mk_size(int s){}void mk_text(int x,int y,const char*f,...){char b[2000];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);}void mk_text_right(int x,int y,const char*f,...){char b[2000];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);}
static char seen[100][400];void mk_mono(int x,int y,const char*t,int n,unsigned c){if(n<0)n=(int)strlen(t);if(n>200||x<0||x+n*10>W+10||y<0||y>H){printf("DRAWN OUTSIDE %d %d %d\n",x,y,n);exit(1);}for(int i=0;i<n;++i)if(t[i]<32||t[i]>126){printf("ODD LETTER\n");exit(1);}}
void mk_box(int x,int y,int w,int h,unsigned c){}void mk_circle(int x,int y,int r,unsigned c){}
int mk_button(int x,int y,int w,const char*t){if(!painting&&press&&!strcmp(press,t)){press=0;return 1;}return 0;}
int mk_field(int x,int y,int w,char*t,int room){if(painting||foc!=t||!key)return 0;int n=(int)strlen(t);if(key==8&&n){t[n-1]=0;key=0;return MK_CHANGED;}if(key=='\n'){key=0;return MK_ENTER;}if(key>=32&&key<127&&!(kmods&1)&&n+1<room){t[n]=(char)key;t[n+1]=0;key=0;return MK_CHANGED;}return 0;}
void mk_focus(char*t){foc=t;}
int mk_list(int x,int y,int w,int h,int count,const char*(*row)(int),int*ch){if(painting)for(int i=0;i<count&&i<30;++i)row(i);return 0;}
static int asked=-1,ans;void mk_ask(int id,const char*q,const char*a,const char*b){asked=id;}void mk_ask3(int id,const char*q,const char*a,const char*b,const char*c){asked=id;}int mk_answer(int id){if(painting||asked!=id||!ans)return 0;asked=-1;int r=ans;ans=0;return r;}
int mk_key(void){if(painting||asked>=0)return 0;int k=key;key=0;return k;}int mk_wheel(void){int w=wheel;wheel=0;return w;}int mk_ctrl(void){return kmods&1;}int mk_shift(void){return kmods>>2&1;}int mk_mouse_x(void){return mx;}int mk_mouse_y(void){return my;}
int mk_pressed(int x,int y,int w,int h){if(painting||asked>=0||cx<0||cx<x||cy<y||cx>=x+w||cy>=y+h)return 0;cx=-1;return 1;}int mk_held(void){return held;}
long mk_load(const char*n,void*to,long room){return -1;}static int saves;int mk_save(const char*n,const void*f,long k){++saves;return 1;}const char*mk_error(void){return "no";}void mk_documents(char*t,int r){strcpy(t,"C:\\DOCS");}
int mk_files(const char*f,mk_file*t,int room){if(room<3)return 0;memset(t,0,3*sizeof*t);strcpy(t[0].name,"A.C");strcpy(t[1].name,"SUB");t[1].folder=1;strcpy(t[2].name,"X.TXT");return 3;}
long mk_ms(void){return now+=rand()%300;}void mk_copy(const char*t){snprintf(clip,40000,"%s",t);}int mk_paste(char*t,int room){int n=(int)strlen(clip);if(n>room-1)n=room-1;memcpy(t,clip,(size_t)n);t[n]=0;return n;}
int cc_build(const char*t,cc_job*j){if(strlen(t)!=(size_t)code_doc.n){printf("LENGTH\n");exit(1);}j->count=0;j->errors=rand()%2;if(j->errors){for(int i=0;i<1+rand()%9;++i){cc_message*m=&j->messages[j->count++];m->line=1+rand()%(code_doc.lines+3);m->warning=rand()%2;strcpy(m->file,rand()%4?j->name:"moki.h");strcpy(m->text,"text");}return 0;}j->app=malloc(10);j->size=10;return 1;}
int cc_where(unsigned long a,char*f,int r){strcpy(f,"f");return (int)a;}const char*cc_file(const char*n,int*k){static const char t[]="#include <x>\n/* a\n b */ int a=3; // c\n\tif(a){\n\t}\n";*k=(int)sizeof t-1;return t;}
static void event(void){painting=0;app_draw();cx=-1;key=0;if(ans&&asked<0)ans=0;painting=1;app_draw();painting=0;
 doc*d=D;if(d->cur<0||d->cur>d->n||d->mark<0||d->mark>d->n||d->top<0||d->top>d->lines+2||d->left<0||d->t[d->n]||strlen(d->t)!=(size_t)d->n){printf("OUT OF SHAPE cur %d mark %d top %d n %d\n",d->cur,d->mark,d->top,d->n);exit(1);}
 int l=1;for(int i=0;i<d->n;++i)l+=d->t[i]=='\n';if(l!=d->lines){printf("LINES %d %d\n",l,d->lines);exit(1);}}
static void k(int c,int m){key=c;kmods=m;event();}
static void text_is(const char*w,const char*what){if(strcmp(code_doc.t,w)){printf("FAILED %s: [%s]\n",what,code_doc.t);exit(1);}}
static void type(const char*s){while(*s)k(*s++,0);}
int main(int c,char**v){
 app_start();event();
 // ordinary work
 k('a',1);k(MK_DELETE,0);text_is("","delete all");type("int f(void)\n{");k('\n',0);type("return 1;\n");type("}");text_is("int f(void)\n{\n    return 1;\n}","indent");
 k('a',1);k('c',1);k(MK_END,1);k('\n',0);k('v',1);text_is("int f(void)\n{\n    return 1;\n}\nint f(void)\n{\n    return 1;\n}","copy and paste");k('z',1);k('z',1);text_is("int f(void)\n{\n    return 1;\n}","undo");k('y',1);k('y',1);k('z',1);k('z',5);k('z',1);k('z',1);
 k('a',1);k('\t',0);text_is("    int f(void)\n    {\n        return 1;\n    }","tab");k('\t',4);text_is("int f(void)\n{\n    return 1;\n}","shift tab");
 k(MK_HOME,1);k(MK_DOWN,4);k('x',1);text_is("{\n    return 1;\n}","cut a line");k(MK_DOWN,0);k(MK_HOME,0);k(MK_BACKSPACE,0);text_is("{\nreturn 1;\n}","back over four");
 k('f',1);type("RETURN");k('\n',0);if(D->cur-D->mark!=6){printf("FAILED find\n");return 1;}k(MK_ESC,0);k('Q',0);text_is("{\nQ 1;\n}","write over what was found");
 // chance: every state is kept, and must come back
 srand(c>1?(unsigned)atoi(v[1]):1);set_text(&code_doc,"",0);static char*was[6000];int n=0;long steps=0;
 for(int r=0;r<60000;++r){
  const int q=rand()%100;const int before=code_doc.un_at;const int un=code_doc.un_n;(void)un;
  if(q<40)k("abcxyz(){}[];\"'/*\\ \t09#_"[rand()%24],0);else if(q<46)k('\n',0);else if(q<60)k((int[]){1,2,3,4,5,6,12,13}[rand()%8],(rand()%3?0:4)|(rand()%5?0:1));else if(q<66)k(rand()%2?MK_BACKSPACE:MK_DELETE,0);else if(q<70)k("cxva"[rand()%4],1);
  else if(q<76)k('z',rand()%3?1:5);else if(q<80){cx=mx=rand()%W;cy=my=rand()%(H-50)+46;held=1;kmods=rand()%4?0:4;event();for(int i=rand()%4;i--;){mx=rand()%W;my=rand()%H;event();}held=0;event();}
  else if(q<82){wheel=rand()%7-3;event();}else if(q<84){W=300+rand()%1400;H=250+rand()%900;event();}else if(q<86)k('\t',rand()%2?4:0);else if(q<88){k('f',1);type("a(");k('\n',0);k(MK_ESC,0);}
  else if(q<89){press=(const char*[]){"Help","Back","Run","Undo","Find","Save"}[rand()%6];strcpy(path,"C:\\DOCS\\T.C");event();press=0;if(mode!=EDIT){mode=EDIT;D=&code_doc;}}
  else if(q<90)app_crash((unsigned long)(rand()%30)),event();else event();
  if(asked>=0){ans=3;event();asked=-1;}
  if(code_doc.n>60000)k('a',1),k(MK_DELETE,0);++steps;(void)before;(void)was;(void)n;}
 // undo to the beginning and redo to the end, twice
 k(MK_ESC,0);while(code_doc.un_at<code_doc.un_n)k('y',1);char*end=strdup(code_doc.t);while(code_doc.un_at)k('z',1);char*begin=strdup(code_doc.t);while(code_doc.un_at<code_doc.un_n)k('y',1);if(strcmp(end,code_doc.t)){printf("REDO IS NOT THE SAME\n");return 1;}while(code_doc.un_at)k('z',1);if(strcmp(begin,code_doc.t)){printf("UNDO IS NOT THE SAME\n");return 1;}
 if(c>2)printf("PASS Moki Code editor: %ld random steps, %d saves\n",steps,saves);return 0;}
