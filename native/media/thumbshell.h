#pragma once
#include <thumbcache.h>

// These two identifiers are missing in MinGW's uuid library.
static const GUID thumbClass = {0x50ef4544, 0xac9f, 0x4a8e, {0xb2, 0x1b, 0x8a, 0x26, 0x18, 0x0d, 0xb1, 0x3f}};
static const GUID thumbIID = {0xf676c15d, 0x596a, 0x4ce2, {0x82, 0x34, 0x33, 0x99, 0x6f, 0x44, 0x5d, 0xb1}};
// An idle worker can finish releasing COM while its successor starts.
static _Thread_local IThumbnailCache *thumbStore;

static void thumbCacheClose(void)
{
    if (thumbStore)
        IThumbnailCache_Release(thumbStore);
    thumbStore = NULL;
}

static BYTE *thumbCached(const WCHAR *path, int maxW, int maxH, int *w, int *h)
{
    if (maxW < 1 || maxH < 1 || maxW > 1024 || maxH > 1024)
        return NULL;
    if (!thumbStore && FAILED(CoCreateInstance(&thumbClass, NULL, CLSCTX_INPROC_SERVER, &thumbIID, (void **)&thumbStore)))
        return NULL;
    IShellItem *item = NULL;
    if (FAILED(SHCreateItemFromParsingName(path, NULL, &IID_IShellItem, (void **)&item)))
        return NULL;
    ISharedBitmap *shared = NULL;
    HRESULT hr = IThumbnailCache_GetThumbnail(thumbStore, item, max(maxW, maxH), WTS_INCACHEONLY | WTS_SCALETOREQUESTEDSIZE,
                                                 &shared, NULL, NULL);
    IShellItem_Release(item);
    if (FAILED(hr) || !shared)
        return NULL;

    extern BYTE *lx_thumb_bitmap(HBITMAP,int,int,int,int *,int *);
    BYTE *pixels = NULL;
    HBITMAP bitmap = NULL;
    WTS_ALPHATYPE format = WTSAT_UNKNOWN;
    if (SUCCEEDED(ISharedBitmap_GetSharedBitmap(shared, &bitmap)))
    {
        ISharedBitmap_GetFormat(shared, &format);
        pixels = lx_thumb_bitmap(bitmap,format == WTSAT_ARGB,maxW,maxH,w,h);
    }
    ISharedBitmap_Release(shared);
    return pixels;
}
