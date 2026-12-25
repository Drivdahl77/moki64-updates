// Burning CDs on Windows (1.1). include/burn.hpp knows how: the very code that burns in MOKI 64. This file gives it the drive and the files.
// The drive gets its commands as they are (SCSI pass-through). Windows may keep that for administrators; then it asks for permission once, and a second
// copy of this program (started with /opendisc) opens the drive and hands it over. The files are still read by this one, so network drives work.
#ifndef IOCTL_CDROM_EXCLUSIVE_ACCESS
#define IOCTL_CDROM_EXCLUSIVE_ACCESS 0x2C05C
#endif
static burn::Job burn_job;static disc::Drive burn_dev;static burn::Media burn_disc;static HANDLE burn_h=INVALID_HANDLE_VALUE;static uint8_t* burn_room=nullptr;
static wchar_t burn_drive=0;static bool burn_music=false,burn_measure=false,burn_locked=false;static Vec<Ws> burn_from,burn_path;static Ws burn_name;static HANDLE burn_file=INVALID_HANDLE_VALUE;static Ws burn_why;static uint64_t burn_file_at=0;
static wchar_t next_disc(wchar_t after){for(int k=1;k<=26;++k){const wchar_t c=wchar_t(L'A'+(after-L'A'+k)%26);const wchar_t root[4]={c,L':',L'\\',0};if(GetDriveTypeW(root)==DRIVE_CDROM)return c;}return 0;}
static unsigned disc_count(){unsigned n=0;const DWORD m=GetLogicalDrives();for(int i=0;i<26;++i)if(m>>i&1){const wchar_t root[4]={wchar_t(L'A'+i),L':',L'\\',0};n+=GetDriveTypeW(root)==DRIVE_CDROM;}return n;}
static HANDLE disc_open(wchar_t c){const wchar_t n[7]={L'\\',L'\\',L'.',L'\\',c,L':',0};return CreateFileW(n,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);}
// The second copy, with permission: opens the drive for the first one. Its exit code is the handle there (0: it did not work).
static DWORD disc_helper(wchar_t c,DWORD pid){
 if(((c|32)<L'a')||((c|32)>L'z'))return 0;
 const HANDLE h=disc_open(c);if(h==INVALID_HANDLE_VALUE)return 0;const HANDLE p=OpenProcess(PROCESS_DUP_HANDLE,FALSE,pid);HANDLE there_=nullptr;
 if(!p||!DuplicateHandle(GetCurrentProcess(),h,p,&there_,0,FALSE,DUPLICATE_SAME_ACCESS))return 0;
 return DWORD(reinterpret_cast<uintptr_t>(there_));}
static bool disc_lock(bool on){                                          // false: another program has the drive
 struct{DWORD what,flags;UCHAR name[64];}l;memset(&l,0,sizeof l);l.what=on?1:2;l.flags=on?1:0;memcpy(l.name,"MokiNavigator",13);DWORD got=0;           // 1: also when Windows has a look at the disc just now
 if(DeviceIoControl(burn_h,IOCTL_CDROM_EXCLUSIVE_ACCESS,&l,on?sizeof l:8,nullptr,0,&got,nullptr))burn_locked=on;else{burn_locked=false;if(on&&GetLastError()==ERROR_ACCESS_DENIED)return false;}return true;}
static void disc_close(){if(burn_h!=INVALID_HANDLE_VALUE){if(burn_locked)disc_lock(false);CloseHandle(burn_h);burn_h=INVALID_HANDLE_VALUE;}if(burn_room){VirtualFree(burn_room,0,MEM_RELEASE);burn_room=nullptr;}}
static bool disc_send(const uint8_t* cdb,uint8_t* to,const uint8_t* from,unsigned len,unsigned ms,disc::Sense& s){
 struct{SCSI_PASS_THROUGH_DIRECT p;ULONG fill;UCHAR sense[32];}q;memset(&q,0,sizeof q);
 if(len>65536||burn_h==INVALID_HANDLE_VALUE){s.key=0xff;return false;}
 if(from)memcpy(burn_room,from,len);else if(len)memset(burn_room,0,len);
 q.p.Length=sizeof q.p;q.p.CdbLength=UCHAR(cdb[0]<0x20?6:cdb[0]<0x60?10:12);q.p.SenseInfoLength=sizeof q.sense;q.p.SenseInfoOffset=ULONG(reinterpret_cast<uint8_t*>(q.sense)-reinterpret_cast<uint8_t*>(&q));
 q.p.DataIn=UCHAR(!len?SCSI_IOCTL_DATA_UNSPECIFIED:from?SCSI_IOCTL_DATA_OUT:SCSI_IOCTL_DATA_IN);q.p.DataTransferLength=len;q.p.DataBuffer=len?burn_room:nullptr;q.p.TimeOutValue=(ms+999)/1000;memcpy(q.p.Cdb,cdb,q.p.CdbLength);
 DWORD got=0;if(!DeviceIoControl(burn_h,IOCTL_SCSI_PASS_THROUGH_DIRECT,&q,sizeof q,&q,sizeof q,&got,nullptr)){s.key=0xff;return false;}
 if(q.p.ScsiStatus==0){if(to&&len)memcpy(to,burn_room,len);return true;}
 const uint8_t k=q.sense[0]&0x7f;
 if(k==0x72||k==0x73){s.key=q.sense[1]&15;s.asc=q.sense[2];s.ascq=q.sense[3];}else if(k==0x70||k==0x71){s.key=q.sense[2]&15;s.asc=q.sense[12];s.ascq=q.sense[13];}else s.key=0xff;
 return false;}
static bool disc_in(void*,const uint8_t* c,uint8_t* to,unsigned n,unsigned ms,disc::Sense& s){return disc_send(c,to,nullptr,n,ms,s);}
static bool disc_out(void*,const uint8_t* c,const uint8_t* from,unsigned n,unsigned ms,disc::Sense& s){return disc_send(c,nullptr,from,n,ms,s);}
// Opens the drive, with Windows' permission if that is needed.
static Ws disc_take(){
 disc_close();burn_h=disc_open(burn_drive);
 if(burn_h==INVALID_HANDLE_VALUE&&GetLastError()==ERROR_ACCESS_DENIED){
  wchar_t me[MAX_PATH*2];GetModuleFileNameW(nullptr,me,MAX_PATH*2);Ws a(L"/opendisc ");a.add(&burn_drive,1).add(L" ").num(GetCurrentProcessId());
  SHELLEXECUTEINFOW x;memset(&x,0,sizeof x);x.cbSize=sizeof x;x.fMask=SEE_MASK_NOCLOSEPROCESS|SEE_MASK_NOASYNC;x.hwnd=window;x.lpVerb=L"runas";x.lpFile=me;x.lpParameters=a.c();x.nShow=SW_HIDE;
  const HRESULT com=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);const bool started=ShellExecuteExW(&x)&&x.hProcess;if(SUCCEEDED(com))CoUninitialize();
  if(!started)return L"Windows needs your permission before a program may use the disc burner. Try again and answer Yes when it asks.";
  DWORD code=0;WaitForSingleObject(x.hProcess,60000);GetExitCodeProcess(x.hProcess,&code);CloseHandle(x.hProcess);
  if(!code||code==STILL_ACTIVE)return L"Windows did not let Moki Navigator use the disc drive.";
  burn_h=reinterpret_cast<HANDLE>(uintptr_t(code));}
 if(burn_h==INVALID_HANDLE_VALUE)return why(GetLastError());
 burn_room=static_cast<uint8_t*>(VirtualAlloc(nullptr,65536,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));if(!burn_room){disc_close();return L"There is not enough free memory.";}
 return Ws();}

// ---- the files. burn.hpp knows them by numbers: the real names, in any alphabet, are in burn_path -----------------------------
static bool from_file(uint64_t at,uint8_t* to,unsigned n){
 LARGE_INTEGER p;p.QuadPart=LONGLONG(at);DWORD got=0;
 if(at!=burn_file_at&&!SetFilePointerEx(burn_file,p,nullptr,FILE_BEGIN))return false;
 if(!ReadFile(burn_file,to,n,&got,nullptr)||got!=n){burn_file_at=~0ull;return false;}burn_file_at=at+n;return true;}
static bool b_open(const char* name,uint64_t& n){
 unsigned i=0;if(burn_job.music)for(const char* s=name;*s;++s)i=i*10+unsigned(*s-'0');else i=unsigned(burn_job.file);
 if(i>=burn_path.n)return false;const Ws& p=burn_path[i];burn_why=L"";if(!file_size(p,n)){burn_why=why(GetLastError());return false;}
 song_mp3=burn_job.music&&!is_wav(p.c());
 burn_file=CreateFileW(lp(p).c(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);if(burn_file==INVALID_HANDLE_VALUE){burn_why=why(GetLastError());return false;}
 burn_file_at=0;
 if(burn_job.music&&(song_mp3||!burn_measure)){                             // a song is brought into memory first, so that a slow network cannot disturb the burning
  free_song();song_mem=n<=0x7fffffff?static_cast<uint8_t*>(malloc(size_t(n)+1)):nullptr;bool ok=song_mem!=nullptr;song_n=n;
  for(uint64_t at=0;ok&&at<n;){const unsigned k=n-at<(1u<<20)?unsigned(n-at):1u<<20;ok=from_file(at,song_mem+at,k);at+=k;}
  CloseHandle(burn_file);burn_file=INVALID_HANDLE_VALUE;
  if(!ok){burn_why=song_mem?L"It could not be read all the way.":L"There is not enough free memory for it.";free_song();return false;}
  if(song_mp3){mp3_in.get=mem_get;mp3_in.ctx=nullptr;if(const char* e=mp3_in.open(song_n)){burn_why=Ws(L"It ").ascii(e).add(L".");free_song();return false;}n=mp3_in.size();}}
 return true;}
static bool b_read(uint64_t at,uint8_t* to,unsigned n){return burn_file!=INVALID_HANDLE_VALUE?from_file(at,to,n):song_read(at,to,n);}
static void b_close(){if(burn_file!=INVALID_HANDLE_VALUE)CloseHandle(burn_file);burn_file=INVALID_HANDLE_VALUE;free_song();}
static bool on_disc(Work& w,int parent,const Ws& real,const wchar_t* name,bool dir,uint64_t size,int root){
 auto& t=burn_job.tree;char n[112];const size_t len=wcslen(name);
 if(len>64){w.problem(Ws(L"This name is too long for a disc (at most 64 letters):\n").add(name),L"");return false;}
 for(size_t i=0;i<=len;++i){const wchar_t c=name[i];n[i]=c>255||c==L';'?'_':char(c);}                         // letters a disc made here cannot hold become _
 for(unsigned k=2;k<100;++k){bool twice=false;for(unsigned i=1;i<t.items&&!twice;++i)twice=t.item[i].parent==parent&&disc::Drive::same(t.item[i].name,n);if(!twice)break;
  const size_t e=dir?0:wcslen(ext_of(name));size_t stem=len-e;if(stem>60-e)stem=60-e;char tail[70];for(size_t i=0;i<=e;++i){const wchar_t c=name[len-e+i];tail[i]=c>255||c==L';'?'_':char(c);}
  n[stem]='~';size_t q=stem+1;if(k>9)n[q++]=char('0'+k/10);n[q++]=char('0'+k%10);memcpy(n+q,tail,e+1);}
 if(t.add(parent,n,dir,size,root)<0){w.problem(L"That is too much at once: a disc made here holds at most 3999 files and folders.",L"");return false;}
 burn_path.more()=real;return true;}
static bool burn_tree(Work& w){
 auto& t=burn_job.tree;burn_path.clear();burn_path.more();unsigned files=0;
 for(auto& p:burn_from){
  if(t.roots>=burn::max_roots){w.problem(L"That is too much at once. Select at most 64 things, or put them in a folder and burn the folder.",L"");return false;}
  uint64_t n=0;const bool dir=is_dir(p);if(!dir&&!file_size(p,n)){w.problem(Ws(L"This is not there any more:\n").add(p),L"");return false;}
  burn::copy(t.root[t.roots],"R",sizeof t.root[0]);if(!on_disc(w,0,p,leaf(p.c()),dir,n,int(t.roots++)))return false;files+=!dir;}
 for(unsigned i=1;i<t.items&&!w.cancel;++i){
  if(!t.item[i].dir)continue;
  const Ws folder(burn_path[i]);w.show(leaf(folder.c()));WIN32_FIND_DATAW d;const HANDLE h=FindFirstFileExW(lp(join(folder,L"*")).c(),FindExInfoBasic,&d,FindExSearchNameMatch,nullptr,FIND_FIRST_EX_LARGE_FETCH);
  if(h==INVALID_HANDLE_VALUE){w.problem(Ws(L"This folder could not be read:\n").add(folder),L"");return false;}
  bool ok=true;
  do{const bool dir=d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY;if(!wcscmp(d.cFileName,L".")||!wcscmp(d.cFileName,L"..")||(d.dwFileAttributes&FILE_ATTRIBUTE_SYSTEM))continue;
   if(dir&&(d.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&(d.dwReserved0==IO_REPARSE_TAG_MOUNT_POINT||d.dwReserved0==IO_REPARSE_TAG_SYMLINK))continue;
   ok=on_disc(w,int(i),join(folder,d.cFileName),d.cFileName,dir,uint64_t(d.nFileSizeHigh)<<32|d.nFileSizeLow,-1);files+=!dir;
  }while(ok&&!w.cancel&&FindNextFileW(h,&d));
  FindClose(h);if(!ok)return false;}
 if(!files){w.problem(L"There are no files in there to burn.",L"");return false;}
 SYSTEMTIME s;GetLocalTime(&s);const unsigned v[6]={s.wYear-1900u,s.wMonth,s.wDay,s.wHour,s.wMinute,s.wSecond};for(int i=0;i<6;++i)t.when[i]=uint8_t(v[i]);t.when[6]=0;
 if(const char* e=t.layout()){w.problem(Ws().ascii(e),L"");return false;}
 unsigned k=0;for(size_t i=0;i<burn_name.n&&k<16;++i){wchar_t c=burn_name.p[i];if(c>=L'a'&&c<=L'z')c=wchar_t(c-32);if((c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9')||c==L'_'||c==L' '||c==L'-')t.label[k++]=char(c);}
 if(!k)for(const char* m="MOKI";*m;)t.label[k++]=*m++;t.label[k]=0;return true;}
static void minutes(Ws& t,uint64_t s){t.num(s/60).add(s%60<10?L":0":L":").num(s%60);}
// First: what goes on it, and is there a disc that can take it?
static void burn_look(Work& w){
 auto& j=burn_job;j.d=&burn_dev;j.out=disc_out;j.files={b_open,b_read,b_close};j.clear();j.music=burn_music;j.song.want=0;j.song.fine=false;burn_dev.packet=disc_in;burn_dev.ctx=nullptr;
 if(burn_music){
  burn_path.clear();burn_measure=true;
  for(auto& p:burn_from){if(w.cancel)break;w.show(leaf(p.c()));burn_path.more()=p;char n[8];unsigned v=unsigned(burn_path.n-1),k=0;char r[8];do{r[k++]=char('0'+v%10);v/=10;}while(v);for(unsigned i=0;i<k;++i)n[i]=r[k-1-i];n[k]=0;burn_why=L"";
   if(const char* e=j.add_song(n)){w.problem(burn_why.empty()?Ws(L"This cannot go on a music CD:\n").add(leaf(p.c())).add(L" ").ascii(e).add(L"."):Ws(L"This cannot go on a music CD:\n").add(leaf(p.c())).add(L"\n").add(burn_why),L"");break;}}
  burn_measure=false;
 }else burn_tree(w);
 if(w.cancel||!w.trouble.empty())return;
 w.show(L"");{const Ws e=disc_take();if(!e.empty()){w.problem(e,L"");return;}}
 auto& m=burn_disc;const uint64_t t0=GetTickCount64();while(!j.media(m)&&!burn_dev.no_disc()&&burn_dev.sense.key!=0xff&&GetTickCount64()-t0<25000&&!w.cancel)Sleep(500);                 // a disc that was just put in needs some seconds
 if(w.cancel)return;
 if(!m.in){w.problem(burn_dev.no_disc()?L"There is no disc in the drive. Put in a blank CD-R or CD-RW, wait until the drive is quiet, and try again.":burn_dev.sense.key==0xff?L"The disc drive does not answer. Another program may be using it: close it and try again.":L"The drive is not ready. Wait until it is quiet and try again.",L"");return;}
 if(!m.cd){w.problem(L"That is a DVD. Moki Navigator can only burn CDs: use a blank CD-R or CD-RW.",L"");return;}
 if(!m.blank&&!m.rewritable){w.problem(L"That disc is already used and cannot be written again. Put in a blank CD-R or CD-RW.",L"");return;}
 if(m.blank&&m.room&&m.room<j.need()){w.problem(burn_music?L"The songs are too long for this disc. Take some off and try again.":L"That is too much for this disc. Take some off and try again.",L"");return;}
 if(!m.blank&&j.need()>359000){w.problem(L"That is too much for one CD. Take some off and try again.",L"");return;}
 j.erase_first=!m.blank;Ws& t=w.result;
 if(burn_music){uint64_t s=0;for(unsigned i=0;i<j.tracks;++i)s+=j.track[i].sectors;t.add(L"Music CD: ").num(j.tracks).add(j.tracks==1?L" song, ":L" songs, ");minutes(t,(s+74)/75);t.add(L" minutes.");}
 else{unsigned f=0;for(unsigned i=1;i<j.tree.items;++i)f+=!j.tree.item[i].dir;t.add(L"File disc: ").num(f).add(f==1?L" file, ":L" files, ").num((uint64_t(j.tree.total)*2048+999999)/1000000).add(L" MB.");}
 if(m.blank&&m.room){t.add(L"\nThis disc has room for ");if(burn_music)t.num(m.room/75/60).add(L" minutes.");else t.num(uint64_t(m.room)*2048/1000000).add(L" MB.");}
 t.add(j.erase_first?L"\nThis rewritable disc already has something on it. EVERYTHING ON IT WILL BE ERASED first.":L"\nPractice goes through all of it without writing, so no disc is wasted.");
 t.add(L"\nPlug the computer in, and leave the disc in until it is done.");}
// Then: burning, or practicing.
static void burn_run(Work& w){
 auto& j=burn_job;w.looking=false;SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_HIGHEST);
 if(!disc_lock(true)){j.state=burn::State::Failed;w.result=L"Another program is using the disc drive. Close it and try again. The disc was not touched.";return;}
 j.begin();const char* was=nullptr;unsigned track=~0u;bool more=true;
 while(more){
  more=j.step(GetTickCount64());w.percent=j.percent();
  const char* now=j.doing();if(now!=was||(j.music&&j.now!=track)){was=now;track=j.now;Ws n;if(j.music&&j.state<burn::State::Close&&j.now<burn_path.n)n.add(L"Song ").num(j.now+1).add(L" of ").num(j.tracks).add(L": ").add(leaf(burn_path[j.now].c()));w.show(n.c(),Ws().ascii(now).c());}
  if(j.state!=burn::State::Write&&j.state!=burn::State::Check)Sleep(20);else if(j.tries)Sleep(10);}                              // its memory is full: a moment
 Ws& t=w.result;
 if(j.state==burn::State::Done){
  if(j.practice)t.add(j.partly?L"The practice run went well as far as this drive can practice. Nothing was written: the disc is still blank.":L"The practice run went well. Nothing was written: the disc is still blank.");
  else{
   t.add(j.checked?j.music?L"The music CD is done, and all the songs are on it.":L"The disc is done. It was read back, and everything on it is right.":L"The disc is done, but this drive cannot check it right away. Put it back in, and see if it opens.");
   t.add(L"\nTime: ");minutes(t,(j.took_write+j.took_end+j.took_check+j.took_erase+500)/1000);t.add(L" minutes, at ").num(j.speed_was()).add(L" speed.");
   disc_lock(false);burn_dev.tray(true);t.add(L"\nThe drawer is open: take the disc out.");}
 }else{
  t.ascii(j.error);if(!burn_why.empty())t.add(L"\n").add(burn_why);
  if(j.why.key){t.add(L"\n(For Claude: ");const uint8_t v[3]={j.why.key,j.why.asc,j.why.ascq};for(int i=0;i<3;++i){const wchar_t h[]=L"0123456789ABCDEF";t.add(&h[v[i]>>4],1).add(&h[v[i]&15],1);if(i<2)t.add(L"-");}t.add(L")");}}
 if(burn_locked)disc_lock(false);}
