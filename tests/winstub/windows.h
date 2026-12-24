// A stand-in for <windows.h>, only for compile-checking windows/win32_main.cpp on Linux
// (tests: compile only, never run). Declarations follow the Windows SDK.
#pragma once
#include <stdint.h>
#include <stddef.h>
#define WINAPI
#define CALLBACK
#define TRUE 1
#define FALSE 0
#define MAX_PATH 260
typedef int BOOL;typedef unsigned int UINT;typedef unsigned long DWORD;typedef unsigned short WORD;typedef long LONG;typedef unsigned char BYTE;
typedef char* LPSTR;typedef const char* LPCSTR;typedef uintptr_t WPARAM;typedef intptr_t LPARAM;typedef intptr_t LRESULT;typedef long HRESULT;typedef uintptr_t UINT_PTR;typedef unsigned long long ULONGLONG;typedef ULONGLONG DWORDLONG;typedef unsigned int MMRESULT;
struct HWND__;typedef HWND__* HWND;struct HINSTANCE__;typedef HINSTANCE__* HINSTANCE;struct HDC__;typedef HDC__* HDC;struct HICON__;typedef HICON__* HICON;typedef HICON HCURSOR;
struct HBITMAP__;typedef HBITMAP__* HBITMAP;typedef void* HGDIOBJ;typedef void* HANDLE;typedef void* HMENU;typedef void* HBRUSH;
struct POINT{LONG x,y;};struct RECT{LONG left,top,right,bottom;};
struct MSG{HWND hwnd;UINT message;WPARAM wParam;LPARAM lParam;DWORD time;POINT pt;};
struct PAINTSTRUCT{HDC hdc;BOOL fErase;RECT rcPaint;BOOL fRestore,fIncUpdate;BYTE rgbReserved[32];};
struct MINMAXINFO{POINT ptReserved,ptMaxSize,ptMaxPosition,ptMinTrackSize,ptMaxTrackSize;};
struct BITMAPINFOHEADER{DWORD biSize;LONG biWidth,biHeight;WORD biPlanes,biBitCount;DWORD biCompression,biSizeImage;LONG biXPelsPerMeter,biYPelsPerMeter;DWORD biClrUsed,biClrImportant;};
struct RGBQUAD{BYTE b,g,r,x;};struct BITMAPINFO{BITMAPINFOHEADER bmiHeader;RGBQUAD bmiColors[1];};
struct CIEXYZTRIPLE{LONG v[9];};
struct BITMAPV5HEADER{DWORD bV5Size;LONG bV5Width,bV5Height;WORD bV5Planes,bV5BitCount;DWORD bV5Compression,bV5SizeImage;LONG bV5XPelsPerMeter,bV5YPelsPerMeter;DWORD bV5ClrUsed,bV5ClrImportant,bV5RedMask,bV5GreenMask,bV5BlueMask,bV5AlphaMask,bV5CSType;CIEXYZTRIPLE bV5Endpoints;DWORD bV5GammaRed,bV5GammaGreen,bV5GammaBlue,bV5Intent,bV5ProfileData,bV5ProfileSize,bV5Reserved;};
struct ICONINFO{BOOL fIcon;DWORD xHotspot,yHotspot;HBITMAP hbmMask,hbmColor;};
typedef LRESULT (*WNDPROC)(HWND,UINT,WPARAM,LPARAM);
struct WNDCLASSEXA{UINT cbSize,style;WNDPROC lpfnWndProc;int cbClsExtra,cbWndExtra;HINSTANCE hInstance;HICON hIcon;HCURSOR hCursor;HBRUSH hbrBackground;LPCSTR lpszMenuName,lpszClassName;HICON hIconSm;};
struct MEMORYSTATUSEX{DWORD dwLength,dwMemoryLoad;DWORDLONG ullTotalPhys,ullAvailPhys,ullTotalPageFile,ullAvailPageFile,ullTotalVirtual,ullAvailVirtual,ullAvailExtendedVirtual;};
#define LOWORD(l) ((WORD)(((uintptr_t)(l))&0xffff))
#define HIWORD(l) ((WORD)((((uintptr_t)(l))>>16)&0xffff))
#define SUCCEEDED(hr) (((HRESULT)(hr))>=0)
#define MAKEINTRESOURCEA(i) ((LPSTR)((uintptr_t)((WORD)(i))))
#define IDI_APPLICATION MAKEINTRESOURCEA(32512)
#define IDC_ARROW MAKEINTRESOURCEA(32512)
enum{WM_DESTROY=2,WM_SIZE=5,WM_PAINT=15,WM_CLOSE=16,WM_QUIT=18,WM_ERASEBKGND=20,WM_GETMINMAXINFO=36,WM_KEYDOWN=256,WM_CHAR=258,WM_TIMER=275,WM_MOUSEMOVE=512,WM_LBUTTONDOWN=513,WM_LBUTTONUP=514,WM_RBUTTONDOWN=516,WM_MOUSEWHEEL=522,WM_CAPTURECHANGED=533};
enum{MK_LBUTTON=1,MK_SHIFT=4,MK_CONTROL=8,WHEEL_DELTA=120,VK_SHIFT=16,VK_CONTROL=17,VK_MENU=18,PM_REMOVE=1,QS_ALLINPUT=0x4ff,SW_SHOWMAXIMIZED=3,SPI_GETWORKAREA=48,BI_RGB=0,BI_BITFIELDS=3,DIB_RGB_COLORS=0,MB_YESNO=4,MB_ICONWARNING=0x30,MB_ICONERROR=0x10,MB_DEFBUTTON2=0x100,IDYES=6};
#define WS_OVERLAPPEDWINDOW 0x00CF0000L
#define GET_WHEEL_DELTA_WPARAM(wp) ((short)HIWORD(wp))
ULONGLONG GetTickCount64();void OutputDebugStringA(LPCSTR);BOOL GlobalMemoryStatusEx(MEMORYSTATUSEX*);
BOOL SetWindowTextA(HWND,LPCSTR);int MessageBoxA(HWND,LPCSTR,LPCSTR,UINT);
int SetDIBitsToDevice(HDC,int,int,DWORD,DWORD,int,int,UINT,UINT,const void*,const BITMAPINFO*,UINT);
HDC GetDC(HWND);int ReleaseDC(HWND,HDC);BOOL InvalidateRect(HWND,const RECT*,BOOL);
HBITMAP CreateDIBSection(HDC,const BITMAPINFO*,UINT,void**,HANDLE,DWORD);HBITMAP CreateBitmap(int,int,UINT,UINT,const void*);
HICON CreateIconIndirect(ICONINFO*);BOOL DeleteObject(HGDIOBJ);HICON LoadIcon(HINSTANCE,LPCSTR);HCURSOR LoadCursor(HINSTANCE,LPCSTR);
BOOL AdjustWindowRect(RECT*,DWORD,BOOL);HDC BeginPaint(HWND,PAINTSTRUCT*);BOOL EndPaint(HWND,const PAINTSTRUCT*);
HWND SetCapture(HWND);BOOL ReleaseCapture();HWND SetFocus(HWND);BOOL ScreenToClient(HWND,POINT*);short GetKeyState(int);
BOOL DestroyWindow(HWND);void PostQuitMessage(int);LRESULT DefWindowProcA(HWND,UINT,WPARAM,LPARAM);
BOOL SystemParametersInfoA(UINT,UINT,void*,UINT);WORD RegisterClassExA(const WNDCLASSEXA*);
HWND CreateWindowExA(DWORD,LPCSTR,LPCSTR,DWORD,int,int,int,int,HWND,HMENU,HINSTANCE,void*);
BOOL ShowWindow(HWND,int);BOOL UpdateWindow(HWND);UINT_PTR SetTimer(HWND,UINT_PTR,UINT,void*);
BOOL PeekMessageA(MSG*,HWND,UINT,UINT,UINT);BOOL TranslateMessage(const MSG*);LRESULT DispatchMessageA(const MSG*);
DWORD MsgWaitForMultipleObjects(DWORD,const HANDLE*,BOOL,DWORD,DWORD);
// 0.33.0: drives, and COM for Media Foundation
DWORD GetLogicalDrives();UINT GetDriveTypeA(LPCSTR);UINT SetErrorMode(UINT);
BOOL GetVolumeInformationA(LPCSTR,LPSTR,DWORD,DWORD*,DWORD*,DWORD*,LPSTR,DWORD);
enum{DRIVE_UNKNOWN=0,DRIVE_NO_ROOT_DIR=1,DRIVE_REMOVABLE=2,DRIVE_FIXED=3,DRIVE_REMOTE=4,DRIVE_CDROM=5,DRIVE_RAMDISK=6,SEM_FAILCRITICALERRORS=1,CP_ACP=0,COINIT_APARTMENTTHREADED=2};
int MultiByteToWideChar(UINT,DWORD,LPCSTR,int,wchar_t*,int);
#define FAILED(hr) (((HRESULT)(hr))<0)
HRESULT CoInitializeEx(void*,DWORD);
struct GUID{uint32_t a;uint16_t b,c;uint8_t d[8];};typedef const GUID& REFGUID;
