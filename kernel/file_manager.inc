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

enum class FileDialog { None, Details, Rename,NewFolder, Copy, Delete, Move };
FileDialog file_dialog=FileDialog::None;
bool file_menu=false,menu_on_item=false;
int file_menu_x=0,file_menu_y=0,file_menu_choice=0;
constexpr int context_width=168,context_row=28;
const char* file_actions[]={"Open","Rename","Copy","Move","Delete","Properties"};   // 0.63.6: Move added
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

bool action_enabled(int action){
 if(!menu_on_item)return action==0;
 if(action==0||action==5)return true;
 if(drive_z)return z_mounted();   // 0.62.3: on Z: files can be copied, renamed (moved) and deleted
 if(drive_b)return exchange.mounted&&exchange.writable;   // 0.27.0: B: can be changed too
 if(!filesystem.mounted||filesystem.failed)return false;
 return true;
}
int context_count(){return menu_on_item?6:1;}
void dismiss_file_menu(){file_menu=false;dirty=true;}

void file_context(){
 dismiss_file_menu();
 reset_click();
 auto& w=windows[0];
 if(!w.open||w.hidden||!contents_hit(w))return;
 if(window_at_pointer()!=navigator_window)return;
 focus_window(0);
 if(fmp_on()){const int where=fmp_context(w);if(!where)return;menu_on_item=where==1;}   // 0.66.29: the program picks the item
 else{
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
  label(x+12,yy+4,menu_on_item?file_actions[i]:"Refresh",
        action_enabled(i)?0xffffff:0x8f9da8);
 }
}

void close_file_dialog(){
 file_dialog=FileDialog::None;
 windows[1].open=false;
 focus_window(0);
}
// ---- 0.62.2: copy and move between folders and drives (C:, B:, Z:) ---------------------------------------
// The whole file is read into memory, then written to the other place. Folders are not copied.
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
const char* fm_transfer(const char* src,const char* dst_in,bool move){
 char dst[1280];
 // a drive-less name with a backslash belongs to the drive being looked at
 if(fm_has_drive(dst_in))copystr(dst,dst_in,sizeof dst);else{dst[0]=path[0];dst[1]=':';dst[2]=0;append(dst,sizeof dst,dst_in);}
 const char* base=src;for(const char* q=src;*q;++q)if(*q=='\\')base=q+1;
 const unsigned dl=unsigned(jfs::length(dst));
 if(dl&&dst[dl-1]=='\\'){append(dst,sizeof dst,base);}
 else if(any_folder(dst)){append(dst,sizeof dst,"\\");append(dst,sizeof dst,base);}
 if(jfs::same(src,dst))return "That is the same place.";
 uint64_t size=0;
 if(fm_is_dir(src))return fm_folder_transfer(src,dst,move);
 if(!fm_size(src,size))return "That is not there.";
 if(fm_exists(dst))return "A file with that name is already there.";
 const bool sb=is_b_path(src),db=is_b_path(dst);
 if(!sb&&!db&&filesystem.mounted){   // inside C: the file system does it itself
  if(move){if(!filesystem.rename(src,dst,false,true))return filesystem.error;return nullptr;}
  if(!filesystem.copy_file(src,dst))return filesystem.error;return nullptr;
 }
 if(size>0x7fffffffull)return "That file is too big to copy here.";
 uint8_t* buf=st_stage_alloc(size?size:1);
 if(!buf)return "There is not enough free memory to copy this file.";
 const char* err=nullptr;
 if(sb){uint64_t got=0;err=b_read_all(src,buf,size,got);if(!err&&got!=size)err="The file could not be read all the way.";}
 else{
  const int id=filesystem.resolve(src);
  for(uint64_t at=0;at<size&&!err;){const unsigned n=unsigned(size-at<(1u<<20)?size-at:(1u<<20));
   if(!filesystem.read_at(unsigned(id),at,buf+at,n))err=filesystem.error;at+=n;}
 }
 if(!err){
  if(db)err=b_write_all(dst,buf,uint32_t(size));
  else if(!filesystem.store_text(dst,buf,size_t(size)))err=filesystem.error;
 }
 st_stage_free(buf,size?size:1);
 if(err)return err;
 if(move){
  if(sb){if(is_z_path(src)){const char* e=zhooks.remove?zhooks.remove(src,false):"Z: is not connected.";if(e)return e;}
         else if(!exchange.remove(src))return exchange.error;}
  else{const uint64_t now=clock_now();if(!(filesystem.cleanup(now)&&filesystem.protected_delete(src,now)))return filesystem.error;}
 }
 return nullptr;
}
bool fm_pathlike(const char* n){for(;*n;++n)if(*n==':'||*n=='\\')return true;return false;}

void perform_file_operation(){
 auto action=file_dialog;
 if(action==FileDialog::Details){close_file_dialog();return;}
 if(action!=FileDialog::Delete&&!operation_length)return;
 bool ok=false;
 const char* failure=nullptr;
 if(drive_z){
  if(action==FileDialog::Delete){failure=zhooks.remove?zhooks.remove(operation_source,operation_directory):"Z: is not connected.";ok=!failure;}
  else{char dest[1280];if(fm_pathlike(operation_name))copystr(dest,operation_name,sizeof dest);else item_path(dest,sizeof dest,operation_name);
   failure=fm_transfer(operation_source,dest,action==FileDialog::Rename||action==FileDialog::Move);ok=!failure;}
 }else if(fm_pathlike(operation_name)&&action!=FileDialog::Delete){
  failure=fm_transfer(operation_source,operation_name,action==FileDialog::Rename||action==FileDialog::Move);ok=!failure;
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
  if(action==FileDialog::Rename||action==FileDialog::Move)ok=filesystem.rename(operation_source,dest,false,true);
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
 dismiss_file_menu();
 if(!action_enabled(action))return;
 if(!menu_on_item){refresh();return;}
 if(action==0){open_item();return;}
 const auto& item=items[selected];
 if(action==5){properties(item);return;}
 item_path(operation_source,sizeof operation_source,item.name);
 operation_directory=item.directory;
 operation_length=0;
 operation_name[0]=0;
 char body[1500]="";
 if(action==4){
  if(drive_z)append(body,sizeof body,item.directory?"Delete this empty folder from Z: (the Dell)?\n":"Delete this file from Z: (the Dell)? There is no UNDELETE there.\n");
  else if(drive_b)append(body,sizeof body,item.directory?"Delete this empty folder from B:?\n":"Delete this file from B:? B: has no UNDELETE.\n");
  else append(body,sizeof body,item.directory?"Delete this empty folder?\n":"Delete this file? UNDELETE protection applies.\n");
  append(body,sizeof body,operation_source);
  show_dialog("Confirm Delete",body);
  file_dialog=FileDialog::Delete;
 }else{
  append(body,sizeof body,action==1?"Enter a new name for it in this folder.\n":action==3?"Type the folder to MOVE it to, like Z:\\MUSIC\\ or C:\\DOCS\\ (or a full new name). Folders move with everything in them.\n":"Enter a name for the copy in this folder, or a folder to copy it to, like Z:\\MUSIC\\ or C:\\DOCS\\ . Folders copy with everything in them.\n");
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
 return file_dialog==FileDialog::Rename||file_dialog==FileDialog::Copy||file_dialog==FileDialog::Move;
}
void paint_file_dialog(Window& w){
 int buttons=w.y+w.h-38;
 int bottom=buttons-(file_dialog_input()?31:4);
 multiline(w.x+14,w.y+48,message,w.x+w.w-14,bottom,dialog_scroll);
 if(file_dialog_input()){
  box(w.x+14,buttons-29,w.w-28,24,0x15232d);
  int columns=(w.w-42)/10;
  unsigned skip=operation_length>=unsigned(columns)?operation_length-columns+1:0;
  label(w.x+20,buttons-27,operation_name+skip);
 }
 if(file_dialog==FileDialog::Details)button(w.x+w.w-84,buttons,72,"Close");
 else{
  button(w.x+w.w-170,buttons,76,"Cancel");
  button(w.x+w.w-84,buttons,72,file_dialog==FileDialog::Delete?"Delete":"OK");
 }
}
void file_dialog_click(){
 auto& w=windows[1];
 int y=w.y+w.h-38;
 if(hit(w.x+w.w-36,w.y,36,30)){close_file_dialog();return;}   // the title bar's close button
 if(file_dialog!=FileDialog::Details&&hit(w.x+w.w-170,y,76,30)){close_file_dialog();return;}
 if(hit(w.x+w.w-84,y,72,30))perform_file_operation();
}
void file_dialog_key(char c){
 if(c==27){close_file_dialog();return;}
 // Delete requires the labeled button or Y; Return never confirms removal.
 if(file_dialog==FileDialog::Delete){
  if(c=='y'||c=='Y'){perform_file_operation();return;}
  if(c=='n'||c=='N'){close_file_dialog();return;}
 }
 if(c=='\n'&&file_dialog!=FileDialog::Delete){perform_file_operation();return;}
 if(file_dialog_input()){
  if(c==8&&operation_length)operation_name[--operation_length]=0;
  else if(c>=32&&c<=126&&c!='/'&&operation_length+1<sizeof operation_name){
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
