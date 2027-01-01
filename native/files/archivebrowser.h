#pragma once
// Lazy archive browser. Keep names and sizes, never materialise file contents on open.
// Rows reference a sorted array of normalised paths, including implicit subfolders.
extern size_t lx_archive_parent(const WCHAR *,size_t);
extern int lx_archive_row(const WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t,int);
// Cache the length alongside the encrypted flag without growing ArNode.
typedef struct { WCHAR *path; int64_t size; uint16_t locked,length; } ArNode;
typedef struct { ArNode *item; int length,folder; } ArRow;
typedef struct {
    HWND h,lv,where,info,up,extract,all;
    volatile LONG refs,stop,ready;
    WCHAR source[N], prefix[N];
    ArNode *items;
    ArRow *rows;
    int count, shown, incomplete, failed;
    LxArchiveJob *job;
} ArBrowser;

_Static_assert(offsetof(ArBrowser,refs)==56 && offsetof(ArBrowser,source)==68 &&
    offsetof(ArBrowser,prefix)==65604 && offsetof(ArBrowser,items)==131144 &&
    offsetof(ArBrowser,job)==131176 && sizeof(ArBrowser)==131184,"BrowserIndex ABI");
_Static_assert(sizeof(ArNode)==24 && sizeof(ArRow)==16,"archive node ABI");
_Static_assert(offsetof(MINMAXINFO,ptMinTrackSize)==24,"minimum track");
_Static_assert(offsetof(NMITEMACTIVATE,iItem)==24,"activate");
extern LRESULT CALLBACK lx_win_ar_browser(HWND,UINT,WPARAM,LPARAM);
extern void lx_ab_action(ArBrowser*,int);
extern void lx_ab_release(ArBrowser*);
extern DWORD WINAPI lx_ab_read(void*);
extern int lx_ab_build(ArBrowser*);
extern int lx_ab_move(ArBrowser*,int,int,WCHAR*,size_t);
extern int lx_ab_choose(ArBrowser*,int,size_t);
extern void lx_ab_show(const WCHAR*,size_t,HWND,HWND,const WCHAR*,WNDPROC,const WCHAR*,LPTHREAD_START_ROUTINE);
#define abDrop lx_ab_release
#define abRead lx_ab_read
#define abRows lx_ab_build
static int abCompare(const void *p,const void *q)
{
    return wcscmp(((const ArNode*)p)->path,((const ArNode*)q)->path);
}
void lx_ab_sort(ArNode *items,int count){qsort(items,count,sizeof *items,abCompare);}
int lx_ab_drop(ArBrowser *b){return InterlockedDecrement(&b->refs);}
void lx_ab_finished(ArBrowser *b){InterlockedExchange(&b->ready,1);}
void lx_ab_stop(ArBrowser *b){InterlockedExchange(&b->stop,1);}
int lx_ab_stopped(ArBrowser *b){return b->stop;}
void lx_ab_busy(int delta){busy+=delta;}
void lx_ab_start(LxArchiveJob *j){arStart(j);}
void *lx_ab_open(const WCHAR *path){return arOpen(path);}
size_t lx_ab_clean(const WCHAR *raw,size_t n,WCHAR *out,size_t cap,int dir){return lx_codec_normalize(raw,n,out,cap,dir);}
int lx_ab_segment(ArNode *item,const WCHAR *prefix,size_t n,ArNode *prev,int pass)
{
    return lx_archive_row(item->path,item->length,prefix,n,prev?prev->path:NULL,prev?prev->length:0,pass);
}
int lx_ab_rows(ArBrowser *b){return lx_ab_build(b);}
int lx_ab_navigate(ArBrowser *b,int idx,int cmd){return lx_ab_move(b,idx,cmd,b->prefix,N);}
int lx_ab_extract(ArBrowser *b,int idx){return lx_ab_choose(b,idx,sizeof(LxArchiveJob));}
static void abAction(ArBrowser *b,int command){lx_ab_action(b,command);}
int lx_ab_external(ArBrowser *b){return arOfferExternal(b->source);}
int lx_ab_ready(ArBrowser *b){return InterlockedCompareExchange(&b->ready,0,0);}
int lx_ab_kind(const WCHAR *source){return archiveType(source);}
void lx_ab_summary(ArBrowser *b)
{
    WCHAR info[200];
    fmt(info,UI(476),b->shown,b->incomplete?UI(477):UI(478));
    SetWindowTextW(b->info,info);
}
static void archiveBrowse(const WCHAR *path)
{
    WCHAR title[350];
    fmt(title,L"%s   ·   Veyndir",PathFindFileNameW(path));
    lx_ab_show(path,wcslen(path)+1,win,list,L"VeyndirArchiveFolders",lx_win_ar_browser,title,lx_ab_read);
}
