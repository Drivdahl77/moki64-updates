#pragma once
typedef unsigned int UINT32;typedef long long LONGLONG;
enum{MF_SOURCE_READER_FIRST_AUDIO_STREAM=0xFFFFFFFD,MF_SOURCE_READER_ALL_STREAMS=0xFFFFFFFE,MF_SOURCE_READERF_ENDOFSTREAM=2};
struct IMFAttributes;
struct IMFSourceReader:IUnknownLike{
 virtual HRESULT SetStreamSelection(DWORD,BOOL)=0;
 virtual HRESULT SetCurrentMediaType(DWORD,DWORD*,IMFMediaType*)=0;
 virtual HRESULT GetCurrentMediaType(DWORD,IMFMediaType**)=0;
 virtual HRESULT ReadSample(DWORD,DWORD,DWORD*,DWORD*,LONGLONG*,IMFSample**)=0;
};
HRESULT MFCreateSourceReaderFromURL(const wchar_t*,IMFAttributes*,IMFSourceReader**);
