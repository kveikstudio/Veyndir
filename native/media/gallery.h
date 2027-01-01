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
BYTE *lx_wic_cached(const WCHAR *path,int mx,int my,int *w,int *h){return thumbCached(path,mx,my,w,h);}
void lx_wic_blend(BYTE *pixels,size_t bytes){lx_gallery_blend(pixels,bytes);}
extern BYTE *lx_wic_photo(IWICImagingFactory *,const WCHAR *,size_t,int,int,int *,int *,unsigned);
static BYTE *thumbImage(IWICImagingFactory *f,const WCHAR *path,int mx,int my,int *w,int *h)
{
    return lx_wic_photo(f,path,wcslen(path)+1,mx,my,w,h,workerOptions);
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
extern void lx_gallery_loop(SRWLOCK *,CONDITION_VARIABLE *,const GUID *,const GUID *,UINT);
GalRequest *lx_gallery_take(void)
{
    if (!galPending[0]) return NULL;
    int slot=lx_gallery_pop(galPending,GAL_CAP)-1;
    GalRequest *q=galJobs[slot];
    galJobs[slot]=NULL;
    return q;
}
void lx_gallery_retire(void) { galQueue.running=0; }
HWND lx_gallery_work(IWICImagingFactory *factory,GalRequest *q)
{
    workerOptions=q->options;
    DecodeContext ctx={factory,q};
    lx_tile_decode_job(&ctx,q->type,q->compactRow,q->options);
    return q->recipient;
}
void lx_gallery_clean(void){thumbCacheClose();}
static DWORD WINAPI galWorker(void *unused)
{
    lx_gallery_loop(&galLock,&galWork,&galClass,&galIID,GAL_READY);
    return 0;
}
extern void lx_tile_clear(GalleryQueue *,BYTE *,size_t,BYTE *,size_t);
extern void lx_tile_ready(GalleryQueue *,GalRequest *,const int *,size_t,HWND,int);
extern int lx_tile_in_view(HWND,int);
extern GalTile *lx_tile_request(GalleryQueue *,BYTE *,size_t,BYTE *,size_t,int *,size_t,
                                int,const WCHAR *,size_t,U,DWORD,unsigned,int,HWND,const WCHAR *);
static void galleryReset(void)
{
    if(galRecent[0]) lx_tile_clear(&galQueue,galRecent,GAL_CAP,galPending,GAL_CAP);
}
static LRESULT galleryReady(void *ptr)
{
    lx_tile_ready(&galQueue,ptr,galItems,GAL_CAP,list,visible);
    return 0;
}
int lx_tile_visible(int item){return lx_tile_in_view(list,item);}
static GalTile *galGet(int i)
{
    Row *r=view[i];
    return lx_tile_request(&galQueue,galRecent,GAL_CAP,galPending,GAL_CAP,galItems,GAL_CAP,
                           i,r->name,wcslen(r->name),r->bytes,r->attr,thumbFlags,gallery,win,cwd);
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
