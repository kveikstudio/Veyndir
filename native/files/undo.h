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
extern int lx_undo_apply(U *,size_t,U *);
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

// The COM vtable uses native SDK types. Blood owns the per-source result
// reference and rejects the shell's permanent-delete fallback.
typedef struct {
    IFileOperationProgressSink iface;
    LONG refs;
    IShellItem *result;
} UndoSink;
typedef IFileOperationProgressSink *UndoProgress;
typedef IShellItem *UndoItem;
_Static_assert(sizeof(UndoSink)==24 && offsetof(UndoSink,refs)==8 && offsetof(UndoSink,result)==16,
               "Blood progress sink");
_Static_assert(TSF_DELETE_RECYCLE_IF_POSSIBLE==0x80 &&
    (FOF_NO_CONNECTED_ELEMENTS|FOFX_EARLYFAILURE|FOF_NOERRORUI)==0x102400 &&
    (FOFX_RECYCLEONDELETE|FOF_ALLOWUNDO|FOF_WANTNUKEWARNING)==0x84040 &&
    (FOF_RENAMEONCOLLISION|FOFX_PRESERVEFILEEXTENSIONS)==0x200008,"Blood shell flags");

extern HRESULT STDMETHODCALLTYPE lx_sink_query(UndoProgress,REFIID,void **);
static ULONG STDMETHODCALLTYPE sinkAdd(UndoProgress p){return InterlockedIncrement(&((UndoSink *)p)->refs);}
extern ULONG STDMETHODCALLTYPE lx_sink_release(UndoProgress);
extern HRESULT STDMETHODCALLTYPE lx_sink_start(UndoProgress);
extern HRESULT STDMETHODCALLTYPE lx_sink_finish(UndoProgress,HRESULT);
extern HRESULT STDMETHODCALLTYPE lx_sink_rename(UndoProgress,DWORD,UndoItem,LPCWSTR);
extern HRESULT STDMETHODCALLTYPE lx_sink_renamed(UndoProgress,DWORD,UndoItem,LPCWSTR,HRESULT,UndoItem);
extern HRESULT STDMETHODCALLTYPE lx_sink_move(UndoProgress,DWORD,UndoItem,UndoItem,LPCWSTR);
extern HRESULT STDMETHODCALLTYPE lx_sink_moved(UndoProgress,DWORD,UndoItem,UndoItem,LPCWSTR,HRESULT,UndoItem);
extern HRESULT STDMETHODCALLTYPE lx_sink_delete(UndoProgress,DWORD,UndoItem);
extern HRESULT STDMETHODCALLTYPE lx_sink_deleted(UndoProgress,DWORD,UndoItem,HRESULT,UndoItem);
extern HRESULT STDMETHODCALLTYPE lx_sink_created(UndoProgress,DWORD,UndoItem,LPCWSTR,LPCWSTR,DWORD,HRESULT,UndoItem);
extern HRESULT STDMETHODCALLTYPE lx_sink_progress(UndoProgress,UINT,UINT);
static IFileOperationProgressSinkVtbl undoVtbl = {
    lx_sink_query, sinkAdd, lx_sink_release, lx_sink_start, lx_sink_finish,
    lx_sink_rename, lx_sink_renamed, lx_sink_move, lx_sink_moved, lx_sink_move,
    lx_sink_moved, lx_sink_delete, lx_sink_deleted, lx_sink_rename, lx_sink_created,
    lx_sink_progress, lx_sink_start, lx_sink_start, lx_sink_start
};
U lx_sink_table(void){return (U)&undoVtbl;}
ULONG lx_sink_drop(UndoSink *s){return InterlockedDecrement(&s->refs);}
int lx_sink_supports(REFIID iid){return IsEqualIID(iid,&IID_IUnknown)||IsEqualIID(iid,&IID_IFileOperationProgressSink);}

#include "conflict.h"
static int undoMissingCount;
_Static_assert(offsetof(IUnknownVtbl,AddRef)==8 && offsetof(IUnknownVtbl,Release)==16 &&
    offsetof(IShellItemVtbl,GetDisplayName)==5*8 && (DWORD)SIGDN_FILESYSPATH==0x80058000 &&
    offsetof(IFileOperationVtbl,SetOperationFlags)==5*8 && offsetof(IFileOperationVtbl,SetOwnerWindow)==9*8 &&
    offsetof(IFileOperationVtbl,MoveItem)==14*8 && offsetof(IFileOperationVtbl,CopyItem)==16*8 &&
    offsetof(IFileOperationVtbl,DeleteItem)==18*8 && offsetof(IFileOperationVtbl,PerformOperations)==21*8 &&
    offsetof(IFileOperationVtbl,GetAnyOperationsAborted)==22*8,"Blood shell COM layout");
void lx_undo_commit(U p){undoPush((UndoStep *)p);}
U lx_undo_class(void){return (U)&CLSID_FileOperation;}
U lx_undo_interface(void){return (U)&IID_IFileOperation;}
U lx_undo_shell_id(void){return (U)&IID_IShellItem;}
HWND lx_undo_owner(void){return conflictOwner();}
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
_Static_assert(sizeof(FileBatch)==64 && offsetof(FileBatch,visible)==16 && offsetof(FileBatch,source)==24 &&
    offsetof(FileBatch,paths)==40 && offsetof(FileBatch,results)==48 && offsetof(FileBatch,used)==60 &&
    offsetof(Row,name)==28,"Blood selection layout");
extern int lx_undo_prompt(HWND,const WCHAR *,const WCHAR *,int,int);
#ifdef VEYNDIR_CONFLICT_TEST
// The storage harness intercepts MessageBoxW for unattended confirmation.
#define lx_undo_prompt(owner,body,caption,destructive,warning) (MessageBoxW(owner,body,caption,MB_YESNO)==IDYES)
#endif
extern int lx_undo_clip_put(WCHAR *,size_t,size_t,const WCHAR *,size_t);
int lx_batch_confirm(UINT n)
{
    WCHAR question[300];
    fmt(question,UI(137),n,n==1?L"":pluralSuffix());
    return lx_undo_prompt(win,question,L"Veyndir",1,0);
}
int lx_clip_put(WCHAR *block,size_t capacity,size_t pos,const WCHAR *text,size_t units)
{
    return lx_undo_clip_put(block,capacity,pos,text,units);
}
extern int lx_batch_run(FileBatch *,int,UINT,UINT *);
int lx_batch_target(FileBatch *b,int kind,UINT n)
{
    const WCHAR *saved=undoTarget;
    undoTarget=b->target;
    int outcome=undoBatchDetailed(kind,b->paths,n,1,b->results);
    undoTarget=saved;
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
    if(busy)return;
    if(!canUndo()){SetWindowTextW(status,UI(145));return;}
    busy=1;
    if(lx_undo_apply(undoHistory,ARRAYSIZE(undoHistory),&undoCount))post(4);
    busy=0;
}
