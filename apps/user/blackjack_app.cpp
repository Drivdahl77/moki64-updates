// MOKI 64 0.113.0: Blackjack, with two other players at the table, as a program outside the kernel. The rules are include/blackjack.hpp, the cards cards.hpp.
// The kernel calls app_event: paint, key, mouse down/move/up, and 30 times a second a tick (9) with the time that passed; ret=1 then asks for a new picture, so that
// a table where nothing happens costs nothing. The whole table is kept in BLACKJACK.TXT in the person's folder (calls 120 and 121, kernel/game.inc).
// Keys: H hit, S stand, D double, P split, Enter or Space deal, 1 to 4 chips, C clear, T tip, B card back, V save, O cash out (twice).
#include "cards.hpp"
#include "../../include/blackjack.hpp"
enum{PE_DOWN=5,PE_MOVE=6,PE_UP=7,PE_TICK=9,SYS_SCORE_GET=120,SYS_SCORE_PUT=121};
static constinit bj::Game g;                                            // constinit: nobody runs constructors in a program here, so its first values must be in the file
extern "C" const char bj_mark[] __attribute__((used))="BLACKJACK 2";      // the kernel looks for these words in C:\\GAMES\\BLACKJACK.APP: a copy without them is the one of 0.112.0
static const char* const names[3]={"Earl","You","Rosie"};
static bool started=false,need=true;
static int back_design=0,wait_ms=0,fly=1000,pressed=-1,tip=-1;static int sure=0;                                 // sure: the button that was clicked once and asks "Sure?"
static const int FLY=220;
static long bet=25*bj::dollar,best=bj::start_money,hands=0,won=0;
// A visit: you sit down with $1,000 from the house (staked; more when it stakes you again) and cash out some time. taken and lent: all visits that are over. away: you cashed out, your chair is empty
static long staked=bj::start_money,taken=0,lent=0,visits=0,last_out_money=0,last_staked=0;static bool away=false;
static char msg[112]="",said[3][28]={"","",""};static int said_ms[3]={0,0,0};
static int win_w=820,win_h=680;
// ---- words and numbers ----
static void cat(char* d,const char* s,unsigned cap){unsigned n=0;while(d[n])++n;for(unsigned i=0;s[i]&&n+1<cap;)d[n++]=s[i++];d[n]=0;}
static void cat_num(char* d,unsigned long v,unsigned cap,bool commas=false){char t[32];int n=0,k=0;do{if(commas&&k&&k%3==0)t[n++]=',';t[n++]=(char)('0'+v%10);v/=10;++k;}while(v);char o[32];int m=0;while(n)o[m++]=t[--n];o[m]=0;cat(d,o,cap);}
static void cat_money(char* d,long half,unsigned cap){if(half<0){cat(d,"-",cap);half=-half;}cat(d,"$",cap);cat_num(d,(unsigned long)(half/bj::dollar),cap,true);if(half%bj::dollar)cat(d,".50",cap);}
static void say(const char* s){copy_text(msg,s,sizeof msg);}
static void speak(int seat,const char* s){copy_text(said[seat],s,sizeof said[seat]);said_ms[seat]=3200;}
// ---- what is kept ----
// 0.113.0: BLACKJACK.TXT holds the table as it is, also in the middle of a hand, and what you took home. It is written after every decision, so closing the window never loses a hand
// (and never gets you out of one). At most 256 letters: that is what the kernel keeps for a game.
// 2, money of the three, bet, best, hands, won, card back, staked, taken, lent, visits, away, shoe, place in it, in a hand?, the three bets, your decisions after a letter M
static bool save(){
 using P=bj::Phase;const bool live=g.phase!=P::Bet&&g.phase!=P::Done;if(live&&g.rec.full)return false;
 char t[256]="2";long m[3];for(int i=0;i<3;++i)m[i]=live?g.rec.money[i]:g.s[i].money;
 if(away)m[bj::you]=last_out_money;                                     // an empty chair: what you left with, for the picture
 const unsigned long v[19]={(u64)m[0],(u64)m[1],(u64)m[2],(u64)bet,(u64)best,(u64)hands,(u64)won,(u64)back_design,(u64)(away?last_staked:staked),(u64)taken,(u64)lent,(u64)visits,away,live?g.rec.deck:g.deck,(u64)(live?g.rec.at:g.at),live,
  live?(u64)g.rec.bet[0]:0,live?(u64)g.rec.bet[1]:0,live?(u64)g.rec.bet[2]:0};
 for(unsigned long x:v){cat(t," ",sizeof t);cat_num(t,x,sizeof t);}
 cat(t," M",sizeof t);if(live)cat(t,g.rec.moves,sizeof t);
 unsigned n=0;while(t[n])++n;if(n+1>=sizeof t)return false;
 t[n++]='\n';t[n]=0;return sys3(SYS_SCORE_PUT,(u64)t,n,0)==0;}
// True: you are in the middle of a hand again
static bool load(){
 char t[257];const u64 n=sys3(SYS_SCORE_GET,(u64)t,sizeof t-1,0);if(n==0||n>=sizeof t)return false;
 t[n]=0;unsigned long v[20]={};int k=0;bool in=false;u64 i=0;
 for(;i<n&&t[i]!='M';++i){if(t[i]>='0'&&t[i]<='9'){if(!in){if(k==20)return false;in=true;++k;}if(v[k-1]>100000000000000000ul)return false;v[k-1]=v[k-1]*10+(unsigned long)(t[i]-'0');}else in=false;}
 const bool old=k==9&&v[0]==1;if(!old&&(k!=20||v[0]!=2||t[i]!='M'))return false;                                                                   // 1: what 0.112.0 wrote
 const unsigned long most=1000000000000000ul;for(int q=1;q<k;++q)if(q!=14&&v[q]>most)return false;
 for(int q=0;q<3;++q)g.s[q].money=(long)v[1+q];
 bet=(long)v[4];if(bet>bj::max_bet)bet=bj::max_bet;bet=bet/bj::min_bet*bj::min_bet;best=(long)v[5];hands=(long)v[6];won=(long)v[7];back_design=(int)(v[8]%NBACKS);if(old)return false;
 staked=(long)v[9];taken=(long)v[10];lent=(long)v[11];visits=(long)v[12];away=v[13]!=0;
 if(away){last_out_money=g.s[bj::you].money;last_staked=staked;g.s[bj::you].money=staked=0;}
 if(v[15]<=(unsigned long)bj::shoe_n){g.lay(v[14]);g.at=(int)v[15];}
 if(!v[16]||away)return false;
 bj::Record r{};r.deck=v[14];r.at=v[15]>(unsigned long)bj::shoe_n?-1:(int)v[15];for(int q=0;q<3;++q){r.money[q]=(long)v[1+q];r.bet[q]=(long)v[17+q];}
 for(++i;i<n&&t[i]>='0'&&t[i]<='9';++i){if(r.n==bj::Record::room)return false;r.moves[r.n++]=t[i];}
 return g.resume(r);}
// ---- the table: everything is worked out from the window's size ----
static const int RAIL=8;static int BAR_Y=31,BAR_H=33,MSG_H=24,ACT_H=34,act_y=0,dealer_y=0,zone_y=0,zone_h=0,zx[3],zw[3],chip_r=30;
enum Id{B_TIP,B_BACK,B_OVER,B_SAVE,B_CASH,B_SIT,B_HIT,B_STAND,B_DOUBLE,B_SPLIT,B_CLEAR,B_DEAL,B_AGAIN,B_CHANGE,B_CHIP,B_COUNT=B_CHIP+4};
struct Spot{int x,y,w,h;bool on,dim;};static Spot spot[B_COUNT];
static const long chip_value[4]={5,25,100,500};
static const char* label_of(int i){static const char* const n[B_CHIP]={"Tip","Card back","Start over","Save","Cash out","Sit down again","Hit","Stand","Double","Split","Clear","Deal","Deal again","Change bet"};return n[i];}
static long limit(){const long m=g.s[bj::you].money/bj::min_bet*bj::min_bet;return m<bj::max_bet?m:bj::max_bet;}
static void row(const int* ids,int n,int y,int h,bool centre,int x){
 int all=0;for(int k=0;k<n;++k)all+=text_width(fs,1,label_of(ids[k]))+(centre?44:24)+(k?10:0);
 if(centre)x=(win_w-all)/2;
 for(int k=0;k<n;++k){const int w=text_width(fs,1,label_of(ids[k]))+(centre?44:24);spot[ids[k]]={x,y,w,h,true,false};x+=w+10;}}
static void layout(){
 const bool big=win_w>=1100&&win_h>=860;fs=big?3:2;BAR_H=big?42:33;MSG_H=big?32:24;ACT_H=big?44:34;
 metrics(fs,1,asc,desc);{int d2;metrics(fs+2,1,asc2,d2);}
 act_y=win_h-MSG_H-RAIL-ACT_H-8;dealer_y=BAR_Y+BAR_H+RAIL+asc+16;
 const int plate=2*asc+30,band=asc+26;                                   // under the cards: the bet, and the name with the money; over them: what is printed on the felt
 CH=(act_y-plate-band-asc-10-dealer_y-6)*100/272;CW=CH*3/4;if(CW>win_w/8){CW=win_w/8;}if(CW<36)CW=36;CH=CW*4/3;
 sc=CW>=96?2:1;RR=CW>=80?3:2;PAD=CW/12;if(PAD<3)PAD=3;
 zone_h=CH*172/100;zone_y=act_y-plate-zone_h;
 const int room=win_w-2*RAIL-12,side=room*28/100;zx[0]=RAIL+6;zw[0]=side;zx[1]=zx[0]+side;zw[1]=room-2*side;zx[2]=zx[1]+zw[1];zw[2]=side;
 for(auto& s:spot)s.on=false;
 {const int top[5]={B_TIP,B_BACK,B_OVER,B_SAVE,B_CASH};row(top,5,BAR_Y+4,BAR_H-9,false,RAIL+10);spot[B_TIP].dim=!g.your_turn();spot[B_CASH].dim=away||(g.phase!=bj::Phase::Bet&&g.phase!=bj::Phase::Done);}
 using P=bj::Phase;
 if(away){const int a[1]={B_SIT};row(a,1,act_y,ACT_H,true,0);}
 else if(g.phase==P::Bet){const int a[2]={B_CLEAR,B_DEAL};row(a,2,act_y,ACT_H,true,0);spot[B_CLEAR].dim=!bet;spot[B_DEAL].dim=bet<bj::min_bet;
  chip_r=zw[1]/10;if(chip_r>CH*30/100)chip_r=CH*30/100;
  for(int k=0;k<4;++k){const int d=2*chip_r,cx=zx[1]+zw[1]/2+(2*k-3)*(chip_r+zw[1]/60);spot[B_CHIP+k]={cx-chip_r,zone_y+zone_h-d-10,d,d,true,bet+chip_value[k]*bj::dollar>limit()};}}
 else if(g.phase==P::Done){const int a[2]={B_AGAIN,B_CHANGE};row(a,2,act_y,ACT_H,true,0);}
 else{const int a[4]={B_HIT,B_STAND,B_DOUBLE,B_SPLIT};row(a,4,act_y,ACT_H,true,0);
  spot[B_HIT].dim=!g.allowed(bj::Hit);spot[B_STAND].dim=!g.allowed(bj::Stand);spot[B_DOUBLE].dim=!g.allowed(bj::Double);spot[B_SPLIT].dim=!g.allowed(bj::Split);}}
// Where card i of a hand lies. One hand: side by side. After a split: each hand runs downwards, beside the others
static void place(int seat,int h,int i,int& x,int& y){
 if(seat==bj::seats){const int n=g.dealer.n>2?g.dealer.n:2;int st=CW+8;const int most=(win_w*52/100-CW)/(n-1);if(st>most)st=most;x=(win_w-CW-(n-1)*st)/2+i*st;y=dealer_y;return;}
 const bj::Seat& p=g.s[seat];const int n=p.h[h].n,top=zone_y+asc+10;
 if(p.n<2){int st=CW*42/100;if(n>1&&st>(zw[seat]-12-CW)/(n-1))st=(zw[seat]-12-CW)/(n-1);x=zx[seat]+(zw[seat]-CW-(n>1?n-1:0)*st)/2+i*st;y=top;return;}
 int sx=CW+14;if(sx>(zw[seat]-10-CW)/(p.n-1))sx=(zw[seat]-10-CW)/(p.n-1);
 int sy=CH*22/100;const int down=zone_y+zone_h-top-CH;if(n>1&&sy>down/(n-1))sy=down/(n-1);
 x=zx[seat]+(zw[seat]-CW-(p.n-1)*sx)/2+h*sx;y=top+i*sy;}
static void disc(int cx,int cy,int r,unsigned rgb){int w=r;for(int y=0;y<=r;++y){while(w*w+y*y>r*r+r/2)--w;box(cx-w,cy-y,2*w+1,1,rgb);if(y)box(cx-w,cy+y,2*w+1,1,rgb);}}
static void chip(int cx,int cy,int r,int kind,bool dim,bool words){
 static const unsigned c[4]={0xc0392b,0x2e7d4f,0x23272e,0x6b3fa0};const unsigned col=dim?0x3c5a48:c[kind],pale=dim?0x587a66:0xf4f1e6;
 disc(cx+1,cy+2,r,SHADOW);disc(cx,cy,r,pale);disc(cx,cy,r-1,col);
 const int k=r/4>2?r/4:2;box(cx-k/2-1,cy-r+1,k+2,k,pale);box(cx-k/2-1,cy+r-k,k+2,k,pale);box(cx-r+1,cy-k/2-1,k,k+2,pale);box(cx+r-k,cy-k/2-1,k,k+2,pale);      // the four marks on the rim
 disc(cx,cy,r*68/100,pale);disc(cx,cy,r*68/100-1,col);
 if(words){char t[12]="";cat_num(t,(unsigned long)chip_value[kind],sizeof t);const int w=text_width(fs,1,t);text(cx-w/2,cy+asc/2-1,fs,1,t,dim?0x9db8a8:0xffffff);}}
static void pill(int cx,int y,const char* t,unsigned face,unsigned ink,unsigned edge){const int w=text_width(fs,1,t)+18,h=asc+8;if(cx+w/2>win_w-RAIL-3)cx=win_w-RAIL-3-w/2;if(cx-w/2<RAIL+3)cx=RAIL+3+w/2;
 round_rect(cx-w/2,y,w,h,edge);round_rect(cx-w/2+1,y+1,w-2,h-2,face);text(cx-w/2+9,y+(h+asc)/2-2,fs,1,t,ink);}
static void button(int i){
 const Spot& s=spot[i];if(!s.on)return;
 const bool down=pressed==i&&!s.dim,gold=tip==i;const int y=s.y+(down?1:0);
 if(gold)round_rect(s.x-3,s.y-3,s.w+6,s.h+7,GOLD);
 round_rect(s.x,s.y+1,s.w,s.h,0x0a2f19);round_rect(s.x,y,s.w,s.h,s.dim?0x174a2c:0x1d6b3d);round_rect(s.x+1,y+1,s.w-2,s.h-2,s.dim?0x1f5d37:down?0x2a8450:0x37a566);
 box(s.x+3,y+1,s.w-6,1,s.dim?0x2a7048:0x62c88b);box(s.x+1,y+s.h*55/100,s.w-2,s.h-s.h*55/100-1,s.dim?0x1c5634:down?0x25774a:0x2f9459);
 const char* l=sure&&i==sure?"Sure?":label_of(i);const int w=text_width(fs,1,l);text(s.x+(s.w-w)/2+1,y+(s.h+asc)/2,fs,1,l,0x0d3a1f);text(s.x+(s.w-w)/2,y+(s.h+asc)/2-1,fs,1,l,s.dim?0x8fb89f:0xffffff);}
static void table(){
 const int y0=BAR_Y+BAR_H+2,y1=win_h-MSG_H;
 box(0,BAR_Y,win_w,win_h-BAR_Y,FELT);for(int y=y0;y<y1;y+=4)box(0,y,win_w,1,0x1e6b3b);
 box(0,y0,win_w,RAIL,0x6b4423);box(0,y1-RAIL,win_w,RAIL,0x6b4423);box(0,y0,RAIL,y1-y0,0x6b4423);box(win_w-RAIL,y0,RAIL,y1-y0,0x6b4423);
 box(0,y0,win_w,2,0x94623a);box(0,y0,2,y1-y0,0x94623a);box(0,y1-2,win_w,2,0x3d2711);box(win_w-2,y0,2,y1-y0,0x3d2711);
 box(RAIL,y0+RAIL,win_w-2*RAIL,3,0x175a31);box(RAIL,y0+RAIL,3,y1-y0-2*RAIL,0x175a31);
 box(0,BAR_Y,win_w,BAR_H,0x13462a);box(0,BAR_Y,win_w,1,0x2a7a4a);box(0,BAR_Y+BAR_H,win_w,2,0x0a2a17);
 box(0,y1,win_w,MSG_H,0x13462a);box(0,y1,win_w,1,0x0a2a17);box(0,y1+1,win_w,1,0x2a7a4a);}
static void hand_mark(const bj::Hand& h,int cx,int y,bool open){           // over a hand: what it counts, or how it ended
 char t[40]="";bool soft;const int n=h.total(soft);
 using namespace bj;
 if(h.result!=None){static const char* const w[6]={"","Bust","Lose","Push","Win","Blackjack!"};static const unsigned f[6]={0,0x7d2a24,0x7d2a24,0x56636c,0x2c7fb8,0xd9a520};
  copy_text(t,w[h.result],sizeof t);pill(cx,y,t,f[h.result],h.result==Natural?0x2a1a0c:0xffffff,0x0a2f19);return;}
 if(h.n<2&&open)return;
 if(h.natural())copy_text(t,"Blackjack!",sizeof t);
 else{if(soft&&!h.done&&n<21){cat_num(t,(unsigned long)(n-10),sizeof t);cat(t," or ",sizeof t);}cat_num(t,(unsigned long)n,sizeof t);}
 pill(cx,y,t,n>21?0x7d2a24:0x12482a,0xffffff,0x0a2f19);}
static void cards_of(int seat,int h){
 const bj::Hand& q=seat==bj::seats?g.dealer:g.s[seat].h[h];
 for(int i=0;i<q.n;++i){
  int x,y;place(seat,h,i,x,y);const bool flying=fly<FLY&&g.got==seat&&g.got_hand==h&&i==q.n-1;
  if(flying){const int fx=win_w-RAIL-CW-16,fy=dealer_y,left=FLY-fly;x+=(fx-x)*left/FLY*left/FLY;y+=(fy-y)*left/FLY*left/FLY;}
  box(x+CW,y+4,2,CH-4,SHADOW);box(x+4,y+CH,CW-3,2,SHADOW);
  if(seat==bj::seats&&i==1&&g.hole)draw_back(x,y,back_design);else draw_face(x,y,q.card[i],true);}}
static void cash_words(char* t,long in,long out,unsigned cap){cat_money(t,in>=out?in-out:out-in,cap);cat(t,in>=out?" up":" down",cap);}
static void cash_panel(){                                                  // you cashed out: how it went
 char a[60]="You cashed out ",b[90]="This visit: ",c[90]="All visits together: ";cat_money(a,last_out_money,sizeof a);
 if(last_out_money==last_staked)cat(b,"you broke even",sizeof b);else cash_words(b,last_out_money,last_staked,sizeof b);
 if(taken==lent)cat(c,"even",sizeof c);else cash_words(c,taken,lent,sizeof c);
 const int wa=text_width(fs+2,1,a),wb=text_width(fs,1,b),wc=text_width(fs,1,c);int w=wa>wb?wa:wb;if(wc>w)w=wc;w+=48;
 const int h=asc2+2*asc+54,x=(win_w-w)/2;int y=zone_y+(act_y-zone_y-h)/2;
 round_rect(x-1,y+3,w+2,h,SHADOW);round_rect(x,y,w,h,GOLD);round_rect(x+2,y+2,w-4,h-4,0x0f3d22);
 y+=16+asc2;text((win_w-wa)/2,y,fs+2,1,a,GOLD);y+=asc+12;text((win_w-wb)/2,y,fs,1,b,0xffffff);y+=asc+10;text((win_w-wc)/2,y,fs,1,c,0xbfe3cb);}
static void paint(){
 using P=bj::Phase;table();for(int i=0;i<B_CHIP;++i)button(i);
 // the top bar, on the right: your best, and how many hands went your way
 {char t[60]="Best ";cat_money(t,best,sizeof t);char u[60]="Won ";cat_num(u,(unsigned long)won,sizeof u,true);cat(u," of ",sizeof u);cat_num(u,(unsigned long)hands,sizeof u,true);
  const int y=BAR_Y+(BAR_H+asc)/2-2,a=text_width(fs,1,t),b=text_width(fs,0,u),from=spot[B_CASH].x+spot[B_CASH].w+14;int x=win_w-RAIL-10-a;
  if(x>from)text(x,y,fs,1,t,GOLD);x-=b+22;if(x>from)text(x,y,fs,0,u,0xbfe3cb);}
 // the dealer, and the shoe the cards come from
 {const char* d="Dealer";text((win_w-text_width(fs,1,d))/2,dealer_y-9,fs,1,d,0xe6f5e9);}
 {const int x=win_w-RAIL-CW-16;for(int k=3;k>=0;--k){if(k)round_rect(x+2*k,dealer_y+2*k,CW,CH,k&1?0xd9dcd6:0x8a929a);else draw_back(x,dealer_y,back_design);}}
 if(!g.dealer.n){int x,y;for(int i=0;i<2;++i){place(bj::seats,0,i,x,y);draw_slot(x,y);}}
 cards_of(bj::seats,0);
 if(g.dealer.n&&!g.hole){int x,y;place(bj::seats,0,0,x,y);char t[24]="";if(g.dealer.natural())cat(t,"Blackjack!",sizeof t);else{cat_num(t,(unsigned long)g.dealer.total(),sizeof t);if(g.dealer.total()>21)cat(t," - bust",sizeof t);}
  const int w=text_width(fs,1,t)+18;pill(x-w/2-10,dealer_y+CH/2-asc/2-4,t,g.dealer.total()>21?0x7d2a24:0x12482a,0xffffff,0x0a2f19);}
 {const char* a="BLACKJACK PAYS 3 TO 2";const int y=dealer_y+CH+(zone_y-dealer_y-CH+asc)/2;text((win_w-text_width(fs,1,a))/2,y,fs,1,a,0xb9a25c);}
 for(int s=0;s<3;++s){
  const bj::Seat& p=g.s[s];const int cx=zx[s]+zw[s]/2,yb=zone_y+zone_h+4;const bool turn=g.phase==P::Play&&g.turn==s;
  if(s==bj::you&&away)continue;
  if(!p.n&&!(s==bj::you&&g.phase==P::Bet)){draw_slot(cx-CW/2,zone_y+asc+10);}
  for(int h=0;h<p.n;++h){
   int x,y;place(s,h,0,x,y);int lx,ly;place(s,h,p.h[h].n-1,lx,ly);
   if(turn&&g.hand==h)frame(x,y,lx-x+CW,ly-y+CH,GOLD);
   cards_of(s,h);hand_mark(p.h[h],(x+lx+CW)/2,zone_y-4,g.phase==P::Deal);}
  // the bet
  long on=0;for(int h=0;h<p.n;++h)on+=p.h[h].bet;
  if(s==bj::you&&g.phase==P::Bet)on=bet;
  if(on){char t[40]="";cat_money(t,on,sizeof t);const int r=asc/2+3,w=text_width(fs,1,t)+2*r+8,x=cx-w/2;const long d=on/bj::dollar;chip(x+r,yb+r,r,d>=500?3:d>=100?2:d>=25?1:0,false,false);text(x+2*r+8,yb+r+asc/2-1,fs,1,t,GOLD);}
  {char t[60];copy_text(t,names[s],sizeof t);cat(t,"  ",sizeof t);cat_money(t,p.money-(s==bj::you&&g.phase==P::Bet?bet:0),sizeof t);pill(cx,yb+asc+12,t,turn?0xd9a520:0x0f3d22,turn?0x2a1a0c:0xffffff,turn?0xfff0a8:0x0a2f19);}
  if(said_ms[s]>0)pill(cx,zone_y-asc-20,said[s],0xfbfbf8,0x23272e,0x0a2f19);}
 if(away)cash_panel();
 else if(g.phase==P::Bet){
  const char* a="Place your bet";text((win_w-text_width(fs+2,1,a))/2,spot[B_CHIP].y-18,fs+2,1,a,0xffffff);
  for(int k=0;k<4;++k){const Spot& s=spot[B_CHIP+k];chip(s.x+chip_r,s.y+chip_r+(pressed==B_CHIP+k&&!s.dim?1:0),chip_r,k,s.dim,true);}}
 {UText t;t.x=RAIL+10;t.y=win_h-MSG_H/2+asc/2-2;t.size=fs;t.bold=0;t.color=0xe6f5e9;t.maxw=win_w-2*RAIL-20;copy_text(t.text,msg,sizeof t.text);sys3(SYS_TEXT,(u64)&t,0,0);}}
// ---- the game goes on ----
static void your_turn_words(){
 const bj::Hand& h=g.s[bj::you].h[g.hand];char t[112]="";bool soft;const int n=h.total(soft);
 if(g.s[bj::you].n>1){cat(t,"Hand ",sizeof t);cat_num(t,(unsigned long)g.hand+1,sizeof t);cat(t,": you",sizeof t);}else cat(t,"You",sizeof t);
 cat(t," have ",sizeof t);if(soft){cat_num(t,(unsigned long)n-10,sizeof t);cat(t," or ",sizeof t);}cat_num(t,(unsigned long)n,sizeof t);cat(t,", the dealer shows ",sizeof t);
 if(g.up()==11)cat(t,"an ace",sizeof t);else{cat(t,g.up()==8?"an ":"a ",sizeof t);cat_num(t,(unsigned long)g.up(),sizeof t);}
 cat(t,".  H hit, S stand",sizeof t);if(g.allowed(bj::Double))cat(t,", D double",sizeof t);if(g.allowed(bj::Split))cat(t,", P split",sizeof t);say(t);}
static void remarks(){
 using namespace bj;static const char* const w[2][6][3]={
  {{"","",""},{"Well, shoot.","One too many!","Had to try it."},{"Dadgummit!","Next one's mine.","This shoe is cold."},{"Call it a draw.","Close one.","Still breathing."},{"Now we're cooking!","Told you so.","Keep 'em coming!"},{"Yeehaw!","Read 'em and weep!","That's the stuff!"}},
  {{"","",""},{"Oh, fiddlesticks.","Oh dear.","So close."},{"Well, that's cards.","Can't win them all.","Hmm."},{"Nobody got hurt.","I'll take it.","Fair enough."},{"Slow and steady.","That'll do nicely.","Thank you, dealer."},{"Oh my! Blackjack!","Would you look!","Lovely!"}}};
 if(g.s[you].in&&g.s[you].h[0].result==Natural){speak(2,"Nice one!");return;}
 for(int k=0;k<2;++k){const int s=k?2:0;if(!g.s[s].in||g.below(10)>=5)continue;speak(s,w[k][g.s[s].h[0].result][g.below(3)]);}}
static void finish(){
 using namespace bj;const Seat& p=g.s[you];const long v=g.net(you);char t[112]="";
 if(g.dealer.natural())cat(t,"The dealer has blackjack. ",sizeof t);else if(g.dealer.total()>21)cat(t,"The dealer went over. ",sizeof t);
 if(p.in){hands+=p.n;for(int i=0;i<p.n;++i)won+=p.h[i].result>=Win;
  if(p.n==1&&p.h[0].result==Natural)cat(t,"Blackjack! ",sizeof t);
  if(v>0){cat(t,"You win ",sizeof t);cat_money(t,v,sizeof t);}else if(v<0){cat(t,"You lose ",sizeof t);cat_money(t,-v,sizeof t);}else cat(t,"You get your money back",sizeof t);
  cat(t,".",sizeof t);if(p.money>best){best=p.money;if(v>0)cat(t," That is the most you ever had!",sizeof t);}}
 cat(t,"  Enter deals again.",sizeof t);say(t);remarks();save();}
static void clear_table(){tip=-1;g.phase=bj::Phase::Bet;for(auto& p:g.s)p.n=0;g.dealer.clear();}
static void to_bets(){
 using namespace bj;clear_table();
 if(g.s[you].money<min_bet){g.s[you].money+=start_money;staked+=start_money;bet=25*dollar;say("You are out of money. The house stakes you another $1,000. Good luck!");save();}
 else say("Click the chips to bet, then Deal. Keys: 1 to 4 chips, C clear, Enter deal.");
 if(bet>limit())bet=limit();}
static void deal(){
 using namespace bj;if(g.phase!=Phase::Bet&&g.phase!=Phase::Done)return;
 if(g.phase==Phase::Done&&(g.s[you].money<min_bet||bet>limit())){to_bets();if(g.s[you].money>=start_money&&bet==25*dollar)return;say("You had to bet less: that is all you have left. Enter deals.");return;}
 if(bet<min_bet){say("Put down at least $5 first.");return;}
 g.others();g.s[you].bet=bet;if(!g.begin())return;
 for(int& m:said_ms)m=0;
 tip=-1;wait_ms=250;fly=FLY;save();say(g.shuffled?"The dealer shuffles six decks...":"");if(g.shuffled)wait_ms=1100;}
static void act(bj::Act a){if(!g.act(a)){if(g.your_turn())say(a==bj::Double?"You can only double on two cards, with enough money for it.":"You can only split two cards that count the same, with enough money for it.");return;}tip=-1;fly=g.got>=0?0:FLY;wait_ms=a==bj::Stand?250:450;save();if(g.your_turn())your_turn_words();else msg[0]=0;}
static void do_tip(){
 if(!g.your_turn()){say("Tips are for when it is your turn.");return;}
 const bj::Act a=bj::book(g.s[bj::you].h[g.hand],g.up(),g.can_double(bj::you),g.can_split(bj::you));static const char* const w[4]={"stand","hit","double","split"};static const int b[4]={B_STAND,B_HIT,B_DOUBLE,B_SPLIT};
 tip=b[a];char t[112]="By the odds, the best play here is: ";cat(t,w[a],sizeof t);cat(t,".",sizeof t);say(t);}
static void start_over(){for(auto& p:g.s){p.money=bj::start_money;p.n=0;}bet=25*bj::dollar;best=bj::start_money;hands=won=0;staked=bj::start_money;taken=lent=visits=0;away=false;to_bets();say("Everybody starts again with $1,000.");save();}
static void do_save(){
 if(!save())say("That could not be saved. Is drive C full or busy? Try again in a moment.");
 else if(away)say("Saved.");
 else say(g.phase==bj::Phase::Bet||g.phase==bj::Phase::Done?"Saved: your money and the shoe. You can close the window and go on any time.":"Saved, cards and all. You can close the window and finish this hand later.");}
static void cash_out(){
 last_out_money=g.s[bj::you].money;last_staked=staked;taken+=last_out_money;lent+=staked;++visits;away=true;g.s[bj::you].money=0;staked=0;clear_table();
 const bool up=last_out_money>last_staked;speak(0,up?"Drinks are on you!":"Leaving already?");speak(2,up?"Well played, dear.":"Come back soon.");
 say(save()?"Good night! Sit down again whenever you like: the house gives you $1,000 to play with.":"Good night! But this could not be saved. Click Save to try again.");}
static void sit_down(){if(!away)return;away=false;g.s[bj::you].money=staked=bj::start_money;bet=25*bj::dollar;for(int& m:said_ms)m=0;to_bets();save();}
static void do_id(int i){
 if(i!=sure)sure=0;
 switch(i){
  case B_TIP:do_tip();break;case B_BACK:back_design=(back_design+1)%NBACKS;save();break;
  case B_OVER:if(sure){sure=0;start_over();}else{sure=B_OVER;say("Start over and forget everything, also what you took home? Click Sure? to do it.");}break;
  case B_SAVE:do_save();break;case B_SIT:sit_down();break;
  case B_CASH:if(away)break;
   if(g.phase!=bj::Phase::Bet&&g.phase!=bj::Phase::Done){say("Finish this hand first, then you can cash out.");break;}
   if(sure){sure=0;cash_out();}else{sure=B_CASH;char t[112]="Leave the table with ";cat_money(t,g.s[bj::you].money,sizeof t);cat(t,"? Click Sure? to cash out, anything else to go on.",sizeof t);say(t);}
   break;
  case B_HIT:act(bj::Hit);break;case B_STAND:act(bj::Stand);break;case B_DOUBLE:act(bj::Double);break;case B_SPLIT:act(bj::Split);break;
  case B_CLEAR:bet=0;break;case B_DEAL:case B_AGAIN:deal();break;case B_CHANGE:to_bets();break;
  default:if(i>=B_CHIP&&i<B_COUNT&&g.phase==bj::Phase::Bet){const long v=chip_value[i-B_CHIP]*bj::dollar;if(bet+v<=limit())bet+=v;else say(limit()==bj::max_bet?"The most you can bet here is $1,000.":"You do not have that much.");}}
 need=true;}
static int at(int x,int y){for(int i=0;i<B_COUNT;++i){const Spot& s=spot[i];if(s.on&&x>=s.x&&x<s.x+s.w&&y>=s.y&&y<s.y+s.h)return i;}return -1;}
static void tick(int ms){
 using P=bj::Phase;if(ms<0)ms=0;
 if(ms>100)ms=100;
 for(int& m:said_ms)if(m>0){m-=ms;if(m<=0)need=true;}
 if(fly<FLY){fly+=ms;need=true;}
 if(g.phase==P::Bet||g.phase==P::Done||g.your_turn())return;
 if((wait_ms-=ms)>0)return;
 const P was=g.phase;if(!g.step()){if(g.your_turn()){your_turn_words();need=true;}return;}
 need=true;fly=g.got>=0?0:FLY;wait_ms=was==P::Deal?300:g.phase!=was?350:750;
 if(g.did>=0&&g.did!=bj::you){static const char* const w[4]={" stands."," takes a card."," doubles."," splits."};char t[60];copy_text(t,names[g.did],sizeof t);cat(t,w[g.what],sizeof t);say(t);if(g.what==bj::Double&&g.did==0)speak(0,"Double it!");}
 if(was==P::Dealer&&g.phase==P::Dealer)say(g.got>=0?"The dealer takes a card.":"The dealer turns over the other card.");
 if(g.phase==P::Done)finish();
 else if(g.your_turn())your_turn_words();}
static void key(char c){
 if(c>='A'&&c<='Z')c=(char)(c+32);
 using P=bj::Phase;
 if(c=='\n'||c==' '){if(away)do_id(B_SIT);else if(g.phase==P::Bet||g.phase==P::Done)do_id(B_DEAL);}
 else if(c=='t')do_id(B_TIP);else if(c=='b')do_id(B_BACK);else if(c=='v')do_id(B_SAVE);else if(c=='o')do_id(B_CASH);
 else if(away)return;
 else if(c=='h'||c=='s'||c=='d'||c=='p'){if(g.your_turn())do_id(c=='h'?B_HIT:c=='s'?B_STAND:c=='d'?B_DOUBLE:B_SPLIT);}
 else if(c=='c'){if(g.phase==P::Done)do_id(B_CHANGE);else if(g.phase==P::Bet)do_id(B_CLEAR);}
 else if(c>='1'&&c<='4'){if(g.phase==P::Done)do_id(B_CHANGE);if(g.phase==P::Bet)do_id(B_CHIP+c-'1');}
 else if(c==27&&sure){sure=0;msg[0]=0;}
 need=true;}
extern "C" void app_event(){
 Mail* m=mail();u64 ret=0;
 if(!started){started=true;g.seed=sys3(SYS_TICKS,0,0,0)|1;
  if(load()){wait_ms=900;if(g.your_turn())your_turn_words();else say("Here is the hand you left. It goes on.");}
  else if(away){clear_table();say("Welcome back! Enter, or Sit down again: the house gives you $1,000 to play with.");}
  else to_bets();}
 switch(m->type){
  case PE_PAINT:win_w=(int)m->a;win_h=(int)m->b;layout();paint();need=false;break;
  case PE_DOWN:layout();pressed=at((int)(long)m->a,(int)(long)m->b);break;
  case PE_UP:{layout();const int i=at((int)(long)m->a,(int)(long)m->b),p=pressed;pressed=-1;if(i>=0&&i==p)do_id(i);else if(sure){sure=0;msg[0]=0;}break;}
  case PE_KEY:g.seed+=sys3(SYS_TICKS,0,0,0);key((char)m->a);break;
  case PE_TICK:tick((int)m->a);ret=need;break;
  default:break;}
 m->ret=ret;
#ifndef HOST_SHIM
 sys3(SYS_RETURN,ret,0,0);
 for(;;){}
#endif
}
#ifndef HOST_SHIM
extern "C" __attribute__((naked,noreturn)) void _start(){__asm__ volatile("and $-16,%rsp; call app_event");}
#endif
