// Bowling (0.114.0): the score sheet, the lane with its ten pins and the ball, and how Earl and Rosie bowl. Whole numbers only: programs here have no decimal math.
// No drawing here: apps/user/bowling_app.cpp draws it, tests/bowling.cpp tries it on the host.
// Places are in 65536ths of a millimetre, speeds in the same per millisecond (so 65536 is one metre a second), one step is one millisecond.
// x runs across the lane (0 is the middle, right is more), y down the lane (0 is the foul line, the head pin stands at 18288 mm).
#pragma once
namespace bowl{
using I=long;
constexpr I U=65536;                                                      // a millimetre; also a metre a second
constexpr int pins=10,frames=10,most_rolls=21;
constexpr I lane_half=527,wall=760,head_y=18288,row_y=264,side_x=152,deck_end=19330,pit_end=19900,ball_r=108,pin_r=60,pin_h=381;
inline I root(I v){if(v<=0)return 0;unsigned long n=(unsigned long)v,r=0,b=1ul<<62;while(b>n)b>>=2;while(b){if(n>=r+b){n-=r+b;r=(r>>1)+b;}else r>>=1;b>>=2;}return (I)r;}
inline I mag(I x){return x<0?-x:x;}
// ---- the score sheet ----
struct Sheet{
 unsigned char r[most_rolls]{};int n=0;
 // Where frame f begins in r, or -1 when it has not begun
 int start(int f)const{int i=0;for(int k=0;k<f;++k){if(i>=n)return -1;i+=r[i]==10?1:2;}return i<=n?i:-1;}
 int frame()const{int i=0,f=0;for(;f<frames-1;++f){if(i>=n)return f;if(r[i]==10){++i;continue;}if(i+1>=n)return f;i+=2;}return f;}   // the one being bowled (stays 9 at the end)
 int ball()const{const int s=start(frame());return n-s;}                  // how many balls of this frame are thrown
 bool over()const{const int s=start(9);if(s<0||n-s<2)return false;return n-s==3||r[s]+r[s+1]<10;}
 // How many pins stand for the next ball
 int standing()const{const int f=frame(),s=start(f),b=n-s;if(!b)return 10;if(f<9)return 10-r[s];
  if(b==1)return r[s]==10?10:10-r[s];
  if(r[s]==10&&r[s+1]!=10)return 10-r[s+1];
  return 10;}
 bool add(int k){if(over()||n>=most_rolls||k<0||k>standing())return false;r[n++]=(unsigned char)k;return true;}
 // The points after frame f, or -1 while the balls that count for it are not all thrown
 int total(int f)const{int i=0,t=0;for(int k=0;k<=f;++k){
   if(i>=n)return -1;
   if(k==9){if(!over())return -1;for(;i<n;++i)t+=r[i];return t;}
   const bool x=r[i]==10;if(i+1>=n)return -1;
   if(x||r[i]+r[i+1]==10){if(i+2>=n)return -1;t+=r[i]+r[i+1]+r[i+2];}else t+=r[i]+r[i+1];
   i+=x?1:2;}
  return t;}
 int now()const{int t=0;for(int f=0;f<frames;++f){const int v=total(f);if(v<0)break;t=v;}return t;}
 // The mark of ball b of frame f: a digit, '-', '/' or 'X'; a blank when it was not thrown
 char mark(int f,int b)const{const int s=start(f);if(s<0||s+b>=n)return ' ';const int v=r[s+b];
  if(f<9&&b&&r[s]==10)return ' ';
  if(f<9&&b>1)return ' ';
  const bool fresh=b==0||(f==9&&((b==1&&r[s]==10)||(b==2&&(r[s+1]==10||r[s]+r[s+1]==10)&&!(r[s]==10&&r[s+1]!=10))));
  if(v==10&&fresh)return 'X';
  if(!fresh&&r[s+b-1]+v==10)return '/';
  return v?(char)('0'+v):'-';}
};
// ---- the lane ----
struct Pin{I x=0,y=0,vx=0,vy=0,ux=0,uy=4096,tilt=0,turn=0;bool up=false,there=false,lying=false;};   // u: which way it falls (4096 is one); tilt 0 stands, 1024 lies flat; turn: how fast it spins round
struct Throw{int x=0,angle=0,speed=7500,hook=0;};                         // mm from the middle; millimetres to the side per 10 m; mm a second; sideways pull in mm/s^2 (right is more)
struct Lane{
 Pin p[pins];I bx=0,by=0,bvx=0,bvy=0;int hook=0;bool rolling=false,gutter=false,pit=false;unsigned long seed=1;int ms=0,quiet=0,hit=0;   // hit: how hard something was struck in this step, for the sound
 unsigned long next(){seed^=seed<<13;seed^=seed>>7;seed^=seed<<17;return seed;}
 int some(int a){return (int)(next()%(unsigned long)(2*a+1))-a;}          // -a to a
 static void spot(int k,I& x,I& y){static constexpr signed char c[10]={0,-1,1,-2,0,2,-3,-1,1,3},r[10]={0,1,1,2,2,2,3,3,3,3};x=c[k]*side_x+c[k]/2;y=head_y+r[k]*row_y;}
 void rack(unsigned mask=1023){if(!seed)seed=1;for(int k=0;k<pins;++k){Pin q;I x,y;spot(k,x,y);q.x=x*U+some(1500)*40;q.y=y*U+some(1500)*40;q.up=q.there=mask>>k&1;p[k]=q;}}
 unsigned mask()const{unsigned m=0;for(int k=0;k<pins;++k)if(p[k].up)m|=1u<<k;return m;}
 int count()const{int n=0;for(const auto& q:p)n+=q.up;return n;}
 void roll(const Throw& t){bx=t.x*U;by=0;bvy=t.speed*U/1000;bvx=bvy/10*t.angle/1000;hook=t.hook;rolling=true;gutter=pit=false;ms=quiet=0;}
 static void limit(I& x,I& y,I drop){const I v=root(x*x+y*y);if(v<=drop){x=y=0;return;}x-=x*drop/v;y-=y*drop/v;}
 void fell(Pin& q,I nx,I ny){                                             // the pin was struck hard enough: it goes over, roughly the way it was pushed
  q.up=false;const I a=some(3000);I ux=nx+ny*a/4096,uy=ny-nx*a/4096;const I l=root(ux*ux+uy*uy);if(l){q.ux=ux*4096/l;q.uy=uy*4096/l;}
  q.turn=some(36);}
 // Two round things meet. a is heavier by ma against mb; e: how much bounces back, in 100ths. True when they touch.
 static bool meet(I ax,I ay,I& avx,I& avy,I b_x,I b_y,I& b_vx,I& b_vy,I r,I ma,I mb,I e,I& nx,I& ny,I& deep,I& force){
  const I dx=b_x-ax,dy=b_y-ay,R=r*U;if(dx>=R||dx<=-R||dy>=R||dy<=-R)return false;
  const I d2=dx*dx+dy*dy;if(d2>=R*R)return false;
  const I d=root(d2);if(d){nx=dx*4096/d;ny=dy*4096/d;}else{nx=0;ny=4096;}
  deep=R-d;const I v=((avx-b_vx)*nx+(avy-b_vy)*ny)/4096;force=0;
  if(v>0){const I j=v*(100+e)/100;force=j;const I a=j*mb/(ma+mb),b=j*ma/(ma+mb);avx-=a*nx/4096;avy-=a*ny/4096;b_vx+=b*nx/4096;b_vy+=b*ny/4096;}
  return true;}
 void step(){
  ++ms;hit=0;I nx,ny,deep,force;
  if(rolling){
   if(by>11000*U&&!gutter&&by<head_y*U)bvx+=hook*U/1000000;               // first it slides on the oil, then the spin takes hold
   bvy-=bvy>3*U?24:0;bx+=bvx;by+=bvy;
   if(!gutter&&mag(bx)>lane_half*U){gutter=true;}
   if(gutter){const I to=(bx<0?-1:1)*644*U;bx+=(to-bx)/24;bvx=0;}
   if(by<deck_end*U&&bvy<U)bvy=U;
   if(by>pit_end*U){rolling=false;pit=true;}
   if(by>(head_y-400)*U&&!gutter)for(auto& q:p){if(!q.there)continue;
    if(!meet(bx,by,bvx,bvy,q.x,q.y,q.vx,q.vy,ball_r+(q.up?pin_r:46),68,15,62,nx,ny,deep,force))continue;
    q.x+=deep*nx/4096;q.y+=deep*ny/4096;if(force>hit)hit=(int)force;
    if(q.up&&root(q.vx*q.vx+q.vy*q.vy)>U/4)fell(q,nx,ny);}
  }
  for(int i=0;i<pins;++i){Pin& a=p[i];if(!a.there)continue;
   const bool moves=a.vx||a.vy||(!a.up&&a.turn);
   if(moves){
    a.x+=a.vx;a.y+=a.vy;limit(a.vx,a.vy,a.up?500:a.tilt<900?60:210);
    if(a.x>(wall-50)*U&&a.vx>0){a.x=(wall-50)*U;a.vx=-a.vx*55/100;a.turn=-a.turn;}
    if(a.x<-(wall-50)*U&&a.vx<0){a.x=-(wall-50)*U;a.vx=-a.vx*55/100;a.turn=-a.turn;}}
   if(a.up&&(a.y>deck_end*U||mag(a.x)>(lane_half+10)*U))fell(a,a.vx>0?4096:-4096,0);
   if(!a.up){
    if(a.tilt<1024){a.tilt+=3+a.tilt/170;if(a.tilt>1024)a.tilt=1024;}
    if(a.turn){const I ux=a.ux-a.uy*a.turn/4096,uy=a.uy+a.ux*a.turn/4096,l=root(ux*ux+uy*uy);a.ux=ux*4096/l;a.uy=uy*4096/l;if(a.tilt>900&&ms%24==0)a.turn-=a.turn>0?1:-1;}
    if(a.y>pit_end*U){a.there=false;continue;}
    if(a.y>deck_end*U&&a.vy<U)a.vy=U;}
   if(!moves)continue;
   for(int j=0;j<pins;++j){Pin& b=p[j];if(j==i||!b.there||(j<i&&(b.vx||b.vy)))continue;
    if(mag(a.x-b.x)>500*U||mag(a.y-b.y)>500*U)continue;
    if(a.y>deck_end*U||b.y>deck_end*U)continue;
    I ax=a.x,ay=a.y,avx=a.vx,avy=a.vy;I r=2*pin_r-4;
    if(!a.up){                                                            // a falling pin reaches out: the nearest spot on it, from its foot to its head
     const I len=(pin_h-40)*a.tilt/1024*U;I t=((b.x-a.x)*a.ux+(b.y-a.y)*a.uy)/4096;if(t<0)t=0;if(t>len)t=len;
     ax+=t*a.ux/4096;ay+=t*a.uy/4096;const I w=t/U*a.turn;                // and that spot also moves because the pin spins round
     avx-=w*a.uy/4096*U/4096;avy+=w*a.ux/4096*U/4096;
     r=(b.up?50:36)+(t>200*U?32:52);
     if(!b.up&&b.tilt>600&&a.tilt>600)r=70;}
    const I was_x=avx,was_y=avy;
    if(!meet(ax,ay,avx,avy,b.x,b.y,b.vx,b.vy,r,15,15,55,nx,ny,deep,force))continue;
    a.vx+=avx-was_x;a.vy+=avy-was_y;if(force>hit)hit=(int)force;
    b.x+=deep/2*nx/4096;b.y+=deep/2*ny/4096;a.x-=deep/2*nx/4096;a.y-=deep/2*ny/4096;
    if(force>U/8&&!a.up)a.turn=a.turn/2+some(14);
    if(b.up&&root(b.vx*b.vx+b.vy*b.vy)>U*3/10)fell(b,nx,ny);
    if(a.up&&root(a.vx*a.vx+a.vy*a.vy)>U*3/10)fell(a,-nx,-ny);}
  }}
 // True when nothing that matters moves any more
 bool still(){
  if(rolling)return false;
  bool any=false;for(const auto& q:p)if(q.there&&(mag(q.vx)+mag(q.vy)>U/30||(!q.up&&q.tilt<1024)))any=true;
  quiet=any?0:quiet+1;return quiet>250||ms>12000;}
 void finish(){for(int g=0;g<14000&&!still();++g)step();}
};
// ---- how the other two bowl ----
// They try a throw in their heads (a copy of the lane, with other luck), one per call, and keep the best. Then the arm does not do quite what the head wanted.
struct Mind{
 Throw best;int got=-1,at=0;
 static constexpr int tries=36;
 void begin(){got=-1;at=0;best=Throw{};}
 // who: 0 Earl (fast, a big hook), 1 Rosie (slow and nearly straight)
 bool think(const Lane& real,int who){
  if(at>=tries)return false;
  Lane l=real;l.seed=l.seed*6364136223846793005ul+1442695040888963407ul+(unsigned long)at;if(!l.seed)l.seed=7;
  const int before=l.count();Throw t;t.speed=who?6900:8400;t.hook=who?-250:-1150;
  const int aim=at%18*56-476+l.some(20),from=at<18?(who?150:330):(who?-120:120);      // where on the deck it should arrive, and where the feet are
  const I run=(head_y-11000)*1000/t.speed,pull=t.hook*run/1000*run/2000;               // ms, mm
  t.x=from;t.angle=(int)((aim-from-pull)*10000/head_y);
  l.roll(t);l.finish();const int down=(before-l.count())*4+(before==10&&(l.mask()&1)==0)+(l.count()==0?6:0);
  if(down>got){got=down;best=t;}
  ++at;return at<tries;}
 Throw arm(Lane& l,int who){Throw t=best;const int w=who?80:46;t.angle+=(l.some(w)+l.some(w))/2;t.speed+=l.some(who?200:500);t.hook+=l.some(who?60:230);t.x+=l.some(8);return t;}
};
}
