// The C compiler inside Moki Code (0.95.0): TinyCC, unchanged but for one line in tcc.h, and what it needs around it: files that are inside this
// program (the toolkit's headers and its finished half), the person's own files for #include "...", and catching the program it makes in memory.
#include "shim/more.h"
#include <string.h>
#include "cc.h"
typedef struct cc_out cc_out;
static cc_out* cc_fdopen(int fd,const char* mode);static size_t cc_fwrite(const void*,size_t,size_t,cc_out*);static int cc_fputc(int,cc_out*);static int cc_fclose(cc_out*);
#define fdopen(a,b) ((FILE*)cc_fdopen(a,b))
#define fclose(f) cc_fclose((cc_out*)(f))
#define fwrite(a,b,c,f) cc_fwrite(a,b,c,(cc_out*)(f))
#define fputc(c,f) cc_fputc(c,(cc_out*)(f))
#include "../../third_party/tinycc/libtcc.c"
#undef fdopen
#undef fclose
#undef fwrite
#undef fputc
#undef free
#undef malloc
#undef realloc
#undef strdup

// ---- files that are inside (toolkit/code/files.S) ----
extern const struct{const char* name;const unsigned char* from;const unsigned char* to;}cc_inside[];
static const unsigned char* inside(const char* name,long* n){for(int i=0;cc_inside[i].name;++i)if(!strcmp(cc_inside[i].name,name)){*n=cc_inside[i].to-cc_inside[i].from;return cc_inside[i].from;}return 0;}
const char* cc_file(const char* name,int* size){long n=0;const unsigned char* p=inside(name,&n);if(size)*size=(int)n;return (const char*)p;}

// ---- the few system calls TinyCC makes ----
extern long mk_load(const char* name,void* to,long room);
int errno;static struct{const unsigned char* d;unsigned char* own;long n,at;}fds[32];static const char* folder;
struct cc_out{unsigned char* d;size_t n,cap;int bad;};static cc_out made;
int open(const char* name,int how,...){
 int f=3;while(f<32&&fds[f].d)++f;if(f==32){errno=1;return -1;}
 if(how&O_CREAT){fds[f].d=(const unsigned char*)"";fds[f].n=0;fds[f].own=0;return f;}
 if(!strncmp(name,"inc/",4)||!strncmp(name,"rt/",3)){long n;const unsigned char* d=inside(strchr(name,'/')+1,&n);if(!d||strchr(strchr(name,'/')+1,'/')){errno=ENOENT;return -1;}fds[f].d=d;fds[f].n=n;fds[f].at=0;fds[f].own=0;return f;}
 while(!strncmp(name,"./",2))name+=2;
 char full[600];snprintf(full,sizeof full,"%s%s",strchr(name,':')||!folder?"":folder,name);for(char* p=full;*p;++p)if(*p=='/')*p='\\';
 for(long room=65536;room<=4<<20;room*=8){
  unsigned char* d=malloc(room);if(!d)break;const long n=mk_load(full,d,room);
  if(n>=0){fds[f].d=fds[f].own=d;fds[f].n=n;fds[f].at=0;return f;}
  free(d);if(n!=-2)break;}
 errno=ENOENT;return -1;}
long read(int f,void* to,size_t n){if(f<3||f>=32||!fds[f].d)return -1;const long left=fds[f].n-fds[f].at;if((long)n>left)n=(size_t)left;memcpy(to,fds[f].d+fds[f].at,n);fds[f].at+=(long)n;return (long)n;}
long lseek(int f,long by,int from){if(f<3||f>=32||!fds[f].d)return -1;const long to=by+(from==SEEK_CUR?fds[f].at:from==SEEK_END?fds[f].n:0);if(to<0)return -1;fds[f].at=to>fds[f].n?fds[f].n:to;return fds[f].at;}
int close(int f){if(f<3||f>=32||!fds[f].d)return -1;free(fds[f].own);memset(&fds[f],0,sizeof fds[f]);return 0;}
static cc_out* cc_fdopen(int f,const char* m){close(f);free(made.d);memset(&made,0,sizeof made);return &made;}
static size_t cc_fwrite(const void* p,size_t a,size_t b,cc_out* o){
 const size_t n=a*b;if(o!=&made)return b;
 if(o->n+n>o->cap){size_t c=o->cap?o->cap*2:131072;while(c<o->n+n)c*=2;unsigned char* d=realloc(o->d,c);if(!d){o->bad=1;return 0;}o->d=d;o->cap=c;}
 memcpy(o->d+o->n,p,n);o->n+=n;return b;}
static int cc_fputc(int c,cc_out* o){const unsigned char b=(unsigned char)c;return cc_fwrite(&b,1,1,o)?b:-1;}
static int cc_fclose(cc_out* o){return o==&made&&o->bad?-1:0;}
int unlink(const char* n){return 0;}
char* getcwd(char* b,size_t n){if(n)*b=0;return b;}
char* realpath(const char* n,char* to){return 0;}
char* getenv(const char* n){return 0;}
char* strerror(int e){return (char*)(e==ENOENT?"there is no such file":"it did not work");}
time_t time(time_t* t){return 0;}
struct tm* localtime(const time_t* t){static struct tm z;extern int mk_time(int*,int*,int*),mk_date(int*,int*,int*);z.tm_year=126;z.tm_mday=1;if(mk_date(&z.tm_year,&z.tm_mon,&z.tm_mday)){z.tm_year-=1900;--z.tm_mon;}mk_time(&z.tm_hour,&z.tm_min,&z.tm_sec);return &z;}
int vfprintf(FILE* f,const char* m,va_list a){return vprintf(m,a);}
int ungetc(int c,FILE* f){return c;}
int getc(FILE* f){return EOF;}
long double ldexpl(long double v,int e){while(e>0){v*=2;--e;}while(e<0){v/=2;++e;}return v;}
double ldexp(double v,int e){return (double)ldexpl(v,e);}
long long strtoll(const char* s,char** e,int b){return strtol(s,e,b);}
unsigned long long strtoull(const char* s,char** e,int b){return strtoul(s,e,b);}
char* strpbrk(const char* s,const char* a){s+=strcspn(s,a);return *s?(char*)s:0;}
__asm__(".globl setjmp,longjmp\nsetjmp: mov %rbx,(%rdi)\n mov %rbp,8(%rdi)\n mov %r12,16(%rdi)\n mov %r13,24(%rdi)\n mov %r14,32(%rdi)\n mov %r15,40(%rdi)\n lea 8(%rsp),%rdx\n mov %rdx,48(%rdi)\n mov (%rsp),%rdx\n mov %rdx,56(%rdi)\n xor %eax,%eax\n ret\n"
 "longjmp: mov %esi,%eax\n test %eax,%eax\n jnz 1f\n inc %eax\n1: mov (%rdi),%rbx\n mov 8(%rdi),%rbp\n mov 16(%rdi),%r12\n mov 24(%rdi),%r13\n mov 32(%rdi),%r14\n mov 40(%rdi),%r15\n mov 48(%rdi),%rsp\n jmp *56(%rdi)\n");

// ---- messages ----
static void message(cc_job* j,int line,int warning,const char* file,const char* text){
 if(!warning)++j->errors;
 for(int i=0;i<j->count;++i)if(j->messages[i].line==line&&!strcmp(j->messages[i].text,text))return;
 if(j->count>=j->most)return;cc_message* m=&j->messages[j->count++];m->line=line;m->warning=warning;strlcpy(m->file,file,sizeof m->file);strlcpy(m->text,text,sizeof m->text);}
// "HELLO.C:12: error: ';' expected (got "}")"
static void on_error(void* c,const char* t){
 cc_job* j=c;int line=0,warning=0;char file[64]="";const char* p;
 while(!strncmp(t,"In file included from",21)&&(p=strchr(t,'\n')))t=p+1;
 if((p=strstr(t,": error: "))||(p=strstr(t,": warning: "))){
  const char* q=p;while(q>t&&q[-1]>='0'&&q[-1]<='9')--q;size_t n=(size_t)(p-t);if(q>t&&q[-1]==':'&&q<p){line=atoi(q);n=(size_t)(q-1-t);}
  if(!strncmp(t,"inc/",4)){t+=4;n-=4;}if(n>63)n=63;memcpy(file,t,n);file[n]=0;warning=p[2]=='w';t=p+(warning?11:9);}
 if(!strncmp(t,"tcc: ",5))t+=5;if(!strncmp(t,"error: ",7))t+=7;if(!strcmp(file,"tcc"))file[0]=0;
 char b[240];
 if(!strncmp(t,"undefined symbol '",18)||!strncmp(t,"unresolved reference to '",25)){
  char n[80];strlcpy(n,strchr(t,'\'')+1,sizeof n);n[strcspn(n,"'")]=0;
  if(!strcmp(n,"app_start")||!strcmp(n,"app_draw"))snprintf(b,sizeof b,"There is no %s. A program with a window needs app_start and app_draw; one that only prints needs main.",n);
  else snprintf(b,sizeof b,"%s is used, but it is not written anywhere. Is the name spelled right?",n);
  t=b;line=0;file[0]=0;}
 else if(!strncmp(t,"implicit declaration of function '",34)){char n[80];strlcpy(n,t+34,sizeof n);n[strcspn(n,"'")]=0;snprintf(b,sizeof b,"%s is not known here. Is the name spelled right, or is an #include missing?",n);t=b;}
 message(j,line,warning,file,t);}

// ---- which line an address belongs to ----
static cc_place* places;static int places_n;static struct{unsigned long at;char name[40];}*functions;static int functions_n;
static void keep_places(TCCState* s,const char* name){                                    // from the debug notes TinyCC made beside the program
 places_n=functions_n=0;TCCState* const s1=s;if(!stab_section)return;
 const Stab_Sym* e=(const Stab_Sym*)stab_section->data;const int n=(int)(stab_section->data_offset/sizeof *e);const char* str=(const char*)stab_section->link->data;
 free(places);free(functions);places=malloc((size_t)(n+1)*sizeof *places);functions=malloc((size_t)(n+1)*sizeof *functions);if(!places||!functions){free(places);free(functions);places=0;functions=0;return;}
 unsigned long base=0;int mine=1;
 for(int i=0;i<n;++i){
  if(e[i].n_type==N_SOL||e[i].n_type==N_SO){const char* f=str+e[i].n_strx;if(*f&&e[i].n_type==N_SOL)mine=*f=='<'||!strcmp(f,name);}
  else if(e[i].n_type==N_FUN){if(e[i].n_strx&&str[e[i].n_strx]){base=(unsigned)e[i].n_value;functions[functions_n].at=base;const char* f=str+e[i].n_strx;size_t k=strcspn(f,":");if(k>39)k=39;memcpy(functions[functions_n].name,f,k);functions[functions_n++].name[k]=0;}}
  else if(e[i].n_type==N_SLINE&&mine){places[places_n].at=base+(unsigned)e[i].n_value;places[places_n++].line=e[i].n_desc;}}}
int cc_where(unsigned long at,char* function,int room){
 const unsigned a=(unsigned)at;int line=0;unsigned long best=0;*function=0;if(at>>32!=0x880)return 0;
 for(int i=0;i<functions_n;++i)if(functions[i].at<=a&&functions[i].at>=best){best=functions[i].at;strlcpy(function,functions[i].name,room);}
 unsigned long nearest=0;for(int i=0;i<places_n;++i)if(places[i].at<=a&&places[i].at>=nearest&&a-places[i].at<4096){nearest=places[i].at;line=places[i].line;}
 // TinyCC puts the person's program first and the toolkit's half behind it: an address there belongs to no line
 return places_n&&a<=places[places_n-1].at+256?line:0;}

// ---- making a program ----
static int word(const char* t,const char* w){                              // is the word in the program, outside comments and texts? 2: with a ( behind it
 const size_t n=strlen(w);int r=0;
 for(const char* p=t;*p;){
  if(p[0]=='/'&&p[1]=='/'){while(*p&&*p!='\n')++p;}
  else if(p[0]=='/'&&p[1]=='*'){const char* e=strstr(p+2,"*/");if(!e)break;p=e+2;}
  else if(*p=='"'||*p=='\''){const char q=*p++;while(*p&&*p!=q&&*p!='\n'){if(*p=='\\'&&p[1])++p;++p;}if(*p)++p;}
  else if((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||*p=='_'){const char* b=p;while((*p>='a'&&*p<='z')||(*p>='A'&&*p<='Z')||*p=='_'||(*p>='0'&&*p<='9'))++p;
   if((size_t)(p-b)==n&&!memcmp(b,w,n)){const char* q=p;while(*q==' '||*q=='\t'||*q=='\n'||*q=='\r')++q;if(*q=='(')return 2;r=1;}}
  else ++p;}
 return r;}
static unsigned rd(const unsigned char* p,int n){unsigned v=0;while(n--)v=v<<8|p[n];return v;}
int cc_build(const char* text,cc_job* j){
 j->count=j->errors=0;j->app=0;j->size=0;folder=j->folder;places_n=functions_n=0;
 for(int f=0;f<32;++f)if(fds[f].d)close(f);
 j->has_main=word(text,"main")==2&&!word(text,"app_draw")&&!word(text,"app_start");
 char* whole=malloc(strlen(text)+strlen(j->name)+40);if(!whole){message(j,0,0,"","There is not enough memory.");return 0;}
 sprintf(whole,"#line 1 \"%s\"\n",j->name);strcat(whole,text);
 TCCState* s=tcc_new();int ok=0;
 if(s){
  tcc_set_error_func(s,j,on_error);
  tcc_set_options(s,"-nostdlib -nostdinc -static -Wall -gstabs -Wl,-Ttext=0x88000001000");
  tcc_undefine_symbol(s,"__linux__");tcc_undefine_symbol(s,"__linux");tcc_undefine_symbol(s,"__unix__");tcc_undefine_symbol(s,"__unix");tcc_define_symbol(s,"__MOKI__","1");
  tcc_set_output_type(s,TCC_OUTPUT_EXE);tcc_add_sysinclude_path(s,"inc");
  if(tcc_compile_string(s,whole)==0&&!j->errors&&(!j->has_main||tcc_add_file(s,"rt/main.o")==0)&&tcc_add_file(s,"rt/rt.o")==0&&tcc_output_file(s,"out")==0&&!j->errors&&!made.bad&&made.n>64){keep_places(s,j->name);ok=1;}
  tcc_delete(s);}
 free(whole);
 if(ok){                                                                 // only what MOKI loads: without the debug notes at the end
  unsigned char* d=made.d;unsigned long end=0;const unsigned n=rd(d+56,2);
  for(unsigned i=0;i<n;++i){const unsigned char* h=d+rd(d+32,4)+i*rd(d+54,2);if(rd(h,4)==1){const unsigned long e=rd(h+8,4)+(unsigned long)rd(h+32,4);if(e>end)end=e;}}
  memset(d+40,0,8);memset(d+58,0,6);if(end&&end<made.n)made.n=end;
  j->app=d;j->size=(long)made.n;}
 else{free(made.d);if(!j->errors)message(j,0,0,"","The program could not be made.");}
 memset(&made,0,sizeof made);return ok;}
