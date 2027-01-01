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
typedef struct {
    SRWLOCK lock;
    PreviewData *waiting,*ready;
    UINT serial;
    int running;
} PreviewQueue;
static PreviewQueue previewQueue;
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
_Static_assert(offsetof(PreviewData,title)==65536 && offsetof(PreviewData,note)==66392 &&
    offsetof(PreviewData,text)==66776 && offsetof(PreviewData,video)==66800 &&
    sizeof(PreviewData)==66832,"Blood PeekResult");

extern void lx_preview_free(PreviewData *);
extern int lx_preview_read(PreviewData *,const WCHAR *,size_t,const WCHAR *,size_t,DWORD);
extern size_t lx_preview_decode_text(const BYTE *,size_t,int,WCHAR *,size_t,size_t *);
extern void lx_text_expand(WCHAR *,size_t,U);
extern void lx_peek_select(HWND,HWND,int,UINT,int,int);

int lx_peek_read(PreviewData *d)
{
    return lx_preview_read(d,d->path,wcslen(d->path)+1,d->title,wcslen(d->title),d->attr);
}
size_t lx_peek_text(const BYTE *data,size_t bytes,int bom,WCHAR *out,size_t cap,size_t *original)
{
    return lx_preview_decode_text(data,bytes,bom,out,cap,original);
}
void lx_peek_expand(WCHAR *text,size_t n,U original){lx_text_expand(text,n,original);}
void lx_peek_pdf(PreviewData *d)
{
    if(SUCCEEDED(pdfRender(d->path,d->page,&d->width,&d->height,&d->pixels,&d->pages)))
        fmt(d->note,UI(23),d->page+1,d->pages);
}
WCHAR *lx_peek_office(const WCHAR *path){return officePreview(path);}
WCHAR *lx_peek_archive(const WCHAR *path){return archiveListing(path);}

int lx_peek_plan(int w,int h,int mx,int my,int orientation,RasterPlan *p)
{
    return lx_raster_plan(w,h,mx,my,orientation,0,p);
}
void lx_peek_blend(BYTE *dst,size_t bytes){lx_preview_blend(dst,bytes);}
// The UI thread owns the preview, its controls and the displayed result.
// The worker only gets the independently locked previewQueue.
typedef struct {
    HWND h,edit;
    HFONT heading,mono,glyph;
    HBRUSH paper;
    PreviewData *current;
    int ready,index,hover,pad;
} PreviewHost;
static PreviewHost previewHost={.hover=-1};
#define previewWindow previewHost.h
#define previewReady previewHost.ready
_Static_assert(sizeof(PreviewHost)==72 && offsetof(PreviewHost,current)==48,"Blood PreviewHost");
PreviewHost *lx_peek_host(void){return &previewHost;}
PreviewQueue *lx_peek_queue(void){return &previewQueue;}
LPTHREAD_START_ROUTINE lx_peek_worker(void){return lx_preview_worker;}
HWND lx_peek_create(PreviewScene *s){return lx_preview_create(win,L"VeyndirQuickLook",lx_win_preview,s);}
HWND lx_peek_movie(HWND h,PreviewData *d){return videoOpen(h,d->path);}
VeyndirVideo *lx_peek_player(void){return videoCurrent;}
int lx_peek_pick(void){return selected();}
extern void lx_peek_show(HWND);
static void previewOpen(void){lx_peek_show(win);}
static void previewClose(void){if(previewWindow)DestroyWindow(previewWindow);}
static int previewKey(MSG *m){return lx_preview_input(previewWindow,m->hwnd,m->message,m->wParam,m->lParam,GetKeyState(VK_CONTROL)<0);}
