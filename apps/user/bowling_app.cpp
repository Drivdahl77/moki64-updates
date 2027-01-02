// MOKI 64 0.114.0: Bowling, alone or with Earl and Rosie, as a program outside the kernel. The score sheet, the pins and how the other two bowl are include/bowling.hpp.
// The lane is drawn here, pixel by pixel, in whole numbers, into `buf`, which goes to the window in one piece (call 17). Buttons, the sheet and the words come on top.
// The kernel calls app_event: paint, key, mouse down/move/up, and 30 times a second a tick (9); ret=1 then asks for a new picture.
// Keys: left and right (held) move you or the arrow, Space or Enter goes on, 1 to 5 curve, Esc back to your place, N new game, E easy aim, M sound.
// The game is kept in BOWLING.TXT in the person's folder after every ball (calls 120 and 121, kernel/game.inc).
#include "cards.hpp"
#include "../../include/bowling.hpp"
enum{PE_DOWN=5,PE_MOVE=6,PE_UP=7,PE_TICK=9,SYS_KEY_DOWN=107,SYS_ENGINE=108,SYS_SCORE_GET=120,SYS_SCORE_PUT=121};
extern "C" const char bowl_mark[] __attribute__((used))="BOWLING 1";      // the kernel looks for these words in C:\\GAMES\\BOWLING.APP
using bowl::I;using bowl::U;
static const char* const names[3]={"You","Earl","Rosie"};
static const unsigned ball_a[3]={0x1f5fd0,0xb3231c,0x1b8f7a},ball_b[3]={0x8fd0ff,0xff9a3c,0xd8f5b0};
enum State{S_MENU,S_STAND,S_AIM,S_POWER,S_THINK,S_ROLL,S_SHOW,S_SWEEP,S_OVER};
// constinit: nobody runs constructors in a program here, so first values must be in the file
static constinit bowl::Sheet sheet[3];static constinit bowl::Lane lane;static constinit bowl::Mind mind;
static State st=S_MENU;static bool started=false,need=true,easy=false,sound=true,fast=false;
static int mode=0,cur=0,curve=0,stand_x=0,aim=0,swing=0,power=0,clock_ms=0,roll_ms=0,rot=0;static unsigned mask=1023;   // mode 0: alone, 1: with Rosie, 2: with both
static long best=0,games=0,points=0,strikes=0;static int cam_y=-4500;static bool new_best=false;
static char msg[112]="",shout[16]="";static int shout_ms=0;
static int win_w=820,win_h=680,pressed=-1,press_x=0,press_stand=0,press_aim=0;static bool lane_press=false,moved=false;
// ---- words and numbers ----
static void cat(char* d,const char* s,unsigned cap){unsigned n=0;while(d[n])++n;for(unsigned i=0;s[i]&&n+1<cap;)d[n++]=s[i++];d[n]=0;}
static void cat_num(char* d,unsigned long v,unsigned cap){char t[24];int n=0;do{t[n++]=(char)('0'+v%10);v/=10;}while(v);char o[24];int m=0;while(n)o[m++]=t[--n];o[m]=0;cat(d,o,cap);}
static void say(const char* s){copy_text(msg,s,sizeof msg);}
static void cry(const char* s){copy_text(shout,s,sizeof shout);shout_ms=1500;}
static int seats(){return mode+1;}
static int who_of(int seat){return mode==1&&seat==1?2:seat;}              // the seat's name, ball and manners
// ---- what is kept ----
// 1 best games points strikes mode easy sound who pins-that-stand curve place R the balls of the three, one letter each ('0' to ':'), a comma after each
static bool save(){
 char t[256]="1";const bool live=st!=S_MENU&&st!=S_OVER;
 const unsigned long v[12]={(u64)best,(u64)games,(u64)points,(u64)strikes,(u64)mode,easy,sound,(u64)cur,mask,(u64)(curve+2),(u64)(stand_x+500),live};
 for(unsigned long x:v){cat(t," ",sizeof t);cat_num(t,x,sizeof t);}
 cat(t," R",sizeof t);if(live)for(int p=0;p<seats();++p){char o[bowl::most_rolls+2];int k=0;for(;k<sheet[p].n;++k)o[k]=(char)('0'+sheet[p].r[k]);o[k++]=',';o[k]=0;cat(t,o,sizeof t);}
 unsigned n=0;while(t[n])++n;t[n++]='\n';return sys3(SYS_SCORE_PUT,(u64)t,n,0)==0;}
// True: a game you were in the middle of is back
static bool load(){
 char t[257];const u64 n=sys3(SYS_SCORE_GET,(u64)t,sizeof t-1,0);if(!n||n>=sizeof t)return false;
 t[n]=0;unsigned long v[13]={};int k=0;bool in=false;u64 i=0;
 for(;i<n&&t[i]!='R';++i){if(t[i]>='0'&&t[i]<='9'){if(!in){if(k==13)return false;in=true;++k;}if(v[k-1]>1000000000000ul)return false;v[k-1]=v[k-1]*10+(unsigned long)(t[i]-'0');}else in=false;}
 if(k!=13||v[0]!=1||t[i]!='R'||v[1]>300||v[5]>2||v[8]>2||v[9]>1023||v[10]>4||v[11]>1000)return false;
 best=(long)v[1];games=(long)v[2];points=(long)v[3];strikes=(long)v[4];mode=(int)v[5];easy=v[6]!=0;sound=v[7]!=0;curve=(int)v[10]-2;stand_x=(int)v[11]-500;if(stand_x>440)stand_x=440;if(stand_x<-440)stand_x=-440;
 if(!v[12])return false;
 bowl::Sheet s[3];int p=0;for(++i;i<n&&p<seats();++i){if(t[i]==','){++p;continue;}if(t[i]<'0'||t[i]>':'||!s[p].add(t[i]-'0'))return false;}
 if(p<seats()||(int)v[8]>=seats())return false;
 const int c=(int)v[8];unsigned m=(unsigned)v[9];int up=0;for(int q=0;q<10;++q)up+=m>>q&1;
 if(s[c].over()||up!=s[c].standing())return false;
 for(int q=0;q<3;++q)sheet[q]=s[q];
 cur=c;mask=m;return true;}
// ---- the picture: small tools ----
static const int MAX_W=2560,MAX_H=1440;static unsigned buf[MAX_W*MAX_H];static int vw=1,vh=1;    // buf: memory is only given for the part that is used
static int F=900,HY=100,CAM_H=1350;                                       // how strong the lens is, the row of the horizon, how high the eye is (mm)
static unsigned mix(unsigned a,unsigned b,int k){                         // k 0: a, 256: b
 const unsigned rb=((a&0xff00ff)*(unsigned)(256-k)+(b&0xff00ff)*(unsigned)k)>>8&0xff00ff,g=((a&0xff00)*(unsigned)(256-k)+(b&0xff00)*(unsigned)k)>>8&0xff00;return 0xff000000u|rb|g;}
static unsigned shade(unsigned c,int k){                                  // k 256: as it is; above: towards white
 if(k>256){int w=k-256;if(w>256)w=256;return mix(c,0xffffff,w);}
 if(k<0)k=0;
 return 0xff000000u|(((c&0xff00ff)*(unsigned)k>>8)&0xff00ff)|(((c&0xff00)*(unsigned)k>>8)&0xff00);}
static void dot(int x,int y,unsigned c,int k){if(x<0||y<0||x>=vw||y>=vh||k<=0)return;unsigned& d=buf[y*vw+x];d=k>=256?0xff000000u|c:mix(d,c,k);}
static int isin(int a){                                                   // 4096 is a whole turn; the answer is -4096 to 4096
 a&=4095;const bool neg=a>=2048;if(neg)a-=2048;const long p=(long)a*(2048-a);const int v=(int)(4096l*16*p/(5l*2048*2048-4*p));return neg?-v:v;}
static int icos(int a){return isin(a+1024);}
static unsigned long noise(unsigned long v){v=(v^(v>>15))*0x2c1b3c6dul;v=(v^(v>>12))*0x297a2d39ul;return (v^(v>>15))&0xffffffff;}
// Letters of 5 x 7 squares for the sign and the shouts
static const char* const abc="ABCDEFGIKLMNOPRSTUWY!";
static const unsigned char face5[][7]={{14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},{30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},{14,17,16,23,17,17,14},{14,4,4,4,4,4,14},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
 {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},{30,17,17,30,16,16,16},{30,17,17,30,20,18,17},{15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},{17,17,17,21,21,27,17},{17,17,10,4,4,4,4},{4,4,4,4,4,0,4}};
static int big_width(const char* s,int c){int n=0;while(s[n])++n;return n?(6*n-1)*c:0;}
static void big(const char* s,int x,int y,int c,unsigned rgb,int ch=0,int in=0){if(!ch)ch=c;for(;*s;++s,x+=6*c){int k=0;while(abc[k]&&abc[k]!=*s)++k;if(!abc[k])continue;for(int r=0;r<7;++r)for(int q=0;q<5;++q)if(face5[k][r]>>(4-q)&1)box(x+q*c+in*2,y+r*ch+in,c-in*4,ch-in*2,rgb);}}
// ---- the lane's boards and the painted wall above the pins, made once, with smaller and smaller copies for things far away ----
static const int PITCH=1720,LT=2048,WT_W=2048,WT_H=256,WALL_Y=17900,OPEN_H=620,SIGN_H=1560,CEIL=3000;
static unsigned boards[10][LT],wall[5][WT_W*WT_H];
static void make_boards(){
 for(int i=0;i<LT;++i){
  const int x=i*PITCH/LT-PITCH/2,a=x<0?-x:x;unsigned c;
  if(a<527){const int n=(x+527)*39/1054,at=(x+527)*39%1054;const unsigned long h=noise((unsigned long)n+77);c=mix(0xd69a55,h&1?0xb87636:0xe9b878,(int)(h>>4&127));if(at<40)c=mix(c,0x6b3d17,90);}
  else if(a<541)c=0x3a2413;
  else if(a<748){const int q=a<644?644-a:a-644;c=mix(0x1c2530,0x5d6f80,q*200/104);}
  else c=mix(0x20485a,0x2f6b82,(a-748)*2);
  boards[0][i]=c&0xffffff;}
 for(int m=1;m<10;++m)for(int i=0;i<LT>>m;++i)boards[m][i]=mix(boards[m-1][2*i],boards[m-1][2*i+1],128);}
static void make_wall(){
 unsigned* w=wall[0];
 for(int y=0;y<WT_H;++y)for(int x=0;x<WT_W;++x){                          // dusk over the mountains
  unsigned c=y<150?mix(0x1a2350,0xa8497a,y*256/150):mix(0xa8497a,0xffb45e,(y-150)*256/106);
  const int far_=176+isin(x*4)/170+isin(x*14+900)/330-isin(x*2+300)/500,near_=212+isin(x*6+2000)/240+isin(x*22)/700;
  if(y>far_)c=mix(0x5a3a78,0x8a4a80,(y-far_)*3>256?256:(y-far_)*3);
  if(y>far_&&y<far_+9+isin(x*40)/1400)c=0xe9d5ea;                         // snow on the far ones
  if(y>near_)c=mix(0x1d2748,0x2c2a55,(y-near_)*4>256?256:(y-near_)*4);
  if(y<5||y>=WT_H-6)c=0xf3d283;
  w[y*WT_W+x]=c;}
 for(int k=0;k<240;++k){const unsigned long h=noise((unsigned long)k*31+5);const int x=(int)(h%WT_W),y=8+(int)(h/WT_W%95);w[y*WT_W+x]=0xffffff;if(k%5==0&&x+1<WT_W){w[y*WT_W+x+1]=0xcfd8ff;w[(y+1)*WT_W+x]=0xcfd8ff;}}
 for(int y=-22;y<=22;++y)for(int x=-48;x<=48;++x){const int a=x*100/218,d=a*a+y*y;if(d<=484)w[(46+y)*WT_W+1790+x]=(a-7)*(a-7)+(y+5)*(y+5)<380?0xfff6da:0xe8dcb8;}   // the wall's picture is 2.18 times as wide as it is stored
 tgt=w;tgt_w=WT_W;tgt_h=WT_H;
 {const char* s="MOKI LANES";const int c=20,ch=12,x=(WT_W-big_width(s,c))/2,y=52;big(s,x-8,y+5,c,0x301040,ch);big(s,x,y,c,0xff5c8a,ch);big(s,x,y,c,0xffc2d5,ch,2);big(s,x,y,c,0xfff4f8,ch,4);}
 tgt=0;
 for(int m=1;m<5;++m){const int W=WT_W>>m,H=WT_H>>m;for(int y=0;y<H;++y)for(int x=0;x<W;++x){const unsigned* a=wall[m-1]+2*y*2*W+2*x;wall[m][y*W+x]=mix(mix(a[0],a[1],128),mix(a[2*W],a[2*W+1],128),128);}}}
// ---- the room: for every row of the picture, what the eye meets there ----
static int proj_y(I y,I h){const I z=y-cam_y;return HY+(int)((CAM_H-h)*F/(z>50?z:50));}
static int proj_x(I x,I y){const I z=y-cam_y;return vw/2+(int)(x*F/(z>50?z:50));}
static unsigned wall_at(I h,I X16,int m){                                 // the wall above the opening: the picture, and the plain wall higher up. X16: mm*256
 if(h>=SIGN_H)return h<SIGN_H+40?0xff0d1622u:mix(0x1b2d40,0x0f1a28,(int)((h-SIGN_H)*256/(CEIL-SIGN_H)>256?256:(h-SIGN_H)*256/(CEIL-SIGN_H)));
 if(h<OPEN_H)return 0xffe6d2a8u;                                          // the light on the pins, as the floor shows it
 const int W=WT_W>>m;int y=(int)((SIGN_H-h)*(WT_H>>m)/(SIGN_H-OPEN_H));if(y>=WT_H>>m)y=(WT_H>>m)-1;
 return wall[m][y*W+((int)((X16*(WT_W>>m)/(3440*256)+(W/2)))&(W-1))];}     // the picture is two lanes wide, and comes again
static void room(){
 const I zw=WALL_Y-cam_y;const int cx=vw/2;
 int wm=0;while(wm<4&&zw*WT_W/F/3440>>(wm+1))++wm;
 for(int row=0;row<vh;++row){
  unsigned* d=buf+row*vw;const int dy=row-HY;const I hw=CAM_H-dy*zw/F;     // hw: how high up this row meets the wall
  const I step_w=zw*256/F,x_w=-cx*step_w;
  if(hw>CEIL){const I z=(I)(CEIL-CAM_H)*F/(dy?-dy:1),y=z+cam_y;I q=y%2600;if(q<0)q+=2600;const unsigned c=q<230?0x8fb6c9:0x0c1520;const int k=(int)(z*120/zw);const unsigned e=mix(c,0x0f1a28,k>256?256:k);for(int x=0;x<vw;++x)d[x]=e;continue;}
  if(hw>=OPEN_H){I X=x_w;for(int x=0;x<vw;++x,X+=step_w)d[x]=wall_at(hw,X,wm);continue;}
  const I z=dy>0?(I)CAM_H*F/dy:1l<<40,y=z+cam_y;
  if(hw<=0){                                                             // the floor in front of the wall
   const I st_=z*256/F;I X=-cx*st_;const I per=st_*LT/PITCH;              // texels*256 a pixel
   int m=0;while(m<9&&(per>>8)>>(m))++m;
   const I h=(I)CAM_H*(zw-z)/z;const int gl=h<OPEN_H?30+(int)((OPEN_H-h)*40/OPEN_H):h<SIGN_H?38-(int)((h-OPEN_H)*18/(SIGN_H-OPEN_H)):h<CEIL?20-(int)((h-SIGN_H)*20/(CEIL-SIGN_H)):0;   // the polish shows the wall upside down
   const int lit=(int)(150+(y>0?y:0)*90/WALL_Y);const int edge=(int)(860l*F/z),wood=(int)(528l*F/z);
   const bool approach=y<0;const bool line=y>-14&&y<14;
   I Xw=x_w;const unsigned mk=(unsigned)(LT>>m)-1;I u=(X+(I)(PITCH/2)*256)*LT/PITCH;u>>=0;
   for(int x=0;x<vw;++x,u+=per,Xw+=step_w){
    const int a=x<cx?cx-x:x-cx;unsigned c=approach?0:boards[m][(unsigned long)((u+((I)LT*256*64))>>8>>m)&mk];
    if(approach){const unsigned t=(unsigned)((u+((I)LT*256*64))>>8);const unsigned long n=m>3?0:noise(t/62);c=mix(0xa86a34,0xc98a4c,(int)(n&127)+40);if(m<4&&t%62<3)c=mix(c,0x5a3313,100);}
    if(line)c=0x15181c;
    int k=lit;if(a>edge)k=k*120/256;                                     // the other lanes are in the shade
    c=shade(c,k+40);d[x]=mix(c,wall_at(h,Xw,wm),a<=wood||approach?gl:gl/3);}
   continue;}
  // through the opening: the deck the pins stand on, the sides, the curtain at the back
  const I zb=bowl::pit_end-cam_y;
  {I X=x_w;const I stf=(z<zb?z:zb)*256/F;I Xf=-cx*stf;const bool deck=y<bowl::deck_end;const I hb=CAM_H-dy*zb/F;
   for(int x=0;x<vw;++x,X+=step_w,Xf+=stf){
    I xm=X/256+(I)PITCH*32+PITCH/2;const I n=xm/PITCH-32;xm=xm%PITCH-PITCH/2;const I a=xm<0?-xm:xm;const bool main_=n==0;unsigned c;
    if(a>745)c=mix(0x2f6b82,0x173947,(int)(hw*256/OPEN_H));
    else{const I xb=Xf/256-n*PITCH,b=xb<0?-xb:xb;
     if(b>bowl::wall)c=mix(0x55616b,0x2a333b,(int)(hw*256/OPEN_H));
     else if(deck)c=b<527?mix(0xf0c98d,0xd9a868,(int)((y-WALL_Y)*256/1500)):0x232b33;
     else c=(xb/46&1)?mix(0x10151b,0x28323c,(int)((hb>0?hb:0)*256/900)):mix(0x0c1015,0x1e262e,(int)((hb>0?hb:0)*256/900));}
    d[x]=main_?0xff000000u|c:shade(c,140);}}}}
static void floor_disc(I X,I Y,I r,unsigned c,int k){                      // a round spot lying on the floor
 const I z=Y-cam_y;if(z<300)return;const int cx=proj_x(X,Y),cy=proj_y(Y,0),rx=(int)(r*F/z),ry=(int)(r*F/z*CAM_H/z);const int a=rx>0?rx:1,b=ry>1?ry:r>20&&r<200?2:1;
 if(cx+a<0||cx-a>=vw||cy-b>=vh||cy+b<0)return;
 for(int y=-b;y<=b;++y)for(int x=-a;x<=a;++x){const long e=(long)x*x*256/(a*a)+(long)y*y*256/(b*b);if(e<=256)dot(cx+x,cy+y,c,e>190?k*(int)(256-e)/66:k);}}
static void floor_arrow(I X,I Y,I len,I half,unsigned c,int k){            // points down the lane
 const int y0=proj_y(Y+len,0),y1=proj_y(Y,0);for(int row=y0<0?0:y0;row<=y1&&row<vh;++row){const int dy=row-HY;if(dy<=0)continue;const I z=(I)CAM_H*F/dy;I q=Y+len-(z+cam_y);if(q<0)q=0;if(q>len)q=len;const int w=(int)(half*q/len*F/z),cx=vw/2+(int)(X*F/z);for(int x=cx-w;x<=cx+w;++x)dot(x,row,c,k);}}
// ---- a pin: round all the way along, so each pixel only needs how far along it is, and how far from the middle line ----
static int body[257];static void make_body(){static const short at[][2]={{0,26},{19,36},{57,50},{86,57},{114,60},{149,58},{184,47},{219,32},{239,25},{254,23},{273,24},{298,28},{343,32},{382,32}};
 int k=0;for(int i=0;i<=256;++i){const int mm=i*381/256;while(mm>at[k+1][0])++k;body[i]=at[k][1]*16+(at[k+1][1]-at[k][1])*16*(mm-at[k][0])/(at[k+1][0]-at[k][0]);}}   // sixteenths of a mm
static void draw_pin(I X,I Y,I Z,I ux,I uy,int tilt,bool mirror,int dim,int top,int low){
 const int s=isin(tilt),c=icos(tilt);const I foot=Z+50l*s/4096,tip=foot+381l*c/4096-14l*s/4096;const I z0=Y-cam_y,z1=Y+uy*s/4096*381/4096-cam_y;if(z0<400||z1<400)return;
 const I ax=vw*128+X*F*256/z0,bx=vw*128+(X+ux*s/4096*381/4096)*F*256/z1,sg=mirror?-1:1;
 const I ay=HY*256+(CAM_H-sg*foot)*F*256/z0,by=HY*256+(CAM_H-sg*tip)*F*256/z1;
 const I sc0=(I)F*4096/z0,sc1=(I)F*4096/z1;                                // pixels a mm, times 4096
 I dx=bx-ax,dy=by-ay,len=bowl::root(dx*dx+dy*dy);if(len<64){len=64;dx=0;dy=-64;}
 const I vx=dx*4096/len,vy=dy*4096/len,full=381*((sc0+sc1)/2)/16,inv=(256l<<16)/len;const bool end_on=len<full*92/100;
 const I R1=33*sc1/16,tc=len*91/100,Rb=60*((2*sc0+sc1)/3)/16,tb=len*30/100,r0=26*sc0/16;I thin=full>len?bowl::root(full*full-len*len)*r0/full:0;
 I reach=64*(sc0>sc1?sc0:sc1)/16+512;int x0=(int)((ax<bx?ax:bx)-reach)/256,x1=(int)((ax>bx?ax:bx)+reach)/256,y0=(int)((ay<by?ay:by)-reach)/256,y1=(int)((ay>by?ay:by)+reach)/256;
 if(x0<0)x0=0;if(x1>=vw)x1=vw-1;if(y0<top)y0=top;if(y0<0)y0=0;if(y1>low)y1=low;if(y1>=vh)y1=vh-1;
 for(int y=y0;y<=y1;++y){unsigned* d=buf+y*vw;
  for(int x=x0;x<=x1;++x){
   const I qx=x*256l+128-ax,qy=y*256l+128-ay,t=(qx*vx+qy*vy)>>12;I q=(qy*vx-qx*vy)>>12;I r=0;int idx=-1;
   if(t>=0&&t<=tc){idx=(int)(t*inv>>16);if(idx>256)idx=256;r=body[idx]*(sc0+(sc1-sc0)*idx/256)/256;}
   else if(t<0&&thin>0&&t>-thin)r=bowl::root(thin*thin-t*t)*r0/thin;
   else if(t>tc){const I e=t-tc;if(e<R1)r=bowl::root(R1*R1-e*e);}
   if(end_on){const I e=t-tb;if(e<Rb&&e>-Rb){const I w=bowl::root(Rb*Rb-e*e);if(w>r){r=w;idx=-1;}}}
   if(r<=0)continue;
   const I a=q<0?-q:q;I cov=r-a+128;if(cov<=0)continue;if(cov>256)cov=256;
   int n=(int)(q*256/(r>0?r:1));if(vy>0)n=-n;if(mirror)n=-n;          // -256 left edge, 256 right edge, seen from the front
   if(n>256)n=256;if(n<-256)n=-256;
   int li=250-(n+70)*(n+70)*150/106276;if(n>-120&&n<-50)li+=14;
   unsigned k=0xfbf8ef;if(idx>=0&&((idx>=150&&idx<=158)||(idx>=167&&idx<=175)))k=0xd02a24;
   if(n>200)li+=(n-200)/3;                                                // a little light comes back from the side
   k=shade(k,li*dim/256);d[x]=mirror?mix(d[x],k,(int)(cov*70/256)):mix(d[x],k,(int)cov);}}}
static void draw_ball(I X,I Y,I Z,int who,bool mirror,int low){
 const I z=Y-cam_y;if(z<400)return;const I cx=vw*128+X*F*256/z,cy=HY*256+(CAM_H-(mirror?-Z:Z))*F*256/z,R=(I)bowl::ball_r*F*256/z;
 int x0=(int)((cx-R)/256)-1,x1=(int)((cx+R)/256)+1,y0=(int)((cy-R)/256)-1,y1=(int)((cy+R)/256)+1;if(x0<0)x0=0;if(x1>=vw)x1=vw-1;if(y0<0)y0=0;if(y1>low)y1=low;if(y1>=vh)y1=vh-1;
 const int s=isin(rot),c=icos(rot);static const int hole[3][3]={{-420,3900,1150},{420,3900,1150},{0,4080,-300}};int h[3][3];
 for(int k=0;k<3;++k){h[k][0]=hole[k][0];h[k][1]=(hole[k][1]*c-hole[k][2]*s)/4096;h[k][2]=(hole[k][1]*s+hole[k][2]*c)/4096;}
 for(int y=y0;y<=y1;++y){unsigned* d=buf+y*vw;
  for(int x=x0;x<=x1;++x){
   const I qx=x*256l+128-cx,qy=y*256l+128-cy,q2=qx*qx+qy*qy;if(q2>=(R+128)*(R+128))continue;
   I cov=256;const I rr=R*R;if(q2>(R-256)*(R-256)){const I e=bowl::root(q2);cov=R+128-e;if(cov<=0)continue;if(cov>256)cov=256;}
   int nx=(int)(qx*4096/R),ny=(int)(-qy*4096/R);if(mirror)ny=-ny;int nz=q2<rr?(int)(bowl::root(rr-q2)*4096/R):0;
   const int py=(ny*c+nz*s)/4096,pz=(-ny*s+nz*c)/4096;                     // the same spot on the ball before it rolled
   int v=isin(nx*3/10+isin(py/3+pz/5)/5+700)+isin(pz*4/10+isin(nx/3-py/4)/4);v=v<0?-v:v;
   unsigned k=mix(ball_a[who],ball_b[who],v<700?(700-v)*256/900:0);
   for(const auto& o:h)if((long)nx*o[0]+(long)ny*o[1]+(long)nz*o[2]>4096l*4070)k=0x0a0c10;
   const int lg=(-nx*5+ny*8+nz*6)/11;int li=70+(lg>0?lg*190/4096:0);if(lg>3900)li+=(lg-3900)*220/260;
   k=shade(k,li);d[x]=mirror?mix(d[x],k,(int)(cov*80/256)):mix(d[x],k,(int)cov);}}}
// ---- one picture of the lane ----
static bowl::Throw your_throw(int speed){bowl::Throw t;t.x=stand_x;t.angle=aim;t.speed=speed;static const int h[5]={-900,-400,0,400,900};t.hook=h[curve+2];return t;}
static int pins_up=0,bar_y=0,bar_h=-1;                                    // how high the machine holds the pins (mm); where its bar is, and how high its lower edge hangs (-1: put away)
static void scene(){
 room();
 if(proj_y(0,0)<vh){for(int i=-2;i<=2;++i)floor_disc(i*210,-1500,22,0x3a2413,220);}
 for(int i=-3;i<=3;++i){const int a=i<0?-i:i;floor_arrow(i*135,4700-a*330,420,34,0x3f1d0b,240);}
 for(int i=-4;i<=4;++i)if(i)floor_disc(i*108,2100,14,0x4a2510,220);
 if(st==S_STAND||st==S_AIM||st==S_POWER){                                  // where the ball would go at a good middle speed
  const bowl::Throw t=your_throw(8200);I x=t.x*U,y=0,vy=t.speed*U/1000,vx=vy/10*t.angle/1000;I mark=500;
  for(int k=0;k<4000&&y<18000*U;++k){if(y>11000*U)vx+=t.hook*U/1000000;x+=vx;y+=vy;if(bowl::mag(x)>527*U)break;
   if(y/U>=mark){const I big_=24+mark/220;floor_disc(x/U,y/U,big_+big_/3,0x0b2c5e,150);floor_disc(x/U,y/U,big_,0xa8ecff,(int)(256-mark/120));mark+=260+mark/8;}}}
 const int top=proj_y(WALL_Y,OPEN_H),low=proj_y(bowl::deck_end,0);
 // the other lanes' pins, far to near
 for(int n=-3;n<=3;++n){if(!n)continue;const int px=proj_x((I)n*PITCH,18600);if(px<-vw/6||px>vw+vw/6)continue;for(int k=9;k>=0;--k){I x,y;bowl::Lane::spot(k,x,y);draw_pin(x+(I)n*PITCH,y,0,0,4096,0,false,140,top,vh);}}
 // far to near: the pins and the ball
 int ord[11],cnt=0;for(int k=0;k<10;++k)if(lane.p[k].there)ord[cnt++]=k;
 const bool ball=st==S_ROLL?lane.rolling:st==S_STAND||st==S_AIM||st==S_POWER||st==S_THINK;if(ball)ord[cnt++]=10;
 const I bally=st==S_ROLL?lane.by/U:0,ballx=st==S_ROLL?lane.bx/U:st==S_THINK?mind.best.x:stand_x;
 auto deep=[&](int k){return k==10?bally:lane.p[k].y/U;};
 for(int i=1;i<cnt;++i)for(int j=i;j&&deep(ord[j])>deep(ord[j-1]);--j){const int t=ord[j];ord[j]=ord[j-1];ord[j-1]=t;}
 const int who=who_of(cur);const int dw=proj_y(WALL_Y,0);
 for(int i=0;i<cnt;++i)if(ord[i]<10){const auto& q=lane.p[ord[i]];if(q.y<bowl::deck_end*U&&!(q.up&&pins_up>200)){if(!q.up&&q.tilt>300)floor_disc(q.x/U+q.ux*150*q.tilt/4096/1024,q.y/U+q.uy*150*q.tilt/4096/1024,90,0x3a2413,70);else floor_disc(q.x/U+14,q.y/U-6,52,0x3a2413,110);}}
 for(int i=0;i<cnt;++i)if(ord[i]<10){const auto& q=lane.p[ord[i]];if(q.up&&pins_up<50)draw_pin(q.x/U,q.y/U,0,0,4096,0,true,256,dw,vh);}
 const bool sunk=lane.gutter&&st==S_ROLL;
 if(ball&&!sunk){draw_ball(ballx,bally,bowl::ball_r,who,true,vh);floor_disc(ballx+12,bally,80,0x1c0f06,130);}
 for(int i=0;i<cnt;++i){const int k=ord[i];
  const I y=deep(k),over=y>bowl::deck_end?y-bowl::deck_end:0;const I drop=over*over/500;const int lo=over?low:vh;
  if(k==10){if(drop<260)draw_ball(ballx,bally,bowl::ball_r-(sunk?70:0)-drop,who,false,lo);}
  else if(drop<300){const auto& q=lane.p[k];draw_pin(q.x/U,y,q.up?pins_up:-drop,q.ux,q.uy,(int)q.tilt,false,256,q.up||over?top:0,lo);}
  }
 if(bar_h>=0){                                                            // the bar that sweeps the fallen pins away
  const int x0=proj_x(-735,bar_y),x1=proj_x(735,bar_y);int y0=proj_y(bar_y,bar_h+190),y1=proj_y(bar_y,bar_h);if(y0<top)y0=top;
  for(int y=y0;y<y1;++y)for(int x=x0<0?0:x0;x<x1&&x<vw;++x){const int k=(y-y0)*256/(y1-y0);buf[y*vw+x]=((x-x0)+(y-y0))/((x1-x0)/14+1)&1?shade(0xf3d283,280-k/2):shade(0x23303a,290-k/2);}}
}
static void rect(int x,int y,int w,int h,unsigned c,int k){for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i)dot(i,j,c,k);}
// ---- the window: what is where ----
enum Id{B_NEW,B_EASY,B_SOUND,B_CURVE,B_GO=B_CURVE+5,B_ALONE,B_ONE,B_BOTH,B_COUNT};
struct Spot{int x,y,w,h;bool on;};static Spot spot[B_COUNT];
static int BAR_Y=31,BAR_H=33,MSG_H=24,view_y=0,row_h=40,rows_=1;
static const char* label_of(int i){switch(i){case B_NEW:return "New game";case B_EASY:return easy?"Easy aim: on":"Easy aim: off";case B_SOUND:return sound?"Sound: on":"Sound: off";case B_ALONE:return "Bowl alone";case B_ONE:return "With Rosie";case B_BOTH:return "With Earl and Rosie";
  case B_GO:return st==S_STAND?easy?"Ready to throw":"Aim":st==S_AIM?easy?"Ready to throw":"Stop the arrow":st==S_POWER?"Throw!":"Hurry up";default:return "";}}
static void layout(){
 const bool large=win_w>=1100&&win_h>=860;fs=large?3:2;BAR_H=large?42:33;MSG_H=large?32:24;metrics(fs,1,asc,desc);{int d2;metrics(fs+2,1,asc2,d2);}RR=3;
 rows_=seats();row_h=2*asc+14;if(win_h<560||st==S_MENU)rows_=1;
 view_y=BAR_Y+BAR_H+2+(st==S_MENU?0:rows_*(row_h+3)+5);
 vw=win_w;vh=win_h-MSG_H-view_y;if(vw>MAX_W)vw=MAX_W;if(vh>MAX_H)vh=MAX_H;if(vh<60)vh=60;
 F=vh*19/10;if(F<vw*9/10)F=vw*9/10;HY=vh*21/100;
 for(auto& s:spot)s.on=false;
 {int x=8;for(int k=0;k<3;++k){const int w=text_width(fs,1,label_of(k))+22;spot[k]={x,BAR_Y+4,w,BAR_H-9,true};x+=w+8;}}
 const int bh=asc+20;
 if(st==S_MENU){int w=text_width(fs,1,label_of(B_BOTH))+50,y=view_y+vh*58/100;const int gap=bh+10;if(y+3*gap>win_h-MSG_H-4)y=win_h-MSG_H-4-3*gap;for(int k=0;k<3;++k)spot[B_ALONE+k]={(win_w-w)/2,y+k*gap,w,bh,true};}
 else if(st!=S_OVER&&cur==0&&(st==S_STAND||st==S_AIM||st==S_POWER)){
  const int cw=asc*2+6,y=win_h-MSG_H-bh-10;for(int k=0;k<5;++k)spot[B_CURVE+k]={12+k*(cw+4),y,cw,bh,true};
  const int w=text_width(fs,1,"Ready to throw")+40;int x=(win_w-w)/2;if(x<12+5*(cw+4)+10)x=12+5*(cw+4)+10;spot[B_GO]={x,y,w,bh,true};}
 else if(cur&&(st==S_THINK||st==S_ROLL)&&!fast){const int w=text_width(fs,1,"Hurry up")+40;spot[B_GO]={(win_w-w)/2,win_h-MSG_H-bh-10,w,bh,true};}}
static void button(int i){
 const Spot& s=spot[i];if(!s.on)return;
 const bool down=pressed==i,chosen=i>=B_CURVE&&i<B_CURVE+5&&i-B_CURVE-2==curve,strong=i>=B_GO;const int y=s.y+(down?1:0);
 const unsigned f=chosen?0xf3d283:strong?0xe8467a:0x24506a,ink=chosen?0x2a1a0c:0xffffff;
 round_rect(s.x,s.y+2,s.w,s.h,0x0a1420);round_rect(s.x,y,s.w,s.h,strong?0x8f1f48:0x12303f);round_rect(s.x+1,y+1,s.w-2,s.h-2,down?mix(f,0,40)&0xffffff:f);box(s.x+4,y+1,s.w-8,1,mix(f,0xffffff,90)&0xffffff);
 if(i>=B_CURVE&&i<B_CURVE+5){                                             // a picture of the way the ball goes
  const int k=i-B_CURVE-2,n=s.h-12,cx=s.x+s.w/2-k*n/12;for(int q=0;q<n;++q){const int e=q>n/3?q-n/3:0;box(cx+k*e*e*2/(n*3)-1,y+s.h-7-q,3,1,ink);}return;}
 const char* l=label_of(i);text(s.x+(s.w-text_width(fs,1,l))/2,y+(s.h+asc)/2-1,fs,1,l,ink);}
static void centre(int cx,int y,int size,int bold,const char* s,unsigned c){text(cx-text_width(size,bold,s)/2,y,size,bold,s,c);}
static void paint_sheet(){
 const int y0=BAR_Y+BAR_H+2,h=view_y-y0;box(0,y0,win_w,h,0x0f1c28);
 int nw=text_width(fs,1,"Rosie")+22,tw=text_width(fs+2,1,"300")+20;const int fw=(win_w-16-nw-tw)*10/104;tw=win_w-16-nw-fw*10-fw*4/10;
 for(int r=0;r<rows_;++r){
  const int p=rows_==1?cur:r,y=y0+4+r*(row_h+3);const bool on=p==cur&&st!=S_OVER;const bowl::Sheet& s=sheet[p];const int wh=who_of(p);
  const unsigned paper=on?0xfdf8ea:0xcfd5d6,ink=0x1d2733;
  box(8,y,win_w-16,row_h,paper);box(8,y,5,row_h,ball_a[wh]);
  text(18,y+(row_h+asc)/2-1,fs,1,names[wh],ink);
  int x=8+nw;const int f=s.frame();
  for(int k=0;k<10;++k){
   const int w=k==9?fw+fw*4/10:fw;const int balls=k==9?3:2,cw=w/balls>asc+10?asc+10:w/balls;
   box(x,y,1,row_h,0x8a959c);if(on&&k==f&&!s.over())box(x+1,y,w-1,row_h,0xffe39a);
   for(int b=0;b<balls;++b){const int bx=x+w-cw*(balls-b);char m=k<9&&s.start(k)>=0&&s.start(k)<s.n&&s.r[s.start(k)]==10?(b?'X':' '):s.mark(k,b);
    if(b||k==9)box(bx,y,1,asc+5,0x8a959c);
    const char t[2]={m,0};if(m=='X'){box(bx+1,y,cw-1,asc+5,0xd02a24);centre(bx+cw/2+1,y+asc+1,fs,1,t,0xffffff);}else if(m=='/'){box(bx+1,y,cw-1,asc+5,0x1f5fd0);centre(bx+cw/2+1,y+asc+1,fs,1,t,0xffffff);}else if(m!=' ')centre(bx+cw/2+1,y+asc+1,fs,0,t,ink);}
   box(x+w-cw*(balls==3?3:1),y+asc+5,cw*(balls==3?3:1),1,0x8a959c);
   const int v=s.total(k);if(v>=0){char t[8]="";cat_num(t,(unsigned long)v,sizeof t);centre(x+w/2,y+row_h-5,fs,1,t,ink);}
   x+=w;}
  box(x,y,win_w-8-x,row_h,on?0x1f4257:0x2b3b47);char t[8]="";cat_num(t,(unsigned long)s.now(),sizeof t);centre((x+win_w-8)/2,y+(row_h+asc2)/2-1,fs+2,1,t,0xffffff);}}
static void panel(int cx,int y,int w,int h){int x=cx-w/2;if(x<4)x=4;if(w>vw-8)w=vw-8;rect(x,y,w,h,0x0b1524,205);rect(x,y,w,2,0xf3d283,256);rect(x,y+h-2,w,2,0xf3d283,256);}
static void big_words(const char* s,int y,int most,unsigned c){int k=1;while(big_width(s,k+1)<=most&&k<16)++k;const int x=(vw-big_width(s,k))/2;big(s,x+k/2+1,y+k/2+1,k,0x12081c);big(s,x-1,y-1,k,0xffffff);big(s,x,y,k,c);}
static void paint(){
 if(st==S_MENU)cam_y=12600;
 scene();tgt=buf;tgt_w=vw;tgt_h=vh;
 if(shout_ms>0&&shout[0]){const int up=(1500-shout_ms)/60;int w=vw*62/100;if(w>vh*12/10)w=vh*12/10;big_words(shout,vh*30/100-up,w,shout[0]=='G'?0x9fb3c0:0xffd35a);}
 if(st!=S_MENU&&st!=S_OVER){                                              // which pins stand, as on the board over a real lane
  const int r=asc/4+1,g=r*3+2,cx=12+2*g,y=10;rect(8,4,4*g+8-g/2,4*g+6,0x0b1524,170);
  for(int k=0;k<10;++k){static const signed char c[10]={0,-1,1,-2,0,2,-3,-1,1,3},q[10]={0,1,1,2,2,2,3,3,3,3};const bool up=lane.p[k].up;const int px=cx+c[k]*g/2,py=y+r+(3-q[k])*g;for(int j=-r;j<=r;++j)for(int i=-r;i<=r;++i)if(i*i+j*j<=r*r)dot(px+i-r/2,py+j,up?0xffffff:0x3a4a58,256);}}
 if(cur==0&&(st==S_POWER||st==S_AIM||st==S_STAND)&&!easy){                 // the strength
  const int h=vh*52/100,w=asc+8,x=vw-w-16,y=(vh-h)*6/10;rect(x-4,y-4,w+8,h+8,0x0b1524,200);
  for(int j=0;j<h;++j){const int p=100-j*100/h;const unsigned c=p>92?0xd02a24:p>=60&&p<=84?0x35b56a:0xe0b040;rect(x,y+j,w,1,st==S_POWER&&p<=power?c:mix(c,0x0b1524,170)&0xffffff,256);}
  if(st==S_POWER){const int j=y+h-power*h/100;rect(x-8,j-2,w+16,4,0xffffff,256);}}
 if(st==S_OVER)panel(vw/2,vh*50/100,vw*70/100>520?520:vw*70/100,(asc+10)*(seats()+1)+asc2+30);
 tgt=0;
 UBlit q;q.x=0;q.y=view_y;q.w=vw;q.h=vh;q.stride=(unsigned)vw;q.flags=0;q.pixels=(u64)buf;sys3(SYS_BLIT,(u64)&q,0,0);
 if(vw<win_w)box(vw,view_y,win_w-vw,vh,0x0f1c28);
 if(view_y+vh<win_h-MSG_H)box(0,view_y+vh,win_w,win_h-MSG_H-view_y-vh,0x0f1c28);
 box(0,BAR_Y,win_w,BAR_H,0x17303f);box(0,BAR_Y,win_w,1,0x3a6a84);box(0,BAR_Y+BAR_H,win_w,2,0x08121a);
 if(st!=S_MENU)paint_sheet();
 {char t[72]="Best ";cat_num(t,(unsigned long)best,sizeof t);if(games){cat(t,"   Average ",sizeof t);cat_num(t,(unsigned long)(points/games),sizeof t);cat(t,"   Games ",sizeof t);cat_num(t,(unsigned long)games,sizeof t);}
  const int w=text_width(fs,1,t);if(win_w-12-w>spot[B_SOUND].x+spot[B_SOUND].w+10)text(win_w-12-w,BAR_Y+(BAR_H+asc)/2-2,fs,1,t,0xf3d283);}
 if(st==S_OVER){                                                          // the result
  const int cx=vw/2;int y=view_y+vh*50/100+14+asc2;int w=0;for(int p=1;p<seats();++p)if(sheet[p].now()>sheet[w].now())w=p;bool tie=false;for(int p=0;p<seats();++p)if(p!=w&&sheet[p].now()==sheet[w].now())tie=true;
  centre(cx,y,fs+2,1,mode==0?new_best?"Your best game ever!":"Good game!":tie?"It is a tie!":w==0?"You win!":who_of(w)==1?"Earl wins":"Rosie wins",0xf3d283);
  for(int p=0;p<seats();++p){y+=asc+10;char t[40]="";cat(t,names[who_of(p)],sizeof t);cat(t,"   ",sizeof t);cat_num(t,(unsigned long)sheet[p].now(),sizeof t);centre(cx,y,fs,1,t,0xffffff);}
  y+=asc+10;centre(cx,y,fs,0,"Space or New game bowls again",0xa9c0cf);}
 for(int i=0;i<B_COUNT;++i)button(i);
 if(spot[B_CURVE].on){text(spot[B_CURVE].x,spot[B_CURVE].y-7,fs,1,"Curve",0xffffff);}
 box(0,win_h-MSG_H,win_w,MSG_H,0x17303f);box(0,win_h-MSG_H,win_w,1,0x3a6a84);
 {UText t;t.x=10;t.y=win_h-MSG_H/2+asc/2-2;t.size=fs;t.bold=0;t.color=0xe8f2f6;t.maxw=win_w-20;copy_text(t.text,msg,sizeof t.text);sys3(SYS_TEXT,(u64)&t,0,0);}}
// ---- sound: the kernel's noise maker is a quarter of a second behind, so the whole throw is worked out beforehand, and each bang asked for in time ----
static const int BEAT=32,AHEAD=250;static unsigned char bang[480];static int roll_end=0;
static void hear(){bowl::Lane l=lane;for(auto& b:bang)b=0;roll_end=0;for(int g=0;g<480*BEAT&&!l.still();++g){l.step();if(l.rolling)roll_end=g;int h=(int)(l.hit/(U/20));if(h>100)h=100;if(h>12&&h>bang[g/BEAT])bang[g/BEAT]=(unsigned char)h;}}
static void noise_now(){
 static bool on=false;if(!sound||st!=S_ROLL){if(on){sys3(SYS_ENGINE,0,0,0);on=false;}return;}
 const int t=roll_ms+AHEAD;int n=0;for(int k=0;k<9&&t/BEAT-k>=0;++k){if(t/BEAT-k>=480)continue;const int v=bang[t/BEAT-k]*(9-k)/9;if(v>n)n=v;}
 const bool r=t<roll_end;const int loud=r?16:0,wind=n>(r?14:0)?n:r?14:0;
 sys3(SYS_ENGINE,(u64)(16*(n>20?90:42)),(u64)(n>20?loud+n/3:loud),(u64)wind);on=true;if(!r&&!n&&t>roll_end+1500){sys3(SYS_ENGINE,0,0,0);}}
// ---- the game goes on ----
static void turn_words(){
 char t[112]="";if(cur){cat(t,names[who_of(cur)],sizeof t);cat(t," steps up...",sizeof t);say(t);return;}
 say(easy?"Your turn. Left and right move you, 1 to 5 choose the curve. Space when you are ready.":"Your turn. Left and right (or drag the ball) move you, 1 to 5: curve. Space starts the arrow.");}
static void begin_ball(){                                                 // the pins stand as `mask` says; whoever is at the line gets ready
 lane.rack(mask);pins_up=0;bar_h=-1;fast=false;clock_ms=0;aim=0;swing=0;power=0;rot=0;
 if(cur){st=S_THINK;mind.begin();}else st=S_STAND;
 turn_words();}
static void new_game(int m){mode=m;for(auto& s:sheet)s=bowl::Sheet{};cur=0;mask=1023;new_best=false;shout_ms=0;cam_y=6000;begin_ball();save();}
static void to_menu(){st=S_MENU;lane.rack();shout_ms=0;pins_up=0;bar_h=-1;mask=1023;say("Who is bowling today?");}
static void throw_ball(const bowl::Throw& t){lane.roll(t);roll_ms=0;st=S_ROLL;if(sound)hear();msg[0]=0;}
static bool is_split(unsigned m){                                         // the head pin is down and the others are not all neighbours
 if(m&1||!m)return false;unsigned seen=m&(~m+1);for(int g=0;g<10;++g)for(int a=0;a<10;++a)if(seen>>a&1)for(int b=0;b<10;++b)if(m>>b&1){I ax,ay,bx,by;bowl::Lane::spot(a,ax,ay);bowl::Lane::spot(b,bx,by);if((ax-bx)*(ax-bx)+(ay-by)*(ay-by)<320*320)seen|=1u<<b;}
 return seen!=m;}
static void remark(int who,int kind){                                     // kind 0 poor, 1 fine, 2 strike or spare
 static const char* const w[2][3][4]={{{"Dadgummit!","That lane is crooked.","My thumb stuck.","Well, shoot."},{"I'll take it.","Not my best.","Getting warmer.","Just warming up."},{"Yeehaw!","Read 'em and weep!","Now we're cooking!","Told you so."}},
  {{"Oh, fiddlesticks.","Oh dear.","Well, that's bowling.","Hmm."},{"That'll do nicely.","Slow and steady.","Fair enough.","Not bad at all."},{"Oh my! Lovely!","Would you look at that!","Practice, dear.","Thank you, pins."}}};
 char t[112]="";cat(t,names[who],sizeof t);cat(t,": \"",sizeof t);cat(t,w[who-1][kind][lane.next()%4],sizeof t);cat(t,"\"",sizeof t);say(t);}
static int pending_next=0;                                                // after the sweep: 0 the same one again, 1 the next one
static void score(){                                                      // everything lies still
 bowl::Sheet& s=sheet[cur];const int f=s.frame(),b=s.ball(),was=s.standing();const int down=was-lane.count();const unsigned left=lane.mask();
 s.add(down);const bool x=was==10&&down==10&&(b==0||f==9),sp=!x&&lane.count()==0;
 int row=0;for(int i=s.n-1;i>=0&&s.r[i]==10;--i)++row;
 if(x){cry(row>=12?"PERFECT!":row==3?"TURKEY!":row==2?"DOUBLE!":"STRIKE!");if(!cur)++strikes;}else if(sp)cry("SPARE!");else if(down==0&&lane.gutter)cry("GUTTER");else if(b==0&&is_split(left))cry("SPLIT!");
 if(cur)remark(who_of(cur),x||sp?2:down>=(b?2:7)?1:0);
 else{char t[112]="";if(x)cat(t,"All ten! Nicely done.",sizeof t);else if(sp)cat(t,"You picked up the spare.",sizeof t);else{cat_num(t,(unsigned long)down,sizeof t);cat(t,down==1?" pin down":" pins down",sizeof t);if(lane.count()){cat(t,", ",sizeof t);cat_num(t,(unsigned long)lane.count(),sizeof t);cat(t," left.",sizeof t);}}say(t);}
 pending_next=s.over()||s.frame()!=f;
 // the 10th frame: new pins after a strike or a spare
 mask=s.over()||pending_next||s.standing()==10?1023:left;
 const int c=cur;if(pending_next){int n=cur;for(int k=0;k<seats();++k){n=(n+1)%seats();if(!sheet[n].over())break;}cur=n;}
 if(sheet[cur].over()){cur=c;}
 else{const State k=st;st=S_SHOW;save();st=k;}                             // saved already now: a closed window never takes a ball back
 {bool all=true;for(int p=0;p<seats();++p)all=all&&sheet[p].over();if(all){++games;const int t=sheet[0].now();points+=t;new_best=t>best;if(new_best)best=t;st=S_OVER;save();}}
 const bool end=st==S_OVER;const int next=cur;cur=c;pending_next=next;st=S_SHOW;clock_ms=end?-1:0;if(end)shout_ms=1500;}
static void sweep(int ms){                                                // the machine: the bar comes down, the standing pins go up, the bar sweeps, the pins come back
 const int was=clock_ms;clock_ms+=ms;const int t=clock_ms;bar_y=17960;
 bar_h=t<300?560-t*560/300:0;
 const bool again=pending_next==cur&&mask!=1023;
 if(again)pins_up=t<250?0:t<700?(t-250)*650/450:650;
 if(t>700){bar_y=17960+(t-700)*1500/650;if(bar_y>19460)bar_y=19460;for(auto& q:lane.p)if(q.there&&(!q.up||!again)&&q.y<(bar_y+70)*U){if(q.up){q.up=false;q.turn=0;q.ux=0;q.uy=4096;}q.y=(bar_y+70)*U;if(q.tilt<1024){q.tilt+=ms*3;if(q.tilt>1024)q.tilt=1024;}if(bar_y+70>bowl::deck_end+60)q.there=false;}}
 if(t>=1400&&was<1400){lane.rack(mask);}
 if(t>=1400){bar_y=19460-(t-1400)*1500/400;if(bar_y<17960)bar_y=17960;pins_up=t<2000?650-(t-1400)*650/600:0;bar_h=t<1800?0:(t-1800)*560/300;}
 if(t>=2100){cur=pending_next;begin_ball();}}
static void go_on(){                                                      // Space, or a click on the lane
 switch(st){
  case S_MENU:new_game(mode);break;case S_OVER:new_game(mode);break;
  case S_STAND:st=S_AIM;swing=0;aim=0;say(easy?"Left and right turn the arrow. Space throws the ball. Esc goes back.":"Space stops the arrow. Esc goes back.");break;
  case S_AIM:if(easy){throw_ball(your_throw(8200));break;}
   st=S_POWER;swing=0;power=0;say("Space throws. Green is best: too hard, and the ball goes where it likes.");break;
  case S_POWER:{bowl::Throw t=your_throw(5600+power*38);const int off=power>92?34:power>84?8:power>=60?2:6;t.angle+=lane.some(off);throw_ball(t);break;}
  case S_THINK:case S_ROLL:if(cur)fast=true;break;
  case S_SHOW:if(clock_ms>=0&&clock_ms<1500&&clock_ms>250)clock_ms=1500;break;
  default:break;}}
static void do_id(int i){
 need=true;
 switch(i){
  case B_NEW:to_menu();save();break;case B_EASY:easy=!easy;if(st==S_POWER||st==S_AIM)st=S_STAND;if(st==S_STAND)turn_words();save();break;case B_SOUND:sound=!sound;save();break;
  case B_ALONE:case B_ONE:case B_BOTH:new_game(i-B_ALONE);break;case B_GO:go_on();break;
  default:if(i>=B_CURVE&&i<B_CURVE+5)curve=i-B_CURVE-2;}}
static int at(int x,int y){for(int i=0;i<B_COUNT;++i){const Spot& s=spot[i];if(s.on&&x>=s.x&&x<s.x+s.w&&y>=s.y&&y<s.y+s.h)return i;}return -1;}
static int within(int v,int a){return v>a?a:v<-a?-a:v;}
static void tick(int ms){
 if(ms<0)ms=0;if(ms>100)ms=100;
 if(shout_ms>0){shout_ms-=ms;need=true;}
 const bool left=sys3(SYS_KEY_DOWN,0xcb,0,0)==1,right=sys3(SYS_KEY_DOWN,0xcd,0,0)==1;const int d=(right?1:0)-(left?1:0);
 int want=-4500;
 switch(st){
  case S_MENU:case S_OVER:want=cam_y;break;
  case S_STAND:if(d){stand_x=within(stand_x+d*ms*4/10,440);need=true;}break;
  case S_AIM:if(easy){if(d){aim=within(aim+d*(ms+7)/8,170);need=true;}}
   else{swing+=ms;const int p=swing%3200;aim=p<800?p*165/800:p<2400?165-(p-800)*330/1600:-165+(p-2400)*165/800;need=true;}break;
  case S_POWER:{swing+=ms;const int p=swing%2200;power=p<1100?p*100/1100:200-p*100/1100;need=true;break;}
  case S_THINK:{clock_ms+=ms;bool more=mind.think(lane,who_of(cur)-1);if(fast)for(int k=0;k<7&&more;++k)more=mind.think(lane,who_of(cur)-1);need=true;if(!more&&(clock_ms>1100||fast))throw_ball(mind.arm(lane,who_of(cur)-1));break;}
  case S_ROLL:{const int n=ms*(fast?4:1);need=true;bool done=false;for(int k=0;k<n&&!done;++k){lane.step();++roll_ms;done=lane.still();}
   rot=(int)(-(lane.by/U)*4096/679)&4095;want=(int)(lane.by/U)-4500;if(want>13100||!lane.rolling)want=13100;
   if(done){noise_now();score();want=13100;}break;}
  case S_SHOW:want=13100;if(clock_ms<0){if(shout_ms<=0){st=S_OVER;say("Good game. Space bowls another one.");need=true;}break;}
   clock_ms+=ms;if(clock_ms>=1500){st=S_SWEEP;clock_ms=0;need=true;}break;
  case S_SWEEP:want=13100;sweep(ms);need=true;break;}
 if(want!=cam_y){const int gap=want-cam_y;int s=gap*ms/(st==S_ROLL?140:170);if(!s)s=gap>0?1:-1;if(st==S_ROLL&&gap<0&&cam_y<13100)s=0;if((gap>0&&s>gap)||(gap<0&&s<gap)||bowl::mag(gap)<12)s=gap;if(s){cam_y+=s;need=true;}}
 noise_now();}
static void key(char c){
 if(c>='A'&&c<='Z')c=(char)(c+32);
 if(c=='\n'||c==' ')go_on();
 else if(c=='n')do_id(B_NEW);else if(c=='e')do_id(B_EASY);else if(c=='m')do_id(B_SOUND);
 else if(c==27&&(st==S_AIM||st==S_POWER)){st=S_STAND;turn_words();}
 else if(c>='1'&&c<='5'&&cur==0&&(st==S_STAND||st==S_AIM||st==S_POWER))curve=c-'3';
 else if(c>='1'&&c<='3'&&st==S_MENU)new_game(c-'1');
 need=true;}
extern "C" void app_event(){
 Mail* m=mail();u64 ret=0;
 if(!started){started=true;lane.seed=sys3(SYS_TICKS,0,0,0)|1;make_boards();make_wall();make_body();
  if(load()){begin_ball();cam_y=6000;say("Here is the game you left. It goes on.");}else to_menu();}
 const int mx=(int)(long)m->a,my=(int)(long)m->b;
 switch(m->type){
  case PE_PAINT:win_w=(int)m->a;win_h=(int)m->b;layout();paint();need=false;break;
  case PE_DOWN:layout();pressed=at(mx,my);lane_press=pressed<0&&my>view_y&&my<win_h-MSG_H;moved=false;press_x=mx;press_stand=stand_x;press_aim=aim;break;
  case PE_MOVE:if(lane_press){const int d=mx-press_x;if(d>4||d<-4)moved=true;
   if(moved&&st==S_STAND)stand_x=within(press_stand+d*4500/(F>0?F:1),440);else if(moved&&st==S_AIM&&easy)aim=within(press_aim+d*300/(F>0?F:1),170);}break;
  case PE_UP:{layout();const int i=at(mx,my),p=pressed;pressed=-1;if(p>=0){if(i==p)do_id(p);}else if(lane_press&&!moved&&st!=S_MENU&&st!=S_OVER)go_on();lane_press=false;need=true;break;}
  case PE_KEY:lane.seed^=sys3(SYS_TICKS,0,0,0)<<1;if(!lane.seed)lane.seed=1;key((char)m->a);break;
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
