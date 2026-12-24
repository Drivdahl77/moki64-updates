// New Folder uses the Navigator's canonical parent for both display and creation.
enum class FolderButton { None, OK, Cancel };
struct NewFolderState {
 char parent[sizeof path];
 char display_path[3*sizeof path];
 int cursor, input_start, path_start;
 const char* failure;
 FolderButton captured, pending;
 bool depressed, caret, acknowledged, escaped_path;
 uint64_t caret_at, pressed_at;
};
NewFolderState folder{};

uint64_t folder_elapsed(uint64_t now,uint64_t start){
 return click_timer_port?(now-start)&0xffffffu:now-start;
}
uint64_t folder_interval(unsigned milliseconds){
 return (double_click_ticks?double_click_ticks:1200000000ull)*milliseconds/1200;
}
void reset_folder_caret(){
 folder.caret=true;
 folder.caret_at=click_time();
}
void new_folder(){
 if(!can_create_folder())return;
 folder={};
 copystr(folder.parent,path,sizeof folder.parent);
 // The GUI font covers ASCII. Escape unsupported UTF-8 bytes visibly so
 // different paths cannot be rendered as the same sequence of question marks.
 for(const char* p=folder.parent;*p;++p)
  if(uint8_t(*p)>127)folder.escaped_path=true;
 if(!folder.escaped_path)copystr(folder.display_path,folder.parent,sizeof folder.display_path);
 else{
  constexpr char hex_digits[]="0123456789ABCDEF";
  char* out=folder.display_path;
  for(const char* p=folder.parent;*p;++p){
   uint8_t byte=uint8_t(*p);
   if(byte>127||byte=='%'){
    *out++='%';
    *out++=hex_digits[byte>>4];
    *out++=hex_digits[byte&15];
   }else *out++=*p;
  }
  *out=0;
 }
 operation_length=0;
 operation_name[0]=0;
 show_dialog("New Folder","");
 file_dialog=FileDialog::NewFolder;
 auto& w=windows[1];
 if(!w.max){w.h=240;fit(w);}
 reset_folder_caret();
}

int folder_path_columns(const Window& w){return (w.w-28)/10;}
int folder_input_columns(const Window& w){return (w.w-42)/10;}
void reveal_folder_cursor(){
 int columns=folder_input_columns(windows[1]);
 if(folder.cursor<folder.input_start)folder.input_start=folder.cursor;
 if(folder.cursor>=folder.input_start+columns)folder.input_start=folder.cursor-columns+1;
}
void paint_folder_input(const Window& w){
 int y=w.y+104;
 box(w.x+14,y,w.w-28,24,0x15232d);
 label(w.x+20,y+2,operation_name+folder.input_start,0xffffff,folder_input_columns(w));
 if(focus==1&&folder.caret){
  int x=w.x+19+(folder.cursor-folder.input_start)*10;
  box(x,y+3,2,18,0xffda7b);
 }
}
int folder_button_x(const Window& w,FolderButton id){
 return w.x+w.w-(id==FolderButton::OK?84:170);
}
int folder_button_width(FolderButton id){return id==FolderButton::OK?72:76;}
void paint_folder_button(const Window& w,FolderButton id,const char* name){
 int x=folder_button_x(w,id),y=w.y+w.h-38,width=folder_button_width(id);
 if((folder.captured==id&&folder.depressed)||folder.pending==id){
  press_face(x,y,width,30);   // 0.27.0: the same pressed-in look as every dialog button
  label(x+10,y+7,name);
 }else button(x,y,width,name);
}
void paint_new_folder(const Window& w){
 int columns=folder_path_columns(w);
 int length=int(jfs::length(folder.display_path));
 label(w.x+14,w.y+39,folder.escaped_path?"Current location (%XX)":"Current location");
 if(length>columns)label(w.x+14,w.y+131,"Up/Down or PgUp/PgDn to scroll",0xb9c8d4);
 int x=w.x+14, y=w.y+63;
 if(length<=columns)label(x,y,folder.display_path,0xffffff,columns);
 else{
  label(x,y,folder.path_start?"<":" ");
  label(x+10,y,folder.display_path+folder.path_start,0xffffff,columns-2);
  if(folder.path_start+columns-2<length)label(x+10*(columns-1),y,">");
 }
 paint_folder_input(w);
 label(w.x+14,w.y+84,"Folder name");
 if(folder.failure)multiline(w.x+14,w.y+(length>columns?154:139),folder.failure,w.x+w.w-14,w.y+w.h-42);
 paint_folder_button(w,FolderButton::Cancel,"Cancel");
 paint_folder_button(w,FolderButton::OK,"OK");
}

void submit_new_folder(){
 char destination[sizeof path];
 if(!operation_length)folder.failure="Enter a folder name.";
 else if(folder.parent[0]!='B'&&!is_z_path(folder.parent)&&!jfs::name_ok(operation_name))folder.failure="Invalid folder name.";
 else if(!child_path(destination,folder.parent,operation_name))
  folder.failure="Full path is too long (1023 bytes maximum).";
 else if(is_z_path(folder.parent)?bool(folder.failure=hooks(folder.parent).make_dir?hooks(folder.parent).make_dir(destination):hook_off(folder.parent)):folder.parent[0]=='B'?!exchange.make_dir(destination):!filesystem.create(destination,true)){
  if(!is_z_path(folder.parent))folder.failure=folder.parent[0]=='B'?exchange.error:filesystem.error;
 }
 else{
  close_file_dialog();
  refresh();
  for(unsigned i=0;i<count;++i){
   if(!jfs::same(items[i].name,operation_name))continue;
   selected=int(i);
   reveal();
   break;
  }
  return;
 }
 log("GUI: New Folder error ");
 log(folder.failure);
 log("\n");
 reset_folder_caret();
 dirty=true;
}

void queue_folder_button(FolderButton id){
 folder.pending=id;
 folder.acknowledged=false;
 dirty=true;
}
void new_folder_pointer(bool press,bool held){
 const auto& w=windows[1];
 if(folder.pending!=FolderButton::None)return;
 int y=w.y+w.h-38;
 if(folder.captured!=FolderButton::None){
  auto id=folder.captured;
  bool inside=hit(folder_button_x(w,id),y,folder_button_width(id),30);
  if(held){
   if(folder.depressed!=inside){folder.depressed=inside;dirty=true;}
  }else{
   folder.captured=FolderButton::None;
   folder.depressed=false;
   if(inside)queue_folder_button(id);
   else dirty=true;
  }
  return;
 }
 if(!press)return;
 if(hit(w.x+w.w-36,w.y,36,30)){close_file_dialog();return;}   // the title bar's close button
 constexpr FolderButton buttons[]={FolderButton::OK,FolderButton::Cancel};
 for(auto id:buttons){
  if(!hit(folder_button_x(w,id),y,folder_button_width(id),30))continue;
  folder.captured=id;
  folder.depressed=true;
  dirty=true;
  return;
 }
 if(hit(w.x+14,w.y+104,w.w-28,24)){
  folder.cursor=clamp_list(folder.input_start+(pointer_x-w.x-15)/10,0,int(operation_length));
  reveal_folder_cursor();
  reset_folder_caret();
  dirty=true;
 }
}
void new_folder_key(char c){
 if(c==27){close_file_dialog();return;}
 if(folder.pending!=FolderButton::None||folder.captured!=FolderButton::None)return;
 if(c=='\n'){queue_folder_button(FolderButton::OK);return;}
 if(c==1||c==2||c==12||c==13){
  int page=folder_path_columns(windows[1])-2;
  int step=c==1?-1:c==2?1:c==12?-page:page;
  int length=int(jfs::length(folder.display_path));
  if(length>page+2)folder.path_start=clamp_list(folder.path_start+step,0,length-page);
 }else if(c==3||c==4)folder.cursor=clamp_list(folder.cursor+(c==3?-1:1),0,int(operation_length));
 else if(c==5||c==6)folder.cursor=c==5?0:int(operation_length);
 else if((c==8&&folder.cursor>0)||(c==7&&folder.cursor<int(operation_length))){
  if(c==8)--folder.cursor;
  for(unsigned i=unsigned(folder.cursor);i<operation_length;++i)operation_name[i]=operation_name[i+1];
  --operation_length;
  folder.failure=nullptr;
 }else if(c>=32&&c<=126){
  if(operation_length+1==sizeof operation_name)folder.failure="Folder names are limited to 127 bytes.";
  else{
   for(int i=int(operation_length);i>=folder.cursor;--i)operation_name[i+1]=operation_name[i];
   operation_name[folder.cursor++]=c;
   ++operation_length;
   folder.failure=nullptr;
  }
 }
 reveal_folder_cursor();
 reset_folder_caret();
 dirty=true;
}
void advance_new_folder(){
 if(folder.pending==FolderButton::None||!folder.acknowledged)return;
 if(folder_elapsed(click_time(),folder.pressed_at)<folder_interval(120))return;
 auto id=folder.pending;
 folder.pending=FolderButton::None;
 if(id==FolderButton::OK)submit_new_folder();
 else close_file_dialog();
}
// Called after the normal paint/pointer pass. Acknowledgement starts only once
// the pressed frame is on screen. Blinking copies only the name field.
void update_folder_caret(){
 const auto& w=windows[1];
 uint64_t now=click_time();
 if(folder.pending!=FolderButton::None&&!folder.acknowledged){
  folder.pressed_at=now;
  folder.acknowledged=true;
 }
 if(focus!=1||w.hidden||folder_elapsed(now,folder.caret_at)<folder_interval(500))return;
 folder.caret_at=now;
 folder.caret=!folder.caret;
 fb=&canvas;
 paint_folder_input(w);
 for(int y=w.y+104;y<w.y+128;++y){
  auto* dst=reinterpret_cast<volatile uint32_t*>(reinterpret_cast<uintptr_t>(screen->address)+y*screen->pitch);
  for(int x=w.x+14;x<w.x+w.w-14;++x)dst[x]=buffer[y*width+x];
 }
 present_pointer();
}
