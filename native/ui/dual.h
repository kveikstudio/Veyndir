#pragma once
// The optional right side owns its metadata, never a second copy of the main
// tab model. One worker consumes the latest requested folder, then exits.
typedef struct {
    Row **rows;
    int count, hidden, failed;
    LONG serial;
    HANDLE watch;
    WCHAR path[N];
} DualData;
static HWND dualHost, dualList, dualAddr, dualButtons[5];
static DualData *dualData, *dualQueue, *dualResult;
static SRWLOCK dualLock=SRWLOCK_INIT;
static volatile LONG dualSerial;
static int dualRunning, dualLoading;
static const WCHAR *dualPath(void) { return dualData ? dualData->path : NULL; }
static void dualFree(DualData *d)
{
    if (!d) return;
    if (d->watch && d->watch!=INVALID_HANDLE_VALUE) FindCloseChangeNotification(d->watch);
    for (int i=0;i<d->count;i++) free(d->rows[i]);
    free(d->rows);
    free(d);
}
static int __cdecl dualSort(const void *x,const void *y)
{
    const Row *a=*(Row *const *)x,*b=*(Row *const *)y;
    if ((a->attr ^ b->attr)&DIR) return (a->attr&DIR)?-1:1;
    return StrCmpLogicalW(a->name,b->name);
}
extern int lx_pane_read(DualData *,const WCHAR *,size_t,LONG,int,HANDLE *);
extern int lx_pane_path(const WCHAR *,size_t,WCHAR *,size_t);
int lx_pane_active(LONG serial){return serial==dualSerial;}
void lx_pane_sort(DualData *d){qsort(d->rows,d->count,sizeof *d->rows,dualSort);}
int lx_pane_append(DualData *d,const WIN32_FIND_DATAW *f,int grow)
{
    if(grow){
        Row **p=realloc(d->rows,(size_t)grow*sizeof *p);
        if(!p)return 0;
        d->rows=p;
    }
    Row *r=calloc(1,sizeof *r+sizeof(WCHAR)*wcslen(f->cFileName));
    if(!r)return 0;
    r->attr=f->dwFileAttributes;
    r->bytes=bytes(f);
    wcscpy(r->name,f->cFileName);
    d->rows[d->count++]=r;
    return 1;
}
static void dualRead(DualData *d)
{
    d->failed=lx_pane_read(d,d->path,wcslen(d->path)+1,d->serial,d->hidden,&d->watch);
}
static DWORD WINAPI dualWorker(void *unused)
{
    exposeCloudMetadata();
    for (;;) {
        AcquireSRWLockExclusive(&dualLock);
        DualData *d=dualQueue;
        dualQueue=NULL;
        if (!d) dualRunning=0;
        ReleaseSRWLockExclusive(&dualLock);
        if (!d) return 0;
        dualRead(d);
        AcquireSRWLockExclusive(&dualLock);
        if (d->serial==dualSerial) { dualResult=d; d=NULL; }
        ReleaseSRWLockExclusive(&dualLock);
        dualFree(d);
    }
}
static void dualCancel(void)
{
    AcquireSRWLockExclusive(&dualLock);
    InterlockedIncrement(&dualSerial);
    dualFree(dualQueue);
    dualFree(dualResult);
    dualResult=dualQueue=NULL;
    ReleaseSRWLockExclusive(&dualLock);
    dualLoading=0;
}
static void dualLoad(const WCHAR *path)
{
    if(!path){issue(UI(411));return;}
    DualData *d=calloc(1,sizeof *d);
    int error=d ? lx_pane_path(path,wcslen(path)+1,d->path,N) : 412;
    if(error){free(d);issue(UI(error));return;}
    d->hidden=flags&1;
    dualCancel();
    d->serial=dualSerial;
    AcquireSRWLockExclusive(&dualLock);
    dualQueue=d;
    if (!dualRunning) {
        HANDLE worker=CreateThread(NULL,0,dualWorker,NULL,0,NULL);
        if (worker) { CloseHandle(worker); dualRunning=1; }
    }
    dualLoading=dualRunning;
    ReleaseSRWLockExclusive(&dualLock);
    if (!dualLoading) { dualCancel(); issue(UI(413)); return; }
    SetWindowTextW(dualAddr,path);
    SetTimer(dualHost,1,25,NULL);
}
static void dualTick(void)
{
    if (busy) return;
    if (!dualLoading) {
        if (dualData && (dualData->hidden!=(flags&1) ||
            (dualData->watch && dualData->watch!=INVALID_HANDLE_VALUE &&
             WaitForSingleObject(dualData->watch,0)==WAIT_OBJECT_0))) {
            if (dualData->watch && dualData->watch!=INVALID_HANDLE_VALUE)
                FindNextChangeNotification(dualData->watch);
            dualLoad(dualPath());
        }
        return;
    }
    AcquireSRWLockExclusive(&dualLock);
    DualData *d=dualResult;
    dualResult=NULL;
    ReleaseSRWLockExclusive(&dualLock);
    if (!d) return;
    dualLoading=0;
    SetTimer(dualHost,1,450,NULL);
    if (d->failed) {
        dualFree(d);
        SetWindowTextW(dualAddr,dualPath()?dualPath():cwd);
        issue(UI(414));
        return;
    }
    ListView_SetItemCount(dualList,0);
    dualFree(dualData);
    dualData=d;
    SetWindowTextW(dualAddr,d->path);
    int end=GetWindowTextLengthW(dualAddr);
    SendMessageW(dualAddr,EM_SETSEL,end,end);
    SendMessageW(dualAddr,EM_SCROLLCARET,0,0);
    ListView_SetItemCount(dualList,d->count);
    if (d->count) ListView_SetItemState(dualList,0,LVIS_FOCUSED,LVIS_FOCUSED);
    layout();
}
static void dualOpenItem(int i)
{
    if (dualLoading || !dualData || i<0 || i>=dualData->count) return;
    WCHAR path[N];
    Row *r=dualData->rows[i];
    if (FAILED(join(path,dualPath(),r->name))) { issue(UI(415)); return; }
    if (r->attr&DIR) dualLoad(path);
    else if ((INT_PTR)ShellExecuteW(win,L"open",path,NULL,dualPath(),SW_SHOWNORMAL)<=32)
        issue(UI(264));
}
static void dualUp(void)
{
    if (!dualData || dualLoading) return;
    WCHAR path[N];
    cp(path,dualPath());
    WCHAR *end=wcsrchr(path,L'\\');
    if (!end || (path[0]==L'\\' && wcschr(path+2,L'\\')==end)) return;
    end[end==path+2]=0;
    dualLoad(path);
}
static void dualTransfer(int right)
{
    if(busy || dualLoading || !dualData)return;
    FileBatch b={.list=right?list:dualList,.rows=right?view:dualData->rows,
                 .visible=right?visible:dualData->count,
                 .source=right?cwd:dualPath(),.target=right?dualPath():cwd};
    if(selectionCommand(&b,right?1:2)){
        if(right)dualLoad(dualPath());
        else post(4);
    }
}
static void dualLayout(int x,int y,int w,int h)
{
    int half=dualHost?(w-px(12))/2:w;
    MoveWindow(list,x,y,half,h,TRUE);
    if(dualHost) MoveWindow(dualHost,x+half+px(12),y,w-half-px(12),h,TRUE);
}
static void dualToggle(void);
static LRESULT CALLBACK dualProc(HWND h,UINT msg,WPARAM w,LPARAM l)
{
    if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLOREDIT){
        SetTextColor((HDC)w,ink);SetBkColor((HDC)w,surface);return (LRESULT)white;
    }
    if(msg==WM_ERASEBKGND){RECT r;GetClientRect(h,&r);FillRect((HDC)w,&r,white);return 1;}
    switch(msg) {
    case WM_TIMER: dualTick(); return 0;
    case WM_SIZE: {
        int width=LOWORD(l),height=HIWORD(l);
        if (!dualList) break;
        MoveWindow(dualButtons[0],0,0,px(31),px(30),TRUE);
        MoveWindow(dualAddr,px(36),px(3),width-px(108),px(25),TRUE);
        MoveWindow(dualButtons[1],width-px(67),0,px(31),px(30),TRUE);
        MoveWindow(dualButtons[2],width-px(31),0,px(31),px(30),TRUE);
        MoveWindow(dualList,0,px(36),width,height-px(73),TRUE);
        MoveWindow(dualButtons[3],0,height-px(31),width/2-px(3),px(31),TRUE);
        MoveWindow(dualButtons[4],width/2+px(3),height-px(31),width/2-px(3),px(31),TRUE);
        ListView_SetColumnWidth(dualList,0,max(px(120),width-px(125)));
        return 0;
    }
    case WM_COMMAND:
        if (busy) return 0;
        switch (LOWORD(w)) {
        case 10: dualUp(); break;
        case 11: if (dualData) dualLoad(dualPath()); break;
        case 12: dualToggle(); break;
        case 13: dualTransfer(0); break;
        case 14: dualTransfer(1); break;
        }
        return 0;
    case WM_NOTIFY: {
        NMHDR *nm=(NMHDR *)l;
        if (nm->hwndFrom!=dualList || !dualData) break;
        if (nm->code==NM_DBLCLK) dualOpenItem(((NMITEMACTIVATE*)l)->iItem);
        if (nm->code==LVN_GETDISPINFOW) {
            LVITEMW *item=&((NMLVDISPINFOW*)l)->item;
            if (item->iItem<0 || item->iItem>=dualData->count) break;
            Row *r=dualData->rows[item->iItem];
            if(item->mask&LVIF_IMAGE) item->iImage=(r->attr&DIR)?0:1;
            if(item->mask&LVIF_TEXT) {
                WCHAR value[48]=L"";
                if(item->iSubItem && !(r->attr&DIR)) pretty(r->bytes,value);
                StringCchCopyW(item->pszText,item->cchTextMax,item->iSubItem?value:r->name);
            }
        }
        return 0;
    }
    case WM_DESTROY:
        KillTimer(h,1);
        dualCancel();
        dualFree(dualData);
        dualData=NULL;
        dualHost=dualList=dualAddr=NULL;
        return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
static HWND dualControl(const WCHAR *cls,const WCHAR *text,int id,DWORD style)
{
    HWND h=CreateWindowExW(0,cls,text,style|WS_CHILD|WS_VISIBLE,0,0,0,0,dualHost,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    SendMessageW(h,WM_SETFONT,(WPARAM)font,TRUE);
    return h;
}
static void dualToggle(void)
{
    if (busy) return;
    if(dualHost) {
        DestroyWindow(dualHost);
        layout();
        SetFocus(list);
        return;
    }
    WNDCLASSW cls={.lpfnWndProc=dualProc,.lpszClassName=L"VeyndirSideFolder",.hInstance=GetModuleHandleW(NULL),
                   .hCursor=LoadCursorW(NULL,IDC_ARROW),.hbrBackground=white};
    RegisterClassW(&cls);
    dualHost=CreateWindowW(cls.lpszClassName,UI(425),WS_CHILD|WS_CLIPCHILDREN,0,0,0,0,win,NULL,cls.hInstance,NULL);
    if (!dualHost) return;
    const WCHAR *labels[]={L"↑",L"↻",L"×",UI(428),UI(429)};
    for(int i=0;i<5;i++) dualButtons[i]=dualControl(L"BUTTON",labels[i],10+i,BS_PUSHBUTTON);
    dualAddr=dualControl(L"EDIT",cwd,20,ES_AUTOHSCROLL|WS_BORDER);
    SendMessageW(dualAddr,EM_SETLIMITTEXT,N-1,0);
    dualList=dualControl(WC_LISTVIEWW,L"",21,LVS_SHAREIMAGELISTS|LVS_REPORT|LVS_OWNERDATA|LVS_SHOWSELALWAYS|LVS_NOSORTHEADER);
    if(!dualList || !dualAddr) { DestroyWindow(dualHost); return; }
    
    ListView_SetImageList(dualList,ListView_GetImageList(list,LVSIL_SMALL),LVSIL_SMALL);
    themeWindow(dualHost);
    ListView_SetExtendedListViewStyle(dualList,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER);
    LVCOLUMNW c={.mask=LVCF_TEXT|LVCF_FMT|LVCF_WIDTH,.pszText=UI(205),.cx=px(180)};
    ListView_InsertColumn(dualList,0,&c);
    c.pszText=UI(289);
    c.fmt=LVCFMT_RIGHT;
    c.cx=px(101);
    ListView_InsertColumn(dualList,1,&c);
    layout();
    ShowWindow(dualHost,SW_SHOWNOACTIVATE);
    int i=selected();
    WCHAR path[N];
    if(i>=0 && i<visible && (view[i]->attr&DIR) && SUCCEEDED(join(path,cwd,view[i]->name))) dualLoad(path);
    else dualLoad(cwd);
    SetFocus(dualList);
}
extern int lx_pane_key(int focus,int key,int ctrl,int alt,int repeated);
static int dualKey(MSG *m)
{
    if(!dualHost || (m->message!=WM_KEYDOWN && m->message!=WM_SYSKEYDOWN)) return 0;
    int focus=m->hwnd==list?1:m->hwnd==dualAddr?2:m->hwnd==dualList?3:IsChild(dualHost,m->hwnd)?4:0;
    if(!focus) return 0;
    switch(lx_pane_key(focus,(int)m->wParam,GetKeyState(VK_CONTROL)<0,
                       GetKeyState(VK_MENU)<0,!!(m->lParam&(1L<<30)))) {
    case 0: return 0;
    case 1: break;
    case 2: dualTransfer(1); break;
    case 3: SetFocus(dualList); break;
    case 4: SetFocus(list); break;
    case 5: focusEdit(dualAddr); break;
    case 6: if(dualPath()) dualLoad(dualPath()); break;
    case 7:
        if(dualPath()) SetWindowTextW(dualAddr,dualPath());
        SetFocus(dualList);
        break;
    case 8: {
        WCHAR path[N];
        GetWindowTextW(dualAddr,path,N);
        dualLoad(path);
        SetFocus(dualList);
        break;
    }
    case 9: dualTransfer(0); break;
    case 10: ListView_SetItemState(dualList,-1,LVIS_SELECTED,LVIS_SELECTED); break;
    case 11: dualOpenItem(ListView_GetNextItem(dualList,-1,LVNI_FOCUSED)); break;
    case 12: dualUp(); break;
    default: TranslateMessage(m); DispatchMessageW(m);
    }
    return 1;
}
