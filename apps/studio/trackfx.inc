// Moki Studio 0.29.9: the effects page of a track. The FX button on a track (or the F key) swaps
// the lanes for six panels: the track's Gate, EQ, Compressor and Sends, then the Reverb and the
// Delay that every track shares. The sound itself is apps/studio/trackfx.hpp; this is the screen.
// Included by studio.inc (inside namespace gui) after mastering.inc.

namespace fx=studio::tfx;
constexpr int FB_PREV=600,FB_NAME=601,FB_NEXT=602,FB_GATE_ON=603,FB_EQ_ON=604,FB_COMP_ON=605,FB_CLEAR=606,FB_BACK=607;
constexpr int FT_BASE=700;    // FT_BASE + a track setting: its slider
constexpr int FS_BASE=800;    // FS_BASE + a shared setting
constexpr int st_fpanels=6;
struct StFGeo{TuRect area,head,panel[st_fpanels];bool compact;int step;};
StFGeo st_fgeo(const StView& v){
 StFGeo g{};
 g.area={v.x+6,v.lanes,v.w-12,v.status-4-v.lanes};
 g.head={g.area.x,g.area.y,g.area.w,30};
 const int by=g.area.y+36,bh=g.area.h-36,gap=6;
 const int w=(g.area.w-gap*(st_fpanels-1))/st_fpanels;
 for(int i=0;i<st_fpanels;++i)g.panel[i]={g.area.x+i*(w+gap),by,w,bh};
 g.compact=g.area.w<1100;
 g.step=bh<200?st_cell_h:st_cell_h+3;
 return g;
}
struct StFCtl{int id;TuRect r;};
template<class F> void st_flay(const StFGeo& g,F f){
 {int x=g.head.x;const int y=g.head.y,h=28;
  auto add=[&](int id,int w){f(StFCtl{id,{x,y,w,h}});x+=w+4;};
  add(FB_PREV,24);add(FB_NAME,g.compact?150:220);add(FB_NEXT,24);x+=10;
  add(FB_CLEAR,g.compact?70:120);
  f(StFCtl{FB_BACK,{g.head.x+g.head.w-(g.compact?84:150),y,g.compact?84:150,h}});}
 auto title_switch=[&](const TuRect& p,int id){f(StFCtl{id,{p.x+p.w-50,p.y+3,44,16}});};
 title_switch(g.panel[0],FB_GATE_ON);title_switch(g.panel[1],FB_EQ_ON);title_switch(g.panel[2],FB_COMP_ON);
 auto rows=[&](int panel,int base,const int* ps,int n){
  const TuRect p=g.panel[panel];
  for(int i=0;i<n;++i)f(StFCtl{base+ps[i],{p.x+8,p.y+28+i*g.step,p.w-16,st_cell_h-2}});
 };
 static const int gate[2]={fx::T_GTHR,fx::T_GREL};
 static const int eq[4]={fx::T_ELOW,fx::T_EMIDF,fx::T_EMID,fx::T_EHIGH};
 static const int comp[5]={fx::T_CTHR,fx::T_CRATIO,fx::T_CATT,fx::T_CREL,fx::T_CMAKE};
 static const int sends[2]={fx::T_REV,fx::T_DLY};
 static const int rev[5]={fx::S_RTYPE,fx::S_RDECAY,fx::S_RTONE,fx::S_RPRE,fx::S_RLEVEL};
 static const int dly[4]={fx::S_DNOTE,fx::S_DFB,fx::S_DTONE,fx::S_DLEVEL};
 rows(0,FT_BASE,gate,2);rows(1,FT_BASE,eq,4);rows(2,FT_BASE,comp,5);rows(3,FT_BASE,sends,2);
 rows(4,FS_BASE,rev,5);rows(5,FS_BASE,dly,4);
}
int st_fcontrol_at(const StView& v){int id=-1;st_flay(st_fgeo(v),[&](const StFCtl& c){if(st_in(c.r))id=c.id;});return id;}
TuRect st_frect(const StView& v,int id){TuRect r{0,0,0,0};st_flay(st_fgeo(v),[&](const StFCtl& c){if(c.id==id)r=c.r;});return r;}

// ---- the settings behind a control ------------------------------------------------------------------
fx::Strip& st_strip(){return st_song.strip[studio::clamp(sts.track,0,int(studio::track_count)-1)];}
const mx::Info& st_finfo(int id){return id>=FS_BASE?fx::sinfo(id-FS_BASE):fx::tinfo(id-FT_BASE);}
uint8_t& st_fslot(int id){return id>=FS_BASE?st_song.bus.v[id-FS_BASE]:st_strip().v[id-FT_BASE];}
void st_fchanged(int id){
 if(id>=FS_BASE)st_song.bus.changed=true;else st_strip().changed=true;
 st_song.settings_dirty=true;dirty=true;
}
void st_fvalue(char* out,unsigned cap,int id,bool compact){
 out[0]=0;const mx::Info& in=st_finfo(id);const int idx=st_fslot(id);const int v=fx::value_of(in,idx);
 if(id==FS_BASE+fx::S_RTYPE){studio::cat(out,cap,fx::type_names[studio::clamp(v,0,2)]);return;}
 if(id==FS_BASE+fx::S_DNOTE){studio::cat(out,cap,fx::note_names[studio::clamp(idx,0,5)]);if(!compact)studio::cat(out,cap," note");return;}
 if(id==FS_BASE+fx::S_RPRE&&!v){studio::cat(out,cap,"None");return;}
 if((id==FT_BASE+fx::T_REV||id==FT_BASE+fx::T_DLY)&&!v){studio::cat(out,cap,"Off");return;}
 switch(in.unit){
 case mx::U_HZ:st_hz_text(out,cap,v,compact);return;
 case mx::U_RATIO:st_tenths(out,cap,v,false);if(out[studio::len(out)-1]=='0'&&v>=10){out[studio::len(out)-2]=0;}studio::cat(out,cap,":1");return;
 case mx::U_MS10:if(v<100)st_tenths(out,cap,v,false);else studio::cat_num(out,cap,v/10);studio::cat(out,cap," ms");return;
 case mx::U_MS:if(v>=1000){st_tenths(out,cap,v/100,false);studio::cat(out,cap," s");}else{studio::cat_num(out,cap,v);studio::cat(out,cap," ms");}return;
 default:break;
 }
 if(in.kind==mx::K_PCT){studio::cat_num(out,cap,v);studio::cat(out,cap," %");return;}
 const bool threshold=id==FT_BASE+fx::T_GTHR||id==FT_BASE+fx::T_CTHR;
 st_tenths(out,cap,v,!threshold);studio::cat(out,cap," dB");
}
// From the pointer to a value (Ctrl puts it back to where a new song starts).
void st_fslide(const StView& v,int id){
 const TuRect r=st_frect(v,id);if(r.w<=0)return;
 const mx::Info& in=st_finfo(id);const TuRect s{r.x,r.y+13,r.w,10};
 int idx=key_ctrl?in.def:studio::clamp(int(int64_t(pointer_x-s.x-4)*(in.count-1)/(s.w-8>0?s.w-8:1)),0,in.count-1);
 if(pointer_x-s.x-4>=s.w-8)idx=in.count-1;
 uint8_t& slot=st_fslot(id);if(slot!=idx){slot=uint8_t(idx);st_fchanged(id);}
}
void st_fstep(int id,int by){
 const mx::Info& in=st_finfo(id);uint8_t& slot=st_fslot(id);
 const int n=studio::clamp(int(slot)+by,0,in.count-1);if(n!=slot){slot=uint8_t(n);st_fchanged(id);}
}
void st_fsay(int id){
 char m[200];studio::copy(m,id==FT_BASE+fx::T_REV?"Reverb send":id==FT_BASE+fx::T_DLY?"Delay send":st_finfo(id).name,sizeof m);
 if(id>=FS_BASE)studio::cat(m,sizeof m,id>=FS_BASE+fx::S_DNOTE?" (delay, every track)":" (reverb, every track)");
 studio::cat(m,sizeof m,": ");char t[32];st_fvalue(t,sizeof t,id,false);studio::cat(m,sizeof m,t);
 studio::cat(m,sizeof m,". Ctrl+click puts it back; the mouse wheel moves it a step.");st_say(m);
}

// ---- opening, closing, buttons ----------------------------------------------------------------------
void st_fx_open(int t){
 st_select_track(t);sts.fxview=true;sts.mview=sts.tview=sts.dview=false;if(sts.kview)st_tuner_close();
 char m[160]="Effects for ";studio::cat(m,sizeof m,st_song.track[sts.track].name);
 studio::cat(m,sizeof m,". Switch a section on with its On button. F or Esc goes back to the tracks.");st_say(m);dirty=true;
}
void st_fx_close(){sts.fxview=false;dirty=true;}
void st_fpress(int id){
 auto& x=st_strip();
 switch(id){
 case FB_PREV:case FB_NEXT:{const int t=studio::clamp(sts.track+(id==FB_PREV?-1:1),0,int(st_song.tracks)-1);if(t!=sts.track)st_fx_open(t);break;}
 case FB_GATE_ON:x.gate_on=!x.gate_on;x.clear();st_fchanged(FT_BASE);break;
 case FB_EQ_ON:x.eq_on=!x.eq_on;x.clear();st_fchanged(FT_BASE);break;
 case FB_COMP_ON:x.comp_on=!x.comp_on;x.clear();st_fchanged(FT_BASE);break;
 case FB_CLEAR:x.defaults();st_fchanged(FT_BASE);
  {char m[120]="All effects on ";studio::cat(m,sizeof m,st_song.track[sts.track].name);studio::cat(m,sizeof m," are off and back to the start.");st_say(m);}break;
 case FB_BACK:st_fx_close();break;
 default:break;
 }
 dirty=true;
}
// The click, when the effects page is showing. True when it was used.
bool st_fclick(const StView& v){
 const int c=st_fcontrol_at(v);
 if(c>=FT_BASE){sts.drag=StDrag::FxParam;sts.mdrag=c;st_fslide(v,c);st_fsay(c);return true;}
 if(c>=0){st_fpress(c);return true;}
 return true;
}

// ---- painting ---------------------------------------------------------------------------------------
void st_fcell(const StFCtl& c,bool enabled,bool compact){
 const mx::Info& in=st_finfo(c.id);
 char t[32];st_fvalue(t,sizeof t,c.id,compact);
 const char* name=c.id==FT_BASE+fx::T_EMIDF?(compact?"Freq":"Mid freq"):in.name;
 const int vw=tu_text_width(st_small,t);
 tu_text(c.r.x,c.r.y+11,st_small,name,0x9fb1bd,c.r.w-vw-6);
 tu_text(c.r.x+c.r.w-vw,c.r.y+11,st_small,t,enabled?0xffffff:0x7f8e98);
 const bool centred=in.kind==mx::K_DB&&in.min<0&&c.id!=FT_BASE+fx::T_GTHR&&c.id!=FT_BASE+fx::T_CTHR;
 st_slider({c.r.x,c.r.y+13,c.r.w,10},st_fslot(c.id),in.count-1,enabled?0x5d8aa0:0x3a4a55,centred);
}
void paint_trackfx(const StView& v){
 const StFGeo g=st_fgeo(v);auto& x=st_strip();auto& b=st_song.bus;
 tu_clip_box(g.area.x,g.area.y,g.area.w,g.area.h,0x1b252d);
 static const char* titles[st_fpanels]={"Gate","EQ","Compressor","Sends","Reverb","Delay"};
 static const char* full[st_fpanels]={"Noise gate","EQ, 3 bands","Compressor","Sends","Reverb (all tracks)","Delay (all tracks)"};
 for(int i=0;i<st_fpanels;++i){
  const TuRect p=g.panel[i];
  tu_clip_box(p.x,p.y,p.w,p.h,i>=4?0x1f2a3a:0x202d36);tu_clip_box(p.x,p.y,p.w,22,i>=4?0x2b3a55:0x2b3d4a);
  tu_text(p.x+8,p.y+16,st_bold,g.compact||i<3?titles[i]:full[i],0xffffff,i<3?p.w-62:p.w-12);
 }
 st_flay(g,[&](const StFCtl& c){
  const bool hot=st_in(c.r);
  if(c.id>=FT_BASE){
   const int p=c.id-FT_BASE;
   bool on=true;
   if(c.id<FS_BASE){if(p<=fx::T_GREL)on=x.gate_on;else if(p<=fx::T_EHIGH)on=x.eq_on;else if(p<=fx::T_CMAKE)on=x.comp_on;}
   st_fcell(c,on,g.compact);return;
  }
  switch(c.id){
  case FB_PREV:st_face(c.r,0x354452,hot);st_triangle(c.r.x+8,c.r.y+8,13,true,0xffffff);return;
  case FB_NEXT:st_face(c.r,0x354452,hot);st_triangle(c.r.x+10,c.r.y+8,13,false,0xffffff);return;
  case FB_NAME:{tu_clip_box(c.r.x,c.r.y,c.r.w,c.r.h,0x0c1418);tu_clip_box(c.r.x,c.r.y,4,c.r.h,st_colour(unsigned(sts.track)));
   char t[48]="";studio::cat_num(t,sizeof t,sts.track+1);studio::cat(t,sizeof t,": ");studio::cat(t,sizeof t,st_song.track[sts.track].name);
   st_text_mid(c.r,t,0xffffff,st_bold);return;}
  case FB_CLEAR:st_face(c.r,0x354452,hot);st_text_mid(c.r,g.compact?"Clear":"Clear this track",0xffffff);return;
  case FB_BACK:st_face(c.r,0x3d718a,hot);st_text_mid(c.r,g.compact?"Tracks":"Back to tracks (F)",0xffffff);return;
  case FB_GATE_ON:st_switch(c.r,x.gate_on?"On":"Off",x.gate_on);return;
  case FB_EQ_ON:st_switch(c.r,x.eq_on?"On":"Off",x.eq_on);return;
  case FB_COMP_ON:st_switch(c.r,x.comp_on?"On":"Off",x.comp_on);return;
  default:return;
  }
 });
 // what the gate and compressor are doing right now
 {const TuRect p=g.panel[0];const int y=p.y+28+2*g.step+6;
  if(y+16<=p.y+p.h){const bool shut=x.gate_on&&x.gate_shut;
   tu_clip_box(p.x+8,y+3,10,10,!x.gate_on?0x3a4a55:shut?0xc0392b:0x2e8b57);
   tu_text(p.x+24,y+13,st_small,!x.gate_on?"Off":shut?"Shut":"Open",0x9fb1bd,p.w-32);}
  if(y+60<=p.y+p.h)tu_text(p.x+8,y+40,st_small,g.compact?"Cuts hiss":"Cuts hiss between notes",0x5d7280,p.w-16);}
 {const TuRect p=g.panel[2];const int y=p.y+28+5*g.step+4;
  if(y+12<=p.y+p.h){tu_text(p.x+8,y+9,st_small,"Cut by",0x9fb1bd,60);st_mgr_bar({p.x+70,y+2,p.w-78,7},x.comp_on?x.gr_show:0);}
  x.gr_show=0;}
 {const TuRect p=g.panel[3];int y=p.y+28+2*g.step+10;
  static const char* lines[4]={"How much of this","track goes to the","Reverb and Delay","on the right."};
  for(const char* l:lines){if(y+14>p.y+p.h)break;tu_text(p.x+8,y+11,st_small,l,0x5d7280,p.w-16);y+=15;}}
 {const TuRect p=g.panel[4];const int y=p.y+28+5*g.step+6;
  if(y+14<=p.y+p.h&&!b.val(fx::S_RLEVEL))tu_text(p.x+8,y+11,st_small,"Level is at 0",0xffb4a8,p.w-16);}
 {const TuRect p=g.panel[5];const int y=p.y+28+4*g.step+6;
  if(y+14<=p.y+p.h){char t[48]="";studio::cat_num(t,sizeof t,int64_t(st_song.beat_frames())*b.val(fx::S_DNOTE)/12*1000/48000);studio::cat(t,sizeof t," ms at ");studio::cat_num(t,sizeof t,st_song.bpm);studio::cat(t,sizeof t," BPM");
   tu_text(p.x+8,y+11,st_small,t,0x5d7280,p.w-16);}}
}
