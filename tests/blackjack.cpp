// Blackjack's rules (include/blackjack.hpp): made-up hands, the money, and a few million rounds by the book, whose result is known.
#include "blackjack.hpp"
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <initializer_list>
using namespace bj;static int fails=0;static long checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);if(++fails>20)std::exit(1);}}while(0)
static constinit Game g;static constinit const Game fresh;
// The cards that come next; the deal goes Earl, you, Rosie, dealer, twice (who is not in gets none). 1 = ace, 10 to 13
static void stack(std::initializer_list<int> r){g.at=0;int i=0;for(int x:r)g.shoe[i]=uint8_t(x-1+13*(i%4)),++i;for(;i<shoe_n;++i)g.shoe[i]=uint8_t(1);}
static void alone(long bet,std::initializer_list<int> r){g.phase=Phase::Bet;for(auto& p:g.s){p.money=start_money;p.bet=0;}g.s[you].bet=bet;stack(r);CHECK(g.begin());while(g.step());}
static void rest(){while(g.step());CHECK(g.phase==Phase::Done);}
int main(){
 const long B=10*dollar;
 alone(B,{1,9,13,8});CHECK(g.phase==Phase::Done&&g.s[you].h[0].result==Natural&&g.s[you].money==start_money+B*3/2&&g.dealer.n==2);
 alone(B,{1,1,13,12});CHECK(g.s[you].h[0].result==Push&&g.s[you].money==start_money);
 alone(B,{10,1,9,12});CHECK(g.phase==Phase::Done&&g.s[you].h[0].result==Lose&&g.s[you].money==start_money-B);                                 // the dealer's blackjack: no chance to double
 alone(B,{10,13,9,1});CHECK(g.phase==Phase::Done&&g.s[you].h[0].result==Lose);
 alone(B,{5,6,6,10,10,5});CHECK(g.your_turn()&&g.allowed(Double)&&!g.allowed(Split));CHECK(g.act(Double));rest();CHECK(g.s[you].h[0].result==Push&&g.s[you].h[0].total()==21&&g.dealer.total()==21&&g.s[you].money==start_money);
 alone(B,{5,6,6,10,10,10});CHECK(g.act(Double));rest();CHECK(g.dealer.total()==26&&g.s[you].money==start_money+2*B);
 alone(B,{10,7,6,10,10});CHECK(g.act(Hit));CHECK(!g.act(Hit));rest();CHECK(g.s[you].h[0].result==Bust&&g.dealer.n==2&&g.s[you].money==start_money-B);          // all out: the dealer draws nothing
 alone(B,{10,1,8,6});CHECK(g.act(Stand));rest();CHECK(g.dealer.n==2&&g.dealer.total()==17&&g.s[you].h[0].result==Win);                         // the dealer stands on a soft 17
 // split eights, again, and double one of them
 alone(B,{8,6,8,10, 8,3, 10, 10, 2, 10, 10});CHECK(g.allowed(Split)&&g.act(Split));while(g.step());CHECK(g.s[you].n==2&&g.s[you].h[0].n==2&&g.allowed(Split));CHECK(g.act(Split));while(g.step());
 CHECK(g.s[you].n==3&&g.s[you].h[0].total()==11&&g.act(Double));CHECK(g.s[you].h[0].total()==21&&g.s[you].h[0].bet==2*B);while(g.step());CHECK(g.hand==1&&g.act(Stand));while(g.step());CHECK(g.hand==2&&g.act(Stand));rest();
 CHECK(g.net(you)==g.s[you].money-start_money);
 // split aces: one card each, 21 is not a blackjack
 alone(B,{1,9,1,8, 10,5});CHECK(g.act(Split));rest();CHECK(g.s[you].n==2&&g.s[you].h[0].result==Win&&g.s[you].h[1].result==Lose&&g.s[you].h[0].paid==2*B&&g.s[you].money==start_money);
 // not enough money
 g.phase=Phase::Bet;for(auto& p:g.s)p.bet=0;g.s[you].money=B+2;g.s[you].bet=B;stack({5,6,5,10});CHECK(g.begin());while(g.step());CHECK(!g.allowed(Double)&&!g.allowed(Split)&&g.act(Stand));rest();
 g.s[you].bet=g.s[you].money+2;CHECK(!g.begin());for(auto& p:g.s)p.bet=0;CHECK(!g.begin());
 // the shuffle: every card six times; each place about equally often
 {static long where[52];for(int k=0;k<20000;++k){g.shuffle();if(k<50){int c[52]={};for(uint8_t x:g.shoe)++c[x];for(int x:c)CHECK(x==6);}++where[g.shoe[0]];}for(long x:where)CHECK(std::labs(x-20000/52)<110);}
 // three at the table: no money comes from nowhere, and the shoe is cut in time
 {srand(3);g=fresh;g.seed=99;
  for(int k=0;k<300000;++k){g.others();auto& p=g.s[you];if(p.money<min_bet)p.money+=start_money;long b=min_bet*(1+rand()%20);p.bet=b>p.money?p.money/min_bet*min_bet:b;if(rand()%9==0)p.bet=0;
   long had[3];for(int i=0;i<3;++i)had[i]=g.s[i].money;CHECK(g.begin());int n=0;
   while(g.phase!=Phase::Done){CHECK(++n<300);if(g.step())continue;CHECK(g.your_turn());const Act a=Act(rand()%4);if(!g.act(a))g.act(rand()%2?Hit:Stand);}
   for(int i=0;i<3;++i){CHECK(g.s[i].money==had[i]+g.net(i)&&g.s[i].money>=0&&g.s[i].n<=(i==you?4:2));if(g.s[i].in)for(int q=0;q<g.s[i].n;++q)CHECK(g.s[i].h[q].n>=2&&g.s[i].h[q].result!=None);}
   CHECK(!g.hole&&g.at<=shoe_n);}}
 // by the book the house keeps about 0.4 of every 100 dollars with these rules
 {g=fresh;g.seed=12345;double net=0,sq=0;const long N=12000000;
  for(long k=0;k<N;++k){for(auto& p:g.s){p.money=100000;p.bet=0;}g.s[you].bet=2;g.begin();while(g.phase!=Phase::Done)if(!g.step())g.act(book(g.s[you].h[g.hand],g.up(),g.can_double(you),g.can_split(you)));const double v=double(g.net(you))/2;net+=v;sq+=v*v;}
  const double m=100*net/double(N),e=100*std::sqrt(sq/double(N)/double(N));std::printf("by the book: %.3f of 100 dollars (give or take %.3f)\n",m,e);CHECK(m>-0.55&&m<-0.28);}
 // Earl's way costs more
 {g=fresh;g.seed=7;double net=0;const long N=3000000;for(long k=0;k<N;++k){for(auto& p:g.s){p.money=100000;p.bet=0;}g.s[0].bet=2;g.begin();while(g.step());net+=double(g.net(0))/2;}std::printf("Earl's way: %.2f of 100 dollars\n",100*net/double(N));CHECK(net<-0.02*double(N)&&net>-0.10*double(N));}
 std::printf("%s blackjack rules: %ld checks\n",fails?"FAILED":"PASS",checks);return fails!=0;}
