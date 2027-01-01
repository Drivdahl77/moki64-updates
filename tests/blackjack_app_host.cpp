// Plays the Blackjack program (apps/user/blackjack_app.cpp) by clicking and typing, and watches that nothing is drawn outside its window.
#define HOST_SHIM 1
#include "../apps/user/blackjack_app.cpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
Mail host_mail;static int W=820,H=680,fails=0;static long checks=0,drawn=0;static std::string file,last_out;static bool painting=false,broken=false;
static void out(const char* what,int x,int y,int w,int h){last_out=std::string(what)+" "+std::to_string(x)+","+std::to_string(y)+" "+std::to_string(w)+"x"+std::to_string(h);}
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64){
 if(n==SYS_BOX){++drawn;int x=int(a),y=int(b),w=int(c),h=int(d);if(!painting||x<0||y<31||x+w>W||y+h>H)out("box",x,y,w,h);return 0;}
 if(n==SYS_TEXT||n==SYS_TEXTW){UText* t=(UText*)a;int w=int(strlen(t->text))*(t->size>=4?16:t->size==3?13:9);if(t->maxw>0&&w>t->maxw)w=t->maxw;if(n==SYS_TEXT&&(!painting||t->x<0||t->x+w>W||t->y>H||t->y<40))out(t->text,t->x,t->y,w,0);return unsigned(w);}
 if(n==SYS_BLIT){UBlit* q=(UBlit*)a;if(!painting||q->x<0||q->y<31||q->x+q->w>W||q->y+q->h>H)out("picture",q->x,q->y,q->w,q->h);return 0;}
 if(n==SYS_METRICS)return a>=3?(19ul<<16)|6:(14ul<<16)|4;
 if(n==SYS_TICKS)return u64(rand())*977;
 if(n==SYS_SCORE_GET){if(file.size()>b)return 0;memcpy((void*)a,file.data(),file.size());return file.size();}
 if(n==SYS_SCORE_PUT){if(broken||b>256)return ~0ul;file.assign((const char*)a,b);return 0;}
 return ~0ul;}
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line %d: %s   (%dx%d) %s\n",__LINE__,#x,W,H,last_out.c_str());if(++fails>12)std::exit(1);}}while(0)
static u64 ev(u64 t,u64 a=0,u64 b=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;app_event();return host_mail.ret;}
static void show(){painting=true;last_out.clear();ev(PE_PAINT,u64(W),u64(H));painting=false;CHECK(last_out.empty());last_out.clear();}
static void click(int i){const Spot s=spot[i];ev(PE_DOWN,u64(s.x+s.w/2),u64(s.y+s.h/2));show();ev(PE_UP,u64(s.x+s.w/2),u64(s.y+s.h/2));show();}
static void key(const char* k){for(;*k;++k)ev(PE_KEY,u64(*k));show();}
static void run(bool look){int n=0;while(g.phase!=bj::Phase::Done&&g.phase!=bj::Phase::Bet&&!g.your_turn()){CHECK(++n<4000);if(ev(PE_TICK,33)&&look)show();}show();}
int main(){
 show();CHECK(g.phase==bj::Phase::Bet&&bet==25*bj::dollar&&!g.s[1].n);
 for(int k=0;k<5;++k)CHECK(ev(PE_TICK,33)==0);                           // nothing happens: no new picture
 click(B_CLEAR);CHECK(!bet&&spot[B_DEAL].dim);click(B_DEAL);CHECK(g.phase==bj::Phase::Bet);click(B_CHIP+2);click(B_CHIP);CHECK(bet==105*bj::dollar);click(B_CHIP+3);CHECK(bet==605*bj::dollar);click(B_CHIP+3);CHECK(bet==605*bj::dollar);
 key("c1111");CHECK(bet==20*bj::dollar);click(B_DEAL);CHECK(g.phase==bj::Phase::Deal&&g.s[1].money==980*bj::dollar);run(true);
 // play on, in windows of many sizes, everything looked at
 const int sizes[][2]={{820,680},{640,420},{1900,1000},{500,700},{1100,560},{820,600},{1366,690}};int splits=0,most=0;
 srand(1);for(int r=0;r<1400;++r){
  const auto& z=sizes[r%7];W=z[0];H=z[1];show();int n=0;
  while(g.phase!=bj::Phase::Done&&g.phase!=bj::Phase::Bet){run(r<70);if(!g.your_turn())break;CHECK(++n<60);if(tip<0)CHECK(strstr(msg,"you have")||strstr(msg,"You have")||strstr(msg,"You can only"));
   if(r%5==0){click(B_TIP);CHECK(tip>=B_HIT&&tip<=B_SPLIT);click(tip);}
   else if(g.allowed(bj::Split)){click(B_SPLIT);++splits;}else click(rand()%3==0?B_DOUBLE:rand()%2?B_HIT:B_STAND);
   if(g.s[1].n>most)most=g.s[1].n;}
  CHECK(!file.empty()&&file.size()<=256);const long m=g.s[1].money;
  if(r%50==49){started=false;const long e=g.s[0].money;g=bj::Game{};bet=0;ev(PE_KEY,'x');CHECK((g.s[1].money==m||m<bj::min_bet)&&g.s[0].money==e&&bet>0);}                          // closed and opened again
  if(g.phase==bj::Phase::Done&&r%3==0){show();click(B_CHANGE);CHECK(g.phase==bj::Phase::Bet);show();if(r%2)click(B_CHIP+rand()%4);}
  key("\n");if(g.phase==bj::Phase::Bet){if(!bet)key("1");key("\n");}
  CHECK(g.phase==bj::Phase::Deal);}
 CHECK(splits>20&&most==4);
 // left in the middle of a hand, everywhere: the same table comes back, and the hand ends with the same money as without leaving
 {int middles=0;size_t longest=0;srand(5);
  auto same=[](const bj::Game& a,const bj::Game& b){if(a.phase!=b.phase||a.turn!=b.turn||a.hand!=b.hand||a.at!=b.at||a.hole!=b.hole||a.dealer.n!=b.dealer.n||memcmp(a.shoe,b.shoe,sizeof a.shoe)||memcmp(a.dealer.card,b.dealer.card,sizeof a.dealer.card))return false;
   for(int i=0;i<3;++i){const auto&p=a.s[i],&q=b.s[i];if(p.money!=q.money||p.n!=q.n||p.in!=q.in)return false;for(int h=0;h<p.n;++h)if(p.h[h].n!=q.h[h].n||p.h[h].bet!=q.h[h].bet||p.h[h].done!=q.h[h].done||p.h[h].split!=q.h[h].split||memcmp(p.h[h].card,q.h[h].card,sizeof p.h[h].card))return false;}return true;};
  auto reopen=[]{started=false;const long s=staked,t=taken,l=lent,h=hands,w=won,b=bet,m=g.s[1].money;const bool idle=g.phase==bj::Phase::Done;g=bj::Game{};bet=best=0;hands=won=staked=taken=lent=0;tip=-1;sure=0;pressed=-1;ev(PE_KEY,'x');CHECK(staked==s+(idle&&m<bj::min_bet?bj::start_money:0)&&taken==t&&lent==l&&hands==h&&won==w&&(bet==b||(idle&&m<b)));show();};
  for(int r=0;r<3000;++r){
   run(false);int n=0;
   while(g.phase!=bj::Phase::Done&&g.phase!=bj::Phase::Bet){
    if(g.your_turn()){if(file.size()>longest)longest=file.size();const bj::Game was=g;reopen();run(false);CHECK(same(was,g));++middles;
     if(g.allowed(bj::Split))key("p");else key(rand()%3==0?"h":rand()%2?"d":"s");
     if(rand()%2){bj::Game on=g;while(on.phase!=bj::Phase::Done&&on.step());reopen();while(g.phase!=bj::Phase::Done&&g.step());g.phase==bj::Phase::Done?finish():void();CHECK(same(on,g));}}
    run(false);CHECK(++n<100);}
   if(rand()%40==0)reopen();
   key("\n");if(g.phase==bj::Phase::Bet)key("\n");
   if(rand()%5==0){for(int k=rand()%12;k-->0;)ev(PE_TICK,33);reopen();}}
  CHECK(middles>1500&&longest<=256);std::printf("left and came back %d times in the middle of a hand, longest file %d\n",middles,int(longest));}
 // cash out: not in a hand; asks first; the sums; the empty chair is kept; sit down again. In every window size
 for(const auto& z:sizes){W=z[0];H=z[1];show();run(false);while(g.phase!=bj::Phase::Done&&g.phase!=bj::Phase::Bet){key("s");run(false);}
  key("\n");if(g.phase==bj::Phase::Bet)key("\n");CHECK(spot[B_CASH].dim);click(B_CASH);CHECK(!away&&!sure);run(false);while(g.phase!=bj::Phase::Done){key("s");run(false);}
  const long have=g.s[1].money,in=staked,t=taken,l=lent,v=visits;click(B_CASH);CHECK(sure==B_CASH&&!away);click(B_TIP);CHECK(!sure&&!away);click(B_CASH);click(B_CASH);
  CHECK(away&&g.s[1].money==0&&taken==t+have&&lent==l+in&&visits==v+1&&spot[B_SIT].on&&!spot[B_DEAL].on&&last_out_money==have);
  key("hsdpc1234oott");click(B_CASH);CHECK(away&&taken==t+have&&!bj::Game(g).s[1].n);click(B_SAVE);CHECK(strstr(msg,"Saved"));
  started=false;g=bj::Game{};away=false;taken=lent=staked=0;last_out_money=0;ev(PE_KEY,'x');show();CHECK(away&&taken==t+have&&lent==l+in&&last_out_money==have&&g.s[1].money==0);
  if(W&1)key("\n");else click(B_SIT);CHECK(!away&&g.phase==bj::Phase::Bet&&g.s[1].money==1000*bj::dollar&&staked==1000*bj::dollar);key("\n");CHECK(g.phase==bj::Phase::Deal);}
 // a drive that does not take it: said out loud
 broken=true;click(B_SAVE);CHECK(strstr(msg,"could not be saved"));broken=false;click(B_SAVE);CHECK(strstr(msg,"Saved"));
 // what 0.112.0 wrote still counts
 file="1 1000 4321 3000 50 5000 7 3 2\n";started=false;g=bj::Game{};staked=2000;ev(PE_KEY,'x');show();CHECK(g.s[1].money==4321&&best==5000&&back_design==2&&bet==50&&g.phase==bj::Phase::Bet&&!away);
 key("\n");CHECK(g.phase==bj::Phase::Deal);
 // files spoiled in every way: no crash, and money that makes sense
 {const std::string good=file;srand(9);for(int r=0;r<20000;++r){std::string f=good;for(int k=1+rand()%4;k-->0;){const size_t at=size_t(rand())%f.size();if(rand()%3)f[at]="0123456789 M"[rand()%12];else f.erase(at,1+size_t(rand()%6));if(f.empty())f="2";}
  file=f;started=false;g=bj::Game{};bet=50;staked=2000;taken=lent=visits=0;away=false;ev(PE_KEY,'x');for(int i=0;i<3;++i)CHECK(g.s[i].money>=0);if(r%50==0)show();for(int k=0;k<30;++k)ev(PE_TICK,100);}
  file="";started=false;g=bj::Game{};bet=50;staked=2000;taken=lent=visits=0;away=false;best=2000;ev(PE_KEY,'x');show();key("\n");}
 // broke: the house helps. Start over asks first
 run(false);while(g.your_turn()){key("s");run(false);}g.s[1].money=3;key("\n");CHECK(g.phase==bj::Phase::Bet&&g.s[1].money==1000*bj::dollar+3&&staked==2000*bj::dollar);
 click(B_OVER);CHECK(sure);click(B_TIP);CHECK(!sure);click(B_OVER);click(B_OVER);CHECK(!sure&&best==1000*bj::dollar&&!hands&&g.s[0].money==1000*bj::dollar);
 // files that make no sense are left out
 for(const char* f:{"","1","2 1 1 1 1 1 1 1 1","hello","1 99999999999999999999999999 1 1 1 1 1 1 1","1 2000 2000 2000 50 2000 0 0 3\n"}){file=f;started=false;g=bj::Game{};bet=50;ev(PE_KEY,'x');show();CHECK(g.s[0].money==2000);}
 std::printf("%s Blackjack program: %ld checks, %ld boxes, %d splits\n",fails?"FAILED":"PASS",checks,drawn,splits);return fails!=0;}
