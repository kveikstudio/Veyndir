#pragma once
// The entire plan lives only while the dialog is open. Do not retain Row
// pointers: a background sort or a view refresh may run in the modal loop.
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

// One borrowed UTF-16 call per preview row. The UI owns every buffer.
extern int lx_rename_valid(const WCHAR *name,size_t n);
extern int lx_rename_make(const WCHAR *name,size_t n,int folder,unsigned number,
                          const WCHAR *pattern,size_t np,const WCHAR *find,size_t nf,
                          const WCHAR *replacement,size_t nr,WCHAR *target,size_t capacity);

static int rnValid(const WCHAR *name)
{
    return lx_rename_valid(name,wcslen(name));
}
static int rnMake(RnItem *e,int i,const WCHAR *pattern,const WCHAR *find,const WCHAR *replace)
{
    return lx_rename_make(e->leaf,wcslen(e->leaf),!!(e->stamp.dwFileAttributes&DIR),(unsigned)i+1,
                          pattern,wcslen(pattern),find,wcslen(find),replace,wcslen(replace),
                          e->target,ARRAYSIZE(e->target));
}
static int __cdecl rnOrder(const void *a,const void *b)
{
    return conflictCompare((*(RnItem *const*)a)->target,(*(RnItem *const*)b)->target);
}
static void rnBuild(RnPlan *p,const WCHAR *pattern,const WCHAR *find,const WCHAR *replace)
{
    WCHAR path[N];
    p->errors=p->changed=0;
    for(int i=0;i<p->n;i++) {
        RnItem *e=p->items+i;
        p->order[i]=e;
        e->problem=NULL;
        if(!rnMake(e,i,pattern,find,replace)) e->problem=UI(443);
        else if(wcscmp(e->target,e->leaf)) {
            if(FAILED(join(path,p->folder,e->target)) || !conflictAbsent(path)) e->problem=UI(444);
            else p->changed++;
        }
    }
    qsort(p->order,p->n,sizeof(*p->order),rnOrder);
    for(int i=1;i<p->n;i++)
        if(!rnOrder(&p->order[i-1],&p->order[i])) p->order[i-1]->problem=p->order[i]->problem=UI(445);
    for(int i=0;i<p->n;i++) if(p->items[i].problem) p->errors++;
}
// Bind each rename to the actual selected file. ReplaceIfExists remains FALSE,
// including if another process creates a target after the last preflight.
static int rnMove(RnItem *e,UndoStep *s)
{
    return lx_bound_change(s->original,wcslen(s->original)+1,s->current,wcslen(s->current),
                           UN_RENAME,&e->stamp,&s->stamp)==1;
}
static int rnCommit(RnPlan *p)
{
    if(p->errors) return 0;
    WCHAR path[N];
    int done=0;
    UndoStep *batch=NULL;
    for(int i=0;i<p->n;i++) {
        RnItem *e=p->items+i;
        if(!wcscmp(e->leaf,e->target)) continue;
        if(FAILED(join(path,p->folder,e->leaf))) break;
        UndoStep *s=undoRecord(UN_RENAME,path,NULL,NULL);
        if(!s) break;
        if(FAILED(join(path,p->folder,e->target)) || !(s->current=_wcsdup(path)) || !rnMove(e,s)) {
            undoRelease(s);
            break;
        }
        s->next=batch;
        batch=s;
        done++;
    }
    undoPush(batch);
    return done;
}
// Blood builds the controls and handles the modal loop. Keep the native
// ABI for the virtual list, localized format strings and filesystem plan.
extern LRESULT CALLBACK lx_rename_proc(HWND,UINT,WPARAM,LPARAM);
extern int lx_rename_dialog(HWND,const WCHAR *,WNDPROC,RnPlan *,int *,int);
int lx_rename_preview(RnPlan *p,const WCHAR *pattern,const WCHAR *find,const WCHAR *replace,WCHAR *label)
{
    rnBuild(p,pattern,find,replace);
    if(p->errors) StringCchPrintfW(label,128,UI(446),p->errors,p->n);
    else StringCchPrintfW(label,128,UI(447),p->changed,p->n);
    return p->changed && !p->errors;
}
void lx_rename_finish(RnPlan *p,int result)
{
    p->close=result;
}
int lx_rename_notify(RnPlan *p,NMHDR *nm)
{
    if(nm->code!=LVN_GETDISPINFOW) return 0;
    LVITEMW *item=&((NMLVDISPINFOW*)nm)->item;
    if((item->mask&LVIF_TEXT) && (UINT)item->iItem<(UINT)p->n) {
        RnItem *e=p->items+item->iItem;
        const WCHAR *note=e->problem?e->problem:wcscmp(e->leaf,e->target)?UI(448):UI(449);
        StringCchCopyW(item->pszText,item->cchTextMax,item->iSubItem==0?e->leaf:item->iSubItem==1?e->target:note);
    }
    return 1;
}
static void renameOpen(void)
{
    if(busy) return;
    if(searchMode || !ListView_GetSelectedCount(list)) {
        issue(UI(457));
        return;
    }
    busy=1;
    RnPlan p={0};
    cp(p.folder,cwd);
    p.n=ListView_GetSelectedCount(list);
    p.items=calloc(p.n,sizeof(*p.items));
    p.order=calloc(p.n,sizeof(*p.order));
    WCHAR path[N];
    int i=-1;
    int opened=0;
    if(p.items && p.order) {
        for(int k=0;k<p.n;k++) {
            i=ListView_GetNextItem(list,i,LVNI_SELECTED);
            RnItem *e=p.items+k;
            if(i<0 || i>=visible || !rnValid(view[i]->name) || !(e->leaf=_wcsdup(view[i]->name)) ||
               FAILED(join(path,p.folder,e->leaf)) || !undoStamp(path,&e->stamp)) goto finish;
        }
        opened=lx_rename_dialog(win,L"VeyndirBatchRename",lx_rename_proc,&p,&p.close,p.n);
    }
finish:
    if(opened) {
        if(p.close>0) {
            int done=rnCommit(&p);
            if(done!=p.changed) {
                WCHAR note[256];
                fmt(note,UI(458),
                    done,p.changed,done?UI(459):L"");
                issue(note);
            }
            post(4);
        }
    } else issue(UI(460));
    if(p.items) for(int k=0;k<p.n;k++) free(p.items[k].leaf);
    free(p.items);
    free(p.order);
    busy=0;
}
