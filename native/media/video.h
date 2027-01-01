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
extern void lx_movie_release(VeyndirVideo *);
static void videoRelease(VeyndirVideo *v){lx_movie_release(v);}
_Static_assert(sizeof(VeyndirVideo)==65624 && offsetof(VeyndirVideo,refs)==8 &&
    offsetof(VeyndirVideo,seek)==72,"Blood video ownership ABI");
typedef struct { int width,height,pitch; RECT crop; } VideoSurface;
_Static_assert(sizeof(VideoSurface)==28 && offsetof(VeyndirVideo,lock)==24 &&
    offsetof(VeyndirVideo,quit)==32 && offsetof(VeyndirVideo,data)==80 &&
    offsetof(VeyndirVideo,name)==88,"Blood video ABI");
typedef struct {
    VeyndirVideo *v;
    IMFSourceReader *reader;
    IMFSample *sample;
    VideoSurface surface;
    HRESULT(WINAPI *stop)(void);
} VideoReader;
_Static_assert(offsetof(VideoReader,sample)==16 && offsetof(VideoReader,surface)==24 &&
    offsetof(VideoReader,stop)==56 && sizeof(PROPVARIANT)==24 && sizeof(MFVideoArea)==16 &&
    MF_VERSION==0x20070 && MFSTARTUP_LITE==1 && MF_SOURCE_READER_MEDIASOURCE==0xffffffff &&
    MF_SOURCE_READER_FIRST_VIDEO_STREAM==0xfffffffc && MF_SOURCE_READER_ALL_STREAMS==0xfffffffe &&
    MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED==32,"Blood MF reader ABI");
extern DWORD lx_movie_worker(VideoReader *,VeyndirVideo *,const WCHAR *,size_t,HANDLE);
static DWORD WINAPI videoWorker(void *param)
{
    VeyndirVideo *v=param;
    VideoReader session={.v=v};
    return lx_movie_worker(&session,v,v->name,wcslen(v->name)+1,v->wake);
}
extern int lx_video_key(VeyndirVideo *,int);
extern LRESULT CALLBACK lx_video_proc(HWND,UINT,WPARAM,LPARAM);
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
void lx_movie_current(VeyndirVideo *v){videoCurrent=v;}
extern HWND lx_movie_open(HWND,const WCHAR *,size_t,const WCHAR *,WNDPROC,LPTHREAD_START_ROUTINE);
static HWND videoOpen(HWND parent,const WCHAR *full)
{
    videoClose();
    return lx_movie_open(parent,full,wcslen(full)+1,L"VeyndirLocalVideo",lx_video_proc,videoWorker);
}
