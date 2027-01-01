#pragma once
// Metadata comparison. A complete unpaired directory occupies only one row.
// The worker owns both scratch paths. Results are published once, at completion.
typedef struct {
    U size;
    FILETIME time;
    DWORD attr;
    int kind;
} CompareStamp;
typedef struct {
    int used,skips,limited,tooLong;
    size_t scratch,output;
} CompareStats;
typedef struct { CompareStamp left,right; int reason; WCHAR name[1]; } CompareDiff;
typedef struct { HWND table,headline,button; } CompareControls;
typedef struct {
    LONG refs;
    volatile LONG cancel,ready,checked;
    CompareStats stats;
    CompareDiff *diffs[4096];
    WCHAR a[N],b[N];
    CompareControls ui;
} CompareJob;
enum { CMP_LEFT=1,CMP_RIGHT,CMP_TYPE,CMP_NEW_LEFT,CMP_NEW_RIGHT,CMP_SIZE,CMP_SKIP };

_Static_assert(sizeof(CompareJob)==163912 && offsetof(CompareJob,stats)==16 &&
    offsetof(CompareStats,used)==0 && offsetof(CompareJob,diffs)==48 &&
    offsetof(CompareJob,a)==32816 && offsetof(CompareJob,b)==98352 &&
    offsetof(CompareJob,ui)==163888 && offsetof(CompareControls,table)==0,"Blood compare job ABI");
extern void lx_cmp_release(CompareJob *);
extern DWORD WINAPI lx_cmp_worker(void *);
#define compareRelease lx_cmp_release
#define compareWorker lx_cmp_worker
int lx_cmp_unref(CompareJob *c){return InterlockedDecrement(&c->refs);}
void lx_cmp_ready(CompareJob *c){InterlockedExchange(&c->ready,1);}
_Static_assert(sizeof(CompareStats)==32 && sizeof(CompareStamp)==24 && offsetof(CompareStamp,time)==8 &&
    offsetof(CompareStamp,attr)==16 && offsetof(CompareDiff,reason)==48 &&
    offsetof(CompareDiff,name)==52 && sizeof(CompareDiff)==56 && N==32768,"Blood comparison ABI");
extern void lx_compare(CompareJob *,CompareStats *,CompareDiff **,size_t,WCHAR *,size_t,WCHAR *,size_t);
extern int lx_compare_root(WCHAR *,size_t);
int lx_cmp_cancelled(CompareJob *c){return c->cancel!=0;}
void lx_cmp_checked(CompareJob *c){InterlockedIncrement(&c->checked);}
static void compareRun(CompareJob *c)
{
    lx_compare(c,&c->stats,c->diffs,ARRAYSIZE(c->diffs),c->a,N,c->b,N);
}
void lx_cmp_run(CompareJob *c){compareRun(c);}
int lx_cmp_roots(CompareJob *c){return lx_compare_root(c->a,N) && lx_compare_root(c->b,N);}
static void compareValue(WCHAR *s,CompareStamp *v)
{
    if(!v->kind) { StringCchCopyW(s,96,L"—"); return; }
    if(v->attr&DIR) { StringCchCopyW(s,96,UI(19)); return; }
    SYSTEMTIME date;
    FILETIME local;
    if(FileTimeToLocalFileTime(&v->time,&local) && FileTimeToSystemTime(&local,&date))
        StringCchPrintfW(s,96,L"%llu B   ·   %02u.%02u.%04u %02u:%02u:%02u",v->size,date.wDay,date.wMonth,
                         date.wYear,date.wHour,date.wMinute,date.wSecond);
    else StringCchPrintfW(s,96,L"%llu B",v->size);
}
extern LRESULT CALLBACK lx_win_compare(HWND,UINT,WPARAM,LPARAM);
extern int lx_compare_controls(HWND,const WCHAR *,const WCHAR *,CompareControls *);
void lx_cmp_controls(CompareJob *c,CompareControls *out){*out=c->ui;}
void lx_cmp_cancel(CompareJob *c){InterlockedExchange(&c->cancel,1);}
CompareDiff *lx_cmp_row(CompareJob *c,int index)
{
    return c->ready && (UINT)index<(UINT)c->stats.used?c->diffs[index]:NULL;
}
void lx_cmp_value(WCHAR *dest,int capacity,CompareStamp *v)
{
    WCHAR value[96];
    compareValue(value,v);
    StringCchCopyW(dest,capacity,value);
}
int lx_cmp_summary(CompareJob *c,WCHAR *summary,size_t capacity)
{
    if(!InterlockedCompareExchange(&c->ready,0,0)){
        StringCchPrintfW(summary,capacity,UI(496),c->checked);
        return -1;
    }
    StringCchPrintfW(summary,capacity,UI(494),c->stats.limited?UI(495):L"",c->checked,
                     c->stats.used-c->stats.skips,c->stats.skips+c->stats.tooLong);
    return c->stats.used;
}
extern HWND lx_cmp_window(CompareJob *,HWND,const WCHAR *,WNDPROC,HBRUSH);
void lx_cmp_commit(CompareJob *c,const CompareControls *ui){c->ui=*ui;}
HWND lx_cmp_dialog(CompareJob *c){return lx_cmp_window(c,win,L"VeyndirCompare",lx_win_compare,white);}
#define compareDialog lx_cmp_dialog
int lx_cmp_pick(WCHAR *out)
{
    IFileOpenDialog *dialog=NULL;
    IShellItem *selection=NULL;
    PWSTR path=NULL;
    int ok=0;
    if(FAILED(CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&dialog))) return 0;
    IFileOpenDialog_SetTitle(dialog,UI(512));
    if(SUCCEEDED(IFileOpenDialog_SetOptions(dialog,FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR)) &&
       SUCCEEDED(IFileOpenDialog_Show(dialog,win)) &&
       SUCCEEDED(IFileOpenDialog_GetResult(dialog,&selection)) &&
       SUCCEEDED(IShellItem_GetDisplayName(selection,SIGDN_FILESYSPATH,&path)))
        ok=SUCCEEDED(StringCchCopyW(out,N,path));
    CoTaskMemFree(path);
    if(selection) IShellItem_Release(selection);
    IFileOpenDialog_Release(dialog);
    return ok;
}
extern void lx_cmp_open(HWND,const WCHAR *,const WCHAR *,LPTHREAD_START_ROUTINE,int *);
static void compareOpen(const WCHAR *other)
{
    lx_cmp_open(win,cwd,other,compareWorker,&busy);
}
