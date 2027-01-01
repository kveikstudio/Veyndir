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
extern void lx_gallery_blend(BYTE *,size_t);
static _Thread_local unsigned workerOptions;
enum { PHOTO, MOVIE, DOCUMENT, COVER };
// Blood maintains 1-based slot ordering. The UI owns recent and items.
// Only pending and galJobs are shared, always under galLock.
extern int lx_tile_lookup(BYTE *,size_t,const int *,size_t,int,const WCHAR *,size_t,U,DWORD,unsigned,int *);
extern void lx_gallery_push(BYTE *,size_t,BYTE *,size_t,int *,size_t,int,int);
extern int lx_gallery_pop(BYTE *,size_t);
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
    RasterPlan plan;
    if (!lx_raster_plan(w, h, maxW, maxH, 1, 1, &plan))
        goto cleanup;
    int dw = plan.width, dh = plan.height;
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
    lx_gallery_blend(p,(size_t)dw*dh*4);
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

typedef struct { IWICImagingFactory *factory; GalRequest *job; } DecodeContext;
extern void lx_tile_decode_job(DecodeContext *,int,int,unsigned);
int lx_tile_decode(DecodeContext *ctx,int mode,int mw,int mh)
{
    GalRequest *q=ctx->job;
    switch(mode){
    case PHOTO:q->data=thumbImage(ctx->factory,q->name,mw,mh,&q->w,&q->h);break;
    case COVER:q->data=thumbFolder(ctx->factory,q->name,mw,mh,&q->w,&q->h);break;
    case MOVIE:case DOCUMENT:q->data=thumbIsolated(q->name,mode==MOVIE,&q->w,&q->h,&q->seconds);break;
    case 4:q->data=thumbCached(q->name,mw,mh,&q->w,&q->h);break;
    case 5:q->seconds=thumbVideoDuration(q->name);break;
    }
    return q->data!=NULL;
}
extern void lx_gallery_loop(SRWLOCK *,CONDITION_VARIABLE *,IWICImagingFactory *,UINT);
GalRequest *lx_gallery_take(void)
{
    if (!galPending[0]) return NULL;
    int slot=lx_gallery_pop(galPending,GAL_CAP)-1;
    GalRequest *q=galJobs[slot];
    galJobs[slot]=NULL;
    return q;
}
void lx_gallery_retire(void) { galRunning=0; }
HWND lx_gallery_work(IWICImagingFactory *factory,GalRequest *q)
{
    workerOptions=q->options;
    DecodeContext ctx={factory,q};
    lx_tile_decode_job(&ctx,q->type,q->compactRow,q->options);
    return q->recipient;
}
void lx_gallery_discard(GalRequest *q) { free(q->data);free(q); }
static DWORD WINAPI galWorker(void *unused)
{
    HRESULT init = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IWICImagingFactory *factory = NULL;
    if (SUCCEEDED(init))
        CoCreateInstance(&galClass, NULL, CLSCTX_INPROC_SERVER, &galIID, (void **)&factory);
    lx_gallery_loop(&galLock,&galWork,factory,GAL_READY);
    thumbCacheClose();
    if (factory) IWICImagingFactory_Release(factory);
    if (SUCCEEDED(init)) CoUninitialize();
    return 0;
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
int lx_tile_visible(int item)
{
    RECT area,bounds;
    GetClientRect(list,&area);
    return ListView_GetItemRect(list,item,&bounds,LVIR_BOUNDS) && IntersectRect(&bounds,&area,&bounds);
}
static GalTile *galGet(int i)
{
    Row *r=view[i];
    int type=0;
    size_t nameLen=wcslen(r->name);
    int probe=lx_tile_lookup(galRecent,GAL_CAP,galItems,GAL_CAP,i,r->name,nameLen,r->bytes,
                             r->attr,gallery ? thumbFlags : 0,&type);
    if(probe>0)return &galCache[probe-1];
    if(!probe)return NULL;
    int k=-probe-1;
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
_Static_assert(sizeof(GalTile)==16 && offsetof(GalTile,w)==12 &&
               LVM_GETITEMRECT==0x100e && LVM_GETITEMSTATE==0x102c && LVM_GETHOTITEM==0x103d &&
               LVM_SETICONSPACING==0x1035 && LVM_SETVIEW==0x108e && LVM_HITTEST==0x1012 &&
               LVM_ENSUREVISIBLE==0x1013 && LVM_ARRANGE==0x1016 && LVM_SETIMAGELIST==0x1003 &&
               sizeof(LVHITTESTINFO)<=24, "Blood gallery ABI");
void lx_gallery_bitmap(int i,GalTile *out)
{
    GalTile *g=galGet(i);
    if(g) *out=*g;
    else *out=(GalTile){0};
}
void lx_gallery_tag(HDC dc,int i,const RECT *tile) { tagsTile(dc,i,*tile); }
extern int lx_gallery_paint(HWND,HDC,int,int,const WCHAR *,int,int,HIMAGELIST,COLORREF,COLORREF);
static LRESULT galleryPaint(NMLVCUSTOMDRAW *cd,int detail)
{
    int i=(int)cd->nmcd.dwItemSpec;
    if(i<0 || i>=visible) return CDRF_DODEFAULT;
    return lx_gallery_paint(list,cd->nmcd.hdc,i,detail,view[i]->name,!!(view[i]->attr&DIR),
                            galZoom,galFallback,edge,highlight);
}
static void thumbDetail(NMLVCUSTOMDRAW *cd) { galleryPaint(cd,1); }
static LRESULT galleryNotify(NMHDR *nm)
{
    NMLVCUSTOMDRAW *cd=(void *)nm;
    if(!gallery) return CDRF_DODEFAULT;
    if(cd->nmcd.dwDrawStage==CDDS_PREPAINT) return CDRF_NOTIFYITEMDRAW;
    if(cd->nmcd.dwDrawStage!=CDDS_ITEMPREPAINT) return CDRF_DODEFAULT;
    return galleryPaint(cd,0);
}
extern int lx_zoom(int,int);
extern void lx_gallery_spacing(HWND,int,int);
extern HIMAGELIST lx_gallery_geometry(HWND,int,int,HIMAGELIST,int,int);
static void gallerySpacing(void) { lx_gallery_spacing(list,dpi,galZoom); }
static void galleryZoom(int percent)
{
    percent=lx_zoom(percent,0);
    if (galZoom==percent) return;
    galZoom=percent;
    saveNumber(L"ThumbnailZoom",percent);
    if(gallery) galImages=lx_gallery_geometry(list,dpi,galZoom,galImages,selected(),0);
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
    int pos=selected();
    gallery=!!on;
    galleryReset();
    if(gallery)
    {
        galZoom=lx_zoom((int)prefNumber(L"ThumbnailZoom"),1);
        galFallback=makeIcons(px(52),px(52));
    }
    galImages=lx_gallery_geometry(list,dpi,galZoom,galImages,pos,gallery?1:-1);
    if(!gallery && galFallback)
    {
        ImageList_Destroy(galFallback);
        galFallback=NULL;
    }
}
