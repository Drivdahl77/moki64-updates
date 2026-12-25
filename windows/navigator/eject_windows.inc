// Ejecting a thumb drive (1.2). "It can be pulled out now" is said only after Windows has let go of it: either the whole device was ejected (what the
// Safely Remove icon does), or, for one card in a reader, the volume was locked, dismounted and ejected. Included by navigator.cpp before the worker.
static wchar_t eject_letter=0;static bool eject_force=false;static DWORD stick_mask=0;                       // stick_mask: drives that can be ejected and have something in them
static void volume_name(wchar_t c,wchar_t (&n)[7]){const wchar_t t[7]={L'\\',L'\\',L'.',L'\\',c,L':',0};memcpy(n,t,sizeof t);}
static bool on_usb(wchar_t c){                                              // a USB hard disk calls itself fixed. Asks the driver only: a sleeping disk stays asleep
 wchar_t n[7];volume_name(c,n);const HANDLE h=CreateFileW(n,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);if(h==INVALID_HANDLE_VALUE)return false;
 STORAGE_PROPERTY_QUERY q;memset(&q,0,sizeof q);q.PropertyId=StorageDeviceProperty;q.QueryType=PropertyStandardQuery;alignas(8) uint8_t b[1024];memset(b,0,sizeof b);DWORD got=0;
 const bool ok=DeviceIoControl(h,IOCTL_STORAGE_QUERY_PROPERTY,&q,sizeof q,b,sizeof b,&got,nullptr);CloseHandle(h);const auto* d=reinterpret_cast<const STORAGE_DEVICE_DESCRIPTOR*>(b);
 return ok&&got>=offsetof(STORAGE_DEVICE_DESCRIPTOR,RawPropertiesLength)&&d->BusType==BusTypeUsb;}
static bool can_eject(wchar_t c,UINT kind){
 wchar_t w[MAX_PATH];if(c<L'C'||!GetWindowsDirectoryW(w,MAX_PATH)||(w[0]|32)==(c|32))return false;return kind==DRIVE_REMOVABLE||kind==DRIVE_CDROM||(kind==DRIVE_FIXED&&on_usb(c));}
static bool disk_number(const wchar_t* dev,STORAGE_DEVICE_NUMBER& n){
 const HANDLE h=CreateFileW(dev,0,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);if(h==INVALID_HANDLE_VALUE)return false;
 DWORD got=0;const bool ok=DeviceIoControl(h,IOCTL_STORAGE_GET_DEVICE_NUMBER,nullptr,0,&n,sizeof n,&got,nullptr);CloseHandle(h);return ok;}
// The device to eject for a drive letter: what the disk hangs on (the thumb drive itself). `alone`: no other disk hangs on it, as in a card reader.
static bool stick_device(wchar_t c,DEVINST& parent,bool& alone){
 static const GUID disks={0x53f56307,0xb6bf,0x11d0,{0x94,0xf2,0x00,0xa0,0xc9,0x1e,0xfb,0x8b}};static const DEVPROPKEY instance={{0x78c34fc8,0x104a,0x4aca,{0x9e,0xa4,0x52,0x4d,0x52,0x99,0x6e,0x57}},256};
 wchar_t v[7];volume_name(c,v);STORAGE_DEVICE_NUMBER want,n;if(!disk_number(v,want))return false;
 ULONG len=0;if(CM_Get_Device_Interface_List_SizeW(&len,const_cast<GUID*>(&disks),nullptr,CM_GET_DEVICE_INTERFACE_LIST_PRESENT)!=CR_SUCCESS||len<2)return false;
 len+=512;wchar_t* list=static_cast<wchar_t*>(calloc(len,sizeof(wchar_t)));if(!list)return false;bool found=false;
 if(CM_Get_Device_Interface_ListW(const_cast<GUID*>(&disks),nullptr,list,len,CM_GET_DEVICE_INTERFACE_LIST_PRESENT)==CR_SUCCESS)
  for(const wchar_t* p=list;*p&&!found;p+=wcslen(p)+1){
   if(!disk_number(p,n)||n.DeviceNumber!=want.DeviceNumber||n.DeviceType!=want.DeviceType)continue;
   wchar_t id[MAX_DEVICE_ID_LEN+1]={0};ULONG size=sizeof id-sizeof(wchar_t);DEVPROPTYPE type=0;DEVINST disk=0,x=0;
   if(CM_Get_Device_Interface_PropertyW(p,&instance,&type,reinterpret_cast<PBYTE>(id),&size,0)!=CR_SUCCESS||CM_Locate_DevNodeW(&disk,id,CM_LOCATE_DEVNODE_NORMAL)!=CR_SUCCESS||CM_Get_Parent(&parent,disk,0)!=CR_SUCCESS)break;
   found=true;alone=CM_Get_Child(&x,parent,0)==CR_SUCCESS&&x==disk&&CM_Get_Sibling(&x,disk,0)!=CR_SUCCESS;}
 free(list);return found;}
static bool removable(DEVINST d){ULONG caps=0,size=sizeof caps;return CM_Get_DevNode_Registry_PropertyW(d,CM_DRP_CAPABILITIES,nullptr,&caps,&size,0)==CR_SUCCESS&&(caps&(CM_DEVCAP_REMOVABLE|CM_DEVCAP_EJECTSUPPORTED));}
// Only this volume. Locking it succeeds only when nobody has a file open on it.
static bool eject_volume(wchar_t c,unsigned tries,DWORD& error){
 wchar_t n[7];volume_name(c,n);error=0;const HANDLE h=CreateFileW(n,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);if(h==INVALID_HANDLE_VALUE){error=GetLastError();return false;}
 DWORD got=0;bool ok=false;FlushFileBuffers(h);
 for(unsigned i=0;i<tries&&!ok;++i){if(i)Sleep(500);ok=DeviceIoControl(h,FSCTL_LOCK_VOLUME,nullptr,0,nullptr,0,&got,nullptr);}
 if(!ok)error=GetLastError();else if(!DeviceIoControl(h,FSCTL_DISMOUNT_VOLUME,nullptr,0,nullptr,0,&got,nullptr)){error=GetLastError();ok=false;}
 if(ok){PREVENT_MEDIA_REMOVAL p;p.PreventMediaRemoval=FALSE;DeviceIoControl(h,IOCTL_STORAGE_MEDIA_REMOVAL,&p,sizeof p,nullptr,0,&got,nullptr);DeviceIoControl(h,IOCTL_STORAGE_EJECT_MEDIA,nullptr,0,nullptr,0,&got,nullptr);}      // a slot for cards may not know how: it is safe all the same
 CloseHandle(h);return ok;}
// ---- who has it open? (1.2.1) Every open file of every program that Windows lets this one look into, and every program that was itself started from there.
// Asking for the name of some handles (pipes) can wait for ever: that is done in a thread of its own, and one that hangs is left behind.
struct OpenHandle{void* object;ULONG_PTR pid,handle;ULONG access;USHORT trace,type;ULONG attributes,unused;};struct OpenHandles{ULONG_PTR n,unused;OpenHandle h[1];};
struct Holder{Ws program,file;};
struct Scan{OpenHandles* all;USHORT type;wchar_t dev[128];volatile LONG at,left;volatile LONG owner;CRITICAL_SECTION lock;Vec<Holder> found;};
static Ws program_name(DWORD pid,Ws* path_=nullptr){                         // "VLC media player", or VLC.EXE when the file does not say
 const HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!p)return Ws();wchar_t f[1024];DWORD n=1024;const bool ok=QueryFullProcessImageNameW(p,0,f,&n);CloseHandle(p);if(!ok)return Ws();
 if(path_)*path_=f;Ws name(leaf(f));if(same(name.c(),L"explorer.exe"))return L"Windows File Explorer";
 DWORD z=0;const DWORD size=GetFileVersionInfoSizeW(f,&z);
 if(size)if(void* v=calloc(1,size)){struct Lang{WORD l,c;}*l=nullptr;UINT k=0;
  if(GetFileVersionInfoW(f,0,size,v)&&VerQueryValueW(v,L"\\VarFileInfo\\Translation",reinterpret_cast<void**>(&l),&k)&&k>=sizeof *l){
   wchar_t q[64];wsprintfW(q,L"\\StringFileInfo\\%04x%04x\\FileDescription",l->l,l->c);wchar_t* t=nullptr;if(VerQueryValueW(v,q,reinterpret_cast<void**>(&t),&k)&&k>1&&t[0]&&wcslen(t)<60)name=t;}
  free(v);}
 return name;}
static void scan_add(Scan& s,const Ws& program,const wchar_t* file){EnterCriticalSection(&s.lock);bool twice=false;for(auto& f:s.found)twice|=same(f.program.c(),program.c());if(!twice&&s.found.n<3){Holder& h=s.found.more();h.program=program;h.file=file;}LeaveCriticalSection(&s.lock);}
static DWORD WINAPI scan_thread(void* a){
 Scan& s=*static_cast<Scan*>(a);const LONG me=s.owner;const size_t len=wcslen(s.dev);wchar_t* name=static_cast<wchar_t*>(malloc(4096*sizeof(wchar_t)));if(!name)return 0;
 HANDLE p=nullptr;ULONG_PTR pid=0;
 for(;;){
  const ULONG_PTR i=ULONG_PTR(InterlockedIncrement(&s.at)-1);if(s.owner!=me||i>=s.all->n)break;const OpenHandle& h=s.all->h[i];if(h.type!=s.type)continue;
  if(h.pid!=pid){if(p)CloseHandle(p);pid=h.pid;p=OpenProcess(PROCESS_DUP_HANDLE,FALSE,DWORD(pid));}
  HANDLE mine=nullptr;if(!p||!DuplicateHandle(p,reinterpret_cast<HANDLE>(h.handle),GetCurrentProcess(),&mine,0,FALSE,0))continue;
  if(GetFileType(mine)==FILE_TYPE_DISK){const DWORD n=GetFinalPathNameByHandleW(mine,name,4096,VOLUME_NAME_NT);
   if(s.owner==me&&n&&n<4096&&n>=len&&CompareStringOrdinal(name,int(len),s.dev,int(len),TRUE)==CSTR_EQUAL&&(name[len]==L'\\'||!name[len])){Ws who(program_name(DWORD(pid)));if(!who.empty())scan_add(s,who,name[len]&&name[len+1]?name+len+1:L"");}}
  CloseHandle(mine);}
 if(p)CloseHandle(p);free(name);if(s.owner==me)InterlockedExchange(&s.left,0);return 0;}
static void who_has(wchar_t c,Vec<Holder>& to){
 typedef LONG(WINAPI*Query)(ULONG,void*,ULONG,ULONG*);const Query query=reinterpret_cast<Query>(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"NtQuerySystemInformation")));if(!query)return;
 Scan* s=static_cast<Scan*>(calloc(1,sizeof(Scan)));if(!s)return;InitializeCriticalSection(&s->lock);const wchar_t colon[3]={c,L':',0};
 if(!QueryDosDeviceW(colon,s->dev,128)){free(s);return;}
 wchar_t me[MAX_PATH*2];GetModuleFileNameW(nullptr,me,MAX_PATH*2);const HANDLE own=CreateFileW(me,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,0,nullptr);       // to learn which kind of handle is a file
 LONG r=-1;for(ULONG size=4u<<20;size<=(256u<<20);size*=2){s->all=static_cast<OpenHandles*>(malloc(size));if(!s->all)break;ULONG got=0;r=query(64,s->all,size,&got);if(r>=0)break;free(s->all);s->all=nullptr;if(r!=LONG(0xC0000004))break;}
 bool type=false;if(r>=0)for(ULONG_PTR i=0;i<s->all->n&&!type;++i)if(s->all->h[i].pid==GetCurrentProcessId()&&s->all->h[i].handle==reinterpret_cast<ULONG_PTR>(own)){s->type=s->all->h[i].type;type=true;}
 if(own!=INVALID_HANDLE_VALUE)CloseHandle(own);
 bool hung=false;
 if(type){
  // programs started from there: also those that do not let anybody look at their files
  ULONG_PTR last=0;for(ULONG_PTR i=0;i<s->all->n;++i){const ULONG_PTR pid=s->all->h[i].pid;if(pid==last)continue;last=pid;Ws f;const Ws n(program_name(DWORD(pid),&f));if(f.n>2&&f.p[1]==L':'&&(f.p[0]&~32)==(c&~32))scan_add(*s,n,f.c()+3);}
  s->left=1;const auto go=[&]{const HANDLE t=CreateThread(nullptr,0,scan_thread,s,0,nullptr);if(t)CloseHandle(t);return t!=nullptr;};bool on=go();LONG seen=-1;unsigned still=0,lost=0;const uint64_t t0=GetTickCount64();
  while(on&&s->left&&GetTickCount64()-t0<8000){Sleep(20);const LONG at=s->at;if(at!=seen){seen=at;still=0;}else if(++still>=20){hung=true;still=0;if(++lost>12)break;InterlockedIncrement(&s->owner);Sleep(1);on=go();}}
  if(s->left)hung=true;InterlockedIncrement(&s->owner);}
 EnterCriticalSection(&s->lock);for(auto& f:s->found){Holder& h=to.more();h.program=f.program;h.file=f.file;}LeaveCriticalSection(&s->lock);
 if(!hung){free(s->all);DeleteCriticalSection(&s->lock);s->found.clear();free(s);}}                       // a thread that hangs may still look at it: then it stays
// "Eject anyway", the same as Continue in Windows' own question: what is written goes to the drive first, then the volume is closed under whoever still has
// files open on it. They can write nothing more. The lock and the eject come right after, so that nobody opens it again.
static bool eject_anyway(wchar_t c,DWORD& error){
 wchar_t n[7];volume_name(c,n);error=0;const HANDLE h=CreateFileW(n,GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);if(h==INVALID_HANDLE_VALUE){error=GetLastError();return false;}
 DWORD got=0;bool ok=false;
 if(!FlushFileBuffers(h)){error=GetLastError();CloseHandle(h);return false;}
 for(unsigned i=0;i<10&&!ok;++i){if(i)Sleep(200);
  if(!DeviceIoControl(h,FSCTL_DISMOUNT_VOLUME,nullptr,0,nullptr,0,&got,nullptr)){error=GetLastError();continue;}
  ok=DeviceIoControl(h,FSCTL_LOCK_VOLUME,nullptr,0,nullptr,0,&got,nullptr);if(!ok)error=GetLastError();}
 if(ok){PREVENT_MEDIA_REMOVAL p;p.PreventMediaRemoval=FALSE;DeviceIoControl(h,IOCTL_STORAGE_MEDIA_REMOVAL,&p,sizeof p,nullptr,0,&got,nullptr);DeviceIoControl(h,IOCTL_STORAGE_EJECT_MEDIA,nullptr,0,nullptr,0,&got,nullptr);}
 CloseHandle(h);return ok;}
static void eject_run(Work& w){
 const wchar_t c=eject_letter,root[4]={c,L':',L'\\',0},colon[3]={c,L':',0};const UINT kind=GetDriveTypeW(root);w.show(colon);
 if(kind==DRIVE_CDROM){
  wchar_t n[7];volume_name(c,n);DWORD got=0;const HANDLE h=CreateFileW(n,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
  if(h==INVALID_HANDLE_VALUE||!DeviceIoControl(h,IOCTL_STORAGE_EJECT_MEDIA,nullptr,0,nullptr,0,&got,nullptr))w.problem(L"The drawer did not open. Another program may be using the disc.",L"");
  if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);return;}
 DEVINST d=0;bool alone=false,done=false;DWORD error=0;CONFIGRET said=0;PNP_VETO_TYPE veto=PNP_VetoTypeUnknown;wchar_t who[MAX_PATH]={0};const bool known=stick_device(c,d,alone);
 if(eject_force){
  done=eject_anyway(c,error);
  if(done&&known&&(kind==DRIVE_FIXED||(alone&&removable(d)))){PNP_VETO_TYPE v=PNP_VetoTypeUnknown;CM_Request_Device_EjectW(d,&v,who,MAX_PATH,0);}        // and off with it, if Windows wants to: it is safe already
  if(!done){w.problem(Ws(L"It could not be ejected this way either. Shut the computer down and pull ").add(colon).add(L" out when it is off.\n(For Claude: F-").num(known).add(L"-").num(alone).add(L"-").num(error).add(L")"),L"");return;}}
 if(!done&&known&&(kind==DRIVE_FIXED||(alone&&removable(d))))                       // a disk of several drives, never one of them alone; a stick as a whole
  for(unsigned i=0;i<8&&!done&&!w.cancel;++i){
   if(i)Sleep(500);veto=PNP_VetoTypeUnknown;who[0]=0;said=CM_Request_Device_EjectW(d,&veto,who,MAX_PATH,0);done=said==CR_SUCCESS&&veto==PNP_VetoTypeUnknown;}
 if(!done&&!w.cancel&&kind==DRIVE_REMOVABLE)done=eject_volume(c,known&&alone?2:8,error);
 if(done)w.result=Ws(L"Everything is written. You can pull ").add(colon).add(L" out now.");
 else if(w.cancel)return;
 else if(!(GetLogicalDrives()>>((c|32)-L'a')&1))w.problem(L"The drive is not there any more.",L"");
 else{
  Vec<Holder> f;who_has(c,f);Ws t(L"Do not pull ");t.add(colon).add(L" out yet.");
  if(f.n){t.add(f.n==1?L" This program has something open on it:":L" These programs have something open on it:");for(auto& h:f){t.add(L"\n  ").add(h.program);if(!h.file.empty())t.add(L" (").add(leaf(h.file.c())).add(L")");}t.add(f.n==1?L"\nClose it and try again.":L"\nClose them and try again.");}
  else t.add(L" Windows does not want to let go of it. Most likely the virus scanner or the search index is still looking at it.");
  t.add(L"\nEject anyway finishes the writing and closes what is open. That is fine if nothing is being copied to it and you have no unsaved work on it.");
  if(!f.n)t.add(L"\n(For Claude: ").num(known).add(L"-").num(alone).add(L"-").num(said).add(L"-").num(unsigned(veto)).add(L"-").num(error).add(L" ").add(who).add(L")");
  w.problem(t,L"");}}
