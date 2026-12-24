#include "accounts_core.inc"
// The Player (0.60.0): plays WAV music from the person's own MUSIC folder, the shared MUSIC folder, or the Dell
// (Z:). Included inside namespace gui by kernel/desktop.inc, after calc.inc. The sound engine is hdax::pl_* in
// kernel/hda.inc (the same one the PLAY command uses); this file is the window and the playlist.
// The music keeps playing when the window is closed; player_tick() runs from the desktop loop either way.
extern "C" const uint8_t player_icon_48[],player_icon_16[];

constexpr int pl_row=30,pl_sb=14,pl_panel=120,pl_max=96,pl_name=64,pl_path=200;
struct PlItem{char name[pl_name];bool dir;uint32_t size;};
struct PlayerWin{
 int tab=0;char folder[pl_path]{},root[pl_path]{};
 PlItem items[pl_max];int n=0,sel=-1,top=0;
 int hover=-1,hover_control=-1;TuClick click{};
 char note[120]{};
 char qfolder[pl_path]{};char qnames[pl_max][pl_name];int qn=0,qat=-1;   // what Next and Previous walk through
 char playing[pl_name]{};
 int output=0;                                   // 0 Auto, 1 Speaker, 2 Headphones (the Sound button)
 bool loaded=false;unsigned shown_second=0xffffffffu;int shown_state=-1;
};
PlayerWin plw{};

bool pl_is_wav(const char* s){
 const size_t n=jfs::length(s);
 return n>4&&s[n-4]=='.'&&jfs::fold(s[n-3])=='W'&&jfs::fold(s[n-2])=='A'&&jfs::fold(s[n-1])=='V';
}
#ifndef MOKI_USERLAND   // 0.66.62: the old built-in Player is not in the kernel any more (host tests still build it)
void pl_join(const char* folder,const char* name,char* out,size_t cap){
 copystr(out,folder,cap);
 const size_t n=jfs::length(out);
 if(n&&out[n-1]!='\\')append(out,cap,"\\");
 append(out,cap,name);
}
void pl_tab_root(int tab,char* out,size_t cap){
 if(tab==0){
  if(session.in){accounts::home_path(session.name,out,cap);append(out,cap,"\\MUSIC");}
  else copystr(out,"C:\\MUSIC",cap);
 }else if(tab==1)copystr(out,"C:\\SHARED\\MUSIC",cap);
 else copystr(out,"Z:\\",cap);
}
bool pl_is_z(){return plw.folder[0]=='Z'||plw.folder[0]=='z';}
// Reads the folder in plw.folder into the list: folders first, then the .wav files, each in name order.
void pl_load(){
 plw.n=0;plw.sel=-1;plw.top=0;plw.note[0]=0;plw.loaded=true;
 auto add=[&](const char* name,bool dir,uint32_t size)->bool{
  if(plw.n>=pl_max||name[0]=='.')return true;
  if(!dir&&!pl_is_wav(name))return true;
  PlItem& it=plw.items[plw.n++];copystr(it.name,name,sizeof it.name);it.dir=dir;it.size=size;return true;
 };
 if(pl_is_z()){
  if(!z_mounted())copystr(plw.note,"Z: is not connected. In the Console, type SMB MOUNT Z: to connect to the Dell.",sizeof plw.note);
  else if(!b_list(plw.folder,add))copystr(plw.note,"Could not read that folder on Z:.",sizeof plw.note);
 }else if(is_b_path(plw.folder)){
  if(!b_list(plw.folder,add))copystr(plw.note,"There is no thumb drive in B:.",sizeof plw.note);
 }else{
  const int id=filesystem.mounted?filesystem.resolve(plw.folder):-1;
  if(id<0||filesystem.entries()[id].kind!=2)copystr(plw.note,"That folder is not there yet. Make it in Files and put .wav songs in it.",sizeof plw.note);
  else for(unsigned i=1;i<jfs::capacity;++i){const auto& e=filesystem.entries()[i];if(e.kind&&e.parent==unsigned(id))add(e.name,e.kind==2,uint32_t(e.size>0xffffffffull?0xffffffffull:e.size));}
 }
 for(int i=1;i<plw.n;++i){   // insertion sort: folders first, then by name
  PlItem t=plw.items[i];int j=i-1;
  auto before=[&](const PlItem& a,const PlItem& b){
   if(a.dir!=b.dir)return a.dir;
   for(size_t k=0;;++k){const char x=jfs::fold(a.name[k]),y=jfs::fold(b.name[k]);if(x!=y)return x<y;if(!x)return false;}
  };
  while(j>=0&&before(t,plw.items[j])){plw.items[j+1]=plw.items[j];--j;}
  plw.items[j+1]=t;
 }
 dirty=true;
}
void pl_select_tab(int tab){
 plw.tab=tab;pl_tab_root(tab,plw.root,sizeof plw.root);copystr(plw.folder,plw.root,sizeof plw.folder);pl_load();
}
bool pl_at_root(){return jfs::length(plw.folder)<=jfs::length(plw.root);}
void pl_up(){
 if(pl_at_root())return;
 size_t n=jfs::length(plw.folder);
 while(n&&plw.folder[n-1]=='\\')--n;
 while(n&&plw.folder[n-1]!='\\')--n;
 if(n&&plw.folder[n-1]=='\\'&&n>3)--n;
 plw.folder[n]=0;
 if(jfs::length(plw.folder)<jfs::length(plw.root))copystr(plw.folder,plw.root,sizeof plw.folder);
 pl_load();
}
void pl_enter(int k){
 if(k<0||k>=plw.n||!plw.items[k].dir)return;
 char p[pl_path];pl_join(plw.folder,plw.items[k].name,p,sizeof p);
 if(jfs::length(p)+1>=sizeof plw.folder)return;
 copystr(plw.folder,p,sizeof plw.folder);pl_load();
}

// ---- playing -----------------------------------------------------------------------------------------------
// Starts queue entry i (the queue is the list of songs in the folder where the person started playing).
bool pl_play_queue(int i){
 if(i<0||i>=plw.qn){hdax::pl_stop();plw.playing[0]=0;plw.qat=-1;dirty=true;return false;}
 char p[pl_path+pl_name];pl_join(plw.qfolder,plw.qnames[i],p,sizeof p);
 const bool ok=hdax::pl_start(p,plw.output,true);
 if(ok){plw.qat=i;copystr(plw.playing,plw.qnames[i],sizeof plw.playing);plw.note[0]=0;log("PLAYER: playing\n");}
 else{plw.qat=-1;plw.playing[0]=0;copystr(plw.note,hdax::msg[0]?hdax::msg:"That song could not be played.",sizeof plw.note);}
 plw.shown_second=0xffffffffu;dirty=true;return ok;
}
// Plays list row k (a song in the folder being shown) and makes the songs of this folder the queue.
void pl_play_row(int k){
 if(k<0||k>=plw.n||plw.items[k].dir)return;
 plw.qn=0;int at=-1;
 copystr(plw.qfolder,plw.folder,sizeof plw.qfolder);
 for(int i=0;i<plw.n;++i){if(plw.items[i].dir)continue;if(i==k)at=plw.qn;copystr(plw.qnames[plw.qn++],plw.items[i].name,pl_name);}
 pl_play_queue(at);
}
void pl_toggle(){
 using hdax::P;
 if(P.state==1){hdax::pl_pause(true);dirty=true;return;}
 if(P.state==2){hdax::pl_pause(false);dirty=true;return;}
 int k=plw.sel;
 if(k<0||k>=plw.n||plw.items[k].dir){k=-1;for(int i=0;i<plw.n;++i)if(!plw.items[i].dir){k=i;break;}}
 if(k<0){copystr(plw.note,"There are no .wav songs in this folder.",sizeof plw.note);dirty=true;return;}
 plw.sel=k;pl_play_row(k);
}
void pl_stop_button(){hdax::pl_stop();plw.playing[0]=0;plw.qat=-1;dirty=true;}
void pl_step(int dir){
 if(hdax::P.state==0||plw.qat<0)return;
 if(dir<0&&hdax::pl_seconds()>=3){pl_play_queue(plw.qat);return;}   // like a CD player: a few seconds in, Previous restarts
 const int to=plw.qat+dir;
 if(to<0)pl_play_queue(plw.qat);else pl_play_queue(to);
}
void pl_volume(int delta){
 int v=int(hdax::P.volume)+delta;if(v<0)v=0;if(v>100)v=100;
 hdax::pl_set_volume(unsigned(v));dirty=true;
}

#endif
// Called by the desktop loop all the time, window open or not.
void player_tick(){
 using hdax::P;
 if(plh.program){plp_tick();return;}   // 0.66.26: the Player program does the rest
#ifdef MOKI_USERLAND
}
#else
 if(!P.held&&!P.finished&&!P.broken)return;
 hdax::pl_tick();
 if(P.finished){
  P.finished=false;
  if(plw.qat+1<plw.qn)pl_play_queue(plw.qat+1);
  else{plw.playing[0]=0;plw.qat=-1;}
  dirty=true;
 }
 if(P.broken){P.broken=false;plw.playing[0]=0;plw.qat=-1;copystr(plw.note,"The song stopped answering, so the Player stopped.",sizeof plw.note);dirty=true;}
 const auto& w=windows[player_window];
 if(w.open&&!w.hidden){
  const unsigned s=hdax::pl_seconds();
  if(s!=plw.shown_second||P.state!=plw.shown_state){plw.shown_second=s;plw.shown_state=P.state;dirty=true;}
 }
}
#endif
void player_reset(){hdax::pl_stop();plp_unload();plw=PlayerWin{};}   // a new person logged in: nothing carries over

// ---- layout ------------------------------------------------------------------------------------------------
#ifndef MOKI_USERLAND   // 0.66.62: the old built-in Player is not in the kernel any more (host tests still build it)
struct PlView{int x,y,w;int tabs_y,path_y,lx,ly,lw,lh,sb_x,py;};
PlView pl_view(const Window& w){
 PlView v{};v.x=w.x+8;v.y=w.y+31;v.w=w.w-16;
 v.tabs_y=v.y+6;v.path_y=v.tabs_y+28+6;
 v.lx=v.x;v.ly=v.path_y+26+4;v.py=w.y+w.h-8-pl_panel;
 v.lw=v.w-pl_sb;v.lh=v.py-6-v.ly;if(v.lh<pl_row)v.lh=pl_row;
 v.sb_x=v.lx+v.lw;return v;
}
int pl_rows(const PlView& v){const int r=v.lh/pl_row;return r<1?1:r;}
TuRect pl_tab_rect(const PlView& v,int i){return {v.x+i*158,v.tabs_y,154,28};}
TuRect pl_up_rect(const PlView& v){return {v.x,v.path_y,64,26};}
TuRect pl_btn_rect(const PlView& v,int i){   // 0 Previous, 1 Play/Pause, 2 Stop, 3 Next
 static const int xs[4]={0,84,202,294},ws[4]={76,110,84,76};
 return {v.x+xs[i],v.py+62,ws[i],44};
}
TuRect pl_vol_rect(const PlView& v){const int x=v.x+390;int w=v.x+v.w-x;if(w<80)w=80;return {x,v.py+88,w,18};}
TuRect pl_out_rect(const PlView& v){return {v.x+v.w-170,v.path_y,170,26};}
TuRect pl_bar_rect(const PlView& v){return {v.x,v.py+48,v.w,10};}
// Control id under the pointer: 300+tab, 310 Up, 320..323 buttons, 330 volume, 340 Sound, or -1.
int pl_control_at(const Window& w){
 const PlView v=pl_view(w);
 for(int i=0;i<3;++i){const TuRect r=pl_tab_rect(v,i);if(hit(r.x,r.y,r.w,r.h))return 300+i;}
 { const TuRect r=pl_up_rect(v);if(hit(r.x,r.y,r.w,r.h))return 310; }
 for(int i=0;i<4;++i){const TuRect r=pl_btn_rect(v,i);if(hit(r.x,r.y,r.w,r.h))return 320+i;}
 { const TuRect r=pl_vol_rect(v);if(hit(r.x,r.y-8,r.w,r.h+16))return 330; }
 { const TuRect r=pl_out_rect(v);if(hit(r.x,r.y,r.w,r.h))return 340; }
 return -1;
}

#endif
// ---- window life -------------------------------------------------------------------------------------------
void player_launch(){
 if(plp_launch(nullptr))return;   // 0.66.26: the Player program
#ifdef MOKI_USERLAND
 menu=false;show_dialog("Player","The Player program did not load. In the Console type APP INSTALL, then restart.");return;
#else
 menu=false;auto& w=windows[player_window];
 if(!w.open){w.open=true;w.hidden=false;log("PLAYER: opened\n");}
 if(!plw.loaded)pl_select_tab(0);
 fit(w);focus_window(player_window);dirty=true;
#endif
}
// 0.66.7: a .wav double-clicked in Navigator (or opened by name): show its folder in the Player and play it.
void player_open_file(const char* full){
 if(plp_launch(full))return;
 player_launch();
#ifndef MOKI_USERLAND
 size_t n=jfs::length(full),cut=n;
 while(cut&&full[cut-1]!='\\')--cut;
 if(!cut||n-cut==0||n-cut>=size_t(pl_name)){copystr(plw.note,"That file name could not be played.",sizeof plw.note);dirty=true;return;}
 char name[pl_name];copystr(name,full+cut,sizeof name);
 char folder[pl_path];if(cut>=sizeof folder){copystr(plw.note,"That folder name is too long.",sizeof plw.note);dirty=true;return;}
 for(size_t i=0;i<cut;++i)folder[i]=full[i];folder[cut]=0;
 if(cut>3)folder[cut-1]=0;                         // "C:\MUSIC\" -> "C:\MUSIC", but keep "C:\"
 const char d=full[0]&&full[1]==':'?char(jfs::fold(full[0])):0;
  plw.tab=d=='Z'?2:0;                                // the tab only says where the list came from; Up still works
 copystr(plw.root,d=='Z'?"Z:\\":d=='B'?"B:\\":"C:\\",sizeof plw.root);
 copystr(plw.folder,folder,sizeof plw.folder);
 pl_load();
 int k=-1;
 for(int i=0;i<plw.n&&k<0;++i){
  if(plw.items[i].dir)continue;
  size_t j=0;while(plw.items[i].name[j]&&name[j]&&jfs::fold(plw.items[i].name[j])==jfs::fold(name[j]))++j;
  if(!plw.items[i].name[j]&&!name[j])k=i;
 }
 if(k>=0){plw.sel=k;plw.top=k>2?k-2:0;pl_play_row(k);}
 else{                                              // not in the list (a long folder): play just this song
  plw.qn=1;copystr(plw.qfolder,plw.folder,sizeof plw.qfolder);copystr(plw.qnames[0],name,pl_name);pl_play_queue(0);
 }
 dirty=true;
#endif
}
void player_request_close(){if(plh.program){plp_close();return;}auto& w=windows[player_window];w.open=false;w.hidden=false;focus_visible_window();log("PLAYER: closed (music keeps playing)\n");dirty=true;}
void player_blur(){if(plw.hover!=-1){plw.hover=-1;dirty=true;}}
bool player_hover(){
 if(plh.program)return plp_hover();
#ifdef MOKI_USERLAND
 return false;
#else
 const auto& w=windows[player_window];
 const int ctl=tu_control_under_pointer(player_window);
 const int now=w.open&&!w.hidden&&window_at_pointer()==player_window?pl_control_at(w):-1;
 if(now==plw.hover&&ctl==plw.hover_control)return false;
 plw.hover=now;plw.hover_control=ctl;return true;
#endif
}

// ---- painting ----------------------------------------------------------------------------------------------
void paint_player_frame(const Window& w){tu_paint_frame(w,player_window,"Player",player_icon_16,plh.program?plh.hover_control:plw.hover_control);}
#ifndef MOKI_USERLAND   // 0.66.62: the old built-in Player is not in the kernel any more (host tests still build it)
void pl_time_text(unsigned s,char* out,size_t cap){
 char a[12],b[12];decimal(s/60,a);decimal(s%60,b);
 copystr(out,a,cap);append(out,cap,":");if(s%60<10)append(out,cap,"0");append(out,cap,b);
}
#endif
void paint_player(const Window& w){
 if(plh.program){plp_paint(w);return;}
#ifdef MOKI_USERLAND
 tu_clip_box(w.x+1,w.y+31,w.w-2,w.h-32,0x16212a);
 tu_label(w.x+20,w.y+60,"The Player program is not running.",0xf3d283,(w.w-40)/10);
 return;
#else
 using hdax::P;
 const PlView v=pl_view(w);
 const TuRect saved=tu_clip;tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};
 // tabs
 static const char* tab_names[3]={"My Music","Shared Music","The Dell (Z:)"};
 for(int i=0;i<3;++i)calc_button(pl_tab_rect(v,i),tab_names[i],i==plw.tab?0x3d718a:0x2f3e4a,i==plw.tab?0xffffff:0xc5d1d9,plw.hover==300+i,2);
 // folder line
 calc_button(pl_up_rect(v),"Up",0x2f3e4a,pl_at_root()?0x5c6973:0xd5dde3,plw.hover==310&&!pl_at_root(),2);
 tu_text(v.x+76,v.path_y+19,tuey::with_size(tuey::default_style,3),plw.folder,0xc9d6df,v.w-80-176);
 calc_button(pl_out_rect(v),plw.output==1?"Sound: Speaker":plw.output==2?"Sound: Headphones":"Sound: Auto",0x2f3e4a,0xf3d283,plw.hover==340,2);
 // the list
 tu_clip_box(v.lx,v.ly,v.lw,v.lh,0xf4f6f8);
 tu_clip={v.lx,v.ly,v.lw,v.lh};
 const tuey::Style name_st=tuey::with_size(tuey::default_style,4),small=tuey::with_size(tuey::default_style,2);
 if(!plw.n){
  const char* a=plw.note[0]?plw.note:"No .wav songs in this folder.";
  tu_text(v.lx+16,v.ly+v.lh/2,tuey::with_size(tuey::default_style,3),a,0x3d5566,v.lw-32);
 }
 for(int k=plw.top;k<plw.n;++k){
  const int y=v.ly+(k-plw.top)*pl_row;if(y>=v.ly+v.lh)break;
  const PlItem& it=plw.items[k];const bool sel=k==plw.sel;
  const bool now=!it.dir&&P.held&&plw.playing[0]&&jfs::same(it.name,plw.playing)&&jfs::same(plw.folder,plw.qfolder);
  tu_clip_box(v.lx,y,v.lw,pl_row-1,sel?0x3d718a:(k&1)?0xffffff:0xf4f6f8);
  tu_clip_box(v.lx,y+pl_row-1,v.lw,1,0xdde3e8);
  if(it.dir){tu_clip_box(v.lx+12,y+9,22,14,0xe0b858);tu_clip_box(v.lx+12,y+6,10,4,0xf3d283);}
  else{tu_clip_box(v.lx+12,y+6,18,18,0x7e5bd0);tu_clip_box(v.lx+19,y+11,6,8,0xffffff);}
  tu_text(v.lx+44,y+21,name_st,it.name,sel?0xffffff:0x1b1f23,v.lw-44-110);
  char info[24];info[0]=0;
  if(now)copystr(info,P.state==2?"Paused":"Playing",sizeof info);
  else if(!it.dir){char n[12];decimal(it.size/1048576u,n);const unsigned tenths=(it.size%1048576u)*10u/1048576u;copystr(info,n,sizeof info);append(info,sizeof info,".");char t[4];decimal(tenths,t);append(info,sizeof info,t);append(info,sizeof info," MB");}
  else copystr(info,"folder",sizeof info);
  tu_text(v.lx+v.lw-100,y+20,small,info,now?(sel?0xffffff:0x2f8f4e):(sel?0xd5e6ee:0x6b7680));
 }
 tu_clip={w.x+1,w.y+31,w.w-2,w.h-32};
 tu_clip_box(v.sb_x,v.ly,pl_sb,v.lh,0xe4e9ed);
 { const int rows=pl_rows(v);
   if(plw.n>rows){int th=v.lh*rows/plw.n;if(th<20)th=20;const int ty=v.ly+(v.lh-th)*plw.top/(plw.n-rows);tu_clip_box(v.sb_x+3,ty+2,pl_sb-6,th-4,0x9aabb6);}}
 // the panel: what is playing, the bar, the buttons, the volume
 tu_clip_box(v.x,v.py,v.w,pl_panel,0x23303b);
 {
  const bool on=P.held&&plw.playing[0];
  tu_text(v.x+10,v.py+26,tuey::Style(tuey::with_size(tuey::default_style,4)|tuey::st_bold),on?plw.playing:(plw.note[0]&&plw.n?plw.note:"Nothing is playing"),on?0xffffff:0x9fb1bd,v.w-150);
  if(on){
   char a[16],b[16],t[40];pl_time_text(hdax::pl_seconds(),a,sizeof a);pl_time_text(hdax::pl_length(),b,sizeof b);
   copystr(t,a,sizeof t);append(t,sizeof t," / ");append(t,sizeof t,b);
   tu_text(v.x+v.w-10-tu_text_width(small,t)-4,v.py+24,small,t,0xc9d6df);
   { char f[40],n[12];copystr(f,P.w.channels==1?"Mono":P.w.channels==2?"Stereo":"Surround",sizeof f);append(f,sizeof f,", ");decimal(P.w.rate,n);append(f,sizeof f,n);append(f,sizeof f," Hz, ");decimal(P.w.bits,n);append(f,sizeof f,n);append(f,sizeof f,"-bit");if(P.w.flt)append(f,sizeof f," float");
     tu_text(v.x+10,v.py+42,small,f,0x9fb1bd); }
  }
  const TuRect bar=pl_bar_rect(v);
  tu_clip_box(bar.x+10,bar.y,bar.w-20,bar.h,0x0f171d);
  if(on&&P.total_frames){
   uint64_t played=hdax::pl_played();if(played>P.total_frames)played=P.total_frames;
   tu_clip_box(bar.x+10,bar.y,int((uint64_t(bar.w-20)*played)/P.total_frames),bar.h,0x8e6fe0);
  }
 }
 { static const char* names[4]={"Prev","Play","Stop","Next"};
   for(int i=0;i<4;++i){
    const char* label=names[i];
    if(i==1)label=P.state==1?"Pause":"Play";
    const bool dim=(i!=1)&&P.state==0;
    calc_button(pl_btn_rect(v,i),label,i==1?0x7e5bd0:0x31424e,dim?0x5c6973:0xffffff,plw.hover==320+i,3);
   }
 }
 { const TuRect r=pl_vol_rect(v);
   char t[24];copystr(t,"Volume ",sizeof t);char n[12];decimal(P.volume,n);append(t,sizeof t,n);append(t,sizeof t,"%");
   tu_text(r.x,v.py+82,small,t,0xc9d6df);
   tu_clip_box(r.x,r.y+6,r.w,6,0x0f171d);
   tu_clip_box(r.x,r.y+6,int(uint64_t(r.w)*P.volume/100),6,0x8e6fe0);
   const int kx=r.x+int(uint64_t(r.w-8)*P.volume/100);
   tu_clip_box(kx,r.y,8,r.h,plw.hover==330?0xffffff:0xd5dde3);
 }
 tu_clip=saved;
#endif
}

// ---- mouse and keyboard ----------------------------------------------------------------------------------------
#ifndef MOKI_USERLAND   // 0.66.62: the old built-in Player is not in the kernel any more (host tests still build it)
void pl_reveal(const PlView& v){const int rows=pl_rows(v);if(plw.sel<plw.top)plw.top=plw.sel;if(plw.sel>=plw.top+rows)plw.top=plw.sel-rows+1;if(plw.top<0)plw.top=0;}
void pl_activate(int k){
 if(k<0||k>=plw.n)return;
 if(plw.items[k].dir)pl_enter(k);else pl_play_row(k);
}
#endif
void player_click(const Window& w){
 if(plh.program){plp_click(w);return;}
#ifndef MOKI_USERLAND
 const PlView v=pl_view(w);dirty=true;
 const int id=pl_control_at(w);
 if(id>=300&&id<=302){pl_select_tab(id-300);return;}
 if(id==310){pl_up();return;}
 if(id==320){pl_step(-1);return;}
 if(id==321){pl_toggle();return;}
 if(id==322){pl_stop_button();return;}
 if(id==323){pl_step(1);return;}
 if(id==340){plw.output=(plw.output+1)%3;if(hdax::P.state!=0&&plw.qat>=0)pl_play_queue(plw.qat);return;}   // a song that is playing starts again on the new output
 if(id==330){const TuRect r=pl_vol_rect(v);int p=(pointer_x-r.x)*100/(r.w>0?r.w:1);if(p<0)p=0;if(p>100)p=100;hdax::pl_set_volume(unsigned(p));return;}
 if(hit(v.sb_x,v.ly,pl_sb,v.lh)){const int rows=pl_rows(v);plw.top+=pointer_y<v.ly+v.lh/2?-rows:rows;if(plw.top>plw.n-rows)plw.top=plw.n-rows;if(plw.top<0)plw.top=0;return;}
 if(!hit(v.lx,v.ly,v.lw,v.lh))return;
 const int k=plw.top+(pointer_y-v.ly)/pl_row;
 if(k<0||k>=plw.n){plw.sel=-1;return;}
 const bool again=k==plw.sel;
 plw.sel=k;
 if(tu_click_count(plw.click,k)>=2&&again)pl_activate(k);
#endif
}
void player_wheel(int ticks){
 const auto& w=windows[player_window];if(!w.open||w.hidden||window_at_pointer()!=player_window)return;
 if(plh.program){plp_wheel(ticks);return;}
#ifndef MOKI_USERLAND
 const PlView v=pl_view(w);const int rows=pl_rows(v);
 plw.top-=ticks;if(plw.top>plw.n-rows)plw.top=plw.n-rows;if(plw.top<0)plw.top=0;dirty=true;
#endif
}
// Keys: Up/Down/Home/End choose, Enter plays (or opens a folder), Space pauses and resumes, Backspace goes up a
// folder, S stops, N next, P previous, + and - change the volume, F5 reads the folder again.
void player_key(char c){
 if(plh.program){plp_key(c);return;}
#ifndef MOKI_USERLAND
 const PlView v=pl_view(windows[player_window]);dirty=true;
 switch(c){
  case 1:if(plw.sel>0)--plw.sel;else if(plw.n)plw.sel=0;pl_reveal(v);break;
  case 2:if(plw.sel+1<plw.n)++plw.sel;pl_reveal(v);break;
  case 5:if(plw.n){plw.sel=0;pl_reveal(v);}break;
  case 6:if(plw.n){plw.sel=plw.n-1;pl_reveal(v);}break;
  case '\n':pl_activate(plw.sel);break;
  case ' ':pl_toggle();break;
  case 8:pl_up();break;
  case 's':case 'S':pl_stop_button();break;
  case 'n':case 'N':pl_step(1);break;
  case 'p':case 'P':pl_step(-1);break;
  case '+':case '=':pl_volume(10);break;
  case '-':case '_':pl_volume(-10);break;
  case 17:pl_load();break;
  default:break;
 }
#endif
}
