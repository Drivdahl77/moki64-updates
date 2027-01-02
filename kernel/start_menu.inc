extern "C" const uint8_t ruth_icon_16[];
// The start menu (0.18.0): the MOKI64 button at the left of the taskbar opens it.
// Every program is here, with its icon. Included by desktop.inc after settings.inc.
enum StartAction:uint8_t{SA_FILES,SA_TUEY,SA_BOOK,SA_CALC,SA_RUTH,SA_CONSOLE,SA_BROWSER,SA_LAN,SA_CONTROL,SA_SEPARATOR,SA_ABOUT,SA_EXIT,SA_RESTART,SA_SHUTDOWN,SA_PLAYER,SA_STUDIO,SA_SOLITAIRE,SA_LOGOUT,SA_PRINTQ,SA_HEARTS,SA_FLIGHT,SA_MINE,SA_CODE,SA_DELLWEB,SA_TASKS,SA_BLACKJACK,SA_BOWLING};   // (new ones go last: the numbers are saved in DESKTOP.TXT)
struct StartItem{const char* name;const char* hint;StartAction action;};
constexpr StartItem start_items[]={
 {"Files","Browse drives C: and B:",SA_FILES},{"Wordsmith","Word processor",SA_TUEY},{"Bookkeeper","Spreadsheet",SA_BOOK},{"Calculator","Basic and scientific",SA_CALC},{"Ruth","Your assistant (Ctrl+Space)",SA_RUTH},
 {"Console","Commands",SA_CONSOLE},{"Browser","Web pages (http://)",SA_BROWSER},{"Dell Browser","Firefox or Chrome, on the Dell",SA_DELLWEB},{"My Network","Printers and devices at home",SA_LAN},{"Print Queue","Jobs waiting to print",SA_PRINTQ},{"Player","Play WAV music",SA_PLAYER},{"Moki Studio","Record and mix music",SA_STUDIO},{"Solitaire","Card game",SA_SOLITAIRE},{"Hearts","Card game for four",SA_HEARTS},{"Blackjack","You, two others and the dealer",SA_BLACKJACK},{"Bowling","Alone, or with Earl and Rosie",SA_BOWLING},{"Moki Flight","Fly for a living",SA_FLIGHT},{"Moki Code","Write your own programs",SA_CODE},{"My Programs","Programs in C:\\PROGRAMS",SA_MINE},{"Control Panel","Clock, desktop, mouse",SA_CONTROL},
 {"Task Manager","What is running (Ctrl+Shift+Esc)",SA_TASKS},{"","",SA_SEPARATOR},{"About MOKI 64","",SA_ABOUT},{"Exit to Console","Full-screen console",SA_EXIT},
 {"Log Out","Switch to another person",SA_LOGOUT},{"Restart","Save and restart the computer",SA_RESTART},{"Shut Down","Save and power off",SA_SHUTDOWN}};
StartAction power_arm=SA_SEPARATOR;   // 0.47.0: the first click on Restart or Shut Down arms it; a second click does it
constexpr int start_count=sizeof start_items/sizeof start_items[0];
constexpr int start_w=300,start_head=46,start_row=33,start_sep=10;   // 33 (0.27.0, was 36): eleven rows fit a 640x480 screen
// 0.75.0: the rows are as tall as the screen allows, 33 at most; under 30 there is no room for the hint lines
constexpr int start_rows=[]{int n=0;for(const auto& it:start_items)n+=it.action!=SA_SEPARATOR;return n;}();
int start_row_now(){const int fit=(height-panel-start_head-start_sep-18)/start_rows;return fit>start_row?start_row:fit<14?14:fit;}
bool start_tight(){return start_row_now()<29;}
int start_item_y(int i){int y=start_head+6;for(int k=0;k<i;++k)y+=start_items[k].action==SA_SEPARATOR?start_sep:start_row_now();return y;}
TuRect start_rect(){const int h=start_item_y(start_count)+6;return {4,height-panel-h-2,start_w,h};}
// The item under the pointer, or -1.
int start_item_at(){
 const TuRect r=start_rect();if(!hit(r.x,r.y,r.w,r.h))return -1;
 for(int i=0;i<start_count;++i){if(start_items[i].action==SA_SEPARATOR)continue;const int y=r.y+start_item_y(i);if(pointer_y>=y&&pointer_y<y+start_row_now())return i;}
 return -1;
}
// 0.66.46: Solitaire has no picture file: a playing card with a red heart, drawn with boxes at 1x (Start menu) or 2x (desktop).
const uint8_t* taskman_icon();                                            // taskman.inc
void solitaire_art(int x,int y,int s){
 const uint32_t red=0xc0392b;
 box(x,y,16*s,22*s,0x8a97a1);box(x+s,y+s,14*s,20*s,0xffffff);
 box(x+3*s,y+6*s,4*s,2*s,red);box(x+9*s,y+6*s,4*s,2*s,red);box(x+3*s,y+8*s,10*s,2*s,red);box(x+4*s,y+10*s,8*s,2*s,red);box(x+6*s,y+12*s,4*s,2*s,red);box(x+7*s,y+14*s,2*s,2*s,red);
}
void hearts_art(int x,int y,int s){
 const uint32_t red=0xc0392b,edge=0x8f2a20;
 box(x+2*s,y+3*s,5*s,2*s,red);box(x+9*s,y+3*s,5*s,2*s,red);box(x+s,y+5*s,14*s,5*s,red);box(x+2*s,y+10*s,12*s,2*s,red);box(x+3*s,y+12*s,10*s,2*s,red);
 box(x+5*s,y+14*s,6*s,2*s,red);box(x+6*s,y+16*s,4*s,s,edge);box(x+7*s,y+17*s,2*s,s,edge);box(x+3*s,y+5*s,2*s,2*s,0xe8897e);
}
void blackjack_art(int x,int y,int s){                                     // 0.112.0: a card with a spade
 const uint32_t ink=0x1d2125;
 box(x,y,16*s,22*s,0x8a97a1);box(x+s,y+s,14*s,20*s,0xffffff);
 box(x+7*s,y+5*s,2*s,2*s,ink);box(x+6*s,y+7*s,4*s,2*s,ink);box(x+4*s,y+9*s,8*s,2*s,ink);box(x+3*s,y+11*s,10*s,3*s,ink);box(x+4*s,y+14*s,3*s,s,ink);box(x+9*s,y+14*s,3*s,s,ink);box(x+7*s,y+14*s,2*s,2*s,ink);box(x+6*s,y+16*s,4*s,s,ink);
}
void bowling_art(int x,int y,int s){                                       // 0.114.0: a pin and a ball
 const uint32_t white=0xf6f3ea,edge=0x8a97a1,red=0xd1362c,ball=0x2a66c8;
 box(x+4*s,y+s,4*s,s,edge);box(x+3*s,y+2*s,6*s,7*s,edge);box(x+2*s,y+9*s,8*s,2*s,edge);box(x+s,y+11*s,10*s,7*s,edge);box(x+2*s,y+18*s,8*s,3*s,edge);
 box(x+4*s,y+2*s,4*s,7*s,white);box(x+3*s,y+9*s,6*s,2*s,white);box(x+2*s,y+11*s,8*s,7*s,white);box(x+3*s,y+18*s,6*s,2*s,white);box(x+4*s,y+6*s,4*s,s,red);box(x+4*s,y+8*s,4*s,s,red);
 box(x+9*s,y+13*s,5*s,s,0x153a7a);box(x+8*s,y+14*s,7*s,6*s,ball);box(x+9*s,y+20*s,5*s,s,0x153a7a);box(x+7*s,y+15*s,s,4*s,0x153a7a);box(x+15*s,y+15*s,s,4*s,0x153a7a);box(x+10*s,y+15*s,s,s,0xffffff);box(x+12*s,y+15*s,s,s,0x0a1020);box(x+12*s,y+17*s,s,s,0x0a1020);
}
void flight_art(int x,int y,int s){
 const uint32_t body=0xe9eef2,dark=0x3d718a;
 box(x+7*s,y+2*s,2*s,17*s,body);box(x,y+8*s,16*s,3*s,body);box(x,y+10*s,16*s,s,dark);box(x+4*s,y+16*s,8*s,2*s,body);box(x+7*s,y+5*s,2*s,2*s,dark);box(x+5*s,y+s,6*s,s,0xf3d283);
}
void start_icon(StartAction a,int x,int y){
 switch(a){
  case SA_FILES:box(x+1,y+5,22,16,0xe0b858);box(x+2,y+2,10,5,0xf3d283);break;
  case SA_TUEY:tu_rgba(x+4,y+4,tuey_icon_16,16);break;
  case SA_BOOK:tu_rgba(x+4,y+4,book_icon_16,16);break;
  case SA_CALC:tu_rgba(x+4,y+4,calc_icon_16,16);break;
  case SA_PLAYER:tu_rgba(x+4,y+4,player_icon_16,16);break;
  case SA_STUDIO:tu_rgba(x+4,y+4,studio::icon_16,16);break;
  case SA_SOLITAIRE:solitaire_art(x+4,y+1,1);break;
  case SA_HEARTS:hearts_art(x+4,y+1,1);break;
  case SA_BLACKJACK:blackjack_art(x+4,y+1,1);break;
  case SA_BOWLING:bowling_art(x+4,y+1,1);break;
  case SA_FLIGHT:flight_art(x+4,y+1,1);break;
  case SA_RUTH:tu_rgba(x+4,y+4,ruth_icon_16,16);break;
  case SA_CODE:box(x+1,y+3,22,18,0x16222c);box(x+1,y+3,22,1,0x5fa8c8);for(int k=0;k<3;++k){box(x+7-k,y+8+k,2,1,0xf3d283);box(x+5+k,y+10+k,2,1,0xf3d283);box(x+15+k,y+8+k,2,1,0xf3d283);box(x+17-k,y+10+k,2,1,0xf3d283);box(x+12-k,y+7+3*k,1,3,0x5fbf77);}break;
  case SA_MINE:for(int k=0;k<4;++k){const int a=x+3+(k&1)*10,b=y+3+(k>>1)*10;box(a,b,8,8,k==0?0x5fbf77:k==1?0xf3d283:k==2?0x5fa8c8:0xe05a46);}break;
  case SA_CONTROL:tu_rgba(x+4,y+4,settings_icon_16,16);break;
  case SA_CONSOLE:box(x+1,y+3,22,18,0x101820);box(x+1,y+3,22,1,0x7d8b96);box(x+4,y+10,2,2,0x9fe3a6);box(x+6,y+12,2,2,0x9fe3a6);box(x+4,y+14,2,2,0x9fe3a6);box(x+10,y+15,7,2,0x9fe3a6);break;
  case SA_BROWSER:tu_rgba(x+4,y+4,web_icon_16,16);break;
  case SA_DELLWEB:box(x+1,y+3,22,15,0x7d8b96);box(x+3,y+5,18,11,0x101820);box(x+9,y+18,6,2,0x7d8b96);box(x+6,y+20,12,1,0x7d8b96);tu_rgba(x+4,y+2,web_icon_16,16);break;
  case SA_LAN:tu_rgba(x+4,y+4,lan_icon_16,16);break;
  case SA_TASKS:tu_rgba(x+4,y+4,taskman_icon(),16);break;
  case SA_PRINTQ:box(x+7,y+3,10,6,0xffffff);box(x+3,y+8,18,9,0xd5e6ee);box(x+6,y+14,12,7,0xffffff);box(x+6,y+14,12,1,0x7d8b96);box(x+17,y+10,2,2,0x6fd38c);break;
  case SA_ABOUT:box(x+3,y+3,18,18,0x3d718a);box(x+11,y+6,2,2,0xffffff);box(x+11,y+10,2,8,0xffffff);break;
  case SA_EXIT:box(x+3,y+4,12,16,0x7d8b96);box(x+5,y+6,8,12,0x23303b);box(x+12,y+11,9,2,0xf3d283);box(x+18,y+9,2,6,0xf3d283);break;
  case SA_LOGOUT:box(x+8,y+3,8,8,0xd5e6ee);box(x+4,y+13,16,8,0xd5e6ee);box(x+10,y+9,4,3,0xd5e6ee);break;
  case SA_RESTART:box(x+4,y+5,16,14,0x7d8b96);box(x+7,y+8,10,8,0x23303b);box(x+13,y+3,6,6,0xf3d283);break;
  case SA_SHUTDOWN:box(x+3,y+3,18,18,0xb04a3a);box(x+10,y+4,4,9,0xffffff);box(x+7,y+13,10,2,0xffffff);break;
  default:break;
 }
}
void start_drag_paint();
void paint_start_menu(){
 if(!menu){power_arm=SA_SEPARATOR;return;}
 const TuRect r=start_rect();
 box(r.x+4,r.y+4,r.w,r.h,0x101820);box(r.x,r.y,r.w,r.h,0x2d3d49);
 box(r.x,r.y,r.w,start_head,0x3d718a);
 tu_text(r.x+14,r.y+30,tuey::with_size(tuey::default_style|tuey::st_bold,4),"MOKI 64",0xffffff);
 clk::Civil c;if(local_now(c)){char d[64];copystr(d,clk::short_date(c).s,sizeof d);tu_label(r.x+r.w-12-int(jfs::length(d))*10,r.y+12,d,0xd5e6ee);}
 for(int i=0;i<start_count;++i){
  const StartItem& it=start_items[i];const int y=r.y+start_item_y(i);
  if(it.action==SA_SEPARATOR){box(r.x+12,y+start_sep/2,r.w-24,1,0x4b606d);continue;}
  if(i==menu_item)box(r.x+4,y,r.w-8,start_row_now()-2,0x426f87);
  start_icon(it.action,r.x+12,start_tight()?y+1:y+5);
  tu_label(r.x+48,start_tight()?y-3:y,it.name,0xffffff,(r.w-56)/10);
  if(start_tight()){if(power_arm==it.action&&(it.action==SA_RESTART||it.action==SA_SHUTDOWN||it.action==SA_LOGOUT))tu_text(r.x+r.w-190,y+4,tuey::with_size(tuey::default_style,1),"Click again to confirm",0xffb070,180);continue;}
  if(power_arm==it.action&&(it.action==SA_RESTART||it.action==SA_SHUTDOWN||it.action==SA_LOGOUT))tu_text(r.x+48,y+29,tuey::with_size(tuey::default_style,1),"Click again to confirm",0xffb070,r.w-56);
  else if(it.hint[0])tu_text(r.x+48,y+29,tuey::with_size(tuey::default_style,1),it.hint,i==menu_item?0xd5e6ee:0x9fb1bd,r.w-56);
 }
 start_drag_paint();
}
void desktop_power(bool restart);void desktop_logout();
void calc_launch_program();void pw_launch();void tuey_launch();void wordsmith_open(const char* path);void book_launch();void bookkeeper_open(const char* path);void lan_launch();void calc_launch();void ruth_launch();void player_launch();void studio_launch();
void start_launch(StartAction a);
void start_activate(int i){
 if(i<0||i>=start_count||start_items[i].action==SA_SEPARATOR)return;
 if(start_items[i].action==SA_RESTART||start_items[i].action==SA_SHUTDOWN||start_items[i].action==SA_LOGOUT){
  if(power_arm!=start_items[i].action){power_arm=start_items[i].action;dirty=true;return;}   // first click: ask again
  power_arm=SA_SEPARATOR;menu=false;dirty=true;
  if(start_items[i].action==SA_LOGOUT)desktop_logout();else desktop_power(start_items[i].action==SA_RESTART);return;
 }
 power_arm=SA_SEPARATOR;menu=false;dirty=true;
 start_launch(start_items[i].action);
}
void tm_launch();void rw_launch();bool code_open(const char* path);void my_programs();                                              // desktop.inc
void start_launch(StartAction a){
 switch(a){
  case SA_FILES:launch(0);break;case SA_BROWSER:web_launch();break;case SA_DELLWEB:rw_launch();break;case SA_TASKS:tm_launch();break;case SA_LAN:lan_launch();break;case SA_PRINTQ:pw_launch();break;case SA_CONSOLE:launch(2);break;
  case SA_ABOUT:launch(3);break;case SA_EXIT:launch(4);break;
  case SA_TUEY:wordsmith_open(nullptr);break;case SA_BOOK:bookkeeper_open(nullptr);break;case SA_CALC:calc_launch_program();break;case SA_PLAYER:player_launch();break;case SA_STUDIO:studio_launch();break;case SA_SOLITAIRE:solitaire_launch();break;case SA_HEARTS:hearts_launch();break;case SA_BLACKJACK:blackjack_launch();break;case SA_BOWLING:bowling_launch();break;case SA_FLIGHT:flight_launch();break;case SA_MINE:my_programs();break;case SA_CODE:code_open(nullptr);break;case SA_RUTH:ruth_launch();break;case SA_CONTROL:cp_launch(-1);break;
  default:break;
 }
}
void start_step(int dir){
 int i=menu_item;
 for(int k=0;k<start_count;++k){i=(i+dir+start_count)%start_count;if(start_items[i].action!=SA_SEPARATOR){menu_item=i;return;}}
}

// ---- 0.53.0: drag a program from the Start menu onto the desktop to leave a shortcut icon there ----
// Double-click opens it; drag it to move it; drag it onto the taskbar to remove it. The icons are
// kept in C:\SYSTEM\DESKTOP.TXT, one "NUMBER X Y" line each (the number is the StartAction).
// weak: the host tests do not carry these pictures (the kernel links them from arch/x86_64/logo.S)
extern "C" const uint8_t calc_icon_48[] __attribute__((weak)),web_icon_48[] __attribute__((weak)),lan_icon_48[] __attribute__((weak)),ruth_icon_48[] __attribute__((weak)),player_icon_48[] __attribute__((weak));
extern "C" const uint8_t tuey_icon_48[],book_icon_48[];   // 0.61.0: Wordsmith and Bookkeeper can be left on the desktop too
struct DeskIcon{uint8_t action;int x,y;};
constexpr int desk_max=12,desk_size=88;
DeskIcon desk_icons[desk_max];int desk_n=0,desk_sel=-1,desk_drag=-1,desk_dx=0,desk_dy=0;bool desk_moved=false;TuClick desk_click{};
#include "accounts_core.inc"
// desk_file lives in accounts_core.inc
int start_pending=-1,start_px=0,start_py=0;bool start_dragging=false;   // a press on a Start item waits for the release
bool desk_allowed(StartAction a){return a==SA_FILES||a==SA_TUEY||a==SA_BOOK||a==SA_CALC||a==SA_PLAYER||a==SA_RUTH||a==SA_CONSOLE||a==SA_BROWSER||a==SA_LAN||a==SA_CONTROL||a==SA_SOLITAIRE||a==SA_HEARTS||a==SA_BLACKJACK||a==SA_BOWLING||a==SA_FLIGHT||a==SA_DELLWEB;}
const char* desk_name(StartAction a){for(int i=0;i<start_count;++i)if(start_items[i].action==a)return start_items[i].name;return "";}
bool desk_save(){
 if(!filesystem.mounted)return false;
 char t[512];t[0]=0;
 for(int i=0;i<desk_n;++i){tu_cat_num(t,sizeof t,desk_icons[i].action);tu_cat(t,sizeof t," ");tu_cat_num(t,sizeof t,unsigned(desk_icons[i].x));tu_cat(t,sizeof t," ");tu_cat_num(t,sizeof t,unsigned(desk_icons[i].y));tu_cat(t,sizeof t,"\n");}
 return filesystem.store_text(desk_file,t,jfs::length(t));
}
void desk_clamp(DeskIcon& d){
 if(d.x>width-desk_size)d.x=width-desk_size;if(d.y>height-panel-desk_size)d.y=height-panel-desk_size;if(d.x<0)d.x=0;if(d.y<0)d.y=0;
}
void desk_load(){
 desk_n=0;desk_sel=-1;desk_drag=-1;
 if(!filesystem.mounted)return;
 const int id=filesystem.resolve(desk_file);
 if(id<0||filesystem.entries()[id].kind!=1||filesystem.entries()[id].size>=512)return;
 char t[513];const uint64_t n=filesystem.entries()[id].size;
 if(n&&!filesystem.read_at(unsigned(id),0,t,size_t(n)))return;
 t[n]=0;
 for(const char* p=t;*p&&desk_n<desk_max;){
  unsigned v[3]={0,0,0};int k=0;bool ok=true;
  while(*p&&*p!='\n'){
   if(*p==' '){++k;if(k>2)ok=false;}
   else if(*p>='0'&&*p<='9'&&k<3&&v[k]<100000)v[k]=v[k]*10+unsigned(*p-'0');
   else if(*p!='\r')ok=false;
   ++p;
  }
  if(*p)++p;
  if(ok&&k==2&&desk_allowed(StartAction(v[0]))){desk_icons[desk_n]={uint8_t(v[0]),int(v[1]),int(v[2])};desk_clamp(desk_icons[desk_n]);++desk_n;}
 }
}
void desk_add(StartAction a,int cx,int cy){
 if(!desk_allowed(a))return;
 for(int i=0;i<desk_n;++i)if(desk_icons[i].action==a)return;   // one shortcut per program
 if(desk_n>=desk_max)return;
 DeskIcon d{uint8_t(a),(cx-desk_size/2)&~7,(cy-desk_size/2)&~7};desk_clamp(d);
 desk_icons[desk_n++]=d;desk_sel=desk_n-1;desk_save();
}
void desk_remove(int i){
 if(i<0||i>=desk_n)return;
 for(int k=i;k+1<desk_n;++k)desk_icons[k]=desk_icons[k+1];
 --desk_n;desk_sel=-1;desk_save();
}
// A 48x48 picture for a program (the boxed ones are drawn at twice the Start menu's size).
void desk_picture(StartAction a,int x,int y){
 switch(a){
  case SA_CALC:if(calc_icon_48)tu_rgba(x,y,calc_icon_48,48);break;case SA_PLAYER:if(player_icon_48)tu_rgba(x,y,player_icon_48,48);break;case SA_BROWSER:if(web_icon_48)tu_rgba(x,y,web_icon_48,48);break;case SA_LAN:if(lan_icon_48)tu_rgba(x,y,lan_icon_48,48);break;
  case SA_CONTROL:tu_rgba(x,y,settings_icon_48,48);break;case SA_RUTH:if(ruth_icon_48)tu_rgba(x,y,ruth_icon_48,48);break;
  case SA_SOLITAIRE:solitaire_art(x+8,y+2,2);break;case SA_HEARTS:hearts_art(x+8,y+2,2);break;case SA_BLACKJACK:blackjack_art(x+8,y+2,2);break;case SA_BOWLING:bowling_art(x+8,y+2,2);break;case SA_FLIGHT:flight_art(x+8,y+2,2);break;
  case SA_DELLWEB:box(x+1,y+3,46,34,0x7d8b96);box(x+4,y+6,40,28,0x101820);box(x+19,y+37,10,5,0x7d8b96);box(x+12,y+42,24,3,0x7d8b96);tu_rgba(x+16,y+12,web_icon_16,16);break;
  case SA_TUEY:tu_rgba(x,y,tuey_icon_48,48);break;case SA_BOOK:tu_rgba(x,y,book_icon_48,48);break;
  case SA_FILES:box(x+2,y+10,44,32,0xe0b858);box(x+4,y+4,20,10,0xf3d283);break;
  case SA_CONSOLE:box(x+2,y+6,44,36,0x101820);box(x+2,y+6,44,2,0x7d8b96);box(x+8,y+20,4,4,0x9fe3a6);box(x+12,y+24,4,4,0x9fe3a6);box(x+8,y+28,4,4,0x9fe3a6);box(x+20,y+30,14,4,0x9fe3a6);break;
  default:break;
 }
}
void desk_paint(){
 const TuRect saved=tu_clip;tu_clip={0,0,width,height-panel};
 for(int i=0;i<desk_n;++i){
  const DeskIcon& d=desk_icons[i];
  if(i==desk_sel){
   for(int yy=d.y;yy<d.y+desk_size;++yy)for(int xx=d.x;xx<d.x+desk_size;++xx)tu_mix(xx,yy,0x3d8fd1,52);
   box(d.x+1,d.y,desk_size-2,1,0x7fb0d3);box(d.x+1,d.y+desk_size-1,desk_size-2,1,0x7fb0d3);box(d.x,d.y+1,1,desk_size-2,0x7fb0d3);box(d.x+desk_size-1,d.y+1,1,desk_size-2,0x7fb0d3);
  }
  desk_picture(StartAction(d.action),d.x+(desk_size-48)/2,d.y+8);
  const tuey::Style st=tuey::with_size(tuey::default_style|tuey::st_bold,2);
  const char* name=desk_name(StartAction(d.action));
  tu_text(d.x+(desk_size-tu_text_width(st,name))/2,d.y+74,st,name,i==desk_sel?0x0f3f5c:0x1b2733);
 }
 tu_clip=saved;
}
// A press on the empty desktop. Returns true when it was on one of the shortcut icons.
bool desk_press(){
 for(int i=desk_n;i-->0;){
  const DeskIcon& d=desk_icons[i];
  if(!hit(d.x,d.y,desk_size,desk_size))continue;
  desk_sel=i;dirty=true;
  if(tu_click_count(desk_click,100+i)>=2){desk_click.count=0;start_launch(StartAction(d.action));return true;}
  desk_drag=i;desk_dx=pointer_x-d.x;desk_dy=pointer_y-d.y;desk_moved=false;
  return true;
 }
 desk_click.count=0;
 if(desk_sel>=0){desk_sel=-1;dirty=true;}
 return false;
}
// While an icon is held: follow the pointer; let go over the taskbar to remove it.
void desk_drag_step(bool held){
 if(desk_drag<0||desk_drag>=desk_n){desk_drag=-1;return;}
 DeskIcon& d=desk_icons[desk_drag];
 if(held){
  const int nx=pointer_x-desk_dx,ny=pointer_y-desk_dy;
  if(!desk_moved&&(nx-d.x>6||d.x-nx>6||ny-d.y>6||d.y-ny>6))desk_moved=true;
  if(desk_moved){d.x=nx;d.y=ny;if(pointer_y<height-panel)desk_clamp(d);else{if(d.x<0)d.x=0;if(d.x>width-desk_size)d.x=width-desk_size;}}
  dirty=true;return;
 }
 const int i=desk_drag;desk_drag=-1;dirty=true;
 if(!desk_moved)return;
 if(pointer_y>=height-panel){desk_remove(i);return;}
 d.x&=~7;d.y&=~7;desk_clamp(d);desk_save();
}
// The Start menu: a press on an item waits for the release; a drag onto the desktop leaves an icon.
void start_press(int i){start_pending=i;start_px=pointer_x;start_py=pointer_y;start_dragging=false;}
bool start_release_step(bool held){
 if(start_pending<0)return false;
 if(held){
  const int dx=pointer_x-start_px,dy=pointer_y-start_py;
  if(!start_dragging&&(dx>8||dx<-8||dy>8||dy<-8)&&desk_allowed(start_items[start_pending].action))start_dragging=true;
  dirty=true;return true;
 }
 const int i=start_pending;start_pending=-1;dirty=true;
 if(start_dragging){
  start_dragging=false;
  const TuRect r=start_rect();
  if(pointer_y<height-panel&&!hit(r.x,r.y,r.w,r.h)){desk_add(start_items[i].action,pointer_x,pointer_y);menu=false;power_arm=SA_SEPARATOR;}
  return true;
 }
 start_activate(i);return true;
}
// The picture that follows the pointer while a Start item is dragged.
void start_drag_paint(){
 if(!start_dragging||start_pending<0)return;
 desk_picture(start_items[start_pending].action,pointer_x-24,pointer_y-24);
}
