// Buttons that press in (0.27.0). Every dialog button drawn with button() or tu_button() sinks
// in while the mouse button is held on it and acts when it is let go on it, like the title-bar
// buttons and New Folder's buttons. Slide off before letting go to change your mind.
//
// How: each paint lists the buttons it draws (and in which window). A press on one of them is
// held back; when the mouse button is let go on the same button, desktop.inc replays the press
// and the release, so the dialog's own click code runs exactly as before.
struct PressRect{int x,y,w,h,window;};
PressRect press_drawn[256];unsigned press_drawn_n=0;   // buttons drawn by the last paint
PressRect press_held{0,0,0,0,0};bool press_active=false,press_replaying=false;
int press_window=-1;                                   // the window being painted (-1: the taskbar)
void press_frame(){press_drawn_n=0;}
bool press_inside(const PressRect& r){return pointer_x>=r.x&&pointer_y>=r.y&&pointer_x<r.x+r.w&&pointer_y<r.y+r.h;}
// A button drawer calls this: it remembers the button and says whether to draw it pressed in.
bool press_button(int x,int y,int w,int h){
 if(press_drawn_n<256)press_drawn[press_drawn_n++]={x,y,w,h,press_window};
 return press_active&&press_held.x==x&&press_held.y==y&&press_held.w==w&&press_held.h==h&&press_inside(press_held);
}
// The pressed-in look, shared by every dialog button: a dark rim, the face moved down and right.
void press_face(int x,int y,int w,int h){
 box(x,y,w,h,0x0e171e);                       // the shadow along the top and left
 box(x+3,y+3,w-4,h-4,0x1f2c37);               // the face, sunk and darker
 box(x+1,y+h-1,w-1,1,0x6a8396);box(x+w-1,y+1,1,h-1,0x6a8396);   // light catching the lower edges
}
