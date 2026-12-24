// MOKI 64 0.65.0: the rules of Klondike Solitaire (draw one, redeal the waste as often as you like).
// No drawing and no operating system in here, so the same file is tested on the host and used by the game program.
#pragma once
namespace sol{
constexpr int max_col=20;
struct Game{
 unsigned char stock[24];int stock_n;           // cards still face down in the stock (top = last)
 unsigned char waste[24];int waste_n;           // turned over (top = last)
 int found[4];                                  // how many cards of each suit are on its foundation (0..13)
 unsigned char col[7][max_col];bool up[7][max_col];int col_n[7];
 unsigned moves;
 int draw_n;       // 1 or 3 cards turned over at a time
 int shown;        // how many of the newest waste cards are fanned out (draw three)
 int score;
};
// Card number: suit*13+rank. Suits: 0 spades, 1 hearts, 2 diamonds, 3 clubs. Rank 0 = Ace ... 12 = King.
inline int suit(int c){return c/13;}
inline int rank(int c){return c%13;}
inline bool red(int c){const int s=suit(c);return s==1||s==2;}
struct Rng{unsigned long long s;unsigned next(){s^=s<<13;s^=s>>7;s^=s<<17;return unsigned(s>>11);}};
inline void deal(Game& g,unsigned long long seed){
 Rng r{seed?seed:0x9e3779b97f4a7c15ull};for(int i=0;i<8;++i)r.next();
 unsigned char deck[52];for(int i=0;i<52;++i)deck[i]=(unsigned char)i;
 for(int i=51;i>0;--i){const int j=int(r.next()%unsigned(i+1));const unsigned char t=deck[i];deck[i]=deck[j];deck[j]=t;}
 int at=0;
 for(int c=0;c<7;++c){g.col_n[c]=c+1;for(int k=0;k<=c;++k){g.col[c][k]=deck[at++];g.up[c][k]=(k==c);}}
 g.stock_n=0;while(at<52)g.stock[g.stock_n++]=deck[at++];
 g.waste_n=0;for(int s=0;s<4;++s)g.found[s]=0;g.moves=0;g.shown=0;g.score=0;if(g.draw_n!=3)g.draw_n=1;   // draw_n survives a new deal; set it before the first deal
}
inline bool won(const Game& g){for(int s=0;s<4;++s)if(g.found[s]!=13)return false;return true;}
// Turn over one stock card (three in draw-three), or put the waste back when the stock is empty. False if there is nothing to do.
inline bool draw(Game& g){
 if(g.stock_n>0){
  const int n=g.draw_n<g.stock_n?g.draw_n:g.stock_n;
  for(int i=0;i<n;++i)g.waste[g.waste_n++]=g.stock[--g.stock_n];
  g.shown=n;++g.moves;return true;
 }
 if(g.waste_n==0)return false;
 while(g.waste_n>0)g.stock[g.stock_n++]=g.waste[--g.waste_n];
 g.shown=0;++g.moves;
 g.score-=g.draw_n==1?100:20;if(g.score<0)g.score=0;
 return true;
}
inline bool fits_column(const Game& g,int card,int dst){
 if(g.col_n[dst]==0)return rank(card)==12;
 const int top=g.col[dst][g.col_n[dst]-1];
 return g.up[dst][g.col_n[dst]-1]&&red(top)!=red(card)&&rank(top)==rank(card)+1;
}
inline void flip_top(Game& g,int c){if(g.col_n[c]>0&&!g.up[c][g.col_n[c]-1]){g.up[c][g.col_n[c]-1]=true;g.score+=5;}}
inline void waste_used(Game& g){--g.waste_n;if(g.shown>0)--g.shown;}
// Move the cards from index `from` down in column src (or the waste top, src=-1) onto column dst. False if it is not allowed.
inline bool move_to_column(Game& g,int src,int from,int dst){
 if(dst<0||dst>6||src==dst)return false;
 if(src<0){if(g.waste_n==0)return false;const int c=g.waste[g.waste_n-1];if(!fits_column(g,c,dst)||g.col_n[dst]>=max_col)return false;
  g.col[dst][g.col_n[dst]]=(unsigned char)c;g.up[dst][g.col_n[dst]++]=true;waste_used(g);g.score+=5;++g.moves;return true;}
 if(src>6||from<0||from>=g.col_n[src]||!g.up[src][from])return false;
 const int n=g.col_n[src]-from;if(!fits_column(g,g.col[src][from],dst)||g.col_n[dst]+n>max_col)return false;
 for(int k=0;k<n;++k){g.col[dst][g.col_n[dst]]=g.col[src][from+k];g.up[dst][g.col_n[dst]++]=true;}
 g.col_n[src]=from;flip_top(g,src);++g.moves;return true;
}
// Move the waste top (src=-1) or the last card of a column to its foundation.
inline bool move_to_foundation(Game& g,int src){
 int c;
 if(src<0){if(g.waste_n==0)return false;c=g.waste[g.waste_n-1];}
 else{if(src>6||g.col_n[src]==0||!g.up[src][g.col_n[src]-1])return false;c=g.col[src][g.col_n[src]-1];}
 if(rank(c)!=g.found[suit(c)])return false;
 ++g.found[suit(c)];g.score+=10;
 if(src<0)waste_used(g);else{--g.col_n[src];flip_top(g,src);}
 ++g.moves;return true;
}
// 0.66.8: bring the top card of a foundation pile (suit s) back down onto column dst. The 10 points it earned are taken back.
inline bool move_from_foundation(Game& g,int s,int dst){
 if(s<0||s>3||dst<0||dst>6||g.found[s]<=0)return false;
 const int c=s*13+g.found[s]-1;
 if(!fits_column(g,c,dst)||g.col_n[dst]>=max_col)return false;
 g.col[dst][g.col_n[dst]]=(unsigned char)c;g.up[dst][g.col_n[dst]++]=true;
 --g.found[s];g.score-=10;if(g.score<0)g.score=0;++g.moves;return true;
}
// Sends every card that can go up to its foundation. Returns how many moved.
inline int auto_up(Game& g){
 int total=0;bool again=true;
 while(again){again=false;
  if(move_to_foundation(g,-1)){++total;again=true;}
  for(int c=0;c<7;++c)if(move_to_foundation(g,c)){++total;again=true;}
 }
 return total;
}

// ---- hints -----------------------------------------------------------------------------------------------
enum HintKind{H_NONE=0,H_DRAW,H_WASTE_COL,H_WASTE_FOUND,H_COL_COL,H_COL_FOUND,H_STUCK};
struct Hint{int kind,src,idx,dst,card;};   // src: column (or -1 waste); idx: first card of the run; dst: column; card: the card that moves
// Can any card still in the stock or waste be played right now (so that turning cards over is worth it)?
inline bool pile_playable(const Game& g){
 auto ok=[&](int c){
  if(rank(c)==g.found[suit(c)])return true;
  for(int d=0;d<7;++d)if(fits_column(g,c,d))return true;
  return false;};
 for(int i=0;i<g.stock_n;++i)if(ok(g.stock[i]))return true;
 for(int i=0;i<g.waste_n;++i)if(ok(g.waste[i]))return true;
 return false;
}
inline int first_up(const Game& g,int c){for(int k=0;k<g.col_n[c];++k)if(g.up[c][k])return k;return g.col_n[c];}
// Fills `out` with useful moves, best first. Always returns at least one entry (H_STUCK when nothing is left to try).
inline int find_hints(const Game& g,Hint* out,int max){
 int n=0;
 auto add=[&](int kind,int src,int idx,int dst,int card){if(n<max)out[n++]=Hint{kind,src,idx,dst,card};};
 if(g.waste_n>0){const int c=g.waste[g.waste_n-1];if(rank(c)==g.found[suit(c)])add(H_WASTE_FOUND,-1,0,suit(c),c);}
 for(int s=0;s<7;++s)if(g.col_n[s]>0&&g.up[s][g.col_n[s]-1]){const int c=g.col[s][g.col_n[s]-1];if(rank(c)==g.found[suit(c)])add(H_COL_FOUND,s,g.col_n[s]-1,suit(c),c);}
 for(int s=0;s<7;++s){                                   // moves that turn over a hidden card
  const int f=first_up(g,s);if(f>=g.col_n[s]||f==0)continue;
  for(int d=0;d<7;++d)if(d!=s&&fits_column(g,g.col[s][f],d))add(H_COL_COL,s,f,d,g.col[s][f]);
 }
 if(g.waste_n>0){const int c=g.waste[g.waste_n-1];
  for(int d=0;d<7;++d)if(fits_column(g,c,d))add(H_WASTE_COL,-1,0,d,c);}
 for(int s=0;s<7;++s){                                   // moves that empty a column (a king is not worth moving to another empty one)
  const int f=first_up(g,s);if(f!=0||g.col_n[s]==0)continue;
  for(int d=0;d<7;++d)if(d!=s&&g.col_n[d]>0&&fits_column(g,g.col[s][0],d))add(H_COL_COL,s,0,d,g.col[s][0]);
 }
 if(g.stock_n>0||(g.waste_n>0&&pile_playable(g)))add(H_DRAW,-1,0,0,-1);
 if(n==0)add(H_STUCK,-1,0,0,-1);
 return n;
}
}
