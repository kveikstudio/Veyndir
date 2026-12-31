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

    // The bitmap belongs to the shell. Copy only the fitted pixels into
    // our tile; never select the shared handle into a DC or delete it.
    BYTE *pixels = NULL, *source = NULL;
    HBITMAP bitmap = NULL;
    BITMAP bm;
    WTS_ALPHATYPE format = WTSAT_UNKNOWN;
    if (FAILED(ISharedBitmap_GetSharedBitmap(shared, &bitmap)) ||
        GetObjectW(bitmap, sizeof(bm), &bm) != sizeof(bm))
        goto done;
    int sw = bm.bmWidth, sh = bm.bmHeight;
    if (sw < 1 || sh < 1 || sw > max(maxW, maxH) || sh > max(maxW, maxH))
        goto done;
    // GetObject can report a positive height even for a top-down DIB.
    // Ask GDI for an explicit scan direction and uniform 32-bit pixels.
    BITMAPINFO info = {0};
    info.bmiHeader.biSize = sizeof(info.bmiHeader);
    info.bmiHeader.biWidth = sw;
    info.bmiHeader.biHeight = -sh;
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    source = malloc(sw * sh * 4);
    if (!source)
        goto done;
    HDC dc = CreateCompatibleDC(NULL);
    if (!dc)
        goto done;
    int lines = GetDIBits(dc, bitmap, 0, sh, source, &info, DIB_RGB_COLORS);
    DeleteDC(dc);
    if (lines != sh)
        goto done;
    int dw = min(sw, maxW), dh = max(1, MulDiv(sh, dw, sw));
    if (dh > maxH)
    {
        dh = maxH;
        dw = max(1, MulDiv(sw, dh, sh));
    }
    pixels = malloc(dw * dh * 4);
    if (!pixels)
        goto done;
    ISharedBitmap_GetFormat(shared, &format);
    for (int y = 0; y < dh; ++y)
    {
        int sy = (2 * y + 1) * sh / (2 * dh);
        const BYTE *row = source + sy * sw * 4;
        for (int x = 0; x < dw; ++x)
        {
            const BYTE *src = row + 4 * ((2 * x + 1) * sw / (2 * dw));
            BYTE *dst = pixels + 4 * (y * dw + x);
            int bg = format == WTSAT_ARGB ? 255 - src[3] : 0; // WTSAT_ARGB, premultiplied
            for (int c = 0; c < 3; ++c)
                dst[c] = (BYTE)min(255, src[c] + bg);
            dst[3] = 255;
        }
    }
    *w = dw;
    *h = dh;
done:
    free(source);
    ISharedBitmap_Release(shared);
    return pixels;
}
