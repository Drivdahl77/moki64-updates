// Moki Studio 0.33.2: auto-tune (it replaces 0.33.0's note editor). Pick the song's key (or let
// Studio guess it), set Speed and Strength, and press Tune: the highlight - or the whole track -
// is sung again closer to the notes of the key (apps/studio/pitch.hpp). The page shows the pitch
// as sung (grey) and where tuning will put it (in the track's colour) before anything changes.
// Slow speeds keep slides and vibrato; Speed 100 is the robot sound. Ctrl+Z undoes a tuning.
// Included by studio.inc (inside namespace gui) after trackfx.inc.

namespace pz=studio::pitch;
constexpr int TB_PREV=900,TB_NAME=901,TB_NEXT=902,TB_KEY_DOWN=903,TB_KEY=904,TB_KEY_UP=905,TB_MAJOR=906,TB_MINOR=907,TB_ALL=908,
 TB_GUESS=909,TS_SPEED=910,TS_STRENGTH=911,TB_APPLY=912,TB_BACK=913;
const char* const st_key_names[12]={"C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B"};
const char* st_twork=nullptr;                  // "Listening..." or "Tuning...": the page waits (and painting starts nothing)
int st_ttop=7200,st_tbot=5400;                 // the pitches the grid shows, from the last listen

struct StTGeo{TuRect side,grid;};
StTGeo st_tgeo(const StView& v){
 StTGeo g{};
 g.side={v.x+6,v.lanes,v.tl.x-v.x-10,v.status-4-v.lanes};
 g.grid={v.tl.x,v.lanes,v.tl.w,v.status-4-v.lanes};
 return g;
}
TuRect st_tcontrol(const StTGeo& g,int id){
 const TuRect s=g.side;const int x=s.x+8,w=s.w-58;   // the note names have the right edge
 const bool c=s.h<330;                                // a short window: closer together
 switch(id){
 case TB_PREV:return {x,s.y+8,26,26};
 case TB_NAME:return {x+30,s.y+8,w-60,26};
 case TB_NEXT:return {x+w-26,s.y+8,26,26};
 case TB_KEY_DOWN:return {x+36,s.y+(c?38:42),26,26};
 case TB_KEY:return {x+66,s.y+(c?38:42),w-126,26};
 case TB_KEY_UP:return {x+w-56,s.y+(c?38:42),26,26};
 case TB_MAJOR:return {x,s.y+(c?68:74),(w-8)/3,26};
 case TB_MINOR:return {x+(w-8)/3+4,s.y+(c?68:74),(w-8)/3,26};
 case TB_ALL:return {x+2*((w-8)/3+4),s.y+(c?68:74),w-2*((w-8)/3+4),26};
 case TB_GUESS:return {x,s.y+(c?98:106),w,26};
 case TS_SPEED:return {x,s.y+(c?146:160),w,18};
 case TS_STRENGTH:return {x,s.y+(c?196:216),w,18};
 case TB_APPLY:return {x,s.y+(c?222:248),w,30};
 case TB_BACK:return {x,s.y+(c?256:284),w,26};
 default:return {0,0,0,0};
 }
}
int st_tcontrol_at(const StView& v){const StTGeo g=st_tgeo(v);for(int id=TB_PREV;id<=TB_BACK;++id)if(st_in(st_tcontrol(g,id)))return id;return -1;}
int st_ty(const StTGeo& g,int cents){return g.grid.y+int(int64_t(st_ttop-cents)*g.grid.h/(st_ttop-st_tbot));}
int st_trow_h(const StTGeo& g){const int h=g.grid.h*100/(st_ttop-st_tbot);return h<3?3:h;}
void st_note_name(char* out,unsigned cap,int cents){
 const int n=(cents+50)/100;out[0]=0;studio::cat(out,cap,st_key_names[((n%12)+12)%12]);studio::cat_num(out,cap,n/12-1);
}
void st_key_text(char* out,unsigned cap){
 auto& g=st_song;out[0]=0;
 if(g.tune_scale==2){studio::cat(out,cap,"All notes");return;}
 studio::cat(out,cap,st_key_names[g.tune_key]);studio::cat(out,cap,g.tune_scale==1?" minor":" major");
}
// What the highlight covers, or the whole track.
void st_tregion(uint32_t& a,uint32_t& b){
 const uint32_t n=st_song.track[sts.track].length;
 if(st_has_sel()&&sts.sel_a<n){a=sts.sel_a;b=sts.sel_b<n?sts.sel_b:n;}else{a=0;b=n;}
}

// ---- listening and tuning --------------------------------------------------------------------------
bool st_tune_listen(){
 auto& g=st_song;
 if(st_twork)return false;                      // (st_busy repaints, and painting must not start it again)
 static char said[sizeof sts.status];studio::copy(said,sts.status,sizeof said);const bool was_bad=sts.status_bad;
 st_twork="Listening to the singing...";st_busy(st_twork);
 const bool ok=g.notes_listen(unsigned(sts.track));
 st_twork=nullptr;dirty=true;
 if(ok){studio::copy(sts.status,said,sizeof sts.status);sts.status_bad=was_bad;}   // what it said before
 if(!ok){sts.tview=false;st_say(g.error,true);return false;}
 // the grid: from a little under the lowest sung pitch to a little over the highest (3% left out at each end)
 static uint32_t count[(pz::max_cents-pz::min_cents)/10+2];
 for(auto& x:count)x=0;
 uint32_t n=0;for(uint32_t h=0;h<g.ned.hops;++h)if(g.ned.cents[h]){++count[(g.ned.cents[h]-pz::min_cents)/10];++n;}
 int lo=5700,hi=6900;
 if(n){uint32_t seen=0;bool got_lo=false;
  for(int i=0;i<int(sizeof count/sizeof count[0]);++i){seen+=count[i];
   if(!got_lo&&seen*100>=n*3){lo=pz::min_cents+i*10;got_lo=true;}
   if(seen*100>=n*97){hi=pz::min_cents+i*10;break;}}}
 lo=(lo-250)/100*100;hi=(hi+350)/100*100;
 if(hi-lo<1300){const int mid=(hi+lo)/2/100*100;lo=mid-600;hi=mid+700;}
 st_ttop=hi;st_tbot=lo;
 return true;
}
void st_tune_open(int t){
 if(sts.recording||st_twork)return;
 if(sts.playing)st_stop();
 st_select_track(t);sts.fxview=sts.mview=sts.dview=false;if(sts.kview)st_tuner_close();sts.tview=true;
 if(!st_song.notes_current(unsigned(t))&&!st_tune_listen())return;
 char m[240]="Auto-tune for ";studio::cat(m,sizeof m,st_song.track[t].name);
 studio::cat(m,sizeof m,". Grey is the pitch as sung; the coloured line is where tuning will put it. Pick the key, then press Tune.");
 st_say(m);dirty=true;
}
void st_tune_close(){sts.tview=false;dirty=true;}
void st_tune_apply(){
 auto& g=st_song;
 if(st_twork)return;
 if(sts.playing)st_stop();
 if(!g.notes_current(unsigned(sts.track))&&!st_tune_listen())return;
 uint32_t a,b;st_tregion(a,b);
 if(b<=a){st_say("There is nothing to tune here.",true);return;}
 st_twork="Tuning...";st_busy(st_twork);
 const bool ok=st_edit("Auto-tune",[&]{return g.tune_apply(a,b);});
 st_twork=nullptr;dirty=true;
 if(!ok)return;                                 // (st_edit said why)
 char m[300]="Tuned ";studio::cat(m,sizeof m,g.track[sts.track].name);studio::cat(m,sizeof m," (");
 char t[24];st_time_text(t,sizeof t,b-a);studio::cat(m,sizeof m,t);studio::cat(m,sizeof m,") to ");
 char k[24];st_key_text(k,sizeof k);studio::cat(m,sizeof m,k);studio::cat(m,sizeof m,". Press Space to hear it; Ctrl+Z puts it back as sung.");
 st_say(m);
 // the page listens again (it now shows the tuned pitch as sung)
}
void st_tune_guess(){
 auto& g=st_song;
 if(!g.notes_current(unsigned(sts.track))&&!st_tune_listen())return;
 uint32_t a,b;st_tregion(a,b);int key=0,scale=0;
 if(!g.ned.guess_key(a/pz::hop,b/pz::hop,key,scale)){st_say("There is not enough singing here to guess the key.",true);return;}
 g.tune_key=key;g.tune_scale=scale;g.settings_dirty=true;
 char m[200]="It sounds like ";char k[24];st_key_text(k,sizeof k);studio::cat(m,sizeof m,k);
 studio::cat(m,sizeof m,". If you know the song's key, pick it with the arrows instead.");st_say(m);dirty=true;
}
void st_tset(int id,int v){
 auto& g=st_song;
 if(id==TS_SPEED)g.tune_speed=studio::clamp(v,0,100);else g.tune_strength=studio::clamp(v,0,100);
 g.settings_dirty=true;dirty=true;
}
const char* st_speed_word(int speed){const uint32_t ms=pz::Editor::speed_ms(speed);return ms>=150?"gentle":ms>=50?"natural":ms>=10?"tight":"robot";}
void st_tsay(int id){
 auto& g=st_song;char m[200];
 if(id==TS_SPEED){studio::copy(m,"Speed ",sizeof m);studio::cat_num(m,sizeof m,g.tune_speed);studio::cat(m,sizeof m,": reaches the note in ");
  studio::cat_num(m,sizeof m,pz::Editor::speed_ms(g.tune_speed));studio::cat(m,sizeof m," ms (");studio::cat(m,sizeof m,st_speed_word(g.tune_speed));
  studio::cat(m,sizeof m,"). Slower keeps your slides and vibrato; 100 is the robot sound.");}
 else{studio::copy(m,"Strength ",sizeof m);studio::cat_num(m,sizeof m,g.tune_strength);studio::cat(m,sizeof m,"%: how much of the way to the note it goes.");}
 st_say(m);
}

// ---- mouse and keys ----------------------------------------------------------------------------------------
void st_tpress(int id){
 auto& g=st_song;
 switch(id){
 case TB_PREV:case TB_NEXT:{const int t=studio::clamp(sts.track+(id==TB_PREV?-1:1),0,int(g.tracks)-1);
  if(t!=sts.track){if(g.track[t].length)st_tune_open(t);else{st_select_track(t);st_say("That track has no sound yet.",true);}}break;}
 case TB_KEY_DOWN:case TB_KEY_UP:if(g.tune_scale==2)g.tune_scale=0;g.tune_key=(g.tune_key+(id==TB_KEY_UP?1:11))%12;g.settings_dirty=true;break;
 case TB_MAJOR:g.tune_scale=0;g.settings_dirty=true;break;
 case TB_MINOR:g.tune_scale=1;g.settings_dirty=true;break;
 case TB_ALL:g.tune_scale=2;g.settings_dirty=true;st_say("All notes: every half step counts as a right note.");break;
 case TB_GUESS:st_tune_guess();break;
 case TB_APPLY:st_tune_apply();break;
 case TB_BACK:st_tune_close();break;
 default:break;
 }
 dirty=true;
}
void st_tdrag(const StView& v){
 if(sts.tdrag!=TS_SPEED&&sts.tdrag!=TS_STRENGTH)return;
 const TuRect r=st_tcontrol(st_tgeo(v),sts.tdrag);
 st_tset(sts.tdrag,key_ctrl?(sts.tdrag==TS_SPEED?50:100):int(int64_t(pointer_x-r.x-4)*100/(r.w-8>0?r.w-8:1)));
}
void st_tdrop(){if(sts.tdrag>=0)st_tsay(sts.tdrag);sts.tdrag=-1;}
bool st_tclick(const StView& v){
 const int c=st_tcontrol_at(v);
 if(c==TS_SPEED||c==TS_STRENGTH){sts.drag=StDrag::Tune;sts.tdrag=c;st_tdrag(v);return true;}
 if(c>=0){st_tpress(c);return true;}
 const StTGeo g=st_tgeo(v);
 if(!st_in(g.grid))return true;
 // on the pitch picture: highlight (drag), Shift+click stretches, a click moves the play position
 const uint32_t f=st_frame_at(v.tl,pointer_x);
 if(key_shift){
  const uint32_t anchor=st_has_sel()?(f<sts.sel_a?sts.sel_b:sts.sel_a):(sts.playing?uint32_t(st_heard()):sts.cursor);
  sts.drag=StDrag::Select;sts.press_x=-100000;sts.drag_anchor=anchor;sts.sel_a=f<anchor?f:anchor;sts.sel_b=f<anchor?anchor:f;
 }else{sts.drag=StDrag::Select;sts.press_x=pointer_x;sts.drag_anchor=f;sts.sel_a=sts.sel_b=f;}
 dirty=true;return true;
}
bool st_twheel(const StView& v,int ticks){
 const int c=st_tcontrol_at(v);
 if(c==TS_SPEED||c==TS_STRENGTH){auto& g=st_song;st_tset(c,(c==TS_SPEED?g.tune_speed:g.tune_strength)+(ticks>0?1:-1)*(key_shift?10:5));st_tsay(c);return true;}
 if(c==TB_KEY||c==TB_KEY_DOWN||c==TB_KEY_UP){st_tpress(ticks>0?TB_KEY_UP:TB_KEY_DOWN);return true;}
 return false;
}
bool st_tkey(char c){
 switch(c){
 case 27:case 'u':case 'U':st_tune_close();return true;
 default:return false;                          // the rest work as on the tracks (Space plays, Up/Down pick a track)
 }
}
enum StTCmd:int{SN_FIRST=100,SN_TUNE=100,SN_GUESS,SN_CLEAR};
bool st_tright(const StView& v){
 const int c=st_tcontrol_at(v);
 if(c==TS_SPEED){st_tset(c,50);st_tsay(c);return true;}
 if(c==TS_STRENGTH){st_tset(c,100);st_tsay(c);return true;}
 const StTGeo g=st_tgeo(v);
 if(!st_in(g.grid))return false;
 stm.count=0;
 st_menu_add(st_has_sel()?"Tune the highlight":"Tune the whole track","",SN_TUNE,st_song.track[sts.track].length>0);
 st_menu_add("Guess the key","",SN_GUESS);
 st_menu_add("Clear the highlight","Esc",SN_CLEAR,st_has_sel());
 st_menu_show(windows[studio_window]);return true;
}
void st_tmenu_run(int cmd){
 switch(cmd){
 case SN_TUNE:st_tune_apply();break;
 case SN_GUESS:st_tune_guess();break;
 case SN_CLEAR:sts.sel_a=sts.sel_b=0;break;
 default:break;
 }
}

// ---- painting ---------------------------------------------------------------------------------------------
void st_tslider(const TuRect& r,int value,bool hot){
 tu_clip_box(r.x,r.y+r.h/2-2,r.w,4,0x0c1418);
 const int x=r.x+4+(r.w-8)*value/100;
 tu_clip_box(r.x,r.y+r.h/2-2,x-r.x,4,0x3d718a);
 tu_clip_box(x-4,r.y,9,r.h,hot?0xffffff:0xbfd0db);
}
void paint_tune(const StView& v){
 auto& sg=st_song;const StTGeo g=st_tgeo(v);
 if(st_twork){                                   // listening or tuning right now: just say so
  const TuRect a={v.x+6,v.lanes,v.w-12,v.status-4-v.lanes};
  tu_clip_box(a.x,a.y,a.w,a.h,0x141d23);tu_text(a.x+20,a.y+40,st_bold,st_twork,0x9fb1bd,a.w-40);return;
 }
 if(!sg.notes_current(unsigned(sts.track))&&!sts.playing&&!st_busy_painting&&sg.track[sts.track].length&&!st_tune_listen())return;   // its sound changed: listen again
 const bool ready=sg.notes_current(unsigned(sts.track));
 // ---- the side: the track, the key, the knobs, Tune
 tu_clip_box(g.side.x,g.side.y,g.side.w,g.side.h,0x1b252d);
 {const TuRect p=st_tcontrol(g,TB_PREV),n=st_tcontrol(g,TB_NEXT),c=st_tcontrol(g,TB_NAME);
  st_face(p,0x354452,st_in(p));st_triangle(p.x+9,p.y+7,13,true,0xffffff);
  st_face(n,0x354452,st_in(n));st_triangle(n.x+11,n.y+7,13,false,0xffffff);
  tu_clip_box(c.x,c.y,c.w,c.h,0x0c1418);tu_clip_box(c.x,c.y,4,c.h,st_colour(unsigned(sts.track)));
  st_text_mid(c,sg.track[sts.track].name,0xffffff,st_bold);}
 {const TuRect kd=st_tcontrol(g,TB_KEY_DOWN),ku=st_tcontrol(g,TB_KEY_UP),k=st_tcontrol(g,TB_KEY);
  tu_text(g.side.x+8,k.y+18,st_small,"Key",0x9fb1bd,34);
  st_face(kd,0x354452,st_in(kd));st_triangle(kd.x+9,kd.y+7,13,true,0xffffff);
  st_face(ku,0x354452,st_in(ku));st_triangle(ku.x+11,ku.y+7,13,false,0xffffff);
  char t[24];st_key_text(t,sizeof t);tu_clip_box(k.x,k.y,k.w,k.h,0x0c1418);st_text_mid(k,t,0xffd54f,st_bold);}
 {static const char* names[3]={"Major","Minor","All"};
  for(int i=0;i<3;++i){const TuRect r=st_tcontrol(g,TB_MAJOR+i);st_face(r,sg.tune_scale==i?0x3d718a:0x354452,st_in(r));st_text_mid(r,names[i],0xffffff);}}
 {const TuRect r=st_tcontrol(g,TB_GUESS);st_face(r,0x354452,st_in(r));st_text_mid(r,"Guess the key",0xffffff);}
 {const TuRect s=st_tcontrol(g,TS_SPEED),t=st_tcontrol(g,TS_STRENGTH);char m[64];
  studio::copy(m,"Speed ",sizeof m);studio::cat_num(m,sizeof m,sg.tune_speed);studio::cat(m,sizeof m,"  (");studio::cat(m,sizeof m,st_speed_word(sg.tune_speed));studio::cat(m,sizeof m,")");
  tu_text(s.x,s.y-6,st_small,m,0xe9eef2,s.w);
  st_tslider(s,sg.tune_speed,st_in(s)||sts.tdrag==TS_SPEED);
  tu_text(s.x,s.y+s.h+13,st_small,"natural",0x5d7280,60);tu_text(s.x+s.w-tu_text_width(st_small,"robot"),s.y+s.h+13,st_small,"robot",0x5d7280);
  studio::copy(m,"Strength ",sizeof m);studio::cat_num(m,sizeof m,sg.tune_strength);studio::cat(m,sizeof m,"%");
  tu_text(t.x,t.y-6,st_small,m,0xe9eef2,t.w);
  st_tslider(t,sg.tune_strength,st_in(t)||sts.tdrag==TS_STRENGTH);}
 {const TuRect a=st_tcontrol(g,TB_APPLY),b=st_tcontrol(g,TB_BACK);
  st_face(a,0x2e6b4f,st_in(a));st_text_mid(a,st_has_sel()?"Tune the highlight":"Tune the whole track",0xffffff,st_bold);
  st_face(b,0x354452,st_in(b));st_text_mid(b,"Back to tracks (U)",0xffffff);}
 {int y=st_tcontrol(g,TB_BACK).y+42;
  static const char* help[4]={"Grey: as you sang it.","Colour: after tuning.","Drag across to tune just a part.","Ctrl+Z puts it back."};
  for(const char* h:help){if(y+14>g.side.y+g.side.h)break;tu_text(g.side.x+10,y+11,st_small,h,0x7f9aa8,g.side.w-62);y+=16;}}
 // ---- the grid: a row for each half step, the notes of the key lighter, the key's own note named
 tu_clip_box(g.grid.x,g.grid.y,g.grid.w,g.grid.h,0x10171c);
 const int rh=st_trow_h(g);
 for(int c=st_tbot;c<st_ttop;c+=100){
  const int n=c/100;const bool in=pz::Editor::in_scale(n,sg.tune_key,sg.tune_scale);
  const int y=st_ty(g,c+50);
  if(in)tu_clip_box(g.grid.x,y,g.grid.w,rh,0x1b2731);
  const bool tonic=(n%12)==(sg.tune_scale==2?0:sg.tune_key);
  if(tonic)tu_clip_box(g.grid.x,y+rh-1,g.grid.w,1,0x3a4d5b);
  if(tonic||rh>=12){char t[8];st_note_name(t,sizeof t,c);
   tu_text(g.grid.x-6-tu_text_width(st_small,t),y+rh/2+5,st_small,t,tonic?0xffd54f:in?0xbfd0db:0x4d606c);}
 }
 // the stretch that would be tuned
 uint32_t ra,rb;st_tregion(ra,rb);
 if(st_has_sel()){const int x0=studio::clamp(st_x_of(g.grid,ra),g.grid.x,g.grid.x+g.grid.w),x1=studio::clamp(st_x_of(g.grid,rb),g.grid.x,g.grid.x+g.grid.w);
  if(x1>x0)tu_clip_box(x0,g.grid.y,x1-x0,3,st_colour(unsigned(sts.track)));}
 // the pitch as sung, and after tuning
 if(ready){
  auto& e=sg.ned;
  e.make_tune(sg.tune_key,sg.tune_scale,sg.tune_speed,sg.tune_strength,ra/pz::hop,(rb+pz::hop-1)/pz::hop);
  const uint32_t col=st_colour(unsigned(sts.track));
  const uint64_t f0=sts.view,f1=sts.view+uint64_t(g.grid.w)*sts.zoom;
  const uint32_t step=sts.zoom>pz::hop?sts.zoom/pz::hop:1;
  bool any=false;
  for(uint64_t h=f0/pz::hop;h<e.hops&&h*pz::hop<f1;h+=step){
   const int c=e.cents[h];if(!c)continue;any=true;
   const int x=st_x_of(g.grid,int64_t(h*pz::hop));
   tu_clip_box(x,st_ty(g,c)-1,2,2,0x8a9aa6);
   if(e.tune[h])tu_clip_box(x,st_ty(g,c+e.tune[h])-1,2,2,col);
  }
  bool sung=false;for(uint32_t h=0;h<e.hops&&!sung;++h)if(e.cents[h])sung=true;
  if(!sung)tu_text(g.grid.x+20,g.grid.y+40,st_bold,"No singing heard on this track. Auto-tune works on one voice or one instrument line.",0x9fb1bd,g.grid.w-40);
  else if(!any)tu_text(g.grid.x+20,g.grid.y+40,st_small,"No singing on this part of the screen: scroll or zoom out (-).",0x7f9aa8,g.grid.w-40);
 }
 {const int x=st_x_of(g.grid,uint32_t(st_heard()));if(x>=g.grid.x&&x<g.grid.x+g.grid.w)tu_clip_box(x,g.grid.y,2,g.grid.h,0xffd54f);}
}
