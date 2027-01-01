// The list owns no image pixels. A transparent image-list slot establishes
// native hit testing and the selection rectangle. Draw only the visible rows.
#pragma once
#include <wincodec.h>

#define GAL_READY (WM_APP + 42)
#define GAL_CAP 144
_Static_assert(GAL_CAP <= 255, "Blood gallery slot IDs must fit in a byte");
static int gallery;
static HIMAGELIST galImages;
#include "thumbvideo.h"

#include "thumbworker.h"

static HIMAGELIST makeIcons(int w,int h);
static HIMAGELIST galFallback;
static int galZoom = 100;
extern void lx_gallery_blend(BYTE *,size_t);
enum { PHOTO, MOVIE, DOCUMENT, COVER };
// Blood maintains 1-based slot ordering. The UI owns recent and items.
// Only pending and galJobs are shared, always under galLock.
extern int lx_tile_lookup(BYTE *,size_t,const int *,size_t,int,const WCHAR *,size_t,U,DWORD,unsigned,int *);
extern int lx_gallery_pop(BYTE *,size_t);
static BYTE galRecent[GAL_CAP], galPending[GAL_CAP];
static int galItems[GAL_CAP];
static U galTokens[GAL_CAP];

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
static DWORD WINAPI galWorker(void *);
typedef struct {
    SRWLOCK *lock;
    CONDITION_VARIABLE *wake;
    LPTHREAD_START_ROUTINE worker;
    GalRequest **jobs;
    GalTile *cache;
    U *tokens, generation;
    int running,reserved;
} GalleryQueue;
static GalleryQueue galQueue={&galLock,&galWork,galWorker,galJobs,galCache,galTokens};
_Static_assert(offsetof(GalRequest,name)==56 && offsetof(GalRequest,data)==48 &&
               offsetof(GalRequest,token)==24 && offsetof(GalleryQueue,running)==56 &&
               offsetof(GalRequest,seconds)==32 && offsetof(GalRequest,w)==40 && offsetof(GalRequest,h)==44 &&
               LVM_REDRAWITEMS==0x1015,"Blood gallery queue ABI");

// Keep the codec library unloaded in default list mode. WIC receives a
// non-recalling handle, never a path which could trigger a cloud download.
static const GUID galClass = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
static const GUID galIID = {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
// The executable uses the Windows x64 WIC ABI directly in gallery_ui.blood.
_Static_assert(offsetof(IWICImagingFactoryVtbl,CreateDecoderFromFileHandle)==5*sizeof(void *) &&
               offsetof(IWICImagingFactoryVtbl,CreateBitmapScaler)==11*sizeof(void *) &&
               offsetof(IWICImagingFactoryVtbl,CreateFormatConverter)==10*sizeof(void *) &&
               offsetof(IWICBitmapDecoderVtbl,GetFrame)==13*sizeof(void *) &&
               offsetof(IWICBitmapFrameDecodeVtbl,GetSize)==3*sizeof(void *) &&
               offsetof(IWICBitmapScalerVtbl,Initialize)==8*sizeof(void *) &&
               offsetof(IWICFormatConverterVtbl,Initialize)==8*sizeof(void *) &&
               offsetof(IWICFormatConverterVtbl,CopyPixels)==7*sizeof(void *) &&
               WICBitmapInterpolationModeFant==3,"Blood WIC ABI");
void lx_wic_blend(BYTE *pixels,size_t bytes){lx_gallery_blend(pixels,bytes);}
#include "thumbfolder.h"

extern void lx_gallery_decode(IWICImagingFactory *,GalRequest *,const WCHAR *,size_t,int,int,unsigned,void **);
void lx_gallery_work(IWICImagingFactory *f,GalRequest *q,void **store)
{
    lx_gallery_decode(f,q,q->name,wcslen(q->name)+1,q->type,q->compactRow,q->options,store);
}
#ifdef VEYNDIR_CONFLICT_TEST
typedef struct { IWICImagingFactory *factory; GalRequest *job; } DecodeContext;
extern void lx_thumb_store_close(void **);
static void lx_tile_decode_job(DecodeContext *ctx,int kind,int compact,unsigned options)
{
    void *store=NULL;
    GalRequest *q=ctx->job;
    lx_gallery_decode(ctx->factory,q,q->name,wcslen(q->name)+1,kind,compact,options,&store);
    lx_thumb_store_close(&store);
}
#endif
extern void lx_gallery_loop(SRWLOCK *,CONDITION_VARIABLE *,const GUID *,const GUID *,UINT,GalRequest **,int *);
int lx_gallery_next(void){return lx_gallery_pop(galPending,GAL_CAP);}
static DWORD WINAPI galWorker(void *unused)
{
    lx_gallery_loop(&galLock,&galWork,&galClass,&galIID,GAL_READY,galJobs,&galQueue.running);
    return 0;
}
extern void lx_tile_clear(GalleryQueue *,BYTE *,size_t,BYTE *,size_t);
extern void lx_tile_ready(GalleryQueue *,GalRequest *,const int *,size_t,HWND,int);
extern int lx_tile_in_view(HWND,int);
extern GalTile *lx_tile_request(GalleryQueue *,BYTE *,size_t,BYTE *,size_t,int *,size_t,
                                int,const WCHAR *,size_t,U,DWORD,unsigned,int,HWND,const WCHAR *);
static void galleryReset(void)
{
    lx_tile_clear(&galQueue,galRecent,GAL_CAP,galPending,GAL_CAP);
}
static LRESULT galleryReady(void *ptr)
{
    lx_tile_ready(&galQueue,ptr,galItems,GAL_CAP,list,visible);
    return 0;
}
int lx_tile_visible(int item){return lx_tile_in_view(list,item);}
GalTile *lx_gallery_bitmap(int i)
{
    Row *r=view[i];
    return lx_tile_request(&galQueue,galRecent,GAL_CAP,galPending,GAL_CAP,galItems,GAL_CAP,
                           i,r->name,wcslen(r->name),r->bytes,r->attr,thumbFlags,gallery,win,cwd);
}

_Static_assert(sizeof(GalTile)==16 && offsetof(GalTile,w)==12 &&
               LVM_GETITEMRECT==0x100e && LVM_GETITEMSTATE==0x102c && LVM_GETHOTITEM==0x103d &&
               LVM_SETICONSPACING==0x1035 && LVM_SETVIEW==0x108e && LVM_HITTEST==0x1012 &&
               LVM_ENSUREVISIBLE==0x1013 && LVM_ARRANGE==0x1016 && LVM_SETIMAGELIST==0x1003 &&
               sizeof(LVHITTESTINFO)<=24, "Blood gallery ABI");
void lx_gallery_tag(HDC dc,int i,const RECT *tile) { tagsTile(dc,i,*tile); }
_Static_assert(CDDS_PREPAINT==1 && CDDS_ITEMPREPAINT==0x10001 && CDRF_NOTIFYITEMDRAW==32,
               "Blood gallery notification ABI");
extern int lx_gallery_paint(HWND,HDC,int,int,DWORD,Row **,int,int,HIMAGELIST,COLORREF,COLORREF);
static LRESULT galleryPaint(NMLVCUSTOMDRAW *cd,int detail)
{
    return lx_gallery_paint(list,cd->nmcd.hdc,(int)cd->nmcd.dwItemSpec,detail,cd->nmcd.dwDrawStage,
                            view,visible,galZoom,galFallback,edge,highlight);
}
static void thumbDetail(NMLVCUSTOMDRAW *cd){galleryPaint(cd,1);}
static LRESULT galleryNotify(NMHDR *nm){return gallery?galleryPaint((NMLVCUSTOMDRAW *)nm,0):CDRF_DODEFAULT;}
extern void lx_gallery_spacing(HWND,int,int);
extern void lx_tile_mode(HWND,int,int *,int *,HIMAGELIST *,HIMAGELIST *,int,int);
void lx_tile_reset(void){galleryReset();}
void lx_tile_store(int value){saveNumber(L"ThumbnailZoom",value);}
int lx_tile_read(void){return (int)prefNumber(L"ThumbnailZoom");}
int lx_tile_selected(void){return selected();}
HIMAGELIST lx_tile_icons(void){return makeIcons(px(52),px(52));}
static void gallerySpacing(void){lx_gallery_spacing(list,dpi,galZoom);}
static void galUpdate(int action,int value)
{
    lx_tile_mode(list,dpi,&gallery,&galZoom,&galImages,&galFallback,action,value);
}
static void galleryZoom(int percent){galUpdate(0,percent);}
static void thumbChanged(int resetZoom){galUpdate(2,resetZoom);}
static void galleryMode(int on){galUpdate(1,on);}
