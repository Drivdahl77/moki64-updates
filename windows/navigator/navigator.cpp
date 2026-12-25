// Moki Navigator for Windows (1.0): the file manager of MOKI 64 as an ordinary Windows program.
//
// The look and the way it works come from apps/user/files_app.cpp and kernel/file_manager.inc; mastering and making MP3s are the same code as in
// MOKI 64 (include/song_master.hpp, include/mp3_make.hpp). What touches files is written for Windows:
//   * long work (copying, moving, mastering, MP3s) is done by one worker thread; the window only looks at how far it is
//   * folders are read by threads too, so that a network drive that does not answer never freezes the window
//   * nothing is ever written over; a move deletes the originals only after the whole copy is there and has the right size
//   * deleting is left to Windows (the Recycle Bin); copy and paste use Windows' own clipboard, so they work together with Explorer
// No C++ library is needed. Built by build-navigator.sh.
#ifndef UNICODE
#define UNICODE
#define _UNICODE
#endif
#define _WIN32_WINNT 0x0601
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <winnetwk.h>
#include <winioctl.h>
#include <winver.h>
#include <ntddscsi.h>
#include <initguid.h>
#include <devpropdef.h>
#include <cfgmgr32.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#pragma GCC diagnostic ignored "-Wmisleading-indentation"
#include "burn.hpp"
#include "mp3.hpp"
#include "mp3_make.hpp"
#include "song_master.hpp"
#define NAV_VERSION L"1.2.1"

// ---- text and lists ----------------------------------------------------------------------------------------------
[[noreturn]] static void no_memory(){MessageBoxW(nullptr,L"There is not enough free memory.",L"Moki Navigator",MB_ICONERROR);ExitProcess(1);}
struct Ws{                                                              // a piece of text. All zeros is an empty one
 wchar_t* p=nullptr;size_t n=0,cap=0;
 Ws()=default;Ws(const wchar_t* s){add(s);}Ws(const Ws& o){add(o.c(),o.n);}
 Ws& operator=(const Ws& o){if(this!=&o){n=0;add(o.c(),o.n);if(p)p[n]=0;}return *this;}
 Ws& operator=(const wchar_t* s){Ws t(s);return *this=t;}
 ~Ws(){free(p);}
 const wchar_t* c()const{return p?p:L"";}
 Ws& add(const wchar_t* s,size_t k){if(!k)return *this;if(n+k+1>cap){const size_t want=(n+k+1)*2;wchar_t* q=static_cast<wchar_t*>(realloc(p,want*sizeof(wchar_t)));if(!q)no_memory();p=q;cap=want;}memcpy(p+n,s,k*sizeof(wchar_t));n+=k;p[n]=0;return *this;}
 Ws& add(const wchar_t* s){return add(s,wcslen(s));}
 Ws& add(const Ws& s){return add(s.c(),s.n);}
 Ws& ascii(const char* s){for(;*s;++s){const wchar_t w=static_cast<unsigned char>(*s);add(&w,1);}return *this;}
 Ws& num(uint64_t v){wchar_t t[24];int i=24;do{t[--i]=wchar_t(L'0'+v%10);v/=10;}while(v);return add(t+i,size_t(24-i));}
 void cut(size_t k){if(k<n){n=k;p[n]=0;}}
 bool empty()const{return !n;}
};
template<class T> struct Vec{                                            // T is something that may be moved with memcpy and starts as zeros
 T* p=nullptr;size_t n=0,cap=0;
 Vec()=default;Vec(const Vec&)=delete;Vec& operator=(const Vec&)=delete;~Vec(){clear();free(p);}
 T& more(){if(n==cap){const size_t want=cap?cap*2:16;T* q=static_cast<T*>(realloc(static_cast<void*>(p),want*sizeof(T)));if(!q)no_memory();p=q;cap=want;}memset(static_cast<void*>(p+n),0,sizeof(T));return p[n++];}
 T& insert(size_t at){more();T* q=p+at;char t[sizeof(T)];memcpy(t,static_cast<void*>(p+n-1),sizeof(T));memmove(static_cast<void*>(q+1),static_cast<void*>(q),(n-1-at)*sizeof(T));memcpy(static_cast<void*>(q),t,sizeof(T));return *q;}
 void remove(size_t at){p[at].~T();memmove(static_cast<void*>(p+at),static_cast<void*>(p+at+1),(n-at-1)*sizeof(T));--n;}
 void clear(){for(size_t i=0;i<n;++i)p[i].~T();n=0;}
 void take(Vec& o){clear();free(p);p=o.p;n=o.n;cap=o.cap;o.p=nullptr;o.n=o.cap=0;}
 T& operator[](size_t i){return p[i];}
 T* begin(){return p;}T* end(){return p+n;}
};
static bool same(const wchar_t* a,const wchar_t* b){return CompareStringOrdinal(a,-1,b,-1,TRUE)==CSTR_EQUAL;}
static const wchar_t* leaf(const wchar_t* p){const wchar_t* l=p;for(;*p;++p)if(*p==L'\\'&&p[1])l=p+1;return l;}
static Ws join(const Ws& folder,const wchar_t* name){Ws r(folder);if(r.n&&r.p[r.n-1]!=L'\\')r.add(L"\\");return r.add(name);}
// The folder something is in. "" for the top of a drive or a share.
static Ws parent_of(const Ws& p){
 if(PathIsRootW(p.c()))return Ws();
 Ws r(p);while(r.n&&r.p[r.n-1]==L'\\')r.cut(r.n-1);
 size_t k=r.n;while(k&&r.p[k-1]!=L'\\')--k;if(!k)return Ws();
 r.cut(k);if(!PathIsRootW(r.c()))r.cut(k-1);                            // C:\ keeps its \, C:\DOCS\ does not
 if(r.n==2&&r.p[1]==L':')r.add(L"\\");
 return r;}
static const wchar_t* ext_of(const wchar_t* p){const wchar_t* e=L"";for(p=leaf(p);*p;++p)if(*p==L'.')e=p;return e;}
static bool is_wav(const wchar_t* p){return same(ext_of(p),L".wav");}
static bool is_song(const wchar_t* p){return is_wav(p)||same(ext_of(p),L".mp3");}
// Names longer than the old limit of 260 letters work when they are written like this.
static Ws lp(const Ws& p){
 if(p.n<240||(p.n>3&&p.p[0]==L'\\'&&p.p[1]==L'\\'&&p.p[2]==L'?'))return p;
 if(p.p[0]==L'\\'&&p.p[1]==L'\\')return Ws(L"\\\\?\\UNC\\").add(p.c()+2);
 return Ws(L"\\\\?\\").add(p);}
static DWORD attrs(const Ws& p){return GetFileAttributesW(lp(p).c());}
static bool there(const Ws& p){return attrs(p)!=INVALID_FILE_ATTRIBUTES||(GetLastError()!=ERROR_FILE_NOT_FOUND&&GetLastError()!=ERROR_PATH_NOT_FOUND);}
static bool is_dir(const Ws& p){const DWORD a=attrs(p);return a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_DIRECTORY);}
static bool file_size(const Ws& p,uint64_t& size){WIN32_FILE_ATTRIBUTE_DATA d;if(!GetFileAttributesExW(lp(p).c(),GetFileExInfoStandard,&d)||(d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY))return false;size=uint64_t(d.nFileSizeHigh)<<32|d.nFileSizeLow;return true;}
static Ws why(DWORD e){
 switch(e){
  case ERROR_FILE_EXISTS:case ERROR_ALREADY_EXISTS:return L"Something with that name is already there.";
  case ERROR_ACCESS_DENIED:return L"Windows does not allow that here, or another program is using it.";
  case ERROR_SHARING_VIOLATION:case ERROR_LOCK_VIOLATION:return L"Another program is using it.";
  case ERROR_DISK_FULL:case ERROR_HANDLE_DISK_FULL:return L"The disk is full.";
  case ERROR_FILE_NOT_FOUND:case ERROR_PATH_NOT_FOUND:return L"It is not there.";
  case ERROR_INVALID_NAME:return L"That name is not allowed. Leave out  \\ / : * ? \" < > |";
  case ERROR_NOT_READY:return L"There is nothing in that drive.";
  case ERROR_FILE_TOO_LARGE:return L"It is too big for that drive. A thumb drive set up as FAT32 cannot hold a file of 4 GB or more.";
  case ERROR_BAD_NETPATH:case ERROR_BAD_NET_NAME:case ERROR_NETNAME_DELETED:case ERROR_UNEXP_NET_ERR:case ERROR_NETWORK_UNREACHABLE:case ERROR_HOST_UNREACHABLE:case ERROR_SEM_TIMEOUT:case ERROR_CONNECTION_UNAVAIL:case ERROR_NOT_CONNECTED:
   return L"The other computer does not answer. Is it on, and is the network working?";
  default:break;}
 wchar_t* t=nullptr;Ws r;
 if(FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER|FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,nullptr,e,0,reinterpret_cast<wchar_t*>(&t),0,nullptr)&&t){r=t;LocalFree(t);while(r.n&&(r.p[r.n-1]==L'\n'||r.p[r.n-1]==L'\r'||r.p[r.n-1]==L' '))r.cut(r.n-1);}
 if(r.empty())r.add(L"It did not work (Windows error ").num(e).add(L").");
 return r;}
static UINT drive_kind(const Ws& p){wchar_t root[MAX_PATH*2]={0};if(p.n>=MAX_PATH*2)return DRIVE_UNKNOWN;wcscpy(root,p.c());if(!PathStripToRootW(root))return DRIVE_UNKNOWN;if(root[0]==L'\\')return DRIVE_REMOTE;PathAddBackslashW(root);return GetDriveTypeW(root);}

// ---- the long work -----------------------------------------------------------------------------------------------
enum Kind{COPY,MOVE,MASTER,MP3,BURN_LOOK,BURN,EJECT};
struct Top{Ws src,dst;bool dir,done,failed,partial;size_t first,end;};
struct Item{Ws src,dst;bool dir;uint64_t size;};
struct Work{
 Kind kind;Vec<Top> top;Vec<Item> item;int style=1,loud=3,bits=16;                          // what to do
 volatile LONG cancel=0;BOOL stop=FALSE;CRITICAL_SECTION lock;Ws name,doing;                 // `lock` guards the two texts
 volatile uint64_t total=0,before=0,at=0,started=0;volatile unsigned files=0,file=0,percent=0;volatile bool looking=true;
 Ws trouble,trouble_with,folder,left_half;bool stopped=false,from_clip=false;unsigned done=0,quiet=0;uint64_t mp3_before=0,mp3_after=0;
 bool touched=false;Ws result;
 void problem(const Ws& w,const wchar_t* who){if(trouble.empty()){trouble=w;trouble_with=who;}}
 void show(const wchar_t* n,const wchar_t* d=L""){EnterCriticalSection(&lock);name=n;doing=d;LeaveCriticalSection(&lock);}
};
static Work* work=nullptr;static HWND window=nullptr;
constexpr UINT WM_LISTED=WM_APP+1,WM_WORKED=WM_APP+2;

static DWORD CALLBACK copied(LARGE_INTEGER,LARGE_INTEGER moved,LARGE_INTEGER,LARGE_INTEGER,DWORD,DWORD,HANDLE,HANDLE,LPVOID v){
 Work& w=*static_cast<Work*>(v);w.touched=true;w.at=uint64_t(moved.QuadPart);return w.cancel?PROGRESS_CANCEL:PROGRESS_CONTINUE;}
// One file. nullptr-like (empty) text when the copy is complete.
static Ws copy_file(Work& w,Item& e){
 w.at=0;w.touched=false;w.stop=FALSE;
 const Ws from=lp(e.src),to=lp(e.dst);
 if(!CopyFileExW(from.c(),to.c(),copied,&w,&w.stop,COPY_FILE_FAIL_IF_EXISTS|COPY_FILE_ALLOW_DECRYPTED_DESTINATION)){
  const DWORD err=GetLastError();
  if(w.touched&&err!=ERROR_FILE_EXISTS&&err!=ERROR_ALREADY_EXISTS&&!DeleteFileW(to.c())&&GetLastError()!=ERROR_FILE_NOT_FOUND&&GetLastError()!=ERROR_PATH_NOT_FOUND)w.left_half=e.dst;     // half a file must not stay
  return why(err);}
 uint64_t a=0,b=0;
 if(!file_size(e.src,a)||!file_size(e.dst,b)||a!=b)return L"The copy does not have the same size as the original. Look at it before you use it.";
 return Ws();}
static bool remove_it(const Item& e){                                    // the original, after a complete copy
 const Ws p=lp(e.src);
 if(e.dir?RemoveDirectoryW(p.c()):DeleteFileW(p.c()))return true;
 const DWORD err=GetLastError(),a=GetFileAttributesW(p.c());
 if(err==ERROR_ACCESS_DENIED&&a!=INVALID_FILE_ATTRIBUTES&&(a&FILE_ATTRIBUTE_READONLY)){
  SetFileAttributesW(p.c(),a&~DWORD(FILE_ATTRIBUTE_READONLY));if(e.dir?RemoveDirectoryW(p.c()):DeleteFileW(p.c()))return true;
  SetFileAttributesW(p.c(),a);}
 SetLastError(err);return false;}
static bool look_into(Work& w,size_t i,Top& t){                          // what is in this folder joins the list
 WIN32_FIND_DATAW d;const Ws all=lp(join(w.item[i].src,L"*"));
 const HANDLE h=FindFirstFileExW(all.c(),FindExInfoBasic,&d,FindExSearchNameMatch,nullptr,FIND_FIRST_EX_LARGE_FETCH);
 if(h==INVALID_HANDLE_VALUE){if(GetLastError()==ERROR_FILE_NOT_FOUND)return true;w.problem(why(GetLastError()),w.item[i].src.c());return false;}
 bool ok=true;
 do{
  if(!wcscmp(d.cFileName,L".")||!wcscmp(d.cFileName,L".."))continue;
  const bool dir=d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY;
  Ws s=join(w.item[i].src,d.cFileName),to=join(w.item[i].dst,d.cFileName);
  if(dir&&(d.dwFileAttributes&FILE_ATTRIBUTE_REPARSE_POINT)&&(d.dwReserved0==IO_REPARSE_TAG_MOUNT_POINT||d.dwReserved0==IO_REPARSE_TAG_SYMLINK)){      // following it could go round for ever, or somewhere else
   t.partial=true;w.problem(L"This is only a link to another folder, so it was left out.",s.c());continue;}
  Item& e=w.item.more();e.src=s;e.dst=to;e.dir=dir;
  if(!dir){e.size=uint64_t(d.nFileSizeHigh)<<32|d.nFileSizeLow;w.total=w.total+e.size;w.files=w.files+1;}
 }while(!w.cancel&&FindNextFileW(h,&d));
 if(!w.cancel&&GetLastError()!=ERROR_NO_MORE_FILES){w.problem(why(GetLastError()),w.item[i].src.c());ok=false;}
 FindClose(h);return ok;}
static bool other_drive(const Ws& a,const Ws& b){
 wchar_t x[MAX_PATH*2],y[MAX_PATH*2];if(!GetVolumePathNameW(a.c(),x,MAX_PATH*2)||!GetVolumePathNameW(b.c(),y,MAX_PATH*2))return false;return !same(x,y);}
static void do_copy(Work& w){
 for(auto& t:w.top){                                                    // names inside one drive, and what is in the folders
  if(w.cancel)break;
  if(t.failed)continue;
  w.show(leaf(t.src.c()));t.first=t.end=w.item.n;
  if(w.kind==MOVE&&!other_drive(t.src,parent_of(t.dst))){
   if(MoveFileExW(lp(t.src).c(),lp(t.dst).c(),0)){t.done=true;continue;}
   const DWORD e=GetLastError();if(e!=ERROR_NOT_SAME_DEVICE){t.failed=true;w.problem(why(e),t.src.c());continue;}}
  const DWORD a=attrs(t.src);if(a==INVALID_FILE_ATTRIBUTES){t.failed=true;w.problem(why(GetLastError()),t.src.c());continue;}
  if(there(t.dst)){t.failed=true;w.problem(why(ERROR_ALREADY_EXISTS),t.src.c());continue;}
  Item& e=w.item.more();e.src=t.src;e.dst=t.dst;e.dir=a&FILE_ATTRIBUTE_DIRECTORY;t.dir=e.dir;
  if(!e.dir){uint64_t s=0;file_size(e.src,s);e.size=s;w.total=w.total+s;w.files=w.files+1;}
  for(size_t i=t.first;i<w.item.n&&!w.cancel&&!t.failed;++i)if(w.item[i].dir&&!look_into(w,i,t))t.failed=true;
  t.end=w.item.n;}
 if(!w.cancel&&w.total){                                                // is there room? Better to say so now than after an hour
  for(auto& t:w.top)if(!t.done&&!t.failed){ULARGE_INTEGER room;const Ws to=join(parent_of(t.dst),L"");if(GetDiskFreeSpaceExW(to.c(),&room,nullptr,nullptr)&&room.QuadPart<w.total){
    Ws m(L"There is not enough room: ");m.num((w.total+999999)/1000000).add(L" MB are needed and ").num(room.QuadPart/1000000).add(L" MB are free. Nothing was copied.");w.problem(m,to.c());for(auto& q:w.top)if(!q.done)q.failed=true;}
   break;}}
 w.started=GetTickCount64();w.looking=false;
 for(auto& t:w.top){
  if(w.cancel)break;
  if(t.done)continue;
  for(size_t i=t.first;i<t.end&&!t.failed&&!w.cancel;++i){
   Item& e=w.item[i];
   if(e.dir){if(!CreateDirectoryW(lp(e.dst).c(),nullptr)){t.failed=true;w.problem(why(GetLastError()),e.src.c());}continue;}
   w.show(leaf(e.src.c()));const Ws m=copy_file(w,e);
   if(!m.empty()){if(!w.cancel){t.failed=true;w.problem(m,e.src.c());}break;}
   w.before=w.before+e.size;w.at=0;w.file=w.file+1;}
  if(w.cancel)break;
  if(t.failed){uint64_t b=0;unsigned f=0;for(size_t i=0;i<t.end;++i)if(!w.item[i].dir){b+=w.item[i].size;++f;}w.at=0;w.before=b;w.file=f;continue;}
  if(w.kind==MOVE&&!t.partial)for(size_t i=t.end;i-->t.first;)if(!remove_it(w.item[i])){t.partial=true;w.problem(Ws(L"It was copied, but the original could not be taken away. ").add(why(GetLastError())),w.item[i].src.c());break;}
  t.done=!(w.kind==MOVE&&t.partial);}
 for(auto& t:w.top)w.done+=t.done;}

// ---- songs: mastering and MP3s, with the code of MOKI 64 -----------------------------------------------------------
static uint8_t* song_mem=nullptr;static uint64_t song_n=0;static mp3::Song mp3_in;static bool song_mp3=false;
static bool mem_get(void*,uint64_t at,uint8_t* to,unsigned n){if(at+n>song_n)return false;memcpy(to,song_mem+at,n);return true;}
static bool song_read(uint64_t at,uint8_t* to,unsigned n){return song_mp3?mp3_in.read(at,to,n):mem_get(nullptr,at,to,n);}
static burn::Song song_in;static burn::Files song_files;static album::Master master;static mp3::Maker maker;
static void free_song(){free(song_mem);song_mem=nullptr;song_n=0;}
static Ws load_song(Work& w,const Ws& p){                                // the whole song into memory: it is gone through up to six times
 uint64_t size=0;if(!file_size(p,size))return why(GetLastError());
 if(size>0x7fffffff)return L"It is bigger than 2 GB. That is too long for one song.";
 const HANDLE h=CreateFileW(lp(p).c(),GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_FLAG_SEQUENTIAL_SCAN,nullptr);if(h==INVALID_HANDLE_VALUE)return why(GetLastError());
 song_mem=static_cast<uint8_t*>(malloc(size_t(size)+1));if(!song_mem){CloseHandle(h);return L"There is not enough free memory for a song this long.";}
 song_n=size;uint64_t at=0;Ws bad;
 while(at<size&&!w.cancel){DWORD got=0;const DWORD k=size-at<(1u<<20)?DWORD(size-at):1u<<20;if(!ReadFile(h,song_mem+at,k,&got,nullptr)){bad=why(GetLastError());break;}if(!got){bad=L"It could not be read all the way.";break;}at+=got;w.percent=unsigned(at*100/size);}
 CloseHandle(h);return bad;}
static Ws save_song(Work& w,const Ws& p,const uint8_t* b,uint64_t n){
 const HANDLE h=CreateFileW(lp(p).c(),GENERIC_WRITE,0,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);if(h==INVALID_HANDLE_VALUE)return why(GetLastError());
 uint64_t at=0;Ws bad;
 while(at<n&&!w.cancel){DWORD put=0;const DWORD k=n-at<(1u<<20)?DWORD(n-at):1u<<20;if(!WriteFile(h,b+at,k,&put,nullptr)||!put){bad=why(GetLastError());break;}at+=put;w.percent=unsigned(at*100/n);}
 if(!CloseHandle(h)&&bad.empty())bad=why(GetLastError());
 if(w.cancel||!bad.empty())if(!DeleteFileW(lp(p).c())&&GetLastError()!=ERROR_FILE_NOT_FOUND)w.left_half=p;
 return bad;}
// Beside the song, NAME + tail + ext, or NAME (2) when that is taken; for a song on a disc: the Music folder.
static Ws place(const Ws& p,const wchar_t* tail,const wchar_t* ext,Ws& to){
 Ws folder=parent_of(p);if(drive_kind(p)==DRIVE_CDROM){wchar_t m[MAX_PATH];if(FAILED(SHGetFolderPathW(nullptr,CSIDL_MYMUSIC,nullptr,0,m)))return L"The Music folder could not be found.";folder=m;}
 Ws stem=join(folder,leaf(p.c()));stem.cut(stem.n-wcslen(ext_of(p.c())));stem.add(tail);
 for(unsigned k=1;k<100;++k){to=stem;if(k>1)to.add(L" (").num(k).add(L")");to.add(ext);if(!there(to))return Ws();}
 return L"There are too many with that name already.";}
static Ws one_song(Work& w,const Ws& p){
 const wchar_t* n=leaf(p.c());Ws to;
 const wchar_t* tail=w.kind==MP3?L"":w.bits==24?L" master 24-bit":w.bits==32?L" master 32-bit":L" master";
 {const Ws e=place(p,tail,w.kind==MP3?L".mp3":L".wav",to);if(!e.empty())return e;}
 w.percent=0;w.show(n,L"Getting the song...");{const Ws e=load_song(w,p);if(!e.empty()||w.cancel)return e;}
 uint64_t size=song_n;song_mp3=!is_wav(n);
 if(song_mp3){mp3_in.get=mem_get;mp3_in.ctx=nullptr;if(const char* e=mp3_in.open(song_n))return Ws(L"It ").ascii(e).add(L".");size=mp3_in.size();}
 song_files={nullptr,song_read,nullptr};song_in.want=44100;song_in.fine=w.kind==MASTER;
 const char* e=song_in.open(song_files,size);
 if(!e&&w.kind==MASTER&&song_in.rate==48000){song_in.want=48000;e=song_in.open(song_files,size);}
 if(e)return Ws(L"It ").ascii(e).add(L".");
 const uint64_t room_n=w.kind==MP3?mp3::Maker::room(song_in.out,256):album::Master::bytes(song_in,unsigned(w.bits));
 uint8_t* room=room_n>0xf0000000ull?nullptr:static_cast<uint8_t*>(malloc(size_t(room_n)));if(!room)return L"There is not enough free memory for a song this long.";
 uint64_t made=room_n;Ws bad;
 if(w.kind==MASTER){
  master.begin(song_in,room,w.style,w.loud,unsigned(w.bits));bool told=false;w.percent=0;w.show(n,L"Listening to how loud it is...");
  while(!w.cancel&&master.step()){w.percent=master.percent();if(master.writing&&!told){told=true;w.show(n,L"Making the new song...");}}
  if(!w.cancel){if(master.silent)bad=L"There is no sound in it.";else if(master.loudness<master.target-3)++w.quiet;}
 }else{
  static int16_t pcm[2304];maker.begin(room,room_n,256);const uint32_t frames=mp3::Maker::frames_for(song_in.out);w.percent=0;w.show(n,L"Making the MP3...");
  for(uint32_t f=0;f<frames&&!w.cancel;++f){song_in.make(uint64_t(f)*1152,1152,reinterpret_cast<uint8_t*>(pcm));maker.frame(pcm);w.percent=unsigned(uint64_t(f)*100/frames);}
  if(!w.cancel){maker.end(song_in.out);made=maker.size;if(maker.full)bad=L"The MP3 did not fit in memory.";}}
 if(song_in.bad&&bad.empty())bad=L"It could not be read all the way.";
 if(!w.cancel&&bad.empty()){w.percent=0;w.show(n,L"Saving...");bad=save_song(w,to,room,made);if(bad.empty()&&!w.cancel){w.folder=parent_of(to);w.mp3_before+=song_n;w.mp3_after+=made;}}
 free(room);return bad;}
#include "burn_windows.inc"
#include "eject_windows.inc"
static DWORD WINAPI worker(LPVOID v){
 Work& w=*static_cast<Work*>(v);SetThreadExecutionState(ES_CONTINUOUS|ES_SYSTEM_REQUIRED);                    // no sleep in the middle of it
 if(w.kind==COPY||w.kind==MOVE)do_copy(w);
 else if(w.kind==EJECT)eject_run(w);
 else if(w.kind==BURN_LOOK)burn_look(w);
 else if(w.kind==BURN)burn_run(w);
 else{
  w.looking=false;w.files=unsigned(w.top.n);w.started=GetTickCount64();
  for(auto& t:w.top){if(w.cancel)break;const Ws e=one_song(w,t.src);free_song();if(w.cancel)break;if(e.empty()){t.done=true;++w.done;}else{t.failed=true;w.problem(e,leaf(t.src.c()));}w.file=w.file+1;}}
 w.stopped=w.cancel!=0;SetThreadExecutionState(ES_CONTINUOUS);PostMessageW(window,WM_WORKED,0,0);return 0;}

// ---- reading folders ---------------------------------------------------------------------------------------------
struct Entry{Ws name;uint64_t size,time;bool dir,marked;};
struct Listing{unsigned seq;Ws path;Vec<Entry> e;DWORD error;bool for_tree;};
static DWORD WINAPI lister(LPVOID v){
 Listing* l=static_cast<Listing*>(v);const UINT old=SetErrorMode(SEM_FAILCRITICALERRORS);(void)old;WIN32_FIND_DATAW d;
 const HANDLE h=FindFirstFileExW(lp(join(l->path,L"*")).c(),FindExInfoBasic,&d,FindExSearchNameMatch,nullptr,FIND_FIRST_EX_LARGE_FETCH);
 if(h==INVALID_HANDLE_VALUE){l->error=GetLastError();if(l->error==ERROR_FILE_NOT_FOUND)l->error=0;}                     // an empty drive
 else{do{
   if(!wcscmp(d.cFileName,L".")||!wcscmp(d.cFileName,L"..")||(d.dwFileAttributes&FILE_ATTRIBUTE_HIDDEN))continue;
   const bool dir=d.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY;if(l->for_tree&&!dir)continue;
   Entry& e=l->e.more();e.name=d.cFileName;e.dir=dir;e.size=dir?0:uint64_t(d.nFileSizeHigh)<<32|d.nFileSizeLow;e.time=uint64_t(d.ftLastWriteTime.dwHighDateTime)<<32|d.ftLastWriteTime.dwLowDateTime;
  }while(FindNextFileW(h,&d));const DWORD err=GetLastError();if(err!=ERROR_NO_MORE_FILES)l->error=err;FindClose(h);}
 if(!PostMessageW(window,WM_LISTED,0,reinterpret_cast<LPARAM>(l))){l->~Listing();free(l);}
 return 0;}
static unsigned list_seq=0;
static void ask_list(const Ws& p,bool tree){
 Listing* l=static_cast<Listing*>(calloc(1,sizeof(Listing)));if(!l)no_memory();l->path=p;l->for_tree=tree;l->seq=tree?0:++list_seq;
 const HANDLE t=CreateThread(nullptr,0,lister,l,0,nullptr);if(t)CloseHandle(t);else{l->~Listing();free(l);}}

// ---- the window's state --------------------------------------------------------------------------------------------
static int dpi=96,win_w=900,win_h=600,cw=10;static HFONT font=nullptr,bold=nullptr;static HWND address=nullptr,entry=nullptr;static HBRUSH dark=nullptr;
static int S(int v){return MulDiv(v,dpi,96);}
constexpr int ROWS_Y=101,FOOTER=32,ROW_H=24,SIDEBAR=216;
static Ws path;static Ws keep_name;static Vec<Entry> items;static int selected=-1,anchor=-1,top=0,tree_top=0;static bool loading=false;static Ws problem_text;
static Vec<Ws> visits;static size_t visit=0;static bool moving_in_history=false;static Ws visit_target;
struct Node{Ws path,label;int depth;bool open,asking;};static Vec<Node> tree;static DWORD drive_mask=0;
static int sort_by=0;static bool sort_down=false;static unsigned clip_n=0;static bool clip_cut=false;
static int hover_button=-1,pressed=-1;static bool closing=false;static int wheel_left=0;
static Ws type_ahead;static uint64_t type_at=0;
enum Dlg{D_NONE,D_NOTE,D_RENAME,D_FOLDER,D_DELETE,D_MASTER,D_WORK,D_BURNKIND,D_BURN,D_EJECT};static Dlg dlg=D_NONE;static Ws dlg_title,dlg_text;static Vec<Ws> picks;static Ws rename_from;
static int m_style=1,m_loud=3,m_bits=16;
struct Btn{RECT r;Ws text;int id;bool on;};static Vec<Btn> btns;static uint64_t shown_at=0;
enum Id{B_BACK=1,B_FORWARD,B_UP,B_HOME,B_REFRESH,B_NEW,B_NET,B_CLOSE,B_OK,B_CANCEL,B_DELETE,B_STYLE,B_LOUD,B_BITS,B_START,B_SORT_NAME,B_SORT_SIZE,B_SORT_TIME,B_MUSIC,B_FILES,B_PRACTICE,B_BURN,B_DRIVE,B_EJECT,B_AGAIN,B_ANYWAY};
static void redraw(){InvalidateRect(window,nullptr,FALSE);}
static int rows(){const int r=(win_h-S(ROWS_Y+FOOTER))/S(ROW_H);return r<1?1:r;}
static void clamp(){const int a=int(items.n)-rows();if(top>a)top=a;if(top<0)top=0;const int b=int(tree.n)-rows();if(tree_top>b)tree_top=b;if(tree_top<0)tree_top=0;}
static void set_title(){SetWindowTextW(window,Ws(L"Moki Navigator - ").add(path).c());}
static unsigned marked(){unsigned n=0;for(auto& e:items)n+=e.marked;return n;}
static void unmark(){for(auto& e:items)e.marked=false;}
static void select(int i){unmark();selected=anchor=i;if(i>=0)items[size_t(i)].marked=true;}
static void place_children();
static void close_dlg(){if(dlg==D_BURN)disc_close();dlg=D_NONE;ShowWindow(entry,SW_HIDE);place_children();SetFocus(window);redraw();}
static void open_dlg(Dlg d,const wchar_t* title,const Ws& text){dlg=d;dlg_title=title;dlg_text=text;pressed=-1;place_children();if(d!=D_RENAME&&d!=D_FOLDER)SetFocus(window);redraw();}
static void note(const wchar_t* title,const Ws& text){open_dlg(D_NOTE,title,text);}
static void ask_name(Dlg d,const wchar_t* title,const Ws& text,const wchar_t* name){
 open_dlg(d,title,text);SetWindowTextW(entry,name);ShowWindow(entry,SW_SHOW);SetFocus(entry);
 const wchar_t* e=ext_of(name);const int n=int(wcslen(name)-(d==D_RENAME?wcslen(e):0));SendMessageW(entry,EM_SETSEL,0,n?n:-1);}

static int order(const void* a,const void* b){
 const Entry &x=*static_cast<const Entry*>(a),&y=*static_cast<const Entry*>(b);if(x.dir!=y.dir)return x.dir?-1:1;
 int r=0;if(sort_by==1&&!x.dir)r=x.size<y.size?-1:x.size>y.size;else if(sort_by==2)r=x.time<y.time?-1:x.time>y.time;
 if(!r){r=StrCmpLogicalW(x.name.c(),y.name.c());return sort_by==0&&sort_down?-r:r;}
 return sort_down?-r:r;}
static void sort_items(){if(items.n)qsort(items.p,items.n,sizeof(Entry),order);}
static void load(const Ws& p,const wchar_t* keep){keep_name=keep;visit_target=p;loading=true;ask_list(p,false);SetTimer(window,2,400,nullptr);}
static void navigate(const Ws& p){moving_in_history=false;load(p,L"");}
static void refresh(const wchar_t* keep=nullptr){const Ws k(keep?keep:selected>=0?items[size_t(selected)].name.c():L"");moving_in_history=true;load(path,k.c());}
static void reveal(){if(selected>=0){if(selected<top)top=selected;if(selected>=top+rows())top=selected-rows()+1;}clamp();}

// the list on the left: the usual folders, then the drives
static void add_root(size_t at,const Ws& p,const Ws& name){Node& n=tree.insert(at);n.path=p;n.label=name;}
static void build_tree(){
 tree.clear();static const struct{int id;const wchar_t* name;}usual[]={{CSIDL_DESKTOPDIRECTORY,L"Desktop"},{CSIDL_PERSONAL,L"Documents"},{CSIDL_MYMUSIC,L"Music"}};
 for(auto& u:usual){wchar_t b[MAX_PATH];if(SUCCEEDED(SHGetFolderPathW(nullptr,u.id,nullptr,0,b))&&b[0])add_root(tree.n,b,u.name);}
 {wchar_t b[MAX_PATH];if(SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PROFILE,nullptr,0,b))){const Ws d=join(Ws(b),L"Downloads");if(is_dir(d))add_root(tree.n,d,L"Downloads");}}
 drive_mask=GetLogicalDrives();stick_mask=0;
 for(int i=0;i<26;++i)if(drive_mask>>i&1){
  const wchar_t root[4]={wchar_t(L'A'+i),L':',L'\\',0};const UINT k=GetDriveTypeW(root);if(k==DRIVE_NO_ROOT_DIR)continue;
  Ws name;name.add(root,2).add(L" ");
  if(k==DRIVE_REMOTE){wchar_t far_[MAX_PATH];DWORD n=MAX_PATH;const wchar_t local[3]={root[0],L':',0};name.add(WNetGetConnectionW(local,far_,&n)==NO_ERROR?leaf(far_):L"Network");}     // asks Windows only, not the other computer
  else{wchar_t vol[MAX_PATH+1]={0};const UINT old=SetErrorMode(SEM_FAILCRITICALERRORS);const bool ok=(k==DRIVE_FIXED||k==DRIVE_REMOVABLE||k==DRIVE_CDROM)&&i>1&&GetVolumeInformationW(root,vol,MAX_PATH,nullptr,nullptr,nullptr,nullptr,0);SetErrorMode(old);
   name.add(ok&&vol[0]?vol:k==DRIVE_CDROM?L"Disc":k==DRIVE_REMOVABLE?L"Thumb drive":L"Disk");if(ok&&k!=DRIVE_CDROM&&can_eject(root[0],k))stick_mask|=1u<<i;}
  add_root(tree.n,root,name);}
 clamp();}
static void toggle(size_t i){
 Node& n=tree[i];if(n.asking)return;
 if(n.open){n.open=false;const int d=n.depth;while(i+1<tree.n&&tree[i+1].depth>d)tree.remove(i+1);clamp();}
 else{n.asking=true;ask_list(n.path,true);}
 redraw();}
static void tree_again(const Ws& p){for(size_t i=0;i<tree.n;++i)if(tree[i].open&&same(tree[i].path.c(),p.c())){toggle(i);toggle(i);return;}}
static void listed(Listing* l){
 if(l->for_tree){
  for(size_t i=0;i<tree.n;++i)if(tree[i].asking&&same(tree[i].path.c(),l->path.c())){
   tree[i].asking=false;if(l->error){problem_text=why(l->error);break;}
   qsort(l->e.p,l->e.n,sizeof(Entry),[](const void* a,const void* b){return StrCmpLogicalW(static_cast<const Entry*>(a)->name.c(),static_cast<const Entry*>(b)->name.c());});
   tree[i].open=true;const int d=tree[i].depth+1;for(size_t k=0;k<l->e.n;++k){Node& n=tree.insert(i+1+k);n.path=join(l->path,l->e[k].name.c());n.label=l->e[k].name;n.depth=d;}
   break;}
 }else if(l->seq==list_seq){
  loading=false;KillTimer(window,2);
  if(l->error){problem_text=Ws(l->path).add(L": ").add(why(l->error));SetWindowTextW(address,path.c());}
  else{
   const bool again=same(path.c(),l->path.c());problem_text=L"";items.take(l->e);sort_items();path=l->path;if(!again)top=0;selected=anchor=-1;
   for(size_t i=0;i<items.n;++i)if(!keep_name.empty()&&same(items[i].name.c(),keep_name.c())){select(int(i));reveal();}
   if(!moving_in_history&&(!visits.n||!same(visits[visit].c(),path.c()))){while(visits.n>visit+1)visits.remove(visits.n-1);if(visits.n==64)visits.remove(0);visits.more()=path;visit=visits.n-1;}
   SetWindowTextW(address,path.c());set_title();}
  clamp();}
 l->~Listing();free(l);redraw();}
static void history(int d){const size_t to=visit+size_t(d);if(d<0?!visit:to>=visits.n)return;visit=to;moving_in_history=true;load(visits[visit],L"");}
static Ws home(){wchar_t b[MAX_PATH];return SUCCEEDED(SHGetFolderPathW(nullptr,CSIDL_PROFILE,nullptr,0,b))?Ws(b):Ws(L"C:\\");}
static void go_address(){
 wchar_t t[4096],full[4096];GetWindowTextW(address,t,4096);SetFocus(window);Ws s(t);while(s.n&&s.p[s.n-1]==L' ')s.cut(s.n-1);if(s.empty()){SetWindowTextW(address,path.c());return;}
 if(s.p[0]==L'"'){Ws q(s.c()+1);if(q.n&&q.p[q.n-1]==L'"')q.cut(q.n-1);s=q;}
 if(s.n==2&&s.p[1]==L':')s.add(L"\\");
 if(!PathIsRelativeW(s.c()))wcscpy(full,s.c());else wcscpy(full,join(path,s.c()).n<4000?join(path,s.c()).c():s.c());
 wchar_t norm[4096];const DWORD k=GetFullPathNameW(full,4096,norm,nullptr);Ws to(k&&k<4096?norm:full);if(to.n>3&&to.p[to.n-1]==L'\\'&&!PathIsRootW(to.c()))to.cut(to.n-1);
 navigate(to);}

// ---- the clipboard: Windows' own, so Explorer and this program understand each other ---------------------------------
static void collect(){picks.clear();for(auto& e:items)if(e.marked)picks.more()=join(path,e.name.c());}
static void put_text(const Ws& s){
 const HGLOBAL g=GlobalAlloc(GMEM_MOVEABLE,(s.n+1)*sizeof(wchar_t));if(!g)return;memcpy(GlobalLock(g),s.c(),(s.n+1)*sizeof(wchar_t));GlobalUnlock(g);
 if(OpenClipboard(window)){EmptyClipboard();if(!SetClipboardData(CF_UNICODETEXT,g))GlobalFree(g);CloseClipboard();}else GlobalFree(g);}
static void clip(bool cut){
 collect();if(!picks.n)return;size_t n=sizeof(DROPFILES)/sizeof(wchar_t)+1;for(auto& p:picks)n+=p.n+1;
 const HGLOBAL g=GlobalAlloc(GHND,n*sizeof(wchar_t)+sizeof(DROPFILES)),f=GlobalAlloc(GHND,sizeof(DWORD));if(!g||!f)return;
 auto* d=static_cast<DROPFILES*>(GlobalLock(g));d->pFiles=sizeof(DROPFILES);d->fWide=TRUE;auto* t=reinterpret_cast<wchar_t*>(d+1);for(auto& p:picks){memcpy(t,p.c(),(p.n+1)*sizeof(wchar_t));t+=p.n+1;}*t=0;GlobalUnlock(g);
 *static_cast<DWORD*>(GlobalLock(f))=cut?DROPEFFECT_MOVE:DROPEFFECT_COPY|DROPEFFECT_LINK;GlobalUnlock(f);
 if(!OpenClipboard(window)){GlobalFree(g);GlobalFree(f);note(L"Copy",L"Another program is holding the clipboard. Try again.");return;}
 EmptyClipboard();if(!SetClipboardData(CF_HDROP,g))GlobalFree(g);if(!SetClipboardData(RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT),f))GlobalFree(f);CloseClipboard();}
static void clip_look(){
 clip_n=0;clip_cut=false;if(!IsClipboardFormatAvailable(CF_HDROP)||!OpenClipboard(window))return;
 if(const HANDLE h=GetClipboardData(CF_HDROP))clip_n=DragQueryFileW(static_cast<HDROP>(h),0xffffffff,nullptr,0);
 if(const HANDLE h=GetClipboardData(RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT)))if(const auto* e=static_cast<const DWORD*>(GlobalLock(h))){clip_cut=*e&DROPEFFECT_MOVE;GlobalUnlock(h);}
 CloseClipboard();}

// ---- starting and finishing work --------------------------------------------------------------------------------------
static Work* new_work(Kind k){Work* w=static_cast<Work*>(calloc(1,sizeof(Work)));if(!w)no_memory();w->kind=k;w->style=m_style;w->loud=m_loud;w->bits=m_bits;w->looking=true;InitializeCriticalSection(&w->lock);return w;}
static void free_work(Work* w){DeleteCriticalSection(&w->lock);w->~Work();free(w);}
static void start(Work* w){
 work=w;const HANDLE t=CreateThread(nullptr,0,worker,w,0,nullptr);if(!t){free_work(w);work=nullptr;note(L"Moki Navigator",why(GetLastError()));return;}CloseHandle(t);
 open_dlg(D_WORK,w->kind==COPY?L"Copying":w->kind==MOVE?L"Moving":w->kind==MASTER?L"Master":w->kind==MP3?L"Make MP3":w->kind==EJECT?L"Eject":L"Burn to disc",Ws());SetTimer(window,1,100,nullptr);}
static void bring(Vec<Ws>& from,const Ws& to,bool cut,bool clipboard){             // copy or move these into a folder
 if(work||!from.n)return;Work* w=new_work(cut?MOVE:COPY);w->from_clip=clipboard;
 for(auto& s:from){
  Top& t=w->top.more();t.src=s;while(t.src.n>3&&t.src.p[t.src.n-1]==L'\\')t.src.cut(t.src.n-1);
  const wchar_t* base=leaf(t.src.c());t.dst=join(to,base);
  if(PathIsRootW(t.src.c())){t.failed=true;w->problem(L"A whole drive cannot be copied like this. Open it and select what is in it.",t.src.c());continue;}
  if(cut&&same(t.src.c(),t.dst.c())){t.failed=true;w->problem(L"That is the same place.",t.src.c());continue;}
  const Ws in=join(t.src,L"");if(t.dst.n>in.n&&CompareStringOrdinal(t.dst.c(),int(in.n),in.c(),int(in.n),TRUE)==CSTR_EQUAL){t.failed=true;w->problem(L"A folder cannot go inside itself.",t.src.c());continue;}
  if(!cut&&there(t.dst)){                                                // a copy beside it: NAME (2).TXT
   const bool dir=is_dir(t.src);const size_t e=dir?0:wcslen(ext_of(base)),stem=wcslen(base)-e;
   for(unsigned k=2;k<1000;++k){Ws n;n.add(base,stem).add(L" (").num(k).add(L")").add(base+stem);t.dst=join(to,n.c());bool taken=there(t.dst);for(auto& o:w->top)if(&o!=&t&&same(o.dst.c(),t.dst.c()))taken=true;if(!taken)break;}}}
 start(w);}
static void paste(){
 if(work||loading)return;Vec<Ws> f;bool cut=false;clip_look();cut=clip_cut;
 if(!IsClipboardFormatAvailable(CF_HDROP)||!OpenClipboard(window))return;
 if(const HDROP h=static_cast<HDROP>(GetClipboardData(CF_HDROP))){const UINT n=DragQueryFileW(h,0xffffffff,nullptr,0);for(UINT i=0;i<n;++i){const UINT k=DragQueryFileW(h,i,nullptr,0);wchar_t* t=static_cast<wchar_t*>(malloc((k+1)*sizeof(wchar_t)));if(!t)no_memory();DragQueryFileW(h,i,t,k+1);f.more()=t;free(t);}}
 CloseClipboard();bring(f,path,cut,true);}
static Ws count_text(unsigned done,size_t all,const wchar_t* what){return Ws().num(done).add(L" of ").num(all).add(what);}
static void burn_worked(Work* w);
static void worked(){
 KillTimer(window,1);Work* w=work;work=nullptr;if(closing){free_work(w);DestroyWindow(window);return;}
 if(w->kind==EJECT){const bool bad=!w->trouble.empty()&&!eject_force&&w->trouble.p[0]==L'D'&&drive_kind(Ws().add(&eject_letter,1).add(L":\\"))!=DRIVE_CDROM;const Ws t(w->trouble.empty()?w->result:w->trouble);free_work(w);build_tree();if(t.empty())close_dlg();else open_dlg(bad?D_EJECT:D_NOTE,L"Eject",t);return;}
 if(w->kind==BURN_LOOK||w->kind==BURN){burn_worked(w);return;}
 const wchar_t* title=dlg_title.c();Ws t,last;for(auto& x:w->top)if(x.done&&(w->kind==COPY||w->kind==MOVE))last=leaf(x.dst.c());
 if(w->kind==COPY||w->kind==MOVE){
  if(w->kind==MOVE&&w->from_clip&&w->done&&!w->stopped&&OpenClipboard(window)){EmptyClipboard();CloseClipboard();}
  if(w->stopped||!w->trouble.empty()){t=count_text(w->done,w->top.n,w->kind==MOVE?L" were moved.":L" were copied.");if(w->stopped)t.add(w->kind==MOVE?L"\nYou stopped it before the rest was done. What was not moved is still where it was.":L"\nYou stopped it before the rest was done.");}
 }else if(w->kind==MASTER){
  if(w->done){t.num(w->done).add(w->done==1?L" song is mastered, in\n":L" songs are mastered, in\n").add(w->folder).add(L"\nThe new ones have \"master\" in their names. Your own songs were not changed.");if(w->quiet)t.add(L"\n").num(w->quiet).add(L" of them could not get as loud as you asked.");}
  else t=L"No song was mastered.";if(w->stopped)t.add(L"\nYou stopped it before the rest were done.");
 }else{
  if(w->done){const auto mb=[&](uint64_t v){v=(v+99999)/100000;t.num(v/10).add(L".").num(v%10);};t.num(w->done).add(w->done==1?L" MP3 is made, in\n":L" MP3s are made, in\n").add(w->folder).add(L"\nSize: ");mb(w->mp3_after);t.add(L" MB instead of ");mb(w->mp3_before);t.add(L" MB. The .wav songs are still there.");}
  else t=L"No MP3 was made.";if(w->stopped)t.add(L"\nYou stopped it before the rest were done.");}
 if(!w->trouble.empty())t.add(L"\nThe first problem was with:\n").add(w->trouble_with).add(L"\n").add(w->trouble);
 if(!w->left_half.empty())t.add(L"\nHalf a file may still be there. Delete it: ").add(w->left_half);
 const Ws title2(w->kind==COPY?L"Copy":w->kind==MOVE?L"Move":title);
 if(t.empty())close_dlg();else note(title2.c(),t);
 refresh(last.empty()?nullptr:last.c());tree_again(path);free_work(w);}
static void songs(Kind k){
 collect();Work* w=new_work(k);for(auto& p:picks)if(k==MP3?is_wav(p.c()):is_song(p.c()))w->top.more().src=p;
 if(!w->top.n){free_work(w);note(k==MP3?L"Make MP3":L"Master",k==MP3?L"Select one or more .wav songs first.":L"Select one or more songs first (.wav or .mp3).");return;}
 start(w);}
static void master_box(){
 unsigned n=0;for(auto& e:items)n+=e.marked&&!e.dir&&is_song(e.name.c());if(!n){note(L"Master",L"Select one or more songs first (.wav or .mp3).");return;}
 const auto& p=studio::mfx::presets()[m_style];Ws t;t.num(n).add(n==1?L" song.":L" songs, all done the same way.").add(L"\nStyle: ").ascii(p.name).add(L"\n").ascii(p.about).add(L"\nLoudness: ").ascii(studio::mfx::target_names[m_loud]);
 t.add(L"\nBits: ").add(m_bits==24?L"24, finer than a CD (half as big again)":m_bits==32?L"32, for programs that want it (twice as big)":L"16, like a CD");open_dlg(D_MASTER,L"Master",t);}
// ---- Eject -------------------------------------------------------------------------------------------------------------------
static void eject(wchar_t c,bool force=false){
 if(work||(dlg!=D_NONE&&dlg!=D_EJECT))return;eject_force=force;c=wchar_t(c&~32);wchar_t me[MAX_PATH*2]={0},sys[MAX_PATH];GetModuleFileNameW(nullptr,me,MAX_PATH*2);
 if(me[1]==L':'&&(me[0]&~32)==c){note(L"Eject",L"Moki Navigator itself was started from this drive, so it cannot let go of it.\nClose Moki Navigator, copy it to this computer (the Desktop, for example), and start it from there.");return;}
 if(GetSystemDirectoryW(sys,MAX_PATH))SetCurrentDirectoryW(sys);              // it may have been started in a folder of that drive
 if(path.n>1&&path.p[1]==L':'&&(path.p[0]&~32)==c)navigate(home());           // do not stay on it
 eject_letter=c;Work* w=new_work(EJECT);start(w);}
static void eject_menu(int x,int y){                                         // one drive: that one. Several: which?
 unsigned n=0;wchar_t only=0;for(int i=0;i<26;++i)if(stick_mask>>i&1){++n;only=wchar_t(L'A'+i);}if(n==1){eject(only);return;}if(!n)return;
 const HMENU m=CreatePopupMenu();for(auto& t:tree)if(!t.depth&&t.path.n==3&&t.path.p[1]==L':'&&(stick_mask>>((t.path.p[0]|32)-L'a')&1))AppendMenuW(m,MF_STRING,UINT_PTR(t.path.p[0]),Ws(L"Eject ").add(t.label).c());
 POINT p={x,y};ClientToScreen(window,&p);const int c=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,window,nullptr);DestroyMenu(m);if(c)eject(wchar_t(c));}
// ---- Burn to disc. Which kind, a look at the songs and the disc, then the box with Practice and Burn -------------------------
static void burn_box(const Ws& t){open_dlg(D_BURN,L"Burn to disc",t);}
static void burn_start(bool music){collect();if(!picks.n)return;burn_music=music;burn_from.clear();for(auto& p:picks)burn_from.more()=p;burn_name=picks.n==1&&is_dir(picks[0])?Ws(leaf(picks[0].c())):Ws(L"MOKI");start(new_work(BURN_LOOK));}
static void burn_kind(){Ws t(L"What kind of disc?\nA music CD plays in a car or a stereo. A file disc keeps the songs as files, for a computer.");if(disc_count()>1)t.add(L"\nDisc drive: ").add(&burn_drive,1).add(L":");open_dlg(D_BURNKIND,L"Burn to disc",t);}
static void burn_ask(){
 if(drive_kind(path)==DRIVE_CDROM){note(L"Burn to disc",L"These are on a disc themselves. Copy them to a folder on this computer first, then burn them from there.");return;}
 if(!disc_count()){                                                       // 1.1.1: say why, instead of a gray line in the menu
  wchar_t t[300];if(QueryDosDeviceW(L"CdRom0",t,300))note(L"Burn to disc",L"This computer has a disc drive, but Windows gave it no drive letter.\nPress the Windows key and X, choose Disk Management, right-click CD-ROM 0, choose Change Drive Letter and Paths, and add a letter. Then try again.");
  else note(L"Burn to disc",L"Windows does not see a disc drive on this computer.\nIf the burner plugs into USB, unplug it, plug it in again, and wait half a minute. Some burners need two USB plugs, or a plug on the computer itself and not on a hub.\nIf it shows up in Windows Explorer under This PC, it works here too.");
  return;}
 collect();if(!picks.n)return;if(!disc_count()){note(L"Burn to disc",L"This computer has no disc drive that Windows can see. If it is a USB drive, plug it in and try again.");return;}
 if(burn_drive<L'A'||drive_kind(Ws().add(&burn_drive,1).add(L":\\"))!=DRIVE_CDROM)burn_drive=next_disc(L'Z');
 bool songs=true;for(auto& e:items)if(e.marked&&(e.dir||!is_song(e.name.c())))songs=false;if(songs||disc_count()>1)burn_kind();else burn_start(false);}
static void burn_go(bool practice){burn_job.practice=practice;dlg=D_NONE;start(new_work(BURN));if(!work)disc_close();}
static void burn_worked(Work* w){
 const Ws t(w->result);const bool look=w->kind==BURN_LOOK,bad=!w->trouble.empty(),stopped=w->stopped;const Ws trouble(w->trouble);free_work(w);
 if(look){if(stopped||bad)disc_close();if(stopped)close_dlg();else if(bad)note(L"Burn to disc",trouble);else burn_box(t);return;}
 if(burn_job.practice&&burn_job.state==burn::State::Done){burn_box(Ws(t).add(L"\nBurn it for real now?"));return;}
 disc_close();note(L"Burn to disc",t);build_tree();}
static void delete_box(){
 collect();if(!picks.n)return;const UINT k=drive_kind(path);unsigned dirs=0;for(auto& e:items)dirs+=e.marked&&e.dir;Ws t;
 if(picks.n==1)t.add(dirs?L"Delete this folder and everything in it?\n":L"Delete this file?\n").add(leaf(picks[0].c()));
 else{t.add(L"Delete these ").num(picks.n).add(L" items").add(dirs?L", and everything in the folders?\n":L"?\n");for(size_t i=0;i<picks.n&&i<3;++i)t.add(leaf(picks[i].c())).add(L"\n");if(picks.n>3)t.add(L"and ").num(picks.n-3).add(L" more");}
 t.add(k==DRIVE_FIXED?picks.n==1?L"\nThe Recycle Bin keeps it for a while.":L"\nThe Recycle Bin keeps them for a while.":L"\nThis drive has no Recycle Bin. What you delete here is GONE FOR GOOD.");open_dlg(D_DELETE,L"Delete",t);}
static void delete_now(){
 close_dlg();size_t n=1;for(auto& p:picks){if(p.n>=MAX_PATH){note(L"Delete",L"The name with its folders is too long for Windows' Recycle Bin. Rename or move something above it first.");return;}n+=p.n+1;}
 wchar_t* l=static_cast<wchar_t*>(calloc(n+1,sizeof(wchar_t)));if(!l)no_memory();wchar_t* t=l;for(auto& p:picks){memcpy(t,p.c(),(p.n+1)*sizeof(wchar_t));t+=p.n+1;}
 SHFILEOPSTRUCTW o;memset(&o,0,sizeof o);o.hwnd=window;o.wFunc=FO_DELETE;o.pFrom=l;o.fFlags=FILEOP_FLAGS(FOF_ALLOWUNDO|FOF_NOCONFIRMATION|(drive_kind(path)==DRIVE_FIXED?FOF_WANTNUKEWARNING:0));
 SHFileOperationW(&o);free(l);refresh(L"");tree_again(path);}                    // Windows itself says what went wrong
static void named(){                                                       // OK in Rename or New Folder
 wchar_t t[1024];GetWindowTextW(entry,t,1024);Ws n(t);while(n.n&&(n.p[n.n-1]==L' '||n.p[n.n-1]==L'.'))n.cut(n.n-1);const bool fresh=dlg==D_FOLDER;
 if(n.empty())return;for(size_t i=0;i<n.n;++i)if(wcschr(L"\\/:*?\"<>|",n.p[i])||n.p[i]<32){dlg_text=why(ERROR_INVALID_NAME);redraw();return;}
 const Ws to=join(path,n.c()),from=join(path,rename_from.c());close_dlg();
 if(fresh){if(!CreateDirectoryW(lp(to).c(),nullptr)){note(L"New Folder",why(GetLastError()));return;}}
 else if(wcscmp(to.c(),from.c())&&!MoveFileExW(lp(from).c(),lp(to).c(),0)){note(L"Rename",why(GetLastError()));return;}
 refresh(n.c());tree_again(path);}
static void rename_box(){if(selected<0)return;rename_from=items[size_t(selected)].name;ask_name(D_RENAME,L"Rename",Ws(L"Enter a new name for it in this folder.\nNow: ").add(rename_from),rename_from.c());}
static void open_selected(){
 if(selected<0)return;const Entry& e=items[size_t(selected)];const Ws p=join(path,e.name.c());if(e.dir){navigate(p);return;}
 // a program keeps the folder it is started in open for as long as it runs: only programs get it, not the player of a song
 const wchar_t* e_=ext_of(e.name.c());const Ws in_(same(e_,L".exe")||same(e_,L".bat")||same(e_,L".cmd")?path:home());
 const INT_PTR r=reinterpret_cast<INT_PTR>(ShellExecuteW(window,nullptr,p.c(),nullptr,in_.c(),SW_SHOWNORMAL));
 if(r==SE_ERR_NOASSOC)ShellExecuteW(window,L"openas",p.c(),nullptr,in_.c(),SW_SHOWNORMAL);else if(r<=32&&GetLastError()!=ERROR_CANCELLED)note(L"Open",why(DWORD(r)));}
static void properties(){SHELLEXECUTEINFOW s;memset(&s,0,sizeof s);s.cbSize=sizeof s;s.fMask=SEE_MASK_INVOKEIDLIST;s.hwnd=window;s.lpVerb=L"properties";const Ws p=selected>=0?join(path,items[size_t(selected)].name.c()):path;s.lpFile=p.c();s.nShow=SW_SHOW;ShellExecuteExW(&s);}

// ---- drawing -----------------------------------------------------------------------------------------------------------
static HDC dc=nullptr;static COLORREF C(uint32_t rgb){return RGB(rgb>>16&255,rgb>>8&255,rgb&255);}
static void box(int x,int y,int w,int h,uint32_t rgb){if(w<=0||h<=0)return;const RECT r={x,y,x+w,y+h};SetBkColor(dc,C(rgb));ExtTextOutW(dc,0,0,ETO_OPAQUE,&r,nullptr,0,nullptr);}
static void text(int x,int y,const wchar_t* s,uint32_t rgb,int right,UINT how=0){RECT r={x,y,right,y+S(22)};if(right<=x)return;SetTextColor(dc,C(rgb));SetBkMode(dc,TRANSPARENT);DrawTextW(dc,s,-1,&r,DT_SINGLELINE|DT_NOPREFIX|DT_VCENTER|DT_END_ELLIPSIS|how);}
static bool in(int x,int y,const RECT& r){return x>=r.left&&x<r.right&&y>=r.top&&y<r.bottom;}
static void button(int x,int y,int w,const wchar_t* s,int id,bool on=true){                          // all in real pixels
 Btn& b=btns.more();b.r={x,y,x+w,y+S(30)};b.text=s;b.id=id;b.on=on;const bool down=on&&pressed==id&&hover_button==id;
 box(x,y,w,S(30),!on?0x293640:down?0x1f2c37:hover_button==id?0x466e83:0x354452);text(x+S(4)+(down?1:0),y+S(4)+(down?1:0),s,on?0xffffff:0x8696a2,x+w-S(4),DT_CENTER);}
static void file_icon(int x,int y,const Entry& e){
 const auto b=[&](int a,int c,int w,int h,uint32_t rgb){box(x+S(a),y+S(c),S(a+w)-S(a),S(c+h)-S(c),rgb);};
 if(e.dir){b(1,4,8,4,0xf8dc86);b(0,7,18,12,0xe4b950);b(1,8,16,2,0xf8dc86);return;}
 const wchar_t* x_=ext_of(e.name.c());
 if(same(x_,L".exe")||same(x_,L".msi")||same(x_,L".bat")){b(0,3,18,15,0x8fd7bb);b(2,7,14,9,0x203943);b(4,9,2,2,0xb3f0d8);b(7,12,5,1,0xb3f0d8);return;}
 const bool doc=same(x_,L".txt")||same(x_,L".md")||same(x_,L".doc")||same(x_,L".docx")||same(x_,L".pdf");
 b(2,2,10,17,doc?0xbadffd:0xe0e6ea);b(12,6,4,13,doc?0xbadffd:0xe0e6ea);b(12,4,2,2,0x8da3af);
 if(doc){b(5,9,8,1,0x365575);b(5,12,8,1,0x365575);b(5,15,6,1,0x365575);}
 else if(is_song(e.name.c())){b(9,6,2,9,0x2f6f8f);b(5,13,5,3,0x2f6f8f);b(11,6,3,2,0x2f6f8f);}}
static void scrollbar(int x,int y,int total,int offset){
 const int v=rows(),h=v*S(ROW_H);box(x,y,S(12),h,0x17242e);if(total<=v)return;int t=h*v/total;if(t<S(16))t=S(16);box(x+1,y+int(int64_t(h-t)*offset/(total-v)),S(12)-2,t,0x6395ae);}
static int scroll_to(int y,int total){const int v=rows(),h=v*S(ROW_H);if(total<=v)return 0;int t=h*v/total;if(t<S(16))t=S(16);const int r=int(int64_t(y-S(ROWS_Y)-t/2)*(total-v)/(h-t));return r<0?0:r>total-v?total-v:r;}
static void size_text(uint64_t n,Ws& o){if(n<1000000){o.num((n+999)/1000).add(L" KB");return;}const bool gb=n>=1000000000;const uint64_t t=n/(gb?100000000:100000);o.num(t/10);if(t<1000)o.add(L".").num(t%10);o.add(gb?L" GB":L" MB");}
static int size_col(){return win_w-S(20)-cw*29;}static int time_col(){return win_w-S(20)-cw*18;}static bool wide(){return win_w-S(SIDEBAR)>cw*52;}
static void work_text(Ws& t,unsigned& pc){
 Work& w=*work;EnterCriticalSection(&w.lock);const Ws name(w.name),doing(w.doing);LeaveCriticalSection(&w.lock);pc=0;
 if(w.kind==BURN){t=doing;t.add(L"\n").add(name).add(L"\n\n");pc=w.percent;t.num(pc).add(L"%\n").add(burn_job.practice?L"This is only practice: nothing is written.":L"Do not turn the computer off or take the disc out.");return;}
 if(w.kind==EJECT){t=Ws(L"Finishing what is still being written to ").add(name).add(L"\nDo not pull it out yet.");return;}
 if(w.looking){t=w.kind==BURN_LOOK?L"Looking at the disc and at what goes on it...\n":L"Looking at what there is...\n";t.add(name);return;}
 const unsigned k=w.file<w.files?w.file+1:w.files;
 if(w.kind==MASTER||w.kind==MP3){t.add(L"Song ").num(k).add(L" of ").num(w.files).add(L"\n").add(name).add(L"\n\n");pc=w.percent;t.num(pc).add(L"%\n").add(doing);return;}
 const uint64_t total=w.total;uint64_t d=w.before+w.at;if(d>total)d=total;pc=total?unsigned(d*100/total):0;
 t.add(w.kind==MOVE?L"Moving file ":L"Copying file ").num(k).add(L" of ").num(w.files).add(L"\n").add(name).add(L"\n\n").num(pc).add(L"%    ");size_text(d,t);t.add(L" of ");size_text(total,t);t.add(L"\n");
 const uint64_t gone=GetTickCount64()-w.started;
 if(gone>2000&&d>total/100&&d<total){const uint64_t s=gone*((total-d)/1000+1)/(d/1000+1)/1000;if(s<10)t.add(L"A few seconds left");else if(s<55)t.add(L"About ").num((s+5)/10*10).add(L" seconds left");else if(s<90)t.add(L"About a minute left");else t.add(L"About ").num((s+30)/60).add(L" minutes left");}}
static bool only_songs(){for(auto& e:items)if(e.marked&&(e.dir||!is_song(e.name.c())))return false;return true;}
static RECT dlg_rect(){const int w=S(600)<win_w-S(10)?S(600):win_w-S(10),h=dlg==D_NOTE||dlg==D_EJECT||dlg==D_DELETE||dlg==D_BURN?S(262):S(236);int x=(win_w-w)/2,y=(win_h-h)/2-S(20);if(x<0)x=0;if(y<0)y=0;return {x,y,x+w,y+h};}
static void paint_dlg(){
 const RECT r=dlg_rect();const int x=r.left,y=r.top,w=r.right-r.left,b=r.bottom-S(38),e=r.right;
 box(x-S(1),y-S(1),w+S(2),r.bottom-y+S(2),0x0e171e);box(x,y,w,r.bottom-y,0x24303b);box(x,y,w,S(30),0x3f7f9d);SelectObject(dc,bold);text(x+S(12),y+S(4),dlg_title.c(),0xffffff,e-S(12));SelectObject(dc,font);
 Ws t(dlg_text);unsigned pc=0;if(dlg==D_WORK&&work)work_text(t,pc);
 const bool name=dlg==D_RENAME||dlg==D_FOLDER;RECT q={x+S(14),y+S(40),e-S(14),name?b-S(34):b-S(4)};SetTextColor(dc,C(0xe9eef2));SetBkMode(dc,TRANSPARENT);
 if(dlg==D_WORK){int yy=q.top;const wchar_t* s=t.c();while(*s){const wchar_t* n=wcschr(s,L'\n');Ws l;l.add(s,n?size_t(n-s):wcslen(s));text(q.left,yy,l.c(),0xe9eef2,q.right);yy+=S(24);if(!n)break;s=n+1;}
  if(work&&!work->looking){const int by=q.top+2*S(24)+S(2),len=q.right-q.left;box(q.left,by,len,S(18),0x15232d);box(q.left+S(2),by+S(2),(len-S(4))*int(pc>100?100:pc)/100,S(14),0x4aa3c7);}}
 else DrawTextW(dc,t.c(),-1,&q,DT_WORDBREAK|DT_NOPREFIX|DT_EDITCONTROL);
 if(name)box(x+S(14),b-S(32),w-S(28),S(26),0x15232d);
 switch(dlg){
  case D_NOTE:button(e-S(96),b,S(84),L"Close",B_CLOSE);break;
  case D_EJECT:button(e-S(350),b,S(84),L"Cancel",B_CLOSE);button(e-S(256),b,S(100),L"Try again",B_AGAIN);button(e-S(146),b,S(134),L"Eject anyway",B_ANYWAY);break;
  case D_RENAME:case D_FOLDER:button(e-S(190),b,S(84),L"Cancel",B_CLOSE);button(e-S(96),b,S(84),L"OK",B_OK);break;
  case D_DELETE:button(e-S(190),b,S(84),L"Cancel",B_CLOSE);button(e-S(96),b,S(84),L"Delete",B_DELETE);break;
  case D_MASTER:button(e-S(476),b,S(84),L"Cancel",B_CLOSE);button(e-S(382),b,S(84),L"Style",B_STYLE);button(e-S(288),b,S(100),L"Loudness",B_LOUD);button(e-S(178),b,S(74),L"Bits",B_BITS);button(e-S(94),b,S(84),L"Start",B_START);break;
  case D_BURNKIND:button(e-S(disc_count()>1?410:316),b,S(84),L"Cancel",B_CLOSE);if(disc_count()>1)button(e-S(316),b,S(84),L"Drive",B_DRIVE);button(e-S(222),b,S(108),L"File disc",B_FILES);button(e-S(104),b,S(94),L"Music CD",B_MUSIC,only_songs());break;
  case D_BURN:button(e-S(292),b,S(84),L"Cancel",B_CLOSE);if(!burn_job.erase_first&&!burn_job.practice)button(e-S(198),b,S(94),L"Practice",B_PRACTICE);button(e-S(94),b,S(84),L"Burn",B_BURN);break;
  case D_WORK:if(work&&work->kind==BURN)break;button(e-S(96),b,S(84),work&&work->cancel?L"Stopping":L"Cancel",B_CANCEL,work&&!work->cancel);break;
  default:break;}}
static void paint_all(){
 btns.clear();SelectObject(dc,font);box(0,0,win_w,win_h,0x24303b);const int y=S(8);const bool free_=dlg==D_NONE;
 button(S(10),y,S(62),L"Back",B_BACK,visit>0);button(S(78),y,S(86),L"Forward",B_FORWARD,visit+1<visits.n);button(S(170),y,S(46),L"Up",B_UP,!parent_of(path).empty());button(S(222),y,S(62),L"Home",B_HOME);
 button(S(290),y,S(86),L"Refresh",B_REFRESH);button(S(382),y,S(122),L"New Folder",B_NEW);button(S(510),y,S(122),L"Network...",B_NET);if(stick_mask)button(S(638),y,S(70),L"Eject",B_EJECT);
 box(S(10),S(45),win_w-S(20),S(26),0x304657);if(!free_)text(S(16),S(47),path.c(),0xe9eef2,win_w-S(16));
 text(S(10),S(75),L"Folders",0x98b4c6,S(SIDEBAR));
 const auto head=[&](int x,int right,const wchar_t* s,int by,int id,UINT how=0){Ws t(s);if(sort_by==by)t.add(sort_down?L" \x25BC":L" \x25B2");text(x,S(75),t.c(),0x98b4c6,right,how);Btn& b=btns.more();b.r={x,S(74),right,S(98)};b.id=id;b.on=true;};
 const int name_end=wide()?size_col()-cw:win_w-S(24);head(S(SIDEBAR+13),name_end,L"Name",0,B_SORT_NAME);if(wide()){head(size_col(),size_col()+cw*9,L"Size",1,B_SORT_SIZE,DT_RIGHT);head(time_col(),time_col()+cw*16,L"Changed",2,B_SORT_TIME);}
 box(S(SIDEBAR-3),S(ROWS_Y-24),1,win_h-S(ROWS_Y+FOOTER-24),0x627685);
 const int v=rows(),rh=S(ROW_H),body=S(ROWS_Y);
 for(int n=0;n<v&&tree_top+n<int(tree.n);++n){const Node& t=tree[size_t(tree_top+n)];const int d=t.depth<6?t.depth:6,x=S(9+d*12),yy=body+n*rh;if(same(t.path.c(),path.c()))box(S(5),yy,S(SIDEBAR-27),rh,0x345c73);text(x,yy,t.asking?L"\x2026":t.open?L"-":L"+",0xb9dce8,x+S(14));text(x+S(15),yy,t.label.c(),0xffffff,S(SIDEBAR-22));}
 for(int n=0;n<v&&top+n<int(items.n);++n){const Entry& e=items[size_t(top+n)];const int yy=body+n*rh;if(e.marked)box(S(SIDEBAR+3),yy,win_w-S(SIDEBAR+24),rh,0x345c73);file_icon(S(SIDEBAR+12),yy+S(2),e);text(S(SIDEBAR+36),yy,e.name.c(),0xffffff,name_end);
  if(wide()){if(!e.dir){Ws s;size_text(e.size,s);text(size_col(),yy,s.c(),0xb9dce8,size_col()+cw*9,DT_RIGHT);}
   FILETIME f={DWORD(e.time),DWORD(e.time>>32)},l;SYSTEMTIME s;if(e.time&&FileTimeToLocalFileTime(&f,&l)&&FileTimeToSystemTime(&l,&s)){Ws t;const auto two=[&](unsigned k){if(k<10)t.add(L"0");t.num(k);};t.num(s.wYear).add(L"-");two(s.wMonth);t.add(L"-");two(s.wDay);t.add(L" ");two(s.wHour);t.add(L":");two(s.wMinute);text(time_col(),yy,t.c(),0x98b4c6,time_col()+cw*17);}}}
 if(!items.n&&!loading)text(S(SIDEBAR+12),body,L"Empty folder",0xe9eef2,win_w-S(24));
 scrollbar(S(SIDEBAR-18),body,int(tree.n),tree_top);scrollbar(win_w-S(17),body,int(items.n),top);
 Ws s;uint32_t rgb=0xb9dce8;
 if(loading&&shown_at)s=Ws(L"Looking in ").add(visit_target).add(L" ...");else if(!problem_text.empty()){s=problem_text;rgb=0xffca8b;}
 else{const unsigned m=marked();s.num(items.n).add(items.n==1?L" item | ":L" items | ").num(m).add(L" selected");if(m){uint64_t t=0;for(auto& e:items)if(e.marked)t+=e.size;if(t){s.add(L" (");size_text(t,s);s.add(L")");}}if(clip_n)s.add(L" | ").num(clip_n).add(clip_cut?L" to move (Ctrl+V puts them here)":L" to paste (Ctrl+V)");s.add(L" | ").add(path);}
 box(S(5),win_h-S(FOOTER),win_w-S(10),1,0x627685);text(S(10),win_h-S(FOOTER-5),s.c(),rgb,win_w-S(10));
 if(!free_){btns.clear();paint_dlg();}}
static void place_children(){
 const bool f=dlg==D_NONE;MoveWindow(address,S(16),S(49),win_w-S(32),S(20),TRUE);ShowWindow(address,f?SW_SHOWNA:SW_HIDE);
 if(dlg==D_RENAME||dlg==D_FOLDER){const RECT r=dlg_rect();MoveWindow(entry,r.left+S(20),r.bottom-S(66),r.right-r.left-S(40),S(20),TRUE);}}

// ---- the mouse, the keys and the menu ------------------------------------------------------------------------------------
static void press(int id){
 switch(id){
  case B_BACK:history(-1);break;case B_FORWARD:history(1);break;case B_UP:{const Ws p=parent_of(path);if(!p.empty()){const Ws k(leaf(path.c()));moving_in_history=false;load(p,k.c());}break;}
  case B_HOME:navigate(home());break;case B_REFRESH:if(GetLogicalDrives()!=drive_mask)build_tree();refresh();break;
  case B_NEW:ask_name(D_FOLDER,L"New Folder",L"The name of the new folder:",L"New Folder");break;
  case B_NET:WNetConnectionDialog(window,RESOURCETYPE_DISK);build_tree();redraw();break;
  case B_EJECT:eject_menu(S(638),S(38));break;
  case B_AGAIN:eject(eject_letter);break;case B_ANYWAY:eject(eject_letter,true);break;
  case B_CLOSE:close_dlg();break;case B_OK:named();break;case B_DELETE:delete_now();break;
  case B_MUSIC:burn_start(true);break;case B_FILES:burn_start(false);break;case B_DRIVE:burn_drive=next_disc(burn_drive);burn_kind();break;case B_PRACTICE:burn_go(true);break;case B_BURN:burn_go(false);break;
  case B_CANCEL:if(work&&work->kind!=BURN){work->cancel=1;work->stop=TRUE;redraw();}break;
  case B_STYLE:m_style=(m_style+1)%studio::mfx::preset_count;master_box();break;case B_LOUD:m_loud=(m_loud+1)%7;master_box();break;case B_BITS:m_bits=m_bits==16?24:m_bits==24?32:16;master_box();break;
  case B_START:songs(MASTER);break;
  case B_SORT_NAME:case B_SORT_SIZE:case B_SORT_TIME:{const int by=id-B_SORT_NAME;if(sort_by==by)sort_down=!sort_down;else{sort_by=by;sort_down=by!=0;}sort_items();selected=anchor=-1;for(size_t i=0;i<items.n;++i)if(items[i].marked)selected=anchor=int(i);redraw();break;}
  default:break;}}
static int button_at(int x,int y){for(size_t i=btns.n;i-->0;)if(btns[i].on&&in(x,y,btns[i].r))return btns[i].id;return -1;}
static int row_at(int x,int y){if(x<S(SIDEBAR)||x>=win_w-S(20)||y<S(ROWS_Y)||y>=S(ROWS_Y)+rows()*S(ROW_H))return -2;const int i=top+(y-S(ROWS_Y))/S(ROW_H);return i<int(items.n)?i:-1;}
static int bar_drag=0;
static void down(int x,int y,bool twice){
 SetFocus(window);const int id=button_at(x,y);hover_button=id;if(id>=0){pressed=id;SetCapture(window);redraw();return;}
 if(dlg!=D_NONE)return;
 problem_text=L"";const int body=S(ROWS_Y),h=rows()*S(ROW_H);
 if(y>=body&&y<body+h){
  if(x>=win_w-S(18)){bar_drag=2;SetCapture(window);top=scroll_to(y,int(items.n));redraw();return;}
  if(x>=S(SIDEBAR-18)&&x<S(SIDEBAR-5)){bar_drag=1;SetCapture(window);tree_top=scroll_to(y,int(tree.n));redraw();return;}
  if(x<S(SIDEBAR-18)){const size_t i=size_t(tree_top+(y-body)/S(ROW_H));if(i<tree.n){const int d=tree[i].depth<6?tree[i].depth:6;if(x<S(9+d*12+14)&&x>=S(9+d*12-4))toggle(i);else navigate(Ws(tree[i].path));}return;}}
 const int i=row_at(x,y);if(i==-2)return;const bool ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0;
 if(i<0){if(!ctrl&&!shift)select(-1);}
 else if(shift){const int a=anchor<0?i:anchor;unmark();for(int k=a<i?a:i;k<=(a<i?i:a);++k)items[size_t(k)].marked=true;selected=i;}
 else if(ctrl){Entry& e=items[size_t(i)];e.marked=!e.marked;anchor=i;selected=e.marked?i:-1;if(selected<0)for(size_t k=0;k<items.n;++k)if(items[k].marked)selected=int(k);}
 else{const bool was=i==selected;select(i);if(twice&&was){open_selected();return;}}
 redraw();}
enum Menu{M_OPEN=1,M_RENAME,M_COPY,M_CUT,M_DELETE,M_PATH,M_MP3,M_MASTER,M_PROP,M_PASTE,M_REFRESH,M_FOLDER,M_ABOUT,M_BURN,M_EJECT};
static void menu(int x,int y){
 if(dlg!=D_NONE)return;
 if(x<S(SIDEBAR-18)&&y>=S(ROWS_Y)&&y<S(ROWS_Y)+rows()*S(ROW_H)){                // on a drive in the list on the left
  const size_t k=size_t(tree_top+(y-S(ROWS_Y))/S(ROW_H));if(k>=tree.n)return;const Ws at(tree[k].path);if(tree[k].depth||at.n!=3||at.p[1]!=L':'||!can_eject(at.p[0],drive_kind(at)))return;
  const HMENU m=CreatePopupMenu();AppendMenuW(m,MF_STRING,M_OPEN,L"Open");AppendMenuW(m,MF_STRING,M_EJECT,L"Eject");POINT p={x,y};ClientToScreen(window,&p);
  const int c=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,window,nullptr);DestroyMenu(m);if(c==M_OPEN)navigate(at);else if(c==M_EJECT)eject(at.p[0]);return;}
 const int i=row_at(x,y);if(i==-2)return;
 if(i>=0){if(!items[size_t(i)].marked)select(i);else selected=i;}else select(-1);redraw();UpdateWindow(window);
 const HMENU m=CreatePopupMenu();unsigned wavs=0,all=0;for(auto& e:items)if(e.marked&&!e.dir){wavs+=is_wav(e.name.c());all+=is_song(e.name.c());}
 const auto add=[&](int id,const wchar_t* s,bool on=true){AppendMenuW(m,MF_STRING|(on?0u:unsigned(MF_GRAYED)),UINT_PTR(id),s);};const auto line=[&]{AppendMenuW(m,MF_SEPARATOR,0,nullptr);};
 if(i>=0){add(M_OPEN,L"Open");add(M_RENAME,L"Rename\tF2");add(M_COPY,L"Copy\tCtrl+C");add(M_CUT,L"Move\tCtrl+X");add(M_DELETE,L"Delete\tDel");add(M_PATH,L"Copy path");line();add(M_MP3,L"Make MP3",wavs);add(M_MASTER,L"Master...",all);add(M_BURN,L"Burn to disc...");line();add(M_PROP,L"Properties");}
 else{add(M_PASTE,L"Paste\tCtrl+V",clip_n);add(M_FOLDER,L"New Folder...");add(M_REFRESH,L"Refresh\tF5");if(path.n>2&&path.p[1]==L':'&&can_eject(path.p[0],drive_kind(path)))add(M_EJECT,Ws(L"Eject ").add(path.c(),2).c());line();add(M_PROP,L"Properties");add(M_ABOUT,L"About Moki Navigator");}
 POINT p={x,y};ClientToScreen(window,&p);const int c=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,window,nullptr);DestroyMenu(m);
 switch(c){case M_OPEN:open_selected();break;case M_RENAME:rename_box();break;case M_COPY:clip(false);break;case M_CUT:clip(true);break;case M_DELETE:delete_box();break;
  case M_PATH:{collect();Ws t;for(size_t k=0;k<picks.n;++k){if(k)t.add(L"\r\n");t.add(picks[k]);}put_text(t);break;}
  case M_MP3:songs(MP3);break;case M_MASTER:master_box();break;case M_BURN:burn_ask();break;case M_EJECT:eject(path.p[0]);break;case M_PROP:properties();break;case M_PASTE:paste();break;case M_REFRESH:press(B_REFRESH);break;case M_FOLDER:press(B_NEW);break;
  case M_ABOUT:note(L"About",L"Moki Navigator " NAV_VERSION L" for Windows\nNo Gates. No Problems.\nThe file manager of MOKI 64, by Joe Drivdahl. Mastering and MP3s use the same code as in MOKI 64.\nReading MP3s: minimp3 (public domain).");break;default:break;}}
static void key(unsigned k){
 const bool ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0,alt=GetKeyState(VK_MENU)<0;
 if(dlg!=D_NONE){
  if(k==VK_ESCAPE){if(dlg==D_WORK)press(B_CANCEL);else close_dlg();}
  else if(k==VK_RETURN&&dlg==D_NOTE)close_dlg();
  else if(dlg==D_DELETE&&k=='Y')delete_now();                             // Return never deletes
  return;}
 if(alt){if(k==VK_LEFT)history(-1);else if(k==VK_RIGHT)history(1);else if(k==VK_UP)press(B_UP);else if(k==VK_RETURN)properties();return;}
 if(ctrl){switch(k){case 'A':for(auto& e:items)e.marked=true;if(selected<0&&items.n)selected=0;break;case 'C':clip(false);break;case 'X':clip(true);break;case 'V':paste();break;case 'L':SetFocus(address);SendMessageW(address,EM_SETSEL,0,-1);break;default:break;}redraw();return;}
 switch(k){
  case VK_UP:case VK_DOWN:case VK_PRIOR:case VK_NEXT:case VK_HOME:case VK_END:{
   if(!items.n)break;const int last=int(items.n)-1;int i=k==VK_HOME?0:k==VK_END?last:selected<0?0:selected+(k==VK_UP?-1:k==VK_DOWN?1:k==VK_PRIOR?-rows():rows());i=i<0?0:i>last?last:i;
   if(shift){const int a=anchor<0?i:anchor;unmark();for(int q=a<i?a:i;q<=(a<i?i:a);++q)items[size_t(q)].marked=true;selected=i;anchor=a;}else select(i);reveal();break;}
  case VK_RETURN:open_selected();break;case VK_BACK:press(B_UP);break;case VK_DELETE:delete_box();break;case VK_F2:rename_box();break;case VK_F5:press(B_REFRESH);break;case VK_ESCAPE:problem_text=L"";break;case VK_TAB:SetFocus(address);SendMessageW(address,EM_SETSEL,0,-1);break;default:return;}
 redraw();}
static void letter(wchar_t c){                                             // typing jumps to a name
 if(dlg!=D_NONE||c<32||GetKeyState(VK_CONTROL)<0)return;const uint64_t t=GetTickCount64();if(t-type_at>900)type_ahead=L"";type_at=t;type_ahead.add(&c,1);
 for(size_t i=0;i<items.n;++i)if(items[i].name.n>=type_ahead.n&&CompareStringOrdinal(items[i].name.c(),int(type_ahead.n),type_ahead.c(),int(type_ahead.n),TRUE)==CSTR_EQUAL){select(int(i));reveal();redraw();return;}}
static WNDPROC edit_proc=nullptr;
static LRESULT CALLBACK edit_keys(HWND h,UINT m,WPARAM w,LPARAM l){
 if(m==WM_KEYDOWN&&(w==VK_RETURN||w==VK_ESCAPE)){if(h==address){if(w==VK_RETURN)go_address();else{SetWindowTextW(address,path.c());SetFocus(window);}}else if(w==VK_RETURN)named();else close_dlg();return 0;}
 if(m==WM_CHAR&&(w==L'\r'||w==27||w==L'\t'))return 0;
 if(m==WM_KEYDOWN&&w=='A'&&GetKeyState(VK_CONTROL)<0){SendMessageW(h,EM_SETSEL,0,-1);return 0;}
 if(m==WM_CHAR&&w==1)return 0;
 return CallWindowProcW(edit_proc,h,m,w,l);}
static void fonts(){
 if(font)DeleteObject(font);if(bold)DeleteObject(bold);
 const auto make=[](int weight){return CreateFontW(-S(17),0,0,0,weight,0,0,0,DEFAULT_CHARSET,OUT_DEFAULT_PRECIS,CLIP_DEFAULT_PRECIS,CLEARTYPE_QUALITY,FIXED_PITCH|FF_MODERN,L"Consolas");};font=make(FW_NORMAL);bold=make(FW_BOLD);
 const HDC d=GetDC(window);const HGDIOBJ o=SelectObject(d,font);SIZE z;if(GetTextExtentPoint32W(d,L"0000000000",10,&z))cw=(z.cx+9)/10;SelectObject(d,o);ReleaseDC(window,d);
 SendMessageW(address,WM_SETFONT,WPARAM(font),TRUE);SendMessageW(entry,WM_SETFONT,WPARAM(font),TRUE);}
static LRESULT CALLBACK window_proc(HWND h,UINT m,WPARAM w,LPARAM l){
 switch(m){
  case WM_SIZE:if(w!=SIZE_MINIMIZED&&LOWORD(l)&&HIWORD(l)){win_w=LOWORD(l);win_h=HIWORD(l);clamp();place_children();redraw();}return 0;
  case WM_GETMINMAXINFO:reinterpret_cast<MINMAXINFO*>(l)->ptMinTrackSize={S(735),S(420)};return 0;
  case WM_ERASEBKGND:return 1;
  case WM_PAINT:{PAINTSTRUCT ps;const HDC real=BeginPaint(h,&ps);const HDC d=CreateCompatibleDC(real);const HBITMAP b=CreateCompatibleBitmap(real,win_w,win_h);const HGDIOBJ o=SelectObject(d,b);const HGDIOBJ of=GetCurrentObject(d,OBJ_FONT);dc=d;paint_all();dc=nullptr;BitBlt(real,0,0,win_w,win_h,d,0,0,SRCCOPY);SelectObject(d,of);SelectObject(d,o);DeleteObject(b);DeleteDC(d);EndPaint(h,&ps);return 0;}
  case WM_CTLCOLOREDIT:SetTextColor(HDC(w),C(0xffffff));SetBkColor(HDC(w),C(HWND(l)==address?0x304657:0x15232d));{static HBRUSH a=CreateSolidBrush(C(0x304657));return LRESULT(HWND(l)==address?a:dark);}
  case WM_MOUSEMOVE:{const int x=GET_X_LPARAM(l),y=GET_Y_LPARAM(l);if(bar_drag==1){tree_top=scroll_to(y,int(tree.n));redraw();}else if(bar_drag==2){top=scroll_to(y,int(items.n));redraw();}
   const int id=button_at(x,y);if(id!=hover_button){hover_button=id;redraw();TRACKMOUSEEVENT t={sizeof t,TME_LEAVE,h,0};TrackMouseEvent(&t);}return 0;}
  case WM_MOUSELEAVE:hover_button=-1;redraw();return 0;
  case WM_LBUTTONDOWN:down(GET_X_LPARAM(l),GET_Y_LPARAM(l),false);return 0;
  case WM_LBUTTONDBLCLK:down(GET_X_LPARAM(l),GET_Y_LPARAM(l),true);return 0;
  case WM_LBUTTONUP:{ReleaseCapture();bar_drag=0;const int p=pressed;pressed=-1;if(p>=0&&button_at(GET_X_LPARAM(l),GET_Y_LPARAM(l))==p)press(p);redraw();return 0;}
  case WM_RBUTTONUP:SetFocus(h);menu(GET_X_LPARAM(l),GET_Y_LPARAM(l));return 0;
  case WM_XBUTTONUP:if(dlg==D_NONE)history(GET_XBUTTON_WPARAM(w)==XBUTTON1?-1:1);return TRUE;
  case WM_MOUSEWHEEL:{if(dlg!=D_NONE)return 0;POINT p={GET_X_LPARAM(l),GET_Y_LPARAM(l)};ScreenToClient(h,&p);wheel_left+=GET_WHEEL_DELTA_WPARAM(w);const int t=wheel_left/WHEEL_DELTA;wheel_left-=t*WHEEL_DELTA;(p.x<S(SIDEBAR)?tree_top:top)-=3*t;clamp();redraw();return 0;}
  case WM_KEYDOWN:key(unsigned(w));return 0;
  case WM_SYSKEYDOWN:if(w==VK_LEFT||w==VK_RIGHT||w==VK_UP||w==VK_RETURN){key(unsigned(w));return 0;}break;
  case WM_CHAR:letter(wchar_t(w));return 0;
  case WM_TIMER:if(w==1&&dlg==D_WORK){const RECT r=dlg_rect();InvalidateRect(h,&r,FALSE);}else if(w==2){KillTimer(h,2);if(loading){shown_at=1;redraw();}}return 0;
  case WM_LISTED:shown_at=0;listed(reinterpret_cast<Listing*>(l));return 0;
  case WM_WORKED:worked();return 0;
  case WM_CLIPBOARDUPDATE:clip_look();redraw();return 0;
  case WM_DEVICECHANGE:if(GetLogicalDrives()!=drive_mask){build_tree();redraw();}return TRUE;                // a thumb drive came or went
  case WM_DROPFILES:{const HDROP d=HDROP(w);Vec<Ws> f;const UINT n=DragQueryFileW(d,0xffffffff,nullptr,0);for(UINT i=0;i<n;++i){const UINT k=DragQueryFileW(d,i,nullptr,0);wchar_t* t=static_cast<wchar_t*>(malloc((k+1)*sizeof(wchar_t)));if(!t)no_memory();DragQueryFileW(d,i,t,k+1);f.more()=t;free(t);}DragFinish(d);if(dlg==D_NONE)bring(f,path,false,false);return 0;}
  case WM_CLOSE:
   if(work&&work->kind==BURN){MessageBoxW(h,L"A disc is being burned. Closing now would spoil it.\n\nWait until it is done.",L"Moki Navigator",MB_OK|MB_ICONWARNING);return 0;}
   if(work){if(closing)return 0;if(MessageBoxW(h,L"Moki Navigator is still working.\n\nStop it and close?",L"Moki Navigator",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return 0;if(work){closing=true;press(B_CANCEL);return 0;}}
   DestroyWindow(h);return 0;
  case WM_QUERYENDSESSION:return !(work&&work->kind==BURN);                    // Windows asks before it shuts down
  case WM_DESTROY:disc_close();PostQuitMessage(0);return 0;
  default:break;}
 return DefWindowProcW(h,m,w,l);}
int WINAPI WinMain(HINSTANCE me,HINSTANCE,LPSTR,int show){
 {int n=0;wchar_t** a=CommandLineToArgvW(GetCommandLineW(),&n);if(a){if(n==4&&!wcscmp(a[1],L"/opendisc"))return int(disc_helper(a[2][0],wcstoul(a[3],nullptr,10)));LocalFree(a);}}
 SetErrorMode(SEM_FAILCRITICALERRORS);SetProcessDPIAware();CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED|COINIT_DISABLE_OLE1DDE);
 {const HDC d=GetDC(nullptr);dpi=GetDeviceCaps(d,LOGPIXELSX);ReleaseDC(nullptr,d);}dark=CreateSolidBrush(C(0x15232d));
 WNDCLASSEXW c;memset(&c,0,sizeof c);c.cbSize=sizeof c;c.style=CS_DBLCLKS;c.lpfnWndProc=window_proc;c.hInstance=me;c.hCursor=LoadCursorW(nullptr,IDC_ARROW);c.lpszClassName=L"MokiNavigator";
 c.hIcon=static_cast<HICON>(LoadImageW(me,MAKEINTRESOURCEW(1),IMAGE_ICON,GetSystemMetrics(SM_CXICON),GetSystemMetrics(SM_CYICON),0));c.hIconSm=static_cast<HICON>(LoadImageW(me,MAKEINTRESOURCEW(1),IMAGE_ICON,GetSystemMetrics(SM_CXSMICON),GetSystemMetrics(SM_CYSMICON),0));RegisterClassExW(&c);
 RECT area;SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);int w=S(1000),h=S(660);if(w>area.right-area.left)w=area.right-area.left;if(h>area.bottom-area.top)h=area.bottom-area.top;
 window=CreateWindowExW(WS_EX_ACCEPTFILES,L"MokiNavigator",L"Moki Navigator",WS_OVERLAPPEDWINDOW|WS_CLIPCHILDREN,area.left+(area.right-area.left-w)/2,area.top+(area.bottom-area.top-h)/2,w,h,nullptr,nullptr,me,nullptr);
 if(!window){MessageBoxW(nullptr,L"Moki Navigator could not open its window.",L"Moki Navigator",MB_ICONERROR);return 1;}
 address=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|WS_VISIBLE|ES_AUTOHSCROLL,0,0,10,10,window,nullptr,me,nullptr);entry=CreateWindowExW(0,L"EDIT",L"",WS_CHILD|ES_AUTOHSCROLL,0,0,10,10,window,nullptr,me,nullptr);
 SendMessageW(address,EM_SETLIMITTEXT,4000,0);SendMessageW(entry,EM_SETLIMITTEXT,250,0);
 edit_proc=reinterpret_cast<WNDPROC>(SetWindowLongPtrW(address,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(edit_keys)));SetWindowLongPtrW(entry,GWLP_WNDPROC,reinterpret_cast<LONG_PTR>(edit_keys));
 fonts();place_children();build_tree();AddClipboardFormatListener(window);clip_look();
 path=home();{int n=0;wchar_t** a=CommandLineToArgvW(GetCommandLineW(),&n);if(a){if(n>1&&is_dir(Ws(a[1])))path=a[1];LocalFree(a);}}
 {const Ws p(path);navigate(p);}
 ShowWindow(window,show);UpdateWindow(window);SetFocus(window);
 MSG m;while(GetMessageW(&m,nullptr,0,0)>0){TranslateMessage(&m);DispatchMessageW(&m);}
 CoUninitialize();return int(m.wParam);}
