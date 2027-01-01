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
static void dualFree(DualData *d)
{
    if (!d) return;
    if (d->watch && d->watch!=INVALID_HANDLE_VALUE) FindCloseChangeNotification(d->watch);
    for (int i=0;i<d->count;i++) free(d->rows[i]);
    free(d->rows);
    free(d);
}
static int __cdecl dualSort(const void *x,const void *y)
{
    const Row *a=*(Row *const *)x,*b=*(Row *const *)y;
    if ((a->attr ^ b->attr)&DIR) return (a->attr&DIR)?-1:1;
    return StrCmpLogicalW(a->name,b->name);
}
extern int lx_pane_read(DualData *,const WCHAR *,size_t,LONG,int,HANDLE *);
extern int lx_pane_path(const WCHAR *,size_t,WCHAR *,size_t);
int lx_pane_active(LONG serial){return serial==dualSerial;}
void lx_pane_sort(DualData *d){qsort(d->rows,d->count,sizeof *d->rows,dualSort);}
int lx_pane_append(DualData *d,const WIN32_FIND_DATAW *f,int grow)
{
    if(grow){
        Row **p=realloc(d->rows,(size_t)grow*sizeof *p);
        if(!p)return 0;
        d->rows=p;
    }
    Row *r=calloc(1,sizeof *r+sizeof(WCHAR)*wcslen(f->cFileName));
    if(!r)return 0;
    r->attr=f->dwFileAttributes;
    r->bytes=bytes(f);
    wcscpy(r->name,f->cFileName);
    d->rows[d->count++]=r;
    return 1;
}
void lx_pane_scan_native(DualData *d)
{
    d->failed=lx_pane_read(d,d->path,wcslen(d->path)+1,d->serial,d->hidden,&d->watch);
}
void lx_pane_dispose(DualData *d){dualFree(d);}
static void dualCancel(void)
{
    InterlockedIncrement(&dualSerial);
    lx_pane_receive(&dualMail,1);
    dualLoading=0;
}
static void dualLoad(const WCHAR *path)
{
    if(!path){issue(UI(411));return;}
    DualData *d=calloc(1,sizeof *d);
    int error=d ? lx_pane_path(path,wcslen(path)+1,d->path,N) : 412;
    if(error){free(d);issue(UI(error));return;}
    d->hidden=flags&1;
    dualCancel();
    d->serial=dualSerial;
    dualLoading=lx_pane_submit(&dualMail,lx_pane_worker,d);
    if (!dualLoading) { dualFree(d); issue(UI(413)); return; }
    SetWindowTextW(dualAddr,path);
    SetTimer(dualHost,1,25,NULL);
}
static void dualTransfer(int right)
{
    if(busy || dualLoading || !dualData)return;
    FileBatch b={.list=right?list:dualList,.rows=right?view:dualData->rows,
                 .visible=right?visible:dualData->count,
                 .source=right?cwd:dualPath(),.target=right?dualPath():cwd};
    if(selectionCommand(&b,right?1:2)){
        if(right)dualLoad(dualPath());
        else post(4);
    }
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
void lx_pane_load(const WCHAR *path){dualLoad(path);}
void lx_pane_load_buffer(const WCHAR *path){dualLoad(path);}
void lx_pane_toggle(void){dualToggle();}
void lx_pane_transfer(int right){dualTransfer(right);}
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
