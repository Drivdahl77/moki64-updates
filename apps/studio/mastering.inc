// Moki Studio 0.29.1: the Mastering view. Tab (or the Mastering button) swaps the track lanes for
// the mastering rack: the equalizer (0.29.8: a fader per band), the 3-band compressor, the limiter and the
// loudness meters. The sound itself is apps/studio/master.hpp; this file is the screen.
// Included by studio.inc (inside namespace gui) after its drawing helpers.

namespace mx=studio::mfx;
enum StMId:int{
 MB_ON=200,MB_PREV,MB_PRESET,MB_NEXT,MB_TPREV,MB_TARGET,MB_TNEXT,MB_MATCH,MB_OPENWAV,
 MB_EQ_ON,MB_COMP_ON,MB_LIM_ON,MB_DITHER,MB_SOLO0,MB_SOLO1,MB_SOLO2,
 MP_BASE_ID=300
};
constexpr int MP_BASE=MP_BASE_ID;               // MP_BASE + a parameter: its slider
constexpr uint32_t st_band_colour[mx::band_count]={0xffb74d,0xe57373,0x81c784,0x4fc3f7,0xba68c8};

// ---- where everything goes ------------------------------------------------------------------------------
struct StMGeo{
 TuRect area,head,eq,comp,out,faders;
 TuRect spec;                 // 0.32.0: the spectrum analyzer along the bottom (w 0 when there is no room)
 int eq_gutter,eq_col,eq_rows_y,comp_gutter,comp_col,comp_rows_y,comp_head_y,out_rows_y;
 bool compact,tight;
};
constexpr int st_cell_h=27;                      // a control: its value on one line, the slider under it
StMGeo st_mgeo(const StView& v){
 StMGeo g{};
 g.area={v.x+6,v.lanes,v.w-12,v.status-4-v.lanes};
 g.head={g.area.x,g.area.y,g.area.w,30};
 // 0.32.0: the analyzer gets the bottom 140 pixels when the rack still has 340 above it
 int bh=g.area.h-36;const int by=g.area.y+36,bw=g.area.w;
 if(bh-146>=340){g.spec={g.area.x,g.area.y+g.area.h-140,g.area.w,140};bh-=146;}else g.spec={0,0,0,0};
 const int ew=bw*39/100,cw=bw*36/100,ow=bw-ew-cw-12;
 g.eq={g.area.x,by,ew,bh};g.comp={g.eq.x+ew+6,by,cw,bh};g.out={g.comp.x+cw+6,by,ow,bh};
 g.compact=bw<1100;g.tight=bh<300;
 // equalizer (0.29.8): title, a tall gain fader per band, the column names, then two rows
 // (frequency, Q) of six columns. Column 0 is the low cut, which has a frequency only.
 g.eq_gutter=g.compact?34:44;g.eq_col=(ew-16-g.eq_gutter)/6;
 g.eq_rows_y=by+bh-6-2*st_cell_h;
 g.faders={g.eq.x+8,by+26,ew-16,g.eq_rows_y-18-(by+26)};
 // compressor: title, crossovers, band names with solo and reduction, five rows of three columns
 g.comp_gutter=g.compact?58:66;g.comp_col=(cw-16-g.comp_gutter)/3;
 g.comp_rows_y=by+bh-6-5*st_cell_h;
 g.comp_head_y=g.comp_rows_y-34;
 // limiter and output: five rows, then dither and the meters
 g.out_rows_y=by+26;
 return g;
}
struct StMCtl{int id;TuRect r;};
template<class F> void st_mlay(const StMGeo& g,F f){
 // the header strip
 {int x=g.head.x;const int y=g.head.y,h=28;const bool c=g.compact;
  auto add=[&](int id,int w){f(StMCtl{id,{x,y,w,h}});x+=w+4;};
  add(MB_ON,c?96:150);x+=6;
  add(MB_PREV,24);add(MB_PRESET,c?128:160);add(MB_NEXT,24);x+=6;
  add(MB_TPREV,24);add(MB_TARGET,c?92:178);add(MB_TNEXT,24);
  add(MB_MATCH,c?60:132);x+=6;
  if(x+(c?92:150)<=g.head.x+g.head.w)add(MB_OPENWAV,c?92:150);}
 // section switches, in the title bars
 auto title_switch=[&](const TuRect& p,int id){f(StMCtl{id,{p.x+p.w-50,p.y+3,44,16}});};
 title_switch(g.eq,MB_EQ_ON);title_switch(g.comp,MB_COMP_ON);title_switch(g.out,MB_LIM_ON);
 // equalizer: column 0 is the low cut, 1..5 the bands. Each band's gain is an upright fader;
 // under it its frequency, and its Q (the shelves, Low and High, have no Q).
 for(int col=0;col<6;++col){
  const int x=g.eq.x+8+g.eq_gutter+col*g.eq_col;
  if(col>0)f(StMCtl{MP_BASE+mx::eq_param(col-1,1),{x+2,g.faders.y,g.eq_col-4,g.faders.h}});
  for(int row=0;row<2;++row){
   int p=-1;
   if(col==0){if(row==0)p=mx::P_LOWCUT;}
   else{const int b=col-1;if(row==0)p=mx::eq_param(b,0);else if(b>0&&b<4)p=mx::eq_param(b,2);}
   if(p>=0)f(StMCtl{MP_BASE+p,{x+2,g.eq_rows_y+row*st_cell_h,g.eq_col-4,st_cell_h-2}});
  }
 }
 // compressor: the two crossovers side by side, then the solo switches, then 5 rows x 3 bands
 {const int half=(g.comp.w-16-12)/2;
  f(StMCtl{MP_BASE+mx::P_XLOW,{g.comp.x+8,g.comp.y+26,half,st_cell_h-2}});
  f(StMCtl{MP_BASE+mx::P_XHIGH,{g.comp.x+8+half+12,g.comp.y+26,half,st_cell_h-2}});}
 for(int b=0;b<mx::comp_bands;++b){
  const int x=g.comp.x+8+g.comp_gutter+b*g.comp_col;
  f(StMCtl{MB_SOLO0+b,{x+g.comp_col-26,g.comp_head_y,22,16}});
  for(int row=0;row<5;++row)f(StMCtl{MP_BASE+mx::comp_param(b,row),{x+2,g.comp_rows_y+row*st_cell_h,g.comp_col-4,st_cell_h-2}});
 }
 // limiter and output
 static const int rows[5]={mx::P_INPUT,mx::P_WIDTH,mx::P_LGAIN,mx::P_CEIL,mx::P_LREL};
 const int step=g.tight?st_cell_h:st_cell_h+3;
 for(int i=0;i<5;++i)f(StMCtl{MP_BASE+rows[i],{g.out.x+8,g.out_rows_y+i*step,g.out.w-16,st_cell_h-2}});
 f(StMCtl{MB_DITHER,{g.out.x+8,g.out_rows_y+5*step+2,g.out.w-16,20}});
}
int st_mcontrol_at(const StView& v){int id=-1;st_mlay(st_mgeo(v),[&](const StMCtl& c){if(st_in(c.r))id=c.id;});return id;}
TuRect st_mrect(const StView& v,int id){TuRect r{0,0,0,0};st_mlay(st_mgeo(v),[&](const StMCtl& c){if(c.id==id)r=c.r;});return r;}

// ---- words for values --------------------------------------------------------------------------------------
void st_tenths(char* out,unsigned cap,int t,bool sign){
 if(t<0){studio::cat(out,cap,"-");t=-t;}else if(sign&&t>0)studio::cat(out,cap,"+");
 studio::cat_num(out,cap,t/10);studio::cat(out,cap,".");studio::cat_num(out,cap,t%10);
}
void st_hz_text(char* out,unsigned cap,int hz,bool compact){
 if(hz<1000){studio::cat_num(out,cap,hz);if(!compact)studio::cat(out,cap," Hz");return;}
 const int t=(hz+50)/100;studio::cat_num(out,cap,t/10);
 if(t<100){studio::cat(out,cap,".");studio::cat_num(out,cap,t%10);}
 studio::cat(out,cap,compact?"k":" kHz");
}
void st_mvalue(char* out,unsigned cap,int p,bool compact){
 out[0]=0;const mx::Info& in=mx::info(p);const int v=mx::value(p,st_song.mst.set.v[p]);
 switch(in.unit){
 case mx::U_HZ:if(!v){studio::cat(out,cap,"Off");return;}st_hz_text(out,cap,v,compact);return;
 case mx::U_Q:st_tenths(out,cap,v,false);return;
 case mx::U_RATIO:st_tenths(out,cap,v,false);if(out[studio::len(out)-1]=='0'&&v>=10){out[studio::len(out)-2]=0;}studio::cat(out,cap,":1");return;
 case mx::U_MS10:if(v<100)st_tenths(out,cap,v,false);else studio::cat_num(out,cap,v/10);if(!compact||v<100)studio::cat(out,cap," ms");return;
 case mx::U_MS:if(v>=1000){st_tenths(out,cap,v/100,false);studio::cat(out,cap," s");}else{studio::cat_num(out,cap,v);studio::cat(out,cap," ms");}return;
 default:break;
 }
 if(in.kind==mx::K_PCT){studio::cat_num(out,cap,v);studio::cat(out,cap," %");return;}
 st_tenths(out,cap,v,p!=mx::P_CEIL&&!(p>=mx::P_CT&&p<mx::P_WIDTH&&(p-mx::P_CT)%5==0));
 if(!compact)studio::cat(out,cap," dB");
}
void st_lufs_text(char* out,unsigned cap,int32_t t){out[0]=0;if(t<=-700){studio::cat(out,cap,"--");return;}st_tenths(out,cap,t,false);}
void st_peak_text(char* out,unsigned cap,int32_t q8){
 out[0]=0;if(q8<=0){studio::cat(out,cap,"--");return;}
 st_tenths(out,cap,mx::l2_to_db(mx::log2q16(uint64_t(q8))-23*65536),false);studio::cat(out,cap," dB");
}
// 0.29.4: what the screen worked out last time, kept until a setting changes (a fingerprint of all
// of them), so a repaint during playback does not redo the filter maths. All zero at the start.
struct StMCache{uint32_t preset_key;int preset;bool preset_ok;};
StMCache stc;
uint32_t st_mkey(){
 const auto& s=st_song.mst.set;uint32_t h=2166136261u;
 for(int p=0;p<mx::P_COUNT;++p)h=(h^s.v[p])*16777619u;
 const uint32_t flags=uint32_t(s.on)|uint32_t(s.eq_on)<<1|uint32_t(s.comp_on)<<2|uint32_t(s.lim_on)<<3;h=(h^flags)*16777619u;   // (no brace lists: the kernel has no <initializer_list>)
 return h|1;
}
// Which preset the settings are now, or -1 (changed by hand).
int st_preset_scan();
int st_preset_now(){
 const uint32_t k=st_mkey();
 if(!stc.preset_ok||stc.preset_key!=k){stc.preset=st_preset_scan();stc.preset_key=k;stc.preset_ok=true;}
 return stc.preset;
}
int st_preset_scan(){
 const auto& s=st_song.mst.set;
 for(int n=0;n<mx::preset_count;++n){
  mx::Settings t=s;mx::apply_preset(t,n);
  bool same=true;for(int p=0;p<mx::P_COUNT&&same;++p)if(t.v[p]!=s.v[p])same=false;
  if(same&&t.eq_on==s.eq_on&&t.comp_on==s.comp_on&&t.lim_on==s.lim_on)return n;
 }
 return -1;
}

// ---- doing things ---------------------------------------------------------------------------------------------
void st_mchanged(){st_song.mst.changed=true;st_song.settings_dirty=true;dirty=true;}
void st_mpreset(int dir){
 auto& s=st_song.mst.set;int n=st_preset_now();
 n=n<0?(dir>0?0:mx::preset_count-1):(n+dir+mx::preset_count)%mx::preset_count;
 mx::apply_preset(s,n);s.on=true;st_mchanged();
 char m[200];studio::copy(m,mx::presets()[n].name,sizeof m);studio::cat(m,sizeof m,": ");studio::cat(m,sizeof m,mx::presets()[n].about);st_say(m);
}
// Measure the whole song through the chain, then move the limiter's gain until the loudness is
// on target (a few passes, since the limiter does not answer in a straight line).
void st_match(){
 if(sts.playing)st_stop();
 if(!st_song.song_length()){st_say("There is nothing to measure yet: record, import, or open a WAV file to master.",true);return;}
 auto& s=st_song.mst.set;s.on=true;
 const int32_t target=mx::targets[s.target];
 st_busy("Measuring the loudness of the whole song...");
 int32_t got=st_song.measure_song();int passes=0;
 while(passes<4&&st_song.match_step(target,got)){
  ++passes;char m[80]="Matching the loudness, pass ";studio::cat_num(m,sizeof m,passes+1);studio::cat(m,sizeof m,"...");st_busy(m);
  got=st_song.measure_song();
 }
 st_mchanged();
 char m[220];char a[16],b[16],c[16];st_lufs_text(a,sizeof a,got);st_lufs_text(b,sizeof b,target);
 c[0]=0;st_tenths(c,sizeof c,mx::value(mx::P_LGAIN,s.v[mx::P_LGAIN]),true);
 if(got<=-1000){st_say("The song is silent, so there is no loudness to match.",true);return;}
 const int miss=got-target;
 if(miss<-3){studio::copy(m,"It reaches ",sizeof m);studio::cat(m,sizeof m,a);studio::cat(m,sizeof m," LUFS, short of ");studio::cat(m,sizeof m,b);
  studio::cat(m,sizeof m,": the limiter gain is at its top (+24 dB). Push the compressor's makeup, or choose a quieter target.");st_say(m,true);return;}
 studio::copy(m,"Loudness ",sizeof m);studio::cat(m,sizeof m,a);studio::cat(m,sizeof m," LUFS (target ");studio::cat(m,sizeof m,b);
 studio::cat(m,sizeof m,"), limiter gain ");studio::cat(m,sizeof m,c);studio::cat(m,sizeof m," dB, peak ");
 char pk[16];st_peak_text(pk,sizeof pk,st_song.mst.peak_hold);studio::cat(m,sizeof m,pk);studio::cat(m,sizeof m,". Mix down writes it.");
 st_say(m);log("STUDIO: loudness matched\n");
}
// A finished stereo mix, to master: a new song with its left channel on track 1 (panned hard
// left) and its right on track 2 (hard right), so it plays back exactly as it was.
void st_master_file(const char* path){
 if(sts.playing)st_stop();
#ifdef ST_HAS_WORKER
 if(st_defer(4,path))return;   // 0.66.45: a file on Z: is opened for mastering by the worker, in the background
#endif
 st_busy("Opening for mastering...");
 st_new();
 uint32_t frames[2]{};unsigned channels=1;const char* problem=nullptr;
 for(int c=0;c<2;++c){
  if(c==1&&channels<2)break;
  studio::WavReader r;r.pick=c;uint32_t f=0;bool full=false;
  const char* e=st_read(path,[&](const uint8_t* p,unsigned k){
   return r.feed(p,k,[&](int16_t s){if(f>=studio::max_frames){full=true;return false;}if(s&&!st_song.put(unsigned(c),f,s)){full=true;return false;}++f;return true;})&&!full;
  });
  if(e){st_say(e,true);st_new();return;}
  if(r.state==studio::WavReader::Bad){st_say(r.error,true);st_new();return;}
  channels=r.channels;frames[c]=f;
  if(f>st_song.track[c].length)st_song.track[c].length=f;
  st_song.repeak(unsigned(c),0,st_song.track[c].length);
  if(full)problem=st_song.error?st_song.error:"the file is longer than ten minutes";
 }
 if(!frames[0]){st_say("That file has no sound in it.",true);st_new();return;}
 auto& g=st_song;
 g.drop_undo();
 if(channels>=2){studio::copy(g.track[0].name,"Left",sizeof g.track[0].name);studio::copy(g.track[1].name,"Right",sizeof g.track[1].name);
  g.track[0].pan=-studio::pan_range;g.track[1].pan=studio::pan_range;}
 else studio::copy(g.track[0].name,"Mono",sizeof g.track[0].name);
 for(auto& k:g.track)k.arm=false;
 // the song is named after the file
 {const char* leaf=path;for(const char* p=path;*p;++p)if(*p=='\\'||*p==':')leaf=p+1;
  char base[40];studio::copy(base,leaf,sizeof base);for(char* p=base;*p;++p)if(*p=='.'){*p=0;break;}
  char name[32];st_name_for(name,sizeof name,base);if(name[0])studio::copy(g.name,name,sizeof g.name);}
 g.mst.set.on=true;g.mst.changed=true;g.settings_dirty=true;
 sts.mview=true;sts.cursor=0;sts.view=0;
 char m[220]="Ready to master ";studio::cat(m,sizeof m,g.name);studio::cat(m,sizeof m," (");
 char t[24];studio::time_text(t,sizeof t,frames[0]);studio::cat(m,sizeof m,t);studio::cat(m,sizeof m,channels>=2?", stereo).":", mono).");
 studio::cat(m,sizeof m," Space plays it; B compares with the original; Mix down writes the master.");
 if(problem){studio::cat(m,sizeof m," Cut short: ");studio::cat(m,sizeof m,problem);studio::cat(m,sizeof m,".");}
 st_say(m,problem!=nullptr);log("STUDIO: opened for mastering\n");dirty=true;
}
void st_mpress(int id){
 auto& s=st_song.mst.set;
 switch(id){
 case MB_ON:s.on=!s.on;st_mchanged();st_say(s.on?"Mastering is on: you hear the song through the chain.":"Mastering is off: you hear the plain mix. Press B to switch back and forth.");break;
 case MB_PREV:st_mpreset(-1);break;
 case MB_PRESET:case MB_NEXT:st_mpreset(1);break;
 case MB_TPREV:case MB_TNEXT:case MB_TARGET:
  s.target=uint8_t((s.target+(id==MB_TPREV?6:1))%7);st_song.settings_dirty=true;
  {char m[120]="Loudness target: ";studio::cat(m,sizeof m,mx::target_names[s.target]);studio::cat(m,sizeof m,". Match loudness sets the limiter to reach it.");st_say(m);}break;
 case MB_MATCH:st_match();break;
 case MB_OPENWAV:st_open_prompt(StPrompt::Master,st_b_ready()?"B:\\":"C:\\");break;
 case MB_EQ_ON:s.eq_on=!s.eq_on;st_mchanged();break;
 case MB_COMP_ON:s.comp_on=!s.comp_on;st_mchanged();break;
 case MB_LIM_ON:s.lim_on=!s.lim_on;st_mchanged();
  if(!s.lim_on)st_say("The limiter is off: peaks can now go over full scale and be clipped.",true);break;
 case MB_DITHER:s.dither=!s.dither;st_mchanged();break;
 case MB_SOLO0:case MB_SOLO1:case MB_SOLO2:{const int b=id-MB_SOLO0;s.solo=int8_t(s.solo==b?-1:b);st_mchanged();
  if(s.solo>=0){char m[120]="Hearing only the ";studio::cat(m,sizeof m,mx::comp_names[b]);studio::cat(m,sizeof m," band of the compressor. Click S again to hear them all.");st_say(m);}break;}
 default:break;
 }
 dirty=true;
}
// Set a slider from where the pointer is along it (Ctrl puts it back to its starting value).
// 0.29.8: an upright fader (taller than it is wide) goes by the pointer's height instead.
inline bool st_upright(const TuRect& r){return r.h>2*st_cell_h;}
inline TuRect st_fader_track(const TuRect& r){return {r.x+r.w/2-3,r.y+20,6,r.h-28};}
void st_mslide(const StView& v,int p){
 const TuRect r=st_mrect(v,MP_BASE+p);if(r.w<=0)return;
 const mx::Info& in=mx::info(p);
 if(st_upright(r)){
  const TuRect t=st_fader_track(r);const int span=t.h-1>0?t.h-1:1;
  const int idx=key_ctrl?in.def:studio::clamp(int((int64_t(t.y+t.h-1-pointer_y)*(in.count-1)*2+span)/(2*span)),0,in.count-1);
  if(st_song.mst.set.v[p]!=idx){st_song.mst.set.v[p]=uint8_t(idx);st_mchanged();}
  return;
 }
 const TuRect s{r.x,r.y+13,r.w,10};
 int idx=key_ctrl?in.def:studio::clamp(int(int64_t(pointer_x-s.x-4)*(in.count-1)/(s.w-8>0?s.w-8:1)),0,in.count-1);
 if(pointer_x-s.x-4>=s.w-8)idx=in.count-1;
 if(st_song.mst.set.v[p]!=idx){st_song.mst.set.v[p]=uint8_t(idx);st_mchanged();}
}
// ---- painting --------------------------------------------------------------------------------------------------
void st_mpanel(const TuRect& p,const char* title){
 tu_clip_box(p.x,p.y,p.w,p.h,0x202d36);tu_clip_box(p.x,p.y,p.w,22,0x2b3d4a);
 tu_text(p.x+8,p.y+16,st_bold,title,0xffffff,p.w-70);
}
void st_switch(const TuRect& r,const char* text,bool on,uint32_t onc=0x2e8b57){
 tu_clip_box(r.x,r.y,r.w,r.h,on?onc:0x1d2830);st_text_mid(r,text,on?0xffffff:0x9fb1bd);
}
void st_mcell(const StMCtl& c,bool compact,bool enabled){
 const int p=c.id-MP_BASE;const mx::Info& in=mx::info(p);
 char t[32];st_mvalue(t,sizeof t,p,compact);
 const bool row_style=c.r.w>=120;               // wide ones: name on the left, value on the right
 if(row_style){
  tu_text(c.r.x,c.r.y+11,st_small,in.name,0x9fb1bd,c.r.w/2);
  tu_text(c.r.x+c.r.w-tu_text_width(st_small,t),c.r.y+11,st_small,t,enabled?0xffffff:0x7f8e98);
 }else st_text_mid({c.r.x,c.r.y,c.r.w,13},t,enabled?0xffffff:0x7f8e98);
 const bool centred=in.kind==mx::K_DB&&in.min<0&&p!=mx::P_CEIL&&!(p>=mx::P_CT&&p<mx::P_WIDTH);
 st_slider({c.r.x,c.r.y+13,c.r.w,10},st_song.mst.set.v[p],in.count-1,enabled?0x5d8aa0:0x3a4a55,centred);
}
void st_mgr_bar(const TuRect& r,int32_t l2){          // gain reduction: red from the right, 0..20 dB
 tu_clip_box(r.x,r.y,r.w,r.h,0x0c1418);
 int db10=mx::l2_to_db(l2);if(db10<0)db10=0;if(db10>200)db10=200;
 const int n=r.w*db10/200;if(n>0)tu_clip_box(r.x+r.w-n,r.y,n,r.h,0xe0574a);
}
// 0.29.8: the equalizer's faders, one per band, with a dB scale (0, +-6, +-12) across them.
int st_fader_y(const TuRect& t,int idx,int count){return t.y+t.h-1-int(int64_t(idx)*(t.h-1)/(count>1?count-1:1));}
void st_paint_eq_scale(const StMGeo& g){
 const TuRect c=g.faders;if(c.h<40)return;
 tu_clip_box(c.x,c.y,c.w,c.h,0x0f171d);
 const int p0=mx::eq_param(0,1);const mx::Info& in=mx::info(p0);
 const TuRect t=st_fader_track({c.x,c.y,10,c.h});
 static const int marks[5]={120,60,0,-60,-120};                 // tenths of a dB
 for(int m:marks){
  const int y=st_fader_y(t,mx::index_of(p0,m),in.count);
  tu_clip_box(c.x+g.eq_gutter-6,y,c.w-g.eq_gutter+6,1,m?0x1d2a33:0x34495a);
  char s[8]="";if(m>0)studio::cat(s,sizeof s,"+");studio::cat_num(s,sizeof s,m/10);
  tu_text(c.x+2,y+4,st_small,s,0x5d7280,g.eq_gutter+4);
 }
}
void st_mfader(const StMCtl& c,int band,bool enabled){
 const int p=c.id-MP_BASE;const mx::Info& in=mx::info(p);const int idx=st_song.mst.set.v[p];
 char t[32];st_mvalue(t,sizeof t,p,true);
 st_text_mid({c.r.x,c.r.y+2,c.r.w,13},t,enabled?0xffffff:0x7f8e98);
 const TuRect tr=st_fader_track(c.r);
 tu_clip_box(tr.x,tr.y,tr.w,tr.h,0x0c1418);
 const int y0=st_fader_y(tr,in.def,in.count),y=st_fader_y(tr,idx,in.count);
 const uint32_t ink=enabled?st_band_colour[band]:0x3a4a55;
 if(y<y0)tu_clip_box(tr.x+1,y,tr.w-2,y0-y,ink);else if(y>y0)tu_clip_box(tr.x+1,y0,tr.w-2,y-y0,ink);   // from 0 dB to the knob
 const int kw=c.r.w-10<36?c.r.w-10:36;
 tu_clip_box(c.r.x+(c.r.w-kw)/2,y-5,kw,11,0xdfe6ea);tu_clip_box(c.r.x+(c.r.w-kw)/2,y-1,kw,3,enabled?st_band_colour[band]:0x4a5a66);
 tu_clip_box(c.r.x+(c.r.w-kw)/2,y+5,kw,1,0x7f8e98);
}
// The compressor's three curves, level in against level out (-48..0 dB), in the band colours,
// over the straight line of no change. Drawn in the room between the crossovers and the bands.
constexpr uint32_t st_comp_colour[mx::comp_bands]={0xffb74d,0x81c784,0x4fc3f7};
TuRect st_transfer_rect(const StMGeo& g){
 const int top=g.comp.y+26+st_cell_h+6,bottom=g.comp_head_y-8;
 return {g.comp.x+8+g.comp_gutter,top,g.comp.w-16-g.comp_gutter,bottom-top};
}
void st_paint_transfer(const StMGeo& g){
 const TuRect r=st_transfer_rect(g);if(r.h<56||r.w<80)return;
 auto& m=st_song.mst;if(m.changed)m.design_all();
 const int side=r.h<r.w?r.h:r.w;const TuRect q{r.x+(r.w-side)/2,r.y,side,side};
 tu_clip_box(q.x,q.y,q.w,q.h,0x0f171d);
 for(int d=1;d<4;++d){tu_clip_box(q.x+q.w*d/4,q.y,1,q.h,0x1a252d);tu_clip_box(q.x,q.y+q.h*d/4,q.w,1,0x1a252d);}
 for(int i=0;i<side;++i)tu_mix(q.x+i,q.y+side-1-i,0x5d7280,160);                  // no change
 const bool on=m.set.on&&m.set.comp_on;
 for(int b=mx::comp_bands-1;b>=0;--b){
  if(m.set.solo>=0&&m.set.solo!=b)continue;
  const int mk=mx::value(mx::comp_param(b,4),m.set.v[mx::comp_param(b,4)]);
  int prev=-1;
  for(int i=0;i<side;++i){
   const int in=-480+i*480/(side-1);                                                // tenths of a dB
   const int out=in-mx::l2_to_db(m.computer(b,mx::db_to_l2(in)+23*65536))+mk;
   int y=q.y+side-1-int(int64_t(out+480)*(side-1)/480);if(y<q.y)y=q.y;if(y>q.y+side-1)y=q.y+side-1;
   if(prev<0)prev=y;const int a=prev<y?prev:y,c=prev<y?y:prev;
   tu_clip_box(q.x+i,a,1,c-a+1,on?st_comp_colour[b]:0x5d6a74);prev=y;
  }
 }
 tu_text(r.x-g.comp_gutter,q.y+12,st_small,"Curve",0x9fb1bd,g.comp_gutter-4);
 tu_text(r.x-g.comp_gutter,q.y+26,st_small,"in > out",0x5d7280,g.comp_gutter-4);
 tu_text(q.x+q.w-tu_text_width(st_small,"-48 .. 0 dB")-3,q.y+q.h-4,st_small,"-48 .. 0 dB",0x5d7280);
}
// 0.32.0: the spectrum analyzer: 31 bars of lights, a third of an octave each, with a cap that
// stays at the top for a moment. Green, then yellow from -18 dB, red from -6 dB.
struct StSpec{int16_t shown[studio::Spectrum::bands],cap[studio::Spectrum::bands];uint8_t hold[studio::Spectrum::bands];bool ready;};
StSpec sts_spec{};
void st_paint_spectrum(const TuRect& r){
 auto& sp=st_song.spec;sp.on=true;
 if(!sts_spec.ready){for(int b=0;b<studio::Spectrum::bands;++b){sts_spec.shown[b]=sts_spec.cap[b]=-900;sts_spec.hold[b]=0;}sts_spec.ready=true;}
 tu_clip_box(r.x,r.y,r.w,r.h,0x121a20);tu_clip_box(r.x,r.y,r.w,22,0x2b3d4a);
 tu_text(r.x+8,r.y+16,st_bold,"Spectrum",0xffffff,120);
 tu_text(r.x+100,r.y+16,st_small,"what leaves the studio, deep bass on the left to treble on the right",0x9fb1bd,r.w-110);
 const int gutter=34,left=r.x+gutter,top=r.y+28,bottom=r.y+r.h-18,cols=studio::Spectrum::bands;
 const int cw=(r.w-gutter-8)/cols,seg=5,segs=(bottom-top)/seg;
 // dB scale: 0 at the top, -60 at the bottom
 static const int marks[4]={0,-20,-40,-60};
 for(int m:marks){const int y=bottom-int(int64_t(600+m*10)*segs/600)*seg;char t[8]="";studio::cat_num(t,sizeof t,m);tu_text(r.x+4,y+5,st_small,t,0x5d7280,gutter-6);}
 for(int b=0;b<cols;++b){
  const int32_t now=sp.take(b);
  int16_t& sh=sts_spec.shown[b];sh=int16_t(now>sh-15?now:sh-15);            // up at once, down 1.5 dB a look
  int16_t& cap=sts_spec.cap[b];uint8_t& hold=sts_spec.hold[b];
  if(sh>=cap){cap=sh;hold=30;}else if(hold)--hold;else cap=int16_t(cap-6>sh?cap-6:sh);
  const int x=left+b*cw;
  const int lit=int(int64_t(sh+600)*segs/600),top_cap=int(int64_t(cap+600)*segs/600);
  for(int i=0;i<segs;++i){
   const int db=-600+(i+1)*600/segs;                                       // the top of this light, tenths of dB
   const uint32_t on=db>-60?0xe53935:db>-180?0xfdd835:0x43a047,off=db>-60?0x3a1d1d:db>-180?0x38351c:0x1b3320;
   const bool l=i<lit||(i==top_cap-1&&cap>-600);
   tu_clip_box(x+1,bottom-(i+1)*seg+1,cw-2,seg-1,l?on:off);
  }
 }
 // a few frequencies under the bars
 static const struct{int band;const char* t;}labels[]={{2,"32"},{5,"63"},{8,"125"},{11,"250"},{14,"500"},{17,"1k"},{20,"2k"},{23,"4k"},{26,"8k"},{29,"16k"}};
 for(const auto& l:labels){const int x=left+l.band*cw+cw/2-tu_text_width(st_small,l.t)/2;tu_text(x,r.y+r.h-4,st_small,l.t,0x7f9aa8);}
}
void paint_mastering(const StView& v){
 const StMGeo g=st_mgeo(v);auto& m=st_song.mst;auto& s=m.set;
 tu_clip_box(g.area.x,g.area.y,g.area.w,g.area.h,0x1b252d);
 if(g.spec.w)st_paint_spectrum(g.spec);
 const int preset=st_preset_now();
 // the header strip
 st_mlay(g,[&](const StMCtl& c){
  const bool hot=st_in(c.r);
  switch(c.id){
  case MB_ON:st_face(c.r,s.on?0x2f7f4e:0x6a3a32,hot);st_text_mid(c.r,s.on?(g.compact?"Mastering":"Mastering: on"):(g.compact?"Bypassed":"Mastering: off"),0xffffff,st_bold);return;
  case MB_PREV:case MB_TPREV:st_face(c.r,0x354452,hot);st_triangle(c.r.x+8,c.r.y+8,13,true,0xffffff);return;
  case MB_NEXT:case MB_TNEXT:st_face(c.r,0x354452,hot);st_triangle(c.r.x+10,c.r.y+8,13,false,0xffffff);return;
  case MB_PRESET:tu_clip_box(c.r.x,c.r.y,c.r.w,c.r.h,0x0c1418);st_text_mid(c.r,preset>=0?mx::presets()[preset].name:"Custom",0xffffff);return;
  case MB_TARGET:{tu_clip_box(c.r.x,c.r.y,c.r.w,c.r.h,0x0c1418);
   char t[40];if(g.compact){t[0]=0;st_lufs_text(t,sizeof t,mx::targets[s.target]);studio::cat(t,sizeof t," LUFS");}else studio::copy(t,mx::target_names[s.target],sizeof t);
   st_text_mid(c.r,t,0x9fe3a6);return;}
  case MB_MATCH:st_face(c.r,0x3d718a,hot);st_text_mid(c.r,g.compact?"Match":"Match loudness",0xffffff);return;
  case MB_OPENWAV:st_face(c.r,0x354452,hot);st_text_mid(c.r,g.compact?"Open WAV":"Open WAV to master",0xffffff);return;
  default:return;
  }
 });
 const bool live=s.on;
 // equalizer
 st_mpanel(g.eq,"Equalizer");
 st_paint_eq_scale(g);
 {static const char* full[6]={"Low cut","Low","Low mid","Mid","High mid","High"};
  static const char* brief[6]={"Cut","Low","LMid","Mid","HMid","High"};
  const bool c=g.eq_col<64;
  for(int col=0;col<6;++col){const int x=g.eq.x+8+g.eq_gutter+col*g.eq_col;const char* t=c?brief[col]:full[col];
   tu_text(x+(g.eq_col-tu_text_width(st_small,t))/2,g.eq_rows_y-6,st_small,t,0x9fb1bd,g.eq_col);
   tu_clip_box(x+4,g.eq_rows_y-3,g.eq_col-8,2,col?st_band_colour[col-1]:0x7f8e98);}
  static const char* names[2]={"Freq","Q"};
  for(int row=0;row<2;++row)tu_text(g.eq.x+8,g.eq_rows_y+row*st_cell_h+11,st_small,names[row],0x9fb1bd,g.eq_gutter-2);}
 // compressor
 st_mpanel(g.comp,g.compact?"Compressor":"Compressor, 3 bands");
 for(int b=0;b<mx::comp_bands;++b){
  const int x=g.comp.x+8+g.comp_gutter+b*g.comp_col;
  tu_text(x+2,g.comp_head_y+12,st_bold,mx::comp_names[b],0xffffff,g.comp_col-30);
  st_mgr_bar({x+2,g.comp_head_y+20,g.comp_col-4,6},m.gr_show[b]);
 }
 tu_text(g.comp.x+8,g.comp_head_y+26,st_small,"Cut by",0x9fb1bd,g.comp_gutter-2);
 st_paint_transfer(g);
 for(int b=0;b<mx::comp_bands;++b)m.gr_show[b]=0;
 {static const char* names[5]={"Threshold","Ratio","Attack","Release","Makeup"};
  static const char* brief[5]={"Thresh","Ratio","Attack","Release","Makeup"};
  for(int row=0;row<5;++row)tu_text(g.comp.x+8,g.comp_rows_y+row*st_cell_h+11,st_small,g.compact?brief[row]:names[row],0x9fb1bd,g.comp_gutter-2);}
 // limiter and output
 st_mpanel(g.out,g.compact?"Limiter":"Limiter and output");
 // the controls themselves
 st_mlay(g,[&](const StMCtl& c){
  if(c.id>=MP_BASE){
   const int p=c.id-MP_BASE;
   const bool on=live&&(p<=mx::P_EQQ+12?s.eq_on||p==mx::P_INPUT:p<mx::P_WIDTH?s.comp_on:p==mx::P_WIDTH||s.lim_on);
   if(p>=mx::P_EQF&&p<mx::P_XLOW&&(p-mx::P_EQF)%3==1){st_mfader(c,(p-mx::P_EQF)/3,on);return;}   // 0.29.8
   st_mcell(c,g.compact||c.r.w<70,on);return;
  }
  switch(c.id){
  case MB_EQ_ON:st_switch(c.r,s.eq_on?"On":"Off",s.eq_on);return;
  case MB_COMP_ON:st_switch(c.r,s.comp_on?"On":"Off",s.comp_on);return;
  case MB_LIM_ON:st_switch(c.r,s.lim_on?"On":"Off",s.lim_on);return;
  case MB_SOLO0:case MB_SOLO1:case MB_SOLO2:st_switch(c.r,"S",s.solo==c.id-MB_SOLO0,0xc79100);return;
  case MB_DITHER:{const TuRect b{c.r.x,c.r.y+3,14,14};tu_clip_box(b.x,b.y,b.w,b.h,s.dither?0x3d8fd1:0x0c1418);
   if(s.dither){tu_clip_box(b.x+3,b.y+7,3,3,0xffffff);tu_clip_box(b.x+5,b.y+9,3,2,0xffffff);tu_clip_box(b.x+7,b.y+4,2,6,0xffffff);tu_clip_box(b.x+9,b.y+3,2,3,0xffffff);}
   tu_text(c.r.x+20,c.r.y+15,st_small,g.compact?"Dither":"Dither to 16 bits",0xd5e0e6,c.r.w-20);return;}
  default:return;
  }
 });
 // meters: limiter reduction, loudness, peak
 {const TuRect d=st_mrect(v,MB_DITHER);int y=d.y+d.h+8;const int x=g.out.x+8,w=g.out.w-16;
  const int bottom=g.out.y+g.out.h-4;
  if(y+12<=bottom){tu_text(x,y+9,st_small,"Limiter",0x9fb1bd,w/2);st_mgr_bar({x+w/2,y+2,w/2,7},m.lim_show);m.lim_show=0;y+=16;}
  char a[16],b[16],c[16],p[16];
  st_lufs_text(a,sizeof a,m.loud.momentary);st_lufs_text(b,sizeof b,m.loud.short_term);st_lufs_text(c,sizeof c,m.loud.integrated());st_peak_text(p,sizeof p,m.peak_hold);
  const tuey::Style big=tuey::with_size(tuey::default_style|tuey::st_bold,g.tight?1:2);
  if(y+20<=bottom){
   tu_text(x,y+13,st_small,"Loudness",0x9fb1bd,w/2);
   char t[24];studio::copy(t,c,sizeof t);studio::cat(t,sizeof t," LUFS");
   const int32_t tg=mx::targets[s.target],in=m.loud.integrated();
   const uint32_t ink=in<=-700?0x9fb1bd:(in-tg<=10&&in-tg>=-10)?0x9fe3a6:0xffd54f;
   tu_text(x+w-tu_text_width(big,t),y+(g.tight?13:16),big,t,ink,w/2+20);y+=g.tight?18:24;}
  if(y+14<=bottom){char t[64]="Now ";studio::cat(t,sizeof t,a);studio::cat(t,sizeof t,"  3 s ");studio::cat(t,sizeof t,b);
   tu_text(x,y+11,st_small,t,0x9fb1bd,w);y+=15;}
  if(y+14<=bottom){char t[40]="Peak ";studio::cat(t,sizeof t,p);
   const bool over=m.peak_hold>=mx::full-256;
   tu_text(x,y+11,st_small,t,over?0xff8a80:0x9fb1bd,w);y+=15;}
  // the last 30 seconds of loudness, against the target (a band 1 LU either side)
  const TuRect h{x,y+6,w,bottom-y-8};
  if(h.h>=56){
   const auto& L=m.loud;const int32_t tg=mx::targets[s.target];
   tu_clip_box(h.x,h.y,h.w,h.h,0x0f171d);
   auto yof=[&](int32_t t){int yy=h.y+int(int64_t(-t)*(h.h-1)/360);return yy<h.y?h.y:yy>h.y+h.h-1?h.y+h.h-1:yy;};   // 0 .. -36 LUFS
   for(int l=-60;l>=-300;l-=60)tu_clip_box(h.x,yof(l*1),h.w,1,0x1a252d);
   {const int a=yof(tg+10),b=yof(tg-10);tu_clip_box(h.x,a,h.w,b-a+1,0x1d3a2a);tu_clip_box(h.x,yof(tg),h.w,1,0x3f8a5a);}
   for(int i=0;i<L.hist_n&&i<h.w;++i){
    const int32_t v=L.hist[(L.hist_head+L.history-1-i)%L.history];if(v<=-360)continue;
    const int px=h.x+h.w-1-i*h.w/L.history;const int yy=yof(v);
    tu_clip_box(px,yy,h.w/L.history>1?h.w/L.history:1,h.y+h.h-yy,v>tg+10?0xffd54f:0x4fa3c7);
   }
   tu_text(h.x+3,h.y+12,st_small,"Last 30 s",0x5d7280);
   char t[16];st_lufs_text(t,sizeof t,tg);tu_text(h.x+h.w-tu_text_width(st_small,t)-3,yof(tg)-3,st_small,t,0x6fbf8a);
  }
 }
}

// ---- 0.66.4: Mix down's loudness strip: how loud the mix will be, with a gauge against the target --------------------
// The number is the whole song's integrated loudness (EBU R128 LUFS) measured through the same chain Mix down writes,
// so every song mixed to the same target comes out at the same loudness.
void st_draw_mix_strip(const StView& v){
 const TuRect S=st_ex_strip(v);
 const int32_t target=mx::targets[st_song.mst.set.target];
 tu_clip_box(S.x,S.y,S.w,S.h,0x1b2731);
 const tuey::Style big=tuey::with_size(tuey::default_style|tuey::st_bold,3);
 char num[24];num[0]=0;
 if(sts.mix_valid&&sts.mix_lufs>-700)st_lufs_text(num,sizeof num,sts.mix_lufs);else studio::copy(num,"--",sizeof num);
 const bool have=sts.mix_valid&&sts.mix_lufs>-700;
 const int32_t diff=sts.mix_lufs-target;
 const uint32_t ink=!have?0x9fb1bd:(diff>=-5&&diff<=5)?0x9fe3a6:0xffd54f;
 tu_text(S.x+10,S.y+28,big,num,ink,140);
 {char t[48]="LUFS";if(have){studio::cat(t,sizeof t,"   Peak ");char pk[16];st_peak_text(pk,sizeof pk,sts.mix_peak);studio::cat(t,sizeof t,pk);}
  tu_text(S.x+10,S.y+47,st_small,t,0x9fb1bd,146);}
 // the gauge: -30 to -6 LUFS
 const int gx=S.x+160,gw=S.w-160-256;
 if(gw>=80){
  const int gy=S.y+10,gh=12;
  auto xof=[&](int32_t t){int c=t<-300?-300:t>-60?-60:t;return gx+int(int64_t(c+300)*(gw-1)/240);};
  struct Zone{int32_t from;uint32_t colour;};
  static const Zone zones[5]={{-300,0x28506f},{-230,0x2a6f78},{-180,0x2f7a4c},{-130,0x8a7a2e},{-100,0x8a3f33}};
  for(int z=0;z<5;++z){const int a=xof(zones[z].from),b=z<4?xof(zones[z+1].from):gx+gw;tu_clip_box(a,gy,b-a,gh,zones[z].colour);}
  if(have){const int cx=xof(sts.mix_lufs);for(int z=0;z<5;++z){const int a=xof(zones[z].from),b=z<4?xof(zones[z+1].from):gx+gw;const int e=b<cx+1?b:cx+1;if(e>a){
    const uint32_t c=zones[z].colour;const uint32_t bright=((((c>>16)&255)*2)>255?255:(((c>>16)&255)*2))<<16|((((c>>8)&255)*2)>255?255:(((c>>8)&255)*2))<<8|((c&255)*2>255?255:(c&255)*2);
    tu_clip_box(a,gy,e-a,gh,bright);}}}
  // the target: a white line with its number; the mix: a marker
  const int tx=xof(target);tu_clip_box(tx,gy-4,2,gh+8,0xffffff);
  {char t[16];st_lufs_text(t,sizeof t,target);const int tw=tu_text_width(st_small,t);int lx=tx+1-tw/2;if(lx<gx)lx=gx;if(lx+tw>gx+gw)lx=gx+gw-tw;tu_text(lx,gy+gh+13,st_small,t,0xffffff);}
  if(have){const int cx=xof(sts.mix_lufs);tu_clip_box(cx-1,gy-3,3,gh+6,0xffd54f);tu_clip_box(cx-3,gy-5,7,3,0xffd54f);}
  // in words
  char m[120];m[0]=0;
  if(!have)studio::copy(m,sts.mix_valid?"The mix is silent.":"Click Measure to see how loud this mix will be.",sizeof m);
  else if(diff>=-5&&diff<=5)studio::copy(m,"On target. Songs mixed to this target come out equally loud.",sizeof m);
  else{const int32_t d=diff<0?-diff:diff;st_tenths(m,sizeof m,d,false);studio::cat(m,sizeof m,diff<0?" LU quieter than the target":" LU louder than the target");studio::cat(m,sizeof m,". Match loudness fixes it.");}
  tu_text(gx,S.y+S.h-5,st_small,m,have&&!(diff>=-5&&diff<=5)?0xffd54f:0x9fb1bd,gw);
 }
 const TuRect a=st_ex_measure(v),b=st_ex_match(v),c=st_ex_target(v);
 st_face(a,0x354452,st_in(a));st_text_mid(a,"Measure",0xffffff);
 st_face(b,0x3d718a,st_in(b));st_text_mid(b,"Match loudness",0xffffff);
 char t[60]="Target: ";studio::cat(t,sizeof t,mx::target_names[st_song.mst.set.target]);
 st_face(c,0x354452,st_in(c));st_text_mid(c,t,0xffffff);
}
// true when the click was on the strip's buttons
bool st_mix_strip_click(const StView& v){
 if(st_in(st_ex_measure(v))){st_mix_measure();dirty=true;return true;}
 if(st_in(st_ex_match(v))){
  st_match();
  if(st_song.mst.loud.integrated()>-700||sts.mix_valid){sts.mix_lufs=st_song.mst.loud.integrated();sts.mix_peak=st_song.mst.peak_hold;sts.mix_valid=true;}
  dirty=true;return true;}
 if(st_in(st_ex_target(v))){auto& s=st_song.mst.set;s.target=uint8_t((s.target+1)%7);st_mchanged();
  char m[120]="Loudness target: ";studio::cat(m,sizeof m,mx::target_names[s.target]);studio::cat(m,sizeof m,". Match loudness moves the mix to it.");st_say(m);return true;}
 return false;
}
