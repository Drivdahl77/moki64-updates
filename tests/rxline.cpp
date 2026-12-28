// The Wi-Fi card's buffers (include/rxline.hpp).
#include "rxline.hpp"
#include <cassert>
#include <cstdio>
#include <deque>
#include <cstdlib>
int main(){
 rxline::Line<4> l;int b[4];for(int& x:b){x=l.give();assert(x>=0);}assert(l.give()==-1&&l.out==4&&l.next()==-1);
 l.filled(unsigned(b[2]),70,true);l.filled(unsigned(b[0]),80,false);assert(l.next()==b[2]&&l.len[b[2]]==70&&l.good[b[2]]);
 assert(l.give()==-1);l.back(unsigned(b[2]));assert(l.give()==b[2]);assert(l.next()==b[0]&&!l.good[b[0]]);l.back(unsigned(b[0]));l.back(unsigned(b[0]));
 assert(l.most==2&&l.full==0);l.filled(9,1,true);l.filled(unsigned(b[0]),1,true);assert(l.done==0);            // nonsense changes nothing
 // a card and a slow reader: nothing is lost, doubled or out of order
 rxline::Line<48> k;std::deque<int> card;unsigned sent=0,got=0;std::deque<unsigned> number;srand(1);
 for(int round=0;round<200000;++round){
  for(int i;(i=k.give())>=0;)card.push_back(i);
  assert(card.size()+k.done==48&&k.out==card.size());
  for(int n=rand()%60;n--&&!card.empty();){const int i=card.front();card.pop_front();k.filled(unsigned(i),++sent,true);}
  for(int n=rand()%60;n--;){const int i=k.next();if(i<0)break;assert(k.len[i]==++got);k.back(unsigned(i));}
 }
 assert(k.most==48&&k.full>0&&got>1000000&&got+k.done==sent);
 k.count_again();assert(!k.most&&!k.full);puts("PASS the Wi-Fi card's buffers");}
