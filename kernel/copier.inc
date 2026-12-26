// Copying and moving with a box that shows how far it is (0.89.0). Until then Paste did everything in one go and the whole desktop stood still.
// Files calls fc_add for each thing and fc_start; fc_tick (from the desktop loop) does a little each time, so that the pointer, the clock and the music go on.
//   Z: to Z:             the Dell copies its own files (smb::Client::copy_chunks): nothing crosses the network. If it cannot, the bytes come here and go back.
//   anything to Z:       read and sent in pieces of 64 KB
//   Z: or D: to C:, B:   brought into memory in pieces, then saved in one go; fc_breathe keeps the pointer and the box alive during that
//   C:, B: to C:, B:     straight from one to the other, also with fc_breathe
// A move inside one drive is only a new name. Any other move takes the original away after its copy is complete (on Z: its size is looked at first).
// Nothing is ever written over, and half a file never stays behind unless the connection breaks. Included by file_manager.inc.
struct FcItem{uint64_t size;uint16_t parent,top;bool dir;char name[243];};
struct FcTop{char src[512],dst[700];unsigned first,end;bool dir,failed,done;};
constexpr unsigned fc_most=6000,fc_tops_most=fm_clip_max;constexpr uint16_t fc_root=0xffff;
FcTop fc_top[fc_tops_most];FcItem* fc_item=nullptr;uint8_t fc_win[65536];
struct FcState{
 bool on,cut,esc,stopped,from_clip,there,staged,reading,left_half;unsigned tops,now,n,scan,i,files,file;int step;       // step: 0 names and folders, 1 copying, 2 a file is open, 3 a file is being saved, 4 taking the originals away
 uint64_t total,before,at,size,t0,shown;uint8_t* room;uint64_t win_at;unsigned win_n;unsigned away;
 char src[1280],dst[1280],why[300],why_name[300];};
FcState fc;hdax::Src fc_from;smbk::ZFile fc_to;
bool fc_net(const char* p){return p[0]&&p[1]==':'&&jfs::fold(p[0])=='Z';}
bool fc_same_drive(const char* a,const char* b){return jfs::fold(a[0])==jfs::fold(b[0]);}
// The full name something gets: dst may be a folder or lack its drive. nullptr, or why it cannot be.
const char* fm_place(const char* src,const char* dst_in,char* dst,unsigned cap){
 if(fm_has_drive(dst_in))copystr(dst,dst_in,cap);else{dst[0]=path[0];dst[1]=':';dst[2]=0;append(dst,cap,dst_in);}
 if(jfs::length(src)>500||jfs::length(dst)>600)return "The name with its folders is too long.";
 const char* base=src;for(const char* q=src;*q;++q)if(*q=='\\')base=q+1;
 const unsigned dl=unsigned(jfs::length(dst));
 if(dl&&dst[dl-1]=='\\')append(dst,cap,base);
 else if(!jfs::same(src,dst)&&any_folder(dst)){append(dst,cap,"\\");append(dst,cap,base);}
 if(jfs::same(src,dst)){bool exact=true;for(unsigned i=0;src[i]||dst[i];++i)if(src[i]!=dst[i]){exact=false;break;}
  return exact||!fc_net(src)?"That is the same place.":nullptr;}                                  // only capitals changed
 const unsigned sl=unsigned(jfs::length(src));bool inside=true;for(unsigned i=0;i<sl&&inside;++i)inside=jfs::fold(src[i])==jfs::fold(dst[i]);
 if(inside&&dst[sl]=='\\'&&fm_is_dir(src))return "A folder cannot go inside itself.";
 return nullptr;
}
// The same thing under another name on the same drive.
const char* fm_rename(const char* src,const char* dst){
 if(fc_net(src))return hook_up(src)?smbk::z_rename(src,dst):hook_off(src);
 if(is_d_path(src))return "A disc cannot be changed.";
 if(fm_exists(dst))return "Something with that name is already there.";
 if(is_b_path(src))return exchange.move(src,dst)?nullptr:exchange.error;
 return filesystem.rename(src,dst,false,false)?nullptr:filesystem.error;           // also a folder into another folder (0.89.0; that was refused before)
}
void fc_problem(const char* why,const char* name){if(!fc.why[0]){copystr(fc.why,why&&*why?why:"It could not be done.",sizeof fc.why);copystr(fc.why_name,name,sizeof fc.why_name);}}
bool fc_path(unsigned i,bool to,char* out,unsigned cap){
 uint16_t chain[40];unsigned d=0;const FcTop& t=fc_top[fc_item[i].top];
 while(fc_item[i].parent!=fc_root){if(d==40)return false;chain[d++]=uint16_t(i);i=fc_item[i].parent;}
 copystr(out,to?t.dst:t.src,cap);unsigned n=unsigned(jfs::length(out));
 while(d){const char* s=fc_item[chain[--d]].name;if(n+jfs::length(s)+2>cap)return false;out[n++]='\\';while(*s)out[n++]=*s++;out[n]=0;}
 return true;
}
bool fc_put(uint16_t parent,uint16_t t,const char* name,bool dir,uint64_t size){
 if(fc.n>=fc_most)return false;
 auto& e=fc_item[fc.n++];e.size=dir?0:size;e.parent=parent;e.top=t;e.dir=dir;copystr(e.name,name,sizeof e.name);
 if(!dir){++fc.files;fc.total+=size;}
 return true;
}
const char* fc_look(unsigned i){                                          // what is in this folder joins the list
 char dir[1280];if(!fc_path(i,false,dir,sizeof dir))return "Folders are nested too deeply.";
 const char* e=nullptr;const uint16_t t=fc_item[i].top;
 const auto one=[&](const char* n,bool d,uint64_t size){
  if(n[0]=='.'&&(!n[1]||(n[1]=='.'&&!n[2])))return true;
  if(jfs::length(n)>=sizeof fc_item[0].name)e="A name in it is too long.";
  else if(!fc_put(uint16_t(i),t,n,d,size))e="There are too many files in it for one time (at most 6000). Do it in parts.";
  return !e;};
 if(is_b_path(dir)){if(!b_list(dir,[&](const char* n,bool d,uint32_t s){return one(n,d,s);})&&!e)e=is_z_path(dir)&&!hook_up(dir)?hook_off(dir):"The folder could not be read.";return e;}
 const int id=filesystem.mounted?filesystem.resolve(dir):-1;if(id<0)return "The folder could not be read.";
 const auto* f=filesystem.entries();for(unsigned k=1;k<jfs::capacity&&!e;++k)if(f[k].kind&&f[k].parent==unsigned(id))one(f[k].name,f[k].kind==2,f[k].size);
 return e;
}
void fc_reader_close(){if(fc.reading&&!(fc_from.z&&!smbk::up))hdax::raw_close(fc_from);fc.reading=false;}
void fc_free(){if(fc.room)st_stage_free(fc.room,fc.size);fc.room=nullptr;}
// This file did not work: nothing half stays, and the rest of the same folder is left.
void fc_fail(const char* why){
 fc_problem(why,fc.src);fc_reader_close();fc_free();
 if(fc_to.on){fc_to.close();if(smbk::up)smbk::z_remove(fc.dst,false);else fc.left_half=true;}
 else if(fc_net(fc.dst)&&!smbk::up&&fc.at)fc.left_half=true;
 auto& t=fc_top[fc.now];t.failed=true;fc.i=t.end;fc.step=1;
}
int fc_read(uint64_t at,uint8_t* to,unsigned n){                          // at is a multiple of 64 KB
 if(!fc_from.z&&!fc_from.b&&!fc_from.d){                                  // C:, many blocks at once
  const auto& e=filesystem.entries()[fc_from.cid];if(e.kind!=1||e.size!=fc.size)return -1;
  return filesystem.read_run(e.start+at/4096,(n+4095)/4096,to)?int(n):-1;}
 return hdax::raw_read(fc_from,at,to,n);
}
uint64_t fc_done_now(){return fc.before+(fc.step==3?(fc.staged?fc.size/10*9+fc.at/10:fc.at):fc.step==2?(fc.room?fc.at/10*9:fc.at):0);}
unsigned fc_percent(){const uint64_t d=fc_done_now();return !fc.total?0:d>=fc.total?100:unsigned(d*100/fc.total);}
void fc_amount(char* t,unsigned cap,uint64_t v,bool mb){number_line(t,cap,"",mb?(v+500000)/1000000:(v+999)/1000,"");}
bool fc_text(){                                                           // the words in the box. True when they changed
 char t[900]="";
 if(fc.step==0)append(t,sizeof t,"Looking at what there is...");
 else{
  number_line(t,sizeof t,fc.cut?"Moving file ":"Copying file ",fc.file<fc.files?fc.file+1:fc.files," of ");number_line(t,sizeof t,"",fc.files,"\n");
  const char* b=fc.src;for(const char* q=b;*q;++q)if(*q=='\\')b=q+1;char name[58];copystr(name,b,sizeof name);append(t,sizeof t,name);append(t,sizeof t,"\n\n");   // the bar is on the third line
  const uint64_t d=fc_done_now();const bool mb=fc.total>=10000000;number_line(t,sizeof t,"",fc_percent(),"%    ");fc_amount(t,sizeof t,d<fc.total?d:fc.total,mb);append(t,sizeof t," of ");fc_amount(t,sizeof t,fc.total,mb);append(t,sizeof t,mb?" MB\n":" KB\n");
  const uint64_t gone=optical::now_ms()-fc.t0;
  if(fc.step==3&&fc.staged)append(t,sizeof t,"Saving it...");
  else if(gone>2000&&d>fc.total/100&&d<fc.total){const uint64_t s=gone*((fc.total-d)/1000+1)/(d/1000+1)/1000;
   if(s<10)append(t,sizeof t,"A few seconds left");else if(s<55)number_line(t,sizeof t,"About ",(s+5)/10*10," seconds left");else if(s<90)append(t,sizeof t,"About a minute left");else number_line(t,sizeof t,"About ",(s+30)/60," minutes left");
   if(fc.there)append(t,sizeof t,". The Dell does the copying itself.");}
 }
 if(jfs::length(t)==jfs::length(message)){bool same=true;for(unsigned i=0;t[i]&&same;++i)same=t[i]==message[i];if(same)return false;}
 copystr(message,t,sizeof message);return true;
}
void fc_paint(const Window& w){                                           // called by paint_file_dialog
 const int x=w.x+14,y=w.y+48+2*24+2,len=w.w-28;box(x,y,len,18,0x15232d);box(x+2,y+2,int(int64_t(len-4)*fc_percent()/100),14,0x4aa3c7);
}
void paint_window(int id);void move_pointer();void present_pointer();
extern unsigned press_drawn_n;extern bool press_active;                     // press.inc
bool fc_cancel_hit(){const auto& w=windows[1];return (pointer_buttons&1)&&hit(w.x+w.w-94,w.y+w.h-38,84,30);}
void fc_pointer(){                                                        // only shows it; the desktop loop hears of clicks later
 static int x=-1,y=-1;if(pointer_x!=x||pointer_y!=y){x=pointer_x;y=pointer_y;move_pointer();}
 if(fc_cancel_hit())fc.esc=true;
}
void fc_waiting(){fc_pointer();}
void fc_redraw(){                                                         // the box alone: no other window or program is asked to do anything
 const unsigned kept=press_drawn_n;fb=&canvas;paint_window(1);fb=screen;press_drawn_n=kept;const auto& w=windows[1];
 for(int y=w.y<0?0:w.y;y<w.y+w.h&&y<height;++y){auto to=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(screen->address)+uint64_t(y)*screen->pitch);const uint32_t* from=buffer+y*width;for(int x=w.x<0?0:w.x;x<w.x+w.w&&x<width;++x)to[x]=from[x];}
 present_pointer();
}
// In the middle of saving a file on C: or B:. Touches no disk and no network. True: stop.
bool fc_breathe(){
 key_alone=true;for(unsigned n=0;n<64&&(in(0x64)&1);++n)if(key()==27)fc.esc=true;key_alone=false;touchpad_tick();
 fc_pointer();
 const uint64_t t=optical::now_ms();if(t-fc.shown>=200){fc.shown=t;if(fc_text())fc_redraw();}
 return fc.esc;
}
// Saves the file that is open on C: or B:, from memory or straight from where it is.
const char* fc_save(){
 fc.win_n=0;fc.win_at=0;fc.at=0;bool broke=false;
 const auto fill=[&](uint8_t* b,unsigned n){
  if(!fc.room&&n>fc.win_n){const uint64_t left=fc.size-fc.at;const unsigned k=left<sizeof fc_win?unsigned(left):unsigned(sizeof fc_win);if(fc_read(fc.at,fc_win,k)!=int(k)){broke=true;return false;}fc.win_at=fc.at;fc.win_n=k;}
  __builtin_memcpy(b,fc.room?fc.room+fc.at:fc_win+(fc.at-fc.win_at),n);
  fc.at+=n;if(!fc.room)fc.win_n-=n;
  return (fc.at&0xffff)||!fc_breathe();};
 const bool ok=is_b_path(fc.dst)?exchange.write_stream(fc.dst,fc.size,fill):filesystem.store_stream(fc.dst,fc.size,fill);
 if(ok)return nullptr;
 return broke?"It could not be read all the way.":fc.esc?"Stopped.":is_b_path(fc.dst)?exchange.error:filesystem.error;
}
void fc_file_done(){
 fc_reader_close();fc_free();
 if(fc_to.on){fc_to.close();if(!smbk::up||smbk::z_size(fc.dst)!=fc.size){const bool up=smbk::up;if(up)smbk::z_remove(fc.dst,false);else fc.left_half=true;fc.at=0;fc_fail(up?"Not everything arrived on Z:, so the copy was taken away again.":"The Dell did not answer; Z: is disconnected.");return;}}
 fc.before+=fc.size;fc.at=0;++fc.file;++fc.i;fc.step=1;
}
void fc_file_open(){
 const FcItem& e=fc_item[fc.i];fc.at=0;fc.size=e.size;fc.there=fc.staged=false;
 const bool q=hdax::quiet;hdax::quiet=true;hdax::msg_len=0;fc_from=hdax::Src{};
 bool ok=e.size||!is_b_path(fc.src)||is_z_path(fc.src);                    // an empty file on B: has nothing to open
 if(ok){
  if(!is_b_path(fc.src)){jfs::File f{};if(!filesystem.open(fc.src,f)){hdax::quiet=q;fc_fail(filesystem.error);return;}}
  fc.reading=hdax::raw_open(fc.src,fc_from);if(fc.reading){fc.total=fc.total-e.size+fc_from.size;fc.size=fc_from.size;}}
 hdax::quiet=q;
 if(ok&&!fc.reading){fc_fail(fc_net(fc.src)&&!smbk::up?hook_off(fc.src):"It could not be opened.");return;}
 if(fc_net(fc.dst)){
  if(const char* w=fc_to.make(fc.dst)){fc_fail(w);return;}
  if(fc_from.z&&fc.size)fc.there=smbk::cl.copy_key(fc_from.id,fc_to.key);
  fc.step=2;return;}
 if(fm_exists(fc.dst)){fc_fail("A file with that name is already there.");return;}
 if(is_b_path(fc.dst)&&!is_z_path(fc.dst)&&fc.size>exchange.file_most()){fc_fail("A thumb drive (FAT32) cannot hold a file of 4 GB or more.");return;}
 if((fc_from.z||fc_from.d)&&fc.size&&fc.size<=0x7fffffff)fc.room=st_stage_alloc(fc.size);
 fc.staged=fc.room!=nullptr;fc.step=fc.room?2:3;
}
void fc_move_bytes(){                                                     // one piece of the open file
 if(fc.at>=fc.size){if(fc.room){fc_reader_close();fc.step=3;fc.at=0;if(fc_text())dirty=true;}else fc_file_done();return;}
 const uint64_t left=fc.size-fc.at;
 if(fc.there){
  static uint64_t piece=1u<<20;const uint64_t t=optical::now_ms();const int64_t k=smbk::cl.copy_chunks(fc_to.key,fc_to.id,fc.at,left<piece?left:piece);const uint64_t took=optical::now_ms()-t;
  if(k>0){fc.at+=uint64_t(k);if(took<25&&piece<(8u<<20))piece*=2;else if(took>80&&piece>(1u<<20))piece/=2;return;}      // about a twentieth of a second each, so that the pointer moves
  const uint32_t st=smbk::cl.status;if(st==0xffffffffu||st==smb::ST_NO_ROOM){fc_fail(smbk::z_fail("The Dell could not copy it"));return;}
  fc.there=false;return;}                                                  // it does not know how: over the network then, from here on
 const unsigned k=left<sizeof fc_win?unsigned(left):unsigned(sizeof fc_win);uint8_t* to=fc.room?fc.room+fc.at:fc_win;
 if(fc_read(fc.at,to,k)!=int(k)){const char* e="It could not be read all the way.";if(fc_from.z)e=smbk::z_fail("The transfer from Z: broke off");fc_fail(e);return;}
 if(!fc.room)for(unsigned d=0;d<k;){const int w=smbk::cl.write(fc_to.id,fc.at+d,to+d,k-d);if(w<=0){fc_fail(smbk::z_fail("The transfer to Z: broke off"));return;}d+=unsigned(w);}
 fc.at+=k;
}
const char* fc_take_away(unsigned i){
 char p[1280];if(!fc_path(i,false,p,sizeof p))return "Folders are nested too deeply.";const bool dir=fc_item[i].dir;
 if(is_z_path(p))return hooks(p).remove?hooks(p).remove(p,dir):hook_off(p);
 if(is_b_path(p))return exchange.remove(p)?nullptr:exchange.error;
 if(dir)return filesystem.remove(p,true)?nullptr:filesystem.error;
 const uint64_t now=clock_now();if(filesystem.cleanup(now)&&filesystem.protected_delete(p,now))return nullptr;
 return jfs::same(filesystem.error,"RECOVERY CATALOG FULL. FILE LEFT INTACT.")?(filesystem.big?"It was copied, but the original was left: only 64 files at a time can be kept for Undelete.":"It was copied, but the original was left: only 8 files at a time can be kept for Undelete."):filesystem.error;
}
bool fc_lost(){for(unsigned i=fc.now;i<fc.tops;++i)if(!fc_top[i].done&&((fc_net(fc_top[i].src)||fc_net(fc_top[i].dst))&&!smbk::up))return true;return false;}
void fc_let_go(){fc_reader_close();if(fc_to.on){fc_to.close();if(smbk::up)smbk::z_remove(fc.dst,false);else fc.left_half=true;}fc_free();if(fc_item)st_stage_free(reinterpret_cast<uint8_t*>(fc_item),uint64_t(fc_most)*sizeof(FcItem));fc_item=nullptr;}
bool fc_one(){                                                            // one small step. False when everything is over
 if(fc.esc){fc.stopped=true;return false;}
 if(fc.step==2){fc_move_bytes();return true;}
 if(fc.step==3){const char* e=fc_save();if(e&&fc.esc)return true;if(e)fc_fail(e);else fc_file_done();return true;}
 if(fc_lost()){fc_problem("Z: is not connected any more.",fc_top[fc.now].src);for(unsigned i=fc.now;i<fc.tops;++i)if(!fc_top[i].done)fc_top[i].failed=true;return false;}
 if(fc.step==0){                                                          // names inside one drive; what is in the folders
  if(fc.now>=fc.tops){fc.now=0;fc.step=1;fc.t0=optical::now_ms();return true;}
  auto& t=fc_top[fc.now];
  if(!t.end&&!t.done&&!t.failed){
   t.first=fc.n;
   if(fc.cut&&fc_same_drive(t.src,t.dst)){if(const char* e=fm_rename(t.src,t.dst)){t.failed=true;fc_problem(e,t.src);}else t.done=true;t.end=fc.n;++fc.now;return true;}
   uint64_t size=0;const char* e=!t.dir&&!fm_size(t.src,size)?"That is not there.":t.dir&&fm_exists(t.dst)?"Something with that name is already there.":!fc_put(fc_root,uint16_t(fc.now),"",t.dir,size)?"There are too many files for one time.":nullptr;
   t.end=fc.n;fc.scan=t.first;if(e){t.failed=true;fc_problem(e,t.src);++fc.now;}
   return true;}
  if(fc.scan<fc.n){if(fc_item[fc.scan].dir)if(const char* e=fc_look(fc.scan)){t.failed=true;fc_problem(e,t.src);fc.scan=fc.n;}if(fc.scan<fc.n)++fc.scan;return true;}
  t.end=fc.n;++fc.now;return true;}
 if(fc.now>=fc.tops)return false;
 auto& t=fc_top[fc.now];
 if(fc.step==1){
  if(fc.i<t.first)fc.i=t.first;
  if(t.done||t.failed||fc.i>=t.end){if(!t.done&&!t.failed){if(fc.cut){fc.step=4;fc.away=t.end;return true;}t.done=true;}
   if(t.failed){fc.file=0;fc.before=0;for(unsigned i=0;i<t.end;++i)if(!fc_item[i].dir){++fc.file;fc.before+=fc_item[i].size;}}      // the ones left out count as gone through
   ++fc.now;return true;}
  if(!fc_path(fc.i,false,fc.src,sizeof fc.src)||!fc_path(fc.i,true,fc.dst,sizeof fc.dst)){t.failed=true;fc_problem("Folders are nested too deeply.",t.src);return true;}
  if(fc_item[fc.i].dir){if(const char* e=fm_make_dir(fc.dst)){t.failed=true;fc_problem(e,fc.src);}else ++fc.i;return true;}
  fc_file_open();return true;}
 if(fc.away>t.first){if(const char* e=fc_take_away(fc.away-1)){t.failed=true;fc_problem(e,t.src);fc.step=1;return true;}--fc.away;return true;}
 t.done=true;fc.step=1;return true;
}
void fc_show(){show_dialog(fc.cut?"Moving":"Copying","");file_dialog=FileDialog::Copying;auto& w=windows[1];if(!w.max){w.h=236;fit(w);}dirty=true;}
void fc_begin(bool cut){fc=FcState{};fc.cut=cut;}
const char* fc_add(const char* src,const char* dst){
 if(fc.tops>=fc_tops_most)return "Too many at once.";
 auto& t=fc_top[fc.tops];if(const char* e=fm_place(src,dst,t.dst,sizeof t.dst))return e;
 copystr(t.src,src,sizeof t.src);t.first=t.end=0;t.done=t.failed=false;t.dir=fm_is_dir(src);++fc.tops;return nullptr;
}
bool fc_start(bool from_clip){
 fc.from_clip=from_clip;
 fc_item=reinterpret_cast<FcItem*>(st_stage_alloc(uint64_t(fc_most)*sizeof(FcItem)));
 if(!fc_item){show_dialog("Paste","There is not enough free memory. Close Moki Studio and other programs and try again.");file_dialog=FileDialog::Details;return false;}
 fc.on=true;fc_show();(void)fc_text();return true;
}
void fc_over(){
 fc_let_go();fc.on=false;last_buttons=pointer_buttons;press_active=false;
 unsigned done=0;for(unsigned i=0;i<fc.tops;++i)done+=fc_top[i].done;
 if(fc.from_clip&&fc.cut&&done){fm_clip_n=0;fm_clip_cut=false;}
 close_file_dialog();refresh();dirty=true;
 if(!fc.stopped&&!fc.why[0])return;
 char b[1200]="";number_line(b,sizeof b,"",done," of ");number_line(b,sizeof b,"",fc.tops,fc.cut?" were moved.":" were copied.");
 if(fc.stopped)append(b,sizeof b,fc.cut?"\nYou stopped it before the rest was done. What was not moved is still where it was.":"\nYou stopped it before the rest was done.");
 if(fc.why[0]){append(b,sizeof b,"\nThe first problem was with:\n");append(b,sizeof b,fc.why_name);append(b,sizeof b,"\n");append(b,sizeof b,fc.why);}
 if(fc.left_half){append(b,sizeof b,"\nThe last copy on Z: may be only half a file. Delete it when Z: is back:\n");append(b,sizeof b,fc.dst);}
 show_dialog(fc.cut?"Move":"Copy",b);file_dialog=FileDialog::Details;auto& w=windows[1];if(!w.max){w.h+=30;fit(w);}        // room for the last line above the button
}
void fc_tick(){                                                           // from the desktop loop
 if(!fc.on)return;
 if(file_dialog!=FileDialog::Copying||!windows[1].open)fc_show();
 smbk::while_waiting=&fc_waiting;smbk::esc=false;
 const uint64_t t=optical::now_ms();bool more=true;
 do more=fc_one();while(more&&optical::now_ms()-t<25);
 smbk::while_waiting=nullptr;if(smbk::esc)fc.esc=true;
 if(!more){fc_over();return;}
 if(optical::now_ms()-fc.shown>=200){fc.shown=optical::now_ms();if(fc_text())dirty=true;}
}
