// Ejecting a thumb drive (1.2). "It can be pulled out now" is said only after Windows has let go of it: either the whole device was ejected (what the
// Safely Remove icon does), or, for one card in a reader, the volume was locked, dismounted and ejected. Included by navigator.cpp before the worker.
static wchar_t eject_letter=0;static DWORD stick_mask=0;                       // stick_mask: drives that can be ejected and have something in them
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
static void eject_run(Work& w){
 const wchar_t c=eject_letter,root[4]={c,L':',L'\\',0},colon[3]={c,L':',0};const UINT kind=GetDriveTypeW(root);w.show(colon);
 if(kind==DRIVE_CDROM){
  wchar_t n[7];volume_name(c,n);DWORD got=0;const HANDLE h=CreateFileW(n,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,nullptr,OPEN_EXISTING,0,nullptr);
  if(h==INVALID_HANDLE_VALUE||!DeviceIoControl(h,IOCTL_STORAGE_EJECT_MEDIA,nullptr,0,nullptr,0,&got,nullptr))w.problem(L"The drawer did not open. Another program may be using the disc.",L"");
  if(h!=INVALID_HANDLE_VALUE)CloseHandle(h);return;}
 DEVINST d=0;bool alone=false,done=false;DWORD error=0;const bool known=stick_device(c,d,alone);
 if(known&&(kind==DRIVE_FIXED||(alone&&removable(d))))                       // a disk of several drives, never one of them alone; a stick as a whole
  for(unsigned i=0;i<8&&!done&&!w.cancel;++i){
   if(i)Sleep(500);PNP_VETO_TYPE veto=PNP_VetoTypeUnknown;wchar_t who[MAX_PATH]={0};done=CM_Request_Device_EjectW(d,&veto,who,MAX_PATH,0)==CR_SUCCESS&&veto==PNP_VetoTypeUnknown;}
 if(!done&&!w.cancel&&kind==DRIVE_REMOVABLE)done=eject_volume(c,known&&alone?2:8,error);
 if(done)w.result=Ws(L"Everything is written. You can pull ").add(colon).add(L" out now.");
 else if(w.cancel)return;
 else if(!(GetLogicalDrives()>>((c|32)-L'a')&1))w.problem(L"The drive is not there any more.",L"");
 else w.problem(Ws(L"Do not pull ").add(colon).add(L" out yet: something on it is still in use.\nClose the songs, documents and windows that have it open, wait a moment, and try Eject again."),L"");}
