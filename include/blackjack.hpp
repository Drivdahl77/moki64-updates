// Blackjack (0.112.0): the rules, the shoe, and how the two other players think. No drawing in here: apps/user/blackjack_app.cpp shows it.
// Six decks, blackjack pays 3 to 2, the dealer stands on every 17 and looks for blackjack first. Any two cards can be doubled, also after a split; a pair can be split
// until there are four hands; split aces get one card each. Money is counted in half dollars, because a blackjack on $5 pays $7.50.
// 0.113.0: a hand in the middle can be kept (Record). The shoe is worked out from one number (deck), and the other two and the dealer always do the same with the same cards,
// so the number, the place in the shoe, the money, the bets and your own decisions are enough to come back to the same table.
// Cards: suit*13+rank, rank 0 = Ace ... 12 = King, as in Solitaire.
#pragma once
#include <stdint.h>
namespace bj{
constexpr int seats=3,you=1,decks=6,shoe_n=52*decks,max_hands=4,max_cards=22;
constexpr long dollar=2,start_money=1000*dollar,min_bet=5*dollar,max_bet=1000*dollar;
enum Act{Stand,Hit,Double,Split};
enum class Phase{Bet,Deal,Play,Dealer,Done};
enum Result{None,Bust,Lose,Push,Win,Natural};                            // Natural: an ace and a ten, paid 3 to 2
constexpr int value(int card){const int r=card%13;return r==0?11:r>=9?10:r+1;}
struct Hand{
 uint8_t card[max_cards]={};int n=0;long bet=0,paid=0;bool doubled=false,done=false,split=false;Result result=None;
 void clear(){*this=Hand{};}
 int total(bool& soft)const{int t=0,aces=0;for(int i=0;i<n;++i){const int v=value(card[i]);t+=v;aces+=v==11;}while(t>21&&aces){t-=10;--aces;}soft=aces>0;return t;}
 int total()const{bool s;return total(s);}
 bool natural()const{return n==2&&!split&&total()==21;}
 bool pair()const{return n==2&&value(card[0])==value(card[1]);}
};
struct Seat{Hand h[max_hands]={};int n=0;long money=start_money,bet=0;bool in=false;};
// What the book says (basic strategy for these rules). up: the dealer's card, 2 to 11
inline Act book(const Hand& h,int up,bool can_double,bool can_split){
 bool soft;const int t=h.total(soft);
 if(can_split&&h.pair()){
  const int v=value(h.card[0]);
  if(v==11||v==8)return Split;
  if((v==2||v==3||v==7)&&up<=7)return Split;
  if(v==4&&(up==5||up==6))return Split;
  if(v==6&&up<=6)return Split;
  if(v==9&&(up<=6||up==8||up==9))return Split;}
 if(soft){
  if(t>=19)return Stand;
  const bool d=up<=6&&up>=(t<=14?5:t<=16?4:3);
  if(d&&can_double)return Double;
  return t==18&&up<=8?Stand:Hit;}
 if(can_double&&((t==9&&up>=3&&up<=6)||(t==10&&up<=9)||(t==11&&up<=10)))return Double;
 if(t>=17||(t>=13&&up<=6)||(t==12&&up>=4&&up<=6))return Stand;
 return Hit;}
// Earl (seat 0) goes by feeling: he doubles whenever it looks good, and never stands on a 16 or less. Rosie (seat 2) goes by the book.
inline Act mind(int seat,const Hand& h,int up,bool can_double,bool can_split){
 if(seat!=0)return book(h,up,can_double,can_split);
 bool soft;const int t=h.total(soft),v=value(h.card[0]);
 if(can_split&&h.pair()&&v!=10&&v!=5)return Split;
 if(can_double&&!soft&&t>=9&&t<=11)return Double;
 return soft?(t>=18?Stand:Hit):t>=17?Stand:Hit;}
struct Record{uint64_t deck=1;int at=0;long money[seats]={},bet[seats]={};static constexpr int room=60;char moves[room+1]={};int n=0;bool full=false;};   // moves: '1'+Act; full: more than fit, the last ones are missing
struct Game{
 uint8_t shoe[shoe_n]={};int at=shoe_n;uint64_t seed=1,deck=1;Record rec{};
 Seat s[seats]={};Hand dealer{};bool hole=true;                               // hole: the dealer's second card lies face down
 Phase phase=Phase::Bet;int turn=0,hand=0,dealt=0;bool shuffled=false;
 // what the last step() did, for the picture: who got a card (seats: the dealer), in which hand; or nobody (-1)
 int got=-1,got_hand=0;int did=-1;Act what=Stand;
 static uint64_t next(uint64_t& from){uint64_t z=(from+=0x9e3779b97f4a7c15ull);z=(z^(z>>30))*0xbf58476d1ce4e5b9ull;z=(z^(z>>27))*0x94d049bb133111ebull;return z^(z>>31);}
 static uint32_t below(uint64_t& from,uint32_t n){const uint32_t most=0xffffffffu-0xffffffffu%n;uint32_t v;do v=uint32_t(next(from)>>32);while(v>=most);return v%n;}
 uint32_t below(uint32_t n){return below(seed,n);}
 void lay(uint64_t d){deck=d;uint64_t r=d;for(int i=0;i<shoe_n;++i)shoe[i]=uint8_t(i%52);for(int i=shoe_n-1;i>0;--i){const int k=int(below(r,uint32_t(i+1)));const uint8_t c=shoe[i];shoe[i]=shoe[k];shoe[k]=c;}at=0;}
 void shuffle(){lay(next(seed)>>8);shuffled=true;}                       // 56 bits: the number is written down in a file
 int left()const{return shoe_n-at;}
 void give(int seat,int h){if(at>=shoe_n){uint64_t d=deck;lay(next(d)>>8);shuffled=true;}Hand& to=seat==seats?dealer:s[seat].h[h];if(to.n<max_cards)to.card[to.n++]=shoe[at++];got=seat;got_hand=h;}
 int up()const{return value(dealer.card[0]);}
 // Everybody's bet is down (Seat::bet; 0 sits out). False: there is nobody, or a bet is more than that player has
 bool begin(){
  if(phase!=Phase::Bet&&phase!=Phase::Done)return false;
  bool any=false;for(const auto& p:s){if(p.bet<0||p.bet>p.money)return false;any|=p.bet>0;}
  if(!any)return false;
  shuffled=false;if(left()<shoe_n/4)shuffle();                           // the cut card: a quarter of the shoe is never played
  rec=Record{};rec.deck=deck;rec.at=at;for(int i=0;i<seats;++i){rec.money[i]=s[i].money;rec.bet[i]=s[i].bet;}
  for(auto& p:s){for(auto& h:p.h)h.clear();p.in=p.bet>0;p.n=p.in?1:0;if(p.in){p.money-=p.bet;p.h[0].bet=p.bet;}}
  dealer.clear();hole=true;dealt=0;turn=0;hand=0;got=did=-1;phase=Phase::Deal;return true;}
 bool can_double(int seat)const{const Seat& p=s[seat];const Hand& h=p.h[hand];return h.n==2&&!h.done&&p.money>=h.bet;}
 bool can_split(int seat)const{const Seat& p=s[seat];const Hand& h=p.h[hand];return h.pair()&&!h.done&&p.n<(seat==you?max_hands:2)&&p.money>=h.bet&&!(h.split&&value(h.card[0])==11);}
 bool your_turn()const{return phase==Phase::Play&&turn==you&&s[you].in&&hand<s[you].n&&!s[you].h[hand].done&&s[you].h[hand].n>=2&&s[you].h[hand].total()<21;}
 bool allowed(Act a)const{return your_turn()&&(a==Double?can_double(you):a==Split?can_split(you):true);}
 void apply(Act a){                                                      // for the hand whose turn it is
  Seat& p=s[turn];Hand& h=p.h[hand];got=-1;did=turn;what=a;
  if(a==Stand){h.done=true;return;}
  if(a==Hit){give(turn,hand);if(h.total()>=21)h.done=true;return;}
  p.money-=h.bet;
  if(a==Double){h.bet*=2;h.doubled=true;give(turn,hand);h.done=true;return;}
  for(int i=p.n;i>hand+1;--i)p.h[i]=p.h[i-1];                            // split: the new hand goes right beside this one
  ++p.n;Hand& b=p.h[hand+1];b.clear();b.bet=h.bet;b.card[0]=h.card[1];b.n=1;h.n=1;h.split=b.split=true;}
 bool act(Act a){if(!allowed(a))return false;if(rec.n<Record::room)rec.moves[rec.n++]=char('1'+a);else rec.full=true;apply(a);return true;}
 // Back to a hand that was left in the middle, just after your last decision. False: that is no hand of this game, and the money is as it was before it
 bool resume(const Record& r){
  bool good=r.at>=0&&r.at<=shoe_n-shoe_n/4&&r.n>=0&&r.n<=Record::room;phase=Phase::Bet;
  for(int i=0;i<seats;++i){s[i].money=r.money[i];s[i].bet=r.bet[i];good&=r.bet[i]>=0&&r.bet[i]<=(i==you?max_bet:r.money[i])&&r.bet[i]%min_bet==0;}
  if(good){lay(r.deck);at=r.at;good=begin();}
  for(int k=0;good&&k<r.n;++k){while(step());good=r.moves[k]>='1'&&r.moves[k]<='4'&&act(Act(r.moves[k]-'1'));}
  if(!good){for(int i=0;i<seats;++i){s[i].money=r.money[i];s[i].bet=0;s[i].n=0;s[i].in=false;}dealer.clear();phase=Phase::Bet;}
  got=did=-1;return good;}
 // One thing happens: a card, a decision, a turn that goes on. False: it is waiting for you, or nothing is going on
 bool step(){
  got=did=-1;
  if(phase==Phase::Deal){
   while(dealt<2*(seats+1)){const int who=dealt++%(seats+1);if(who==seats||s[who].in){give(who,0);return true;}}
   if(up()>=10&&dealer.total()==21){phase=Phase::Dealer;return true;}    // the dealer has looked: it is over at once
   for(auto& p:s)if(p.in&&p.h[0].natural())p.h[0].done=true;
   phase=Phase::Play;turn=hand=0;return true;}
  if(phase==Phase::Play){
   while(turn<seats){
    Seat& p=s[turn];
    if(!p.in||hand>=p.n){++turn;hand=0;continue;}
    Hand& h=p.h[hand];
    if(h.n==1){give(turn,hand);if(value(h.card[0])==11||h.total()==21)h.done=true;return true;}                                                             // the second card after a split
    if(h.done||h.total()>=21){h.done=true;++hand;continue;}
    if(turn==you)return false;
    apply(mind(turn,h,up(),can_double(turn),can_split(turn)));return true;}
   phase=Phase::Dealer;return true;}
  if(phase==Phase::Dealer){
   if(hole){hole=false;return true;}
   bool play=false;for(const auto& p:s)for(int i=0;i<p.n;++i)play|=!p.h[i].natural()&&p.h[i].total()<=21;                                                   // somebody is still in it
   if(play&&dealer.total()<17){give(seats,0);return true;}
   settle();phase=Phase::Done;return true;}
  return false;}
 void settle(){
  const int d=dealer.total();const bool dn=dealer.natural();
  for(auto& p:s)for(int i=0;i<p.n;++i){Hand& h=p.h[i];const int t=h.total();
   h.result=t>21?Bust:h.natural()?dn?Push:Natural:dn?Lose:d>21||t>d?Win:t==d?Push:Lose;
   h.paid=h.result==Natural?h.bet*5/2:h.result==Win?h.bet*2:h.result==Push?h.bet:0;p.money+=h.paid;}}
 long net(int seat)const{long v=0;for(int i=0;i<s[seat].n;++i)v+=s[seat].h[i].paid-s[seat].h[i].bet;return v;}
 // What the other two put down: Rosie always about the same, Earl more when he has just won
 void others(){
  for(int i=0;i<seats;++i){if(i==you)continue;Seat& p=s[i];
   if(p.money<min_bet)p.money+=start_money;
   const long won=phase==Phase::Done?net(i):0;long b=i==0?(won>0?100+25*long(below(7)):25+25*long(below(4))):25+5*long(below(2))*5;
   b*=dollar;if(b>p.money)b=p.money/min_bet*min_bet;p.bet=b;}}
};
}
