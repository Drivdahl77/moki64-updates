// For programs that have main() and no window of their own: a window that shows what they print (0.95.0). Moki Code adds this by itself.
#include <moki.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int main();
#define LINES 4000
#define WIDE 240
static char (*line)[WIDE+1];static int last,column,top=-1,done,result;                     // top -1: the end is in view
static void print(const char* t){
 if(!line)return;
 for(;*t;++t){
  if(*t=='\n'||column==WIDE){
   if(last==LINES-1){memmove(line,line+LINES/4,(size_t)(LINES-LINES/4)*sizeof line[0]);last-=LINES/4;memset(line+last+1,0,(size_t)(LINES-1-last)*sizeof line[0]);}
   ++last;column=0;if(*t=='\n')continue;}
  if(*t=='\r'){column=0;continue;}
  if(*t=='\t'){do print(" ");while(column%8&&column<WIDE);continue;}
  line[last][column++]=(unsigned char)*t<32?' ':*t;}}
void app_start(void){mk_window("Program",740,540);line=calloc(LINES,sizeof line[0]);mk_printer=print;mk_every(20);}
void app_tick(int ms){(void)ms;if(!done){done=1;result=main();done=2;}mk_every(0);}
void app_draw(void){
 const int rows=(mk_height()-44)/20,most=last+1>rows?last+1-rows:0;int from=top<0?most:top;const int k=mk_key(),by=mk_wheel();
 if(k==MK_UP)--from;else if(k==MK_DOWN)++from;else if(k==MK_PAGEUP)from-=rows-1;else if(k==MK_PAGEDOWN)from+=rows-1;else if(k==MK_HOME)from=0;else if(k==MK_END)from=most;
 from+=by*3;if(from<0)from=0;if(k||by)top=from>=most?-1:from;if(from>most)from=most;
 mk_box(0,0,mk_width(),mk_height()-32,0x101a21);
 for(int i=0;i<rows&&line&&from+i<=last;++i)mk_mono(8,6+i*20,line[from+i],-1,MK_LIGHT);
 mk_size(MK_SMALL);mk_color(MK_GRAY);if(done==2)mk_text(10,mk_height()-24,"The program is finished. main returned %d.",result);
 if(most)mk_text_right(mk_width()-10,mk_height()-24,"Line %d of %d. Wheel or arrow keys to look around.",from+1,last+1);
}
