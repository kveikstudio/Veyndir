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
extern LRESULT CALLBACK lx_win_compare(HWND,UINT,WPARAM,LPARAM);
extern int lx_compare_controls(HWND,const WCHAR *,const WCHAR *,CompareControls *);
void lx_cmp_controls(CompareJob *c,CompareControls *out){*out=c->ui;}
void lx_cmp_cancel(CompareJob *c){InterlockedExchange(&c->cancel,1);}
int lx_cmp_published(CompareJob *c){return InterlockedCompareExchange(&c->ready,0,0);}
int lx_cmp_progress(CompareJob *c){return c->checked;}
extern HWND lx_cmp_window(CompareJob *,HWND,const WCHAR *,WNDPROC,HBRUSH);
void lx_cmp_commit(CompareJob *c,const CompareControls *ui){c->ui=*ui;}
HWND lx_cmp_dialog(CompareJob *c){return lx_cmp_window(c,win,L"VeyndirCompare",lx_win_compare,white);}
#define compareDialog lx_cmp_dialog
_Static_assert(offsetof(IFileOpenDialogVtbl,Show)==3*8 && offsetof(IFileOpenDialogVtbl,SetOptions)==9*8 &&
    offsetof(IFileOpenDialogVtbl,SetTitle)==17*8 && offsetof(IFileOpenDialogVtbl,GetResult)==20*8 &&
    offsetof(IShellItemVtbl,GetDisplayName)==5*8 && SIGDN_FILESYSPATH==0x80058000 &&
    (FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR)==0x868,"Blood compare picker SDK ABI");
extern void lx_cmp_open(HWND,const WCHAR *,const WCHAR *,LPTHREAD_START_ROUTINE,int *);
static void compareOpen(const WCHAR *other)
{
    lx_cmp_open(win,cwd,other,compareWorker,&busy);
}
