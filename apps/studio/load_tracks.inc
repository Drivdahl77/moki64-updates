// Batch import stages audio in private pages. Only a complete batch changes the song.
struct StTrackLoad {
 struct File {
  int16_t* pages[studio::max_pages];
  uint32_t frames;
  unsigned track;
  int row;
 };
 File files[studio::track_count];
 unsigned total, done;
};
StTrackLoad st_load_tracks;

unsigned st_files_selected(){
 unsigned count=0;
 for(int i=0;i<stf.fl_count;++i)if(stf.selected[i])++count;
 return count;
}

void st_select_file(int row){
 if(!key_ctrl)for(auto& selected:stf.selected)selected=false;
 if(key_shift&&stf.anchor>=0){
  const int first=row<stf.anchor?row:stf.anchor;
  const int last=row>stf.anchor?row:stf.anchor;
  for(int i=first;i<=last;++i)if(!stf.fl_dir[i])stf.selected[i]=true;
 }else{
  stf.selected[row]=!stf.selected[row];
  stf.anchor=row;
 }
 sts.status[0]=0;
 dirty=true;
}

void st_load_tracks_clear(){
 for(unsigned i=0;i<st_load_tracks.total;++i){
  auto& file=st_load_tracks.files[i];
  for(auto& page:file.pages)if(page){st_song.put_page(page);page=nullptr;}
  file.frames=0;
 }
 st_load_tracks.total=st_load_tracks.done=0;
}

void st_load_tracks_cancel(){
 st_load_tracks_clear();
 sts.prompt=StPrompt::None;
 st_say("Loading canceled. The song was left as it was.");
}

void st_load_tracks_start(){
 const unsigned count=st_files_selected();
 unsigned available=0;
 for(unsigned t=0;t<studio::track_count;++t)if(!st_song.has_audio(t))++available;
 if(!count){st_say("Select one or more audio files first.",true);return;}
 if(count>available){
  char message[112]="Selected ";
  studio::cat_num(message,sizeof message,count);
  studio::cat(message,sizeof message," files. Empty tracks available: ");
  studio::cat_num(message,sizeof message,available);
  studio::cat(message,sizeof message,". Reduce the selection.");
  st_say(message,true);
  return;
 }
 if(sts.recording){st_say("Stop recording before loading tracks.",true);return;}
 if(sts.playing)st_stop();

 unsigned next_track=0;
 for(int row=0;row<stf.fl_count;++row)if(stf.selected[row]){
  while(st_song.has_audio(next_track))++next_track;
  auto& file=st_load_tracks.files[st_load_tracks.total++];
  file.row=row;
  file.track=next_track++;
 }
 st_say("Loading tracks...");
}

const char* st_stage_track(StTrackLoad::File& file){
 const char* name=stf.fl_name[file.row];
 char path[sizeof sts.field];
 studio::copy(path,stf.fl_folder,sizeof path);
 if(studio::len(path)+studio::len(name)>=sizeof path)return "File path is too long.";
 studio::cat(path,sizeof path,name);

 studio::WavReader reader;
 const char* failure=nullptr;
 const char* error=st_read(path,[&](const uint8_t* bytes,unsigned size){
  return reader.feed(bytes,size,[&](int16_t sample){
   const uint32_t frame=file.frames;
   if(frame>=studio::max_frames){failure="Audio exceeds ten minutes.";return false;}
   if(sample){
    auto& page=file.pages[frame/studio::page_frames];
    if(!page){
     page=st_song.get_page();
     if(!page){failure=st_song.error;return false;}
     for(unsigned i=0;i<studio::page_frames;++i)page[i]=0;
    }
    page[frame%studio::page_frames]=sample;
   }
   ++file.frames;
   return true;
  })&&reader.state!=studio::WavReader::Done;
 });
 if(error)return error;
 if(failure)return failure;
 if(reader.state==studio::WavReader::Bad)return reader.error;
 if(reader.state!=studio::WavReader::Done||reader.frame_have)return "Audio file ended before all samples could be read.";
 if(!file.frames)return "File contains no audio frames.";
 return nullptr;
}

void st_load_tracks_tick(){
 auto& batch=st_load_tracks;
 if(batch.done<batch.total){
  auto& file=batch.files[batch.done];
  const char* error=nullptr;
#ifdef ST_HAS_WORKER
  if(st_stage_state==2){error=st_stage_err;st_stage_state=0;}   // 0.66.45: the worker has read this file from Z:
  else if(st_stage_state==0&&is_z_path(stf.fl_folder)&&st_defer(3,nullptr))return;
  else
#endif
  error=st_stage_track(file);
  if(error){
   char message[sizeof sts.status]="Load failed for ";
   studio::cat(message,sizeof message,stf.fl_name[file.row]);
   studio::cat(message,sizeof message,". ");
   studio::cat(message,sizeof message,error);
   st_load_tracks_clear();
   st_say(message,true);
   return;
  }
  ++batch.done;
  dirty=true;
  return;
 }

 // Transfer ownership of the staged pages into the existing one-step undo system.
 st_song.begin_edit("Load tracks");
 st_song.undo_tracks=st_song.tracks;
 for(unsigned i=0;i<batch.total;++i){
  auto& file=batch.files[i];
  auto& track=st_song.track[file.track];
  st_song.undo_names_mask|=uint32_t(1)<<file.track;
  studio::copy(st_song.undo_names[file.track],track.name,sizeof track.name);
  for(uint32_t p=0;p<studio::max_pages;++p){
   if(!file.pages[p]&&!track.page[p])continue;
   st_song.undo[st_song.undo_count++]={uint8_t(file.track),p,track.page[p]};
   track.page[p]=file.pages[p];
   file.pages[p]=nullptr;
   st_song.repeak_page(file.track,p);
  }
  track.length=file.frames;
  track.dirty=true;
  studio::copy(track.name,stf.fl_name[file.row],sizeof track.name);
  for(char& c:track.name)if(c=='\r'||c=='\n')c=' ';
 }
 st_song.show_used();
 st_song.settings_dirty=true;
 st_song.end_edit();
 char message[80]="Loaded ";
 studio::cat_num(message,sizeof message,batch.total);
 studio::cat(message,sizeof message," track(s). Ctrl+Z undoes the batch.");
 st_load_tracks_clear();
 sts.prompt=StPrompt::None;
 st_say(message);
}
