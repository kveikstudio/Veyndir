#pragma once
// The optional right side owns its metadata, never a second copy of the main
// tab model. One worker consumes the latest requested folder, then exits.
typedef struct {
    Row **rows;
    int count, hidden, failed;
    LONG serial;
    HANDLE watch;
    WCHAR path[N];
} DualData;
static HWND dualHost, dualList, dualAddr, dualButtons[5];
static DualData *dualData;
typedef struct { SRWLOCK lock; DualData *waiting,*result; int running,padding; } DualMailbox;
static DualMailbox dualMail;
_Static_assert(sizeof(DualMailbox)==32 && offsetof(DualMailbox,waiting)==8 && offsetof(DualData,serial)==20,"Pane mailbox ABI");
extern DWORD WINAPI lx_pane_worker(void *);
extern int lx_pane_submit(DualMailbox *,LPTHREAD_START_ROUTINE,DualData *);
extern DualData *lx_pane_receive(DualMailbox *,int);
static volatile LONG dualSerial;
static int dualLoading;
static const WCHAR *dualPath(void) { return dualData ? dualData->path : NULL; }
_Static_assert(sizeof(DualData)==65568 && offsetof(DualData,count)==8 && offsetof(DualData,watch)==24,"PaneData layout");
extern void lx_pane_dispose(DualData *);
static void dualFree(DualData *d){lx_pane_dispose(d);}
extern int __cdecl lx_pane_compare(const void *,const void *);
extern int lx_pane_read(DualData *,const WCHAR *,size_t,LONG,int,HANDLE *);
extern int lx_pane_path(const WCHAR *,size_t,WCHAR *,size_t);
int lx_pane_active(LONG serial){return serial==dualSerial;}
void lx_pane_sort(DualData *d){qsort(d->rows,d->count,sizeof *d->rows,lx_pane_compare);}
void lx_pane_scan_native(DualData *d)
{
    d->failed=lx_pane_read(d,d->path,wcslen(d->path)+1,d->serial,d->hidden,&d->watch);
}

static void dualCancel(void)
{
    InterlockedIncrement(&dualSerial);
    lx_pane_receive(&dualMail,1);
    dualLoading=0;
}
extern void lx_pane_load_path(const WCHAR *,size_t);
int lx_pane_begin(DualData *d)
{
    d->hidden=flags&1;
    dualCancel();
    d->serial=dualSerial;
    dualLoading=lx_pane_submit(&dualMail,lx_pane_worker,d);
    return dualLoading;
}
int lx_pane_batch(int right)
{
    FileBatch b={.list=right?list:dualList,.rows=right?view:dualData->rows,
                 .visible=right?visible:dualData->count,
                 .source=right?cwd:dualPath(),.target=right?dualPath():cwd};
    return selectionCommand(&b,right?1:2);
}

typedef struct {
    HWND host,table,address,up,refresh,close,toLeft,toRight,left,owner;
    const WCHAR *cwd,*path;
    HANDLE watch;
    int busy, loading, changed, dpi;
} PaneWindow;
_Static_assert(sizeof(PaneWindow)==120 && offsetof(DualData,path)==32 &&
    offsetof(DualData,failed)==16 && offsetof(Row,name)==28 && offsetof(Row,attr)==16 &&
    offsetof(NMITEMACTIVATE,iItem)==24 && offsetof(LVITEMW,iImage)==36, "Pane ABI");

extern LRESULT CALLBACK lx_win_pane(HWND,UINT,WPARAM,LPARAM);
extern void lx_pane_toggle_ui(const WCHAR *,WNDPROC,const WCHAR *,const WCHAR *,const WCHAR *);
extern void lx_pane_split(HWND,HWND,int,int,int,int,int);
extern int lx_pane_keys(MSG *);
static void dualToggle(void) { lx_pane_toggle_ui(L"VeyndirSideFolder",lx_win_pane,L"↑",L"↻",L"×"); }
static void dualLayout(int x,int y,int w,int h) { lx_pane_split(list,dualHost,x,y,w,h,dpi); }
static int dualKey(MSG *m) { return dualHost && lx_pane_keys(m); }
void lx_pane_state(PaneWindow *p)
{
    *p=(PaneWindow){dualHost,dualList,dualAddr,dualButtons[0],dualButtons[1],dualButtons[2],
                    dualButtons[3],dualButtons[4],list,win,cwd,dualPath(),dualData?dualData->watch:NULL,
                    busy,dualLoading,dualData && dualData->hidden!=(flags&1),dpi};
}
void lx_pane_attach(const PaneWindow *p)
{
    dualHost=p->host;dualList=p->table;dualAddr=p->address;
    dualButtons[0]=p->up;dualButtons[1]=p->refresh;dualButtons[2]=p->close;
    dualButtons[3]=p->toLeft;dualButtons[4]=p->toRight;
}
void lx_pane_layout(void){layout();}
void lx_pane_load(const WCHAR *path){lx_pane_load_path(path?path:L"",path?wcslen(path)+1:1);}
void lx_pane_load_buffer(const WCHAR *path){lx_pane_load_path(path?path:L"",path?wcslen(path)+1:1);}
void lx_pane_toggle(void){dualToggle();}
void lx_pane_drop(void)
{
    dualCancel();
    dualFree(dualData);
    dualData=NULL;
    dualHost=dualList=dualAddr=NULL;
}
DualData *lx_pane_take(void)
{
    DualData *d=lx_pane_receive(&dualMail,0);
    if(d) dualLoading=0;
    return d;
}
int lx_pane_replace(DualData *d)
{
    if(d->failed){dualFree(d);return -1;}
    dualFree(dualData);
    dualData=d;
    return d->count;
}
Row *lx_pane_row(int i){return dualData && i>=0 && i<dualData->count ? dualData->rows[i] : NULL;}
void lx_pane_format(WCHAR *dest,int capacity,U size)
{
    WCHAR value[48];pretty(size,value);StringCchCopyW(dest,capacity,value);
}
int lx_pane_picked(WCHAR *path)
{
    int i=selected();
    return i>=0 && i<visible && (view[i]->attr&DIR) && SUCCEEDED(join(path,cwd,view[i]->name));
}
