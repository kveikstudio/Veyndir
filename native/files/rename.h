#pragma once
// Only the stack frame remains native. Blood owns both dynamic arrays and
// their copies of the file names. No Row survives the modal message loop.
typedef struct {
    WCHAR *leaf, target[256];
    const WCHAR *problem;
    BY_HANDLE_FILE_INFORMATION stamp;
} RnItem;
typedef struct {
    RnItem *items, **order;
    int n, changed, errors, close;
    WCHAR folder[N];
} RnPlan;
_Static_assert(sizeof(RnItem)==584 && offsetof(RnItem,target)==8 &&
    offsetof(RnItem,problem)==520 && offsetof(RnItem,stamp)==528 &&
    offsetof(RnPlan,order)==8 && offsetof(RnPlan,n)==16 && offsetof(RnPlan,changed)==20 &&
    offsetof(RnPlan,errors)==24 && offsetof(RnPlan,close)==28 && offsetof(RnPlan,folder)==32,
    "Batch rename plan layout");

// Convert borrowed NUL-terminated inputs to Blood slices at the namespace boundary.
extern int lx_rename_valid(const WCHAR *,size_t);
extern int lx_rename_make(const WCHAR *,size_t,int,unsigned,const WCHAR *,size_t,
                          const WCHAR *,size_t,const WCHAR *,size_t,WCHAR *,size_t);
int lx_rn_valid(const WCHAR *name){return lx_rename_valid(name,wcslen(name));}
int lx_rn_make(RnItem *e,unsigned number,const WCHAR *pattern,const WCHAR *find,const WCHAR *replace)
{
    return lx_rename_make(e->leaf,wcslen(e->leaf),!!(e->stamp.dwFileAttributes&DIR),number,
                          pattern,wcslen(pattern),find,wcslen(find),replace,wcslen(replace),
                          e->target,ARRAYSIZE(e->target));
}
#define rnMove lx_rn_move
int lx_rn_move(RnItem *e,UndoStep *s)
{
    return lx_bound_change(s->original,wcslen(s->original)+1,s->current,wcslen(s->current),
                           UN_RENAME,&e->stamp,&s->stamp)==1;
}
UndoStep *lx_rn_step(WCHAR *path){return undoRecord(UN_RENAME,path,NULL,NULL);}
void lx_rn_push(UndoStep *batch){undoPush(batch);}
void lx_rn_label(WCHAR *label,int id,int amount,int count){StringCchPrintfW(label,128,UI(id),amount,count);}
void lx_rn_partial(int done,int changed)
{
    WCHAR note[256];
    fmt(note,UI(458),done,changed,done?UI(459):L"");
    issue(note);
}
extern LRESULT CALLBACK lx_rename_proc(HWND,UINT,WPARAM,LPARAM);
extern int lx_rename_dialog(HWND,const WCHAR *,WNDPROC,RnPlan *,int *,int);
int lx_rn_dialog(RnPlan *p)
{
    return lx_rename_dialog(win,L"VeyndirBatchRename",lx_rename_proc,p,&p->close,p->n);
}
extern void lx_rn_open(RnPlan *,HWND);
static void renameOpen(void)
{
    if(busy) return;
    busy=1;
    RnPlan p={0};
    cp(p.folder,cwd);
    lx_rn_open(&p,win);
    busy=0;
}
