#pragma once
// Metadata comparison. A complete unpaired directory occupies only one row.
// The worker owns both scratch paths. Results are published once, at completion.
typedef struct {
    U size;
    FILETIME time;
    DWORD attr;
    int kind;
} CompareStamp;
typedef struct { CompareStamp stamp; WCHAR name[1]; } CompareItem;
typedef struct { CompareItem **items; int count,capacity; } CompareSide;
typedef struct { CompareStamp left,right; int reason; WCHAR name[1]; } CompareDiff;
typedef struct {
    LONG refs;
    volatile LONG cancel,ready,checked;
    int used,skips,limited,tooLong;
    size_t scratch,output;
    CompareDiff *diffs[4096];
    WCHAR a[N],b[N];
    size_t prefix;
    HWND table,headline,button;
} CompareJob;
enum { CMP_LEFT=1,CMP_RIGHT,CMP_TYPE,CMP_NEW_LEFT,CMP_NEW_RIGHT,CMP_SIZE,CMP_SKIP };

static void compareRelease(CompareJob *c)
{
    if(InterlockedDecrement(&c->refs)) return;
    for(int i=0;i<c->used;i++) free(c->diffs[i]);
    free(c);
}
static void compareRecord(CompareJob *c, const WCHAR *relative, CompareItem *a, CompareItem *b,int reason)
{
    size_t cost=sizeof(CompareDiff)+wcslen(relative)*sizeof(WCHAR);
    if(c->used>=4096 || c->output+cost>4*1024*1024) { c->limited=1; return; }
    CompareDiff *d=calloc(1,cost);
    if(!d) { c->limited=1; return; }
    c->output+=cost;
    if(a) d->left=a->stamp;
    if(b) d->right=b->stamp;
    d->reason=reason;
    wcscpy(d->name,relative);
    c->diffs[c->used++]=d;
    if(reason==CMP_SKIP) c->skips++;
}
static int compareNames(const void *x,const void *y)
{
    const CompareItem *a=*(CompareItem *const *)x,*b=*(CompareItem *const *)y;
    return wcscmp(a->name,b->name);
}
static void compareDispose(CompareSide *s)
{
    for(int i=0;i<s->count;i++) free(s->items[i]);
    free(s->items);
}
// path ends in a backslash. Never infer absence from a failed enumeration.
static int compareEnumerate(CompareJob *c,CompareSide *s,WCHAR *path,size_t len)
{
    WIN32_FIND_DATAW f;
    path[len]='*'; path[len+1]=0;
    HANDLE h=cloudFindFirst(path,&f,0);
    DWORD err=GetLastError();
    path[len]=0;
    if(h==INVALID_HANDLE_VALUE) return err==ERROR_FILE_NOT_FOUND;
    int ok=0;
    do {
        if(c->cancel) break;
        if(dots(f.cFileName)) continue;
        if(s->count==s->capacity) {
            int n=s->capacity?s->capacity*2:32;
            c->scratch+=(n-s->capacity)*sizeof(CompareItem*);
            if(c->scratch>12*1024*1024) { c->limited=1; break; }
            CompareItem **v=realloc(s->items,n*sizeof *v);
            if(!v) { c->limited=1; break; }
            s->items=v; s->capacity=n;
        }
        size_t cost=sizeof(CompareItem)+wcslen(f.cFileName)*sizeof(WCHAR);
        c->scratch+=cost+16;
        if(c->scratch>12*1024*1024) { c->limited=1; break; }
        CompareItem *v=malloc(cost);
        if(!v) { c->limited=1; break; }
        wcscpy(v->name,f.cFileName);
        v->stamp=(CompareStamp){bytes(&f),f.ftLastWriteTime,f.dwFileAttributes,cloudWalkKind(&f,0)};
        s->items[s->count++]=v;
    } while(FindNextFileW(h,&f));
    if(!c->limited && !c->cancel && GetLastError()==ERROR_NO_MORE_FILES) ok=1;
    FindClose(h);
    if(ok && s->count>1) qsort(s->items,s->count,sizeof *s->items,compareNames);
    return ok;
}
static void compareWalk(CompareJob *c,size_t la,size_t lb,int depth)
{
    CompareSide l={0},r={0};
    size_t memory=c->scratch;
    if(depth>=128 || la+2>N || lb+2>N ||
       !compareEnumerate(c,&l,c->a,la) || !compareEnumerate(c,&r,c->b,lb)) {
        if(!c->limited && !c->cancel) compareRecord(c,depth?c->a+c->prefix:L".",NULL,NULL,CMP_SKIP);
        goto finish;
    }
    int i=0,j=0;
    while(!c->cancel && !c->limited && (i<l.count || j<r.count)) {
        CompareItem *a=i<l.count?l.items[i]:NULL, *b=j<r.count?r.items[j]:NULL;
        int cmp=!a?1:!b?-1:wcscmp(a->name,b->name);
        if(cmp<=0) i++; else a=NULL;
        if(cmp>=0) j++; else b=NULL;
        const WCHAR *name=a?a->name:b->name;
        size_t len=wcslen(name);
        if(la+len+2>N || lb+len+2>N) { c->tooLong++; continue; }
        wcscpy(c->a+la,name);
        InterlockedIncrement(&c->checked);
        int why=0;
        if(!a) why=CMP_RIGHT;
        else if(!b) why=CMP_LEFT;
        else if((a->stamp.attr^b->stamp.attr)&DIR) why=CMP_TYPE;
        else if(a->stamp.kind==3 || b->stamp.kind==3) why=CMP_SKIP;
        else if(a->stamp.kind==2) {
            wcscpy(c->b+lb,name);
            wcscpy(c->a+la+len,L"\\");
            wcscpy(c->b+lb+len,L"\\");
            compareWalk(c,la+len+1,lb+len+1,depth+1);
        } else {
            LONG t=CompareFileTime(&a->stamp.time,&b->stamp.time);
            why=t>0?CMP_NEW_LEFT:t<0?CMP_NEW_RIGHT:a->stamp.size!=b->stamp.size?CMP_SIZE:0;
        }
        if(why) compareRecord(c,c->a+c->prefix,a,b,why);
        c->a[la]=c->b[lb]=0;
    }
finish:
    compareDispose(&l); compareDispose(&r);
    c->scratch=memory;
}
static DWORD WINAPI compareWorker(void *arg)
{
    CompareJob *c=arg;
    exposeCloudMetadata();
    SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_BEGIN);
    c->prefix=wcslen(c->a);
    compareWalk(c,c->prefix,wcslen(c->b),0);
    InterlockedExchange(&c->ready,1);
    compareRelease(c);
    return 0;
}
static void compareValue(WCHAR *s,CompareStamp *v)
{
    if(!v->kind) { StringCchCopyW(s,96,L"—"); return; }
    if(v->attr&DIR) { StringCchCopyW(s,96,UI(19)); return; }
    SYSTEMTIME date;
    FILETIME local;
    if(FileTimeToLocalFileTime(&v->time,&local) && FileTimeToSystemTime(&local,&date))
        StringCchPrintfW(s,96,L"%llu B   ·   %02u.%02u.%04u %02u:%02u:%02u",v->size,date.wDay,date.wMonth,
                         date.wYear,date.wHour,date.wMinute,date.wSecond);
    else StringCchPrintfW(s,96,L"%llu B",v->size);
}
static LRESULT CALLBACK compareProc(HWND h,UINT msg,WPARAM wp,LPARAM lp)
{
    CompareJob *c=(CompareJob*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(msg==WM_NCCREATE) {
        c=((CREATESTRUCTW*)lp)->lpCreateParams;
        SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)c);
    }
    if(!c) return DefWindowProcW(h,msg,wp,lp);
    switch(msg) {
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp,ink); SetBkColor((HDC)wp,surface); return (LRESULT)white;
    case WM_TIMER: {
        WCHAR summary[180];
        if(InterlockedCompareExchange(&c->ready,0,0)) {
            KillTimer(h,1);
            fmt(summary,UI(494),
                c->limited?UI(495):L"",c->checked,c->used-c->skips,c->skips+c->tooLong);
            ListView_SetItemCount(c->table,c->used);
            SetWindowTextW(c->button,UI(210));
        } else fmt(summary,UI(496),c->checked);
        SetWindowTextW(c->headline,summary);
        return 0;
    }
    case WM_NOTIFY: {
        NMHDR *nm=(NMHDR*)lp;
        if(nm->hwndFrom!=c->table || nm->code!=LVN_GETDISPINFOW) break;
        LVITEMW *item=&((NMLVDISPINFOW*)lp)->item;
        if((item->mask&LVIF_TEXT) && c->ready && (UINT)item->iItem<(UINT)c->used) {
            CompareDiff *d=c->diffs[item->iItem];
            const WCHAR *labels[]={L"",UI(497),UI(498),UI(499),UI(500),
                                          UI(501),UI(502),UI(503)};
            WCHAR data[96];
            if(item->iSubItem>=2) compareValue(data,item->iSubItem==2?&d->left:&d->right);
            StringCchCopyW(item->pszText,item->cchTextMax,
                           item->iSubItem==0?d->name:item->iSubItem==1?labels[d->reason]:data);
        }
        return 0;
    }
    case WM_COMMAND:
        if(LOWORD(wp)==IDCANCEL || LOWORD(wp)==IDOK) { DestroyWindow(h); return 0; }
        break;
    case WM_DESTROY: InterlockedExchange(&c->cancel,1); return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static HWND compareControl(HWND h,const WCHAR *cls,const WCHAR *title,int style,int x,int y,int w,int ht,int id,HFONT face)
{
    HWND ctl=CreateWindowExW(0,cls,title,WS_VISIBLE|WS_CHILD|style,x,y,w,ht,h,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    SendMessageW(ctl,WM_SETFONT,(WPARAM)face,TRUE);
    return ctl;
}
static HWND compareDialog(CompareJob *c)
{
    WNDCLASSW cls={.lpfnWndProc=compareProc,.hInstance=GetModuleHandleW(NULL),
        .hbrBackground=white,.hCursor=LoadCursorW(NULL,IDC_ARROW),.lpszClassName=L"VeyndirCompare"};
    RegisterClassW(&cls);
    MONITORINFO mi={.cbSize=sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
    RECT r=mi.rcWork;
    int w=min(px(1120),r.right-r.left),b=min(px(640),r.bottom-r.top);
    HWND h=CreateWindowExW(WS_EX_CONTROLPARENT,cls.lpszClassName,UI(505),
        WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,(r.left+r.right-w)/2,(r.top+r.bottom-b)/2,w,b,win,NULL,cls.hInstance,c);
    if(!h) return NULL;
    GetClientRect(h,&r);
    int x=px(20);
    w=r.right-2*x; b=r.bottom;
    c->headline=compareControl(h,L"STATIC",UI(506),0,x,px(14),w,px(24),0,bold);
    for(int i=0;i<2;i++) {
        int y=px(44+i*25);
        compareControl(h,L"STATIC",i?UI(507):UI(508),0,x,y,px(60),px(22),0,bold);
        compareControl(h,L"STATIC",i?c->b:c->a,SS_NOPREFIX|SS_PATHELLIPSIS,x+px(66),y,w-px(66),px(22),0,font);
    }
    c->table=compareControl(h,WC_LISTVIEWW,L"",LVS_REPORT|LVS_OWNERDATA|LVS_NOSORTHEADER|WS_TABSTOP,
                            x,px(102),w,max(px(56),b-px(169)),400,font);
    if(!c->table) { DestroyWindow(h); return NULL; }
    themeWindow(h);
    ListView_SetExtendedListViewStyle(c->table,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_INFOTIP);
    WCHAR *head[]={UI(509),UI(510),UI(508),UI(507)};
    int widths[]={max(px(210),w-px(747)),px(141),px(291),px(291)};
    for(int i=0;i<4;i++) {
        LVCOLUMNW col={.mask=LVCF_WIDTH|LVCF_TEXT,.pszText=head[i],.cx=widths[i]};
        ListView_InsertColumn(c->table,i,&col);
    }
    compareControl(h,L"STATIC",UI(511),
                   0,x,b-px(47),w-px(141),px(41),0,font);
    c->button=compareControl(h,L"BUTTON",UI(396),WS_TABSTOP,x+w-px(124),b-px(51),px(124),px(35),IDCANCEL,font);
    return h;
}
static int comparePick(WCHAR *out)
{
    IFileOpenDialog *dialog=NULL;
    IShellItem *selection=NULL;
    PWSTR path=NULL;
    int ok=0;
    if(FAILED(CoCreateInstance(&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileOpenDialog,(void**)&dialog))) return 0;
    IFileOpenDialog_SetTitle(dialog,UI(512));
    if(SUCCEEDED(IFileOpenDialog_SetOptions(dialog,FOS_PICKFOLDERS|FOS_FORCEFILESYSTEM|FOS_PATHMUSTEXIST|FOS_NOCHANGEDIR)) &&
       SUCCEEDED(IFileOpenDialog_Show(dialog,win)) &&
       SUCCEEDED(IFileOpenDialog_GetResult(dialog,&selection)) &&
       SUCCEEDED(IShellItem_GetDisplayName(selection,SIGDN_FILESYSPATH,&path)))
        ok=SUCCEEDED(StringCchCopyW(out,N,path));
    CoTaskMemFree(path);
    if(selection) IShellItem_Release(selection);
    IFileOpenDialog_Release(dialog);
    return ok;
}
static int compareRoot(WCHAR *path)
{
    size_t n=wcslen(path);
    if(!n || n>N-3) return 0;
    DWORD attr=GetFileAttributesW(path);
    if(attr==INVALID_FILE_ATTRIBUTES || !(attr&DIR) ||
       (attr&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))) return 0;
    if(path[n-1]!=L'\\') wcscpy(path+n,L"\\");
    return 1;
}
static void compareOpen(const WCHAR *other)
{
    CompareJob *c=calloc(1,sizeof *c);
    if(!c) { issue(UI(513)); return; }
    c->refs=1;
    busy++;
    cp(c->a,cwd);
    if(other && *other) cp(c->b,other);
    else if(!comparePick(c->b)) goto finish;
    if(!compareRoot(c->a) || !compareRoot(c->b)) {
        issue(UI(514));
        goto finish;
    }
    HWND h=compareDialog(c);
    if(!h) { issue(UI(515)); goto finish; }
    InterlockedIncrement(&c->refs);
    HANDLE thread=CreateThread(NULL,0,compareWorker,c,0,NULL);
    if(!thread || !SetTimer(h,1,100,NULL)) {
        if(thread) CloseHandle(thread); else compareRelease(c);
        DestroyWindow(h); issue(UI(516)); goto finish;
    }
    CloseHandle(thread);
    EnableWindow(win,FALSE);
    ShowWindow(h,SW_SHOW);
    SetFocus(c->table);
    MSG msg;
    while(IsWindow(h)) {
        BOOL got=GetMessageW(&msg,NULL,0,0);
        if(got<=0) { if(!got) PostQuitMessage((int)msg.wParam); break; }
        if(msg.message==WM_KEYDOWN && msg.wParam==VK_ESCAPE) break;
        if(!IsDialogMessageW(h,&msg)) { TranslateMessage(&msg); DispatchMessageW(&msg); }
    }
    if(IsWindow(h)) DestroyWindow(h);
    EnableWindow(win,TRUE);
    SetActiveWindow(win);
finish:
    busy--;
    compareRelease(c);
}
