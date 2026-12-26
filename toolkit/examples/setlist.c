// Set List: the songs for a show, how long each is, and the total. Saved as DOCUMENTS\SETLIST.TXT, one song a line: "4:05 Name of the song".
// Build: toolkit/build-app.sh SETLIST toolkit/examples/setlist.c
#include "moki.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MOST 200
#define FILE_NAME "SETLIST.TXT"
enum{ASK_DELETE=1,ASK_CLOSE};
struct song{char name[80];int seconds;};
static struct song songs[MOST];
static int count,chosen=-1,changed;
static char name[80],length[12];

static const char* clock_text(int s){                       // 245 -> 4:05, 3700 -> 1:01:40
 static char t[4][16];static int n;char* r=t[n++&3];
 if(s>=3600)snprintf(r,16,"%d:%02d:%02d",s/3600,s/60%60,s%60);else snprintf(r,16,"%d:%02d",s/60,s%60);
 return r;
}
static int read_length(const char* t){                      // "4:05" or "4" (minutes); -1: not a length
 char* end;long m=strtol(t,&end,10),s=0;
 if(end==t||m<0||m>600)return -1;
 if(*end==':'){const char* from=end+1;s=strtol(from,&end,10);if(end!=from+2||s<0||s>59)return -1;}
 return *end==0||*end==' '?(int)(m*60+s):-1;
}
static void load(void){
 FILE* f=fopen(FILE_NAME,"r");char line[120];
 if(!f)return;
 while(count<MOST&&fgets(line,sizeof line,f)){
  line[strcspn(line,"\r\n")]=0;
  char* gap=strchr(line,' ');int s=read_length(line);
  if(!gap||s<0||!gap[1])continue;
  strlcpy(songs[count].name,gap+1,sizeof songs[count].name);songs[count++].seconds=s;
 }
 fclose(f);if(count)chosen=0;
}
static int save(void){
 FILE* f=fopen(FILE_NAME,"w");
 if(f)for(int i=0;i<count;++i)fprintf(f,"%s %s\n",clock_text(songs[i].seconds),songs[i].name);
 if(!f||fclose(f)){char t[300];snprintf(t,sizeof t,"The list was not saved. %s",mk_error());mk_say(t);return 0;}
 changed=0;return 1;
}
static void add(void){
 const int s=read_length(length);
 if(!name[0]){mk_say("Type the name of the song first.");mk_focus(name);return;}
 if(s<0){mk_say("Type how long the song is, like 4:05.");mk_focus(length);return;}
 if(count==MOST){mk_say("The list is full.");return;}
 strlcpy(songs[count].name,name,sizeof name);songs[count].seconds=s;chosen=count++;
 name[0]=length[0]=0;changed=1;mk_focus(name);
}
static void move(int by){
 const int to=chosen+by;if(chosen<0||to<0||to>=count)return;
 const struct song s=songs[chosen];songs[chosen]=songs[to];songs[to]=s;chosen=to;changed=1;
}
static const char* row(int i){
 static char t[120];int until=0;for(int k=0;k<=i;++k)until+=songs[k].seconds;
 snprintf(t,sizeof t,"%2d.  %s\t%s   (%s)",i+1,songs[i].name,clock_text(songs[i].seconds),clock_text(until));return t;
}
void app_start(void){mk_window("Set List",620,480);load();mk_focus(name);}
int app_close(void){if(!changed)return 1;mk_ask(ASK_CLOSE,"Save the changes to the set list?","Save","Don't save");return 0;}
void app_draw(void){
 const int w=mk_width(),h=mk_height();int total=0;for(int i=0;i<count;++i)total+=songs[i].seconds;
 mk_size(MK_BIG);mk_bold(1);mk_text(20,14,"Set List");mk_size(MK_LARGE);mk_bold(0);
 mk_text_right(w-20,20,"%d song%s, %s",count,count==1?"":"s",clock_text(total));

 mk_list(20,56,w-40,h-56-132,count,row,&chosen);
 int y=h-120;
 mk_size(MK_SMALL);mk_color(MK_GRAY);mk_text(20,y-1,"Song");mk_text(w-210,y-1,"Length");y+=16;
 int enter=mk_field(20,y,w-240,name,sizeof name)==MK_ENTER;
 enter|=mk_field(w-210,y,80,length,sizeof length)==MK_ENTER;
 if(mk_button(w-120,y-1,100,"Add")||enter)add();
 y=h-46;
 if(mk_button(20,y,80,"Up"))move(-1);
 if(mk_button(110,y,80,"Down"))move(1);
 if(mk_button(200,y,90,"Remove")&&chosen>=0){char t[160];snprintf(t,sizeof t,"Take \"%s\" off the list?",songs[chosen].name);mk_ask(ASK_DELETE,t,"Remove","Keep");}
 if(mk_button(w-120,y,100,changed?"Save *":"Save"))save();

 if(mk_answer(ASK_DELETE)==1&&chosen>=0){memmove(songs+chosen,songs+chosen+1,(size_t)(--count-chosen)*sizeof songs[0]);changed=1;}
 switch(mk_answer(ASK_CLOSE)){case 1:if(save())mk_quit();break;case 2:mk_quit();break;}
}
