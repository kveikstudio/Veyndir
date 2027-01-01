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

#define rnMove lx_rn_move
int lx_rn_move(RnItem *e,UndoStep *s)
{
    return lx_bound_change(s->original,wcslen(s->original)+1,s->current,wcslen(s->current),
                           UN_RENAME,&e->stamp,&s->stamp)==1;
}
UndoStep *lx_rn_step(WCHAR *path){return undoRecord(UN_RENAME,path,NULL,NULL);}

void lx_rn_label(WCHAR *label,int id,int amount,int count){StringCchPrintfW(label,128,UI(id),amount,count);}
void lx_rn_partial(int done,int changed,const WCHAR *suffix)
{
    WCHAR note[256];
    fmt(note,UI(458),done,changed,suffix?suffix:L"");
    issue(note);
}
extern LRESULT CALLBACK lx_rename_proc(HWND,UINT,WPARAM,LPARAM);
extern void lx_rn_open(RnPlan *,HWND,const WCHAR *,WNDPROC,const WCHAR *,int *);
static void renameOpen(void)
{
    RnPlan plan={0};
    lx_rn_open(&plan,win,L"VeyndirBatchRename",lx_rename_proc,cwd,&busy);
}
