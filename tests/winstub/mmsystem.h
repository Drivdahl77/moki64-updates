#pragma once
struct HWAVEOUT__;typedef HWAVEOUT__* HWAVEOUT;struct HWAVEIN__;typedef HWAVEIN__* HWAVEIN;
struct WAVEFORMATEX{WORD wFormatTag,nChannels;DWORD nSamplesPerSec,nAvgBytesPerSec;WORD nBlockAlign,wBitsPerSample,cbSize;};
struct WAVEHDR{LPSTR lpData;DWORD dwBufferLength,dwBytesRecorded;uintptr_t dwUser;DWORD dwFlags,dwLoops;WAVEHDR* lpNext;uintptr_t reserved;};
enum{WAVE_FORMAT_PCM=1,MMSYSERR_NOERROR=0,WHDR_DONE=1,WHDR_PREPARED=2,WHDR_INQUEUE=16,CALLBACK_NULL=0};
#define WAVE_MAPPER ((UINT)-1)
MMRESULT waveOutOpen(HWAVEOUT*,UINT,const WAVEFORMATEX*,uintptr_t,uintptr_t,DWORD);
MMRESULT waveOutPrepareHeader(HWAVEOUT,WAVEHDR*,UINT);MMRESULT waveOutWrite(HWAVEOUT,WAVEHDR*,UINT);
MMRESULT waveInOpen(HWAVEIN*,UINT,const WAVEFORMATEX*,uintptr_t,uintptr_t,DWORD);
MMRESULT waveInPrepareHeader(HWAVEIN,WAVEHDR*,UINT);MMRESULT waveInUnprepareHeader(HWAVEIN,WAVEHDR*,UINT);
MMRESULT waveInAddBuffer(HWAVEIN,WAVEHDR*,UINT);MMRESULT waveInStart(HWAVEIN);MMRESULT waveInReset(HWAVEIN);MMRESULT waveInClose(HWAVEIN);
MMRESULT timeBeginPeriod(UINT);MMRESULT timeEndPeriod(UINT);
