// The smallest program with a window. Build: toolkit/build-app.sh HELLO toolkit/examples/hello.c
#include "moki.h"
static int presses;
void app_start(void){mk_window("Hello",360,170);}
void app_draw(void){
 mk_text(20,20,"Hello, Joe!");
 mk_text(20,46,presses==1?"You pressed it once.":"You pressed it %d times.",presses);
 if(mk_button(20,90,140,"Press me"))presses++;
 if(mk_button(180,90,140,"Close"))mk_quit();
}
