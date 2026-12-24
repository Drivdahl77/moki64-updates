// Moki Studio 0.34.0: the drum machine's page. Press D (or click Drums at the top): turn the drums
// on, pick a style, and they play with the song - on playback, while you record, and in Mix down.
// The grid shows the style's beat, fill and ending, a bar each, 16 steps (sixteenth notes): click a
// step for a hit, again for an accent, again for a soft hit, again for nothing. Which bars play, a
// fill every 2, 4 or 8 bars, an ending on the last bar, the volume, the swing and a human feel are
// on the left. Click a drum's name to hear it; right-click it to use your own WAV sound instead.
// Included by studio.inc (inside namespace gui) after autotune.inc.

namespace dr=studio::drums;
constexpr int DB_ON=1000,DB_PREV=1001,DB_STYLE=1002,DB_NEXT=1003,DB_BEAT=1004,DB_FILL=1005,DB_END=1006,DS_LEVEL=1007,DS_SWING=1008,
 DB_HUMAN=1009,DB_ENDING=1010,DB_F0=1011,DB_F2=1012,DB_F4=1013,DB_F8=1014,DB_FROM_DN=1015,DB_FROM=1016,DB_FROM_UP=1017,DB_TO_DN=1018,
 DB_TO=1019,DB_TO_UP=1020,DB_RESET=1021,DB_BACK=1022,DB_LAST=1022;
constexpr int st_dnames=96;                   // the drum names, left of the grid

struct StDGeo{TuRect side,grid;int cell_w,row_h,top;};
StDGeo st_dgeo(const StView& v){
 StDGeo g{};
 g.side={v.x+6,v.lanes,v.tl.x-v.x-10,v.status-4-v.lanes};
 g.grid={v.tl.x,v.lanes,v.tl.w,v.status-4-v.lanes};
 g.cell_w=(g.grid.w-st_dnames-16-12)/dr::steps;if(g.cell_w<8)g.cell_w=8;
 g.row_h=(g.grid.h-28-44)/dr::voices;if(g.row_h>34)g.row_h=34;if(g.row_h<12)g.row_h=12;
 g.top=g.grid.y+28;
 return g;
}
TuRect st_dcontrol(const StDGeo& g,int id){
 const TuRect s=g.side;const int x=s.x+8,w=s.w-16;const bool c=s.h<350;   // a short window: closer together
 static const int yn[10]={8,42,74,124,168,192,224,256,288,318},yc[10]={6,36,64,104,140,162,190,218,246,274};
 const int* y=c?yc:yn;
 const int t3=(w-8)/3,f4=(w-84)/4;
 switch(id){
 case DB_ON:return {x,s.y+y[0],w,28};
 case DB_PREV:return {x,s.y+y[1],26,26};
 case DB_STYLE:return {x+30,s.y+y[1],w-60,26};
 case DB_NEXT:return {x+w-26,s.y+y[1],26,26};
 case DB_BEAT:return {x,s.y+y[2],t3,24};
 case DB_FILL:return {x+t3+4,s.y+y[2],t3,24};
 case DB_END:return {x+2*(t3+4),s.y+y[2],w-2*(t3+4),24};
 case DS_LEVEL:return {x,s.y+y[3],w,18};
 case DS_SWING:return {x,s.y+y[4],w,18};
 case DB_HUMAN:return {x,s.y+y[5],(w-4)/2,24};
 case DB_ENDING:return {x+(w-4)/2+4,s.y+y[5],w-(w-4)/2-4,24};
 case DB_F0:case DB_F2:case DB_F4:case DB_F8:return {x+84+(id-DB_F0)*(f4+0),s.y+y[6],f4-4,24};
 case DB_FROM_DN:return {x+36,s.y+y[7],22,24};
 case DB_FROM:return {x+60,s.y+y[7],36,24};
 case DB_FROM_UP:return {x+98,s.y+y[7],22,24};
 case DB_TO_DN:return {x+w-110,s.y+y[7],22,24};
 case DB_TO:return {x+w-86,s.y+y[7],62,24};
 case DB_TO_UP:return {x+w-22,s.y+y[7],22,24};
 case DB_RESET:return {x,s.y+y[8],w,26};
 case DB_BACK:return {x,s.y+y[9],w,26};
 default:return {0,0,0,0};
 }
}
int st_dcontrol_at(const StView& v){const StDGeo g=st_dgeo(v);for(int id=DB_ON;id<=DB_LAST;++id)if(st_in(st_dcontrol(g,id)))return id;return -1;}
TuRect st_dcell(const StDGeo& g,int voice,int step){
 const int x=g.grid.x+st_dnames+8+step*g.cell_w+(step/4)*4;
 return {x,g.top+voice*g.row_h,g.cell_w-3,g.row_h-3};
}
TuRect st_dname(const StDGeo& g,int voice){return {g.grid.x+8,g.top+voice*g.row_h,st_dnames-8,g.row_h-3};}
bool st_dcell_at(const StView& v,int& voice,int& step){
 const StDGeo g=st_dgeo(v);
 for(int q=0;q<dr::voices;++q)for(int s=0;s<dr::steps;++s){const TuRect r=st_dcell(g,q,s);if(hit(r.x,r.y,r.w+3,r.h+3)){voice=q;step=s;return true;}}
 return false;
}
int st_dname_at(const StView& v){const StDGeo g=st_dgeo(v);for(int q=0;q<dr::voices;++q)if(st_in(st_dname(g,q)))return q;return -1;}

// ---- what the drums do ------------------------------------------------------------------------------------
void st_drums_open(){if(sts.recording)return;sts.fxview=sts.mview=sts.tview=sts.kview=false;sts.dview=true;dirty=true;
 st_say(st_song.drum.on?"Drums: pick a style, change the grid, and choose which bars they play. D goes back to the tracks.":
  "Drums: click Drums are off to turn them on, then press Space to hear them with the song. D goes back to the tracks.");}
void st_drums_close(){sts.dview=false;dirty=true;}
void st_drums_changed(){st_song.settings_dirty=true;dirty=true;}
// "Bars 1 to 16: the beat, a fill every 4th bar, an ending on bar 16." for the status line and under the grid
void st_drums_plan(char* m,unsigned cap){
 const auto& d=st_song.drum;m[0]=0;
 if(!d.on){studio::cat(m,cap,"The drums are off");if(d.kit==1)studio::cat(m,cap," [Big Rusty]");else if(d.kit==2)studio::cat(m,cap," [DRS kit]");studio::cat(m,cap,".");return;}
 studio::cat(m,cap,studio::drums::style_at(d.style).name);studio::cat(m,cap,d.same_as_style()?"":" (changed)");
 if(d.kit==1)studio::cat(m,cap," [Big Rusty]");else if(d.kit==2)studio::cat(m,cap," [DRS kit]");
 studio::cat(m,cap,": from bar ");studio::cat_num(m,cap,d.first);
 if(d.last){studio::cat(m,cap," to bar ");studio::cat_num(m,cap,d.last);}else studio::cat(m,cap," for as long as the song plays");
 if(d.fill_every){studio::cat(m,cap,", a fill every ");studio::cat_num(m,cap,d.fill_every);studio::cat(m,cap," bars");}
 if(d.last&&d.ending)studio::cat(m,cap,", an ending on the last bar");
 studio::cat(m,cap,".");
}
void st_drum_say_on(){char m[220];st_drums_plan(m,sizeof m);if(st_song.drum.on)studio::cat(m,sizeof m," Space plays them with the song.");st_say(m);}
// The song's length in whole bars (at least 4).
int st_song_bars(){const uint32_t bar=st_song.bar_frames();uint32_t n=0;for(const auto& k:st_song.track)if(k.length>n)n=k.length;const int b=int((n+bar-1)/bar);return b<4?4:b;}

// Hearing one drum on its own (while stopped).
void st_hear_fill(int16_t* s,unsigned n){
 const uint32_t len=st_song.kit.sample_length(sts.hear_v,1);
 const int64_t g=studio::fader_gain[studio::clamp(st_song.drum.level,0,studio::fader_top)];
 for(unsigned i=0;i<n;++i){
  int16_t sl=0,sr=0;if(sts.hear_pos<len)st_song.kit.sample_at(sts.hear_v,1,sts.hear_pos,sl,sr);
  const int64_t gain=int64_t(dr::voice_gain[sts.hear_v])*g>>16;
  s[2*i]=studio::sat16(int64_t(sl)*gain>>15);s[2*i+1]=studio::sat16(int64_t(sr)*gain>>15);
  ++sts.hear_pos;
 }
}
void st_hear_drum(int v){
 if(!sts.card_ok||sts.playing)return;
 st_card.stop_in();st_card.stop();
 sts.hear_v=v;sts.hear_pos=0;sts.hearing=true;
 st_card.start_out([](int16_t* s,unsigned n){st_hear_fill(s,n);});
}
void st_hear_tick(){
 if(!sts.hearing)return;
 const uint32_t len=st_song.kit.sample_length(sts.hear_v,1);
 if(sts.playing||!st_card.pump_out([](int16_t* s,unsigned n){st_hear_fill(s,n);})||sts.hear_pos>len+9600){
  if(!sts.playing)st_card.stop();sts.hearing=false;
 }
}

// Shared acoustic drum banks. Put the extracted folders in B:\DRUMKITS on the exchange drive
// (Windows host: Documents\Moki Studio\DRUMKITS). Each source WAV is read twice so its stereo
// image is retained; the engine stores 16-bit stereo pages and keeps the full cymbal decay.
bool st_drum_bank_load(int id){
 if(id==0){st_song.kit.clear_bank();for(auto& n:st_song.kit.own_n)n=0;st_song.drum.kit=0;st_drums_changed();st_say("The synthesized built-in drum kit is selected.");return true;}
 if(id<1||id>2)return false;
 static const char* const files[2][3][dr::voices]={
  {
   {"Kicks\\Big Rusty - Kick (soft).wav","Snares\\Big Rusty - Snare (soft).wav","Hats\\Big Rusty - Closed Hat (soft).wav","Hats\\Big Rusty - Open Hat (soft).wav","Toms\\Big Rusty - Tom 14 (soft).wav","Toms\\Big Rusty - Floor Tom 22 (soft).wav","Cymbals\\Big Rusty - Crash (soft).wav","Cymbals\\Big Rusty - Ride (soft).wav"},
   {"Kicks\\Big Rusty - Kick (medium).wav","Snares\\Big Rusty - Snare (medium).wav","Hats\\Big Rusty - Closed Hat (medium).wav","Hats\\Big Rusty - Open Hat (medium).wav","Toms\\Big Rusty - Tom 14 (medium).wav","Toms\\Big Rusty - Floor Tom 22 (medium).wav","Cymbals\\Big Rusty - Crash (medium).wav","Cymbals\\Big Rusty - Ride (medium).wav"},
   {"Kicks\\Big Rusty - Kick (hard).wav","Snares\\Big Rusty - Snare (hard).wav","Hats\\Big Rusty - Closed Hat (hard).wav","Hats\\Big Rusty - Open Hat (hard).wav","Toms\\Big Rusty - Tom 14 (hard).wav","Toms\\Big Rusty - Floor Tom 22 (hard).wav","Cymbals\\Big Rusty - Crash (hard).wav","Cymbals\\Big Rusty - Ride (hard).wav"}
  },
  {
   {"Kicks\\DRS Kit - Kick (soft).wav","Snares\\DRS Kit - Snare (soft).wav","Hats\\DRS Kit - Closed Hat (soft).wav","Hats\\DRS Kit - Open Hat (soft).wav","Toms\\DRS Kit - Rack Tom (soft).wav","Toms\\DRS Kit - Floor Tom 1 (soft).wav","Cymbals\\DRS Kit - Crash Left (soft).wav","Cymbals\\DRS Kit - Ride (soft).wav"},
   {"Kicks\\DRS Kit - Kick (medium).wav","Snares\\DRS Kit - Snare (medium).wav","Hats\\DRS Kit - Closed Hat (medium).wav","Hats\\DRS Kit - Open Hat (medium).wav","Toms\\DRS Kit - Rack Tom (medium).wav","Toms\\DRS Kit - Floor Tom 1 (medium).wav","Cymbals\\DRS Kit - Crash Left (medium).wav","Cymbals\\DRS Kit - Ride (medium).wav"},
   {"Kicks\\DRS Kit - Kick (hard).wav","Snares\\DRS Kit - Snare (hard).wav","Hats\\DRS Kit - Closed Hat (hard).wav","Hats\\DRS Kit - Open Hat (hard).wav","Toms\\DRS Kit - Rack Tom (hard).wav","Toms\\DRS Kit - Floor Tom 1 (hard).wav","Cymbals\\DRS Kit - Crash Left (hard).wav","Cymbals\\DRS Kit - Ride (hard).wav"}
  }
 };
 const char* root=id==1?"B:\\DRUMKITS\\BIGRUSTY\\":"B:\\DRUMKITS\\DRSKIT\\";
 const char* title=id==1?"Big Rusty":"DRS Kit";
 st_busy(id==1?"Loading Big Rusty acoustic drums...":"Loading DRS acoustic drums...");
 auto& kit=st_song.kit;kit.clear_bank();
 for(int layer=0;layer<3;++layer)for(int v=0;v<dr::voices;++v){
  char path[220];studio::copy(path,root,sizeof path);studio::cat(path,sizeof path,files[id-1][layer][v]);
  auto& sample=kit.bank[v][layer];uint32_t expected=0;
  for(int channel=0;channel<2;++channel){
   studio::WavReader r;r.pick=channel;uint32_t frame=0;bool failed=false;
   const char* e=st_read(path,[&](const uint8_t* bytes,unsigned count){
    const bool ok=r.feed(bytes,count,[&](int16_t value){if(!kit.put_channel(sample,frame,channel,value)){failed=true;return false;}++frame;return true;});
    return ok&&!failed;
   });
   if(e||r.state==studio::WavReader::Bad||failed||!frame||(channel&&frame!=expected)){
    kit.clear_bank();st_song.drum.kit=0;
    char m[220]="Could not load ";studio::cat(m,sizeof m,title);studio::cat(m,sizeof m," drum samples. Check B:\\DRUMKITS and make sure enough memory is free.");
    st_say(m,true);return false;
   }
   if(!channel)expected=frame;
  }
  // Fade the last 10 ms only, to prevent a click if the source file ends abruptly.
  const uint32_t fade=expected<480?expected:480;
  for(uint32_t i=0;i<fade;++i){const uint32_t at=expected-fade+i;const int32_t gain=int32_t(fade-i);
   kit.put_channel(sample,at,0,int16_t(int32_t(kit.at(sample,at,0))*gain/int32_t(fade)));
   kit.put_channel(sample,at,1,int16_t(int32_t(kit.at(sample,at,1))*gain/int32_t(fade)));
  }
 }
 kit.bank_loaded=true;for(auto& n:kit.own_n)n=0;st_song.drum.kit=id;st_drums_changed();
 char m[120]="Loaded ";studio::cat(m,sizeof m,title);studio::cat(m,sizeof m," acoustic kit: stereo samples with soft, medium and hard hits.");st_say(m);
 return true;
}

// Your own sound for a drum: a WAV (or on Windows an MP3...) of up to 2 seconds, mixed to mono.
void st_drum_load(const char* path){
 const int v=sts.drum_voice;auto& kit=st_song.kit;
 st_busy("Reading the sound...");
 studio::WavReader r;uint32_t f=0;
 const char* e=st_read(path,[&](const uint8_t* p,unsigned k){
  return r.feed(p,k,[&](int16_t s){if(f>=dr::own_max)return false;kit.own[v][f++]=s;return true;});
 });
 if(e){st_say(e,true);return;}
 if(r.state==studio::WavReader::Bad){st_say(r.error,true);return;}
 // leave off silence at the start, so the hit lands on the beat
 uint32_t lead=0;while(lead<f&&kit.own[v][lead]>-300&&kit.own[v][lead]<300)++lead;
 if(lead>=f){st_say("That file has no sound in it.",true);return;}
 if(lead){for(uint32_t i=lead;i<f;++i)kit.own[v][i-lead]=kit.own[v][i];f-=lead;}
 for(uint32_t i=0;i<480&&i<f;++i){const uint32_t j=f-1-i;kit.own[v][j]=int16_t(int32_t(kit.own[v][j])*int32_t(i)/480);}   // no click at the end
 kit.own_n[v]=f;sts.drum_sounds_dirty=true;st_drums_changed();
 char m[200]="The ";studio::cat(m,sizeof m,dr::voice_name[v]);studio::cat(m,sizeof m," now uses your sound (");
 char t[24];st_time_text(t,sizeof t,f);studio::cat(m,sizeof m,t);studio::cat(m,sizeof m,"). It is saved with the song.");st_say(m);
 st_hear_drum(v);
}
void st_drum_builtin(int v){st_song.kit.own_n[v]=0;sts.drum_sounds_dirty=true;st_drums_changed();
 char m[120]="The ";studio::cat(m,sizeof m,dr::voice_name[v]);studio::cat(m,sizeof m," is the built-in sound again.");st_say(m);st_hear_drum(v);}

void st_dpress(int id){
 auto& d=st_song.drum;
 switch(id){
 case DB_ON:d.on=!d.on;st_drum_say_on();break;
 case DB_PREV:case DB_NEXT:case DB_STYLE:{
  const int s=dr::step_style(d.style,id==DB_PREV?-1:1);
  const bool changed=!d.same_as_style();
  d.load_style(s);char m[200]="Style: ";studio::cat(m,sizeof m,dr::style_at(s).name);
  if(changed)studio::cat(m,sizeof m," (your changes to the grid were for the last style)");
  studio::cat(m,sizeof m,d.on?". Press Space to hear it.":". The drums are off: click Drums are off to hear them.");st_say(m);break;}
 case DB_BEAT:sts.dkind=dr::BEAT;break;
 case DB_FILL:sts.dkind=dr::FILL;st_say("The fill: it plays every few bars (Fill every, on the left), with a crash after it.");break;
 case DB_END:sts.dkind=dr::ENDING;st_say("The ending: it plays on the last bar (set To on the left).");break;
 case DB_HUMAN:d.human=!d.human;st_say(d.human?"Human feel: each hit lands a little early or late, and a little softer or louder, as a drummer plays.":"Human feel off: every hit exactly on the grid.");break;
 case DB_ENDING:d.ending=!d.ending;st_say(d.ending?"An ending on the last bar.":"No ending: the beat plays to the last bar.");break;
 case DB_F0:d.fill_every=0;st_say("No fills.");break;
 case DB_F2:d.fill_every=2;break;
 case DB_F4:d.fill_every=4;break;
 case DB_F8:d.fill_every=8;break;
 case DB_FROM_DN:if(d.first>1)--d.first;break;
 case DB_FROM_UP:if(d.first<999){++d.first;if(d.last&&d.last<d.first)d.last=d.first;}break;
 case DB_TO_DN:if(d.last>d.first)--d.last;else if(d.last){d.last=0;st_say("To the end: the drums play as long as the song plays (no ending).");}break;
 case DB_TO_UP:if(!d.last){d.last=st_song_bars();if(d.last<d.first)d.last=d.first+3;}else if(d.last<999)++d.last;break;
 case DB_RESET:d.load_style(d.style);st_say("The grid is back to the style as it comes.");break;
 case DB_BACK:st_drums_close();return;
 default:return;
 }
 if(id>=DB_F2&&id<=DB_F8){char m[80]="A fill every ";studio::cat_num(m,sizeof m,d.fill_every);studio::cat(m,sizeof m," bars.");st_say(m);}
 if(id>=DB_FROM_DN&&id<=DB_TO_UP){char m[220];st_drums_plan(m,sizeof m);st_say(m);}
 st_drums_changed();
}
void st_dset(int id,int v){
 auto& d=st_song.drum;
 if(id==DS_LEVEL)d.level=studio::clamp(v,0,studio::fader_top);else d.swing=studio::clamp(v,0,100);
 st_drums_changed();
}
void st_dsay(int id){
 auto& d=st_song.drum;char m[160];
 if(id==DS_LEVEL){studio::copy(m,"Drum volume ",sizeof m);char t[16];st_db_text(t,sizeof t,d.level);studio::cat(m,sizeof m,t);studio::cat(m,sizeof m,".");}
 else{studio::copy(m,"Swing ",sizeof m);studio::cat_num(m,sizeof m,d.swing);studio::cat(m,sizeof m,d.swing>=90?": a full shuffle.":d.swing?": the off-beats come a little late.":": straight.");}
 st_say(m);
}
void st_dcell_set(int voice,int step,int value){
 auto& d=st_song.drum;d.grid[sts.dkind][voice][step]=uint8_t(studio::clamp(value,0,3));d.edited=true;st_drums_changed();
}
void st_ddrag(const StView& v){
 if(sts.ddrag!=DS_LEVEL&&sts.ddrag!=DS_SWING)return;
 const TuRect r=st_dcontrol(st_dgeo(v),sts.ddrag);
 const int top=sts.ddrag==DS_LEVEL?studio::fader_top:100;
 st_dset(sts.ddrag,key_ctrl?(sts.ddrag==DS_LEVEL?studio::fader_unity:dr::style_at(st_song.drum.style).swing):int(int64_t(pointer_x-r.x-4)*top/(r.w-8>0?r.w-8:1)));
}
void st_ddrop(){if(sts.ddrag>=0)st_dsay(sts.ddrag);sts.ddrag=-1;}
bool st_dclick(const StView& v){
 const int c=st_dcontrol_at(v);
 if(c==DS_LEVEL||c==DS_SWING){sts.drag=StDrag::Drum;sts.ddrag=c;st_ddrag(v);return true;}
 if(c>=0){st_dpress(c);return true;}
 int q,s;
 if(st_dcell_at(v,q,s)){                         // off -> hit -> accent -> soft -> off
  const int now=st_song.drum.grid[sts.dkind][q][s];st_dcell_set(q,s,now==0?2:now==2?3:now==3?1:0);return true;}
 const int n=st_dname_at(v);
 if(n>=0){st_hear_drum(n);char m[160]="";studio::cat(m,sizeof m,dr::voice_name[n]);
  studio::cat(m,sizeof m,st_song.kit.own_n[n]?" (your sound). Right-click for the built-in one.":". Right-click to use your own sound (a WAV file).");st_say(m);return true;}
 return true;
}
bool st_dwheel(const StView& v,int ticks){
 const int c=st_dcontrol_at(v);auto& d=st_song.drum;const int dir=ticks>0?1:-1;
 if(c==DS_LEVEL||c==DS_SWING){st_dset(c,(c==DS_LEVEL?d.level:d.swing)+dir*(c==DS_LEVEL?2:5));st_dsay(c);return true;}
 if(c==DB_STYLE||c==DB_PREV||c==DB_NEXT){st_dpress(dir>0?DB_NEXT:DB_PREV);return true;}
 if(c==DB_FROM||c==DB_FROM_DN||c==DB_FROM_UP){st_dpress(dir>0?DB_FROM_UP:DB_FROM_DN);return true;}
 if(c==DB_TO||c==DB_TO_DN||c==DB_TO_UP){st_dpress(dir>0?DB_TO_UP:DB_TO_DN);return true;}
 int q,s;if(st_dcell_at(v,q,s)){st_dcell_set(q,s,d.grid[sts.dkind][q][s]+dir);return true;}
 return false;
}
bool st_dkey(char c){
 switch(c){
 case 27:case 'd':case 'D':st_drums_close();return true;
 default:return false;                          // Space plays (with the drums), and the rest as on the tracks
 }
}
enum StDCmd:int{SD_FIRST=200,SD_OFF=200,SD_SOFT,SD_HIT,SD_ACCENT,SD_HEAR,SD_OWN,SD_BUILTIN,SD_CLEAR_ROW,SD_EVERY_BEAT,SD_EIGHTHS,SD_KIT_BUILTIN,SD_KIT_BIGRUSTY,SD_KIT_DRS};
bool st_dright(const StView& v){
 int q,s;stm.count=0;
 if(st_dcell_at(v,q,s)){
  sts.drum_voice=q;sts.drum_step=s;const int now=st_song.drum.grid[sts.dkind][q][s];
  st_menu_add("Off","",SD_OFF,now!=0);st_menu_add("Soft","",SD_SOFT,now!=1);st_menu_add("Hit","",SD_HIT,now!=2);st_menu_add("Accent","",SD_ACCENT,now!=3);
  st_menu_show(windows[studio_window]);return true;
 }
 const int n=st_dname_at(v);
 if(n>=0){
  sts.drum_voice=n;
  st_menu_add("Hear it","",SD_HEAR);
  st_menu_add("Use my own sound (WAV)...","",SD_OWN);
  st_menu_add("Built-in sound","",SD_BUILTIN,st_song.kit.own_n[n]>0);
  st_menu_sep();
  st_menu_add("On every beat","",SD_EVERY_BEAT);st_menu_add("On every eighth","",SD_EIGHTHS);
  st_menu_add("Clear this row","",SD_CLEAR_ROW);
  st_menu_show(windows[studio_window]);return true;
 }
 if(st_dcontrol_at(v)==DB_STYLE){
  st_menu_add("Built-in synthesized kit","",SD_KIT_BUILTIN,st_song.drum.kit!=0);
  st_menu_add("Big Rusty acoustic kit","",SD_KIT_BIGRUSTY,st_song.drum.kit!=1);
  st_menu_add("DRS acoustic kit","",SD_KIT_DRS,st_song.drum.kit!=2);
  st_menu_show(windows[studio_window]);return true;
 }
 if(st_dcontrol_at(v)==DS_LEVEL){st_dset(DS_LEVEL,studio::fader_unity);st_dsay(DS_LEVEL);return true;}
 if(st_dcontrol_at(v)==DS_SWING){st_dset(DS_SWING,dr::style_at(st_song.drum.style).swing);st_dsay(DS_SWING);return true;}
 return false;
}
void st_dmenu_run(int cmd){
 const int q=sts.drum_voice;
 switch(cmd){
 case SD_OFF:case SD_SOFT:case SD_HIT:case SD_ACCENT:st_dcell_set(q,sts.drum_step,cmd-SD_OFF);break;
 case SD_HEAR:st_hear_drum(q);break;
 case SD_OWN:st_open_prompt(StPrompt::Drum,st_b_ready()?"B:\\":"C:\\");break;
 case SD_BUILTIN:st_drum_builtin(q);break;
 case SD_CLEAR_ROW:for(int s=0;s<dr::steps;++s)st_dcell_set(q,s,0);break;
 case SD_EVERY_BEAT:for(int s=0;s<dr::steps;++s)st_dcell_set(q,s,s%4==0?2:0);break;
 case SD_EIGHTHS:for(int s=0;s<dr::steps;++s)st_dcell_set(q,s,s%2==0?2:0);break;
 case SD_KIT_BUILTIN:st_drum_bank_load(0);break;
 case SD_KIT_BIGRUSTY:st_drum_bank_load(1);break;
 case SD_KIT_DRS:st_drum_bank_load(2);break;
 default:break;
 }
}

// ---- painting ---------------------------------------------------------------------------------------------
void paint_drums(const StView& v){
 auto& sg=st_song;const auto& d=sg.drum;const StDGeo g=st_dgeo(v);
 const uint32_t on_face=0x3d718a,off_face=0x354452;
 tu_clip_box(g.side.x,g.side.y,g.side.w,g.side.h,0x1b252d);
 {const TuRect r=st_dcontrol(g,DB_ON);st_face(r,d.on?0x2e6b4f:0x5a3434,st_in(r));st_text_mid(r,d.on?"Drums are on":"Drums are off",0xffffff,st_bold);}
 {const TuRect p=st_dcontrol(g,DB_PREV),n=st_dcontrol(g,DB_NEXT),s=st_dcontrol(g,DB_STYLE);
  st_face(p,off_face,st_in(p));st_triangle(p.x+9,p.y+7,13,true,0xffffff);
  st_face(n,off_face,st_in(n));st_triangle(n.x+11,n.y+7,13,false,0xffffff);
  tu_clip_box(s.x,s.y,s.w,s.h,0x0c1418);
  char t[40]="";studio::cat(t,sizeof t,dr::style_at(d.style).name);if(!d.same_as_style())studio::cat(t,sizeof t," *");
  st_text_mid(s,t,0xffd54f,st_bold);
 }
 for(int k=0;k<dr::kinds;++k){const TuRect r=st_dcontrol(g,DB_BEAT+k);st_face(r,sts.dkind==k?on_face:off_face,st_in(r));st_text_mid(r,dr::kind_name[k],0xffffff);}
 {const TuRect a=st_dcontrol(g,DS_LEVEL),b=st_dcontrol(g,DS_SWING);char m[48];
  studio::copy(m,"Volume ",sizeof m);char t[16];st_db_text(t,sizeof t,d.level);studio::cat(m,sizeof m,t);
  tu_text(a.x,a.y-5,st_small,m,0xe9eef2,a.w);st_slider(a,d.level,studio::fader_top,0x5d7a8a,false);
  studio::copy(m,"Swing ",sizeof m);studio::cat_num(m,sizeof m,d.swing);studio::cat(m,sizeof m,d.swing>=90?" (shuffle)":d.swing?"":" (straight)");
  tu_text(b.x,b.y-5,st_small,m,0xe9eef2,b.w);st_slider(b,d.swing,100,0x5d7a8a,false);
  // the drums' own meter, under the volume
  static uint16_t shown=0;const uint16_t lv=st_hold(shown,sg.drum_meter);st_meter({a.x,a.y+a.h+2,a.w,3},lv);}
 {const TuRect h=st_dcontrol(g,DB_HUMAN),e=st_dcontrol(g,DB_ENDING);
  st_face(h,d.human?on_face:off_face,st_in(h));st_text_mid(h,"Human feel",0xffffff);
  st_face(e,d.ending?on_face:off_face,st_in(e));st_text_mid(e,"Ending",0xffffff);}
 {const TuRect f0=st_dcontrol(g,DB_F0);tu_text(g.side.x+8,f0.y+17,st_small,"Fill every",0x9fb1bd,80);
  static const char* fl[4]={"Off","2","4","8"};static const int fv[4]={0,2,4,8};
  for(int i=0;i<4;++i){const TuRect r=st_dcontrol(g,DB_F0+i);st_face(r,d.fill_every==fv[i]?on_face:off_face,st_in(r));st_text_mid(r,fl[i],0xffffff);}}
 {const TuRect fr=st_dcontrol(g,DB_FROM),to=st_dcontrol(g,DB_TO);
  tu_text(g.side.x+8,fr.y+17,st_small,"Bars",0x9fb1bd,34);
  const TuRect td=st_dcontrol(g,DB_TO_DN);tu_text(td.x-17,fr.y+17,st_small,"to",0x9fb1bd,16);
  static const int pm[4]={DB_FROM_DN,DB_FROM_UP,DB_TO_DN,DB_TO_UP};   // (no initializer_list in the kernel)
  for(int id:pm){const TuRect r=st_dcontrol(g,id);st_face(r,off_face,st_in(r));st_text_mid(r,id==DB_FROM_DN||id==DB_TO_DN?"-":"+",0xffffff);}
  char t[16]="";studio::cat_num(t,sizeof t,d.first);tu_clip_box(fr.x,fr.y,fr.w,fr.h,0x0c1418);st_text_mid(fr,t,0xe9eef2);
  t[0]=0;if(d.last)studio::cat_num(t,sizeof t,d.last);else studio::cat(t,sizeof t,"the end");tu_clip_box(to.x,to.y,to.w,to.h,0x0c1418);st_text_mid(to,t,0xe9eef2);}
 {const TuRect r=st_dcontrol(g,DB_RESET),b=st_dcontrol(g,DB_BACK);
  st_face(r,off_face,st_in(r)&&!d.same_as_style());st_text_mid(r,"Back to the style as it comes",d.same_as_style()?0x7f8e98:0xffffff);
  st_face(b,on_face,st_in(b));st_text_mid(b,"Back to tracks (D)",0xffffff);}
 // ---- the grid
 tu_clip_box(g.grid.x,g.grid.y,g.grid.w,g.grid.h,0x141d23);
 tu_text(g.grid.x+12,g.grid.y+18,st_bold,dr::kind_name[sts.dkind],0xffc16b,st_dnames-12);
 for(int b=0;b<4;++b){const TuRect c=st_dcell(g,0,b*4);char t[4]="";studio::cat_num(t,sizeof t,b+1);tu_text(c.x+2,g.grid.y+18,st_small,t,0x9fb1bd,20);
  for(int s=1;s<4;++s){const TuRect e=st_dcell(g,0,b*4+s);tu_text(e.x+2,g.grid.y+18,st_small,s==2?"&":".",0x5d7280,10);}}
 // the step playing now (when the bar playing is the one shown)
 int now=-1;
 if(sts.playing&&sts.heard>=0){const uint32_t bar=sg.bar_frames();const int64_t b=sts.heard/bar;
  if(d.kind_at(b)==sts.dkind||(sts.dkind==dr::BEAT&&d.kind_at(b)==dr::BEAT))now=int((sts.heard%bar)/(bar/16));}
 static const uint32_t fill[4]={0,0x7a5530,0xc77d2e,0xffc16b};
 for(int q=0;q<dr::voices;++q){
  const TuRect n=st_dname(g,q);const bool own=sg.kit.own_n[q]>0;
  if(st_in(n))tu_clip_box(n.x,n.y,n.w,n.h,0x23303b);
  tu_text(n.x+4,n.y+n.h/2+5,st_small,dr::voice_name[q],own?0x9be7c4:0xe9eef2,n.w-8);
  if(own)tu_text(n.x+n.w-14,n.y+n.h/2+5,st_small,"*",0x9be7c4,12);
  for(int s=0;s<dr::steps;++s){
   const TuRect c=st_dcell(g,q,s);const int x=d.grid[sts.dkind][q][s];
   uint32_t f=x?fill[x]:(s%4==0?0x26333d:0x1d2730);
   if(s==now)f=tu_lerp(f,0xffffff,1,3);
   tu_clip_box(c.x,c.y,c.w,c.h,f);
  }
 }
 {const TuRect last=st_dcell(g,dr::voices-1,0);int y=last.y+last.h+20;
  char m[240];st_drums_plan(m,sizeof m);
  tu_text(g.grid.x+8,y,st_small,m,0xd5e0e6,g.grid.w-16);y+=16;
  if(y+12<g.grid.y+g.grid.h)tu_text(g.grid.x+8,y,st_small,"Click a step: hit, accent, soft, off. Right-click the style to choose a kit; right-click a drum for its own WAV.",0x7f9aa8,g.grid.w-16);}
}
// 0.34.0: on the ruler, which bars the drums play (beat, fill, ending)
void st_paint_drum_strip(const StView& v){
 const auto& d=st_song.drum;if(!d.on)return;
 const uint32_t bar=st_song.bar_frames();const TuRect& tl=v.tl;
 const int64_t f0=int64_t(sts.view),f1=f0+int64_t(tl.w)*sts.zoom;
 for(int64_t b=f0/bar;b*int64_t(bar)<f1;++b){
  const int k=d.kind_at(b);if(k<0)continue;
  int x0=st_x_of(tl,uint32_t(b*bar)),x1=st_x_of(tl,uint32_t((b+1)*bar));
  if(x0<tl.x)x0=tl.x;if(x1>tl.x+tl.w)x1=tl.x+tl.w;if(x1-x0<1)continue;
  tu_clip_box(x0,v.ruler+17,x1-x0-(x1-x0>3?1:0),3,k==dr::BEAT?0x5f8fa8:k==dr::FILL?0xe0913a:0xe57373);
 }
}
