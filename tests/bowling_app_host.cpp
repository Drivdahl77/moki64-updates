// Plays the Bowling program (apps/user/bowling_app.cpp) by clicking and typing, in windows of many sizes, and watches that nothing is drawn outside its window.
#define HOST_SHIM 1
#include "../apps/user/bowling_app.cpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
Mail host_mail;static int W=820,H=680,fails=0;static long checks=0,drawn=0,noises=0;static std::string file,last_out;static bool painting=false,broken=false;static int held=0;static u64 engine=0;
static void out(const char* what,int x,int y,int w,int h){last_out=std::string(what)+" "+std::to_string(x)+","+std::to_string(y)+" "+std::to_string(w)+"x"+std::to_string(h);}
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64){
 if(n==SYS_BOX){++drawn;int x=int(a),y=int(b),w=int(c),h=int(d);if(!painting||x<0||y<31||x+w>W||y+h>H)out("box",x,y,w,h);return 0;}
 if(n==SYS_TEXT||n==SYS_TEXTW){UText* t=(UText*)a;int w=int(strlen(t->text))*(t->size>=4?16:t->size==3?13:9);if(t->maxw>0&&w>t->maxw)w=t->maxw;if(n==SYS_TEXT&&(!painting||t->x<0||t->x+w>W||t->y>H||t->y<40))out(t->text,t->x,t->y,w,0);return unsigned(w);}
 if(n==SYS_BLIT){UBlit* q=(UBlit*)a;if(!painting||q->x<0||q->y<31||q->x+q->w>W||q->y+q->h>H)out("picture",q->x,q->y,q->w,q->h);return 0;}
 if(n==SYS_METRICS)return a>=3?(19ul<<16)|6:(14ul<<16)|4;
 if(n==SYS_TICKS)return u64(rand())*977;
 if(n==SYS_KEY_DOWN)return (a==0xcb&&held<0)||(a==0xcd&&held>0);
 if(n==SYS_ENGINE){++noises;engine=a|b|c;return 1;}
 if(n==SYS_SCORE_GET){if(file.size()>b)return 0;memcpy((void*)a,file.data(),file.size());return file.size();}
 if(n==SYS_SCORE_PUT){if(broken||b>256)return ~0ul;file.assign((const char*)a,b);return 0;}
 return ~0ul;}
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line %d: %s   (%dx%d, state %d) %s\n",__LINE__,#x,W,H,int(st),last_out.c_str());if(++fails>12)std::exit(1);}}while(0)
static u64 ev(u64 t,u64 a=0,u64 b=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;app_event();return host_mail.ret;}
static void show(){painting=true;last_out.clear();ev(PE_PAINT,u64(W),u64(H));painting=false;CHECK(last_out.empty());last_out.clear();}
static void click(int i){const Spot s=spot[i];CHECK(s.on);ev(PE_DOWN,u64(s.x+s.w/2),u64(s.y+s.h/2));show();ev(PE_UP,u64(s.x+s.w/2),u64(s.y+s.h/2));show();}
static void hit(char c){ev(PE_KEY,u64(c));show();}
static void run(int n,bool look=false){while(n--)if(ev(PE_TICK,33)&&look)show();}
static void reopen(){started=false;for(auto& s:sheet)s=bowl::Sheet{};cur=mode=curve=stand_x=0;mask=1023;best=games=points=strikes=0;easy=false;sound=true;lane=bowl::Lane{};st=S_MENU;run(1);show();}
static void to_turn(){for(int n=0;st!=S_STAND&&st!=S_OVER;++n){CHECK(n<20000);if(st==S_THINK)hit(' ');run(1);}show();}
int main(int argc,char** argv){const int many=argc>1?atoi(argv[1]):9,bad=argc>1?2000:20000;
 show();CHECK(st==S_MENU);run(200);for(int k=0;k<5;++k)CHECK(ev(PE_TICK,33)==0);                                                         // nothing happens: no new picture
 click(B_ALONE);CHECK(st==S_STAND&&seats()==1);held=1;run(10);held=0;CHECK(stand_x>100);held=-1;run(200);held=0;CHECK(stand_x==-440);run(60);show();for(int k=0;k<5;++k)CHECK(ev(PE_TICK,33)==0);
 {const int y=view_y+vh/2;ev(PE_DOWN,300,u64(y));ev(PE_MOVE,420,u64(y));CHECK(stand_x>-440&&st==S_STAND);ev(PE_UP,420,u64(y));CHECK(st==S_STAND);}                                                 // dragged, not clicked
 click(B_CURVE);CHECK(curve==-2);hit('3');CHECK(curve==0);click(B_GO);CHECK(st==S_AIM);run(20,true);CHECK(aim);hit(27);CHECK(st==S_STAND);
 {const int y=view_y+vh/2;ev(PE_DOWN,300,u64(y));ev(PE_UP,300,u64(y));CHECK(st==S_AIM);}hit(' ');CHECK(st==S_POWER);run(17);click(B_GO);CHECK(st==S_ROLL);run(400,true);CHECK(sheet[0].n==1&&noises>0&&!engine);
 // whole games, every picture of some looked at, closed and opened again in the middle
 const int sizes[][2]={{820,680},{640,420},{1900,1000},{500,700},{1100,560},{820,600},{1366,690},{480,360},{2600,1500}};int back=0;
 srand(5);for(int g=0;g<many;++g){
  const auto& z=sizes[g%9];W=z[0];H=z[1];show();easy=g%4==3;to_menu();show();click(B_ALONE+g%3);CHECK(seats()==g%3+1);const long was=games;
  for(int n=0;st!=S_OVER;++n){CHECK(n<60);
   to_turn();if(st==S_OVER)break;
   CHECK(cur==0);int up=0;for(int k=0;k<10;++k)up+=mask>>k&1;CHECK(up==sheet[0].standing()&&lane.count()==up);
   if(n%5==2){bowl::Sheet s[3];for(int p=0;p<3;++p)s[p]=sheet[p];const unsigned m=mask;const long b=best,q=games;reopen();++back;CHECK(st==S_STAND&&mask==m&&best==b&&games==q);for(int p=0;p<seats();++p){CHECK(sheet[p].n==s[p].n);for(int k=0;k<s[p].n;++k)CHECK(sheet[p].r[k]==s[p].r[k]);}}
   stand_x=rand()%300-150;hit(char('1'+rand()%5));hit(' ');run(3+rand()%60,n==0);if(easy)aim=rand()%60-30;hit(' ');if(!easy){CHECK(st==S_POWER);run(rand()%50);hit(' ');}
   CHECK(st==S_ROLL);const int balls=sheet[0].n;for(int k=0;st==S_ROLL;++k){CHECK(k<500);if(ev(PE_TICK,33)&&(g<9||n==0)&&k%(n?9:3)==0)show();}CHECK(sheet[0].n==balls+1);show();
   if(g<2)run(80,true);}
  CHECK(games==was+1&&sheet[0].over());for(int p=0;p<seats();++p)CHECK(sheet[p].over()&&sheet[p].total(9)>=0);show();CHECK(best>=sheet[0].now());run(100);CHECK(!engine);
  const long b=best;reopen();CHECK(st==S_MENU&&best==b&&games==was+1);}
 // closed while the ball still rolls: that ball is not counted; closed right after it: it is
 W=820;H=680;show();click(B_BOTH);to_turn();hit(' ');hit(' ');hit(' ');run(10);{const int n=sheet[0].n;reopen();CHECK(st==S_STAND&&sheet[0].n==n);}
 hit(' ');hit(' ');hit(' ');while(st==S_ROLL)run(1);CHECK(sheet[0].n==1);{const bool next=sheet[0].frame()==1;reopen();CHECK(sheet[0].n==1&&(cur==1)==next);}
 // files that make no sense
 for(const char* f:{"","1","1 2 3","hello","1 999 1 1 1 1 0 1 0 1023 2 500 1 R","1 100 1 100 1 2 0 1 0 1023 2 500 1 R99,,,","1 100 1 100 1 2 0 1 0 1023 2 500 1 R::","1 100 1 100 1 0 0 1 2 1023 2 500 1 R,","1 100 1 100 1 0 0 1 0 7 2 500 1 R,","1 1 1 1 1 0 0 1 0 1023 2 99999999999999999999 1 R,"}){file=f;reopen();CHECK(st==S_MENU);}
 {const std::string good="1 100 1 100 1 2 0 1 1 1023 2 500 1 R72,,,\n";for(int k=0;k<bad;++k){std::string t=good;for(int q=rand()%3+1;q--;)t[size_t(rand())%t.size()]=char(32+rand()%96);file=t;started=false;st=S_MENU;cur=0;ev(PE_TICK,33);CHECK(cur<seats()&&lane.count()==sheet[cur].standing()+(st==S_MENU?lane.count()-sheet[cur].standing():0));}}
 file.clear();reopen();broken=true;click(B_ALONE);hit(' ');hit(' ');hit(' ');while(st==S_ROLL)run(1);CHECK(sheet[0].n==1);broken=false;            // a full drive does not stop the game
 std::printf("%s Bowling program: %ld checks, %ld boxes, %d times closed and opened\n",fails?"FAILED":"PASS",checks,drawn,back);return fails!=0;}
