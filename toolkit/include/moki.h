// The MOKI 64 toolkit: everything a program with a window needs. toolkit/README.md explains it from the beginning.
//
//   #include "moki.h"
//   static int n;
//   void app_start(void){mk_window("Hello",360,200);}
//   void app_draw(void){
//     mk_text(20,20,"You pressed it %d times.",n);
//     if(mk_button(20,60,140,"Press me"))n++;
//   }
//
// app_draw says what is in the window. The toolkit calls it to paint, and also when a key or the mouse did something, so that mk_button can answer.
// So it may run many times a second: change things only when a button, a field or a list says that something happened.
// Places are in points from the top left corner of the inside of the window. Colors are 0xRRGGBB.
#pragma once
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif
// ---- what you write ----
void app_start(void);              // once, when the program is opened
void app_draw(void);               // what is in the window
void app_tick(int ms);             // if you have it: after mk_every, so many thousandths of a second later
int app_close(void);               // if you have it: the X was clicked. 1 = close, 0 = stay open (to ask something first, then mk_quit)

// ---- the window ----
void mk_window(const char* title,int w,int h);     // in app_start: name and inside size
void mk_title(const char* title);
int mk_width(void);int mk_height(void);            // the inside, as it is now
void mk_background(unsigned rgb);
void mk_quit(void);                                // close the window now
void mk_every(int ms);                             // app_tick every so often (from 20); 0 = stop

// ---- drawing ----
enum{MK_TINY,MK_SMALL,MK_MEDIUM,MK_NORMAL,MK_LARGE,MK_BIG,MK_HUGE,MK_GIANT};       // 8 10 11 12 14 18 24 36
enum{MK_WHITE=0xffffff,MK_LIGHT=0xe9eef2,MK_GRAY=0x9fb1bd,MK_DARK=0x16222c,MK_BLACK=0,MK_RED=0xe05a46,MK_GREEN=0x5fbf77,MK_YELLOW=0xf3d283,MK_BLUE=0x5fa8c8,MK_PANEL=0x2d3d49,MK_LINE=0x4b606d};
void mk_color(unsigned rgb);void mk_size(int size);void mk_bold(int on);           // for the texts after it; each app_draw begins with light, normal, not bold
void mk_text(int x,int y,const char* format,...) __attribute__((format(__printf__,3,4)));                       // y: the top of the line
void mk_text_right(int x,int y,const char* format,...) __attribute__((format(__printf__,3,4)));                 // ends at x
void mk_text_center(int x,int y,int w,const char* format,...) __attribute__((format(__printf__,4,5)));
int mk_text_width(const char* text);int mk_text_height(void);
void mk_mono(int x,int y,const char* text,int n,unsigned rgb);                    // letters of one width: each 10 wide, 20 high. n letters, -1: all
void mk_box(int x,int y,int w,int h,unsigned rgb);
void mk_frame(int x,int y,int w,int h,unsigned rgb);                              // only the edge
void mk_line(int x1,int y1,int x2,int y2,unsigned rgb);
void mk_circle(int x,int y,int r,unsigned rgb);                                   // filled, x,y the middle
void mk_picture(int x,int y,int w,int h,const unsigned* pixels);                  // 0xAARRGGBB each: AA 255 solid, 0 see-through; pixels must stay where they are

// ---- things to click and type in. They answer once, when something happens ----
int mk_button(int x,int y,int w,const char* text);                                // 1: it was pressed. 30 high
int mk_check(int x,int y,const char* text,int* on);                               // 1: it changed
enum{MK_CHANGED=1,MK_ENTER=2};
int mk_field(int x,int y,int w,char* text,int room);                              // one line of text; room = sizeof text. MK_CHANGED, MK_ENTER. 28 high
void mk_focus(char* text);                                                        // the cursor goes to this field
int mk_list(int x,int y,int w,int h,int count,const char*(*row)(int i),int* chosen);   // *chosen -1: none. What comes after a tab in a row stands at the right. MK_CHANGED, MK_ENTER (double-click or Enter)
void mk_ask(int id,const char* question,const char* yes,const char* no);          // a box over everything; no may be 0
void mk_ask3(int id,const char* question,const char* yes,const char* no,const char* other);
int mk_answer(int id);                                                            // once: 1 the first button, 2 the second, 3 the third; Esc is the last one; 0 not yet
void mk_say(const char* message);                                                 // only an OK button

// ---- the mouse and keys, for games and drawings ----
enum{MK_PAGEUP=12,MK_PAGEDOWN=13,MK_F2=18,MK_F3=19,MK_F5=17,MK_UP=1,MK_DOWN=2,MK_LEFT=3,MK_RIGHT=4,MK_HOME=5,MK_END=6,MK_DELETE=7,MK_ESC=27,MK_BACKSPACE=8,MK_RETURN='\n'};
int mk_key(void);                                                                 // the key that was pressed and that no field or list wanted, else 0
int mk_wheel(void);                                                               // the mouse wheel: how far, below 0 is up
int mk_ctrl(void);int mk_shift(void);
int mk_mouse_x(void);int mk_mouse_y(void);
int mk_pressed(int x,int y,int w,int h);                                          // 1: the mouse button went down here
int mk_held(void);                                                                // the button is down (it began in this window)

// ---- files. Names without a folder are in the person's own DOCUMENTS folder ----
long mk_load(const char* name,void* to,long room);                                // how many bytes; -1: there is none; -2: not enough room; -3: mk_error says why
int mk_save(const char* name,const void* from,long bytes);                        // 1: saved; 0: mk_error says why
const char* mk_error(void);
void mk_documents(char* to,int room);                                             // the full name of that folder
typedef struct{char name[128];int folder;long size;}mk_file;
int mk_files(const char* folder,mk_file* to,int room);                            // how many; -1: mk_error says why

// ---- time and the clipboard ----
long mk_ms(void);                                                                 // thousandths of a second since MOKI started
int mk_time(int* hour,int* minute,int* second);int mk_date(int* year,int* month,int* day);   // 0: the clock is not known
void mk_copy(const char* text);int mk_paste(char* to,int room);
void mk_log(const char* text);                                                    // to MOKI's log, for finding mistakes
#ifdef __cplusplus
}
#endif
