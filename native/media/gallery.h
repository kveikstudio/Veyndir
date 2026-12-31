// The list owns no image pixels. A transparent image-list slot establishes
// native hit testing and the selection rectangle. Draw only the visible rows.
#pragma once
#include <wincodec.h>

#define GAL_READY (WM_APP + 42)
#define GAL_CAP 144
_Static_assert(GAL_CAP <= 255, "Blood gallery slot IDs must fit in a byte");
static int gallery;
static HIMAGELIST galImages;
#include "thumbshell.h"
#include "thumbvideo.h"
#include "thumbpdf.h"
#include "thumbworker.h"

static HIMAGELIST makeIcons(int w,int h);
static HIMAGELIST galFallback;
static int galZoom = 100;
static int galScale(int value) { return MulDiv(value, galZoom, 100); }
static _Thread_local unsigned workerOptions;
enum { PHOTO, MOVIE, DOCUMENT, COVER };
// Blood maintains 1-based slot ordering. The UI owns recent and items.
// Only pending and galJobs are shared, always under galLock.
extern int lx_gallery_probe(BYTE *,size_t,const int *,size_t,int);
extern void lx_gallery_push(BYTE *,size_t,BYTE *,size_t,int *,size_t,int,int);
extern int lx_gallery_pop(BYTE *,size_t);
extern int lx_gallery_kind(const WCHAR *,size_t,U,int,unsigned);
static BYTE galRecent[GAL_CAP], galPending[GAL_CAP];
static int galItems[GAL_CAP];
static U galTokens[GAL_CAP], galToken;

typedef struct
{
    BYTE *data;
    UINT seconds;
    WORD w,h;
} GalTile;
typedef struct
{
    HWND recipient;
    unsigned options;
    int type, compactRow, slot;
    U token, seconds;
    int w,h;
    BYTE *data;
    WCHAR name[1];
} GalRequest;
static GalTile galCache[GAL_CAP];
static GalRequest *galJobs[GAL_CAP];
static SRWLOCK galLock = SRWLOCK_INIT;
static CONDITION_VARIABLE galWork = CONDITION_VARIABLE_INIT;
static int galRunning;

// Keep the codec library unloaded in default list mode. WIC receives a
// non-recalling handle, never a path which could trigger a cloud download.
static const GUID galClass = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
static const GUID galIID = {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
static const GUID galBGRA = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10}};
#define GAL_SKIP                                                                                                       \
    (DIR | LINK | FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)
static BYTE *thumbImage(IWICImagingFactory *f, const WCHAR *path,int maxW,int maxH,int *outW,int *outH)
{
    BYTE *result = NULL;
    if ((workerOptions & 16) && (result = thumbCached(path,maxW,maxH,outW,outH)))
        return result;
    if (!f)
        return NULL;
    HANDLE fd = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                            OPEN_EXISTING, FILE_FLAG_OPEN_NO_RECALL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (fd == INVALID_HANDLE_VALUE)
        return NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *convert = NULL;
    UINT w, h;
    BY_HANDLE_FILE_INFORMATION stat;
    if (!GetFileInformationByHandle(fd, &stat) || (stat.dwFileAttributes & GAL_SKIP) || stat.nFileSizeHigh ||
        stat.nFileSizeLow > 64 * 1024 * 1024 ||
        FAILED(IWICImagingFactory_CreateDecoderFromFileHandle(f, (ULONG_PTR)fd, NULL, WICDecodeMetadataCacheOnDemand,
                                                              &decoder)) ||
        FAILED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame)) ||
        FAILED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) || !w || !h || (U)w * h > 64000000 || w > 65535 ||
        h > 65535)
        goto cleanup;
    // At most ~80 KiB per cached thumbnail, independent of screen DPI.
    int dw = min(maxW, (int)w), dh = max(1, MulDiv(dw, h, w));
    if (dh > maxH)
    {
        dh = maxH;
        dw = max(1, MulDiv(dh, w, h));
    }
    if (FAILED(IWICImagingFactory_CreateBitmapScaler(f, &scaler)) ||
        FAILED(
            IWICBitmapScaler_Initialize(scaler, (IWICBitmapSource *)frame, dw, dh, WICBitmapInterpolationModeFant)) ||
        FAILED(IWICImagingFactory_CreateFormatConverter(f, &convert)) ||
        FAILED(IWICFormatConverter_Initialize(convert, (IWICBitmapSource *)scaler, &galBGRA, WICBitmapDitherTypeNone,
                                              NULL, 0, WICBitmapPaletteTypeCustom)))
        goto cleanup;
    BYTE *p = malloc(dw * dh * 4);
    if (!p)
        goto cleanup;
    if (FAILED(IWICFormatConverter_CopyPixels(convert, NULL, dw * 4, dw * dh * 4, p)))
    {
        free(p);
        goto cleanup;
    }
    for (int k = 0; k < dw * dh * 4; k += 4)
    {
        int bg = 255 - p[k + 3];
        p[k] += bg;
        p[k + 1] += bg;
        p[k + 2] += bg;
    }
    result = p;
    *outW = dw;
    *outH = dh;
cleanup:
    if (convert)
        IWICFormatConverter_Release(convert);
    if (scaler)
        IWICBitmapScaler_Release(scaler);
    if (frame)
        IWICBitmapFrameDecode_Release(frame);
    if (decoder)
        IWICBitmapDecoder_Release(decoder);
    CloseHandle(fd);
    return result;
}
#include "thumbfolder.h"

static void galDecode(IWICImagingFactory *f, GalRequest *q)
{
    const WCHAR *path = q->name;
    workerOptions = q->options;
    int mw = q->compactRow ? 32 : 168, mh = q->compactRow ? 32 : 118;
    if (q->type == PHOTO)
        q->data = thumbImage(f,path,mw,mh,&q->w,&q->h);
    else if (q->type == COVER)
        q->data = thumbFolder(f,path,mw,mh,&q->w,&q->h);
    else if ((workerOptions & 16) && (q->data = thumbCached(path,mw,mh,&q->w,&q->h)))
    {
        if (q->type == MOVIE)
            q->seconds = thumbVideoDuration(path);
    }
    else
        q->data = thumbIsolated(path,q->type == MOVIE,&q->w,&q->h,&q->seconds);
}
static DWORD WINAPI galWorker(void *unused)
{
    HRESULT init = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IWICImagingFactory *factory = NULL;
    if (SUCCEEDED(init))
        CoCreateInstance(&galClass, NULL, CLSCTX_INPROC_SERVER, &galIID, (void **)&factory);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;)
    {
        AcquireSRWLockExclusive(&galLock);
        while (!galPending[0])
        {
            if (!SleepConditionVariableSRW(&galWork, &galLock, 4000, 0) && !galPending[0])
            {
                galRunning = 0;
                ReleaseSRWLockExclusive(&galLock);
                thumbCacheClose();
                if (factory)
                    IWICImagingFactory_Release(factory);
                if (SUCCEEDED(init))
                    CoUninitialize();
                return 0;
            }
        }
        int slot = lx_gallery_pop(galPending,GAL_CAP) - 1;
        GalRequest *q = galJobs[slot];
        galJobs[slot] = NULL;
        ReleaseSRWLockExclusive(&galLock);
        galDecode(factory, q);
        if (!PostMessageW(q->recipient, GAL_READY, 0, (LPARAM)q))
        {
            free(q->data);
            free(q);
        }
    }
}
static void galleryReset(void)
{
    if (!galRecent[0]) return;
    AcquireSRWLockExclusive(&galLock);
    for (int i=0;i<GAL_CAP && galPending[i];i++)
    {
        int k=galPending[i]-1;
        free(galJobs[k]);
        galJobs[k]=NULL;
        galPending[i]=0;
    }
    ReleaseSRWLockExclusive(&galLock);
    memset(galRecent,0,sizeof galRecent);
    memset(galTokens,0,sizeof galTokens);
    for (int i=0;i<GAL_CAP;i++)
    {
        free(galCache[i].data);
        galCache[i]=(GalTile){0};
    }
}
static LRESULT galleryReady(void *ptr)
{
    GalRequest *q = ptr;
    if (!q) return 0;
    int k = q->slot;
    // A reset or eviction can race an in-flight decode. The generation
    // must still match before transferring ownership to the UI.
    if (galTokens[k] == q->token)
    {
        galCache[k]=(GalTile){q->data,(UINT)q->seconds,(WORD)q->w,(WORD)q->h};
        q->data=NULL;
        int item=galItems[k];
        if (galCache[k].data && item<visible)
            ListView_RedrawItems(list,item,item);
    }
    free(q->data);
    free(q);
    return 0;
}
static GalTile *galGet(int i)
{
    Row *r = view[i];
    if (r->attr & (GAL_SKIP & ~DIR))
        return NULL;
    size_t nameLen=wcslen(r->name);
    int type=lx_gallery_kind(r->name,nameLen,r->bytes,!!(r->attr & DIR),gallery ? thumbFlags : 0);
    if (type<0) return NULL;
    int probe=lx_gallery_probe(galRecent,GAL_CAP,galItems,GAL_CAP,i);
    if (probe>0) return &galCache[probe-1];
    if (!probe) return NULL;
    int k = -probe - 1;
    // If even the oldest tile is on screen, ask the list for an offscreen
    // candidate in eviction order. Never repeatedly decode visible tiles.
    if (galTokens[k])
    {
        RECT area,bounds;
        GetClientRect(list,&area);
        int n=GAL_CAP;
        while (n)
        {
            k=galRecent[--n]-1;
            if (!ListView_GetItemRect(list,galItems[k],&bounds,LVIR_BOUNDS) ||
                !IntersectRect(&bounds,&area,&bounds)) break;
            if (!n) return NULL;
        }
    }
    size_t len = wcslen(cwd) + nameLen + 2;
    if (len >= N)
        return NULL;
    GalRequest *q = calloc(1, sizeof *q + len * sizeof(WCHAR));
    if (!q)
        return NULL;
    StringCchPrintfW(q->name, len, L"%s%s%s", cwd, cwd[wcslen(cwd) - 1] == '\\' ? L"" : L"\\", r->name);
    q->recipient = win;
    q->options = thumbFlags;
    q->type = type;
    q->compactRow = !gallery;
    q->slot=k;
    AcquireSRWLockExclusive(&galLock);
    if (!galRunning)
    {
        HANDLE thread = CreateThread(NULL,0,galWorker,NULL,0,NULL);
        if (!thread)
        {
            ReleaseSRWLockExclusive(&galLock);
            free(q);
            return NULL;
        }
        galRunning=1;
        CloseHandle(thread);
    }
    if (!++galToken) ++galToken;
    galTokens[k] = q->token = galToken;
    free(galCache[k].data);
    galCache[k]=(GalTile){0};
    free(galJobs[k]);
    galJobs[k]=q;
    lx_gallery_push(galRecent,GAL_CAP,galPending,GAL_CAP,galItems,GAL_CAP,k+1,i);
    WakeConditionVariable(&galWork);
    ReleaseSRWLockExclusive(&galLock);
    return &galCache[k];
}
static int galleryImage(int row)
{
    return gallery ? 0 : ((view[row]->attr & DIR) ? 0 : 1);
}
static void thumbDetail(NMLVCUSTOMDRAW *cd)
{
    int i = (int)cd->nmcd.dwItemSpec;
    RECT r;
    HDC dc = cd->nmcd.hdc;
    if (i<0 || i>=visible || !ListView_GetItemRect(list,i,&r,LVIR_ICON) || !RectVisible(dc,&r)) return;
    GalTile *g = galGet(i);
    if (!g || !g->data) return;
    int saved = SaveDC(dc);
    int w = r.right-r.left, h = r.bottom-r.top;
    int size = min(w,h)-2;
    if (size>0)
    {
        SetDCBrushColor(dc,ListView_GetItemState(list,i,LVIS_SELECTED) ? highlight : surface);
        FillRect(dc,&r,GetStockObject(DC_BRUSH));
        BITMAPINFO bi = {0};
        bi.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),g->w,-g->h,1,32,BI_RGB};
        int dw = max(1,MulDiv(size,g->w,max(g->w,g->h)));
        int dh = max(1,MulDiv(size,g->h,max(g->w,g->h)));
        SetStretchBltMode(dc,HALFTONE);
        SetBrushOrgEx(dc,0,0,NULL);
        StretchDIBits(dc,r.left+(w-dw)/2,r.top+(h-dh)/2,dw,dh,0,0,g->w,g->h,g->data,&bi,DIB_RGB_COLORS,SRCCOPY);
    }
    RestoreDC(dc,saved);
}

static LRESULT galleryNotify(NMHDR *nm)
{
    NMLVCUSTOMDRAW *cd = (void *)nm;
    if (!gallery)
        return CDRF_DODEFAULT;
    if (cd->nmcd.dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;
    if (cd->nmcd.dwDrawStage != CDDS_ITEMPREPAINT)
        return CDRF_DODEFAULT;
    int i = (int)cd->nmcd.dwItemSpec;
    if (i < 0 || i >= visible)
        return CDRF_DODEFAULT;
    RECT icon;
    if (!ListView_GetItemRect(list, i, &icon, LVIR_ICON))
        return CDRF_DODEFAULT;
    HDC dc = cd->nmcd.hdc;
    int cx = (icon.left + icon.right) / 2, cy = (icon.top + icon.bottom) / 2;
    int half = px(galScale(62)), wide = px(galScale(90));
    RECT tile = {cx-wide,cy-half,cx+wide,cy+half+px(25)};
    if (!RectVisible(dc, &tile))
        return CDRF_SKIPDEFAULT;
    int chosen = (ListView_GetItemState(list, i, LVIS_SELECTED) != 0);
    int hot = (ListView_GetHotItem(list) == i);
    int saved = SaveDC(dc);
    SelectObject(dc, GetStockObject(DC_PEN));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCPenColor(dc, chosen ? teal : edge);
    SetDCBrushColor(dc, chosen ? highlight : hot ? panelColor : surface);
    RoundRect(dc, tile.left, tile.top, tile.right, tile.bottom, px(14), px(14));
    GalTile *g = galGet(i);
    if (g && g->data)
    {
        BITMAPINFO bi = {0};
        bi.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), g->w, -g->h, 1, 32, BI_RGB};
        int w = max(1,px(galScale(g->w))), h = max(1,px(galScale(g->h)));
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        StretchDIBits(dc, cx - w / 2, cy - h / 2, w, h, 0, 0, g->w, g->h, g->data, &bi, DIB_RGB_COLORS, SRCCOPY);
        if (g->seconds)
        {
            WCHAR duration[40];
            U s = g->seconds;
            if (s>=3600) StringCchPrintfW(duration,40,L"%llu:%02u:%02u",s/3600,(unsigned)(s/60%60),(unsigned)(s%60));
            else StringCchPrintfW(duration,40,L"%u:%02u",(unsigned)(s/60),(unsigned)(s%60));
            SelectObject(dc,bold);
            SIZE size;
            GetTextExtentPoint32W(dc,duration,lstrlenW(duration),&size);
            RECT badge = {tile.right-px(15)-size.cx,cy+half-px(10)-size.cy,tile.right-px(5),cy+half-px(6)};
            SetDCBrushColor(dc,RGB(23,31,45));
            SetDCPenColor(dc,RGB(23,31,45));
            RoundRect(dc,badge.left,badge.top,badge.right,badge.bottom,px(6),px(6));
            SetBkMode(dc,TRANSPARENT);
            SetTextColor(dc,RGB(255,255,255));
            DrawTextW(dc,duration,-1,&badge,DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        }
    }
    else if (galFallback)
    {
        int dim = px(52);
        ImageList_Draw(galFallback,(view[i]->attr & DIR)?0:1,dc,cx-dim/2,cy-dim/2,ILD_TRANSPARENT);
    }
    RECT name = {tile.left+px(6),cy+half-px(3),tile.right-px(6),tile.bottom-px(3)};
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, chosen ? teal : ink);
    SelectObject(dc, chosen ? bold : font);
    DrawTextW(dc, view[i]->name, -1, &name, DT_CENTER | DT_NOPREFIX | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    tagsTile(dc,i,tile);
    RestoreDC(dc, saved);
    return CDRF_SKIPDEFAULT;
}
extern int lx_zoom(int,int);
extern void lx_tile_spacing(int,int,int,int *,int *);
static void gallerySpacing(void){
    RECT rc;
    int x,y;
    GetClientRect(list,&rc);
    lx_tile_spacing(rc.right-GetSystemMetrics(SM_CXVSCROLL),dpi,galZoom,&x,&y);
    ListView_SetIconSpacing(list,x,y);
}
// Rescale existing pixels during wheel gestures. No extra reads or decode
// requests for the same items, and the pixel budget stays independent of DPI.
static void galleryGeometry(void)
{
    HIMAGELIST next = ImageList_Create(px(galScale(176)),px(galScale(124)),ILC_COLOR32,1,1);
    if (!next) return;
    ImageList_SetImageCount(next,1);
    ListView_SetImageList(list,next,LVSIL_NORMAL);
    if (galImages) ImageList_Destroy(galImages);
    galImages = next;
    gallerySpacing();
    ListView_Arrange(list,LVA_DEFAULT);
}
static void galleryZoom(int percent)
{
    percent = lx_zoom(percent,0);
    if (galZoom == percent) return;
    galZoom = percent;
    saveNumber(L"ThumbnailZoom",percent);
    if (!gallery) return;
    int anchor = selected();
    RECT r,area;
    GetClientRect(list,&area);
    if (anchor<0 || !ListView_GetItemRect(list,anchor,&r,LVIR_BOUNDS) || !IntersectRect(&r,&area,&r))
    {
        LVHITTESTINFO hit = {.pt={px(24),px(24)}};
        anchor = ListView_HitTest(list,&hit);
    }
    SendMessageW(list,WM_SETREDRAW,FALSE,0);
    galleryGeometry();
    if (anchor>=0) ListView_EnsureVisible(list,anchor,FALSE);
    SendMessageW(list,WM_SETREDRAW,TRUE,0);
    InvalidateRect(list,NULL,TRUE);
}
static void thumbChanged(int resetZoom)
{
    if (resetZoom)
    {
        if (!gallery) saveNumber(L"ThumbnailZoom",100);
        galleryZoom(100);
        return;
    }
    galleryReset();
    InvalidateRect(list,NULL,TRUE);
}
static void galleryMode(int on)
{
    if (!!on == gallery)
        return;
    int pos = selected();
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    gallery = !!on;
    galleryReset();
    if (gallery)
    {
        DWORD zoom = prefNumber(L"ThumbnailZoom");
        galZoom = lx_zoom((int)zoom,1);
        galFallback = makeIcons(px(52),px(52));
        SetWindowLongPtrW(list, GWL_STYLE, GetWindowLongPtrW(list, GWL_STYLE) | LVS_AUTOARRANGE);
        ListView_SetView(list, LV_VIEW_ICON);
        galleryGeometry();
    }
    else
    {
        ListView_SetView(list, LV_VIEW_DETAILS);
        ListView_SetImageList(list, NULL, LVSIL_NORMAL);
        if (galImages)
            ImageList_Destroy(galImages);
        galImages = NULL;
        if (galFallback) ImageList_Destroy(galFallback);
        galFallback = NULL;
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    if (pos >= 0)
        ListView_EnsureVisible(list, pos, FALSE);
    SetFocus(list);
    RedrawWindow(list, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
}
