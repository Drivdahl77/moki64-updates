// MOKI 64 0.65.0: Klondike Solitaire as a program outside the kernel. Rules are include/solitaire.hpp.
// The kernel calls app_event for each paint, click and key; this program draws boxes and text through int 0x80.
// Click a card to pick it up, click where it should go. Click a picked card again to send it up to its pile.
// Keys: N new game, H hint, U undo, A send everything possible up, B change the card back, T draw one/three,
// D or Space turn a card, Esc put a card back. Buttons along the top do the same.
#include "sys.h"
#include "../../include/solitaire.hpp"

#ifndef HOST_SHIM
extern "C" void* memset(void* p,int v,unsigned long n){unsigned char* b=(unsigned char*)p;for(unsigned long i=0;i<n;++i)b[i]=(unsigned char)v;return p;}
extern "C" void* memcpy(void* d,const void* s,unsigned long n){unsigned char* a=(unsigned char*)d;const unsigned char* b=(const unsigned char*)s;for(unsigned long i=0;i<n;++i)a[i]=b[i];return d;}
#endif

enum Ev{PE_PAINT=1,PE_KEY=2,PE_CLICK=3,PE_HOVER=4};
struct UText{int x,y,size,bold;unsigned color;int maxw;char text[96];};
// 0.66.9: while a court card panel is being made, box() draws into that picture (tgt) instead of the window.
static unsigned* tgt=0;static int tgt_w=0,tgt_h=0;
static void box(int x,int y,int w,int h,unsigned rgb){
 if(w<=0||h<=0)return;
 if(tgt){int x1=x+w,y1=y+h;if(x<0)x=0;if(y<0)y=0;if(x1>tgt_w)x1=tgt_w;if(y1>tgt_h)y1=tgt_h;
  for(int j=y;j<y1;++j){for(int i=x;i<x1;++i)tgt[j*tgt_w+i]=0xFF000000u|rgb;}
  return;}
 sys5(SYS_BOX,(u64)(unsigned)x,(u64)(unsigned)y,(u64)(unsigned)w,(u64)(unsigned)h,rgb);}
static void copy_text(char* d,const char* s,unsigned cap){unsigned i=0;for(;s[i]&&i+1<cap;++i)d[i]=s[i];d[i]=0;}
static int text(int x,int base,int size,int bold,const char* s,unsigned rgb){
 UText t;t.x=x;t.y=base;t.size=size;t.bold=bold;t.color=rgb;t.maxw=0;copy_text(t.text,s,sizeof t.text);
 return (int)sys3(SYS_TEXT,(u64)&t,0,0);}
static int text_width(int size,int bold,const char* s){UText t;t.x=t.y=0;t.size=size;t.bold=bold;t.color=0;t.maxw=0;copy_text(t.text,s,sizeof t.text);return (int)sys3(SYS_TEXTW,(u64)&t,0,0);}
static void metrics(int size,int bold,int& asc,int& desc){const u64 m=sys3(SYS_METRICS,(u64)size,(u64)bold,0);asc=(int)(m>>16);desc=(int)(m&0xffff);}

// ---- layout: worked out from the window size, so the whole game grows when the window does ------------
enum Ev2{PE_DOWN=5,PE_MOVE=6,PE_UP=7};
static int CW=72,CH=96,GAP=16,MX=24,TOPY=68,ROWY=184,UP_OFF=22,DOWN_OFF=8,FAN=16;
static int BAR_Y=31,BAR_H=33,BTN_Y=35,BTN_H=24,MSG_H=24,fs=2,sc=1,PAD=6;
static int win_w=820,win_h=680,asc=14,desc=4,asc2=18,MX0=24;
static int col_x(int i){return MX+i*(CW+GAP);}
static const unsigned FELT=0x1c6637,FELT_DARK=0x15512b,FELT_LIGHT=0x2b8a50,SHADOW=0x0e3a1f,WHITE=0xfbfbf8,EDGE=0x2b2f36,RED=0xc0392b,BLACK=0x1d2125,GOLD=0xf3d283,CYAN=0x45d9ff,LIME=0x86f08c;
static const int NBACKS=6;

static const char* glyph[4][9]={
 {"....#....","...###...","..#####..",".#######.","#########","#########","#########","...###...","..#####.."},      // spade
 {".##...##.","####.####","#########","#########","#########",".#######.","..#####..","...###...","....#...."},      // heart
 {"....#....","...###...","..#####..",".#######.","#########",".#######.","..#####..","...###...","....#...."},      // diamond
 {"...###...","..#####..","...###...",".###.###.","#########","#########",".###.###.","....#....","...###..."}};     // club
// a suit sign at any size in pixels (the 9 x 9 picture is stretched), optionally upside down
static void draw_glyph_px(int s,int x,int y,int size,unsigned rgb,bool flip=false){
 for(int r=0;r<9;++r){
  const int rr=flip?8-r:r;const char* row=glyph[s][rr];
  const int y0=y+r*size/9,y1=y+(r+1)*size/9;if(y1<=y0)continue;
  int c=0;
  while(c<9){if(row[c]!='#'){++c;continue;}int e=c;while(e<9&&row[e]=='#')++e;
   const int x0=x+c*size/9,x1=x+e*size/9;box(x0,y0,x1-x0,y1-y0,rgb);c=e;}
 }
}
static void draw_glyph(int s,int x,int y,int scale,unsigned rgb){draw_glyph_px(s,x,y,9*scale,rgb);}
static const char* rank_name(int r){static const char* n[13]={"A","2","3","4","5","6","7","8","9","10","J","Q","K"};return n[r];}
static const char* rank_long(int r){static const char* n[13]={"Ace","2","3","4","5","6","7","8","9","10","Jack","Queen","King"};return n[r];}
static const char* suit_name(int s){static const char* n[4]={"spades","hearts","diamonds","clubs"};return n[s];}

// a rectangle with its four corners rounded off, so cards look like cards (radius 3 on big cards)
static int RR=2;
static void round_rect(int x,int y,int w,int h,unsigned rgb){
 if(RR>=3){
  box(x+3,y,w-6,1,rgb);box(x+1,y+1,w-2,1,rgb);box(x+1,y+2,w-2,1,rgb);box(x,y+3,w,h-6,rgb);box(x+1,y+h-3,w-2,1,rgb);box(x+1,y+h-2,w-2,1,rgb);box(x+3,y+h-1,w-6,1,rgb);
 }else{
  box(x+2,y,w-4,1,rgb);box(x+1,y+1,w-2,1,rgb);box(x,y+2,w,h-4,rgb);box(x+1,y+h-2,w-2,1,rgb);box(x+2,y+h-1,w-4,1,rgb);
 }
}

// ---- the game -------------------------------------------------------------------------------------------
static sol::Game g;
static bool started=false;
// what is picked up: kind 0 nothing, 1 the turned-over card, 2 cards of a column from index idx
static int sel_kind=0,sel_col=0,sel_idx=0;
// dragging: the mouse went down on a card and moved; (px,py) is where the mouse is, (gdx,gdy) where on the card it grabbed
static bool maybe_drag=false,dragging=false,pending_click=false;
static int down_x=0,down_y=0,drag_px=0,drag_py=0,gdx=0,gdy=0;
static unsigned long long seed_counter=1;
static int back_design=0;
// undo: a stack of earlier games
static const int UNDO_MAX=100;
static sol::Game undo_stack[UNDO_MAX];static int undo_n=0;
static void undo_push(const sol::Game& before){
 if(undo_n==UNDO_MAX){for(int i=1;i<UNDO_MAX;++i)undo_stack[i-1]=undo_stack[i];--undo_n;}
 undo_stack[undo_n++]=before;
}
// hints
static sol::Hint hints[32];static int hint_n=0,hint_i=0;static bool hint_on=false;static unsigned hint_stamp=0;
static char msg[112]="";
static void set_msg(const char* t){copy_text(msg,t,sizeof msg);}
static void append(char* d,const char* s,unsigned cap){unsigned n=0;while(d[n])++n;unsigned i=0;while(s[i]&&n+1<cap)d[n++]=s[i++];d[n]=0;}
static void clear_hint(){hint_on=false;}

static void new_game(){
 const u64 t=sys3(SYS_TICKS,0,0,0);
 seed_counter=seed_counter*6364136223846793005ull+1442695040888963407ull+t;
 sol::deal(g,seed_counter^(t<<17));sel_kind=0;undo_n=0;clear_hint();msg[0]=0;maybe_drag=dragging=pending_click=false;
}

static const int NBTN=6;
static int bx[NBTN],bw_[NBTN];
static const char* btn_label(int i){
 static char draw_lab[8];
 switch(i){case 0:return "New";case 1:return "Undo";case 2:return "Hint";case 3:return "Auto";case 4:return "Back";default:copy_text(draw_lab,g.draw_n==3?"Draw 3":"Draw 1",sizeof draw_lab);return draw_lab;}
}
static void layout(){
 const bool big=win_w>=900||win_h>=780;
 fs=big?3:2;
 BAR_H=big?42:33;BTN_Y=BAR_Y+4;BTN_H=BAR_H-9;MSG_H=big?32:24;
 metrics(fs,1,asc,desc);{int d2;metrics(fs+2,1,asc2,d2);}
 MX=win_w/28;if(MX<12)MX=12;GAP=win_w/42;if(GAP<8)GAP=8;
 int cw=(win_w-2*MX-6*GAP)/7;
 const int mx0=MX;MX0=mx0;
 TOPY=BAR_Y+BAR_H+18;
 // height: the top row, a gap, and a long column (a king down to an ace) should fit
 const int room=win_h-TOPY-MSG_H-18;
 const int ch_h=room*100/(100+20+276+48);          // the top row, a gap and a long column (12 face up, 6 down) is about 4.4 card heights
 int cw_h=ch_h*3/4;
 CW=cw<cw_h?cw:cw_h;if(CW<40)CW=40;
 CH=CW*4/3;
 {int spare=(win_w-2*mx0-7*CW)/6;if(spare>CW*3/5)spare=CW*3/5;if(spare>GAP)GAP=spare;MX=(win_w-7*CW-6*GAP)/2;if(MX<mx0)MX=mx0;}   // a wide window: spread the columns and centre them
 ROWY=TOPY+CH+CH/5;UP_OFF=CH*23/100;DOWN_OFF=CH/12;FAN=CW/4;PAD=CW/12;if(PAD<3)PAD=3;
 sc=CW>=96?2:1;RR=CW>=80?3:2;
 // buttons: as wide as their words
 int x=mx0;for(int i=0;i<NBTN;++i){const int tw=text_width(fs,1,i==5?"Draw 3":btn_label(i));bw_[i]=tw+(big?32:24);bx[i]=x;x+=bw_[i]+8;}
}
static int btn_x(int i){return bx[i];}
static int btn_w(int i){return bw_[i];}

// ---- drawing a card back: six designs -------------------------------------------------------------
static void draw_back(int x,int y,int d){
 round_rect(x,y,CW,CH,EDGE);round_rect(x+1,y+1,CW-2,CH-2,WHITE);
 const int in=CW/18+3;const int ax=x+in,ay=y+in,aw=CW-2*in,ah=CH-2*in;const int u=4*sc;
 if(d==0){                                                  // blue lattice
  box(ax,ay,aw,ah,0x2e5aa8);
  for(int i=0;i<=aw;i+=2*u)box(ax+i-(i==aw?1:0),ay,1+sc/2,ah,0x7fa2e0);
  for(int j=0;j<=ah;j+=2*u)box(ax,ay+j-(j==ah?1:0),aw,1+sc/2,0x7fa2e0);
 }else if(d==1){                                            // red diamonds
  box(ax,ay,aw,ah,0xa8232b);
  const int stepx=4*u,stepy=4*u+u/2,nx=aw/stepx,ny=ah/stepy,ox=(aw-(nx-1)*stepx)/2,oy=(ah-(ny-1)*stepy)/2;
  for(int j=0;j<ny;++j)for(int i=0;i<nx;++i){const int cx=ax+ox+i*stepx,cy=ay+oy+j*stepy;
   box(cx,cy-3*sc,sc,7*sc,0xf2c4c7);box(cx-sc,cy-2*sc,3*sc,5*sc,0xf2c4c7);box(cx-2*sc,cy-sc,5*sc,3*sc,0xf2c4c7);box(cx-3*sc,cy,7*sc,sc,0xf2c4c7);}
 }else if(d==2){                                            // green stripes with a cream medallion
  box(ax,ay,aw,ah,0x1e7a4a);
  for(int i=0;i<aw;i+=2*u)box(ax+i,ay,u,ah,0x3fae74);
  const int mw=aw*3/8,mh=ah/3;
  box(ax+aw/2-mw/2,ay+ah/2-mh/2,mw,mh,0xf0e6c8);box(ax+aw/2-mw/2+2*sc,ay+ah/2-mh/2+2*sc,mw-4*sc,mh-4*sc,0x1e7a4a);box(ax+aw/2-mw/4,ay+ah/2-mh/4,mw/2,mh/2,0xf0e6c8);
 }else if(d==3){                                            // purple frames and a golden heart
  box(ax,ay,aw,ah,0x5a2d82);
  const int t=2*sc;
  for(int k=0;k<6;++k){const int o=k*u+k;if(aw-2*o<6*sc||ah-2*o<6*sc)break;const unsigned c=(k&1)?0x8e5bc0:0x2f1650;
   box(ax+o,ay+o,aw-2*o,t,c);box(ax+o,ay+ah-o-t,aw-2*o,t,c);box(ax+o,ay+o,t,ah-2*o,c);box(ax+aw-o-t,ay+o,t,ah-2*o,c);}
  draw_glyph(1,x+CW/2-9*sc,y+CH/2-9*sc,2*sc,GOLD);
 }else if(d==4){                                            // sunset checkerboard
  box(ax,ay,aw,ah,0x20242a);
  const int q=2*u;
  for(int j=0;j<ah/q;++j)for(int i=0;i<aw/q;++i)if(((i+j)&1)==0)box(ax+i*q,ay+j*q,q,q,0xe8833a);
 }else{                                                     // teal waves
  box(ax,ay,aw,ah,0x147c8a);
  const int band=3*u;
  for(int j=0;j<ah;j+=band)box(ax,ay+j+band/2,aw,band/2,0x5ec2c9);
  for(int j=0;j<ah;j+=band)for(int i=u;i<aw;i+=2*u+u/2)box(ax+i,ay+j+u/2,u*3/4,u/2,0xe9fbfc);
 }
}

// pip positions for the number cards: column 0 left, 1 middle, 2 right; row 0..8 from top to bottom of the card
struct Pip{signed char c,r;};
static const Pip pips[10][10]={
 {{1,4}},                                                                                        // A (drawn large)
 {{1,0},{1,8}},
 {{1,0},{1,4},{1,8}},
 {{0,0},{2,0},{0,8},{2,8}},
 {{0,0},{2,0},{1,4},{0,8},{2,8}},
 {{0,0},{2,0},{0,4},{2,4},{0,8},{2,8}},
 {{0,0},{2,0},{1,2},{0,4},{2,4},{0,8},{2,8}},
 {{0,0},{2,0},{1,2},{0,4},{2,4},{1,6},{0,8},{2,8}},
 {{0,0},{2,0},{0,3},{2,3},{1,4},{0,5},{2,5},{0,8},{2,8}},
 {{0,0},{2,0},{1,1},{0,3},{2,3},{0,5},{2,5},{1,7},{0,8},{2,8}}};
static const int pip_count[10]={1,2,3,4,5,6,7,8,9,10};

// 0.66.3: the court cards. Three pictures of 48 x 32 squares, written out in full (generated from a drawing script, then kept as a table).
// Letters: K outline, S/s skin and shade, P blush, Q/E eye, W/w white hair, B/d brown hair, Y/y fair hair, G/g/Z gold, R/r/T/t the suit's robe,
// dark robe, trim and trim shade, M mouth, J red, L blue, N leaf, F feather, X/x steel.
static const char* const fig_king[32]={
 "rr.....................ZZ.....................rr",
 "Gr........ZZ.....Z.....GG.....Z...............rG",
 "rr........ZZ.....GG....GG....GG...............rr",
 "rr.......ZGGG....GG.G..GG..G.GG...............rr",
 "rr.......GGGG....GGGGGGGGGGGGGG...............rr",
 "Gr.......gggg....ZZZZZZZZZZZZZZ...............rG",
 "rr......GGJJGG...GJGGLGJJGLGGJG...............rr",
 "rr......GGGGGG...GGGGGGGGGGGGGG...............rr",
 "rr......GGGGGG...gggggggggggggg...............rr",
 "Gr........gG....WWWSSSSSSSSSSWWW..............rG",
 "rr........gG....WWSSWWWSSWWWSSWW..............rr",
 "rr........gG....WWSSQESSSSEQSSWW..............rr",
 "rr........gG...wwWSSSSSSSSSSSSWww.............rr",
 "Gr........gG...wwWSSSSSssSSSSSWww.............rG",
 "rr........gG...wwWPPSSSssSSSPPWww.............rr",
 "rr........gG...wwWPWWWWSSWWWWPWww.............rr",
 "rr........gG...wwWWWWWWWWWWWWWWww.............rr",
 "Gr........gG...wwWWSSSMMMMSSSWWww....ZZ.......rG",
 "rr........gG...wwWWWWSWWWWSWWWWww....ZZ.......rr",
 "rr........gG...ww.WwWwWWWWwWwW.ww....GG.......rr",
 "rr........gG...ww.WwWwWWWWwWwW.ww...GGGG......rr",
 "Gr........gG...ww..wWwWWWWwWw..ww...ZZJG......rG",
 "rr........gG...TTKTwWwWWWWwWwTKTT...ZZGG......rr",
 "rr........gGTTTTTGTTTwWWWWwTTTGTTTTTGGGG......rr",
 "rr........gTTTTKTTGTTwWWWWwTTGTTKTTTSSSS......rr",
 "Gr........TTTTTKTTTGTTTTTTTTGTTTKTTTSSSS......rG",
 "rr......RRRTTTTTTTTKGTTTTTTGKTTTTTTTSSSS......rr",
 "rr......RRRRTTrTTrTKTGGZZGGTKrTTrTTTRRRR......rr",
 "rr......RRRRgGrTTrTTTTGJJGTTTrTTrRRgGRRR......rr",
 "Gr......RRRRRRrRRrRRgGGGGGTgGrRRrRRRRRRR......rG",
 "rr......TKTTKTTKTTKTTKTTKTTKTTKTTKTTKTTT......rr",
 "rr......TTTTTTTTTTTTTTTTTTTTTTTTTTTTTTTT......rr"};
static const char* const fig_queen[32]={
 "rr.....................ZZ.....................rr",
 "Gr.....................GG.....................rG",
 "rr..................Z..GG..Z..................rr",
 "rr...............Z..G..GG..G..Z...............rr",
 "rr...............G..GBBGGBBG..G...............rr",
 "Gr...............ZLZZJZLLZJZZLZ...............rG",
 "rr...............gggggggggggggg...............rr",
 "rr...............BBBBBBBBBBBBBB...............rr",
 "rr..............BBBBBBBBBBBBBBBB..............rr",
 "Gr.............ddBBBBBBBBBBBBBBdd.............rG",
 "rr.............ddBBSdddSSdddSBBdd.............rr",
 "rr............BddBBEQESSSSEQEBBddB............rr",
 "rr...........BBBBBBSSSSSSSSSSBBBBBB...........rr",
 "Gr...........BBBBBSSSSSssSSSSSBBBBB...........rG",
 "rr...........BddBBPPSSSssSSSPPBBddB...........rr",
 "rr...........BddBBPPSSsSSsSSPPBBddB...........rr",
 "rr...........BddBBBSSSSSSSSSSBBBddB...........rr",
 "Gr...........BddBBBSSMMMMMMSSBBBddB...........rG",
 "rr.........J.BddBBBBBSSSSSSBBBBBddB...........rr",
 "rr........JJJBddBBBBBSSSSSSBBBBBddB...........rr",
 "rr........JMJBBBBBBBBSSSSSSBBBBBBBBB..........rr",
 "Gr........JJJBBBBBBBSSSSSSSSBBBBBBBB..........rG",
 "rr.........NBddBBBWWSSSSSSSSWWBBBddB..........rr",
 "rr.........NBddBBTSSWWSSSSWWSSTBBddB..........rr",
 "rr.......NNNBddBTTSSSSWWWWSSSSTTBddB..........rr",
 "Gr.........NBddBTTTTTTTJJTTTTTTTBddB..........rG",
 "rr......RRRNNNdBTTTTTTTTTTTTTTTTBddBRRRR......rr",
 "rr......RRRNBddBBTTTTTGZZGTTTTTBBddBRRRR......rr",
 "rr......RRRNBdrBBRrTTTGJJGTTTrRBBrdBRRRR......rr",
 "Gr......RSSSSSrBBRrRTRGZZGRTRrRBBrBgRRRR......rG",
 "rr......TSSSSSTtTTtTTtTTtTTtTTtTTtTTtTTT......rr",
 "rr......TSSSSSTTTTTTTTTTTTTTTTTTTTTTTTTT......rr"};
static const char* const fig_jack[32]={
 "rr........ZZ..................................rr",
 "Gr.......XZZXX........................JJJ.....rG",
 "rr......XXXXXXX...RRRRRRRRRRRR......JMJJJJ....rr",
 "rr......xxXXXXX.RRRRRRRRRRRRRRRR...JJMMMJJJ...rr",
 "rr......xxXXXXXRRrrrrrRRRRrrrrrRR.JMMJJJMJJ...rr",
 "Gr......xxXXXXrrrrRRRRRRRRRRRRrrrJMJJJ..JJ....rG",
 "rr......XXXXXXRRRRRRRRRRRRRRRRRRJJJJJ...JJ....rr",
 "rr.......GGGG.RRRRRRJRRJJRRJRRRRJJJJ....JJ....rr",
 "rr........gG..RGGGGGGGGJJGGGGGGGJJJ.....JJ....rr",
 "Gr........gG...gggggggggggggggggg.......JJ....rG",
 "rr........gG....yyRRRRRRRRRRRRyy..............rr",
 "rr........gG.....YYYyyySSyyyYYY...............rr",
 "rr........gG....yySSQESSSSEQSSyy..............rr",
 "Gr........gG...YyySSSSSssSSSSSyyY.............rG",
 "rr........gG...YyyPPSSSssSSSPPyyY.............rr",
 "rr........gG...YyyPPSSsSSsSSPPyyY.............rr",
 "rr........gG...YyyYSSSSSSSSSSYyyY.............rr",
 "Gr........gG...YyyYSSSMMMMSSSYyyY.............rG",
 "rr........gG...Yyy.YYSSSSSSYY.yyY.............rr",
 "rr.......ssss..Y....YSSSSSSY....Y.............rr",
 "rr.......SSSS........SSSSSS...................rr",
 "Gr.......SSSS.......TssssssT..................rG",
 "rr.......SSSS.....TSSssssssSST................rr",
 "rr........gG.....TTSSSSSSSSSSTT...............rr",
 "rr........gG.....TTSSSSSSSSSSTT...............rr",
 "Gr........gRRRRRRTTTSSSSSSSSTTTRRRRRR.........rG",
 "rr........gRrRRrRRTTTTtTTtTTTTRRrRRrR.........rr",
 "rr.......RRRrRRrRRRRTTZZZZTTRRRRrRRrRRR.......rr",
 "rr.......GGGGGZGGGZGGGZJJZGGGZGGGZGGGGG.......rr",
 "Gr.......gggggggggggggZJJZggggggggggggg.......rG",
 "rr.......RRRrGGrRRRRRRZZZZRRRRRRrGGrRRR.......rr",
 "rr.......TtTTtTTtTTtTTtTTtTTtTTtTTtTTtT.......rr"};
constexpr int FIG_W=48,FIG_H=32;
static char fig_cell(int rank,int c,int r){
 if(c<0||c>=FIG_W||r<0||r>=FIG_H)return '.';
 const char* const* rows=rank==12?fig_king:rank==11?fig_queen:fig_jack;
 return rows[r][c];
}
struct FigPal{unsigned R,r,T,t;};
static unsigned fig_color(char ch,const FigPal& p){
 switch(ch){
  case 'K':return 0x2b2f36;case 'S':return 0xf1cfa8;case 's':return 0xd7a77c;case 'P':return 0xe9a38c;case 'Q':return 0xffffff;case 'E':return 0x3a2a20;
  case 'W':return 0xf2f0ea;case 'w':return 0xc2bfb6;case 'B':return 0x7a4521;case 'd':return 0x4a2610;case 'Y':return 0xe0b04a;case 'y':return 0xb07f1e;
  case 'G':return 0xe3b23c;case 'g':return 0xa87a14;case 'Z':return 0xfff0a8;case 'M':return 0xb5483b;case 'J':return 0xc0392b;
  case 'L':return 0x2a6fb5;case 'N':return 0x3a8a4a;case 'F':return 0xf6f3ea;case 'f':return 0xd9d4c4;case 'X':return 0xc9d1d9;case 'x':return 0x8a95a1;
  case 'R':return p.R;case 'r':return p.r;case 'T':return p.T;case 't':return p.t;default:return 0;}
}
static unsigned fig_dark(unsigned c){return ((c>>16&255)*55/100)<<16|((c>>8&255)*55/100)<<8|((c&255)*55/100);}
// a cell next to empty space (or the edge) is drawn darker, which gives each figure an outline
static bool fig_edge(int rank,int c,int r){
 static const signed char dx[4]={1,-1,0,0},dy[4]={0,0,1,-1};
 for(int k=0;k<4;++k){const int cc=c+dx[k],rr=r+dy[k];if(cc<0||cc>=FIG_W||rr<0||rr>=FIG_H)continue;if(fig_cell(rank,cc,rr)=='.')return true;}
 return false;
}
// The squares of each figure are joined into as few rectangles as possible (once, the first time), so that drawing a court card takes
// a few hundred calls rather than a few thousand.
struct FRect{unsigned char c,r,w,h;char ch;bool edge;};
static FRect frects[3][2][640];static int fcount[3][2];static bool fbuilt[3][2];
static void build_rects(int rank,bool flip){
 const int ri=rank==12?0:rank==11?1:2,fi=flip?1:0;
 static bool used[FIG_H][FIG_W];
 for(int r=0;r<FIG_H;++r)for(int c=0;c<FIG_W;++c)used[r][c]=false;
 int n=0;
 auto src=[&](int c,int r,int& sc,int& sr){sc=flip?FIG_W-1-c:c;sr=flip?FIG_H-1-r:r;};
 for(int r=0;r<FIG_H;++r)for(int c=0;c<FIG_W;++c){
  if(used[r][c])continue;
  int sc,sr;src(c,r,sc,sr);const char ch=fig_cell(rank,sc,sr);if(ch=='.')continue;
  const bool edge=fig_edge(rank,sc,sr);
  auto same=[&](int cc,int rr){if(used[rr][cc])return false;int a,b;src(cc,rr,a,b);return fig_cell(rank,a,b)==ch&&fig_edge(rank,a,b)==edge;};
  int e=c+1;while(e<FIG_W&&same(e,r))++e;
  int d=r+1;
  while(d<FIG_H){bool ok=true;for(int k=c;k<e;++k)if(!same(k,d)){ok=false;break;}if(!ok)break;++d;}
  for(int rr=r;rr<d;++rr)for(int k=c;k<e;++k)used[rr][k]=true;
  if(n<640){frects[ri][fi][n++]={(unsigned char)c,(unsigned char)r,(unsigned char)(e-c),(unsigned char)(d-r),ch,edge};}
 }
 fcount[ri][fi]=n;fbuilt[ri][fi]=true;
}
// x,y,w,h: the half of the panel this figure fills
static void figure(int x,int y,int w,int h,int rank,int suit,bool flip){
 static const FigPal pals[4]={{0x2f3f7a,0x1f2b55,0xe9e3d0,0xcdbf9a},{0xb3262c,0x7e171c,0xf3e9d6,0xd6c2a8},{0xd9822b,0xa35a14,0xf7efd9,0xdcc9a0},{0x2c6e49,0x1d4a31,0xefe6c8,0xcbc29c}};
 const FigPal& pal=pals[suit&3];
 const int ri=rank==12?0:rank==11?1:2,fi=flip?1:0;
 if(!fbuilt[ri][fi])build_rects(rank,flip);
 for(int i=0;i<fcount[ri][fi];++i){
  const FRect& q=frects[ri][fi][i];
  const int x0=x+w*q.c/FIG_W,x1=x+w*(q.c+q.w)/FIG_W,y0=y+h*q.r/FIG_H,y1=y+h*(q.r+q.h)/FIG_H;
  const unsigned col=fig_color(q.ch,pal);box(x0,y0,x1-x0,y1-y0,q.edge?fig_dark(col):col);
 }
}
// The framed panel of a jack, queen or king: the frame, both figures, the line between and the suit sign in the middle.
static void panel_content(int px,int py,int pw,int ph,int r,int s,unsigned ink,unsigned tint){
 box(px,py,pw,ph,ink);box(px+1,py+1,pw-2,ph-2,tint);
 const int hh=(ph-2)/2;
 figure(px+1,py+1,pw-2,hh,r,s,false);
 figure(px+1,py+1+hh,pw-2,hh,r,s,true);
 box(px+1,py+ph/2,pw-2,1,ink);                       // the line between the two halves
 const int gs2=CW*13/100>8?CW*13/100:8;
 box(px+pw/2-gs2/2-2,py+ph/2-gs2/2-2,gs2+4,gs2+4,tint);draw_glyph_px(s,px+pw/2-gs2/2,py+ph/2-gs2/2,gs2,ink);
}
// 0.66.9: each of the 12 panels is drawn once into a picture of its own and then put on the window with ONE call (the window canvas),
// instead of about nine hundred box calls every time it is shown. False = could not (picture too big, or the kernel has no canvas):
// the caller then draws it box by box as before.
static const int PANEL_PX=190*220;                  // panels bigger than this (a huge window) are drawn box by box
static unsigned panel_pix[12][PANEL_PX];
static bool panel_ok[12];static int panel_w=0,panel_h=0;static bool blit_ok=true;
static bool panel_blit(int px,int py,int pw,int ph,int r,int s,unsigned ink,unsigned tint){
 if(!blit_ok||pw<4||ph<4||pw*ph>PANEL_PX||r<10||r>12)return false;
 if(pw!=panel_w||ph!=panel_h){for(int i=0;i<12;++i)panel_ok[i]=false;panel_w=pw;panel_h=ph;}
 const int k=(r-10)*4+(s&3);
 if(!panel_ok[k]){
  tgt=panel_pix[k];tgt_w=pw;tgt_h=ph;
  panel_content(0,0,pw,ph,r,s,ink,tint);
  tgt=0;panel_ok[k]=true;
 }
 UBlit b;b.x=px;b.y=py;b.w=pw;b.h=ph;b.stride=(unsigned)pw;b.flags=0;b.pixels=(u64)panel_pix[k];
 if(sys3(SYS_BLIT,(u64)&b,0,0)!=0){blit_ok=false;return false;}
 return true;
}
static void draw_face(int x,int y,int card,bool whole){
 const int s=sol::suit(card),r=sol::rank(card);const unsigned ink=sol::red(card)?RED:BLACK;
 round_rect(x,y,CW,CH,EDGE);round_rect(x+1,y+1,CW-2,CH-2,WHITE);
 round_rect(x+2,y+2,CW-4,CH-4,0xe4e6e0);round_rect(x+3,y+3,CW-6,CH-6,WHITE);   // a fine inner line, like printed cards
 const char* name=rank_name(r);
 const int tw=text_width(fs,1,name);
 const int gsz=CW*14/100>9?CW*14/100:9;
 text(x+PAD,y+PAD+asc-2,fs,1,name,ink);
 draw_glyph_px(s,x+PAD+tw+3,y+PAD,gsz,ink);
 if(!whole)return;
 // the same corner mark at the bottom right, upside down
 text(x+CW-PAD-tw,y+CH-PAD,fs,1,name,ink);
 draw_glyph_px(s,x+CW-PAD-tw-3-gsz,y+CH-PAD-gsz+1,gsz,ink,true);
 if(r==0){const int big=CW*46/100;draw_glyph_px(s,x+CW/2-big/2,y+CH/2-big/2,big,ink);return;}
 if(r>=10){                                            // jack, queen, king: a framed panel with two figures
  const unsigned tint=sol::red(card)?0xfbe9e4:0xe8ecf2;
  const int px=x+CW*12/100,py=y+CH*18/100,pw=CW-2*(CW*12/100),ph=CH-2*(CH*18/100);
  if(!panel_blit(px,py,pw,ph,r,s,ink,tint))panel_content(px,py,pw,ph,r,s,ink,tint);
  return;
 }
 const int gl=CW*16/100>9?CW*16/100:9,y0=y+CH*22/100,span=CH*56/100-gl;
 for(int i=0;i<pip_count[r];++i){
  const Pip p=pips[r][i];
  const int px=x+(p.c==0?CW*22/100:p.c==1?CW/2-gl/2:CW-CW*22/100-gl);
  const int py=y0+(p.r*span)/8;
  draw_glyph_px(s,px,py,gl,ink,p.r>4);                 // the lower half of the card is upside down
 }
}
static void draw_slot(int x,int y){
 round_rect(x,y,CW,CH,0x134a28);round_rect(x+1,y+1,CW-2,CH-2,0x195d32);round_rect(x+3,y+3,CW-6,CH-6,0x1b6838);
}
static void frame(int x,int y,int w,int h,unsigned rgb){const int t=3;box(x-t-1,y-t-1,w+2*t+2,1,0x0d3a1f);box(x-t-1,y+h+t,w+2*t+2,1,0x0d3a1f);box(x-t,y-t,w+2*t,t,rgb);box(x-t,y+h,w+2*t,t,rgb);box(x-t,y-t,t,h+2*t,rgb);box(x+w,y-t,t,h+2*t,rgb);}
static void shadowed_card_base(int x,int y){round_rect(x+1,y+2,CW+2,CH+2,0x185a31);round_rect(x+2,y+3,CW,CH,SHADOW);}

// where each column card sits: the steps shrink when a column is too long for the window
static void col_steps(int c,int& up,int& dn){
 up=UP_OFF;dn=DOWN_OFF;
 int ups=0,downs=0;for(int k=0;k<g.col_n[c]-1;++k){if(g.up[c][k])++ups;else ++downs;}
 const int avail=win_h-MSG_H-16-ROWY-CH,need=ups*up+downs*dn;
 if(need>avail&&need>0){up=up*avail/need;dn=dn*avail/need;if(up<CH/8)up=CH/8;if(dn<CH/16)dn=CH/16;}
}
static int card_y(int c,int k){int up,dn;col_steps(c,up,dn);int y=ROWY;for(int i=0;i<k;++i)y+=g.up[c][i]?up:dn;return y;}
static int strip_h(int c,int k){int up,dn;col_steps(c,up,dn);return g.up[c][k]?up:dn;}
static int waste_cards(){return g.waste_n-((dragging&&sel_kind==1)?1:0);}
static int waste_show(){const int wn=waste_cards();int n=g.shown>0?g.shown:1;if(g.shown>0&&dragging&&sel_kind==1)n=g.shown-1>0?g.shown-1:1;if(n>wn)n=wn;return n;}
static int waste_top_x(){int n=g.shown>0?g.shown:1;if(n>g.waste_n)n=g.waste_n;return col_x(1)+(n-1)*FAN;}

static void paint_button(int i){
 const int x=btn_x(i),w=btn_w(i);const bool dim=(i==1&&undo_n==0);
 round_rect(x,BTN_Y+1,w,BTN_H,0x0a2f19);                                          // shadow
 round_rect(x,BTN_Y,w,BTN_H,dim?0x174a2c:0x1d6b3d);                               // edge
 round_rect(x+1,BTN_Y+1,w-2,BTN_H-2,dim?0x1f5d37:0x37a566);                       // face
 box(x+3,BTN_Y+1,w-6,1,dim?0x2a7048:0x62c88b);                                    // light along the top
 box(x+1,BTN_Y+BTN_H*55/100,w-2,BTN_H-BTN_H*55/100-1,dim?0x1c5634:0x2f9459);      // a slightly darker lower half
 const char* l=btn_label(i);const int tw=text_width(fs,1,l);
 text(x+(w-tw)/2+1,BTN_Y+(BTN_H+asc)/2,fs,1,l,0x0d3a1f);                          // lettering with a shadow
 text(x+(w-tw)/2,BTN_Y+(BTN_H+asc)/2-1,fs,1,l,dim?0x8fb89f:0xffffff);
}

static void u_to_text(unsigned v,char* o){char d[12];int n=0;if(!v)d[n++]='0';while(v){d[n++]=(char)('0'+v%10);v/=10;}int k=0;while(n)o[k++]=d[--n];o[k]=0;}

// where a card dropped with the mouse at (mx,my) would go: kind 0 nowhere, 1 a column, 2 a pile
struct Drop{int kind,idx;};
static Drop drop_target(int mx,int my){
 const int L=mx-gdx,T=my-gdy;const int cx=L+CW/2;
 int c=(cx-MX+GAP/2)/(CW+GAP);if(cx<MX-GAP)c=-1;if(c>6)c=6;
 if(c<0)return {0,0};
 if(T<ROWY-CH/3){if(c>=3)return {2,c-3};return {0,0};}
 return {1,c};
}
static bool drop_legal(const Drop& d){
 if(d.kind==0)return false;
 if(sel_kind==3){                                   // a card taken down from its pile (sel_col is the suit): only onto a column
  if(d.kind!=1||g.found[sel_col]<=0)return false;
  return sol::fits_column(g,sel_col*13+g.found[sel_col]-1,d.idx)&&g.col_n[d.idx]<sol::max_col;
 }
 if(sel_kind==1&&g.waste_n==0)return false;
 if(d.kind==2){
  int card;
  if(sel_kind==1)card=g.waste[g.waste_n-1];
  else{if(sel_idx!=g.col_n[sel_col]-1)return false;card=g.col[sel_col][sel_idx];}
  return sol::rank(card)==g.found[sol::suit(card)];
 }
 if(sel_kind==1)return sol::fits_column(g,g.waste[g.waste_n-1],d.idx)&&g.col_n[d.idx]<sol::max_col;
 if(d.idx==sel_col)return false;
 return sol::fits_column(g,g.col[sel_col][sel_idx],d.idx)&&g.col_n[d.idx]+(g.col_n[sel_col]-sel_idx)<=sol::max_col;
}

static void pill(int x,int y,int w,int h,const char* label,const char* value){
 round_rect(x,y,w,h,0x0a2f19);round_rect(x+1,y+1,w-2,h-2,0x12482a);
 const int lw=text_width(fs,0,label),vw=text_width(fs,1,value);
 const int tx=x+(w-(lw+8+vw))/2,ty=y+(h+asc)/2-1;
 text(tx,ty,fs,0,label,0x9fcfb0);text(tx+lw+8,ty,fs,1,value,0xffffff);
}
static void paint(){
 box(0,BAR_Y,win_w,win_h-BAR_Y,FELT);
 const int ty0=BAR_Y+BAR_H+2,ty1=win_h-MSG_H;                                  // the table: between the bar and the message line
 for(int y=ty0;y<ty1;y+=4)box(0,y,win_w,1,0x1e6b3b);                           // a fine woven look on the felt
 // the shadow of the rail on the felt, then the wooden rail itself
 const int rail=8;
 box(rail,ty0+rail,win_w-2*rail,3,0x175a31);box(rail,ty1-rail-3,win_w-2*rail,3,0x175a31);
 box(rail,ty0+rail,3,ty1-ty0-2*rail,0x175a31);box(win_w-rail-3,ty0+rail,3,ty1-ty0-2*rail,0x175a31);
 box(0,ty0,win_w,rail,0x6b4423);box(0,ty1-rail,win_w,rail,0x6b4423);box(0,ty0,rail,ty1-ty0,0x6b4423);box(win_w-rail,ty0,rail,ty1-ty0,0x6b4423);
 box(0,ty0,win_w,2,0x94623a);box(0,ty0,2,ty1-ty0,0x94623a);                    // light along the top and left of the wood
 box(0,ty1-2,win_w,2,0x3d2711);box(win_w-2,ty0,2,ty1-ty0,0x3d2711);            // dark along the bottom and right
 box(rail-1,ty0+rail-1,win_w-2*rail+2,1,0x2a1a0c);box(rail-1,ty1-rail,win_w-2*rail+2,1,0x2a1a0c);   // the groove where felt meets wood
 box(rail-1,ty0+rail-1,1,ty1-ty0-2*rail+2,0x2a1a0c);box(win_w-rail,ty0+rail-1,1,ty1-ty0-2*rail+2,0x2a1a0c);
 box(0,BAR_Y,win_w,BAR_H,0x13462a);box(0,BAR_Y,win_w,1,0x2a7a4a);box(0,BAR_Y+BAR_H,win_w,2,0x0a2a17);   // the bar with the buttons
 box(0,win_h-MSG_H,win_w,MSG_H,0x13462a);box(0,win_h-MSG_H,win_w,1,0x0a2a17);box(0,win_h-MSG_H+1,win_w,1,0x2a7a4a);   // the message line
 for(int i=0;i<NBTN;++i)paint_button(i);
 {char a[16],b[16];u_to_text((unsigned)g.score,a);u_to_text(g.moves,b);
  const int free_x=bx[NBTN-1]+bw_[NBTN-1]+14,ph=BTN_H;
  const int w2=text_width(fs,0,"Moves")+8+text_width(fs,1,b)+24,w1=text_width(fs,0,"Score")+8+text_width(fs,1,a)+24;
  int right=win_w-MX0;
  if(right-w2>=free_x){pill(right-w2,BTN_Y,w2,ph,"Moves",b);right-=w2+8;}
  if(right-w1>=free_x)pill(right-w1,BTN_Y,w1,ph,"Score",a);}
 text(MX0,win_h-MSG_H/2+asc/2-2,fs,0,msg[0]?msg:"Click or drag a card.  H = hint   U = undo   B = card back",0xe6f5e9);
 // stock and turned-over cards
 if(g.stock_n>0){shadowed_card_base(col_x(0),TOPY);draw_back(col_x(0),TOPY,back_design);}
 else{draw_slot(col_x(0),TOPY);if(g.waste_n>0)text(col_x(0)+CW/5,TOPY+CH/2+asc/2,fs,0,"again",0xd5ecd9);}
 if(waste_cards()>0){
  const int n=waste_show(),wn=waste_cards();
  for(int i=0;i<n;++i){const int cx=col_x(1)+i*FAN;shadowed_card_base(cx,TOPY);draw_face(cx,TOPY,g.waste[wn-n+i],i==n-1);}
 }else draw_slot(col_x(1),TOPY);
 // the four piles
 for(int su=0;su<4;++su){
  const int x=col_x(3+su);
  const int fn=g.found[su]-((dragging&&sel_kind==3&&sel_col==su)?1:0);   // the card being dragged off shows the one under it
  if(fn>0){shadowed_card_base(x,TOPY);draw_face(x,TOPY,su*13+fn-1,true);}
  else{draw_slot(x,TOPY);draw_glyph(su,x+CW/2-(27*sc)/2,TOPY+CH/2-(27*sc)/2,3*sc,FELT_LIGHT);}
 }
 // the columns (the cards being dragged are drawn last, under the mouse)
 for(int c=0;c<7;++c){
  const int x=col_x(c);
  const int n=(dragging&&sel_kind==2&&sel_col==c)?sel_idx:g.col_n[c];
  if(n==0){draw_slot(x,ROWY);continue;}
  for(int k=0;k<n;++k){
   const int y=card_y(c,k);
   shadowed_card_base(x,y);
   if(g.up[c][k])draw_face(x,y,g.col[c][k],k==g.col_n[c]-1);else draw_back(x,y,back_design);
  }
 }
 // the hint: cyan around what to move, green around where it goes
 if(hint_on&&hint_i<hint_n&&!dragging){
  const sol::Hint& h=hints[hint_i];
  if(h.kind==sol::H_DRAW)frame(col_x(0),TOPY,CW,CH,CYAN);
  else if(h.kind==sol::H_WASTE_COL||h.kind==sol::H_WASTE_FOUND)frame(waste_top_x(),TOPY,CW,CH,CYAN);
  else if(h.kind==sol::H_COL_COL||h.kind==sol::H_COL_FOUND){
   const int y0=card_y(h.src,h.idx),y1=card_y(h.src,g.col_n[h.src]-1)+CH;frame(col_x(h.src),y0,CW,y1-y0,CYAN);}
  if(h.kind==sol::H_WASTE_FOUND||h.kind==sol::H_COL_FOUND)frame(col_x(3+h.dst),TOPY,CW,CH,LIME);
  else if(h.kind==sol::H_WASTE_COL||h.kind==sol::H_COL_COL){
   if(g.col_n[h.dst]==0)frame(col_x(h.dst),ROWY,CW,CH,LIME);
   else frame(col_x(h.dst),card_y(h.dst,g.col_n[h.dst]-1),CW,CH,LIME);}
 }
 // what is picked up
 if(!dragging){
  if(sel_kind==1&&g.waste_n>0)frame(waste_top_x(),TOPY,CW,CH,GOLD);
  if(sel_kind==3&&sel_col>=0&&sel_col<4&&g.found[sel_col]>0)frame(col_x(3+sel_col),TOPY,CW,CH,GOLD);
  if(sel_kind==2&&sel_col>=0&&sel_col<7&&sel_idx<g.col_n[sel_col]){
   const int y0=card_y(sel_col,sel_idx);const int y1=card_y(sel_col,g.col_n[sel_col]-1)+CH;
   frame(col_x(sel_col),y0,CW,y1-y0,GOLD);
  }
 }
 if(dragging){
  const Drop d=drop_target(drag_px,drag_py);
  if(drop_legal(d)){                                     // a green frame where it would land
   if(d.kind==2)frame(col_x(3+d.idx),TOPY,CW,CH,LIME);
   else if(g.col_n[d.idx]==0)frame(col_x(d.idx),ROWY,CW,CH,LIME);
   else frame(col_x(d.idx),card_y(d.idx,g.col_n[d.idx]-1),CW,CH,LIME);
  }
  const int L=drag_px-gdx,T=drag_py-gdy;
  if(sel_kind==1){box(L+4,T+6,CW,CH,SHADOW);draw_face(L,T,g.waste[g.waste_n-1],true);}
  else if(sel_kind==3){box(L+4,T+6,CW,CH,SHADOW);draw_face(L,T,sel_col*13+g.found[sel_col]-1,true);}
  else{
   const int base=card_y(sel_col,sel_idx);
   for(int k=sel_idx;k<g.col_n[sel_col];++k){const int yy=T+card_y(sel_col,k)-base;box(L+4,yy+6,CW,CH,SHADOW);draw_face(L,yy,g.col[sel_col][k],k==g.col_n[sel_col]-1);}
  }
 }
if(sol::won(g)){
  unsigned long long seedc=12345;                                   // confetti: the same pieces every time
  static const unsigned cc[6]={0xf3d283,0xe8833a,0xc0392b,0x45d9ff,0x86f08c,0xf6f6f2};
  for(int i=0;i<90;++i){seedc=seedc*6364136223846793005ull+1442695040888963407ull;
   const int cx=int((seedc>>33)%unsigned(win_w-30))+10,cy=int((seedc>>13)%unsigned(win_h-BAR_H-MSG_H-60))+BAR_Y+BAR_H+20;
   const int sz=3+int((seedc>>50)%5);box(cx,cy,sz,sz,cc[(seedc>>20)%6]);}
  const int w=CW*5,h=CH*12/10,x=(win_w-w)/2,y=ROWY+CH/2;
  box(x+4,y+5,w,h,SHADOW);round_rect(x,y,w,h,0x6b4423);round_rect(x+2,y+2,w-4,h-4,0xe3b23c);round_rect(x+4,y+4,w-8,h-8,0xfdf3d0);
  char a[16],b[16],line[64]="Score ";u_to_text((unsigned)g.score,a);u_to_text(g.moves,b);
  append(line,a,sizeof line);append(line,"   Moves ",sizeof line);append(line,b,sizeof line);
  text(x+w/2-text_width(fs+2,1,"You won!")/2,y+h*38/100,fs+2,1,"You won!",0x1d2125);
  text(x+w/2-text_width(fs,0,line)/2,y+h*62/100,fs,0,line,0x1d2125);
  text(x+w/2-text_width(fs,0,"Press N for a new game")/2,y+h*84/100,fs,0,"Press N for a new game",0x1d2125);
 }
}

// ---- hints: say it in words -----------------------------------------------------------------------------
static void card_words(int c,char* out,unsigned cap){out[0]=0;append(out,rank_long(sol::rank(c)),cap);append(out," of ",cap);append(out,suit_name(sol::suit(c)),cap);}
static void make_hint_text(){
 const sol::Hint& h=hints[hint_i];char a[40],b[40];msg[0]=0;
 switch(h.kind){
  case sol::H_DRAW:set_msg(g.stock_n>0?"Hint: turn over a card from the stock.":"Hint: turn the waste pile back over (click the stock).");break;
  case sol::H_STUCK:set_msg("No more moves. Try Undo, or start a New game.");break;
  case sol::H_WASTE_FOUND:case sol::H_COL_FOUND:card_words(h.card,a,sizeof a);set_msg("Hint: send the ");append(msg,a,sizeof msg);append(msg," up to its pile.",sizeof msg);break;
  default:
   card_words(h.card,a,sizeof a);set_msg("Hint: move the ");append(msg,a,sizeof msg);
   if(h.kind==sol::H_COL_COL&&h.idx<g.col_n[h.src]-1)append(msg," and the cards on it",sizeof msg);
   if(g.col_n[h.dst]==0)append(msg," to the empty column.",sizeof msg);
   else{card_words(g.col[h.dst][g.col_n[h.dst]-1],b,sizeof b);append(msg," onto the ",sizeof msg);append(msg,b,sizeof msg);append(msg,".",sizeof msg);}
 }
}
static void do_hint(){
 sel_kind=0;
 if(hint_on&&hint_stamp==g.moves&&hint_n>1)hint_i=(hint_i+1)%hint_n;
 else{hint_n=sol::find_hints(g,hints,32);hint_i=0;}
 hint_on=true;hint_stamp=g.moves;make_hint_text();
}

// ---- actions (each one remembers the game first, so Undo can take it back) ---------------------------------------
static void finished(const sol::Game& before){undo_push(before);clear_hint();msg[0]=0;sel_kind=0;}
static void auto_finish(){            // when nothing is hidden and nothing is left in the stock, the rest plays itself
 if(sol::won(g)||g.stock_n||g.waste_n)return;
 for(int c=0;c<7;++c)for(int k=0;k<g.col_n[c];++k)if(!g.up[c][k])return;
 const sol::Game before=g;if(sol::auto_up(g)>0){undo_push(before);set_msg("Everything left was sent up for you.");}
}
static void act_draw(){const sol::Game b=g;if(sol::draw(g))finished(b);}
static void act_auto(){const sol::Game b=g;const int n=sol::auto_up(g);if(n>0){finished(b);}else set_msg("Nothing can go up to its pile right now.");}
static void act_undo(){if(undo_n==0){set_msg("Nothing to undo.");return;}g=undo_stack[--undo_n];sel_kind=0;clear_hint();set_msg("Undone.");}
static void act_toggle_draw(){g.draw_n=(g.draw_n==3)?1:3;new_game();set_msg(g.draw_n==3?"New game: turning over three cards at a time.":"New game: turning over one card at a time.");}
static void act_back(){back_design=(back_design+1)%NBACKS;char t[24]="Card back ";char n[4];u_to_text((unsigned)back_design+1,n);append(t,n,sizeof t);append(t," of 6",sizeof t);set_msg(t);}

// ---- clicks and drags --------------------------------------------------------------------------------------
enum HitKind{H_NONE,H_BTN,H_STOCK,H_WASTE,H_FOUND,H_COL};
struct Hit{int kind,col,idx;};
static bool inside(int px,int py,int x,int y,int w,int h){return px>=x&&px<x+w&&py>=y&&py<y+h;}
static Hit hit_test(int px,int py){
 for(int i=0;i<NBTN;++i)if(inside(px,py,btn_x(i),BTN_Y,btn_w(i),BTN_H))return {H_BTN,i,0};
 if(inside(px,py,col_x(0),TOPY,CW,CH))return {H_STOCK,0,0};
 {int n=g.shown>0?g.shown:1;if(n>g.waste_n)n=g.waste_n;if(n<1)n=1;
  if(inside(px,py,col_x(1),TOPY,CW+(n-1)*FAN,CH))return {H_WASTE,0,0};}
 for(int su=0;su<4;++su)if(inside(px,py,col_x(3+su),TOPY,CW,CH))return {H_FOUND,su,0};
 for(int c=0;c<7;++c){
  if(px<col_x(c)||px>=col_x(c)+CW)continue;
  if(g.col_n[c]==0){if(inside(px,py,col_x(c),ROWY,CW,CH))return {H_COL,c,-1};continue;}
  for(int k=g.col_n[c]-1;k>=0;--k){
   const int y=card_y(c,k);const int h=(k==g.col_n[c]-1)?CH:strip_h(c,k);
   if(inside(px,py,col_x(c),y,CW,h))return {H_COL,c,k};
  }
 }
 return {H_NONE,0,0};
}
static bool selectable(const Hit& h){
 if(h.kind==H_WASTE)return g.waste_n>0;
 if(h.kind==H_FOUND)return h.col>=0&&h.col<4&&g.found[h.col]>0;       // 0.66.8: a card can come back down
 if(h.kind==H_COL)return h.idx>=0&&h.idx<g.col_n[h.col]&&g.up[h.col][h.idx];
 return false;
}
static void pick(const Hit& h){clear_hint();msg[0]=0;if(h.kind==H_WASTE){sel_kind=1;}else if(h.kind==H_FOUND){sel_kind=3;sel_col=h.col;sel_idx=0;}else{sel_kind=2;sel_col=h.col;sel_idx=h.idx;}}
static bool send_up(){
 if(sel_kind==1)return sol::move_to_foundation(g,-1);
 if(sel_kind==2&&sel_idx==g.col_n[sel_col]-1)return sol::move_to_foundation(g,sel_col);
 return false;
}
static void press_button(int i){
 if(i==0)new_game();else if(i==1)act_undo();else if(i==2)do_hint();else if(i==3)act_auto();else if(i==4)act_back();else act_toggle_draw();
}
static void on_click(int px,int py){
 const Hit h=hit_test(px,py);
 if(h.kind==H_BTN){press_button(h.col);return;}
 if(sol::won(g))return;
 if(h.kind==H_STOCK){act_draw();auto_finish();return;}
 if(sel_kind==0){if(selectable(h))pick(h);return;}
 // something is picked up
 const bool same=(sel_kind==1&&h.kind==H_WASTE)||(sel_kind==2&&h.kind==H_COL&&h.col==sel_col&&h.idx==sel_idx)||(sel_kind==3&&h.kind==H_FOUND&&h.col==sel_col);
 const bool from_pile=sel_kind==3;
 const sol::Game before=g;
 if(same){const bool ok=send_up();sel_kind=0;if(ok){finished(before);auto_finish();}return;}   // click it again: up to its pile (or put it back)
 bool moved=false;
 if(h.kind==H_FOUND)moved=send_up();
 else if(h.kind==H_COL)moved=from_pile?sol::move_from_foundation(g,sel_col,h.col):sel_kind==1?sol::move_to_column(g,-1,0,h.col):sol::move_to_column(g,sel_col,sel_idx,h.col);
 if(moved){finished(before);if(!from_pile)auto_finish();return;}      // (a card just brought down is not sent straight back up)
 if(selectable(h)){pick(h);return;}                                    // not allowed there: pick up what was clicked instead
 sel_kind=0;
}
// the mouse button went down: pick up a card (it may turn into a drag), or remember a click for when it comes up
static void on_down(int px,int py){
 down_x=px;down_y=py;maybe_drag=dragging=pending_click=false;
 if(sol::won(g)){pending_click=true;return;}
 const Hit h=hit_test(px,py);
 if(sel_kind==0&&selectable(h)){
  pick(h);maybe_drag=true;
  const int cx=h.kind==H_FOUND?col_x(3+h.col):col_x(h.kind==H_WASTE?1:h.col)+(h.kind==H_WASTE?(waste_top_x()-col_x(1)):0);
  const int cy=(h.kind==H_WASTE||h.kind==H_FOUND)?TOPY:card_y(h.col,h.idx);
  gdx=px-cx;gdy=py-cy;
  if(h.kind==H_WASTE){gdx=px-waste_top_x();if(gdx<0)gdx=0;if(gdx>=CW)gdx=CW-1;}
 }else pending_click=true;
}
static void on_move(int px,int py){
 if(!maybe_drag)return;
 const int dx=px-down_x,dy=py-down_y;
 if(!dragging&&dx*dx+dy*dy>25){dragging=true;clear_hint();msg[0]=0;}
 if(dragging){drag_px=px;drag_py=py;}
}
static void on_up(int px,int py){
 if(dragging){
  drag_px=px;drag_py=py;
  const Drop d=drop_target(px,py);
  const bool ok=drop_legal(d);
  const sol::Game before=g;
  dragging=false;maybe_drag=false;
  if(ok){
   bool moved=false;
   const bool from_pile=sel_kind==3;
   if(d.kind==2)moved=send_up();
   else moved=from_pile?sol::move_from_foundation(g,sel_col,d.idx):sel_kind==1?sol::move_to_column(g,-1,0,d.idx):sol::move_to_column(g,sel_col,sel_idx,d.idx);
   if(moved){finished(before);if(!from_pile)auto_finish();return;}
  }
  sel_kind=0;                                                  // not a place it can go: it flies back
  return;
 }
 maybe_drag=false;
 if(pending_click){pending_click=false;on_click(down_x,down_y);}
}
static void on_key(char c){
 if(c=='n'||c=='N'){new_game();return;}
 if(c=='h'||c=='H'){do_hint();return;}
 if(c=='u'||c=='U'){act_undo();return;}
 if(c=='b'||c=='B'){act_back();return;}
 if(c=='t'||c=='T'){act_toggle_draw();return;}
 if(c=='a'||c=='A'){sel_kind=0;act_auto();return;}
 if(c=='d'||c=='D'||c==' '){sel_kind=0;if(!sol::won(g)){act_draw();auto_finish();}return;}
 if(c==27){sel_kind=0;dragging=maybe_drag=false;clear_hint();}
}

extern "C" void app_event(){
 Mail* m=mail();
 if(!started){started=true;g.draw_n=1;layout();new_game();}
 switch(m->type){
  case PE_PAINT:win_w=(int)m->a;win_h=(int)m->b;layout();paint();break;
  case PE_DOWN:on_down((int)(long)m->a,(int)(long)m->b);break;
  case PE_MOVE:on_move((int)(long)m->a,(int)(long)m->b);break;
  case PE_UP:on_up((int)(long)m->a,(int)(long)m->b);break;
  case PE_KEY:on_key((char)m->a);break;
  case PE_CLICK:on_click((int)(long)m->a,(int)(long)m->b);break;
  case PE_HOVER:m->ret=0;break;
 }
#ifndef HOST_SHIM
 sys3(SYS_RETURN,0,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
