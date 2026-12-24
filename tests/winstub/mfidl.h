#pragma once
struct IUnknownLike{virtual unsigned long Release()=0;};
struct IMFMediaBuffer:IUnknownLike{virtual HRESULT Lock(BYTE**,DWORD*,DWORD*)=0;virtual HRESULT Unlock()=0;};
struct IMFSample:IUnknownLike{virtual HRESULT ConvertToContiguousBuffer(IMFMediaBuffer**)=0;};
struct IMFMediaType:IUnknownLike{virtual HRESULT SetGUID(REFGUID,REFGUID)=0;virtual HRESULT SetUINT32(REFGUID,unsigned int)=0;virtual HRESULT GetUINT32(REFGUID,unsigned int*)=0;};
