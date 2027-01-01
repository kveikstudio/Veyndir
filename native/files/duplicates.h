#pragma once
#include <wincrypt.h>

// All state is allocated on demand. A worker first lists metadata and opens only
// files whose size occurs more than once. SHA-256 narrows the candidate set;
// only byte-for-byte matches appear in the read-only list.
#define DUP_MAX_RESULTS 4096
#define DUP_CHUNK 65536
typedef struct {
    WCHAR *path;
    U size,id;
    BYTE digest[32];
} DupFile;
typedef struct { WCHAR *path; U size; int group; } DupRow;
typedef struct {
    HWND h,edit,button,info,table;
    HANDLE thread;
    int closing,padding;
    volatile LONG stop,files,hashed,skipped,shown,groups,limited,error,phase;
    DupFile *all;
    WCHAR path[N];
    BYTE left[DUP_CHUNK],right[DUP_CHUNK];
    DupRow rows[DUP_MAX_RESULTS];
} DupScan;
CHECK_SEARCH_STATE(DupScan);

static BOOL dupAllowed(DWORD a)
{
    return a!=INVALID_FILE_ATTRIBUTES &&
        !(a&(LINK|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS));
}
extern void lx_dup_paths(DupScan *,WCHAR *,size_t);
void lx_dup_full(DupScan *d){InterlockedExchange(&d->limited,1);}
int lx_dup_candidate(DupScan *d,const WCHAR *path,U size,int grow)
{
    if(grow){
        DupFile *p=realloc(d->all,(size_t)grow*sizeof *p);
        if(!p){InterlockedExchange(&d->error,1);return 0;}
        d->all=p;
    }
    WCHAR *name=_wcsdup(path);
    if(!name){InterlockedExchange(&d->error,1);return 0;}
    d->all[d->files]=(DupFile){.path=name,.size=size};
    InterlockedIncrement(&d->files);
    return 1;
}
static int dupSizeOrder(const void *a,const void *b)
{
    U x=((const DupFile*)a)->size,y=((const DupFile*)b)->size;
    return (y>x)-(y<x);
}
static int dupHashOrder(const void *a,const void *b)
{
    const DupFile *x=a,*y=b;
    int order=memcmp(x->digest,y->digest,32);
    if(order)return order;
    return (x->id>y->id)-(x->id<y->id);
}
_Static_assert(CALG_SHA_256==0x800c && HP_HASHVAL==2 && PROV_RSA_AES==24 &&
    (CRYPT_VERIFYCONTEXT|CRYPT_SILENT)==0xf0000040 && offsetof(BY_HANDLE_FILE_INFORMATION,nFileIndexHigh)==44,
    "Blood duplicate provider ABI");
extern void lx_duplicates(DupScan *,int,int,BYTE *,size_t,BYTE *,size_t);
int lx_dup_stopped(DupScan *d) { return d->stop || d->error || d->limited==2; }
void lx_dup_skip(DupScan *d,int count) { InterlockedExchangeAdd(&d->skipped,count); }
void lx_dup_limit(DupScan *d) { InterlockedExchange(&d->limited,2); }
void lx_dup_order_sizes(DupScan *d)
{
    InterlockedExchange(&d->phase,1);
    qsort(d->all,d->files,sizeof *d->all,dupSizeOrder);
}
U lx_dup_size(DupScan *d,int i) { return d->all[i].size; }
void lx_dup_error(DupScan *d){InterlockedExchange(&d->error,1);}
void lx_dup_commit(DupScan *d,int i,int slot,U id,const BYTE *digest)
{
    d->all[i].id=id;
    memcpy(d->all[i].digest,digest,32);
    if(i!=slot){
        DupFile tmp=d->all[slot];d->all[slot]=d->all[i];d->all[i]=tmp;
    }
    InterlockedIncrement(&d->hashed);
}
void lx_dup_order_hashes(DupScan *d,int start,int count)
{
    qsort(d->all+start,count,sizeof *d->all,dupHashOrder);
}
int lx_dup_equal_hash(DupScan *d,int a,int b)
{
    return !memcmp(d->all[a].digest,d->all[b].digest,32);
}
U lx_dup_identity(DupScan *d,int i) { return d->all[i].id; }
HANDLE lx_dup_open(DupScan *d,int i)
{
    return CreateFileW(d->all[i].path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL,NULL);
}
int lx_dup_bytes(const BYTE *a,const BYTE *b,DWORD n){return n<=DUP_CHUNK && !memcmp(a,b,n);}
void lx_dup_publish(DupScan *d,int first,int other,int group)
{
    LONG next=d->shown;
    if(first>=0){
        InterlockedExchange(&d->groups,group);
        d->rows[next++]=(DupRow){d->all[first].path,d->all[first].size,group};
        d->all[first].path=NULL;
    }
    d->rows[next++]=(DupRow){d->all[other].path,d->all[other].size,group};
    d->all[other].path=NULL;
    // Publish only fully initialized rows. UI owns them until close.
    InterlockedExchange(&d->shown,next);
}
static DWORD WINAPI dupWorker(void *arg)
{
    DupScan *d=arg;
    SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_BEGIN);
    exposeCloudMetadata();
    lx_dup_paths(d,d->path,N);
    lx_duplicates(d,d->files,DUP_MAX_RESULTS,d->left,DUP_CHUNK,d->right,DUP_CHUNK);
    for(int i=0;i<d->files;i++)free(d->all[i].path);
    free(d->all);d->all=NULL;
    return 0;
}

int lx_dup_tick(DupScan *d,int done)
{
    LONG count=InterlockedCompareExchange(&d->shown,0,0);
    if(ListView_GetItemCount(d->table)!=count)
        ListView_SetItemCountEx(d->table,count,LVSICF_NOSCROLL|LVSICF_NOINVALIDATEALL);
    WCHAR info[512];
    const WCHAR *state=done ? d->error?UI(635):d->stop?UI(164):d->limited?UI(163):count?UI(165):UI(637)
                            : d->stop?UI(638):d->phase?UI(633):UI(632);
    fmt(info,UI(634),state,d->files,d->hashed,d->groups,count,d->skipped);
    SetWindowTextW(d->info,info);
    return count;
}
const WCHAR *lx_dup_path(DupScan *d,int index)
{
    if((UINT)index>=(UINT)d->shown)return NULL;
    const WCHAR *path=d->rows[index].path;
    return dupAllowed(GetFileAttributesW(path))?path:NULL;
}
void lx_dup_display(DupScan *d,int index,int column,WCHAR *dest,int capacity)
{
    if((UINT)index>=(UINT)d->shown)return;
    DupRow *row=&d->rows[index];
    WCHAR value[48];
    if(column==0)fmt(value,L"%d",row->group);
    else if(column==1)pretty(row->size,value);
    StringCchCopyW(dest,capacity,column==2?row->path:value);
}
static void duplicatesOpen(void)
{
    if(cwd[1]!=':' || GetDriveTypeW((WCHAR[]){cwd[0],':','\\',0})!=DRIVE_FIXED ||
       !dupAllowed(GetFileAttributesW(cwd))){issue(UI(636));return;}
    DupScan *d=calloc(1,sizeof *d);
    if(!d){issue(UI(635));return;}
    cp(d->path,cwd);
    HWND h=d->h=lx_window_popup(win,L"VeyndirDuplicates",lx_win_search,630,996,576,NULL,0,
        WS_EX_DLGMODALFRAME,WS_POPUP|WS_CAPTION|WS_SYSMENU,0,NULL);
    if(!h){free(d);issue(UI(635));return;}
    SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)d);
    SearchControls ui={0};
    if(!lx_search_controls(h,cwd,&ui)){DestroyWindow(h);free(d);issue(UI(635));return;}
    d->table=ui.table;d->button=ui.button;d->info=ui.info;
    if(!d->table || !d->button || !SetTimer(h,1,100,NULL) || !(d->thread=CreateThread(NULL,0,dupWorker,d,0,NULL))){
        DestroyWindow(h);free(d);issue(UI(635));return;
    }
    int was=busy;busy=1;
    lx_modal_begin(win,h,d->table);
    lx_dialog(D_SEARCH,h,d->button,NULL);
    if(d->thread){InterlockedExchange(&d->stop,1);CancelSynchronousIo(d->thread);WaitForSingleObject(d->thread,INFINITE);CloseHandle(d->thread);}
    lx_modal_end(win,h,list);busy=was;
    for(int i=0;i<d->shown;i++)free(d->rows[i].path);
    free(d);
}
