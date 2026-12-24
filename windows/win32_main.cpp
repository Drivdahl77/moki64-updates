// Moki Studio for Windows (0.31.0): the window, the sound devices and the clock.
//
// Everything else is the same Moki Studio as in MOKI 64 (apps/studio), around which windows/host.inc
// builds a small desktop. This file is the only one with Windows calls in it; the two meet through
// the host_* functions (host.inc) and the os_* functions (here).
//
// Built on Linux by build-windows.sh with mingw-w64:
//   x86_64-w64-mingw32-g++ -std=c++20 -O2 -static -mwindows -Iinclude windows/host.cpp windows/win32_main.cpp
//       -o MokiStudio.exe -lwinmm -lgdi32 -lshell32
#define _WIN32_WINNT 0x0601                       // Windows 7 and up (GetTickCount64)
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <shlobj.h>
#include <objbase.h>                                   // CoInitializeEx, for Media Foundation
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <stdint.h>
#include <string>
#include <vector>
#include <utility>
#include <deque>
#include <cstring>
#include <cstdlib>

// ---- from host.inc --------------------------------------------------------------------------------------------
bool host_start(int w,int h);
void host_resize(int w,int h);
bool host_paint();
void host_tick();
void host_sound();
void host_mouse_move(int x,int y,bool held);
void host_mouse_down(int x,int y,bool ctrl,bool shift);
void host_mouse_up(int x,int y);
void host_wheel(int ticks);
void host_right_click(int x,int y);
bool host_key_down(unsigned vk,bool ctrl,bool shift);
void host_char(unsigned ch,bool shift);
bool host_unsaved();
void host_stop();
const uint32_t* host_pixels();
int host_width();
int host_height();
bool host_needs_paint();
void host_say(const char* text,bool bad);
void host_set_show(void (*fn)());
const uint8_t* host_icon(int size);
constexpr unsigned host_block=480;               // as in host.inc: 10 ms

static HWND window=nullptr;
static std::string pending_title="MokiStudio-10";

// ---- the clock, the folders, memory -----------------------------------------------------------------------------
uint64_t os_ms(){return GetTickCount64();}
std::string os_documents(){
 char path[MAX_PATH]={0};
 if(SUCCEEDED(SHGetFolderPathA(nullptr,CSIDL_PERSONAL,nullptr,0,path))&&path[0])return path;
 const char* home=std::getenv("USERPROFILE");
 return std::string(home?home:"C:\\")+"\\Documents";
}
uint64_t os_free_memory(){
 MEMORYSTATUSEX m;std::memset(&m,0,sizeof m);m.dwLength=sizeof m;
 if(!GlobalMemoryStatusEx(&m))return uint64_t(512)<<20;
 const uint64_t keep=uint64_t(512)<<20;                    // leave Windows some room
 uint64_t free=m.ullAvailPhys>keep?m.ullAvailPhys-keep:0;
 if(free>(uint64_t(8)<<30))free=uint64_t(8)<<30;
 return free;
}
// ---- 0.33.0: drives, and MP3 and friends through Windows' own decoders ---------------------------------------------
std::vector<std::pair<char,std::string>> os_drives(){
 std::vector<std::pair<char,std::string>> out;
 const DWORD mask=GetLogicalDrives();
 for(int i=2;i<26;++i){                                     // C: on (A: is an old floppy: asking it can be slow)
  if(!(mask&(1u<<i)))continue;
  char root[4]={char('A'+i),':','\\',0};
  const UINT type=GetDriveTypeA(root);
  if(type==DRIVE_NO_ROOT_DIR||type==DRIVE_UNKNOWN)continue;
  char name[MAX_PATH+1]={0};
  const UINT old=SetErrorMode(SEM_FAILCRITICALERRORS);      // an empty card reader: no "insert a disk" box
  const BOOL ok=GetVolumeInformationA(root,name,sizeof name,nullptr,nullptr,nullptr,nullptr,0);
  SetErrorMode(old);
  if(!ok&&(type==DRIVE_REMOVABLE||type==DRIVE_CDROM))continue;  // nothing in it
  std::string label=type==DRIVE_REMOVABLE?"USB Drive":type==DRIVE_CDROM?"DVD":type==DRIVE_REMOTE?"Network":"Local Disk";
  if(ok&&name[0])label=std::string(name)+(type==DRIVE_REMOVABLE?" (USB)":"");
  out.push_back({char('A'+i),label});
 }
 return out;
}
template<class T> static void release(T*& p){if(p){p->Release();p=nullptr;}}
bool os_decode(const char* path,std::vector<uint8_t>& wav,std::string& why){
 static bool started=false;
 if(!started){
  const HRESULT c=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED);(void)c;
  if(FAILED(MFStartup(MF_VERSION,MFSTARTUP_LITE))){why="Windows Media Foundation is not available (on Windows N, install the Media Feature Pack)";return false;}
  started=true;
 }
 wchar_t wide[MAX_PATH*2];
 if(!MultiByteToWideChar(CP_ACP,0,path,-1,wide,MAX_PATH*2)){why="the name is too long";return false;}
 IMFSourceReader* reader=nullptr;IMFMediaType* want=nullptr;IMFMediaType* got=nullptr;
 if(FAILED(MFCreateSourceReaderFromURL(wide,nullptr,&reader))){why="it is not a song Windows knows";return false;}
 reader->SetStreamSelection(DWORD(MF_SOURCE_READER_ALL_STREAMS),FALSE);
 reader->SetStreamSelection(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM),TRUE);
 bool ok=SUCCEEDED(MFCreateMediaType(&want))
  &&SUCCEEDED(want->SetGUID(MF_MT_MAJOR_TYPE,MFMediaType_Audio))
  &&SUCCEEDED(want->SetGUID(MF_MT_SUBTYPE,MFAudioFormat_PCM))
  &&SUCCEEDED(want->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE,16))
  &&SUCCEEDED(reader->SetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM),nullptr,want))
  &&SUCCEEDED(reader->GetCurrentMediaType(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM),&got));
 UINT32 channels=0,rate=0;
 if(ok){got->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS,&channels);got->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND,&rate);}
 release(want);release(got);
 if(!ok||!channels||!rate){release(reader);why="it has no sound Windows can decode";return false;}
 wav.assign(44,0);
 for(;;){
  DWORD flags=0;IMFSample* sample=nullptr;
  if(FAILED(reader->ReadSample(DWORD(MF_SOURCE_READER_FIRST_AUDIO_STREAM),0,nullptr,&flags,nullptr,&sample))){release(sample);break;}
  if(sample){
   IMFMediaBuffer* buf=nullptr;
   if(SUCCEEDED(sample->ConvertToContiguousBuffer(&buf))){
    BYTE* p=nullptr;DWORD n=0;
    if(SUCCEEDED(buf->Lock(&p,nullptr,&n))){wav.insert(wav.end(),p,p+n);buf->Unlock();}
    release(buf);
   }
   release(sample);
  }
  if(flags&MF_SOURCE_READERF_ENDOFSTREAM)break;
  if(wav.size()>(size_t(1)<<31)){break;}                      // 2 GB is far more than 10 minutes
 }
 release(reader);
 const uint32_t data=uint32_t(wav.size()-44);
 auto put32=[&](size_t at,uint32_t v){for(int i=0;i<4;++i)wav[at+i]=uint8_t(v>>(8*i));};
 auto put16=[&](size_t at,uint16_t v){wav[at]=uint8_t(v);wav[at+1]=uint8_t(v>>8);};
 std::memcpy(&wav[0],"RIFF",4);put32(4,36+data);std::memcpy(&wav[8],"WAVEfmt ",8);put32(16,16);put16(20,1);
 put16(22,uint16_t(channels));put32(24,rate);put32(28,rate*channels*2);put16(32,uint16_t(channels*2));put16(34,16);
 std::memcpy(&wav[36],"data",4);put32(40,data);
 if(!data){why="it has no sound in it";return false;}
 return true;
}
void os_title(const char* text){pending_title=text;if(window)SetWindowTextA(window,text);}
void os_log(const char* text){OutputDebugStringA(text);}

// ---- sound out: 10 blocks of 10 ms queued with Windows (waveOut, the default device) ---------------------------------
constexpr unsigned out_blocks=10;
static HWAVEOUT wave_out=nullptr;
static WAVEHDR out_hdr[out_blocks];
static int16_t out_buf[out_blocks][host_block*2];
static unsigned out_next=0;
static WAVEFORMATEX format48(){
 WAVEFORMATEX f;std::memset(&f,0,sizeof f);
 f.wFormatTag=WAVE_FORMAT_PCM;f.nChannels=2;f.nSamplesPerSec=48000;f.wBitsPerSample=16;
 f.nBlockAlign=4;f.nAvgBytesPerSec=48000*4;f.cbSize=0;
 return f;
}
bool os_audio_present(char* name,unsigned cap){
 if(!wave_out){
  WAVEFORMATEX f=format48();
  if(waveOutOpen(&wave_out,WAVE_MAPPER,&f,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){wave_out=nullptr;return false;}
  for(unsigned i=0;i<out_blocks;++i){
   std::memset(&out_hdr[i],0,sizeof out_hdr[i]);
   out_hdr[i].lpData=reinterpret_cast<LPSTR>(out_buf[i]);out_hdr[i].dwBufferLength=host_block*4;
   waveOutPrepareHeader(wave_out,&out_hdr[i],sizeof(WAVEHDR));
  }
 }
 std::strncpy(name,"Windows sound",cap-1);name[cap-1]=0;      // the default speakers and microphone
 return true;
}
// Blocks free, counted from the next one in turn (they are used in order).
unsigned os_audio_room(){
 if(!wave_out)return 0;
 unsigned n=0;
 while(n<out_blocks&&!(out_hdr[(out_next+n)%out_blocks].dwFlags&WHDR_INQUEUE))++n;
 return n;
}
void os_audio_play(const int16_t* stereo,unsigned frames){
 if(!wave_out)return;
 WAVEHDR& h=out_hdr[out_next];
 if(h.dwFlags&WHDR_INQUEUE)return;
 std::memcpy(out_buf[out_next],stereo,size_t(frames)*4);h.dwBufferLength=frames*4;
 waveOutWrite(wave_out,&h,sizeof(WAVEHDR));
 out_next=(out_next+1)%out_blocks;
}

// ---- sound in: the default recording device (waveIn), kept in a short line of samples --------------------------------
constexpr unsigned in_blocks=16;
static HWAVEIN wave_in=nullptr;
static WAVEHDR in_hdr[in_blocks];
static int16_t in_buf[in_blocks][host_block*2];
static unsigned in_next=0;
static std::deque<int16_t> heard;                     // stereo samples waiting for the card
static bool in_failed_said=false;
void os_audio_input(bool on){
 if(on&&!wave_in){
  WAVEFORMATEX f=format48();
  if(waveInOpen(&wave_in,WAVE_MAPPER,&f,0,0,CALLBACK_NULL)!=MMSYSERR_NOERROR){
   wave_in=nullptr;
   if(!in_failed_said){in_failed_said=true;
    host_say("Windows did not let Moki Studio use a microphone or line input. Plug one in, and check Settings > Privacy > Microphone (\"Let desktop apps access your microphone\"). Then start Moki Studio again.",true);}
   return;
  }
  for(unsigned i=0;i<in_blocks;++i){
   std::memset(&in_hdr[i],0,sizeof in_hdr[i]);
   in_hdr[i].lpData=reinterpret_cast<LPSTR>(in_buf[i]);in_hdr[i].dwBufferLength=host_block*4;
   waveInPrepareHeader(wave_in,&in_hdr[i],sizeof(WAVEHDR));
   waveInAddBuffer(wave_in,&in_hdr[i],sizeof(WAVEHDR));
  }
  in_next=0;heard.clear();
  waveInStart(wave_in);
 }else if(!on&&wave_in){
  waveInReset(wave_in);
  for(unsigned i=0;i<in_blocks;++i)waveInUnprepareHeader(wave_in,&in_hdr[i],sizeof(WAVEHDR));
  waveInClose(wave_in);wave_in=nullptr;heard.clear();
 }
}
static void collect_input(){
 if(!wave_in)return;
 while(in_hdr[in_next].dwFlags&WHDR_DONE){
  WAVEHDR& h=in_hdr[in_next];
  const int16_t* s=reinterpret_cast<const int16_t*>(h.lpData);
  for(unsigned i=0;i<h.dwBytesRecorded/2;++i)heard.push_back(s[i]);
  h.dwFlags&=~WHDR_DONE;h.dwBytesRecorded=0;
  waveInAddBuffer(wave_in,&h,sizeof(WAVEHDR));
  in_next=(in_next+1)%in_blocks;
 }
 // the two devices' clocks drift a little: never let more than a quarter second pile up
 const size_t most=48000/4*2;
 while(heard.size()>most)heard.pop_front();
}
unsigned os_audio_take(int16_t* stereo,unsigned frames){
 collect_input();
 const size_t want=size_t(frames)*2;
 size_t n=heard.size()<want?heard.size():want;
 for(size_t i=0;i<n;++i){stereo[i]=heard.front();heard.pop_front();}
 for(size_t i=n;i<want;++i)stereo[i]=0;
 return unsigned(n/2);
}

// ---- the picture -------------------------------------------------------------------------------------------------------
static void show(HDC dc){
 BITMAPINFO bmi;std::memset(&bmi,0,sizeof bmi);
 bmi.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
 bmi.bmiHeader.biWidth=host_width();bmi.bmiHeader.biHeight=-host_height();   // top row first
 bmi.bmiHeader.biPlanes=1;bmi.bmiHeader.biBitCount=32;bmi.bmiHeader.biCompression=BI_RGB;
 SetDIBitsToDevice(dc,0,0,DWORD(host_width()),DWORD(host_height()),0,0,0,UINT(host_height()),host_pixels(),&bmi,DIB_RGB_COLORS);
}
// "Saving..." and the like, while Studio is busy: paint and show at once.
static void show_now(){
 if(!window)return;
 host_paint();
 HDC dc=GetDC(window);show(dc);ReleaseDC(window,dc);
}
static void after_input(){if(host_needs_paint())InvalidateRect(window,nullptr,FALSE);}
static void tick(){host_tick();after_input();}

// The window's icon, made from Moki Studio's own (straight RGBA, as in MOKI 64).
static HICON make_icon(int size){
 const uint8_t* rgba=host_icon(size);
 BITMAPV5HEADER h;std::memset(&h,0,sizeof h);
 h.bV5Size=sizeof h;h.bV5Width=size;h.bV5Height=-size;h.bV5Planes=1;h.bV5BitCount=32;h.bV5Compression=BI_BITFIELDS;
 h.bV5RedMask=0x00ff0000;h.bV5GreenMask=0x0000ff00;h.bV5BlueMask=0x000000ff;h.bV5AlphaMask=0xff000000;
 void* bits=nullptr;HDC dc=GetDC(nullptr);
 HBITMAP color=CreateDIBSection(dc,reinterpret_cast<BITMAPINFO*>(&h),DIB_RGB_COLORS,&bits,nullptr,0);
 ReleaseDC(nullptr,dc);
 if(!color||!bits)return LoadIcon(nullptr,IDI_APPLICATION);
 uint32_t* px=static_cast<uint32_t*>(bits);
 for(int i=0;i<size*size;++i){const uint8_t* p=rgba+4*i;px[i]=uint32_t(p[3])<<24|uint32_t(p[0])<<16|uint32_t(p[1])<<8|p[2];}
 HBITMAP mask=CreateBitmap(size,size,1,1,nullptr);
 ICONINFO ii;std::memset(&ii,0,sizeof ii);ii.fIcon=TRUE;ii.hbmColor=color;ii.hbmMask=mask;
 HICON icon=CreateIconIndirect(&ii);
 DeleteObject(color);DeleteObject(mask);
 return icon?icon:LoadIcon(nullptr,IDI_APPLICATION);
}

static int wheel_left=0;
static LRESULT CALLBACK window_proc(HWND h,UINT msg,WPARAM wp,LPARAM lp){
 switch(msg){
 case WM_SIZE:{const int w=LOWORD(lp),ht=HIWORD(lp);if(w>0&&ht>0){host_resize(w,ht);InvalidateRect(h,nullptr,FALSE);}return 0;}
 case WM_GETMINMAXINFO:{
  RECT r={0,0,940,470};AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);   // Moki Studio's smallest size
  MINMAXINFO* m=reinterpret_cast<MINMAXINFO*>(lp);m->ptMinTrackSize.x=r.right-r.left;m->ptMinTrackSize.y=r.bottom-r.top;return 0;}
 case WM_ERASEBKGND:return 1;
 case WM_PAINT:{PAINTSTRUCT ps;HDC dc=BeginPaint(h,&ps);host_paint();show(dc);EndPaint(h,&ps);return 0;}
 case WM_MOUSEMOVE:host_mouse_move(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),(wp&MK_LBUTTON)!=0);after_input();return 0;
 case WM_LBUTTONDOWN:SetCapture(h);SetFocus(h);host_mouse_down(GET_X_LPARAM(lp),GET_Y_LPARAM(lp),(wp&MK_CONTROL)!=0,(wp&MK_SHIFT)!=0);after_input();return 0;
 case WM_LBUTTONUP:ReleaseCapture();host_mouse_up(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));after_input();return 0;
 case WM_RBUTTONDOWN:SetFocus(h);host_right_click(GET_X_LPARAM(lp),GET_Y_LPARAM(lp));after_input();return 0;   // 0.32.0: menus
 case WM_CAPTURECHANGED:return 0;
 case WM_MOUSEWHEEL:{
  POINT p;p.x=GET_X_LPARAM(lp);p.y=GET_Y_LPARAM(lp);ScreenToClient(h,&p);
  host_mouse_move(p.x,p.y,false);
  wheel_left+=GET_WHEEL_DELTA_WPARAM(wp);
  const int ticks=wheel_left/WHEEL_DELTA;wheel_left-=ticks*WHEEL_DELTA;
  if(ticks)host_wheel(ticks);
  after_input();return 0;}
 case WM_KEYDOWN:{
  const bool ctrl=GetKeyState(VK_CONTROL)<0,shift=GetKeyState(VK_SHIFT)<0,alt=GetKeyState(VK_MENU)<0;
  if(!alt)host_key_down(unsigned(wp),ctrl,shift);
  after_input();return 0;}
 case WM_CHAR:{
  const bool ctrl=GetKeyState(VK_CONTROL)<0,alt=GetKeyState(VK_MENU)<0;
  if(ctrl&&!alt)return 0;                          // Ctrl+letters were handled as keys
  host_char(unsigned(wp),GetKeyState(VK_SHIFT)<0);after_input();return 0;}
 case WM_TIMER:tick();return 0;                    // keeps the sound going while Windows moves or sizes the window
 case WM_CLOSE:
  if(host_unsaved()&&MessageBoxA(h,"This song has changes that are not saved.\n\nClose Moki Studio anyway?","Moki Studio",MB_YESNO|MB_ICONWARNING|MB_DEFBUTTON2)!=IDYES)return 0;
  host_stop();DestroyWindow(h);return 0;
 case WM_DESTROY:PostQuitMessage(0);return 0;
 default:break;
 }
 return DefWindowProcA(h,msg,wp,lp);
}

int WINAPI WinMain(HINSTANCE instance,HINSTANCE,LPSTR,int show_cmd){
 timeBeginPeriod(1);
 // as big as Moki Studio likes (1240 x 740), or the whole screen when that is smaller
 RECT work;SystemParametersInfoA(SPI_GETWORKAREA,0,&work,0);
 RECT want={0,0,1240,740};AdjustWindowRect(&want,WS_OVERLAPPEDWINDOW,FALSE);
 int ww=want.right-want.left,wh=want.bottom-want.top;bool maximize=false;
 if(ww>work.right-work.left||wh>work.bottom-work.top){ww=work.right-work.left;wh=work.bottom-work.top;maximize=true;}
 if(!host_start(1240,740)){
  MessageBoxA(nullptr,"Moki Studio could not make its folder in Documents.","Moki Studio",MB_ICONERROR);
 }
 host_set_show(show_now);

 WNDCLASSEXA wc;std::memset(&wc,0,sizeof wc);
 wc.cbSize=sizeof wc;wc.lpfnWndProc=window_proc;wc.hInstance=instance;
 wc.hCursor=LoadCursor(nullptr,IDC_ARROW);wc.lpszClassName="MokiStudio";
 wc.hIcon=make_icon(48);wc.hIconSm=make_icon(16);
 RegisterClassExA(&wc);
 window=CreateWindowExA(0,"MokiStudio",pending_title.c_str(),WS_OVERLAPPEDWINDOW,
  work.left+((work.right-work.left)-ww)/2,work.top+((work.bottom-work.top)-wh)/2,ww,wh,nullptr,nullptr,instance,nullptr);
 if(!window){MessageBoxA(nullptr,"Moki Studio could not open its window.","Moki Studio",MB_ICONERROR);return 1;}
 ShowWindow(window,maximize?SW_SHOWMAXIMIZED:show_cmd);
 UpdateWindow(window);
 SetTimer(window,1,10,nullptr);

 // The loop: messages when there are any, and the sound and Studio's own work every few milliseconds.
 MSG m;
 for(;;){
  while(PeekMessageA(&m,nullptr,0,0,PM_REMOVE)){
   if(m.message==WM_QUIT){timeEndPeriod(1);return int(m.wParam);}
   TranslateMessage(&m);DispatchMessageA(&m);
  }
  tick();
  MsgWaitForMultipleObjects(0,nullptr,FALSE,4,QS_ALLINPUT);
 }
}
