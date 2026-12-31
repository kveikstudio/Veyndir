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
extern int lx_undo_unchanged(int,const BY_HANDLE_FILE_INFORMATION *,const BY_HANDLE_FILE_INFORMATION *);
extern int lx_undo_transfer(U,int,UINT);
extern U lx_undo_apply(U,int *);
_Static_assert(UN_RENAME == 0 && UN_MKDIR == 1 && UN_COPY == 2 && UN_MOVE == 3 && UN_BIN == 4, "Blood UndoKind");
_Static_assert(sizeof(BY_HANDLE_FILE_INFORMATION) == 13*sizeof(DWORD) && DIR == 16 && LINK == 1024, "Blood UndoStamp");
static int canUndo(void)
{
    return undoCount != 0;
}

static void undoRelease(UndoStep *s)
{
    while (s)
    {
        UndoStep *next = s->next;
        free(s->original);
        free(s->current);
        if (s->binItem)
            IShellItem_Release(s->binItem);
        free(s);
        s = next;
    }
}

static void undoPush(UndoStep *batch)
{
    if (!batch)
        return;
    U retired = lx_undo_push(undoHistory, ARRAYSIZE(undoHistory), &undoCount, (U)batch);
    undoRelease((UndoStep *)retired);
    InvalidateRect(win, NULL, FALSE);
}

// OPEN_REPARSE_POINT avoids traversing symlinks or downloading file contents.
static int undoStamp(const WCHAR *path, BY_HANDLE_FILE_INFORMATION *info)
{
    HANDLE f = CreateFileW(path, FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return 0;
    int ok = GetFileInformationByHandle(f, info) && (info->nFileIndexHigh || info->nFileIndexLow);
    CloseHandle(f);
    return ok;
}

static int undoUnchanged(const UndoStep *s)
{
    BY_HANDLE_FILE_INFORMATION now;
    return undoStamp(s->current,&now) && lx_undo_unchanged(s->kind,&s->stamp,&now);
}

static UndoStep *undoRecord(enum UndoKind kind, const WCHAR *from, const WCHAR *to, IShellItem *bin)
{
    UndoStep *s = calloc(1, sizeof *s);
    if (!s)
        return NULL;
    s->kind = kind;
    if ((from && !(s->original = _wcsdup(from))) || (to && (!(s->current = _wcsdup(to)) || !undoStamp(to, &s->stamp))))
    {
        undoRelease(s);
        return NULL;
    }
    if (bin)
    {
        IShellItem_AddRef(bin);
        s->binItem = bin;
    }
    return s;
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
// The native transfer context owns COM references for one shell operation.
// Blood plans and queues the transaction, then visits each completed sink.
typedef struct
{
    ConflictPlan plan;
    IFileOperation *op;
    IShellItem *dest;
    UndoSink **sinks;
    UndoStep *batch;
    enum UndoKind kind;
    WCHAR **source;
    UINT count;
    int track;
    BYTE *doneFlags;
} UndoTransfer;

int lx_undo_plan(U job)
{
    UndoTransfer *t = (UndoTransfer *)job;
    if (!conflictBuild(&t->plan,t->source,t->count,t->kind == UN_MOVE))
        return 0;
    int choice = t->plan.countConflicts ? conflictChoose(&t->plan) : 1;
    if (choice < 1)
        return choice;
    UndoStep guard = {.kind = UN_MOVE, .current = undoDestination(), .stamp = t->plan.destination};
    return undoUnchanged(&guard) ? choice : 0;
}

int lx_undo_open(U job)
{
    UndoTransfer *t = (UndoTransfer *)job;
    return SUCCEEDED(undoFileOp(&t->op,t->kind == UN_BIN)) &&
           (t->kind == UN_BIN || SUCCEEDED(undoItem(undoDestination(),&t->dest)));
}

int lx_undo_collision(U job, UINT i)
{
    UndoTransfer *t = (UndoTransfer *)job;
    return t->plan.entries[i].alternate != NULL;
}

int lx_undo_queue(U job, UINT i)
{
    UndoTransfer *t = (UndoTransfer *)job;
    const WCHAR *renameTo = NULL;
    if (t->kind != UN_BIN)
    {
        ConflictEntry *e = &t->plan.entries[i];
        if (!conflictReady(e))
            return 0;
        renameTo = e->alternate;
    }
    IShellItem *item = NULL;
    if (!t->source[i] || !(t->sinks[i] = undoSink()) || FAILED(undoItem(t->source[i],&item)))
        return 0;
    IFileOperationProgressSink *sink = &t->sinks[i]->iface;
    HRESULT hr;
    if (t->kind == UN_BIN)
        hr = IFileOperation_DeleteItem(t->op,item,sink);
    else if (t->kind == UN_COPY)
        hr = IFileOperation_CopyItem(t->op,item,t->dest,renameTo,sink);
    else
        hr = IFileOperation_MoveItem(t->op,item,t->dest,renameTo,sink);
    IShellItem_Release(item);
    return SUCCEEDED(hr);
}

int lx_undo_perform(U job)
{
    return undoPerform(((UndoTransfer *)job)->op);
}

// 0 skipped or failed, 1 completed, -1 completed without an undo record.
int lx_undo_collect(U job, UINT i)
{
    UndoTransfer *t = (UndoTransfer *)job;
    UndoSink *sink = t->sinks[i];
    if (!sink || !sink->completed)
        return 0;
    if (t->doneFlags)
        t->doneFlags[i] = 1;
    if (!t->track)
        return 1;
    UndoStep *record = NULL;
    if (t->kind == UN_BIN)
        record = undoRecord(t->kind,t->source[i],NULL,sink->result);
    else
    {
        WCHAR *target = NULL;
        if (SUCCEEDED(IShellItem_GetDisplayName(sink->result,SIGDN_FILESYSPATH,&target)))
        {
            if (lstrcmpW(t->source[i],target))
                record = undoRecord(t->kind,t->source[i],target,NULL);
            CoTaskMemFree(target);
        }
    }
    if (!record)
    {
        undoMissingCount++;
        return -1;
    }
    record->next = t->batch;
    t->batch = record;
    return 1;
}

// 1 complete, 2 partial or skipped, 0 failure, -1 cancelled in the preview.
static int undoBatchDetailed(enum UndoKind kind, WCHAR **source, UINT countItems, int track, BYTE *doneFlags)
{
    undoMissingCount = 0;
    if (doneFlags)
        memset(doneFlags,0,countItems);
    UndoTransfer t = {.kind=kind,.source=source,.count=countItems,.track=track,.doneFlags=doneFlags};
    if (!countItems || !source || !(t.sinks = calloc(countItems,sizeof *t.sinks)))
        return 0;
    int result = lx_undo_transfer((U)&t,kind,countItems);
    undoPush(t.batch);
    if (t.op)
        IFileOperation_Release(t.op);
    if (t.dest)
        IShellItem_Release(t.dest);
    for (UINT i=0; i<countItems; i++)
        if (t.sinks[i])
            uRelease(&t.sinks[i]->iface);
    free(t.sinks);
    conflictFree(&t.plan);
    return result;
}

static int undoBatch(enum UndoKind kind, WCHAR **source, UINT countItems, int track)
{
    return undoBatchDetailed(kind, source, countItems, track, NULL) == 1;
}

static void recycleSelection(void)
{
    if (busy)
        return;
    int n = ListView_GetSelectedCount(list);
    if (!n)
        return;
    WCHAR question[300];
    fmt(question, UI(137), n, n == 1 ? L"" : pluralSuffix());
    if (MessageBoxW(win, question, L"Veyndir", MB_YESNO | MB_DEFBUTTON2 | MB_ICONQUESTION) != IDYES)
        return;
    busy = 1;
    WCHAR **paths = calloc(n, sizeof *paths);
    int k = 0;
    if (paths)
    {
        for (int i = selected(); i >= 0 && i < visible && k < n; i = ListView_GetNextItem(list, i, LVNI_SELECTED))
        {
            WCHAR path[N];
            if (FAILED(join(path, cwd, view[i]->name)) || !(paths[k] = _wcsdup(path)))
                break;
            k++;
        }
    }
    if (k != n || !undoBatch(UN_BIN, paths, n, 1))
        issue(UI(139));
    for (int i = 0; i < k; i++)
        free(paths[i]);
    free(paths);
    busy = 0;
    post(4);
}

static void pasteSelection(void)
{
    if (busy)
        return;
    // Leave virtual files and non-file clipboard formats to their native handlers.
    if (!IsClipboardFormatAvailable(CF_HDROP))
    {
        shell("paste");
        return;
    }
    if (!OpenClipboard(win))
    {
        issue(UI(140));
        return;
    }
    HDROP h = (HDROP)GetClipboardData(CF_HDROP);
    UINT n = h ? DragQueryFileW(h, 0xffffffff, NULL, 0) : 0;
    enum UndoKind kind = UN_COPY;
    HANDLE pref = GetClipboardData(RegisterClipboardFormatW(CFSTR_PREFERREDDROPEFFECT));
    if (pref && GlobalSize(pref) >= sizeof(DWORD))
    {
        DWORD *effect = (DWORD *)GlobalLock(pref);
        if (effect)
        {
            if ((*effect & DROPEFFECT_MOVE) && !(*effect & DROPEFFECT_COPY))
                kind = UN_MOVE;
            GlobalUnlock(pref);
        }
    }
    WCHAR **paths = calloc(n, sizeof *paths);
    UINT i = 0;
    if (paths)
        for (; i < n; i++)
        {
            UINT size = DragQueryFileW(h, i, NULL, 0);
            if (!size || size >= N || !(paths[i] = calloc(size + 1, sizeof(WCHAR))) ||
                DragQueryFileW(h, i, paths[i], size + 1) != size)
                break;
        }
    CloseClipboard();
    busy = 1;
    BYTE *results = calloc(n, 1);
    int outcome = i == n && n && results ? undoBatchDetailed(kind, paths, n, 1, results) : 0;
    if (outcome == 0)
        issue(UI(141));
    if (outcome == 2)
    {
        UINT done = 0;
        for (UINT k = 0; k < n; k++)
            done += results[k] != 0;
        WCHAR summary[320];
        fmt(summary, UI(142), done, n, n - done,
            undoMissingCount ? UI(143) : L"");
        MessageBoxW(win, summary, UI(144), MB_ICONINFORMATION);
    }
    free(results);
    if (paths)
    {
        for (UINT k = 0; k < n; k++)
            free(paths[k]);
        free(paths);
    }
    busy = 0;
    if (outcome > 0)
        post(4);
}

static int undoRestore(UndoStep *s)
{
    // Never merge or overwrite on restore. A racing name collision is resolved
    // by the shell's RENAMEONCOLLISION rather than by replacing user data.
    if (GetFileAttributesW(s->original) != INVALID_FILE_ATTRIBUTES || GetLastError() != ERROR_FILE_NOT_FOUND)
        return 0;
    WCHAR *parent = _wcsdup(s->original);
    if (!parent)
        return 0;
    WCHAR *leaf = wcsrchr(parent, L'\\');
    if (!leaf)
    {
        free(parent);
        return 0;
    }
    const WCHAR *name = s->original + (leaf - parent) + 1;
    if (leaf == parent + 2 && parent[1] == ':')
        leaf++;
    *leaf = 0;
    IFileOperation *op = NULL;
    IShellItem *dest = NULL, *src = NULL;
    UndoSink *sink = undoSink();
    int ok = 0;
    if (!sink || FAILED(undoFileOp(&op, 0)) || FAILED(undoItem(parent, &dest)))
        goto end;
    if (s->binItem)
    {
        src = s->binItem;
        IShellItem_AddRef(src);
    }
    else if (FAILED(undoItem(s->current, &src)))
        goto end;
    if (SUCCEEDED(IFileOperation_MoveItem(op, src, dest, name, &sink->iface)))
    {
        undoPerform(op);
        ok = sink->completed;
    }
end:
    if (op)
        IFileOperation_Release(op);
    if (dest)
        IShellItem_Release(dest);
    if (src)
        IShellItem_Release(src);
    if (sink)
        uRelease(&sink->iface);
    free(parent);
    return ok;
}

U lx_undo_next(U handle) { return (U)((UndoStep *)handle)->next; }
int lx_undo_folder(U handle) { return !!(((UndoStep *)handle)->stamp.dwFileAttributes & DIR); }
int lx_undo_kind(U handle) { return ((UndoStep *)handle)->kind; }
int lx_undo_check(U handle) { return undoUnchanged((UndoStep *)handle); }
int lx_undo_restore(U handle) { return undoRestore((UndoStep *)handle); }
int lx_undo_empty(U handle) { return RemoveDirectoryW(((UndoStep *)handle)->current); }
int lx_undo_recycle(U handle) { return undoBatch(UN_BIN,&((UndoStep *)handle)->current,1,0); }
int lx_undo_move(U handle)
{
    UndoStep *s = (UndoStep *)handle;
    if (MoveFileExW(s->current,s->original,0))
        return 1;
    return GetLastError() == ERROR_NOT_SAME_DEVICE ? -1 : 0;
}

U lx_undo_consume(U handle)
{
    UndoStep *s = (UndoStep *)handle, *next = s->next;
    s->next = NULL;
    undoRelease(s);
    return (U)next;
}

int lx_undo_confirm(U handle, UINT n, UINT folders)
{
    const UndoStep *s = (UndoStep *)handle;
    WCHAR msg[1024];
    const WCHAR *op[] = {UI(146),UI(147),UI(148),UI(149),UI(150)};
    fmt(msg, UI(151), op[s->kind], n, n == 1 ? L"" : pluralSuffix(),
        s->current ? s->current : s->original,
        s->kind == UN_COPY ? (folders ? UI(152) : UI(153)) : L"");
    return MessageBoxW(win,msg,UI(154),
                       MB_YESNO | MB_ICONQUESTION | (s->kind == UN_COPY ? MB_DEFBUTTON2 : 0)) == IDYES;
}

int lx_undo_discard(void)
{
    return MessageBoxW(win,UI(155),L"Veyndir",MB_YESNO | MB_DEFBUTTON2 | MB_ICONWARNING) == IDYES;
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
