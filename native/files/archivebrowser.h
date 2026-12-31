#pragma once
// Lazy archive browser. Keep names and sizes, never materialise file contents on open.
// Rows reference a sorted array of normalised paths, including implicit subfolders.
extern size_t lx_archive_parent(const WCHAR *,size_t);
extern int lx_archive_row(const WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t,int);
// Cache the length alongside the encrypted flag without growing ArNode.
typedef struct { WCHAR *path; int64_t size; uint16_t locked,length; } ArNode;
typedef struct { ArNode *item; int length,folder; } ArRow;
typedef struct {
    volatile LONG refs,stop,ready;
    WCHAR source[N], prefix[N];
    ArNode *items;
    ArRow *rows;
    int count, shown, incomplete, failed;
    HWND h,lv,where,info,up,extract,all;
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
static void abRows(ArBrowser *b)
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
}
static void abRefresh(ArBrowser *b)
{
    ListView_SetItemCount(b->lv,0);
    abRows(b);
    SetWindowTextW(b->where,*b->prefix?b->prefix:PathFindFileNameW(b->source));
    EnableWindow(b->up,!!*b->prefix);
    EnableWindow(b->extract,b->shown>0);
    EnableWindow(b->all,b->count>0);
    ListView_SetItemCount(b->lv,b->shown);
    if(b->shown) {
        ListView_SetItemState(b->lv,0,LVIS_SELECTED|LVIS_FOCUSED,LVIS_SELECTED|LVIS_FOCUSED);
        ListView_EnsureVisible(b->lv,0,FALSE);
    }
    WCHAR info[200];
    fmt(info,UI(476),b->shown,b->incomplete?UI(477):
        UI(478));
    SetWindowTextW(b->info,info);
    SetFocus(b->lv);
}
static void abAction(ArBrowser *b,int cmd)
{
    if(b->ready && b->failed && cmd==3){
        if(arOfferExternal(b->source))DestroyWindow(b->h);
        return;
    }
    if(!b->ready || b->failed || !b->rows) return;
    if(cmd==1) {
        size_t n=wcslen(b->prefix);
        if(!n) return;
        b->prefix[lx_archive_parent(b->prefix,n)]=0;
        abRefresh(b);
        return;
    }
    int idx=ListView_GetNextItem(b->lv,-1,LVNI_SELECTED);
    ArRow *r=idx>=0 && idx<b->shown ? &b->rows[idx] : NULL;
    if(!r && cmd!=3) return;
    int n=cmd!=3?(int)wcslen(b->prefix)+r->length:0;
    if(cmd==0 && r->folder) {
        StringCchCopyNW(b->prefix,N,r->item->path,n);
        abRefresh(b);
        return;
    }
    if(MessageBoxW(b->h,cmd==3?UI(480):
        UI(481),
        UI(482),MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES) return;
    LxArchiveJob *job=calloc(1,sizeof *job);
    if(!job) return;
    cp(job->source,b->source);
    if(cmd!=3) {
        job->selection=calloc(n+1,sizeof(WCHAR));
        if(!job->selection) { free(job); return; }
        StringCchCopyNW(job->selection,n+1,r->item->path,n);
    }
    b->job=job;
    DestroyWindow(b->h);
}
static HWND abControl(HWND h,const WCHAR *cls,const WCHAR *s,DWORD style,int id)
{
    HWND c=CreateWindowExW(0,cls,s,WS_CHILD|WS_VISIBLE|style,0,0,0,0,h,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    SendMessageW(c,WM_SETFONT,(WPARAM)font,FALSE);
    return c;
}
static LRESULT CALLBACK abProc(HWND h,UINT m,WPARAM w,LPARAM l)
{
    if(m==WM_CTLCOLORSTATIC || m==WM_CTLCOLOREDIT){
        SetTextColor((HDC)w,ink);SetBkColor((HDC)w,surface);return (LRESULT)white;
    }
    if(m==WM_ERASEBKGND){RECT r;GetClientRect(h,&r);FillRect((HDC)w,&r,white);return 1;}
    ArBrowser *b=(ArBrowser*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(m==WM_CREATE) {
        b=((CREATESTRUCTW*)l)->lpCreateParams;
        SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)b);
        b->h=h;
        b->up=abControl(h,L"BUTTON",UI(483),WS_TABSTOP|WS_DISABLED,1);
        b->where=abControl(h,L"STATIC",PathFindFileNameW(b->source),SS_PATHELLIPSIS|SS_NOPREFIX|SS_CENTERIMAGE,0);
        b->info=abControl(h,L"STATIC",UI(484),SS_CENTERIMAGE|SS_ENDELLIPSIS,0);
        b->extract=abControl(h,L"BUTTON",UI(485),WS_TABSTOP|WS_DISABLED,2);
        b->all=abControl(h,L"BUTTON",UI(486),WS_TABSTOP|WS_DISABLED,3);
        b->lv=abControl(h,WC_LISTVIEWW,L"",LVS_REPORT|LVS_OWNERDATA|LVS_SINGLESEL|LVS_SHOWSELALWAYS|WS_TABSTOP,4);
        if(!b->lv) return -1;
        themeWindow(h);
    ListView_SetExtendedListViewStyle(b->lv,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
        const WCHAR *titles[]={UI(205),UI(206),UI(289)};
        for(int i=0;i<3;i++) {
            LVCOLUMNW col={.mask=LVCF_TEXT|LVCF_WIDTH,.cx=px(126),.pszText=(WCHAR*)titles[i]};
            ListView_InsertColumn(b->lv,i,&col);
        }
        return 0;
    }
    if(!b) return DefWindowProcW(h,m,w,l);
    switch(m) {
    case WM_GETMINMAXINFO:
        ((MINMAXINFO*)l)->ptMinTrackSize=(POINT){px(600),px(300)};return 0;
    case WM_SIZE: {
        int x=LOWORD(l),y=HIWORD(l);
        MoveWindow(b->up,px(12),px(10),px(99),px(30),TRUE);
        MoveWindow(b->where,px(124),px(10),x-px(136),px(30),TRUE);
        MoveWindow(b->lv,px(12),px(50),x-px(24),y-px(103),TRUE);
        ListView_SetColumnWidth(b->lv,0,max(px(120),x-px(300)));
        MoveWindow(b->info,px(12),y-px(43),x-px(352),px(32),TRUE);
        MoveWindow(b->extract,x-px(330),y-px(43),px(167),px(32),TRUE);
        MoveWindow(b->all,x-px(155),y-px(43),px(143),px(32),TRUE);
        return 0;
    }
    case WM_TIMER:
        if(b->ready) {
            KillTimer(h,1);
            if(b->failed) {
                SetWindowTextW(b->info,UI(487));
                int type=archiveType(b->source);
                if(type==AR_7Z || type==AR_RAR){
                    EnableWindow(b->all,TRUE); SetWindowTextW(b->all,L"7-Zip…");
                }
            }
            else abRefresh(b);
        }
        return 0;
    case WM_COMMAND:
        if(LOWORD(w)>=1 && LOWORD(w)<=3 && HIWORD(w)==BN_CLICKED) abAction(b,LOWORD(w));
        return 0;
    case WM_NOTIFY: {
        NMHDR *nm=(NMHDR*)l;
        if(nm->hwndFrom!=b->lv) break;
        if(nm->code==NM_DBLCLK && ((NMITEMACTIVATE*)l)->iItem>=0) abAction(b,0);
        if(nm->code==LVN_GETDISPINFOW) {
            LVITEMW *it=&((NMLVDISPINFOW*)l)->item;
            if(it->iItem<0 || it->iItem>=b->shown || !(it->mask&LVIF_TEXT)) return 0;
            ArRow *r=&b->rows[it->iItem];
            WCHAR text[260]=L"";
            if(!it->iSubItem)
                StringCchCopyNW(text,260,r->item->path+wcslen(b->prefix),r->length-r->folder);
            else if(it->iSubItem==1) cp(text,r->folder?UI(19):r->item->locked?UI(488):UI(177));
            else if(!r->folder && r->item->size>=0) pretty(r->item->size,text);
            StringCchCopyW(it->pszText,it->cchTextMax,text);
        }
        return 0;
    }
    }
    return DefWindowProcW(h,m,w,l);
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
    WNDCLASSW cls={.lpfnWndProc=abProc,.hInstance=GetModuleHandleW(NULL),.hCursor=LoadCursorW(NULL,IDC_ARROW),
        .hbrBackground=white,.lpszClassName=L"VeyndirArchiveFolders"};
    RegisterClassW(&cls);
    RECT r;
    GetWindowRect(win,&r);
    int width=px(840),height=px(544);
    WCHAR title[350];
    fmt(title,L"%s   ·   Veyndir",PathFindFileNameW(path));
    HWND h=CreateWindowExW(WS_EX_CONTROLPARENT,cls.lpszClassName,title,WS_OVERLAPPEDWINDOW,
        (r.left+r.right-width)/2,(r.top+r.bottom-height)/2,width,height,win,NULL,cls.hInstance,b);
    if(!h) { abDrop(b); return; }
    InterlockedIncrement(&b->refs);
    HANDLE thread=CreateThread(NULL,0,abRead,b,0,NULL);
    if(!thread) { abDrop(b); DestroyWindow(h); abDrop(b); issue(UI(492)); return; }
    CloseHandle(thread);
    busy++;
    EnableWindow(win,FALSE);
    ShowWindow(h,SW_SHOW);
    SetTimer(h,1,45,NULL);
    MSG msg;
    while(IsWindow(h)) {
        int ok=GetMessageW(&msg,NULL,0,0);
        if(ok<=0) { if(ok==0) PostQuitMessage((int)msg.wParam); break; }
        if(msg.message==WM_KEYDOWN && (msg.hwnd==h || IsChild(h,msg.hwnd))) {
            if(msg.wParam==VK_ESCAPE) break;
            if(msg.wParam==VK_BACK) { abAction(b,1); continue; }
            if(msg.wParam==VK_RETURN && msg.hwnd==b->lv) { abAction(b,0); continue; }
        }
        if(!IsDialogMessageW(h,&msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    InterlockedExchange(&b->stop,1);
    if(IsWindow(h)) DestroyWindow(h);
    EnableWindow(win,TRUE);
    SetActiveWindow(win);
    SetFocus(list);
    busy--;
    if(b->job) arStart(b->job);
    abDrop(b);
}
