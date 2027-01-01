// Session-only inverse operations. One batch per user gesture, no permanent
// deletion of files. The shell reports the actual destination after collisions.
#pragma once
static void shell(const char *verb);

enum UndoKind
{
    UN_RENAME,
    UN_MKDIR,
    UN_COPY,
    UN_MOVE,
    UN_BIN
};
typedef struct UndoStep
{
    struct UndoStep *next;
    enum UndoKind kind;
    WCHAR *original, *current;
    IShellItem *binItem;
    BY_HANDLE_FILE_INFORMATION stamp;
} UndoStep;

// Opaque handles lent to Blood. Only the shell owns the allocations.
static U undoHistory[32], undoCount;
extern U lx_undo_push(U *,size_t,U *,U);
extern int lx_stamp(const WCHAR *,size_t,BY_HANDLE_FILE_INFORMATION *);
extern int lx_stamp_matches(const WCHAR *,size_t,int,const BY_HANDLE_FILE_INFORMATION *);
extern int lx_bound_change(const WCHAR *,size_t,const WCHAR *,size_t,int,
                           const BY_HANDLE_FILE_INFORMATION *,BY_HANDLE_FILE_INFORMATION *);
_Static_assert(offsetof(FILE_RENAME_INFO,FileNameLength)==16 && offsetof(FILE_RENAME_INFO,FileName)==20 &&
               sizeof(FILE_RENAME_INFO)==24 && FileRenameInfo==3 && FileDispositionInfo==4,
               "Blood file information layout");
extern int lx_undo_transfer(U,U,U,U,int,UINT,int,int *);
extern U lx_undo_record(int,U,U,U);
extern void lx_undo_free(U);
_Static_assert(sizeof(UndoStep)==96 && offsetof(UndoStep,kind)==8 && offsetof(UndoStep,original)==16 &&
    offsetof(UndoStep,current)==24 && offsetof(UndoStep,binItem)==32 && offsetof(UndoStep,stamp)==40,"UndoStep ABI");
extern U lx_undo_apply(U,int *);
_Static_assert(UN_RENAME == 0 && UN_MKDIR == 1 && UN_COPY == 2 && UN_MOVE == 3 && UN_BIN == 4, "Blood UndoKind");
_Static_assert(sizeof(BY_HANDLE_FILE_INFORMATION) == 13*sizeof(DWORD) && DIR == 16 && LINK == 1024, "Blood UndoStamp");
static int canUndo(void)
{
    return undoCount != 0;
}

static void undoRelease(UndoStep *s)
{
    if(s) lx_undo_free((U)s);
}

static void undoPush(UndoStep *batch)
{
    if (!batch)
        return;
    U retired = lx_undo_push(undoHistory, ARRAYSIZE(undoHistory), &undoCount, (U)batch);
    undoRelease((UndoStep *)retired);
    InvalidateRect(win, NULL, FALSE);
}

static int undoStamp(const WCHAR *path, BY_HANDLE_FILE_INFORMATION *info)
{
    return path && lx_stamp(path,wcslen(path)+1,info);
}
static int undoUnchanged(const UndoStep *s)
{
    return s->current && lx_stamp_matches(s->current,wcslen(s->current)+1,s->kind,&s->stamp);
}

static UndoStep *undoRecord(enum UndoKind kind, const WCHAR *from, const WCHAR *to, IShellItem *bin)
{
    return (UndoStep *)lx_undo_record(kind,(U)from,(U)to,(U)bin);
}

static void rememberRename(const WCHAR *from, const WCHAR *to)
{
    undoPush(undoRecord(UN_RENAME, from, to, NULL));
}
static void rememberNew(const WCHAR *path)
{
    undoPush(undoRecord(UN_MKDIR, NULL, path, NULL));
}

// Per-source progress sink: a transaction may be partially cancelled.
// Record only the successfully completed items with a concrete target.
typedef struct
{
    IFileOperationProgressSink iface;
    LONG refs;
    IShellItem *result;
    int completed;
} UndoSink;

static ULONG STDMETHODCALLTYPE uAdd(IFileOperationProgressSink *p)
{
    return InterlockedIncrement(&((UndoSink *)p)->refs);
}
static ULONG STDMETHODCALLTYPE uRelease(IFileOperationProgressSink *p)
{
    UndoSink *s = (UndoSink *)p;
    LONG refs = InterlockedDecrement(&s->refs);
    if (!refs)
    {
        if (s->result)
            IShellItem_Release(s->result);
        free(s);
    }
    return refs;
}
static HRESULT STDMETHODCALLTYPE uQuery(IFileOperationProgressSink *p, REFIID iid, void **out)
{
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (!IsEqualIID(iid, &IID_IUnknown) && !IsEqualIID(iid, &IID_IFileOperationProgressSink))
        return E_NOINTERFACE;
    *out = p;
    uAdd(p);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE uStart(IFileOperationProgressSink *p)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE uFinish(IFileOperationProgressSink *p, HRESULT hr)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE uPreRename(IFileOperationProgressSink *p, DWORD f, IShellItem *i, LPCWSTR n)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE uPostRename(IFileOperationProgressSink *p, DWORD f, IShellItem *i, LPCWSTR n,
                                             HRESULT hr, IShellItem *r)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE uPreMove(IFileOperationProgressSink *p, DWORD f, IShellItem *i, IShellItem *d,
                                          LPCWSTR n)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE uPostMove(IFileOperationProgressSink *p, DWORD f, IShellItem *i, IShellItem *d,
                                           LPCWSTR n, HRESULT hr, IShellItem *r)
{
    UndoSink *s = (UndoSink *)p;
    if (SUCCEEDED(hr) && r && !s->result)
    {
        IShellItem_AddRef(r);
        s->result = r;
        s->completed = 1;
    }
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE uPreDelete(IFileOperationProgressSink *p, DWORD f, IShellItem *i)
{
    // Refuse the fallback to permanent deletion, including on network shares.
    return (f & TSF_DELETE_RECYCLE_IF_POSSIBLE) ? S_OK : E_ABORT;
}
static HRESULT STDMETHODCALLTYPE uPostDelete(IFileOperationProgressSink *p, DWORD f, IShellItem *i, HRESULT hr,
                                             IShellItem *r)
{
    return uPostMove(p, f, i, NULL, NULL, hr, r);
}
static HRESULT STDMETHODCALLTYPE uPreNew(IFileOperationProgressSink *p, DWORD f, IShellItem *i, LPCWSTR n)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE uPostNew(IFileOperationProgressSink *p, DWORD f, IShellItem *i, LPCWSTR n, LPCWSTR t,
                                          DWORD a, HRESULT hr, IShellItem *r)
{
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE uProgress(IFileOperationProgressSink *p, UINT t, UINT done)
{
    return S_OK;
}
static IFileOperationProgressSinkVtbl undoVtbl = {
    uQuery,    uAdd,       uRelease,    uStart,  uFinish,  uPreRename, uPostRename, uPreMove, uPostMove, uPreMove,
    uPostMove, uPreDelete, uPostDelete, uPreNew, uPostNew, uProgress,  uStart,      uStart,   uStart};
static UndoSink *undoSink(void)
{
    UndoSink *s = calloc(1, sizeof *s);
    if (s)
    {
        s->iface.lpVtbl = &undoVtbl;
        s->refs = 1;
    }
    return s;
}

#include "conflict.h"
static HRESULT undoFileOp(IFileOperation **op, int recycling)
{
    HRESULT hr = CoCreateInstance(&CLSID_FileOperation, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOperation, (void **)op);
    if (FAILED(hr))
        return hr;
    DWORD options = FOF_NO_CONNECTED_ELEMENTS | FOFX_EARLYFAILURE | FOF_NOERRORUI;
    if (recycling)
        options |= FOFX_RECYCLEONDELETE | FOF_ALLOWUNDO | FOF_WANTNUKEWARNING;
    else
        options |= FOF_RENAMEONCOLLISION | FOFX_PRESERVEFILEEXTENSIONS;
    hr = IFileOperation_SetOwnerWindow(*op, conflictOwner());
    if (SUCCEEDED(hr))
        hr = IFileOperation_SetOperationFlags(*op, options);
    return hr;
}

static HRESULT undoItem(const WCHAR *path, IShellItem **out)
{
    return SHCreateItemFromParsingName(path, NULL, &IID_IShellItem, (void **)out);
}
static int undoPerform(IFileOperation *op)
{
    BOOL aborted = TRUE;
    return SUCCEEDED(IFileOperation_PerformOperations(op)) &&
           SUCCEEDED(IFileOperation_GetAnyOperationsAborted(op, &aborted)) && !aborted;
}

static int undoMissingCount;
// Only COM vtable calls and the conflict dialog need native glue. Blood
// owns the transaction, lifetime of references and partial result handling.
void lx_undo_retain(U p) { IUnknown_AddRef((IUnknown *)p); }
void lx_undo_release(U p) { IUnknown_Release((IUnknown *)p); }
void lx_undo_commit(U p) { undoPush((UndoStep *)p); }
U lx_undo_sink(void) { return (U)undoSink(); }
U lx_undo_result(U p) {
    UndoSink *sink=(UndoSink *)p;
    return sink->completed ? (U)sink->result : 0;
}
U lx_undo_name(U item) {
    WCHAR *name=NULL;
    if(FAILED(IShellItem_GetDisplayName((IShellItem *)item,SIGDN_FILESYSPATH,&name)))return 0;
    return (U)name;
}
U lx_undo_item(U path) {
    IShellItem *item=NULL;
    return path && SUCCEEDED(undoItem((const WCHAR *)path,&item)) ? (U)item : 0;
}
U lx_undo_op(int recycling) {
    IFileOperation *op=NULL;
    if(SUCCEEDED(undoFileOp(&op,recycling)))return (U)op;
    if(op)IFileOperation_Release(op);
    return 0;
}
int lx_undo_plan(U context,U source,UINT countItems,int moving) {
    ConflictPlan *plan=(ConflictPlan *)context;
    if(!conflictBuild(plan,(WCHAR **)source,countItems,moving))return 0;
    int choice=plan->countConflicts ? conflictChoose(plan) : 1;
    if(choice<1)return choice;
    UndoStep guard={.kind=UN_MOVE,.current=undoDestination(),.stamp=plan->destination};
    return undoUnchanged(&guard) ? choice : 0;
}
int lx_undo_collision(U context,UINT index) {
    return ((ConflictPlan *)context)->entries[index].alternate!=NULL;
}
int lx_undo_ready(U context,UINT index,U *name) {
    ConflictEntry *e=&((ConflictPlan *)context)->entries[index];
    *name=(U)e->alternate;
    return conflictReady(e);
}
int lx_undo_queue(U operation,int kind,U source,U destination,U name,U progress) {
    IFileOperation *op=(IFileOperation *)operation;
    IShellItem *item=(IShellItem *)source,*dest=(IShellItem *)destination;
    IFileOperationProgressSink *sink=(IFileOperationProgressSink *)progress;
    if(kind==UN_BIN)return SUCCEEDED(IFileOperation_DeleteItem(op,item,sink));
    if(kind==UN_COPY)return SUCCEEDED(IFileOperation_CopyItem(op,item,dest,(const WCHAR *)name,sink));
    return kind==UN_MOVE && SUCCEEDED(IFileOperation_MoveItem(op,item,dest,(const WCHAR *)name,sink));
}
int lx_undo_perform(U op) { return undoPerform((IFileOperation *)op); }

static int undoBatchDetailed(enum UndoKind kind,WCHAR **source,UINT countItems,int track,BYTE *doneFlags)
{
    ConflictPlan plan={0};
    undoMissingCount=0;
    if(doneFlags)memset(doneFlags,0,countItems);
    int status=lx_undo_transfer((U)&plan,(U)source,(U)undoDestination(),(U)doneFlags,kind,countItems,track,&undoMissingCount);
    conflictFree(&plan);
    return status;
}

static int undoBatch(enum UndoKind kind, WCHAR **source, UINT countItems, int track)
{
    return undoBatchDetailed(kind, source, countItems, track, NULL) == 1;
}

// The same borrowed control and row array can describe either pane.
// Keep ownership of shell strings and results local to one UI command.
typedef struct {
    HWND list;
    Row **rows;
    int visible;
    const WCHAR *source,*target;
    WCHAR **paths;
    BYTE *results;
    UINT capacity,used;
} FileBatch;
extern int lx_selection(FileBatch *,int,HWND,HWND,int,int);
int lx_batch_prepare(FileBatch *b,UINT countItems)
{
    b->capacity=countItems;
    b->paths=calloc(countItems,sizeof *b->paths);
    b->results=calloc(countItems,1);
    return b->paths && b->results;
}
int lx_batch_add(FileBatch *b,const WCHAR *path)
{
    if(b->used>=b->capacity || !(b->paths[b->used]=_wcsdup(path)))return 0;
    b->used++;
    return 1;
}
int lx_batch_path(FileBatch *b,int previous,WCHAR *path)
{
    if(previous==-2)return SUCCEEDED(StringCchCopyW(path,N,b->source))?0:-1;
    int i=ListView_GetNextItem(b->list,previous,LVNI_SELECTED);
    if(i<0 || i>=b->visible || FAILED(join(path,b->source,b->rows[i]->name)))return -1;
    return i;
}
extern int lx_undo_prompt(HWND,const WCHAR *,const WCHAR *,int,int);
#ifdef VEYNDIR_CONFLICT_TEST
// The storage harness intercepts MessageBoxW for unattended confirmation.
#define lx_undo_prompt(owner,body,caption,destructive,warning) (MessageBoxW(owner,body,caption,MB_YESNO)==IDYES)
#endif
extern DWORD lx_undo_effect(void);
extern int lx_undo_clip_put(WCHAR *,size_t,size_t,const WCHAR *,size_t);
int lx_batch_confirm(UINT n)
{
    WCHAR question[300];
    fmt(question,UI(137),n,n==1?L"":pluralSuffix());
    return lx_undo_prompt(win,question,L"Veyndir",1,0);
}
DWORD lx_drop_effect(void) { return lx_undo_effect(); }
int lx_clip_put(WCHAR *block,size_t capacity,size_t pos,const WCHAR *text,size_t units)
{
    return lx_undo_clip_put(block,capacity,pos,text,units);
}
int lx_batch_run(FileBatch *b,int kind,UINT n,UINT *done)
{
    if(!n || b->used!=n)return 0;
    const WCHAR *saved=undoTarget;
    undoTarget=b->target;
    int outcome=undoBatchDetailed(kind,b->paths,n,1,b->results);
    undoTarget=saved;
    *done=0;
    if(outcome==2)for(UINT i=0;i<n;i++)*done+=b->results[i]!=0;
    return outcome;
}
void lx_batch_partial(FileBatch *b,UINT n,UINT done)
{
    WCHAR info[320];
    if(b->target)fmt(info,UI(421),done,n,undoMissingCount?UI(422):L"");
    else fmt(info,UI(142),done,n,n-done,undoMissingCount?UI(143):L"");
    MessageBoxW(win,info,b->target?UI(423):UI(144),MB_ICONINFORMATION);
}
static int selectionCommand(FileBatch *b,int code)
{
    if(busy)return 0;
    busy=1;
    int same=b->target && !lstrcmpiW(b->source,b->target);
    int status=lx_selection(b,code,win,b->list,searchMode,same);
    while(b->used)free(b->paths[--b->used]);
    free(b->paths);
    free(b->results);
    b->paths=NULL;
    b->results=NULL;
    busy=0;
    if(status==-2)shell("paste");
    if(status>0)issue(UI(status));
    return status==-1 || status==139;
}
static void mainSelection(int code)
{
    FileBatch b={.list=list,.rows=view,.visible=visible,.source=cwd};
    if(selectionCommand(&b,code))post(4);
}

int lx_undo_check(U handle) { return undoUnchanged((UndoStep *)handle); }
int lx_undo_recycle(U handle) { return undoBatch(UN_BIN,&((UndoStep *)handle)->current,1,0); }
int lx_undo_inverse(U handle)
{
    UndoStep *s = (UndoStep *)handle;
    BY_HANDLE_FILE_INFORMATION now;
    const WCHAR *target = s->original ? s->original : L"";
    return lx_bound_change(s->current,wcslen(s->current)+1,target,wcslen(target),s->kind,&s->stamp,&now);
}

int lx_undo_confirm(U handle, UINT n, UINT folders)
{
    const UndoStep *s = (UndoStep *)handle;
    WCHAR msg[1024];
    const WCHAR *op[] = {UI(146),UI(147),UI(148),UI(149),UI(150)};
    fmt(msg, UI(151), op[s->kind], n, n == 1 ? L"" : pluralSuffix(),
        s->current ? s->current : s->original,
        s->kind == UN_COPY ? (folders ? UI(152) : UI(153)) : L"");
    return lx_undo_prompt(win,msg,UI(154),s->kind==UN_COPY,0);
}

int lx_undo_discard(void)
{
    return lx_undo_prompt(win,UI(155),L"Veyndir",1,1);
}

static void undoLast(void)
{
    if (busy)
        return;
    if (!canUndo())
    {
        SetWindowTextW(status,UI(145));
        return;
    }
    busy = 1;
    U *top = &undoHistory[undoCount - 1];
    int refresh = 0;
    *top = lx_undo_apply(*top,&refresh);
    if (!*top)
        undoCount--;
    if (refresh)
        post(4);
    busy = 0;
}
