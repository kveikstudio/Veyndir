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

static void abDrop(ArBrowser *b)
{
    if(InterlockedDecrement(&b->refs)) return;
    for(int i=0;i<b->count;i++) free(b->items[i].path);
    free(b->items);
    free(b->rows);
    free(b);
}
static int abCompare(const void *p,const void *q)
{
    return wcscmp(((const ArNode*)p)->path,((const ArNode*)q)->path);
}
static DWORD WINAPI abRead(void *data)
{
    ArBrowser *b=data;
    void *a=arOpen(b->source), *e=NULL;
    WCHAR clean[N];
    int cap=0,rc=0,seen=0;
    size_t bytesUsed=0;
    if(!a) b->failed=1;
    while(a && !b->stop && (rc=ar.read_next_header(a,&e))==0) {
        if(++seen>100000) break;
        unsigned t=ar.entry_filetype(e);
        size_t units;
        if((t!=LX_AR_DIR && t!=LX_AR_FILE) || ar.entry_hardlink_w(e) || ar.entry_symlink_w(e) ||
            (units=arNormalize(clean,N,ar.entry_pathname_w(e),t==LX_AR_DIR))<=1) {
            b->incomplete=1;
            continue;
        }
        bytesUsed+=units*sizeof(WCHAR);
        if(bytesUsed>12*1024*1024) break;
        if(cap==b->count) {
            cap=cap?cap*2:128;
            ArNode *tmp=realloc(b->items,cap*sizeof *tmp);
            if(!tmp) break;
            b->items=tmp;
        }
        WCHAR *name=_wcsdup(clean);
        if(!name) break;
        b->items[b->count++]=(ArNode){name,ar.entry_size(e),!!ar.entry_is_encrypted(e),(uint16_t)(units-1)};
    }
    if(a) ar.read_free(a);
    if(rc!=1) b->incomplete=1;
    if(rc<0 && !b->count)b->failed=1;
    if(!b->stop && b->count) {
        qsort(b->items,b->count,sizeof *b->items,abCompare);
        b->rows=calloc(b->count,sizeof *b->rows);
        if(!b->rows) b->failed=1;
    }
    InterlockedExchange(&b->ready,1);
    abDrop(b);
    return 0;
}
static int abRows(ArBrowser *b)
{
    int len=(int)wcslen(b->prefix);
    b->shown=0;
    for(int pass=1;pass>=0;pass--) {
        for(int i=0;i<b->count;i++) {
            ArNode *item=&b->items[i];
            ArNode *prev=b->shown ? b->rows[b->shown-1].item : NULL;
            int n=lx_archive_row(item->path,item->length,b->prefix,len,
                                 prev?prev->path:NULL,prev?prev->length:0,pass);
            if(n) b->rows[b->shown++]=(ArRow){item,n,pass};
        }
    }
    return b->shown;
}
int lx_ab_rows(ArBrowser *b){return abRows(b);}
_Static_assert(offsetof(ArBrowser,refs)==56,"ArchiveControls");
_Static_assert(offsetof(MINMAXINFO,ptMinTrackSize)==24,"minimum track");
_Static_assert(offsetof(NMITEMACTIVATE,iItem)==24,"activate");
extern LRESULT CALLBACK lx_win_ar_browser(HWND,UINT,WPARAM,LPARAM);
extern HWND lx_ab_frame(HWND,const WCHAR*,WNDPROC,const WCHAR*,void*);
extern void lx_ab_action(ArBrowser*,int);
extern void lx_modal_begin(HWND,HWND,HWND);
extern void lx_modal_end(HWND,HWND,HWND);
static void abAction(ArBrowser *b,int command){lx_ab_action(b,command);}
const WCHAR *lx_ab_source(ArBrowser *b){return b->source;}
int lx_ab_external(ArBrowser *b){return arOfferExternal(b->source);}
int lx_ab_ready(ArBrowser *b)
{
    if(!InterlockedCompareExchange(&b->ready,0,0)) return 0;
    if(!b->failed) return 1;
    int type=archiveType(b->source);
    return type==AR_7Z || type==AR_RAR ? -2:-1;
}
void lx_ab_summary(ArBrowser *b)
{
    SetWindowTextW(b->where,*b->prefix?b->prefix:PathFindFileNameW(b->source));
    EnableWindow(b->up,!!*b->prefix);
    EnableWindow(b->all,b->count>0);
    WCHAR info[200];
    fmt(info,UI(476),b->shown,b->incomplete?UI(477):UI(478));
    SetWindowTextW(b->info,info);
}
int lx_ab_navigate(ArBrowser *b,int idx,int cmd)
{
    if(!b->rows)return 0;
    if(cmd==1) {
        size_t n=wcslen(b->prefix);
        if(!n)return 0;
        b->prefix[lx_archive_parent(b->prefix,n)]=0;
        return 1;
    }
    if(cmd==3)return 2;
    if(idx<0 || idx>=b->shown)return 0;
    ArRow *r=&b->rows[idx];
    if(cmd==0 && r->folder) {
        StringCchCopyNW(b->prefix,N,r->item->path,wcslen(b->prefix)+r->length);
        return 1;
    }
    return 2;
}
int lx_ab_extract(ArBrowser *b,int idx)
{
    if(idx>=b->shown || b->job)return 0;
    LxArchiveJob *job=calloc(1,sizeof *job);
    if(!job)return 0;
    cp(job->source,b->source);
    if(idx>=0){
        ArRow *r=&b->rows[idx];
        size_t n=wcslen(b->prefix)+r->length;
        job->selection=calloc(n+1,sizeof(WCHAR));
        if(!job->selection){free(job);return 0;}
        StringCchCopyNW(job->selection,n+1,r->item->path,n);
    }
    b->job=job;
    return 1;
}
void lx_ab_cell(ArBrowser *b,int row,int column,WCHAR *dest,int capacity)
{
    if(row<0 || row>=b->shown)return;
    ArRow *r=&b->rows[row];
    WCHAR text[260]=L"";
    if(!column)StringCchCopyNW(text,260,r->item->path+wcslen(b->prefix),r->length-r->folder);
    else if(column==1)cp(text,r->folder?UI(19):r->item->locked?UI(488):UI(177));
    else if(!r->folder && r->item->size>=0)pretty(r->item->size,text);
    StringCchCopyW(dest,capacity,text);
}
static void archiveBrowse(const WCHAR *path)
{
    DWORD attr=GetFileAttributesW(path);
    if(attr==INVALID_FILE_ATTRIBUTES || (attr&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))) {
        issue(UI(489));
        return;
    }
    ArBrowser *b=calloc(1,sizeof *b);
    if(!b) return;
    b->refs=1;
    cp(b->source,path);
    WCHAR title[350];
    fmt(title,L"%s   ·   Veyndir",PathFindFileNameW(path));
    HWND h=lx_ab_frame(win,L"VeyndirArchiveFolders",lx_win_ar_browser,title,b);
    if(!h) { abDrop(b); return; }
    InterlockedIncrement(&b->refs);
    HANDLE thread=CreateThread(NULL,0,abRead,b,0,NULL);
    if(!thread) { abDrop(b); DestroyWindow(h); abDrop(b); issue(UI(492)); return; }
    CloseHandle(thread);
    busy++;
    lx_modal_begin(win,h,NULL);
    SetTimer(h,1,45,NULL);
    lx_dialog(D_BROWSER,h,b->lv,b);
    InterlockedExchange(&b->stop,1);
    lx_modal_end(win,h,list);
    busy--;
    if(b->job) arStart(b->job);
    abDrop(b);
}
