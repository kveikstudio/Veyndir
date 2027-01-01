#pragma once
#include <propsys.h>
#include <propkey.h>

const void *lx_mf_guid(unsigned index)
{
    static const void *const keys[]={
        &MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,&MF_MT_MAJOR_TYPE,&MFMediaType_Video,
        &MF_MT_SUBTYPE,&MFVideoFormat_RGB32,&MF_MT_FRAME_SIZE,&MF_MT_DEFAULT_STRIDE,
        &MF_MT_MINIMUM_DISPLAY_APERTURE,&MF_MT_GEOMETRIC_APERTURE,&MF_PD_DURATION,
        &IID_IPropertyStore,&PKEY_Media_Duration
    };
    return index<ARRAYSIZE(keys)?keys[index]:NULL;
}
extern U lx_movie_duration(const WCHAR *,size_t);
static U thumbVideoDuration(const WCHAR *path){return path?lx_movie_duration(path,wcslen(path)+1):0;}

extern BYTE *lx_movie_thumbnail(VideoReader *,const WCHAR *,size_t,int,int,int *,int *,U *);
static BYTE *thumbVideo(const WCHAR *path,int maxW,int maxH,int *w,int *h,U *seconds)
{
    VideoReader session={0};
    return lx_movie_thumbnail(&session,path?path:L"",path?wcslen(path)+1:1,maxW,maxH,w,h,seconds);
}
