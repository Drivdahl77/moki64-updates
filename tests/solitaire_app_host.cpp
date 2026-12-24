// Host test of the Solitaire program: boxes are drawn into a picture, text as grey blocks.
#define HOST_SHIM 1
#include "../apps/user/solitaire_app.cpp"
#include <cstdio>
#include <vector>
#include <cstring>
Mail host_mail;
#ifndef SHOT_W
#define SHOT_W 820
#define SHOT_H 680
#endif
static std::vector<unsigned> pic;static const int PW=SHOT_W,PH=SHOT_H;static long boxes=0,blits=0;static bool blit_refuse=false;static bool bad=false;
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 if(n==SYS_BOX){int x=int(a),y=int(b),w=int(c),h=int(d);++boxes;if(x<-4||y<0||x+w>PW+4||y+h>PH+4)bad=true;
  for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)if(i>=0&&j>=0&&i<PW&&j<PH)pic[size_t(j)*PW+size_t(i)]=unsigned(e);
  return 0;}
 if(n==SYS_TEXT){UText* t=(UText*)a;int len=int(strlen(t->text));for(int j=t->y-10;j<t->y;++j)for(int i=t->x;i<t->x+len*8;++i)if(i>=0&&j>=0&&i<PW&&j<PH)pic[size_t(j)*PW+size_t(i)]=t->color;return unsigned(len*8);}
 if(n==SYS_TEXTW){UText* t=(UText*)a;return unsigned(strlen(t->text)*8);}
 if(n==SYS_BLIT){UBlit* b=(UBlit*)a;++blits;const unsigned* s=(const unsigned*)b->pixels;if(b->x<-4||b->y<0||b->x+b->w>PW+4||b->y+b->h>PH+4)bad=true;
  for(int j=0;j<b->h;++j)for(int i=0;i<b->w;++i){const unsigned p=s[size_t(j)*b->stride+size_t(i)];const int X=b->x+i,Y=b->y+j;if((p>>24)==255&&X>=0&&Y>=0&&X<PW&&Y<PH)pic[size_t(Y)*PW+size_t(X)]=p&0xffffff;}
  return blit_refuse?~0ul:0;}
 if(n==SYS_METRICS)return (14ul<<16)|4;
 if(n==SYS_TICKS)return 12345;
 return 0;
}
static void ev(u64 t,u64 a=0,u64 b=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;app_event();}
static void shot(const char* name){FILE* f=fopen(name,"wb");fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(unsigned p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
int main(){
 pic.assign(size_t(PW)*PH,0);
 ev(PE_PAINT,PW,PH);CHECK(!bad);CHECK(boxes>100);shot("build/sol1.ppm");
 CHECK(g.stock_n==24&&g.waste_n==0);
 ev(PE_CLICK,col_x(0)+10,TOPY+10);CHECK(g.stock_n==23&&g.waste_n==1);
 ev(PE_KEY,'d');CHECK(g.waste_n==2);
 ev(PE_KEY,'u');CHECK(g.waste_n==1);ev(PE_KEY,'u');CHECK(g.waste_n==0&&g.stock_n==24);
 ev(PE_KEY,'h');CHECK(hint_on&&hint_n>=1);ev(PE_PAINT,PW,PH);CHECK(!bad);
 ev(PE_KEY,'t');CHECK(g.draw_n==3);ev(PE_KEY,'d');CHECK(g.waste_n==3&&g.shown==3);ev(PE_PAINT,PW,PH);shot("build/sol4.ppm");ev(PE_KEY,'t');
 for(int b=0;b<6;++b){ev(PE_KEY,'b');pic.assign(size_t(PW)*PH,0);ev(PE_PAINT,PW,PH);if(b==2)shot("build/sol5.ppm");}
 CHECK(!bad);
 // pick up a column card and put it back
 ev(PE_CLICK,col_x(3)+10,ROWY+card_y(3,3)-ROWY+10);CHECK(sel_kind==2&&sel_col==3);
 ev(PE_CLICK,col_x(3)+10,card_y(3,3)+10);CHECK(sel_kind==0);
 // face-down cards cannot be picked up
 ev(PE_CLICK,col_x(3)+10,card_y(3,0)+3);CHECK(sel_kind==0);
 // 0.66.8: take a card back down from its pile (a made-up position; the next deal clears it)
 {ev(PE_KEY,'n');
  for(int s=0;s<4;++s)g.found[s]=0;
  g.found[0]=3;               // ace, two, three of spades are up
  g.col_n[0]=1;g.col[0][0]=13+3;g.up[0][0]=true;              // four of hearts, face up, alone in column 0
  g.col_n[1]=0;g.stock_n=0;g.waste_n=0;g.score=30;ev(PE_PAINT,PW,PH);CHECK(!bad);
  // by dragging: down on the pile, over column 0, up
  ev(PE_DOWN,col_x(3)+10,TOPY+10);CHECK(sel_kind==3&&sel_col==0);
  ev(PE_MOVE,col_x(3)-30,TOPY+60);ev(PE_MOVE,col_x(0)+10,card_y(0,0)+30);CHECK(dragging);
  ev(PE_PAINT,PW,PH);CHECK(!bad);shot("build/sol6.ppm");
  ev(PE_UP,col_x(0)+10,card_y(0,0)+30);
  CHECK(!dragging&&g.found[0]==2&&g.col_n[0]==2&&g.col[0][1]==2&&g.score==20&&sel_kind==0);
  // by clicking: pick the pile (now the two of spades), then a column that does not fit: it stays where it is
  ev(PE_CLICK,col_x(3)+10,TOPY+10);CHECK(sel_kind==3);
  ev(PE_CLICK,col_x(3)+10,TOPY+10);CHECK(sel_kind==0&&g.found[0]==2);   // click again: let go (it is not sent anywhere)
  ev(PE_CLICK,col_x(3)+10,TOPY+10);ev(PE_CLICK,col_x(2)+10,ROWY+10);CHECK(g.found[0]==2);   // column 2 is empty; only a king fits
  ev(PE_KEY,'u');CHECK(g.found[0]==3&&g.col_n[0]==1);          // undo puts it back on the pile
  // dropping a pile card where it does not fit sends it flying back
  ev(PE_DOWN,col_x(3)+10,TOPY+10);ev(PE_MOVE,col_x(3)+10,TOPY+80);ev(PE_MOVE,col_x(5)+10,TOPY+90);ev(PE_UP,col_x(5)+10,TOPY+90);
  CHECK(g.found[0]==3&&sel_kind==0&&!dragging);
 }
 // dragging: follow each hint with the mouse and check that the game really moved
 {int drags=0;
  for(int seed=1;seed<=60;++seed){
   seed_counter=unsigned(seed);ev(PE_KEY,'n');ev(PE_PAINT,PW,PH);
   for(int turn=0;turn<40;++turn){
    sol::Hint h[32];const int n=sol::find_hints(g,h,32);int pick_i=-1;
    for(int i=0;i<n;++i)if(h[i].kind==sol::H_COL_COL||h[i].kind==sol::H_WASTE_COL||h[i].kind==sol::H_COL_FOUND||h[i].kind==sol::H_WASTE_FOUND){pick_i=i;break;}
    if(pick_i<0){if(!sol::draw(g))break;continue;}
    const sol::Hint& k=h[pick_i];const unsigned before=g.moves;
    int sx,sy,tx,ty;
    if(k.src<0){sx=col_x(1)+waste_top_x()-col_x(1)+10;sy=TOPY+10;}else{sx=col_x(k.src)+10;sy=card_y(k.src,k.idx)+10;}
    if(k.kind==sol::H_COL_FOUND||k.kind==sol::H_WASTE_FOUND){tx=col_x(3+k.dst)+10;ty=TOPY+10;}
    else{tx=col_x(k.dst)+10;ty=g.col_n[k.dst]?card_y(k.dst,g.col_n[k.dst]-1)+10:ROWY+10;}
    ev(PE_DOWN,sx,sy);ev(PE_MOVE,(sx+tx)/2,(sy+ty)/2);ev(PE_MOVE,tx,ty);CHECK(dragging);ev(PE_PAINT,PW,PH);ev(PE_UP,tx,ty);
    CHECK(!dragging);CHECK(g.moves>before);++drags;
    int total=g.stock_n+g.waste_n;for(int s2=0;s2<4;++s2)total+=g.found[s2];for(int c=0;c<7;++c)total+=g.col_n[c];CHECK(total==52);
   }
  }
  CHECK(drags>100);
 }
 // play random clicks for a long time: nothing may break
 unsigned long long r=88172645463325252ull;
 for(int i=0;i<20000;++i){r^=r<<13;r^=r>>7;r^=r<<17;
  if(r%40==0)ev(PE_KEY,"nadhutb d\x1b"[r/7%10]);
  else if(r%3==0){const int ax=int(r>>8)%PW,ay=int(r>>24)%PH;ev(PE_DOWN,ax,ay);ev(PE_MOVE,int(r>>32)%PW,int(r>>40)%PH);ev(PE_UP,int(r>>36)%PW,int(r>>44)%PH);}
  else ev(PE_CLICK,int(r>>8)%PW,int(r>>24)%PH);
  if(i%97==0){ev(PE_PAINT,PW,PH);}
  int total=g.stock_n+g.waste_n;for(int s=0;s<4;++s)total+=g.found[s];for(int c=0;c<7;++c)total+=g.col_n[c];
  if(total!=52){CHECK(total==52);break;}
 }
 CHECK(!bad);
 pic.assign(size_t(PW)*PH,0);ev(PE_PAINT,PW,PH);shot("build/sol2.ppm");
 for(int s=0;s<4;++s)g.found[s]=13;
 ev(PE_PAINT,PW,PH);shot("build/sol3.ppm");
 std::printf(fails?"SOLITAIRE PROGRAM TESTS FAILED\n":"Solitaire program tests passed\n");return fails?1:0;
}
