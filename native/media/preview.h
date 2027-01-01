#pragma once
#include <wincodec.h>
#include <windowsx.h>

// Quick Look is entirely lazy. The worker keeps one active decode and at most
// one waiting request. It releases COM and exits when its queue empties.
typedef struct
{
    WCHAR path[N], title[300], size[64], date[64], note[192];
    WCHAR *text;
    BYTE *pixels;
    UINT page, pages, video;
    UINT width, height, sourceWidth, sourceHeight;
    DWORD attr;
    int index, count;

} PreviewData;
static HWND previewWindow, previewText;
static HFONT previewTitle, previewMono, previewGlyph;
static HBRUSH previewPaper;
static int previewReady, previewIndex, previewHover = -1;
typedef struct {
    SRWLOCK lock;
    PreviewData *waiting,*ready;
    UINT serial;
    int running;
} PreviewQueue;
static PreviewQueue previewQueue;
static PreviewData *previewCurrent;
typedef struct {
    HFONT heading,mono,glyph;
    HBRUSH paper;
    HWND edit;
    const WCHAR *title,*note;
    const BYTE *pixels;
    const WCHAR *text,*position,*meta;
    int width,height,hover,page,pages;
} PreviewScene;
_Static_assert(sizeof(PreviewScene)==112 && offsetof(PreviewScene,width)==88,"Blood PreviewScene");
_Static_assert(sizeof(PreviewQueue)==32 && offsetof(PreviewQueue,waiting)==8,"Blood PreviewQueue");
extern void lx_preview_blend(BYTE *,size_t);
extern DWORD WINAPI lx_preview_worker(void *);
extern void lx_preview_clear(PreviewQueue *,HWND,HWND,PreviewData *);
extern PreviewData *lx_preview_take(PreviewQueue *);
extern int lx_preview_submit(PreviewQueue *,HWND,LPTHREAD_START_ROUTINE,PreviewData *);
extern LRESULT CALLBACK lx_win_preview(HWND,UINT,WPARAM,LPARAM);
extern HWND lx_preview_create(HWND,const WCHAR *,WNDPROC,PreviewScene *);
extern int lx_preview_input(HWND,HWND,UINT,WPARAM,LPARAM,int);
void lx_preview_free(PreviewData *d)
{
    if (!d)
        return;
    free(d->pixels);
    free(d->text);
    free(d);
}
static void previewDecode(PreviewData *d)
{
    // Private GUIDs keep WindowsCodecs out of the import table at startup.
    static const GUID factoryClass = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
    static const GUID factoryIid = {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
    static const GUID pbgra = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10}};
    IWICImagingFactory *f = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *convert = NULL;
    IWICBitmapFlipRotator *rotator = NULL;
    IWICMetadataQueryReader *meta = NULL;
    if (FAILED(CoCreateInstance(&factoryClass, NULL, CLSCTX_INPROC_SERVER, &factoryIid, (void **)&f)) ||
        FAILED(IWICImagingFactory_CreateDecoderFromFilename(f, d->path, NULL, GENERIC_READ,
                                                            WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame)))
        goto done;
    IWICBitmapSource *src = (IWICBitmapSource *)frame;
    UINT w = 0, h = 0;
    if (FAILED(IWICBitmapSource_GetSize(src, &w, &h)) || !w || !h || (U)w * h > 120000000 || w > 65536 || h > 65536)
        goto done;
    int orientation = 1;
    if (SUCCEEDED(IWICBitmapFrameDecode_GetMetadataQueryReader(frame, &meta)))
    {
        PROPVARIANT v = {0};
        if (SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(meta, L"/app1/ifd/{ushort=274}", &v)) && v.vt == VT_UI2)
            orientation = v.uiVal;
        PropVariantClear(&v);
    }
    RasterPlan plan;
    if (!lx_raster_plan(w, h, d->width, d->height, orientation, 0, &plan))
        goto done;
    int swap = plan.swap;
    d->sourceWidth = swap ? h : w;
    d->sourceHeight = swap ? w : h;
    if (w != (UINT)plan.width || h != (UINT)plan.height)
    {
        w = plan.width;
        h = plan.height;
        if (FAILED(IWICImagingFactory_CreateBitmapScaler(f, &scaler)) ||
            FAILED(IWICBitmapScaler_Initialize(scaler, src, w, h, WICBitmapInterpolationModeFant)))
            goto done;
        src = (IWICBitmapSource *)scaler;
    }
    if (FAILED(IWICImagingFactory_CreateFormatConverter(f, &convert)) ||
        FAILED(IWICFormatConverter_Initialize(convert, src, &pbgra, WICBitmapDitherTypeNone, NULL, 0,
                                              WICBitmapPaletteTypeCustom)))
        goto done;
    src = (IWICBitmapSource *)convert;
    if (plan.transform)
    {
        if (FAILED(IWICImagingFactory_CreateBitmapFlipRotator(f, &rotator)) ||
            FAILED(IWICBitmapFlipRotator_Initialize(rotator, src, (WICBitmapTransformOptions)plan.transform)))
            goto done;
        src = (IWICBitmapSource *)rotator;
    }
    d->width = swap ? h : w;
    d->height = swap ? w : h;
    d->pixels = malloc((size_t)w * h * 4);
    if (!d->pixels)
        goto done;
    if (FAILED(IWICBitmapSource_CopyPixels(src, NULL, d->width * 4, w * h * 4, d->pixels)))
    {
        free(d->pixels);
        d->pixels = NULL;
        goto done;
    }
    lx_preview_blend(d->pixels,(size_t)w*h*4);
done:
    if (meta)
        IWICMetadataQueryReader_Release(meta);
    if (rotator)
        IWICBitmapFlipRotator_Release(rotator);
    if (convert)
        IWICFormatConverter_Release(convert);
    if (scaler)
        IWICBitmapScaler_Release(scaler);
    if (frame)
        IWICBitmapFrameDecode_Release(frame);
    if (decoder)
        IWICBitmapDecoder_Release(decoder);
    if (f)
        IWICImagingFactory_Release(f);
}
extern int lx_preview_read(PreviewData *,const WCHAR *,size_t,const WCHAR *,size_t,DWORD);
extern size_t lx_preview_decode_text(const BYTE *,size_t,int,WCHAR *,size_t,size_t *);
extern void lx_text_expand(WCHAR *,size_t,U);
extern int lx_preview_key(int,int,int,int,int,int);
int lx_preview_store(PreviewData *d,const BYTE *data,size_t bytes,int bom,size_t capacity)
{
    size_t original=0;
    WCHAR *text=malloc(capacity*sizeof *text);
    if(!text)return 0;
    size_t needed=lx_preview_decode_text(data,bytes,bom,text,capacity,&original);
    if(!needed){free(text);return 0;}
    if(needed>capacity){
        WCHAR *lines=realloc(text,needed*sizeof *text);
        if(!lines){free(text);return 0;}
        text=lines;
    }
    if(needed>original+1)lx_text_expand(text,needed,original);
    d->text=text;
    return 1;
}
int lx_preview_media(PreviewData *d,int kind)
{
    switch(kind){
    case 1:
        if(SUCCEEDED(pdfRender(d->path,d->page,&d->width,&d->height,&d->pixels,&d->pages)))
            fmt(d->note,UI(23),d->page+1,d->pages);
        break;
    case 2:previewDecode(d);break;
    case 4:d->text=officePreview(d->path);break;
    case 5:d->text=archiveListing(d->path);break;
    }
    return d->pixels || d->text;
}
void lx_preview_process(PreviewData *d)
{
    int note=lx_preview_read(d,d->path,wcslen(d->path)+1,d->title,wcslen(d->title),d->attr);
    if(note<0)d->video=1;
    else if(note)cp(d->note,UI(note));
}
static void previewClear(void)
{
    videoClose();
    lx_preview_clear(&previewQueue,previewWindow,previewText,previewCurrent);
    previewText = NULL;

    previewCurrent = NULL;
    previewReady = 0;
}
static void previewClose(void)
{
    if (previewWindow)
        DestroyWindow(previewWindow);
}
static void previewSelectPage(int i, UINT page)
{
    if (i < 0 || i >= visible || !previewWindow)
        return;
    previewClear();
    PreviewData *d = calloc(1, sizeof *d);
    if (!d || FAILED(join(d->path, cwd, view[i]->name)))
    {
        free(d);
        previewClose();
        return;
    }
    previewIndex = i;
    ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemState(list, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(list, i, FALSE);
    Row *r = view[i];
    cp(d->title, PathFindFileNameW(r->name));
    d->page = page;
    d->index = i;
    d->count = visible;
    d->attr = r->attr;
    if (r->state == 1 || r->state == 3)
        cp(d->size, UI(19));
    else
        pretty(r->bytes, d->size);
    FILETIME local;
    SYSTEMTIME t;
    if (FileTimeToLocalFileTime(&r->time, &local) && FileTimeToSystemTime(&local, &t))
        fmt(d->date, L"%02d.%02d.%04d   %02d:%02d", t.wDay, t.wMonth, t.wYear, t.wHour, t.wMinute);
    RECT client;
    GetClientRect(previewWindow, &client);
    d->width = max(1, min(2400, client.right - px(36)));
    d->height = max(1, min(1800, client.bottom - px(126)));
    SetWindowTextW(previewWindow, d->title);
    if(!lx_preview_submit(&previewQueue,previewWindow,lx_preview_worker,d))
        cp(d->note,UI(31));
}
static void previewSelect(int i) { previewSelectPage(i,0); }
void lx_preview_scene(PreviewScene *s)
{
    static WCHAR position[64],meta[200];
    *s=(PreviewScene){.heading=previewTitle,.mono=previewMono,.glyph=previewGlyph,.paper=previewPaper,
        .edit=previewText,.hover=previewHover};
    PreviewData *d=previewCurrent;
    if(!d)return;
    fmt(position,L"%d   /   %d",d->index+1,d->count);
    if(d->pixels && d->pages)fmt(meta,L"%s     ·     %s",d->note,d->size);
    else if(d->pixels)fmt(meta,L"%u × %u px     ·     %s     ·     %s",d->sourceWidth,d->sourceHeight,d->size,d->date);
    else if(*d->note && d->text)fmt(meta,L"%s     ·     %s     ·     %s",d->note,d->size,d->date);
    else fmt(meta,L"%s     ·     %s",d->size,d->date);
    s->title=d->title; s->note=d->note; s->pixels=d->pixels; s->text=d->text;
    s->position=position;s->meta=meta;
    s->width=d->width; s->height=d->height;s->page=d->page;s->pages=d->pages;
}
void lx_preview_hover(int id){previewHover=id;}
void lx_preview_edit(HWND control){previewText=control;}
int lx_preview_video(int key){return videoKey(key);}
void lx_preview_destroy(void)
{
    previewClear();
    previewWindow=NULL;
    previewHover=-1;
    previewTitle=previewMono=previewGlyph=NULL;
    previewPaper=NULL;
}
void lx_preview_step(int delta,int page)
{
    if(page>=0)previewSelectPage(previewIndex,(UINT)page);
    else if(visible>1)previewSelect((previewIndex+visible+delta)%visible);
}
UINT_PTR lx_preview_adopt(HWND h)
{
    PreviewData *d=lx_preview_take(&previewQueue);
    if(!d)return 0;
    previewCurrent=d;
    if(d->video&&!videoOpen(h,d->path))cp(d->note,UI(41));
    previewReady=1;
    return d->text?(UINT_PTR)d->text:1;
}
static int previewKey(MSG *m)
{
    if(!previewWindow)return 0;
    return lx_preview_input(previewWindow,m->hwnd,m->message,m->wParam,m->lParam,GetKeyState(VK_CONTROL)<0);
}
static void previewOpen(void)
{
    if(previewWindow){previewClose();return;}
    int i=selected();
    if(i<0||i>=visible)return;
    PreviewScene scene={0};
    previewWindow=lx_preview_create(win,L"VeyndirQuickLook",lx_win_preview,&scene);
    if(!previewWindow)return;
    previewTitle=scene.heading;previewGlyph=scene.glyph;previewMono=scene.mono;previewPaper=scene.paper;
    previewSelect(i);
    if(previewWindow&&IsWindowVisible(win)){ShowWindow(previewWindow,SW_SHOW);SetFocus(previewWindow);}
}
