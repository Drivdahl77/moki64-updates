// Moki Code (0.95.0): write a program in C, press Run, see it run. The compiler is in cc.c; this is the editor, made with the toolkit like any other program.
#include "moki.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <ctype.h>
#include "cc.h"
#define MOST (1<<20)                                                      // letters in a file
#define CW 10
#define CH 20
#define BAR 46                                                            // the buttons at the top
#define LINE_OF_INFO 26
#define MSG_H 24
#define UNDO 4000
#ifndef CODE_TEST
static long sys(long n,long a,long b){long r;__asm__ volatile("int $0x80":"=a"(r):"a"(n),"D"(a),"S"(b):"memory");return r;}
#endif
typedef struct{int pos,del,ins,before;int typing;char* data;}step;        // data: what was taken away, then what came
typedef struct{
 char* t;int n;int* start;int lines,room;                                 // the text, and where each line begins
 int cur,mark,top,left,want;                                              // cur..mark is what is selected; want: the column that up and down keep
 int changed,fixed;                                                       // fixed: only for reading
 step* un;int un_n,un_at;
}doc;
static doc code_doc,help_doc;static doc* D=&code_doc;
static char path[512],folder[512];                                        // of the file; no path: never saved
static enum{EDIT,OPEN,SAVE,NEW,HELP}mode;
static cc_message msgs[60];static int msgs_n,msg_top;static char info[300];static int info_bad;
static int run_after_save,after;                                          // after: what to do when "Save the changes?" is answered
enum{A_NONE,A_NEW,A_OPEN,A_CLOSE,A_FILE};static char file_wanted[512];
static char find[80];static int finding;static int dragging;static long click_at;static int click_pos=-1;
enum{Q_SAVE=1,Q_OVER};

// ---- the text ----
static void lines_again(doc* d){
 d->lines=0;for(int i=0;;){if(d->lines==d->room){d->room=d->room?d->room*2:1024;d->start=realloc(d->start,(size_t)d->room*sizeof(int));}
  d->start[d->lines++]=i;const char* e=memchr(d->t+i,'\n',(size_t)(d->n-i));if(!e)break;i=(int)(e-d->t)+1;}}
static int line_of(const doc* d,int pos){int a=0,b=d->lines-1;while(a<b){const int m=(a+b+1)/2;if(d->start[m]<=pos)a=m;else b=m-1;}return a;}
static int line_end(const doc* d,int l){return l+1<d->lines?d->start[l+1]-1:d->n;}
static int column_of(const doc* d,int pos){int c=0;for(int i=d->start[line_of(d,pos)];i<pos;++i)c=d->t[i]=='\t'?(c/4+1)*4:c+1;return c;}
static int at_column(const doc* d,int l,int col){int c=0,i=d->start[l];const int e=line_end(d,l);while(i<e){const int k=d->t[i]=='\t'?(c/4+1)*4:c+1;if(k>col)break;c=k;++i;}return i;}
static void forget(doc* d){for(int i=0;i<d->un_n;++i)free(d->un[i].data);d->un_n=d->un_at=0;}
static void set_text(doc* d,const char* t,int n){
 if(!d->t){d->t=malloc(MOST+1);d->un=malloc(UNDO*sizeof(step));}
 if(n>MOST)n=MOST;int k=0;for(int i=0;i<n;++i)if(t[i]!='\r'&&t[i])d->t[k++]=t[i];d->t[k]=0;d->n=k;forget(d);d->cur=d->mark=d->top=d->left=d->want=d->changed=0;lines_again(d);}
static void splice(doc* d,int pos,int del,const char* s,int ins){memmove(d->t+pos+ins,d->t+pos+del,(size_t)(d->n-pos-del)+1);if(ins)memcpy(d->t+pos,s,(size_t)ins);d->n+=ins-del;}
static int breaks(const char* s,int n){int k=0;while(n--)k+=*s++=='\n';return k;}
static void show_cursor(void);
// Every change goes through here, so that it can be taken back
static int change(int pos,int del,const char* s,int ins,int typing){
 doc* d=D;if(d->fixed)return 0;if(d->n-del+ins>MOST){strcpy(info,"The file is full: 1 MB is the most.");info_bad=1;return 0;}
 const int l=line_of(d,pos)+1,by=breaks(s,ins)-breaks(d->t+pos,del);for(int i=0;i<msgs_n;++i)if(msgs[i].line>l)msgs[i].line+=by;
 for(int i=d->un_at;i<d->un_n;++i)free(d->un[i].data);
 d->un_n=d->un_at;step* u=d->un_n?&d->un[d->un_n-1]:0;
 if(typing&&u&&u->typing&&!del&&!u->del&&u->pos+u->ins==pos&&u->ins<200&&*s!='\n'){char* q=realloc(u->data,(size_t)(u->ins+ins));if(q){memcpy(q+u->ins,s,(size_t)ins);u->data=q;u->ins+=ins;goto done;}}
 if(d->un_n==UNDO){free(d->un[0].data);memmove(d->un,d->un+1,(UNDO-1)*sizeof(step));--d->un_n;}
 u=&d->un[d->un_n];u->pos=pos;u->del=del;u->ins=ins;u->before=d->cur;u->typing=typing;u->data=malloc((size_t)(del+ins)+1);
 if(u->data){memcpy(u->data,d->t+pos,(size_t)del);if(ins)memcpy(u->data+del,s,(size_t)ins);++d->un_n;}else forget(d);
done:
 d->un_at=d->un_n;splice(d,pos,del,s,ins);d->cur=d->mark=pos+ins;d->changed=1;lines_again(d);d->want=column_of(d,d->cur);show_cursor();return 1;}
static void undo(void){doc* d=D;if(d->fixed||!d->un_at)return;const step* u=&d->un[--d->un_at];splice(d,u->pos,u->ins,u->data,u->del);d->cur=d->mark=u->before<=d->n?u->before:d->n;d->changed=1;lines_again(d);d->want=column_of(d,d->cur);show_cursor();}
static void redo(void){doc* d=D;if(d->fixed||d->un_at==d->un_n)return;const step* u=&d->un[d->un_at++];splice(d,u->pos,u->del,u->data+u->del,u->ins);d->cur=d->mark=u->pos+u->ins;d->changed=1;lines_again(d);d->want=column_of(d,d->cur);show_cursor();}

// ---- where things are ----
static int msgs_shown(void){return mode==EDIT&&msgs_n?(msgs_n<6?msgs_n:6):0;}
static int text_y(void){return BAR;}
static int text_h(void){const int h=mk_height()-BAR-LINE_OF_INFO-(finding?40:0)-(msgs_shown()?msgs_shown()*MSG_H+8:0);return h<CH?CH:h;}
static int gutter(void){int w=3;for(int k=D->lines;k>=1000;k/=10)++w;return w*CW+20;}
static int rows(void){return text_h()/CH;}
static int cols(void){return (mk_width()-gutter()-18)/CW;}
static void show_cursor(void){
 doc* d=D;const int l=line_of(d,d->cur),c=column_of(d,d->cur),r=rows(),k=cols();
 if(l<d->top)d->top=l;if(l>=d->top+r)d->top=l-r+1;if(c<d->left)d->left=c>8?c-8:0;if(c>=d->left+k-1)d->left=c-k+8;if(d->top<0)d->top=0;}
static void go(int pos,int keep){doc* d=D;d->cur=pos<0?0:pos>d->n?d->n:pos;if(!keep)d->mark=d->cur;d->want=column_of(d,d->cur);show_cursor();}
static void go_line(int l){doc* d=D;if(l>d->lines)l=d->lines;if(l<1)l=1;int p=d->start[l-1];while(p<d->n&&(d->t[p]==' '||d->t[p]=='\t'))++p;d->top=l-1-rows()/2;if(d->top<0)d->top=0;go(p,0);}
static int from_mouse(int x,int y){doc* d=D;int l=d->top+(y-text_y())/CH;if(y<text_y())l=d->top-1;if(l<0)l=0;if(l>=d->lines)l=d->lines-1;int c=d->left+(x-gutter()+CW/2)/CW;return at_column(d,l,c<0?0:c);}

// ---- typing ----
static int sel_from(void){return D->cur<D->mark?D->cur:D->mark;}
static int sel_len(void){return abs(D->cur-D->mark);}
static void put(const char* s,int n,int typing){const int k=sel_len();change(sel_from(),k,s,n,typing&&!k);}
static void copy(void){const int k=sel_len();if(!k)return;char* t=malloc((size_t)k+1);if(!t)return;memcpy(t,D->t+sel_from(),(size_t)k);t[k]=0;mk_copy(t);free(t);
 if(k>32768){strcpy(info,"Only the first 32 KB were copied.");info_bad=1;}}
static void paste(void){static char t[65536];int n=mk_paste(t,sizeof t),k=0;for(int i=0;i<n;++i)if(t[i]!='\r')t[k++]=t[i];if(k)put(t,k,0);}
static void new_line(void){                                               // the next line begins under this one; after a { four further in
 doc* d=D;char s[120]="\n";int n=1;const int from=sel_from(),l=line_of(d,from);int i=d->start[l];
 while(i<from&&n<100&&(d->t[i]==' '||d->t[i]=='\t'))s[n++]=d->t[i++];
 int e=from;while(e>d->start[l]&&d->t[e-1]==' ')--e;if(e>d->start[l]&&d->t[e-1]=='{'){memcpy(s+n,"    ",4);n+=4;}
 put(s,n,0);}
static void shift_lines(int out){
 doc* d=D;const int a=line_of(d,sel_from()),b=line_of(d,sel_from()+(sel_len()?sel_len()-1:0));const int p=d->start[a],e=line_end(d,b);char* t=malloc((size_t)((e-p)+(b-a+1)*4+1));if(!t)return;int n=0;
 for(int l=a;l<=b;++l){int i=d->start[l];const int z=line_end(d,l);if(out){if(i<z&&d->t[i]=='\t')++i;else for(int k=0;k<4&&i<z&&d->t[i]==' ';++k)++i;}else if(i<z){memcpy(t+n,"    ",4);n+=4;}memcpy(t+n,d->t+i,(size_t)(z-i));n+=z-i;if(l<b)t[n++]='\n';}
 if(n!=e-p&&change(p,e-p,t,n,0)){d->mark=p;d->cur=p+n;}free(t);}
static int word_letter(int c){return isalnum(c)||c=='_';}
static void find_next(int back){
 doc* d=D;const int n=(int)strlen(find);if(!n)return;
 for(int k=1;k<=d->n+1;++k){int i=back?sel_from()-k:sel_from()+k;i=(i%(d->n+1)+d->n+1)%(d->n+1);if(i+n<=d->n&&!strncasecmp(d->t+i,find,(size_t)n)){d->mark=i;d->cur=i+n;const int l=line_of(d,i);if(l<d->top||l>=d->top+rows())d->top=l>rows()/2?l-rows()/2:0;show_cursor();info[0]=0;return;}}
 snprintf(info,sizeof info,"\"%s\" is not in this file.",find);info_bad=1;}

// ---- files ----
static const char* leaf(const char* p){const char* s=strrchr(p,'\\');return s?s+1:p;}
static void folder_of(const char* p){strlcpy(folder,p,sizeof folder);char* s=strrchr(folder,'\\');if(s)*(s==folder+2?s+1:s)=0;}
static void title(void){char t[100];snprintf(t,sizeof t,"%s%s - Moki Code",path[0]?leaf(path):"New program",code_doc.changed?" *":"");mk_title(t);}
static int save(void){
 doc* d=&code_doc;if(!mk_save(path,d->t,d->n)){snprintf(info,sizeof info,"%s was not saved. %s",leaf(path),mk_error());info_bad=1;return 0;}
 d->changed=0;snprintf(info,sizeof info,"Saved %s.",path);info_bad=0;title();return 1;}
static int load(const char* p){
 char* t=malloc(MOST+1);if(!t)return 0;const long n=mk_load(p,t,MOST);
 if(n<0){free(t);snprintf(info,sizeof info,"%s could not be opened. %s",leaf(p),mk_error());info_bad=1;return 0;}
 set_text(&code_doc,t,(int)n);free(t);strlcpy(path,p,sizeof path);folder_of(path);msgs_n=0;info[0]=0;mode=EDIT;D=&code_doc;title();return 1;}
static mk_file entries[600];static int entries_n,chosen=-1;static char name[128];
static int by_name(const void* a,const void* b){const mk_file* x=a;const mk_file* y=b;if(x->folder!=y->folder)return y->folder-x->folder;return strcasecmp(x->name,y->name);}
static int ends(const char* s,const char* e){const size_t a=strlen(s),b=strlen(e);return a>b&&!strcasecmp(s+a-b,e);}
static void add_entry(const char* n){if(entries_n<600){strlcpy(entries[entries_n].name,n,128);entries[entries_n].folder=2;entries[entries_n++].size=0;}}
static void look(void){
 static mk_file all[600];entries_n=0;chosen=-1;const int root=strlen(folder)<=3;if(!root)add_entry("..  (up)");
 const int n=mk_files(folder,all,600);if(n<0){snprintf(info,sizeof info,"%s: %s",folder,mk_error());info_bad=1;}
 const int from=entries_n;for(int i=0;i<n&&entries_n<590;++i)if(all[i].folder||ends(all[i].name,".C")||ends(all[i].name,".H"))entries[entries_n++]=all[i];
 qsort(entries+from,(size_t)(entries_n-from),sizeof entries[0],by_name);
 if(root)for(char c='B';c<='Z';++c){if((c!='B'&&c!='C'&&c!='Z')||c==toupper(folder[0]))continue;char d[4]={c,':','\\',0};static mk_file one[1];if(mk_files(d,one,1)>=0)add_entry(d);}}
static const char* row(int i){static char t[170];const mk_file* e=&entries[i];if(e->folder)snprintf(t,sizeof t,"[ %s ]",e->name);else snprintf(t,sizeof t,"%s\t%ld bytes",e->name,e->size);return t;}
static void into(const char* n){
 if(n[0]=='.'&&n[1]=='.'){char* s=strrchr(folder,'\\');if(s)*(s==folder+2?s+1:s)=0;}else if(n[1]==':')strlcpy(folder,n,sizeof folder);
 else{if(folder[strlen(folder)-1]!='\\')strlcat(folder,"\\",sizeof folder);strlcat(folder,n,sizeof folder);}look();}
static void to_files(int m){mode=m;info[0]=0;if(!folder[0])mk_documents(folder,sizeof folder);look();if(m==SAVE){strlcpy(name,path[0]?leaf(path):"",sizeof name);mk_focus(name);}else mk_focus(0);}
static const char* const samples[]={"Hello","Print numbers","Tip calculator","Bouncing ball","Set List",0};
static const char* const about[]={"A window with a button that counts","Only prints, with main() and printf","Text fields and a check box","Moving pictures, keys and clicks","A list, questions and a file (longer)"};
static const char empty[]="#include \"moki.h\"\n\nvoid app_start(void)\n{\n    mk_window(\"My program\", 400, 300);\n}\n\nvoid app_draw(void)\n{\n    mk_text(20, 20, \"Hello!\");\n}\n";
static int sample=0;
static const char* sample_row(int i){static char t[120];if(!i)return "A new program with a window\tThe shortest beginning";snprintf(t,sizeof t,"%s\t%s",samples[i-1],about[i-1]);return t;}
static void begin_new(void){
 int n=(int)strlen(empty);const char* t=empty;if(sample>0)t=cc_file(samples[sample-1],&n);
 set_text(&code_doc,t,n);path[0]=0;msgs_n=0;info[0]=0;mode=EDIT;D=&code_doc;title();}
static void then(int what){                                               // something that would lose the text: ask first
 if(code_doc.changed){after=what;char q[200];snprintf(q,sizeof q,"Save the changes to %s?",path[0]?leaf(path):"the new program");mk_ask3(Q_SAVE,q,"Save","Don't save","Cancel");return;}
 after=A_NONE;
 if(what==A_NEW){mode=NEW;sample=0;info[0]=0;info_bad=0;mk_focus(0);}else if(what==A_OPEN)to_files(OPEN);else if(what==A_CLOSE)mk_quit();else if(what==A_FILE)load(file_wanted);}

// ---- Run ----
static void run(void){
 if(!path[0]){run_after_save=1;to_files(SAVE);strcpy(info,"Give the program a name first.");info_bad=0;return;}
 if(code_doc.changed&&!save())return;
 D=&code_doc;mode=EDIT;char dir[512];strlcpy(dir,path,sizeof dir);dir[leaf(path)-path]=0;
 cc_job j={leaf(path),dir,msgs,60,0,0,0,0,0};const int ok=cc_build(code_doc.t,&j);msgs_n=j.count;msg_top=0;
 if(!ok){
  snprintf(info,sizeof info,"Not made: there is a mistake in it. Click a message to go to its line.");info_bad=1;
  for(int i=0;i<msgs_n;++i)if(!msgs[i].warning&&msgs[i].line&&!strcasecmp(msgs[i].file,leaf(path))){go_line(msgs[i].line);break;}
  return;}
 char base[128],app[512];strlcpy(base,leaf(path),sizeof base);char* dot=strrchr(base,'.');if(dot)*dot=0;for(char* p=base;*p;++p)*p=(char)toupper((unsigned char)*p);
 snprintf(app,sizeof app,"C:\\PROGRAMS\\%s.APP",base);
 if(!mk_save(app,j.app,j.size)){snprintf(app,sizeof app,"%s%s.APP",dir,base);if(!mk_save(app,j.app,j.size)){snprintf(info,sizeof info,"The program was made, but it could not be saved. %s",mk_error());info_bad=1;free(j.app);return;}}      // not everybody may write in C:\PROGRAMS
 snprintf(info,sizeof info,"Made %s (%ld KB).%s",app,(j.size+1023)/1024,msgs_n?" There are warnings: it runs, but have a look at them.":"");info_bad=0;free(j.app);
 sys(112,(long)app,(long)strlen(app));}
void app_crash(unsigned long at){
 char f[60];const int l=cc_where(at,f,sizeof f);mode=EDIT;D=&code_doc;msgs_n=1;msgs[0].warning=0;msgs[0].line=l;strlcpy(msgs[0].file,leaf(path),sizeof msgs[0].file);
 if(l){snprintf(msgs[0].text,sizeof msgs[0].text,"The program stopped here, in %s. A division by zero, or a place in memory that is not its own?",f);go_line(l);}
 else{msgs[0].file[0]=0;strcpy(msgs[0].text,"The program stopped inside one of MOKI's own functions. Was it given a wrong pointer or text?");}
 strcpy(info,"The program crashed and was closed. MOKI is fine.");info_bad=1;}

// ---- drawing the text ----
static const char* const words[]={"auto","break","case","char","const","continue","default","do","double","else","enum","extern","float","for","goto","if","inline","int","long","register","return","short","signed","sizeof","static","struct","switch","typedef","union","unsigned","void","volatile","while","bool","true","false","NULL","size_t","FILE",0};
static int is_word(const char* s,int n){for(int i=0;words[i];++i)if((int)strlen(words[i])==n&&!memcmp(words[i],s,(size_t)n))return 1;return 0;}
enum{C_PLAIN=0xdfe7ec,C_WORD=0x7fb8e6,C_TEXT=0x9ccf86,C_NOTE=0x7f929e,C_NUM=0xe8b86d,C_HASH=0xd19ad8,C_MOKI=0x6fd0c4};
static int note_at(const doc* d,int pos){                                  // is this place inside a /* remark */?
 static const doc* who;static int upto,state,size;if(who!=d||size!=d->n||pos<upto||d->changed){who=d;upto=0;state=0;size=d->n;}
 int i=upto;const char* t=d->t;
 while(i<pos){
  if(state){const char* e=strstr(t+i,"*/");if(!e||e+2-t>pos){upto=0;state=0;who=0;return 1;}i=(int)(e+2-t);state=0;continue;}
  if(t[i]=='/'&&t[i+1]=='/'){while(i<pos&&t[i]!='\n')++i;}
  else if(t[i]=='/'&&t[i+1]=='*'){state=1;i+=2;}
  else if(t[i]=='"'||t[i]=='\''){const char q=t[i++];while(i<pos&&t[i]!=q&&t[i]!='\n'){if(t[i]=='\\'&&t[i+1]!='\n')++i;++i;}if(i<pos)++i;}
  else ++i;}
 upto=i<pos?i:pos;return state;}
static void paint_line(int l,int y,int x0,int most){
 const doc* d=D;const int s=d->start[l],e=line_end(d,l);const char* t=d->t;int note=note_at(d,s),i=s,c=0;const int hash=({int k=s;while(k<e&&(t[k]==' '||t[k]=='\t'))++k;k<e&&t[k]=='#';});
 while(i<e&&c<d->left+most){
  int z=i,col=C_PLAIN;
  if(note){const char* q=strstr(t+i,"*/");z=q&&q+2-t<=e?(int)(q+2-t):e;if(z<e||(q&&q+2-t==e))note=0;col=C_NOTE;}
  else if(t[i]=='/'&&i+1<e&&t[i+1]=='/'){z=e;col=C_NOTE;}
  else if(t[i]=='/'&&i+1<e&&t[i+1]=='*'){note=1;z=i+2;col=C_NOTE;}
  else if(t[i]=='"'||t[i]=='\''){++z;while(z<e&&t[z]!=t[i]){if(t[z]=='\\'&&z+1<e)++z;++z;}if(z<e)++z;col=C_TEXT;}
  else if(isdigit((unsigned char)t[i])){while(z<e&&(word_letter((unsigned char)t[z])||t[z]=='.'))++z;col=C_NUM;}
  else if(word_letter((unsigned char)t[i])){while(z<e&&word_letter((unsigned char)t[z]))++z;col=hash?C_HASH:is_word(t+i,z-i)?C_WORD:!strncmp(t+i,"mk_",3)||!strncmp(t+i,"MK_",3)||!strncmp(t+i,"app_",4)?C_MOKI:C_PLAIN;}
  else{++z;if(hash)col=C_HASH;}
  char run[210];int n=0,from=c;                                          // the piece, tabs made wide, only what is in view
  for(;i<z;++i){int w=t[i]=='\t'?(c/4+1)*4-c:1;while(w--){if(c>=d->left&&c<d->left+most){if(!n)from=c;run[n++]=t[i]=='\t'?' ':(unsigned char)t[i]<32||(unsigned char)t[i]>126?'?':t[i];if(n==200){mk_mono(x0+(from-d->left)*CW,y,run,n,(unsigned)col);n=0;}}++c;}}
  if(n)mk_mono(x0+(from-d->left)*CW,y,run,n,(unsigned)col);}}
static int partner(void){                                                 // the bracket that belongs to the one at the cursor
 const doc* d=D;for(int k=0;k<2;++k){const int p=d->cur-k;if(p<0||p>=d->n)continue;const char* set="(){}[]";const char* w=strchr(set,d->t[p]);if(!w||!*w)continue;const int i=(int)(w-set),by=i&1?-1:1;const char other=set[i^1];int deep=0;
  for(int q=p,m=0;q>=0&&q<d->n&&m<40000;q+=by,++m){if(d->t[q]==d->t[p])++deep;else if(d->t[q]==other&&!--deep)return q;}return -1;}
 return -1;}
static void editor(void){
 doc* d=D;const int y0=text_y(),h=text_h(),g=gutter(),w=mk_width(),r=rows(),most=cols(),total=d->lines+r-2;
 // the mouse
 if(mk_pressed(w-16,y0,16,h)){const int y=mk_mouse_y()-y0;d->top=(int)((long)y*d->lines/h)-r/2;dragging=2;}
 else if(mk_pressed(0,y0,w-16,h)){
  mk_focus(0);const int p=from_mouse(mk_mouse_x(),mk_mouse_y());const long now=mk_ms();
  if(p==click_pos&&now-click_at<450){int a=p,b=p;while(a>0&&word_letter((unsigned char)d->t[a-1]))--a;while(b<d->n&&word_letter((unsigned char)d->t[b]))++b;d->mark=a;d->cur=b;dragging=0;click_pos=-1;}
  else{go(p,mk_shift());dragging=1;click_pos=p;click_at=now;}}
 else if(dragging&&!mk_held())dragging=0;
 else if(dragging==1){const int p=from_mouse(mk_mouse_x(),mk_mouse_y());if(p!=d->cur){d->cur=p;d->want=column_of(d,p);show_cursor();}}
 else if(dragging==2)d->top=(int)((long)(mk_mouse_y()-y0)*d->lines/h)-r/2;
 const int by=mk_wheel();if(by)d->top+=by*3;
 if(d->top>d->lines-r+2)d->top=d->lines-r+2;if(d->top<0)d->top=0;
 // the picture
 mk_box(0,y0,w,h,0x18222a);mk_box(0,y0,g-6,h,0x131b21);const int cl=line_of(d,d->cur),a=sel_from(),b=a+sel_len(),pa=partner();
 for(int i=0;i<=r&&d->top+i<d->lines;++i){
  const int l=d->top+i,y=y0+i*CH;if(y+CH>y0+h)break;const int s=d->start[l],e=line_end(d,l);
  int bad=0;if(mode==EDIT)for(int k=0;k<msgs_n;++k)if(msgs[k].line==l+1&&!strcasecmp(msgs[k].file,leaf(path)))bad|=msgs[k].warning?1:2;
  if(bad)mk_box(g-6,y,w-16-g+6,CH,bad&2?0x3d2323:0x393220);else if(l==cl&&a==b)mk_box(g-6,y,w-16-g+6,CH,0x1f2c35);
  if(a<b&&a<=e&&b>s){int x1=column_of(d,a>s?a:s)-d->left,x2=b<=e?column_of(d,b)-d->left:column_of(d,e)-d->left+1;if(x1<0)x1=0;if(x2>most)x2=most;if(x2>x1)mk_box(g+x1*CW,y,(x2-x1)*CW,CH,0x31566b);}
  if(pa>=s&&pa<e){const int c=column_of(d,pa)-d->left;if(c>=0&&c<most)mk_box(g+c*CW,y,CW,CH,0x5a6b3a);}
  char num[12];const int k=snprintf(num,sizeof num,"%d",l+1);mk_mono(g-14-k*CW,y,num,k,bad&2?0xff8a75:bad?0xf3d283:l==cl?0xf3d283:0x5f7482);
  paint_line(l,y,g,most);
  if(l==cl){const int c=column_of(d,d->cur)-d->left;if(c>=0&&c<=most)mk_box(g+c*CW-1,y+1,2,CH-2,d->fixed?0x5f7482:MK_YELLOW);}}
 mk_box(w-16,y0,16,h,0x1b2832);{const int th=h*r/(total>r?total:r)<24?24:h*r/(total>r?total:r),last=d->lines-r+2;mk_box(w-14,y0+(last>0?(int)((long)(h-th)*(d->top<last?d->top:last)/last):0),12,th,0x5a7484);}}
static void keys(void){
 doc* d=D;const int c=mk_ctrl(),s=mk_shift(),k=mk_key();if(!k)return;const int l=line_of(d,d->cur);if(!info_bad||k>=32)info[0]=0;
 if(c)switch(k|32){
  case 'c':copy();return;case 'x':if(!d->fixed&&sel_len()){copy();put("",0,0);}return;case 'v':paste();return;case 'z':if(s)redo();else undo();return;case 'y':redo();return;
  case 'a':d->mark=0;d->cur=d->n;return;case 's':if(mode==EDIT){if(path[0])save();else to_files(SAVE);}return;case 'f':finding=1;{const int n=sel_len();if(n&&n<79&&!memchr(d->t+sel_from(),'\n',(size_t)n)){memcpy(find,d->t+sel_from(),(size_t)n);find[n]=0;}}mk_focus(find);return;
  case 'r':run();return;case 'n':then(A_NEW);return;case 'o':then(A_OPEN);return;default:break;}
 switch(k){
  case MK_LEFT:if(c){int p=d->cur;while(p>0&&!word_letter((unsigned char)d->t[p-1]))--p;while(p>0&&word_letter((unsigned char)d->t[p-1]))--p;go(p,s);}else if(sel_len()&&!s)go(sel_from(),0);else go(d->cur-1,s);break;
  case MK_RIGHT:if(c){int p=d->cur;while(p<d->n&&word_letter((unsigned char)d->t[p]))++p;while(p<d->n&&!word_letter((unsigned char)d->t[p]))++p;go(p,s);}else if(sel_len()&&!s)go(sel_from()+sel_len(),0);else go(d->cur+1,s);break;
  case MK_UP:case MK_DOWN:case MK_PAGEUP:case MK_PAGEDOWN:{const int want=d->want;int to=l+(k==MK_UP?-1:k==MK_DOWN?1:k==MK_PAGEUP?1-rows():rows()-1);if(k==MK_PAGEUP||k==MK_PAGEDOWN)d->top+=to-l;if(to<0)to=0;if(to>=d->lines)to=d->lines-1;go(at_column(d,to,want),s);d->want=want;break;}
  case MK_HOME:if(c)go(0,s);else{int p=d->start[l];while(p<line_end(d,l)&&(d->t[p]==' '||d->t[p]=='\t'))++p;go(d->cur==p?d->start[l]:p,s);}break;
  case MK_END:go(c?d->n:line_end(d,l),s);break;
  case MK_BACKSPACE:if(sel_len())put("",0,0);else if(d->cur){int n=1;const int f=d->start[l];int only=1;for(int i=f;i<d->cur;++i)if(d->t[i]!=' ')only=0;if(only&&d->cur-f>=4&&(d->cur-f)%4==0)n=4;change(d->cur-n,n,"",0,0);}break;
  case MK_DELETE:if(sel_len())put("",0,0);else if(d->cur<d->n)change(d->cur,1,"",0,0);break;
  case '\n':new_line();break;
  case '\t':if(d->fixed)break;if(s||(sel_len()&&memchr(d->t+sel_from(),'\n',(size_t)sel_len())))shift_lines(s);else{const int n=4-column_of(d,sel_from())%4;put("    ",n,0);}break;
  case MK_F5:run();break;case MK_F3:find_next(s);break;
  case MK_ESC:if(finding){finding=0;mk_focus(0);}else if(mode==HELP){mode=EDIT;D=&code_doc;}else d->mark=d->cur;break;
  default:if(k>=32&&k<127){
   if(k=='}'&&!sel_len()&&!d->fixed){int i=d->start[l];while(i<d->cur&&d->t[i]==' ')++i;const int in=d->cur-d->start[l];if(i==d->cur&&in>=4){change(d->cur-4,4,"}",1,0);break;}}      // back out by four
   const char t=(char)k;put(&t,1,1);}break;}}

void app_start(void){
 mk_window("Moki Code",940,640);set_text(&code_doc,empty,(int)strlen(empty));code_doc.cur=code_doc.mark=0;
 int n;const char* h=cc_file("moki.h",&n);set_text(&help_doc,h,n);help_doc.fixed=1;strcpy(info,"Press Run (F5) to see it. New has more examples, Help lists what a program can use.");}
void app_open(const char* p){strlcpy(file_wanted,p,sizeof file_wanted);then(A_FILE);}
int app_close(void){if(!code_doc.changed)return 1;then(A_CLOSE);return 0;}
static void save_now(void);
static void files_page(void){
 const int w=mk_width(),h=mk_height();mk_text(20,BAR+14,mode==OPEN?"Open a program (.C files)":"Save as");mk_color(MK_GRAY);mk_text(20,BAR+38,"%s",folder);mk_color(MK_LIGHT);
 const int bottom=mode==SAVE?96:58,r=mk_list(20,BAR+64,w-40,h-BAR-64-bottom-LINE_OF_INFO,entries_n,row,&chosen);const mk_file* e=chosen>=0?&entries[chosen]:0;int ok=0;const int y=h-LINE_OF_INFO-44;
 if(r==MK_CHANGED&&mode==SAVE&&e&&!e->folder)strlcpy(name,e->name,sizeof name);
 if(mode==SAVE){mk_text(20,y-36,"Name");if(mk_field(80,y-40,w-100,name,sizeof name)==MK_ENTER)ok=1;}
 if(mk_button(w-240,y,100,mode==OPEN?"Open":"Save"))ok=1;if(r==MK_ENTER)ok=1;
 if(mk_button(w-130,y,110,"Cancel")||mk_key()==MK_ESC){mode=EDIT;run_after_save=0;after=A_NONE;info[0]=0;return;}
 if(!ok)return;
 if(e&&e->folder&&(mode==OPEN||r==MK_ENTER)){char n[128];strlcpy(n,e->name,sizeof n);if(e->folder==2&&n[0]=='.')n[2]=0;into(n);return;}
 char p[512];
 if(mode==OPEN){if(!e)return;snprintf(p,sizeof p,"%s%s%s",folder,folder[strlen(folder)-1]=='\\'?"":"\\",e->name);load(p);return;}
 if(!name[0]){strcpy(info,"Type a name for the program.");info_bad=1;mk_focus(name);return;}
 if(!strchr(name,'.'))strlcat(name,".C",sizeof name);
 for(int i=0;i<entries_n;++i)if(!entries[i].folder&&!strcasecmp(entries[i].name,name)&&strcasecmp(name,path[0]?leaf(path):"")){char q[220];snprintf(q,sizeof q,"%s is there already. Write over it?",name);mk_ask(Q_OVER,q,"Write over","Keep it");return;}
 save_now();}
static void save_now(void){
 char old[512];strlcpy(old,path,sizeof old);snprintf(path,sizeof path,"%s%s%s",folder,folder[strlen(folder)-1]=='\\'?"":"\\",name);
 if(!save()){strlcpy(path,old,sizeof path);return;}
 mode=EDIT;mk_focus(0);if(run_after_save){run_after_save=0;run();}else if(after)then(after);}
void app_draw(void){
 const int w=mk_width(),h=mk_height();
 switch(mk_answer(Q_SAVE)){
  case 1:if(!path[0]){const int a=after;to_files(SAVE);after=a;}else if(save())then(after);break;
  case 2:code_doc.changed=0;then(after);break;case 3:after=A_NONE;break;default:break;}
 if(mk_answer(Q_OVER)==1)save_now();
 // the buttons
 mk_box(0,0,w,BAR,0x23303b);int x=10;
 if(mk_button(x,8,66,"New"))then(A_NEW);x+=72;if(mk_button(x,8,66,"Open"))then(A_OPEN);x+=72;
 if(mk_button(x,8,66,"Save")){if(path[0])save();else to_files(SAVE);}x+=72;if(mk_button(x,8,76,"Save as"))to_files(SAVE);x+=82;
 if(mk_button(x,8,66,"Undo")){mode=EDIT;D=&code_doc;undo();}x+=72;if(mk_button(x,8,66,"Find")){if(mode!=HELP){mode=EDIT;D=&code_doc;}finding=!finding;mk_focus(finding?find:0);}x+=72;
 if(mk_button(x,8,66,mode==HELP?"Back":"Help")){mode=mode==HELP?EDIT:HELP;D=mode==HELP?&help_doc:&code_doc;finding=0;info[0]=0;}
 mk_box(w-122,6,114,34,0x4f9f68);if(mk_button(w-120,8,110,"Run"))run();
 if(mode==OPEN||mode==SAVE){const int m=mode;files_page();(void)m;}
 else if(mode==NEW){
  int n=1;while(samples[n-1])++n;mk_text(20,BAR+14,"Start a new program from:");const int r=mk_list(20,BAR+44,w-40,n*26+4,n,sample_row,&sample);
  if(mk_button(20,BAR+n*26+62,110,"Start")||r==MK_ENTER)begin_new();if(mk_button(140,BAR+n*26+62,110,"Cancel")||mk_key()==MK_ESC)mode=EDIT;}
 else{
  if(finding){const int y=BAR+text_h();mk_box(0,y,w,40,0x23303b);mk_text(12,y+11,"Find");const int r=mk_field(56,y+6,w-56-230,find,sizeof find);if(r==MK_ENTER||mk_button(w-220,y+5,66,"Next"))find_next(0);if(mk_button(w-148,y+5,66,"Before"))find_next(1);if(mk_button(w-76,y+5,66,"Close")){finding=0;mk_focus(0);}}
  editor();keys();
  const int k=msgs_shown();if(k){                                         // what the compiler said
   const int y=h-LINE_OF_INFO-k*MSG_H-8;mk_box(0,y,w,k*MSG_H+8,0x23303b);mk_box(0,y,w,1,MK_LINE);
   if(msg_top>msgs_n-k)msg_top=msgs_n-k;if(msg_top<0)msg_top=0;
   for(int i=0;i<k;++i){const cc_message* m=&msgs[msg_top+i];const int my=y+4+i*MSG_H;
    if(mk_mouse_x()>=0&&mk_mouse_y()>=my&&mk_mouse_y()<my+MSG_H)mk_box(4,my,w-8,MSG_H,0x31424f);
    mk_circle(16,my+11,5,m->warning?MK_YELLOW:MK_RED);mk_color(MK_WHITE);const int mine=!strcasecmp(m->file,leaf(path));
    if(m->line)mk_text(30,my+3,mine?"Line %d: %s":"Line %d of %s: %s",m->line,mine?m->text:m->file,m->text);else mk_text(30,my+3,"%s",m->text);
    if(mk_pressed(0,my,w,MSG_H)&&m->line&&mine)go_line(m->line);}
   mk_color(MK_LIGHT);}}
 // the line at the bottom
 mk_box(0,h-LINE_OF_INFO,w,LINE_OF_INFO,0x1b2832);mk_size(MK_MEDIUM);mk_color(info_bad?0xffab99:MK_LIGHT);mk_text(10,h-LINE_OF_INFO+5,"%s",info[0]?info:mode==HELP?"What a program can use (moki.h). Esc or Back returns to your program.":path);
 if(mode==EDIT||mode==HELP){mk_color(MK_GRAY);mk_text_right(w-12,h-LINE_OF_INFO+5,"Line %d, column %d",line_of(D,D->cur)+1,column_of(D,D->cur)+1);}
 static int was=-1;if(was!=code_doc.changed){was=code_doc.changed;title();}}
