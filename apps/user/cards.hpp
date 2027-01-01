// The playing cards: faces, court pictures, six backs, and the small drawing helpers. Solitaire and Blackjack share them (0.112.0; until then they were part of
// apps/user/solitaire_app.cpp). Each program works out CW and CH (a card's size), fs (the lettering) and the rest in its own layout().
#pragma once
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-variable"
#pragma GCC diagnostic ignored "-Wunused-const-variable"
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

static int CW=72,CH=96,fs=2,sc=1,PAD=6,asc=14,desc=4,asc2=18;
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

