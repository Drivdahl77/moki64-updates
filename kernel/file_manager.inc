// File-manager UI. Listings supply metadata; only explicit operation dialogs write.
enum class FileType { Folder, Program, Document, Generic };

FileType file_type(const Item& item){
 if(item.directory)return FileType::Folder;
 const char* ext="";
 for(const char* p=item.name;*p;++p)if(*p=='.')ext=p+1;
 if(jfs::same(ext,"EXE"))return FileType::Program;
 if(jfs::same(ext,"TXT")||jfs::same(ext,"MD")||jfs::same(ext,"DOC")||
    jfs::same(ext,"DOCX")||jfs::same(ext,"TUI"))return FileType::Document;
 return FileType::Generic;
}

void paint_file_icon(int x,int y,const Item& item){
 auto type=file_type(item);
 if(type==FileType::Folder){
  box(x+1,y+4,8,4,0xf8dc86);
  box(x,y+7,18,12,0xe4b950);
  box(x+1,y+8,16,2,0xf8dc86);
  return;
 }
 if(type==FileType::Program){
  box(x,y+3,18,15,0x8fd7bb);
  box(x+2,y+7,14,9,0x203943);
  box(x+4,y+9,2,2,0xb3f0d8);
  box(x+7,y+12,5,1,0xb3f0d8);
  return;
 }
 uint32_t paper=type==FileType::Document?0xbadffd:0xe0e6ea;
 box(x+2,y+2,10,17,paper);
 box(x+12,y+6,4,13,paper);
 box(x+12,y+4,2,2,0x8da3af);
 if(type==FileType::Document){
  box(x+5,y+9,8,1,0x365575);
  box(x+5,y+12,8,1,0x365575);
  box(x+5,y+15,6,1,0x365575);
 }
}

enum class FileDialog { None, Details, Rename,NewFolder, Copy, Delete, Move, Undelete, DriveNote, Format, Formatting, BurnKind, BurnNames, Burn, Burning, Mp3Making, Master, Mastering, Copying };
FileDialog file_dialog=FileDialog::None;
bool file_menu=false,menu_on_item=false;
int file_menu_x=0,file_menu_y=0,file_menu_choice=0;
constexpr int context_width=168,context_row=28;
// 0.76.0: Copy and Move (cut) put the marked items aside, Paste puts them in the folder on show; Delete asks which way; Undelete lists what can come back
enum FileAction{FA_OPEN,FA_RENAME,FA_COPY,FA_MOVE,FA_DELETE,FA_COPYPATH,FA_BURN,FA_MP3,FA_MASTER,FA_PROPERTIES,FA_ITEM_COUNT};
const char* file_actions[]={"Open","Rename","Copy","Move","Delete","Copy path","Burn to disc...","Make MP3","Master...","Properties"};
const char* blank_actions[]={"Refresh","Paste","Undelete...","Eject B:","Format B:...","Show as icons","Show as a list"};
bool fv_icons(const char* p);void fv_set(const char* p,bool icons);bool fmp_on();void fmp_refresh();      // fileicons.inc, fmp.inc
// The menu of an empty place: which action stands in row i
int blank_action(int i);
uint64_t fm_marks[file_items/64]{};                                         // the items marked in the Files window (bits)
constexpr unsigned fm_clip_max=64;char fm_clip_path[fm_clip_max][512];unsigned fm_clip_n=0;bool fm_clip_cut=false;
struct FmPick{char path[512];bool dir;};FmPick fm_pick[file_items];unsigned fm_pick_n=0;    // what a Delete box is about
int undel_at[jfs::recovery_capacity],undel_n=0,undel_sel=0,undel_top=0;constexpr int undel_rows=12;   // the box shows 12 at a time
char operation_source[1280],operation_name[128];
unsigned operation_length=0;
bool operation_directory=false;

void append(char* out,unsigned cap,const char* value){
 unsigned n=unsigned(jfs::length(out));
 copystr(out+n,value,cap-n);
}
void item_path(char* out,unsigned cap,const char* name){
 copystr(out,path,cap);
 if(jfs::length(path)>3)append(out,cap,"\\");
 append(out,cap,name);
}
void number_line(char* body,unsigned cap,const char* prefix,uint64_t value,const char* suffix){
 char digits[24];
 decimal(value,digits);
 append(body,cap,prefix);
 append(body,cap,digits);
 append(body,cap,suffix);
}

void fat_time(char* out,uint16_t date,uint16_t time){
 unsigned year=1980+(date>>9),month=(date>>5)&15,day=date&31;
 unsigned hour=time>>11,minute=(time>>5)&63,second=(time&31)*2;
 constexpr unsigned days[]={31,28,31,30,31,30,31,31,30,31,30,31};
 if(!month||month>12||!day||day>days[month-1]+unsigned(month==2&&year%4==0&&year!=2100)||
    hour>23||minute>59||second>59){
  copystr(out,"Not available",28);
  return;
 }
 decimal(year,out);
 const unsigned pairs[]={month,day,hour,minute,second};
 const char separators[]="-- ::";
 for(unsigned i=0;i<5;++i){
  out[4+3*i]=separators[i];
  out[5+3*i]=char('0'+pairs[i]/10);
  out[6+3*i]=char('0'+pairs[i]%10);
 }
 copystr(out+19," (local)",9);
}

void properties(const Item& item){
 char body[2300]="Name: ",full[1280];
 item_path(full,sizeof full,item.name);
 append(body,sizeof body,item.name);
 append(body,sizeof body,"\nPath: ");
 append(body,sizeof body,full);
 const char* types[]={"Folder","Program file","Text/document file","File"};
 append(body,sizeof body,"\nType: ");
 append(body,sizeof body,types[unsigned(file_type(item))]);
 if(!item.directory)number_line(body,sizeof body,"\nSize: ",item.size," bytes");
 append(body,sizeof body,"\nAttributes:");
 if(drive_z)append(body,sizeof body,item.directory?" Directory":" Regular file");
 else if(drive_b){
  const char* flags[]={" Read-only"," Hidden"," System",""," Directory"," Archive"};
  if(!(item.fat.attributes&0x37))append(body,sizeof body," None");
  for(unsigned bit=0;bit<6;++bit)
   if(item.fat.attributes&(1u<<bit))append(body,sizeof body,flags[bit]);
 }else append(body,sizeof body,item.directory?" Directory":" Regular file");
 char created[28]="Not available",modified[28]="Not available";
 if(drive_b&&!drive_z){
  fat_time(created,item.fat.created_date,item.fat.created_time);
  fat_time(modified,item.fat.modified_date,item.fat.modified_time);
 }else if(item.id<jfs::capacity){   // 0.27.0: C: keeps dates for files saved since then
  const auto& e=filesystem.entries()[item.id];
  const uint32_t c=fat_from_utc(jfs::created(e)),m=fat_from_utc(jfs::modified(e));
  if(c)fat_time(created,uint16_t(c>>16),uint16_t(c));
  if(m)fat_time(modified,uint16_t(m>>16),uint16_t(m));
 }
 append(body,sizeof body,"\nCreated: ");
 append(body,sizeof body,created);
 append(body,sizeof body,"\nModified: ");
 append(body,sizeof body,modified);
 if(item.directory){
  unsigned files=0,folders=0;
  uint64_t bytes=0;
  bool complete=true;
  if(drive_z){complete=false;}
  else if(drive_b){
   complete=exchange.list(item.fat.cluster,[&](const fat32::Entry& entry){
    if(entry.directory)++folders;
    else {++files;bytes+=entry.size;}
    return true;
   },256);
  }else{
   for(unsigned n=1;n<jfs::capacity;++n){
    const auto& entry=filesystem.entries()[n];
    if(entry.parent!=item.id)continue;
    if(entry.kind==2)++folders;
    if(entry.kind==1){++files;bytes+=entry.size;}
   }
  }
  if(complete){
   number_line(body,sizeof body,"\nImmediate files: ",files,"");
   number_line(body,sizeof body,"\nImmediate subfolders: ",folders,"");
   number_line(body,sizeof body,"\nImmediate file bytes: ",bytes,"");
  }else append(body,sizeof body,"\nImmediate totals: Not available");
 }
 show_dialog("Properties",body);
 file_dialog=FileDialog::Details;
 auto& w=windows[1];
 if(!w.max){w.h+=30;fit(w);}
}

bool contents_hit(const Window& w);
bool tree_hit(const Window& w){return hit(w.x+6,w.y+rows_y,sidebar-26,visible_rows()*row_height);}

bool action_enabled(int action){
 if(!menu_on_item)return action==0||action==5||action==6||(action==1&&fm_clip_n>0&&path[0]!='D')||(action==2&&!drive_b&&!drive_z&&filesystem.mounted&&!filesystem.failed)||((action==3||action==4)&&drive_b&&drive_can_eject());
 if(action==FA_OPEN||action==FA_PROPERTIES||action==FA_COPYPATH)return true;
 if(action==FA_BURN)return optical::wire!=optical::Nothing&&path[0]!='D'&&!burner::busy();
 if(action==FA_MASTER&&(burner::busy()||mp3maker::running||masterer::running||selected<0||selected>=int(count)||items[selected].directory||!burner::is_song(items[selected].name)))return false;
 if(action==FA_MP3&&(burner::busy()||masterer::running||mp3maker::running||selected<0||selected>=int(count)||items[selected].directory||!mp3maker::is_wav(items[selected].name)))return false;
 if(drive_z&&path[0]=='D')return action==FA_COPY||action==FA_MP3||action==FA_MASTER;                    // a disc can only be read
 if(drive_z)return z_mounted();   // 0.62.3: on Z: files can be copied, renamed (moved) and deleted
 if(drive_b)return exchange.mounted&&exchange.writable;   // 0.27.0: B: can be changed too
 if(!filesystem.mounted||filesystem.failed)return false;
 return true;
}
int context_count(){return menu_on_item?int(FA_ITEM_COUNT):(drive_b&&drive_can_eject()?5:3)+(fmp_on()?1:0);}
int blank_action(int i){return i<(drive_b&&drive_can_eject()?5:3)?i:fv_icons(path)?6:5;}
void dismiss_file_menu(){file_menu=false;dirty=true;}

void close_file_dialog();void home_target(char*,unsigned);
// 0.84.1: Eject, with the mouse: a right-click on B: in the list on the left, or on an empty place in one of its folders.

void eject_drive(){
 if(!drive_can_eject())return;
 if(drive_eject())show_dialog("Thumb drive","Everything is written. You can pull the drive out now.");
 else show_dialog("Thumb drive","The drive did not answer. Wait a moment and try Eject again. Do not pull it out yet.");
 dirty=true;
}
// 0.84.2: formatting a thumb drive. First a box that says what will be lost, with room for a name; then one that shows how far it is.
void format_ask(){
 const int i=format_pick();if(i<0){show_dialog("Thumb drive","There is no thumb drive to format.");return;}
 char name[64],body[600];format_name(i,name,sizeof name);copystr(format_asked,name,sizeof format_asked);
 copystr(body,"Format this drive for MOKI?\n",sizeof body);append(body,sizeof body,name);
 append(body,sizeof body,"\nThis ERASES EVERYTHING on it, and it cannot be undone.\nThe drive's new name (up to 11 letters):");
 show_dialog("Format",body);file_dialog=FileDialog::Format;copystr(operation_name,"MOKI",sizeof operation_name);operation_length=4;
 auto& w=windows[1];if(!w.max){w.h+=60;fit(w);}
}
void format_text(){char t[120]="Formatting. Do not pull the drive out.\n";number_line(t,sizeof t,"",format_job.percent(),"% done");copystr(message,t,sizeof message);dirty=true;}
void format_go(){
 if(!format_begin(operation_name)){show_dialog("Format",format_job.error);file_dialog=FileDialog::Details;return;}
 show_dialog("Format","");file_dialog=FileDialog::Formatting;format_text();
 if(windows[0].open){if(path[0]=='B'){char h[80];home_target(h,sizeof h);navigate(h);}refresh();}
 focus_window(1);
}
void format_tick(){                                                 // from the desktop loop: about a megabyte each time
 if(file_dialog!=FileDialog::Formatting)return;
 if(format_step()){format_text();return;}
 if(format_job.done){close_file_dialog();return;}                    // B: opens by itself
 char t[200];copystr(t,"The drive was not formatted.\n",sizeof t);append(t,sizeof t,format_job.error);
 show_dialog("Format",t);file_dialog=FileDialog::Details;
}
char tree_row_letter(int visible_row);                                    // navigator.inc
bool drive_context(char letter);                                              // context_actions.inc
void file_context(){
 dismiss_file_menu();
 reset_click();
 auto& w=windows[0];
 if(!w.open||w.hidden)return;
 const bool in_tree=!contents_hit(w);if(in_tree&&!tree_hit(w))return;
 if(window_at_pointer()!=navigator_window)return;
 focus_window(0);
 if(fmp_on()){const int where=fmp_context(w);if(!where)return;if(where==3||where==4){drive_context(where==4?'D':'B');return;}menu_on_item=where==1;}   // 0.66.29: the program picks the item
 else{
 if(in_tree){const char l=tree_row_letter((pointer_y-w.y-rows_y)/row_height);if(l=='B'||l=='D')drive_context(l);return;}
 int row=top+(pointer_y-w.y-rows_y)/row_height;
 int rows=visible_rows();
 menu_on_item=row<top+rows&&row<int(count);
 selected=menu_on_item?row:-1;
 }
 file_menu_choice=0;
 file_menu_x=pointer_x;
 file_menu_y=pointer_y;
 if(file_menu_x+context_width>width)file_menu_x=width-context_width;
 int menu_height=context_count()*context_row+8;
 if(file_menu_y+menu_height>height-panel)file_menu_y=height-panel-menu_height;
 file_menu=true;
}
void paint_file_menu(){
 if(!file_menu)return;
 int x=file_menu_x,y=file_menu_y;
 box(x,y,context_width,context_count()*context_row+8,0x15232d);
 for(int i=0;i<context_count();++i){
  int yy=y+4+i*context_row;
  if(i==file_menu_choice)box(x+4,yy,context_width-8,context_row,0x345c73);
  label(x+12,yy+4,menu_on_item?file_actions[i]:blank_actions[blank_action(i)],
        action_enabled(menu_on_item?i:blank_action(i))?0xffffff:0x8f9da8);
 }
}

void close_file_dialog(){
 file_dialog=FileDialog::None;
 windows[1].open=false;
 focus_window(0);
}
// ---- 0.62.2: copy and move between folders and drives (C:, B:, Z:) ---------------------------------------
uint8_t* st_stage_alloc(uint64_t bytes);void st_stage_free(uint8_t* v,uint64_t bytes);
bool fm_has_drive(const char* p){return p&&p[0]&&p[1]==':';}
bool fm_exists(const char* p){
 if(is_b_path(p))return b_kind(p)!=0;
 return filesystem.mounted&&filesystem.resolve(p)>=0;
}
// Size of a file on C:, B: or Z: (false when it is not there or is a folder).
bool fm_size(const char* p,uint64_t& size){
 if(!is_b_path(p)){
  if(!filesystem.mounted)return false;const int id=filesystem.resolve(p);
  if(id<0||filesystem.entries()[id].kind!=1)return false;size=filesystem.entries()[id].size;return true;
 }
 char dir[1280];copystr(dir,p,sizeof dir);unsigned cut=0;
 for(unsigned i=0;dir[i];++i)if(dir[i]=='\\')cut=i;
 const char* name=p+cut+1;if(cut<=2){dir[cut+1]=0;}else dir[cut]=0;
 bool found=false;
 b_list(dir,[&](const char* n,bool isdir,uint32_t sz){if(!isdir&&jfs::same(n,name)){size=sz;found=true;}return true;});
 return found;
}
#include "fm_tree.inc"
#include "copier.inc"
// The full names of the marked items (or of the selected one).
void fm_collect(){
 fm_pick_n=0;bool any=false;for(uint64_t w:fm_marks)any=any||w;
 for(unsigned i=0;i<count&&i<file_items;++i){
  if(any?!((fm_marks[i/64]>>(i%64))&1):int(i)!=selected)continue;
  char full[1280];item_path(full,sizeof full,items[i].name);if(jfs::length(full)>=sizeof fm_pick[0].path)continue;
  copystr(fm_pick[fm_pick_n].path,full,sizeof fm_pick[0].path);fm_pick[fm_pick_n++].dir=items[i].directory;
 }
}
// 0.85.0: Burn to disc. The marked things become a music CD (when all are songs, .wav or .mp3, and that is wanted) or a disc with files.
void burn_say(const char* text,FileDialog kind){show_dialog("Burn to disc",text);file_dialog=kind;auto& w=windows[1];if(!w.max){w.h+=70;fit(w);}dirty=true;}
void burn_quit(){burner::let_go();}
#include "burn_names.inc"
void burn_prepare(bool music){
 if(!burner::take()){show_dialog("Burn to disc","The disc drive is busy.");return;}
 auto& j=burner::job;j.music=music;bool ok=true;
 for(unsigned i=0;i<fm_pick_n&&ok;++i)ok=music?burner::add_song(fm_pick[i].path):burner::add_root(fm_pick[i].path,fm_pick[i].dir);
 if(ok&&!music){ok=burner::fill();burner::name_disc(fm_pick_n==1&&fm_pick[0].dir?burner::leaf(fm_pick[0].path):"MOKI");}
 if(!ok||!burner::look()){burn_quit();show_dialog("Burn to disc",burner::trouble);return;}
 bn.can=music&&j.can_title();
 if(bn.can){bn_fill();bn_open();}                         // 0.111.0: first the titles, if the drive can write them
 else burn_confirm();
}
void burn_confirm(){
 auto& j=burner::job;char b[1100];burner::describe(b,sizeof b);
 if(j.titled()){append(b,sizeof b,"\nTitles: ");append(b,sizeof b,j.text.disc[0][0]?j.text.disc[0]:"the songs");if(j.text.disc[1][0]){append(b,sizeof b,", by ");append(b,sizeof b,j.text.disc[1]);}append(b,sizeof b,".");}
 else if(j.music)append(b,sizeof b,"\nNo titles: players show the numbers of the songs.");
 if(j.music&&!bn.can)append(b,sizeof b," This drive cannot write titles.");
 if(j.erase_first)append(b,sizeof b,"\nThis rewritable disc already has something on it. EVERYTHING ON IT WILL BE ERASED first.");
 else append(b,sizeof b,"\nPractice goes through all of it without writing, so no disc is wasted.");
 append(b,sizeof b,"\nPlug the laptop in, and leave the disc in until it is done.");
 burn_say(b,FileDialog::Burn);
}
void burn_ask(){
 fm_collect();if(!fm_pick_n)return;
 bool songs=true;for(unsigned i=0;i<fm_pick_n;++i){if(fm_pick[i].dir||!burner::is_song(fm_pick[i].path))songs=false;}
 if(songs)burn_say("What kind of disc?\nA music CD plays in a car or a stereo. A file disc keeps the songs as files, for a computer.",FileDialog::BurnKind);
 else burn_prepare(false);
}
void burn_text(){auto& j=burner::job;char t[300]="";append(t,sizeof t,j.doing());const auto s=j.state;
 if(s==burn::State::Write||s==burn::State::Track||s==burn::State::Check){append(t,sizeof t,"\n");number_line(t,sizeof t,"",j.percent(),"% done");}
 else append(t,sizeof t,"\nThis part can take some minutes.");
 append(t,sizeof t,"\nDo not turn the laptop off.");if(!jfs::same(t,message)){copystr(message,t,sizeof message);dirty=true;}}
void burn_go(bool practice){burner::start(practice);show_dialog("Burn to disc","");file_dialog=FileDialog::Burning;burn_text();}
void burn_tick(){                                                  // from the desktop loop
 if(!burner::busy())return;
 if(file_dialog!=FileDialog::Burning||!windows[1].open){show_dialog("Burn to disc","");file_dialog=FileDialog::Burning;burn_text();}      // it stays in sight until it is over
 if(burner::work()){burn_text();return;}
 char t[700];burner::result(t,sizeof t);auto& j=burner::job;
 if(j.practice&&j.state==burn::State::Done){append(t,sizeof t,"\nBurn it for real now?");burn_say(t,FileDialog::Burn);return;}
 show_dialog("Burn to disc",t);file_dialog=FileDialog::Details;dirty=true;
}
// 0.87.0: Make MP3, from the selected .wav songs
void mp3_text(){using namespace mp3maker;char t[700]="";if(jobs>1){number_line(t,sizeof t,"Song ",now<jobs?now+1:jobs," of ");number_line(t,sizeof t,"",jobs,":\n");}
 if(now<jobs)append(t,sizeof t,leaf(job[now].path));number_line(t,sizeof t,"\n",saver.on?saver.percent():open?percent():0,saver.on?"% done. Saving...":"% done");if(!jfs::same(t,message)){copystr(message,t,sizeof message);dirty=true;}}
void mp3_ask(){
 fm_collect();mp3maker::clear();for(unsigned i=0;i<fm_pick_n;++i)if(!fm_pick[i].dir)mp3maker::add(fm_pick[i].path);
 if(!mp3maker::jobs){show_dialog("Make MP3","Select one or more .wav songs first.");file_dialog=FileDialog::Details;return;}
 mp3maker::start();show_dialog("Make MP3","");file_dialog=FileDialog::Mp3Making;mp3_text();
}
void mp3_over(){char t[1200];mp3maker::result(t,sizeof t);refresh();show_dialog("Make MP3",t);file_dialog=FileDialog::Details;dirty=true;}
void mp3_stop(){mp3maker::stop();mp3_over();}
void mp3_tick(){                                                   // from the desktop loop
 if(!mp3maker::running)return;
 if(file_dialog!=FileDialog::Mp3Making||!windows[1].open){show_dialog("Make MP3","");file_dialog=FileDialog::Mp3Making;}
 if(mp3maker::work())mp3_text();else mp3_over();
}
// 0.88.0: Master..., for the selected songs: one style and one loudness for all of them
void master_choice(){char t[600];masterer::choice(t,sizeof t);show_dialog("Master",t);file_dialog=FileDialog::Master;auto& w=windows[1];if(!w.max){w.h=236;fit(w);}dirty=true;}                 // always as high, so that the buttons stay under the pointer
void master_ask(){
 fm_collect();masterer::clear();for(unsigned i=0;i<fm_pick_n;++i)if(!fm_pick[i].dir)masterer::add(fm_pick[i].path);
 if(!masterer::jobs){show_dialog("Master","Select one or more songs first.");file_dialog=FileDialog::Details;return;}
 master_choice();
}
void master_text(){using namespace masterer;char t[700]="";number_line(t,sizeof t,"Song ",now<jobs?now+1:jobs," of ");number_line(t,sizeof t,"",jobs,":\n");
 if(now<jobs)append(t,sizeof t,mp3maker::leaf(job[now].path));number_line(t,sizeof t,"\n",percent(),doing());if(!jfs::same(t,message)){copystr(message,t,sizeof message);dirty=true;}}
void master_go(){masterer::start();show_dialog("Master","");file_dialog=FileDialog::Mastering;master_text();}
void master_over(){char t[1200];masterer::result(t,sizeof t);refresh();show_dialog("Master",t);file_dialog=FileDialog::Details;dirty=true;}
void master_stop(){masterer::stop();master_over();}
void master_tick(){                                                // from the desktop loop
 if(!masterer::running)return;
 if(file_dialog!=FileDialog::Mastering||!windows[1].open){show_dialog("Master","");file_dialog=FileDialog::Mastering;}
 if(masterer::work())master_text();else master_over();
}
void fm_result(const char* title,unsigned done,unsigned all,const char* what,const char* name,const char* why){
 char body[900]="";number_line(body,sizeof body,"",done," of ");number_line(body,sizeof body,"",all,"");append(body,sizeof body,what);
 append(body,sizeof body,"\nThe first problem was with:\n");append(body,sizeof body,name);append(body,sizeof body,"\n");append(body,sizeof body,why?why:"It could not be done.");
 show_dialog(title,body);file_dialog=FileDialog::Details;
}
void fm_clip(bool cut){
 fm_collect();if(!fm_pick_n)return;
 fm_clip_n=0;fm_clip_cut=cut;for(unsigned i=0;i<fm_pick_n&&fm_clip_n<fm_clip_max;++i)copystr(fm_clip_path[fm_clip_n++],fm_pick[i].path,sizeof fm_clip_path[0]);
 if(fm_pick_n>fm_clip_max){char b[160]="";number_line(b,sizeof b,"Only the first ",fm_clip_max," were taken. Paste them, then do the rest.");show_dialog("Too many at once",b);file_dialog=FileDialog::Details;}
 dirty=true;
}
void fm_paste(){
 if(!fm_clip_n||fc.on)return;
 char into[1280];copystr(into,path,sizeof into);if(into[0]&&into[jfs::length(into)-1]!='\\')append(into,sizeof into,"\\");
 fc_begin(fm_clip_cut);
 for(unsigned i=0;i<fm_clip_n;++i){
  const char* src=fm_clip_path[i];const char* base=src;for(const char* q=src;*q;++q)if(*q=='\\')base=q+1;
  char dst[1280];copystr(dst,into,sizeof dst);append(dst,sizeof dst,base);
  if(!fm_clip_cut&&fm_exists(dst))for(unsigned k=2;k<100;++k){       // a copy beside the original: NAME (2).TXT
   char stem[256];copystr(stem,base,sizeof stem);char ext[60]="";
   if(!fm_is_dir(src)){int dot=-1;for(int j=0;stem[j];++j)if(stem[j]=='.')dot=j;if(dot>0){copystr(ext,stem+dot,sizeof ext);stem[dot]=0;}}
   copystr(dst,into,sizeof dst);append(dst,sizeof dst,stem);number_line(dst,sizeof dst," (",k,")");append(dst,sizeof dst,ext);if(!fm_exists(dst))break;}
  if(const char* e=fc_add(src,dst)){fc_problem(e,src);auto& t=fc_top[fc.tops++];t.done=false;t.failed=true;t.first=t.end=0;copystr(t.src,src,sizeof t.src);t.dst[0]=0;}
 }
 fc_start(true);
}
void fm_delete_ask(){
 fm_collect();if(!fm_pick_n)return;
 unsigned dirs=0;for(unsigned i=0;i<fm_pick_n;++i)dirs+=fm_pick[i].dir;
 char body[1500]="";
 if(fm_pick_n==1){append(body,sizeof body,dirs?"Delete this folder and everything in it?\n":"Delete this file?\n");append(body,sizeof body,fm_pick[0].path);}
 else{number_line(body,sizeof body,"Delete these ",fm_pick_n," items");if(dirs)append(body,sizeof body,", and everything in the folders");append(body,sizeof body,"?\n");
  for(unsigned i=0;i<fm_pick_n&&i<4;++i){const char* b=fm_pick[i].path;for(const char* q=b;*q;++q)if(*q=='\\')b=q+1;append(body,sizeof body,b);append(body,sizeof body,"\n");}
  if(fm_pick_n>4)number_line(body,sizeof body,"and ",fm_pick_n-4," more");}
 append(body,sizeof body,drive_z?path[0]=='D'?"\nD: is a disc: nothing on it can be deleted.":"\nZ: (the Dell) has no undelete.":drive_b?"\nB: has no undelete.":"\nDelete keeps files for a while, so Undelete can bring them back. Forever does not.");
 show_dialog("Delete",body);file_dialog=FileDialog::Delete;auto& w=windows[1];if(!w.max){w.h+=50;fit(w);}
}
bool fm_can_keep(){return !drive_b&&!drive_z;}
void fm_delete_run(bool forever){
 unsigned done=0;const char* first=nullptr;char first_name[512]="";const unsigned all=fm_pick_n;
 close_file_dialog();
 for(unsigned i=0;i<all;++i){
  const auto& p=fm_pick[i];const char* e=nullptr;
  if(p.dir)e=fm_delete_tree(p.path,0,forever);
  else if(is_z_path(p.path))e=hooks(p.path).remove?hooks(p.path).remove(p.path,false):hook_off(p.path);
  else if(is_b_path(p.path))e=exchange.remove(p.path)?nullptr:exchange.error;
  else if(forever)e=filesystem.remove(p.path,false)?nullptr:filesystem.error;
  else{const uint64_t now=clock_now();e=filesystem.cleanup(now)&&filesystem.protected_delete(p.path,now)?nullptr:filesystem.error;}
  if(!e)++done;else if(!first){first=jfs::same(e,"RECOVERY CATALOG FULL. FILE LEFT INTACT.")?filesystem.big?"Only 64 files at a time can be kept for Undelete, so this one was left alone. Use Forever for it, or bring back or wait for the older ones.":"Only 8 files at a time can be kept for Undelete, so this one was left alone. Use Forever for it, or bring back or wait for the older ones.":e;copystr(first_name,p.path,sizeof first_name);}
 }
 refresh();if(first)fm_result("Delete",done,all," were deleted.",first_name,first);
}
// Keeps the picked row in sight.
void undel_show(){if(undel_sel<undel_top)undel_top=undel_sel;if(undel_sel>=undel_top+undel_rows)undel_top=undel_sel-undel_rows+1;if(undel_top>undel_n-undel_rows)undel_top=undel_n-undel_rows;if(undel_top<0)undel_top=0;}
void fm_undelete_list(){
 undel_n=0;const uint64_t now=clock_now();filesystem.cleanup(now);
 const auto& all=filesystem.recovery_array();for(unsigned i=0;i<jfs::recovery_capacity;++i)if(all[i].file.kind)undel_at[undel_n++]=int(i);
 if(undel_sel>=undel_n)undel_sel=undel_n?undel_n-1:0;
 show_dialog("Undelete",undel_n?"Pick a file and press Restore. It goes back where it was.":"There is nothing to bring back. (UNDELETE /OLD in the Console looks for older ones.)");
 file_dialog=undel_n?FileDialog::Undelete:FileDialog::Details;undel_show();auto& w=windows[1];if(undel_n&&!w.max){w.h=130+(undel_n<undel_rows?undel_n:undel_rows)*24+44;fit(w);}
}
void fm_undelete_do(){
 if(undel_sel<0||undel_sel>=undel_n)return;
 const bool ok=filesystem.restore(unsigned(undel_at[undel_sel]),nullptr);const char* why=filesystem.error;
 close_file_dialog();refresh();
 if(!ok){show_dialog("Undelete",why?why:"It could not be brought back.");file_dialog=FileDialog::Details;}
 else{fm_undelete_list();if(!undel_n)close_file_dialog();}   // nothing left to bring back: the box closes
}
void clip_put(int owner,const char* s,uint32_t n);
void fm_copy_paths(){
 fm_collect();static char t[16384];unsigned n=0;
 for(unsigned i=0;i<fm_pick_n;++i){for(const char* q=fm_pick[i].path;*q&&n+2<sizeof t;++q)t[n++]=*q;if(i+1<fm_pick_n&&n+1<sizeof t)t[n++]='\n';}
 if(n)clip_put(-1,t,n);
}
bool fm_pathlike(const char* n){for(;*n;++n)if(*n==':'||*n=='\\')return true;return false;}

// Rename, Copy and Move of one thing with a full name typed for it, and everything on Z:. True: the copier has taken it over.
bool fm_other_place(const char* to,FileDialog action,const char*& failure){
 const bool move=action==FileDialog::Rename||action==FileDialog::Move;char dst[1280];
 failure=fm_place(operation_source,to,dst,sizeof dst);if(failure)return false;
 if(move&&fc_same_drive(operation_source,dst)){failure=fm_rename(operation_source,dst);return false;}
 fc_begin(move);failure=fc_add(operation_source,dst);if(failure)return false;
 close_file_dialog();fc_start(false);return true;
}
void perform_file_operation(){
 auto action=file_dialog;
 if(action==FileDialog::Details){close_file_dialog();return;}
 if(action==FileDialog::Undelete){fm_undelete_do();return;}
 if(action==FileDialog::Delete){fm_delete_run(!fm_can_keep());return;}
 if(action!=FileDialog::Delete&&!operation_length)return;
 bool ok=false;
 const char* failure=nullptr;
 if(drive_z){
  if(action==FileDialog::Delete){failure=hooks(operation_source).remove?hooks(operation_source).remove(operation_source,operation_directory):hook_off(operation_source);ok=!failure;}
  else{char dest[1280];if(fm_pathlike(operation_name))copystr(dest,operation_name,sizeof dest);else item_path(dest,sizeof dest,operation_name);
   if(fm_other_place(dest,action,failure))return;ok=!failure;}
 }else if(fm_pathlike(operation_name)&&action!=FileDialog::Delete){
  if(fm_other_place(operation_name,action,failure))return;ok=!failure;
 }else if(drive_b){
  if(action==FileDialog::Delete)ok=exchange.remove(operation_source);
  else{
   char dest[1280];item_path(dest,sizeof dest,operation_name);
   ok=(action==FileDialog::Rename||action==FileDialog::Move)?exchange.move(operation_source,dest):exchange.copy_file(operation_source,dest);
  }
  if(!ok)failure=exchange.error;
 }else if(action==FileDialog::Delete){
  if(operation_directory)ok=filesystem.remove(operation_source,true);
  else{
   uint64_t now=clock_now();
   ok=filesystem.cleanup(now)&&filesystem.protected_delete(operation_source,now);
  }
 }else{
  char dest[1280];
  item_path(dest,sizeof dest,operation_name);
  if(action==FileDialog::Rename||action==FileDialog::Move)ok=filesystem.rename(operation_source,dest,false,action==FileDialog::Rename);
  else ok=filesystem.copy_file(operation_source,dest);
 }
 close_file_dialog();
 if(ok)refresh();
 else{
  show_dialog("File operation failed",failure?failure:filesystem.error);
  file_dialog=FileDialog::Details;
 }
}

void choose_file_action(int action){
 dismiss_file_menu();if(!menu_on_item)action=blank_action(action);
 if(!action_enabled(action))return;
 if(!menu_on_item&&action>=5){fv_set(path,action==5);fmp_refresh();return;}
 if(!menu_on_item){if(action==0)refresh();else if(action==1)fm_paste();else if(action==3)eject_drive();else if(action==4)format_ask();else fm_undelete_list();return;}
 if(action==FA_OPEN){open_item();return;}
 const auto& item=items[selected];
 if(action==FA_PROPERTIES){properties(item);return;}
 if(action==FA_COPY||action==FA_MOVE){fm_clip(action==FA_MOVE);return;}
 if(action==FA_COPYPATH){fm_copy_paths();return;}
 if(action==FA_DELETE){fm_delete_ask();return;}
 if(action==FA_BURN){burn_ask();return;}
 if(action==FA_MP3){mp3_ask();return;}
 if(action==FA_MASTER){master_ask();return;}
 item_path(operation_source,sizeof operation_source,item.name);
 operation_directory=item.directory;
 operation_length=0;
 operation_name[0]=0;
 char body[1500]="";
 {
  append(body,sizeof body,action==FA_RENAME?"Enter a new name for it in this folder.\n":action==3?"Type the folder to MOVE it to, like Z:\\MUSIC\\ or C:\\DOCS\\ (or a full new name). Folders move with everything in them.\n":"Enter a name for the copy in this folder, or a folder to copy it to, like Z:\\MUSIC\\ or C:\\DOCS\\ . Folders copy with everything in them.\n");
  append(body,sizeof body,"Source: ");
  append(body,sizeof body,operation_source);
  show_dialog(action==1?"Rename":action==3?"Move":"Copy",body);
  file_dialog=action==1?FileDialog::Rename:action==3?FileDialog::Move:FileDialog::Copy;
 }
 auto& w=windows[1];
 if(!w.max){w.h+=50;fit(w);}
}
void click_file_menu(){
 int x=file_menu_x,y=file_menu_y+4;
 if(hit(x,y,context_width,context_count()*context_row))
  choose_file_action((pointer_y-y)/context_row);
 else dismiss_file_menu();
}
void file_menu_key(char c){
 if(c==27){dismiss_file_menu();return;}
 if(c=='\n'){choose_file_action(file_menu_choice);return;}
 if(c!=1&&c!=2)return;
 const int n=context_count(),step=c==1?n-1:1;
 do{file_menu_choice=(file_menu_choice+step)%n;}while(!action_enabled(file_menu_choice));
 dirty=true;
}
bool file_dialog_input(){
 return file_dialog==FileDialog::Rename||file_dialog==FileDialog::Copy||file_dialog==FileDialog::Move||file_dialog==FileDialog::Format;
}
void paint_file_dialog(Window& w){
 if(file_dialog==FileDialog::BurnNames){bn_paint(w);return;}
 int buttons=w.y+w.h-38;
 int bottom=buttons-(file_dialog_input()?31:4);
 multiline(w.x+14,w.y+48,message,w.x+w.w-14,bottom,dialog_scroll);
 if(file_dialog_input()){
  box(w.x+14,buttons-29,w.w-28,24,0x15232d);
  int columns=(w.w-42)/10;
  unsigned skip=operation_length>=unsigned(columns)?operation_length-columns+1:0;
  label(w.x+20,buttons-27,operation_name+skip);
 }
 if(file_dialog==FileDialog::Undelete){
  if(undel_n>undel_rows){char t[60]="";number_line(t,sizeof t,"",unsigned(undel_sel+1)," of ");number_line(t,sizeof t,"",unsigned(undel_n)," (arrow keys)");label(w.x+18,buttons+6,t,0xa8bcc8,(w.w-220)/10);}
  for(int i=undel_top;i<undel_n&&i<undel_top+undel_rows;++i){const int y=w.y+100+(i-undel_top)*24;if(y+24>buttons)break;if(i==undel_sel)box(w.x+12,y,w.w-24,24,0x345c73);
   label(w.x+18,y+2,filesystem.recovery_array()[undel_at[i]].path,0xffffff,(w.w-40)/10);}
  button(w.x+w.w-190,buttons,84,"Restore");button(w.x+w.w-96,buttons,84,"Close");return;
 }
 if(file_dialog==FileDialog::Delete&&fm_can_keep()){button(w.x+w.w-280,buttons,76,"Cancel");button(w.x+w.w-194,buttons,96,"Forever");button(w.x+w.w-88,buttons,76,"Delete");return;}
 if(file_dialog==FileDialog::Formatting||file_dialog==FileDialog::Burning)return;
 if(file_dialog==FileDialog::Copying){if(fc.step)fc_paint(w);button(w.x+w.w-94,buttons,84,"Cancel");return;}
 if(file_dialog==FileDialog::Master){button(w.x+w.w-476,buttons,84,"Cancel");button(w.x+w.w-382,buttons,84,"Style");button(w.x+w.w-288,buttons,100,"Loudness");button(w.x+w.w-178,buttons,74,"Bits");button(w.x+w.w-94,buttons,84,"Start");return;}
 if(file_dialog==FileDialog::Mp3Making||file_dialog==FileDialog::Mastering){button(w.x+w.w-94,buttons,84,"Stop");return;}
 if(file_dialog==FileDialog::BurnKind){button(w.x+w.w-316,buttons,84,"Cancel");button(w.x+w.w-222,buttons,108,"File disc");button(w.x+w.w-104,buttons,94,"Music CD");return;}
 if(file_dialog==FileDialog::Burn){if(burner::job.music&&bn.can)button(w.x+w.w-396,buttons,94,"Titles");button(w.x+w.w-292,buttons,84,"Cancel");if(!burner::job.erase_first&&!burner::job.practice)button(w.x+w.w-198,buttons,94,"Practice");button(w.x+w.w-94,buttons,84,"Burn");return;}
 if(file_dialog==FileDialog::DriveNote){button(w.x+w.w-196,buttons,102,"Format...");button(w.x+w.w-84,buttons,72,"Close");return;}
 if(file_dialog==FileDialog::Format){button(w.x+w.w-188,buttons,84,"Cancel");button(w.x+w.w-94,buttons,84,"Format");return;}
 if(file_dialog==FileDialog::Details)button(w.x+w.w-84,buttons,72,"Close");
 else{
  button(w.x+w.w-170,buttons,76,"Cancel");
  button(w.x+w.w-84,buttons,72,file_dialog==FileDialog::Delete?"Delete":"OK");
 }
}
void file_dialog_click(){
 auto& w=windows[1];
 int y=w.y+w.h-38;
 if(file_dialog==FileDialog::Formatting||file_dialog==FileDialog::Burning)return;                      // it is over when it is over
 if(file_dialog==FileDialog::BurnNames){bn_click();return;}
 if(file_dialog==FileDialog::Copying){if(hit(w.x+w.w-36,w.y,36,30)||hit(w.x+w.w-94,y,84,30))fc.esc=true;return;}
 if(file_dialog==FileDialog::Mastering){if(hit(w.x+w.w-36,w.y,36,30)||hit(w.x+w.w-94,y,84,30))master_stop();return;}
 if(file_dialog==FileDialog::Master){using namespace masterer;
  if(hit(w.x+w.w-36,w.y,36,30)||hit(w.x+w.w-476,y,84,30))close_file_dialog();
  else if(hit(w.x+w.w-178,y,74,30)){bits=bits==16?24:bits==24?32:16;master_choice();}
  else if(hit(w.x+w.w-382,y,84,30)){style=(style+1)%studio::mfx::preset_count;master_choice();}
  else if(hit(w.x+w.w-288,y,100,30)){loud=(loud+1)%7;master_choice();}
  else if(hit(w.x+w.w-94,y,84,30))master_go();
  return;}
 if(file_dialog==FileDialog::Mp3Making){if(hit(w.x+w.w-36,w.y,36,30)||hit(w.x+w.w-94,y,84,30))mp3_stop();return;}
 if(hit(w.x+w.w-36,w.y,36,30)){if(file_dialog==FileDialog::Burn)burn_quit();close_file_dialog();return;}   // the title bar's close button
 if(file_dialog==FileDialog::Undelete){
  if(hit(w.x+w.w-190,y,84,30)){fm_undelete_do();return;}
  if(hit(w.x+w.w-96,y,84,30)){close_file_dialog();return;}
  const int i=undel_top+(pointer_y-w.y-100)/24;if(pointer_y>=w.y+100&&i<undel_n&&pointer_y<y&&hit(w.x+12,w.y+100,w.w-24,undel_n*24))undel_sel=i;return;}
 if(file_dialog==FileDialog::Delete&&fm_can_keep()){
  if(hit(w.x+w.w-280,y,76,30))close_file_dialog();else if(hit(w.x+w.w-194,y,96,30))fm_delete_run(true);else if(hit(w.x+w.w-88,y,76,30))fm_delete_run(false);return;}
 if(file_dialog==FileDialog::BurnKind){if(hit(w.x+w.w-316,y,84,30))close_file_dialog();else if(hit(w.x+w.w-222,y,108,30))burn_prepare(false);else if(hit(w.x+w.w-104,y,94,30))burn_prepare(true);return;}
 if(file_dialog==FileDialog::Burn){if(burner::job.music&&bn.can&&hit(w.x+w.w-396,y,94,30))bn_open();else if(hit(w.x+w.w-292,y,84,30)){burn_quit();close_file_dialog();}else if(!burner::job.erase_first&&!burner::job.practice&&hit(w.x+w.w-198,y,94,30))burn_go(true);else if(hit(w.x+w.w-94,y,84,30))burn_go(false);return;}
 if(file_dialog==FileDialog::DriveNote){if(hit(w.x+w.w-196,y,102,30))format_ask();else if(hit(w.x+w.w-84,y,72,30))close_file_dialog();return;}
 if(file_dialog==FileDialog::Format){if(hit(w.x+w.w-188,y,84,30))close_file_dialog();else if(hit(w.x+w.w-94,y,84,30))format_go();return;}
 if(file_dialog!=FileDialog::Details&&hit(w.x+w.w-170,y,76,30)){close_file_dialog();return;}
 if(hit(w.x+w.w-84,y,72,30))perform_file_operation();
}
void file_dialog_key(char c){
 if(file_dialog==FileDialog::BurnNames){bn_key(c);return;}
 if(file_dialog==FileDialog::Mp3Making){if(c==27)mp3_stop();return;}
 if(file_dialog==FileDialog::Copying){if(c==27)fc.esc=true;return;}
 if(file_dialog==FileDialog::Mastering){if(c==27)master_stop();return;}
 if(file_dialog==FileDialog::Master&&c=='\n')return;
 if(file_dialog==FileDialog::Formatting||file_dialog==FileDialog::Burning)return;
 if(c==27){if(file_dialog==FileDialog::Burn)burn_quit();close_file_dialog();return;}
 // Delete requires the labeled button or Y; Return never confirms removal.
 if(file_dialog==FileDialog::Delete){
  if(c=='y'||c=='Y'){perform_file_operation();return;}
  if(c=='n'||c=='N'){close_file_dialog();return;}
  if((c=='f'||c=='F')&&fm_can_keep()){fm_delete_run(true);return;}
 }
 if(file_dialog==FileDialog::Undelete&&(c==1||c==2)){undel_sel=c==1?(undel_sel?undel_sel-1:0):(undel_sel+1<undel_n?undel_sel+1:undel_sel);undel_show();dirty=true;return;}
 if(c=='\n'&&(file_dialog==FileDialog::Format||file_dialog==FileDialog::BurnKind||file_dialog==FileDialog::Burn))return;                // only the button formats, never Return
 if(c=='\n'&&file_dialog==FileDialog::DriveNote){close_file_dialog();return;}
 if(c=='\n'&&file_dialog!=FileDialog::Delete){perform_file_operation();return;}
 if(file_dialog_input()){
  if(c==8&&operation_length)operation_name[--operation_length]=0;
  else if(c>=32&&c<=126&&c!='/'&&operation_length+1<(file_dialog==FileDialog::Format?12:sizeof operation_name)){
   operation_name[operation_length++]=c;
   operation_name[operation_length]=0;
  }
 }
 if(c==1||c==2||c==12||c==13){
  auto& w=windows[1];
  int columns=(w.w-28)/10,lines=1,column=0;
  for(const char* p=message;*p;++p){
   if(*p=='\n'){++lines;column=0;}
   else{if(column==columns){++lines;column=0;}++column;}
  }
  int visible=(w.h-68-(file_dialog_input()?69:42))/24+1;
  if(visible<1)visible=1;
  dialog_scroll+=c==1?-1:c==2?1:c==12?-4:4;
  if(dialog_scroll>lines-visible)dialog_scroll=lines-visible;
  if(dialog_scroll<0)dialog_scroll=0;
 }
 dirty=true;
}
