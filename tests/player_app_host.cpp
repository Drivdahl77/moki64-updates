// Host test of the Player program: the window is drawn into a picture, the folder list and the sound are faked.
#define HOST_SHIM 1
#include "../apps/user/player_app.cpp"
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
Mail host_mail;char host_path[1024];
static std::vector<unsigned> pic;static int PW=760,PH=560;
static int s_state=0,s_vol=100,s_sec=0;static bool s_fin=false,s_brk=false,s_held=false;static std::string s_path;static int s_out=0;static int plays=0;static u64 s_eq=~0ull,s_meters=0;static std::string eq_file,eq_file_path;static bool no_file=true;static bool refuse=false;
struct Fs{const char* folder;const char* name;int dir;u64 size;};
static const Fs files[]={{"C:\\MUSIC","Rock",1,0},{"C:\\MUSIC","b song.wav",0,3500000},{"C:\\MUSIC","a song.wav",0,5200000},{"C:\\MUSIC","notes.txt",0,10},{"C:\\MUSIC","c song.WAV",0,4000000},{"C:\\MUSIC\\Rock","deep.wav",0,2100000}};
static std::string upper(std::string s){for(auto& c:s)if(c>='a'&&c<='z')c=char(c-32);return s;}
static unsigned clip_x,clip_y,clip_w,clip_h;
u64 sys5(u64 n,u64 a,u64 b,u64 c,u64 d,u64 e){
 switch(n){
  case SYS_LOG:return 0;
  case SYS_BOX:{int x=(int)a,y=(int)b,w=(int)c,h=(int)d;for(int j=y;j<y+h;++j)for(int i=x;i<x+w;++i){if(i<(int)clip_x||j<(int)clip_y||i>=(int)(clip_x+clip_w)||j>=(int)(clip_y+clip_h))continue;if(i>=0&&j>=0&&i<PW&&j<PH)pic[size_t(j)*size_t(PW)+size_t(i)]=(unsigned)e&0xffffff;}return 0;}
  case SYS_TEXT:{UText* t=(UText*)a;return (u64)(strlen(t->text)*6);}
  case SYS_TEXTW:{UText* t=(UText*)a;return (u64)(strlen(t->text)*6);}
  case SYS_METRICS:return (14ull<<16)|4;
  case SYS_SET_CLIP:clip_x=(unsigned)a;clip_y=(unsigned)b;clip_w=(unsigned)c;clip_h=(unsigned)d;return 0;
  case SYS_MUSIC_ROOT:strcpy((char*)a,"C:\\USERS\\JOE\\MUSIC");return 19;
  case 21:{std::string p=upper((const char*)a);Entry* o=(Entry*)b;u64 k=0;
   if(p=="Z:\\")return ~0ull;
   if(p=="C:\\USERS\\JOE\\MUSIC")p="C:\\MUSIC";
   if(p!="C:\\MUSIC"&&p!="C:\\MUSIC\\ROCK")return ~0ull;
   for(auto& f:files){if(upper(f.folder)!=p)continue;memset(&o[k],0,sizeof o[k]);strcpy(o[k].name,f.name);o[k].dir=f.dir;o[k].size=f.size;++k;}return k;}
  case 28:strcpy((char*)a,"WHY");return 3;
  case SYS_SND_PLAY:if(refuse)return ~0ull;s_path=(const char*)a;s_out=(int)b;s_state=1;s_held=true;s_sec=0;++plays;return 0;
  case SYS_SND_CTL:if(a==0){s_state=0;s_held=false;}else if(a==1)s_state=2;else if(a==2)s_state=1;else if(a==3)s_vol=(int)b;return 0;
  case SYS_SND_STATUS:{u64 v=u64(s_state&3)|(s_held?4:0)|(s_fin?8:0)|(s_brk?16:0)|(u64(s_vol)<<8)|(u64(s_sec)<<16)|(200ull<<36)|(100ull<<56);s_fin=false;s_brk=false;return v;}
  case SYS_EQ_SET:s_eq=a;return 0;
  case SYS_EQ_METERS:return s_meters;
  case SYS_FS_READ:eq_file_path=(const char*)a;if(no_file)return ~1ull;if(eq_file.size()>c)return ~2ull;memcpy((void*)b,eq_file.data(),eq_file.size());return eq_file.size();
  case SYS_FS_WRITE:eq_file_path=(const char*)a;eq_file.assign((const char*)b,(size_t)c);no_file=false;return 0;
  case SYS_SND_FORMAT:return 2|(44100ull<<8)|(16ull<<40);
 }
 return ~0ull;
}
static void ev(u64 t,u64 a=0,u64 b=0,u64 c=0){host_mail.type=t;host_mail.a=a;host_mail.b=b;host_mail.c=c;host_mail.ret=0;app_event();}
static void shot(const char* name){FILE* f=fopen(name,"wb");fprintf(f,"P6\n%d %d\n255\n",PW,PH);for(unsigned p:pic){fputc(int(p>>16)&255,f);fputc(int(p>>8)&255,f);fputc(int(p)&255,f);}fclose(f);}
static void paint_win(){pic.assign(size_t(PW)*size_t(PH),0x1b242c);clip_x=1;clip_y=31;clip_w=(unsigned)PW-2;clip_h=(unsigned)PH-32;ev(PE_PAINT,u64(PW),u64(PH));}
static int fails=0;
#define CHECK(x) do{if(!(x)){std::printf("FAIL line %d: %s\n",__LINE__,#x);++fails;}}while(0)
static void click_row(int k,int clicks){const View v=view();ev(PE_CLICK,u64(v.lx+40),u64(v.ly+(k-top)*pl_row+10),u64(clicks));}
int main(){
 paint_win();
 CHECK(n==4);                                               // Rock folder, a, b, c (notes.txt left out)
 CHECK(items[0].dir&&same(items[0].name,"Rock"));
 CHECK(same(items[1].name,"a song.wav")&&same(items[2].name,"b song.wav")&&same(items[3].name,"c song.WAV"));
 CHECK(same(folder,"C:\\USERS\\JOE\\MUSIC"));
 shot("/tmp/pl/p0.ppm");
 click_row(2,1);CHECK(sel==2);
 click_row(2,2);paint_win();                                // double click plays b song
 CHECK(s_state==1&&s_path=="C:\\USERS\\JOE\\MUSIC\\b song.wav"&&qn==3&&qat==1);
 CHECK(same(playing,"b song.wav"));
 shot("/tmp/pl/p1.ppm");
 ev(PE_KEY,' ');CHECK(s_state==2);ev(PE_KEY,' ');CHECK(s_state==1);
 s_fin=true;ev(PE_TICK);CHECK(qat==2&&s_path.find("c song.WAV")!=std::string::npos);   // song ended: the next one starts
 s_fin=true;ev(PE_TICK);CHECK(qat==-1&&s_state==1);          // last song ended: the kernel still says playing in this fake, the program forgets the queue
 s_state=0;s_held=false;
 ev(PE_KEY,'n');CHECK(s_state==0);
 s_brk=true;ev(PE_TICK);CHECK(strstr(note,"stopped answering"));
 // a paint between two ticks must not lose the "finished" flag
 click_row(1,1);click_row(1,2);CHECK(qat==0);s_fin=true;paint_win();ev(PE_TICK);CHECK(qat==1);
 // folder navigation
 click_row(0,1);ev(PE_KEY,'\n');CHECK(same(folder,"C:\\USERS\\JOE\\MUSIC\\Rock")||n==0);
 ev(PE_KEY,8);
 select_tab(2);paint_win();CHECK(strstr(note,"Z: is not connected"));
 shot("/tmp/pl/p2.ppm");
 select_tab(0);
 // volume
 const View v=view();const Rect r=vol_rect(v);ev(PE_CLICK,u64(r.x+r.w/2),u64(r.y+8),1);CHECK(s_vol>=45&&s_vol<=55);
 ev(PE_KEY,'+');CHECK(s_vol>=55);
 // sound output button
 s_state=1;s_held=true;qat=0;ev(PE_CLICK,u64(out_rect(v).x+5),u64(out_rect(v).y+5),1);CHECK(output==1&&s_out==1);
 // open a song from Files
 strcpy(host_path,"C:\\MUSIC\\c song.WAV");ev(PE_OPEN);CHECK(same(folder,"C:\\MUSIC")&&same(playing,"c song.WAV"));
 strcpy(host_path,"B:\\x.wav");ev(PE_OPEN);CHECK(is_b());                      // since 0.84.2 songs on B: play too
 refuse=true;strcpy(host_path,"C:\\MUSIC\\a song.wav");ev(PE_OPEN);CHECK(same(note,"WHY"));refuse=false;
 // the equalizer
 auto gain=[](int b){return int((signed char)(unsigned char)(s_eq>>(8*b)));};auto at=[](const Rect& r,int clicks=1){ev(PE_CLICK,u64(r.x+r.w/2),u64(r.y+r.h/2),u64(clicks));};
 {CHECK(s_eq==1ull<<48&&eq_n==2&&same(eqs[1].name,"Beats Pill")&&eq_file_path=="C:\\USERS\\JOE\\PLAYEREQ.TXT"&&no_file);   // the first time: on, flat, and no file is made
 const int list=view().lh;at(eq_rect(view()));CHECK(eq_open&&view().lh<list&&view().lh>=2*pl_row);paint_win();shot("/tmp/pl/eq.ppm");
 at(eq_chip(view(),1));CHECK(eq_use==1&&gain(0)==-4&&gain(1)==-2&&gain(2)==0&&eq_file.find("USE 2")!=std::string::npos);
 const View e=view();ev(PE_CLICK,u64(eq_track(e,3).x+9),u64(eq_y(e,6)),1);CHECK(gain(3)==6&&eq_drag==3);
 for(int g=-12;g<=12;++g){ev(PE_DRAG,u64(5),u64(eq_y(e,g)));CHECK(gain(3)==g);}                       // the pointer may leave the slider sideways
 ev(PE_DRAG,u64(5),u64(int64_t(-400)));CHECK(gain(3)==12);ev(PE_DRAG,u64(5),9999);CHECK(gain(3)==-12);CHECK(eq_file.find("-12")==std::string::npos);ev(PE_RELEASE);CHECK(eq_drag<0&&eq_file.find("SET -4 -2 0 -12 0 0 Beats Pill")!=std::string::npos);
 ev(PE_DRAG,u64(5),u64(eq_y(e,3)));CHECK(gain(3)==-12);                                              // nothing is held any more
 const int was=sel;ev(PE_KEY,1);CHECK(gain(3)==-11&&sel==was);ev(PE_KEY,4);ev(PE_KEY,2);CHECK(gain(4)==-1&&sel==was);
 ev(PE_CLICK,u64(eq_track(e,3).x+9),u64(eq_y(e,6)),2);CHECK(gain(3)==0);ev(PE_RELEASE);
 ev(PE_HOVER,u64(eq_track(e,5).x+9),u64(eq_y(e,0)));ev(PE_WHEEL,2);CHECK(gain(5)==2);ev(PE_HOVER,~0ull,~0ull);ev(PE_TICK);CHECK(eq_file.find("SET -4 -2 0 0 -1 2 Beats Pill")!=std::string::npos);
 at(eq_side(e,0));CHECK(!(s_eq>>48)&&eq_file.find("OFF")!=std::string::npos);ev(PE_KEY,'e');CHECK(s_eq>>48);
 // names: letters typed do not play songs or change the volume
 const int st=s_state,vol=s_vol;at(eq_chip(e,2));CHECK(eq_naming==1);for(char ch:std::string("Shop pens +-!! too long"))ev(PE_KEY,u64(ch));paint_win();CHECK(s_state==st&&s_vol==vol&&slen(eq_typed)==15);ev(PE_KEY,8);ev(PE_KEY,'\n');
 CHECK(eq_n==3&&eq_use==2&&same(eqs[2].name,"Shop pens +-!!")&&gain(5)==2);
 at(eq_side(e,2));ev(PE_KEY,27);CHECK(same(eqs[2].name,"Shop pens +-!!")&&!eq_naming);
 at(eq_side(e,2));for(int i=0;i<20;++i)ev(PE_KEY,8);ev(PE_KEY,'\n');CHECK(same(eqs[2].name,"Shop pens +-!!"));      // an empty name changes nothing
 at(eq_chip(e,3));ev(PE_KEY,'A');at(eq_chip(e,0));CHECK(eq_n==4&&same(eqs[3].name,"A")&&eq_use==0);at(eq_chip(e,4));ev(PE_KEY,'B');ev(PE_KEY,'\n');CHECK(eq_n==5);paint_win();
 at(eq_side(e,1));for(int b=0;b<6;++b)CHECK(gain(b)==0);
 // read back as it was written
 const std::string kept=eq_file;EqSet was_set[eq_max];memcpy(was_set,eqs,sizeof eqs);const int un=eq_use;eq_load();CHECK(eq_n==5&&eq_use==un&&[&]{for(int i=0;i<5;++i)if(!same(was_set[i].name,eqs[i].name)||memcmp(was_set[i].db,eqs[i].db,6))return false;return true;}()&&eq_on);eq_unsaved=true;eq_save();CHECK(eq_file==kept);
 for(int i=0;i<9;++i)at(eq_side(e,3));CHECK(eq_n==1);
 // damaged files: the program goes on with something sensible
 for(const char* bad:{"","SET","SET 1 2 3","SET 1 2 3 4 5 6","SET 99999999999 -99 0 0 0 0 Loud\nUSE 7\nSET 1 1 1 1 1 1 a\nSET 1 1 1 1 1 1 b\nSET 1 1 1 1 1 1 c\nSET 1 1 1 1 1 1 d\nSET 1 1 1 1 1 1 e","\xff\xfe\x01USE -4\nON"}){
  eq_file=bad;eq_load();CHECK(eq_n>=1&&eq_n<=eq_max&&eq_use>=0&&eq_use<eq_n);for(int i=0;i<eq_n;++i)for(int b=0;b<6;++b)CHECK(eqs[i].db[b]>=-12&&eqs[i].db[b]<=12);paint_win();}
 eq_file.assign(4096,'S');eq_load();CHECK(eq_n==2);
 // the meters ask for quicker looks while the equalizer is open, and closing the window saves
 s_meters=0x000000000084ull;ev(PE_TICK);CHECK((host_mail.ret&3)==3&&eq_level[0]==132&&eq_level[1]==0);s_meters=0;ev(PE_TICK);CHECK(eq_level[0]==127);paint_win();
 eq_unsaved=true;ev(PE_TICK,1);CHECK(!eq_unsaved);
 {const View q=view();for(int x=0;x<PW;x+=7)for(int y=31;y<PH;y+=5)ev(PE_HOVER,u64(x),u64(y));(void)q;}
 PW=520;PH=420;paint_win();CHECK(view().ey>=view().ly);shot("/tmp/pl/eqs.ppm");PW=300;PH=200;paint_win();PW=1400;PH=900;paint_win();PW=760;PH=560;paint_win();at(eq_rect(view()));CHECK(!eq_open&&view().lh==list);ev(PE_TICK);CHECK(!(host_mail.ret&2));}
 // hover answers
 ev(PE_HOVER,u64(v.x+5),u64(v.tabs_y+5));CHECK(host_mail.ret==1&&hover==300);
 ev(PE_HOVER,u64(v.x+6),u64(v.tabs_y+6));CHECK(host_mail.ret==0);
 // a tiny window must not crash
 PW=300;PH=200;paint_win();PW=1400;PH=900;paint_win();PW=760;PH=560;
 // wheel and keys on an empty list
 n=0;ev(PE_WHEEL,(u64)-3);ev(PE_KEY,1);ev(PE_KEY,2);ev(PE_KEY,5);ev(PE_KEY,6);ev(PE_KEY,'\n');
 std::printf(fails?"player: %d FAILED\n":"player: all passed\n",fails);return fails?1:0;
}
