#pragma once
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <windowsx.h>

// An isolated source reader decodes one local video stream only. No audio
// renderer or media player is created. Worker and child each own a reference.
typedef struct
{
    HWND h;
    LONG refs;
    HANDLE wake;
    SRWLOCK lock;
    int quit, playing, ended, error, width, height;
    LONGLONG duration, position, seek;
    BYTE *data;
    WCHAR name[N];
} VeyndirVideo;
static VeyndirVideo *videoCurrent;
extern int lx_video_type(const WCHAR *,size_t);
static int videoType(const WCHAR *path)
{
    return lx_video_type(path,wcslen(path));
}
static void videoRelease(VeyndirVideo *v)
{
    if (!InterlockedDecrement(&v->refs))
    {
        CloseHandle(v->wake);
        free(v->data);
        free(v);
    }
}
static void videoChanged(VeyndirVideo *v)
{
    if (!v->quit)
        InvalidateRect(v->h, NULL, FALSE);
}
typedef struct { int width,height,pitch; RECT crop; } VideoSurface;
_Static_assert(sizeof(VideoSurface)==28 && offsetof(VeyndirVideo,lock)==24 &&
    offsetof(VeyndirVideo,quit)==32 && offsetof(VeyndirVideo,data)==80 &&
    offsetof(VeyndirVideo,name)==88,"Blood video ABI");
extern int lx_video_geometry(UINT64,LONG,int,int,int,int,VideoSurface *);
extern BYTE *lx_video_pixels(const BYTE *,DWORD,const VideoSurface *,int,int,int *,int *);
extern HANDLE lx_video_local(const WCHAR *,size_t,int);
static BOOL videoFormat(IMFSourceReader *reader, UINT *w, UINT *h, LONG *stride, RECT *crop)
{
    IMFMediaType *type = NULL;
    if (FAILED(IMFSourceReader_GetCurrentMediaType(reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, &type)))
        return FALSE;
    UINT64 size = 0;
    UINT32 pitch = 0;
    GUID format = {0};
    IMFMediaType_GetGUID(type, &MF_MT_SUBTYPE, &format);
    IMFMediaType_GetUINT64(type, &MF_MT_FRAME_SIZE, &size);
    IMFMediaType_GetUINT32(type, &MF_MT_DEFAULT_STRIDE, &pitch);
    MFVideoArea area = {0};
    if (FAILED(IMFMediaType_GetBlob(type, &MF_MT_MINIMUM_DISPLAY_APERTURE, (BYTE *)&area, sizeof area, NULL)))
        IMFMediaType_GetBlob(type, &MF_MT_GEOMETRIC_APERTURE, (BYTE *)&area, sizeof area, NULL);
    IMFMediaType_Release(type);
    VideoSurface s;
    if(!IsEqualGUID(&format,&MFVideoFormat_RGB32) ||
        !lx_video_geometry(size,(LONG)pitch,area.OffsetX.value,area.OffsetY.value,area.Area.cx,area.Area.cy,&s))return FALSE;
    *w=s.width; *h=s.height; *stride=s.pitch; *crop=s.crop;
    return TRUE;
}
static BYTE *videoFrame(IMFSample *sample, UINT w, UINT h, LONG stride, RECT crop, int mw,int mh,int *outW, int *outH)
{
    IMFMediaBuffer *buffer=NULL;
    if(FAILED(IMFSample_ConvertToContiguousBuffer(sample,&buffer)))return NULL;
    BYTE *src=NULL,*frame=NULL;
    DWORD length=0;
    if(SUCCEEDED(IMFMediaBuffer_Lock(buffer,&src,NULL,&length))){
        VideoSurface s={(int)w,(int)h,stride,crop};
        frame=lx_video_pixels(src,length,&s,mw,mh,outW,outH);
        IMFMediaBuffer_Unlock(buffer);
    }
    IMFMediaBuffer_Release(buffer);
    return frame;
}
typedef struct {
    VeyndirVideo *v;
    IMFSourceReader *reader;
    IMFSample *sample;
    UINT w,h;
    LONG stride;
    RECT crop;
    HRESULT(WINAPI *stop)(void);
} VideoReader;
_Static_assert(offsetof(VideoReader,v)==0,"Blood frame ABI");
int lx_video_seek(VideoReader *r,LONGLONG target)
{
    PROPVARIANT at={.vt=VT_I8};
    at.hVal.QuadPart=target;
    static const GUID format={0};
    return SUCCEEDED(IMFSourceReader_SetCurrentPosition(r->reader,&format,&at));
}
void lx_video_drop(VideoReader *r)
{
    if(r->sample)IMFSample_Release(r->sample);
    r->sample=NULL;
}
int lx_video_read(VideoReader *r,LONGLONG *stamp)
{
    DWORD flags=0;
    HRESULT hr=IMFSourceReader_ReadSample(r->reader,MF_SOURCE_READER_FIRST_VIDEO_STREAM,
        0,NULL,&flags,stamp,&r->sample);
    if(FAILED(hr) || (flags&MF_SOURCE_READERF_ERROR) ||
        ((flags&MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) &&
         !videoFormat(r->reader,&r->w,&r->h,&r->stride,&r->crop))){
        lx_video_drop(r);
        return 0;
    }
    if(flags&MF_SOURCE_READERF_ENDOFSTREAM){lx_video_drop(r);return 1;}
    return r->sample?3:2;
}

BYTE *lx_video_convert(VideoReader *r,int mw,int mh,int *w,int *h)
{
    BYTE *data = videoFrame(r->sample,r->w,r->h,r->stride,r->crop,mw,mh,w,h);
    lx_video_drop(r);
    return data;
}
// Media Foundation COM adapter shared by playback and thumbnail workers.
int lx_video_source(VideoReader *session,const WCHAR *path,HMODULE platform,HMODULE rw,LONGLONG *duration)
{
    IMFSourceReader *reader = NULL;
    IMFAttributes *attr = NULL;
    IMFMediaType *type = NULL;
    UINT w, h;
    LONG stride;
    RECT crop;
    int ok=0;
    HRESULT(WINAPI * start)(ULONG, DWORD) = (void *)GetProcAddress(platform, "MFStartup");
    HRESULT(WINAPI * stop)(void) = (void *)GetProcAddress(platform, "MFShutdown");
    HRESULT(WINAPI * attributes)(IMFAttributes **, UINT32) = (void *)GetProcAddress(platform, "MFCreateAttributes");
    HRESULT(WINAPI * mediaType)(IMFMediaType **) = (void *)GetProcAddress(platform, "MFCreateMediaType");
    HRESULT(WINAPI * source)(LPCWSTR, IMFAttributes *, IMFSourceReader **) =
        (void *)GetProcAddress(rw, "MFCreateSourceReaderFromURL");
    if (!start || !stop || !attributes || !mediaType || !source)
        goto done;
    if(FAILED(start(MF_VERSION, MFSTARTUP_LITE)))goto done;
    session->stop=stop;
    DWORD stream = MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    if (FAILED(attributes(&attr, 1)) ||
        FAILED(IMFAttributes_SetUINT32(attr, &MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE)) ||
        FAILED(source(path, attr, &reader)) ||
        FAILED(IMFSourceReader_SetStreamSelection(reader, MF_SOURCE_READER_ALL_STREAMS, FALSE)) ||
        FAILED(IMFSourceReader_SetStreamSelection(reader, stream, TRUE)) || FAILED(mediaType(&type)) ||
        FAILED(IMFMediaType_SetGUID(type, &MF_MT_MAJOR_TYPE, &MFMediaType_Video)) ||
        FAILED(IMFMediaType_SetGUID(type, &MF_MT_SUBTYPE, &MFVideoFormat_RGB32)) ||
        FAILED(IMFSourceReader_SetCurrentMediaType(reader, stream, NULL, type)) ||
        !videoFormat(reader, &w, &h, &stride, &crop))
        goto done;
    PROPVARIANT pv = {0};
    if (SUCCEEDED(
            IMFSourceReader_GetPresentationAttribute(reader, MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &pv)) &&
        pv.vt == VT_UI8 && pv.uhVal.QuadPart < 86400000000000ULL)
    {
        *duration=pv.uhVal.QuadPart;
    }
    PropVariantClear(&pv);
    session->reader=reader;
    session->w=w; session->h=h; session->stride=stride;session->crop=crop;
    ok=1;
done:
    if(type)IMFMediaType_Release(type);
    if(attr)IMFAttributes_Release(attr);
    if(!ok && reader)IMFSourceReader_Release(reader);
    return ok;
}
void lx_video_shutdown(VideoReader *session)
{
    lx_video_drop(session);
    if(session->reader)IMFSourceReader_Release(session->reader);
    if(session->stop)session->stop();
}
extern int lx_video_run(VideoReader *,const WCHAR *,size_t,HANDLE);
static DWORD WINAPI videoWorker(void *param)
{
    VeyndirVideo *v=param;
    VideoReader session={.v=v};
    if(!lx_video_run(&session,v->name,wcslen(v->name)+1,v->wake)){
        AcquireSRWLockExclusive(&v->lock);
        v->error=1;
        v->playing=0;
        videoChanged(v);
        ReleaseSRWLockExclusive(&v->lock);
    }
    videoRelease(v);
    return 0;
}
extern int lx_video_key(VeyndirVideo *,int);
extern LRESULT CALLBACK lx_video_proc(HWND,UINT,WPARAM,LPARAM);
extern HWND lx_video_window(HWND,VeyndirVideo *,const WCHAR *,WNDPROC);
void lx_video_time(HDC dc,int seconds,int total,const RECT *area)
{
    WCHAR text[50];
    fmt(text,total?UI(532):L"%d:%02d",seconds/60,seconds%60);
    RECT r=*area;
    DrawTextW(dc,text,-1,&r,DT_SINGLELINE|DT_VCENTER|(total?DT_RIGHT:0));
}
void lx_video_retired(VeyndirVideo *v)
{
    if(videoCurrent==v)videoCurrent=NULL;
    videoRelease(v);
}
static int videoKey(int vk){return lx_video_key(videoCurrent,vk);}
static void videoClose(void){if(videoCurrent)DestroyWindow(videoCurrent->h);}
static HWND videoOpen(HWND parent,const WCHAR *full)
{
    videoClose();
    VeyndirVideo *v=calloc(1,sizeof *v);
    if(!v)return NULL;
    v->refs=1; v->seek=-1; cp(v->name,full);
    HWND h=lx_video_window(parent,v,L"VeyndirLocalVideo",lx_video_proc);
    if(!h){videoRelease(v);return NULL;}
    v->h = h;
    videoCurrent = v;
    InterlockedIncrement(&v->refs);
    HANDLE worker = CreateThread(NULL, 0, videoWorker, v, 0, NULL);
    if (worker)
        CloseHandle(worker);
    else
    {
        v->error = 1;
        videoRelease(v);
    }
    ShowWindow(h, SW_SHOWNA);
    return h;
}
