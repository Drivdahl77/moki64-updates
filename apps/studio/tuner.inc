// Moki Studio 0.34.0: the tuner. Press G (or click Tuner at the top), play one string, and it shows
// the note, how many cents sharp or flat it is on a needle, and which guitar string that is. It
// listens to the input chosen at the top (In 1+2, In 1 or In 2); A4 can be set from 430 to 450 Hz.
// Included by studio.inc (inside namespace gui) after drums.inc.

namespace pz2=studio::pitch;
constexpr int KB_IN0=1100,KB_IN1=1101,KB_IN2=1102,KB_REF_DN=1103,KB_REF=1104,KB_REF_UP=1105,KB_BACK=1106;
pz2::Tuner st_tuner;

TuRect st_karea(const StView& v){return {v.x+6,v.lanes,v.w-12,v.status-4-v.lanes};}
TuRect st_kcontrol(const StView& v,int id){
 const TuRect a=st_karea(v);const int y=a.y+12,x=a.x+12;
 switch(id){
 case KB_IN0:return {x+60,y,70,26};
 case KB_IN1:return {x+134,y,56,26};
 case KB_IN2:return {x+194,y,56,26};
 case KB_REF_DN:return {x+300,y,26,26};
 case KB_REF:return {x+330,y,110,26};
 case KB_REF_UP:return {x+444,y,26,26};
 case KB_BACK:return {a.x+a.w-12-170,y,170,26};
 default:return {0,0,0,0};
 }
}
int st_kcontrol_at(const StView& v){for(int id=KB_IN0;id<=KB_BACK;++id)if(st_in(st_kcontrol(v,id)))return id;return -1;}

void st_tuner_open(){
 if(sts.recording)return;
 if(sts.playing)st_stop();
 sts.fxview=sts.mview=sts.tview=sts.dview=false;sts.kview=true;
 sts.kin=st_song.track[sts.track].input;if(!sts.kref)sts.kref=440;
 st_tuner.reset();sts.kcents=0;sts.kread_at=0;
 st_input_monitor();
 st_say(sts.card_ok?"Tuner: play one string and let it ring. The needle shows sharp (right) or flat (left). G goes back to the tracks.":
  "Tuner: there is no sound card, so nothing can be heard.",!sts.card_ok);
 dirty=true;
}
void st_tuner_close(){sts.kview=false;dirty=true;st_input_monitor();}
// What the card hears, while the tuner is open: the chosen input into the tuner.
void st_tuner_feed(const int16_t* s,unsigned n){
 for(unsigned i=0;i<n;++i){
  const int16_t x=sts.kin==1?s[2*i]:sts.kin==2?s[2*i+1]:studio::sat16((int32_t(s[2*i])+int32_t(s[2*i+1]))/2);
  st_tuner.feed(x);
 }
}
// About 20 readings a second.
void st_tuner_tick(){
 if(!sts.kview||!st_tuner.ready)return;
 if(st_tuner.made-sts.kread_at<600)return;
 sts.kread_at=st_tuner.made;
 const int32_t c=st_tuner.read();
 if(c!=sts.kcents){sts.kcents=c;dirty=true;}
}
// Cents measured against A4 = 440, as against the A4 chosen.
int32_t st_kref_cents(){return int32_t(int64_t(studio::mfx::log2q16(uint64_t(sts.kref?sts.kref:440)<<8)-studio::mfx::log2q16(uint64_t(440)<<8))*1200/65536);}
void st_kpress(int id){
 switch(id){
 case KB_IN0:case KB_IN1:case KB_IN2:{sts.kin=id-KB_IN0;st_tuner.reset();sts.kcents=0;
  static const char* m[3]={"Listening to In 1 and In 2 together.","Listening to In 1 only.","Listening to In 2 only."};st_say(m[sts.kin]);break;}
 case KB_REF_DN:if(sts.kref>430)--sts.kref;break;
 case KB_REF_UP:if(sts.kref<450)++sts.kref;break;
 case KB_REF:sts.kref=440;break;
 case KB_BACK:st_tuner_close();return;
 default:return;
 }
 if(id>=KB_REF_DN&&id<=KB_REF_UP){char m[80]="Tuning to A4 = ";studio::cat_num(m,sizeof m,sts.kref);studio::cat(m,sizeof m," Hz.");st_say(m);}
 dirty=true;
}
bool st_kclick(const StView& v){const int c=st_kcontrol_at(v);if(c>=0)st_kpress(c);return true;}
bool st_kwheel(const StView& v,int ticks){const int c=st_kcontrol_at(v);if(c>=KB_REF_DN&&c<=KB_REF_UP){st_kpress(ticks>0?KB_REF_UP:KB_REF_DN);return true;}return c>=0;}
bool st_kkey(char c){
 switch(c){
 case 27:case 'g':case 'G':st_tuner_close();return true;
 case ' ':return true;                          // no playing while tuning
 default:return false;
 }
}

// tenths of a Hz for a pitch in cents (6900 = 440 Hz)
int64_t st_hz10(int32_t cents){
 int32_t x=int32_t(int64_t(cents-6900)*65536/1200);int64_t g=int64_t(1)<<30;
 while(x>65536){g<<=1;x-=65536;}
 while(x<-65536){g>>=1;x+=65536;}
 g=int64_t((studio::mfx::i128(g)*studio::mfx::pow2q16(x))>>30);
 return (4400*g+(int64_t(1)<<29))>>30;
}
void paint_tuner(const StView& v){
 const TuRect a=st_karea(v);
 tu_clip_box(a.x,a.y,a.w,a.h,0x141d23);
 // the row at the top
 {const TuRect i0=st_kcontrol(v,KB_IN0);tu_text(a.x+12,i0.y+17,st_small,"Listen to",0x9fb1bd,56);
  static const char* names[3]={"In 1+2","In 1","In 2"};
  for(int i=0;i<3;++i){const TuRect r=st_kcontrol(v,KB_IN0+i);st_face(r,sts.kin==i?0x3d718a:0x354452,st_in(r));st_text_mid(r,names[i],0xffffff);}
  const TuRect d=st_kcontrol(v,KB_REF_DN),u=st_kcontrol(v,KB_REF_UP),r=st_kcontrol(v,KB_REF);
  st_face(d,0x354452,st_in(d));st_text_mid(d,"-",0xffffff);st_face(u,0x354452,st_in(u));st_text_mid(u,"+",0xffffff);
  char t[24]="A4 = ";studio::cat_num(t,sizeof t,sts.kref?sts.kref:440);studio::cat(t,sizeof t," Hz");
  tu_clip_box(r.x,r.y,r.w,r.h,0x0c1418);st_text_mid(r,t,0xe9eef2);
  const TuRect b=st_kcontrol(v,KB_BACK);st_face(b,0x3d718a,st_in(b));st_text_mid(b,"Back to tracks (G)",0xffffff);}
 // the input level
 {static uint16_t shown=0;uint16_t fresh=st_song.meter_in[sts.kin<3?sts.kin:0];const uint16_t lv=st_hold(shown,fresh);
  st_meter({a.x+12,a.y+46,a.w-24,4},lv);}
 const int cx=a.x+a.w/2;int y=a.y+a.h*30/100;if(y<a.y+110)y=a.y+110;
 if(!sts.card_ok){tu_text(a.x+40,y,st_bold,"There is no sound card, so the tuner cannot hear anything.",0xffb4a8,a.w-80);return;}
 if(sts.playing){tu_text(a.x+40,y,st_bold,"Stop playing to tune.",0x9fb1bd,a.w-80);return;}
 const int32_t c=sts.kcents?sts.kcents-st_kref_cents():0;
 const tuey::Style huge=tuey::with_size(tuey::default_style|tuey::st_bold,7);
 // the needle's scale: -50 .. +50 cents
 const int sw=a.w-120<640?a.w-120:640,sx=cx-sw/2,sy=y+70;
 if(c){
  const int note=(c+50)/100;const int off=c-note*100;
  static const char* names[12]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
  char n[8]="";studio::cat(n,sizeof n,names[((note%12)+12)%12]);
  const uint32_t ink=off>=-3&&off<=3?0x66e08a:off>=-15&&off<=15?0xffd54f:0xff8a80;
  tu_text(cx-tu_text_width(huge,n)/2,y+20,huge,n,ink);
  char oct[8]="";studio::cat_num(oct,sizeof oct,note/12-1);tu_text(cx+tu_text_width(huge,n)/2+4,y+20,st_bold,oct,0x9fb1bd);
  // the needle
  const int nx=sx+sw/2+off*(sw/2)/50;
  tu_clip_box(nx-2,sy-6,5,40,ink);
  // what it says
  char m[96]="";
  if(off>=-3&&off<=3)studio::cat(m,sizeof m,"In tune");
  else{studio::cat_num(m,sizeof m,off<0?-off:off);studio::cat(m,sizeof m,off<0?" cents flat: tighten":" cents sharp: loosen");}
  tu_text(cx-tu_text_width(st_bold,m)/2,sy+62,st_bold,m,ink,a.w-40);
  // the frequency, and which guitar string (standard tuning) is nearest
  const int64_t hz10=st_hz10(sts.kcents);
  char f[64]="";studio::cat_num(f,sizeof f,hz10/10);studio::cat(f,sizeof f,".");studio::cat_num(f,sizeof f,hz10%10);studio::cat(f,sizeof f," Hz");
  static const int str[6]={4000,4500,5000,5500,5900,6400};static const char* sn[6]={"6th string (low E)","5th string (A)","4th string (D)","3rd string (G)","2nd string (B)","1st string (high E)"};
  for(int i=0;i<6;++i)if(note*100==str[i]){studio::cat(f,sizeof f,"  -  ");studio::cat(f,sizeof f,sn[i]);}
  tu_text(cx-tu_text_width(st_small,f)/2,sy+82,st_small,f,0x9fb1bd,a.w-40);
 }else{
  tu_text(cx-tu_text_width(huge,"-")/2,y+20,huge,"-",0x5d7280);
  const char* m="Play one string and let it ring.";
  tu_text(cx-tu_text_width(st_bold,m)/2,sy+62,st_bold,m,0x9fb1bd,a.w-40);
 }
 // the scale, drawn over the needle's track
 tu_clip_box(sx,sy+14,sw,2,0x5d7280);
 for(int k=-50;k<=50;k+=10){const int x=sx+sw/2+k*(sw/2)/50;tu_clip_box(x,sy+(k==0?2:8),k==0?2:1,k==0?26:14,k==0?0x66e08a:0x7f9aa8);
  if(k==-50||k==50||k==0){char t[8]="";if(k>0)studio::cat(t,sizeof t,"+");studio::cat_num(t,sizeof t,k);tu_text(x-tu_text_width(st_small,t)/2,sy+44,st_small,t,0x7f9aa8);}}
 tu_clip_box(sx+sw/2-(sw/2)*3/50,sy+12,(sw/2)*6/50+1,6,0x2e6b4f);
 tu_text(sx,sy-10,st_small,"flat",0x7f9aa8,60);tu_text(sx+sw-tu_text_width(st_small,"sharp"),sy-10,st_small,"sharp",0x7f9aa8);
}
