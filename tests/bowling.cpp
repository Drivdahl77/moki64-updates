// Bowling's rules and its pins (include/bowling.hpp): known score sheets, a second way of counting beside the first, and how the pins behave.
#include "bowling.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
using namespace bowl;
static int fails=0;static long checks=0;
#define CHECK(x) do{++checks;if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);if(++fails>20)std::exit(1);}}while(0)
static Sheet of(std::initializer_list<int> r){Sheet s;for(int k:r)CHECK(s.add(k));return s;}
// The same count, written another way: the balls of each frame first, then each frame's own points with its bonus
static int plain(const Sheet& s){int t=0,i=0;for(int f=0;f<10;++f){if(f==9){while(i<s.n)t+=s.r[i++];break;}if(s.r[i]==10){t+=10+s.r[i+1]+s.r[i+2];++i;}else{const int two=s.r[i]+s.r[i+1];t+=two+(two==10?s.r[i+2]:0);i+=2;}}return t;}
static int played(Lane& l,int who){Sheet c;unsigned m=1023;while(!c.over()){if(c.standing()==10)m=1023;l.rack(m);CHECK(l.count()==c.standing());Mind b;b.begin();while(b.think(l,who)){}const int was=l.count();l.roll(b.arm(l,who));l.finish();m=l.mask();CHECK(c.add(was-l.count()));}return c.total(9);}
int main(){
 {Sheet s;for(int i=0;i<12;++i){CHECK(!s.over());CHECK(s.standing()==10);CHECK(s.add(10));}CHECK(s.over()&&s.total(9)==300&&!s.add(10));CHECK(s.mark(9,0)=='X'&&s.mark(9,1)=='X'&&s.mark(9,2)=='X'&&s.mark(0,0)=='X'&&s.mark(0,1)==' ');}
 {Sheet s;for(int i=0;i<21;++i)CHECK(s.add(5));CHECK(s.over()&&s.total(9)==150&&s.mark(3,1)=='/'&&s.mark(9,1)=='/'&&s.mark(9,2)=='5');}
 {Sheet s;for(int i=0;i<20;++i)CHECK(s.add(i&1?0:9));CHECK(s.over()&&s.total(9)==90&&s.mark(0,1)=='-'&&s.mark(9,2)==' ');}
 {const Sheet s=of({10,7,3,9,0,10,0,8,8,2,0,6,10,10,10,8,1});CHECK(s.over()&&s.total(9)==167);const int w[10]={20,39,48,66,74,84,90,120,148,167};for(int f=0;f<10;++f)CHECK(s.total(f)==w[f]);}   // the sheet in every beginner's book
 {Sheet s=of({10});CHECK(s.total(0)<0&&s.frame()==1&&s.ball()==0&&s.standing()==10);CHECK(s.add(3));CHECK(s.total(0)<0&&s.standing()==7&&!s.add(8));CHECK(s.add(7));CHECK(s.total(0)==20&&s.total(1)<0);}
 {Sheet s;for(int i=0;i<9;++i)s.add(10);CHECK(s.frame()==9);s.add(10);CHECK(s.standing()==10&&!s.over());s.add(4);CHECK(s.standing()==6&&!s.add(7));s.add(6);CHECK(s.over()&&s.mark(9,1)=='4'&&s.mark(9,2)=='/');}
 {Sheet s;for(int i=0;i<18;++i)s.add(0);s.add(0);CHECK(s.standing()==10);s.add(10);CHECK(!s.over()&&s.standing()==10&&s.mark(9,1)=='/');s.add(10);CHECK(s.over()&&s.total(9)==20&&s.mark(9,2)=='X');}
 srand(3);for(int g=0;g<200000;++g){Sheet s;int last=-1;while(!s.over()){int k=rand()%4==0?s.standing():rand()%(s.standing()+1);CHECK(s.add(k));const int t=s.now();CHECK(t>=last);last=t;}CHECK(s.total(9)==plain(s)&&s.total(9)<=300);}
 for(I v=0;v<100000;++v){const I r=root(v*v+v);CHECK(r==v);}
 // the pins
 Lane l;l.seed=99;
 for(int g=0;g<20;++g){l.rack();Throw t;t.x=-450;t.angle=-300;l.roll(t);l.finish();CHECK(l.gutter&&l.count()==10);}                      // in the gutter nothing falls
 {l.rack();for(int i=0;i<3000;++i)l.step();CHECK(l.count()==10&&!l.p[0].vx);}                                                          // and by themselves they stand
 auto strikes=[&](int aim){int n=0;for(int g=0;g<600;++g){l.rack();Throw t;t.speed=7600+l.some(500);t.angle=(aim+l.some(8))*10000/18288;l.roll(t);l.finish();CHECK(l.ms<=12001);n+=!l.count();for(const auto& q:l.p)if(q.there)CHECK(mag(q.x)<=800*U&&q.y<=(pit_end+20)*U&&q.y>17000*U);}return n/6;};
 const int pocket=strikes(-65),other=strikes(65),middle=strikes(0),thin=strikes(-240);std::printf("strikes in 100: left pocket %d, right pocket %d, head on %d, far off %d\n",pocket,other,middle,thin);
 CHECK(pocket>15&&pocket<60&&mag(pocket-other)<9&&middle<pocket/2&&thin<4);                                                              // the pocket is worth looking for, and both sides are alike
 {Lane a=l,b=l;a.rack();b.rack();Throw t;t.angle=-30;a.roll(t);b.roll(t);a.finish();b.finish();CHECK(a.mask()==b.mask()&&a.ms==b.ms);}       // the same throw with the same luck is the same: the sound is worked out beforehand
 for(int who=0;who<2;++who){long sum=0;int low=300,high=0;const int N=120;for(int g=0;g<N;++g){const int v=played(l,who);sum+=v;if(v<low)low=v;if(v>high)high=v;}std::printf("%s: average %ld, %d to %d\n",who?"Rosie":"Earl",sum/N,low,high);CHECK(sum/N>105&&sum/N<155);}
 std::printf("%s bowling rules and pins: %ld checks\n",fails?"FAILED":"PASS",checks);return fails!=0;}
