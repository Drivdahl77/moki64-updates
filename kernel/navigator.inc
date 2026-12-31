// Navigator state is local to the existing Files window.
// 0.66.29: the Files window can be a program (kernel/fmp.inc, apps/user/files_app.cpp); every function below hands over to it when it is loaded.
constexpr int history_capacity=32, tree_capacity=256, expansion_capacity=24;
char visits[history_capacity][sizeof path]{};
int visit_count=0, visit_current=0;
char address[sizeof path]{}, navigator_title[1080]="Moki Navigator";
bool editing_address=false, address_selected=false;
int address_cursor=0, tree_top=0;
bool location_readable=false;

struct TreeRow {
 char location[sizeof path];
 unsigned depth;
 bool expanded;
};
TreeRow tree[tree_capacity];
char expanded[expansion_capacity][sizeof path]{};
int tree_count=0;
bool tree_truncated=false;
Item pending_items[file_items];

int clamp_list(int value,int low,int high){
 if(high<low)high=low;
 return value<low?low:value>high?high:value;
}

bool child_path(char (&out)[1024],const char* parent,const char* name){
 unsigned n=jfs::length(parent), m=jfs::length(name);
 if(n+m+(n>3)+1>sizeof out)return false;
 copystr(out,parent,sizeof out);
 if(n>3)out[n++]='\\';
 copystr(out+n,name,sizeof out-n);
 return true;
}

void parent_path(char* value){
 unsigned n=jfs::length(value);
 while(n>3&&value[n-1]!='\\')--n;
 value[n>3?n-1:3]=0;
}

bool normalize_path(const char* input,char (&target)[1024]){
 if(!input[0])return false;
 char drive=jfs::fold(input[0]);
 if(input[1]==':'){
  if(drive!='C'&&drive!='B'&&drive!='D'&&drive!='Z')return false;
  target[0]=drive;
  target[1]=':';
  target[2]='\\';
  target[3]=0;
  input+=2;
 }else{
  copystr(target,path,sizeof target);
  if(*input=='/'||*input=='\\')target[3]=0;
 }
 unsigned length=jfs::length(target);
 while(*input){
  while(*input=='/'||*input=='\\')++input;
  const char* start=input;
  while(*input&&*input!='/'&&*input!='\\'){
   if(*input==':')return false;
   ++input;
  }
  unsigned part=input-start;
  if(!part||(part==1&&start[0]=='.'))continue;
  if(part==2&&start[0]=='.'&&start[1]=='.'){
   parent_path(target);
   length=jfs::length(target);
   continue;
  }
  if(length+part+(length>3)>=sizeof target)return false;
  if(length>3)target[length++]='\\';
  for(unsigned n=0;n<part;++n)target[length++]=start[n];
  target[length]=0;
 }
 return true;
}

// 0.66.32: a regular user (not Operator or Admin) has two places on C: -- their own folder, C:\\USERS\\NAME, and C:\\SHARED -- and cannot go above
// them. Other drives (B:, Z:) are unchanged. The file system also refuses other people's files (kernel/accounts_core.inc, include/accounts.hpp).
#include "accounts_core.inc"
bool user_confined(){return session.in&&!session.boosted&&session.level==accounts::Level::User;}
void user_home(char* out,unsigned cap){copystr(out,"C:\\USERS\\",cap);append(out,cap,session.name);}
bool path_under(const char* p,const char* root){
 unsigned n=jfs::length(root);
 for(unsigned i=0;i<n;++i)if(jfs::fold(p[i])!=jfs::fold(root[i]))return false;
 return !p[n]||p[n]=='\\';
}
// The places on C: a regular user sees besides their own folder: SHARED (they may change it) and the folders they only read and run from.
constexpr const char* user_tops[]={"SHARED","APPS","BASIC","DOCS","GAMES","PROGRAMS","STUDIO"};
bool user_path_ok(const char* p){
 if(!user_confined()||(p[0]!='C'&&p[0]!='c'))return true;
 char home[80];user_home(home,sizeof home);
 if(path_under(p,home))return true;
 for(const char* t:user_tops){char top[24];copystr(top,"C:\\",sizeof top);append(top,sizeof top,t);if(path_under(p,top))return true;}
 return false;
}
// "Up" and "Home" for a regular user stop at the top of their places.
bool at_user_top(const char* p){
 if(!user_confined()||(p[0]!='C'&&p[0]!='c'))return false;
 char home[80];user_home(home,sizeof home);
 if(jfs::same(p,home))return true;
 for(const char* t:user_tops){char top[24];copystr(top,"C:\\",sizeof top);append(top,sizeof top,t);if(jfs::same(p,top))return true;}
 return false;
}
// The top folders to show in the tree (their own first, then the others that exist).
unsigned user_roots(char (*out)[80],unsigned max){
 unsigned n=0;if(!user_confined()||!max)return 0;
 user_home(out[n++],80);
 for(const char* t:user_tops){
  if(n>=max)break;char top[80];copystr(top,"C:\\",sizeof top);append(top,sizeof top,t);
  if(filesystem.mounted&&filesystem.resolve(top)>=0)copystr(out[n++],top,80);
 }
 return n;
}
void home_target(char* out,unsigned cap){if(user_confined())user_home(out,cap);else copystr(out,"C:\\",cap);}
constexpr const char* too_many="There are more than 2048 things in this folder, too many for this window. DIR in the Console shows them.";
const char* read_folder(const char* target,unsigned& size,unsigned& id){
 size=0;
 if(is_z_path(target)){   // 0.52.0: the Dell
  if(!hook_up(target))return is_d_path(target)?"There is no disc in D:.":(smbk::keep.want?"Z: is away. MOKI connects it again as soon as the Dell answers.":"Z: is not connected. Type SMB MOUNT Z: HOST SHARE USER in the Console.");
  bool overflow=false;
  if(hooks(target).kind(target)!=2)return "The path is not a directory.";
  const bool ok=b_list(target,[&](const char* name,bool dir,uint32_t bytes){
   if(size==file_items){overflow=true;return false;}
   auto& item=pending_items[size++];
   copystr(item.name,name,sizeof item.name);item.directory=dir;item.size=bytes;item.fat=fat32::Entry{};
   return true;});
  if(!ok)return is_d_path(target)?"The disc could not be read.":"Z: did not answer.";
  if(overflow)return too_many;
 }else if(target[0]=='B'){
  if(!exchange.mounted)return exchange.error;
  fat32::Entry folder{};
  if(!exchange.resolve(target,folder))return exchange.error;
  if(!folder.directory)return "The path is not a directory.";
  bool overflow=false;
  bool ok=exchange.list(folder.cluster,[&](const fat32::Entry& entry){
   if(size==file_items){overflow=true;return false;}
   auto& item=pending_items[size++];
   copystr(item.name,entry.name,sizeof item.name);
   item.directory=entry.directory;
   item.size=entry.size;
   item.fat=entry;
   return true;
  },file_items+1);
  if(!ok)return exchange.error;
  if(overflow)return too_many;
 }else{
  if(!filesystem.mounted)return filesystem.error;
  int directory=filesystem.resolve(target);
  if(directory<0)return filesystem.error;
  id=unsigned(directory);
  if(filesystem.entries()[id].kind!=2)return "The path is not a directory.";
  {char canon[1100];if(filesystem.path(id,canon,sizeof canon)&&!user_path_ok(canon))return "Access denied. That is above your folder.";}
  for(unsigned n=1;n<jfs::capacity;++n){
   const auto& entry=filesystem.entries()[n];
   if(!entry.kind||entry.parent!=id||(jfs::attrs(entry)&(jfs::attr_hidden|jfs::attr_system)))continue;
   if(size==file_items)return too_many;
   auto& item=pending_items[size++];
   copystr(item.name,entry.name,sizeof item.name);
   item.directory=entry.kind==2;
   item.size=entry.size;
   item.id=n;
  }
 }
 for(unsigned gap=3280;gap;gap/=3)for(unsigned n=gap;n<size;++n){   // Shell's way: 2048 names would take the simple way too long
  const Item item=pending_items[n];
  unsigned pos=n;
  while(pos>=gap&&compare(item,pending_items[pos-gap])<0){
   pending_items[pos]=pending_items[pos-gap];
   pos-=gap;
  }
  pending_items[pos]=item;
 }
 return nullptr;
}

int expansion_slot(const char* location){
 for(int i=0;i<expansion_capacity;++i)
  if(expanded[i][0]&&jfs::same(expanded[i],location))return i;
 return -1;
}

char tree_row_letter(int n){const int i=tree_top+n;return i<tree_count?tree[i].location[0]:char(0);}
bool add_tree_row(int index,const char* location,unsigned depth){
 if(tree_count==tree_capacity){tree_truncated=true;return false;}
 for(int i=tree_count++;i>index;--i)tree[i]=tree[i-1];
 auto& row=tree[index];
 copystr(row.location,location,sizeof row.location);
 row.depth=depth;
 row.expanded=expansion_slot(location)>=0;
 return true;
}

bool expand_tree_row(int index){
 const auto row=tree[index];
 static char children[256][256];
 unsigned size=0;
 if(is_z_path(row.location)){   // 0.52.0: the Dell
  if(!hook_up(row.location)){error=hook_off(row.location);return false;}
  if(!b_list(row.location,[&](const char* name,bool dir,uint32_t){
   if(!dir)return true;
   if(size==256){tree_truncated=true;return false;}
   copystr(children[size++],name,sizeof children[0]);return true;})){error="Z: did not answer.";return false;}
 }else if(row.location[0]=='C'){
  int id=filesystem.resolve(row.location);
  if(id<0){error=filesystem.error;return false;}
  for(unsigned i=1;i<jfs::capacity;++i){
   const auto& entry=filesystem.entries()[i];
   if(entry.kind==2&&entry.parent==unsigned(id)&&!(jfs::attrs(entry)&(jfs::attr_hidden|jfs::attr_system))){
    if(size==256){tree_truncated=true;break;}
    copystr(children[size++],entry.name,sizeof children[0]);
   }
  }
 }else{
  fat32::Entry folder{};
  if(!exchange.mounted||!exchange.resolve(row.location,folder)){error=exchange.error;return false;}
  bool ok=exchange.list(folder.cluster,[&](const fat32::Entry& entry){
   if(!entry.directory)return true;
   if(size==256){tree_truncated=true;return false;}
   copystr(children[size++],entry.name,sizeof children[0]);
   return true;
  },256);
  if(!ok){error=exchange.error;return false;}
 }
 for(unsigned i=1;i<size;++i){
  char name[256];
  copystr(name,children[i],sizeof name);
  unsigned j=i;
  while(j&&name_order(name,children[j-1])<0){
   copystr(children[j],children[j-1],sizeof children[j]);
   --j;
  }
  copystr(children[j],name,sizeof children[j]);
 }
 for(unsigned i=0;i<size;++i){
  char child[1024];
  if(!child_path(child,row.location,children[i])){tree_truncated=true;continue;}
  if(!add_tree_row(++index,child,row.depth+1))break;
 }
 return true;
}

void clamp_lists(){
 top=clamp_list(top,0,int(count)-visible_rows());
 tree_top=clamp_list(tree_top,0,tree_count-visible_rows());
}

void rebuild_tree(){
 tree_count=0;
 tree_truncated=false;
 if(user_confined()){char r[8][80];const unsigned n=user_roots(r,8);for(unsigned i=0;i<n;++i)add_tree_row(tree_count,r[i],0);}
 else add_tree_row(0,"C:\\",0);
 if(exchange.mounted)add_tree_row(tree_count,"B:\\",0);
 if(d_mounted())add_tree_row(tree_count,"D:\\",0);
 if(z_mounted())add_tree_row(tree_count,"Z:\\",0);
 for(int i=0;i<tree_count;++i)
  if(tree[i].expanded&&!expand_tree_row(i))tree[i].expanded=false;
 clamp_lists();
}

void report_navigation_error(const char* message){
 error=message;
 dirty=true;
 log("GUI: Navigator error ");
 log(message);
 log("\n");
}

bool load_location(const char* target,bool preserve){
 unsigned next_count=0,next_id=0;
 const char* failure=read_folder(target,next_count,next_id);
 if(failure){report_navigation_error(failure);return false;}
 char selected_name[256]="";
 if(preserve&&selected>=0&&selected<int(count))
  copystr(selected_name,items[selected].name,sizeof selected_name);
 char canonical[sizeof path];
 if(target[0]=='C'){
  if(!filesystem.path(next_id,canonical,sizeof canonical)){
   report_navigation_error(filesystem.error);
   return false;
  }
 }else copystr(canonical,target,sizeof canonical);
 copystr(path,canonical,sizeof path);
 drive_b=path[0]=='B';
 drive_z=is_z_path(path);
 cdir=next_id;
 location_readable=true;
 count=next_count;
 selected=preserve?-1:count?0:-1;
 if(!preserve)top=0;
 for(unsigned i=0;i<count;++i){
  items[i]=pending_items[i];
  if(selected_name[0]&&jfs::same(selected_name,items[i].name))selected=int(i);
 }
 error=nullptr;
 reset_click();
 copystr(navigator_title,"Moki Navigator - ",sizeof navigator_title);
 append(navigator_title,sizeof navigator_title,path);
 clamp_lists();
 dirty=true;
 log("GUI: Files refreshed ");
 log(path);
 log("\n");
 return true;
}

void refresh(){
 if(!user_path_ok(path)){char h[80];home_target(h,sizeof h);copystr(path,h,sizeof path);visit_count=0;}
 const bool was_program=fmp_on();
 if(fmp_use()){if(was_program)fmp_refresh();return;}
 if(load_location(path,visit_count!=0)){
  if(!visit_count){copystr(visits[0],path,sizeof path);visit_count=1;}
 }else{
  location_readable=false;
  count=0;
  selected=-1;
  top=0;
 }
 rebuild_tree();
}

void navigate(const char* target){
 if(fmp_use()){fmp_open(target);return;}
 char normalized[sizeof path];
 if(!normalize_path(target,normalized)){
  report_navigation_error("Enter a path on C:, B:, D: or Z:.");
  return;
 }
 char previous[sizeof path];
 copystr(previous,path,sizeof previous);
 if(!load_location(normalized,jfs::same(path,normalized)))return;
 if(!visit_count){copystr(visits[0],previous,sizeof path);visit_count=1;}
 if(jfs::same(previous,path))return;
 visit_count=visit_current+1;
 if(visit_count==history_capacity){
  for(int i=1;i<visit_count;++i)copystr(visits[i-1],visits[i],sizeof path);
  --visit_count;
 }
 visit_current=visit_count++;
 copystr(visits[visit_current],path,sizeof path);
}

void history_step(int delta){
 int next=visit_current+delta;
 if(next>=0&&next<visit_count&&load_location(visits[next],false))visit_current=next;
}

void up(){
 if(!path[3]||at_user_top(path))return;
 char parent[sizeof path];
 copystr(parent,path,sizeof parent);
 parent_path(parent);
 navigate(parent);
}

void reveal(){
 if(selected>=0){
  if(selected<top)top=selected;
  if(selected>=top+visible_rows())top=selected-visible_rows()+1;
 }
 clamp_lists();
 dirty=true;
}

void cancel_address(){
 if(fmp_on()){fmp_blur();return;}
 if(editing_address){editing_address=false;dirty=true;}
}

bool can_create_folder(){
 if(drive_z)return location_readable&&path[0]=='Z'&&z_mounted();
 if(drive_b)return location_readable&&exchange.mounted&&exchange.writable;
 return location_readable&&filesystem.mounted&&!filesystem.failed;
}

void new_folder();

struct NavControl {int x,w;const char* label;bool enabled;};
void nav_controls(NavControl (&controls)[6]){
 controls[0]={10,58,"Back",visit_current>0};
 controls[1]={74,86,"Forward",visit_current+1<visit_count};
 controls[2]={166,42,"Up",path[3]!=0&&!at_user_top(path)};
 {char h[80];home_target(h,sizeof h);controls[3]={214,58,"Home",!jfs::same(path,h)};}
 controls[4]={278,86,"Refresh",true};
 controls[5]={370,116,"New Folder",can_create_folder()};
}

bool contents_hit(const Window& w){
 return hit(w.x+sidebar,w.y+rows_y,w.w-sidebar-20,visible_rows()*row_height);
}

void paint_scrollbar(int x,int y,int total,int offset,int visible){
 int h=visible*row_height;
 box(x,y,12,h,0x17242e);
 if(total<=visible)return;
 int thumb=h*visible/total;
 if(thumb<8)thumb=8;
 box(x+1,y+(h-thumb)*offset/(total-visible),10,thumb,0x6395ae);
}

int scroll_click(int y,int total,int visible){
 int h=visible*row_height;
 if(total<=visible)return 0;
 int thumb=h*visible/total;
 if(thumb<8)thumb=8;
 return clamp_list((pointer_y-y-thumb/2)*(total-visible)/(h-thumb),0,total-visible);
}

void paint_files(Window& w){
 if(fmp_on()){fmp_paint(w);return;}
 int x=w.x,y=w.y,r=x+w.w,body=y+rows_y;
 NavControl controls[6];
 nav_controls(controls);
 for(const auto& control:controls){
  int xx=x+control.x;
  if(control.enabled)button(xx,y+37,control.w,control.label);
  else{
   box(xx,y+37,control.w,30,0x293640);
   label(xx+8,y+42,control.label,0x8696a2);
  }
 }
 int columns=(w.w-32)/10;
 int offset=editing_address&&address_cursor>=columns?address_cursor-columns+1:0;
 box(x+10,y+74,w.w-20,26,editing_address?0x15232d:0x304657);
 if(editing_address&&address_selected)
  box(x+15,y+76,10*clamp_list(int(jfs::length(address))-offset,0,columns),22,0x345c73);
 label(x+16,y+77,(editing_address?address:path)+offset,0xe9eef2,columns);
 if(editing_address)box(x+16+(address_cursor-offset)*10,y+96,9,1,0xffffff);
 label(x+10,y+104,"Folders",0x98b4c6);
 label(x+sidebar+13,y+104,"Name",0x98b4c6);
 box(x+sidebar-3,body-24,1,w.h-rows_y-footer+24,0x627685);
 int visible=visible_rows();
 for(int n=0;n<visible&&tree_top+n<tree_count;++n){
  const auto& row=tree[tree_top+n];
  int xx=x+9+int(row.depth<5?row.depth:5)*10, yy=body+n*row_height;
  if(jfs::same(row.location,path))box(x+5,yy,sidebar-25,row_height,0x345c73);
  label(xx,yy,row.expanded?"-":"+",0xb9dce8);
  const char* name=row.location;
  if(row.depth){
   for(const char* cursor=name;*cursor;++cursor)if(*cursor=='\\')name=cursor+1;
  }else name=row.location[0]=='C'&&row.location[3]?row.location+(row.location[3]=='U'?9:3):row.location[0]=='C'?"C: JoeFS":row.location[0]=='Z'?"Z: Dell":row.location[0]=='D'?"D: Disc":"B: Drive";
  label(xx+15,yy,name,0xffffff,10000,x+sidebar-21);
 }
 for(int n=0;n<visible&&top+n<int(count);++n){
  int i=top+n, yy=body+n*row_height;
  if(i==selected)box(x+sidebar+3,yy,w.w-sidebar-24,row_height,0x345c73);
  paint_file_icon(x+sidebar+12,yy+2,items[i]);
  label(x+sidebar+36,yy+2,items[i].name,0xffffff,10000,r-22);
 }
 if(!count)label(x+sidebar+12,body,"Empty folder");
 paint_scrollbar(x+sidebar-18,body,tree_count,tree_top,visible);
 paint_scrollbar(r-17,body,count,top,visible);
 char status[1150]="", number[24];
 if(error)copystr(status,error,sizeof status);
 else{
  decimal(count,number);append(status,sizeof status,number);
  append(status,sizeof status,count==1?" item":" items");
  append(status,sizeof status,selected>=0?" | 1 selected | ":" | 0 selected | ");
  append(status,sizeof status,path);
  if(tree_truncated)append(status,sizeof status," | Tree limit");
 }
 int bottom=y+w.h-footer;
 box(x+5,bottom,w.w-10,1,0x627685);
 label(x+10,bottom+6,status,error?0xffca8b:0xb9dce8,10000,r-10);
}

void begin_address(){
 editing_address=true;
 address_selected=false;
 copystr(address,path,sizeof address);
 address_cursor=int(jfs::length(address));
 dirty=true;
}

void address_key(char c){
 if(key_ctrl&&(c=='a'||c=='A')){address_selected=true;dirty=true;return;}
 if(address_selected){
  address_selected=false;
  if(c==7||c==8||(c>=32&&c<=126)){
   address[0]=0;
   address_cursor=0;
   if(c==7||c==8){dirty=true;return;}
  }else if(c==3)address_cursor=0;
 }
 int length=int(jfs::length(address));
 if(c==27)cancel_address();
 else if(c=='\n'){cancel_address();navigate(address);}
 else if(c==3||c==4)address_cursor=clamp_list(address_cursor+(c==3?-1:1),0,length);
 else if(c==5||c==6)address_cursor=c==5?0:length;
 else if((c==8&&address_cursor>0)||(c==7&&address_cursor<length)){
  if(c==8)--address_cursor;
  for(int i=address_cursor;i<length;++i)address[i]=address[i+1];
 }else if(c>=32&&c<=126&&length+1<int(sizeof address)){
  for(int i=length;i>=address_cursor;--i)address[i+1]=address[i];
  address[address_cursor++]=c;
 }
 dirty=true;
}

void toggle_tree(const char* location){
 int slot=expansion_slot(location);
 if(slot>=0)expanded[slot][0]=0;
 else{
  for(slot=0;slot<expansion_capacity&&expanded[slot][0];++slot){}
  if(slot==expansion_capacity){report_navigation_error("Folder tree expansion limit reached.");return;}
  copystr(expanded[slot],location,sizeof expanded[slot]);
 }
 error=nullptr;
 rebuild_tree();
 dirty=true;
}

void navigator_click(Window& w){
 if(fmp_on()){fmp_click(w);return;}
 int x=w.x,y=w.y, body=y+rows_y;
 if(hit(x+10,y+74,w.w-20,26)){
  if(!editing_address)begin_address();
  return;
 }
 cancel_address();
 NavControl controls[6];
 nav_controls(controls);
 for(int i=0;i<6;++i){
  const auto& control=controls[i];
  if(!hit(x+control.x,y+37,control.w,30))continue;
  if(!control.enabled)return;
  switch(i){
   case 0:history_step(-1);break;
   case 1:history_step(1);break;
   case 2:up();break;
   case 3:{char h[80];home_target(h,sizeof h);navigate(h);}break;
   case 4:refresh();break;
   case 5:new_folder();break;
  }
  return;
 }
 int h=visible_rows()*row_height;
 if(hit(x+sidebar-18,body,12,h))tree_top=scroll_click(body,tree_count,visible_rows());
 else if(hit(x+w.w-17,body,12,h))top=scroll_click(body,count,visible_rows());
 else if(hit(x+6,body,sidebar-26,h)){
  int i=tree_top+(pointer_y-body)/row_height;
  if(i<tree_count){
   const auto& row=tree[i];
   int toggle=x+9+int(row.depth<5?row.depth:5)*10;
   if(pointer_x>=toggle&&pointer_x<toggle+14)toggle_tree(row.location);
   else navigate(row.location);
  }
 }else if(contents_hit(w)){
  int row=top+(pointer_y-body)/row_height;
  if(row<int(count)){
   uint64_t now=click_time();
   bool twice=row==selected&&row==last_row&&double_click_ticks&&click_gap(now)<=double_click_ticks/1200*double_click_limit_ms;
   selected=last_row=row;
   last_click=now;
   if(twice)open_item();
  }else{selected=-1;reset_click();}
 }
 dirty=true;
}

void navigator_key(char c){
 if(fmp_on()){fmp_key(c);return;}
 if(c==17){cancel_address();refresh();return;}
 if(key_ctrl&&(c=='l'||c=='L')){begin_address();address_selected=true;return;}
 if(editing_address){address_key(c);return;}
 if(c=='\t'){begin_address();address_selected=true;return;}
 if(c==1||c==2||c==12||c==13){
  int delta=c==1?-1:c==2?1:c==12?-visible_rows():visible_rows();
  if(count)selected=clamp_list(selected<0?0:selected+delta,0,int(count)-1);
  reveal();
 }else if(c=='\n')open_item();
 else if(c==8)up();
 else if(c=='r'||c=='R')refresh();
 else if(c=='c'||c=='C'){char h[80];home_target(h,sizeof h);navigate(h);}
 else if(c=='b'||c=='B')navigate("B:\\");
 else if((c=='z'||c=='Z')&&z_mounted())navigate("Z:\\");
 else if(c==27){error=nullptr;dirty=true;}
}

void navigator_wheel(int ticks){
 if(file_dialog==FileDialog::BurnNames){bn_wheel(ticks);return;}
 auto& w=windows[0];
 if(focus!=0||!w.open||w.hidden||menu||file_menu||file_dialog!=FileDialog::None)return;
 if(window_at_pointer()!=navigator_window)return;
 if(fmp_on()){fmp_wheel(ticks);return;}
 int body=w.y+rows_y,h=visible_rows()*row_height;
 if(hit(w.x+5,body,sidebar-5,h))tree_top-=3*ticks;
 else if(hit(w.x+sidebar,body,w.w-sidebar-5,h))top-=3*ticks;
 else return;
 reset_click();
 clamp_lists();
 dirty=true;
}
