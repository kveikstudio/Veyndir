
#pragma once
#include <propsys.h>
#include <propkey.h>

// Called only by the gallery worker. Reject redirects in the path too, e.g.
// a junction on a fixed disk pointing at a share. Hold the file against
// replacement while the source reader or property store has it open.
static HANDLE thumbVideoLocal(const WCHAR *path)
{
    if(!path || !videoType(path))return NULL;
    return lx_video_local(path,wcslen(path),1);
}

static U thumbVideoSeconds(PROPVARIANT *pv)
{
    U ticks = pv->vt == VT_UI8 ? pv->uhVal.QuadPart : 0;
    PropVariantClear(pv);
    return ticks && ticks < 86400000000000ULL ? max(1ULL, ticks / 10000000) : 0;
}

// A Shell cache hit should not require decoding a frame for the time badge.
static U thumbVideoDuration(const WCHAR *path)
{
    HANDLE file = thumbVideoLocal(path);
    if (!file)
        return 0;
    PROPVARIANT pv = {0};
    IPropertyStore *store = NULL;
    if (SUCCEEDED(SHGetPropertyStoreFromParsingName(path, NULL, GPS_HANDLERPROPERTIESONLY,
                                                   &IID_IPropertyStore, (void **)&store)))
    {
        IPropertyStore_GetValue(store, &PKEY_Media_Duration, &pv);
        IPropertyStore_Release(store);
    }
    CloseHandle(file);
    return thumbVideoSeconds(&pv);
}

extern BYTE *lx_video_thumb(VideoReader *,const WCHAR *,size_t,int,int,int *,int *,U *);
static BYTE *thumbVideo(const WCHAR *path,int maxW,int maxH,int *w,int *h,U *seconds)
{
    *w=*h=0; *seconds=0;
    HANDLE file=thumbVideoLocal(path);
    if(!file)return NULL;
    VideoReader session={0};
    BYTE *result=lx_video_thumb(&session,path,wcslen(path)+1,maxW,maxH,w,h,seconds);
    CloseHandle(file);
    return result;
}
