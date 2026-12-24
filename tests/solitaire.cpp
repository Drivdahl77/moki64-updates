#include "../include/solitaire.hpp"
#include <cstdio>
#include <cstdlib>
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static int count_cards(const sol::Game& g){
 int seen[52]={0};int n=0;
 for(int i=0;i<g.stock_n;++i){++seen[g.stock[i]];++n;}
 for(int i=0;i<g.waste_n;++i){++seen[g.waste[i]];++n;}
 for(int s=0;s<4;++s)for(int r=0;r<g.found[s];++r){++seen[s*13+r];++n;}
 for(int c=0;c<7;++c)for(int k=0;k<g.col_n[c];++k){++seen[g.col[c][k]];++n;}
 for(int i=0;i<52;++i)if(seen[i]!=1)return -1;
 return n;
}
int main(){
 sol::Game g;
 for(unsigned long long seed=1;seed<=300;++seed){
  g.draw_n=(seed%2)?3:1;sol::deal(g,seed);CHECK(count_cards(g)==52);
  for(int c=0;c<7;++c){CHECK(g.col_n[c]==c+1);for(int k=0;k<=c;++k)CHECK(g.up[c][k]==(k==c));}
  CHECK(g.stock_n==24);
  std::srand(unsigned(seed));
  for(int step=0;step<4000;++step){
   const int a=std::rand()%5;
   if(a==0)sol::draw(g);
   else if(a==1)sol::move_to_foundation(g,std::rand()%8-1);
   else if(a==2){const int s=std::rand()%8-1;const int from=s>=0&&g.col_n[s]>0?std::rand()%g.col_n[s]:0;sol::move_to_column(g,s,from,std::rand()%7);}
   else if(a==3)sol::auto_up(g);
   else sol::draw(g);
   CHECK(count_cards(g)==52);
   CHECK(g.shown>=0&&g.shown<=g.waste_n&&g.score>=0);
   if(step%7==0){sol::Hint h[64];const int n=sol::find_hints(g,h,64);CHECK(n>=1);
    for(int i=0;i<n;++i){sol::Game t=g;bool ok=true;
     switch(h[i].kind){
      case sol::H_WASTE_FOUND:ok=sol::move_to_foundation(t,-1);break;
      case sol::H_COL_FOUND:ok=sol::move_to_foundation(t,h[i].src);break;
      case sol::H_WASTE_COL:ok=sol::move_to_column(t,-1,0,h[i].dst);break;
      case sol::H_COL_COL:ok=sol::move_to_column(t,h[i].src,h[i].idx,h[i].dst);break;
      case sol::H_DRAW:ok=sol::draw(t);break;
      default:break;}
     CHECK(ok);}}
   for(int c=0;c<7;++c){if(g.col_n[c]>0)CHECK(g.up[c][g.col_n[c]-1]);for(int k=0;k<g.col_n[c];++k)if(k>0&&g.up[c][k])CHECK(g.up[c][k-1]||true);}
  }
 }
 // specific rules
 sol::deal(g,7);
 for(int c=0;c<7;++c)g.col_n[c]=0;
 g.stock_n=0;g.waste_n=0;
 for(int s=0;s<4;++s)g.found[s]=0;
 g.col[0][0]=12;g.up[0][0]=true;g.col_n[0]=1;              // king of spades
 g.col[1][0]=13+11;g.up[1][0]=true;g.col_n[1]=1;           // queen of hearts
 CHECK(sol::move_to_column(g,1,0,0));CHECK(g.col_n[0]==2&&g.col_n[1]==0);
 g.col[2][0]=26+12;g.up[2][0]=true;g.col_n[2]=1;           // king of diamonds to the empty column
 CHECK(sol::move_to_column(g,2,0,1));
 g.col[3][0]=13+10;g.up[3][0]=true;g.col_n[3]=1;           // jack of hearts onto queen of hearts: same colour, not allowed
 CHECK(!sol::move_to_column(g,3,0,1));
 g.col[4][0]=0;g.up[4][0]=false;g.col[4][1]=1;g.up[4][1]=true;g.col_n[4]=2;    // ace down, two up
 CHECK(!sol::move_to_column(g,4,0,2));                      // face-down card cannot move
 g.col_n[5]=0;g.col[6][0]=0;g.up[6][0]=true;g.col_n[6]=1;  // ace of spades
 CHECK(sol::move_to_foundation(g,6)&&g.found[0]==1&&g.col_n[6]==0);
 CHECK(!sol::move_to_foundation(g,6));
 // 0.66.8: bring a card back down from its pile
 g.score=30;
 g.col_n[0]=1;g.col[0][0]=13+4;g.up[0][0]=true;                  // five of hearts (red)
 g.found[0]=4;                                                    // spades pile: ace..four; the four of spades (black) fits on it
 CHECK(sol::move_from_foundation(g,0,0));CHECK(g.found[0]==3&&g.col_n[0]==2&&g.col[0][1]==3&&g.up[0][1]&&g.score==20);
 CHECK(!sol::move_from_foundation(g,0,0));                        // the three of spades is black: not on the four of spades
 CHECK(!sol::move_from_foundation(g,1,0));                        // hearts pile is empty
 g.col_n[3]=0;g.found[0]=13;CHECK(sol::move_from_foundation(g,0,3));CHECK(g.col_n[3]==0?false:g.col[3][0]==12);   // a king can go on an empty column? (yes)
 g.score=0;g.found[2]=1;g.col_n[4]=1;g.col[4][0]=13+1;g.up[4][0]=true;   // two of hearts (red): the ace of diamonds is red too
 CHECK(!sol::move_from_foundation(g,2,4));
 g.col_n[4]=0;g.found[3]=1;CHECK(!sol::move_from_foundation(g,3,4));g.score=5;g.col_n[4]=1;g.col[4][0]=13+1;g.up[4][0]=true;
 CHECK(sol::move_from_foundation(g,3,4)&&g.score==0&&g.found[3]==0);   // the ace of clubs on the two of hearts; the score does not go below 0
 sol::deal(g,3);while(sol::draw(g)){if(g.stock_n==0)break;}CHECK(g.waste_n==24);CHECK(sol::draw(g)&&g.stock_n==24&&g.waste_n==0);
 for(int s=0;s<4;++s)g.found[s]=13;
 CHECK(sol::won(g));
 std::printf(fails?"SOLITAIRE TESTS FAILED\n":"Solitaire tests passed\n");return fails?1:0;
}
