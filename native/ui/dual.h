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
static void dualRead(DualData *d)
{
    WCHAR pat[N];
    if (FAILED(join(pat,d->path,L"*"))) { d->failed=1; return; }
    if (d->path[1]==':' && GetDriveTypeW((WCHAR[]){d->path[0],':','\\',0})==DRIVE_FIXED)
        d->watch=FindFirstChangeNotificationW(d->path,FALSE,
                    FILE_NOTIFY_CHANGE_FILE_NAME|FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_SIZE);
    WIN32_FIND_DATAW f;
    HANDLE h=FindFirstFileExW(pat,FindExInfoBasic,&f,FindExSearchNameMatch,NULL,FIND_FIRST_EX_LARGE_FETCH);
    if (h==INVALID_HANDLE_VALUE) { d->failed=GetLastError()!=ERROR_FILE_NOT_FOUND; return; }
    int capacity=0;
    do {
        if (d->serial!=dualSerial) break;
        if (dots(f.cFileName) || (!d->hidden && (f.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN|FILE_ATTRIBUTE_SYSTEM)))) continue;
        if (capacity==d->count) {
            if (capacity>=67108864) { d->failed=1; break; }
            capacity=capacity ? 2*capacity:128;
            Row **p=realloc(d->rows,capacity*sizeof *p);
            if (!p) { d->failed=1; break; }
            d->rows=p;
        }
        Row *r=calloc(1,sizeof *r+sizeof(WCHAR)*wcslen(f.cFileName));
        if (!r) { d->failed=1; break; }
        r->attr=f.dwFileAttributes;
        r->bytes=bytes(&f);
        wcscpy(r->name,f.cFileName);
        d->rows[d->count++]=r;
    } while (FindNextFileW(h,&f));
    if (GetLastError()!=ERROR_NO_MORE_FILES) d->failed=1;
    FindClose(h);
    if (d->serial==dualSerial && d->count>1)
        qsort(d->rows,d->count,sizeof *d->rows,dualSort);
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
    if (!path || !*path || !(path[0]==L'\\' && path[1]==L'\\') &&
        !(path[1]==L':' && (path[2]==L'\\' || path[2]==L'/'))) {
        issue(UI(411));
        return;
    }
    DualData *d=calloc(1,sizeof *d);
    DWORD len=d ? GetFullPathNameW(path,N,d->path,NULL):0;
    if (!len || len>=N) { free(d); issue(UI(412)); return; }
    while(len>3 && d->path[len-1]=='\\') d->path[--len]=0;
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
    if (busy || dualLoading || !dualData) return;
    if (searchMode) { issue(UI(416)); return; }
    HWND from=right?list:dualList;
    UINT n=ListView_GetSelectedCount(from);
    if (!n) { issue(right?UI(417):UI(418)); return; }
    const WCHAR *src=right?cwd:dualPath(), *dst=right?dualPath():cwd;
    if (!lstrcmpiW(src,dst)) { issue(UI(419)); return; }
    WCHAR **paths=calloc(n,sizeof *paths);
    BYTE *results=calloc(n,1);
    UINT k=0;
    busy=1;
    if (paths && results) {
        WCHAR path[N];
        for(int i=ListView_GetNextItem(from,-1,LVNI_SELECTED);i>=0 && k<n;i=ListView_GetNextItem(from,i,LVNI_SELECTED)) {
            if (i>=(right?visible:dualData->count)) break;
            Row *r=right?view[i]:dualData->rows[i];
            if (FAILED(join(path,src,r->name)) || !(paths[k]=_wcsdup(path))) break;
            k++;
        }
    }
    undoTarget=dst;
    int outcome=k==n?undoBatchDetailed(UN_COPY,paths,n,1,results):0;
    undoTarget=NULL;
    if (!outcome) issue(UI(420));
    if (outcome==2) {
        UINT done=0;
        for(UINT i=0;i<n;i++) done+=results[i]!=0;
        WCHAR info[256];
        fmt(info,UI(421),done,n,undoMissingCount?UI(422):L"");
        MessageBoxW(win,info,UI(423),MB_ICONINFORMATION);
    }
    while(k) free(paths[--k]);
    free(paths);
    free(results);
    busy=0;
    if(outcome>0) {
        if(right) dualLoad(dualPath());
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
static int dualKey(MSG *m)
{
    if(!dualHost || (m->message!=WM_KEYDOWN && m->message!=WM_SYSKEYDOWN)) return 0;
    int k=(int)m->wParam,ctrl=GetKeyState(VK_CONTROL)<0,alt=GetKeyState(VK_MENU)<0;
    if(m->hwnd==list && ctrl && k==VK_RIGHT) {
        if(!(m->lParam&(1L<<30))) dualTransfer(1);
        return 1;
    }
    if(m->hwnd==list && !ctrl && k==VK_TAB) { SetFocus(dualList); return 1; }
    if(!IsChild(dualHost,m->hwnd)) return 0;
    if(k==VK_F9 || k==VK_F8 || (ctrl && (k=='P' || k==VK_TAB || k=='Z' && m->hwnd!=dualAddr)) || (alt && k==VK_F4)) return 0;
    if(k==VK_TAB) SetFocus(m->hwnd==dualAddr?dualList:list);
    else if(ctrl && k=='L' || k==VK_F6) focusEdit(dualAddr);
    else if(k==VK_F5 && dualPath()) dualLoad(dualPath());
    else if(k==VK_ESCAPE) {
        if(dualPath()) SetWindowTextW(dualAddr,dualPath());
        SetFocus(dualList);
    }
    else if(m->hwnd==dualAddr && k==VK_RETURN) {
        WCHAR path[N];
        GetWindowTextW(dualAddr,path,N);
        dualLoad(path);
        SetFocus(dualList);
    }
    else if(m->hwnd==dualAddr && ctrl && k=='A') focusEdit(dualAddr);
    else if(m->hwnd==dualList && ctrl && k==VK_LEFT) {
        if(!(m->lParam&(1L<<30))) dualTransfer(0);
    }
    else if(m->hwnd==dualList && ctrl && k=='A') { ListView_SetItemState(dualList,-1,LVIS_SELECTED,LVIS_SELECTED); }
    else if(m->hwnd==dualList && k==VK_RETURN) dualOpenItem(ListView_GetNextItem(dualList,-1,LVNI_FOCUSED));
    else if(m->hwnd==dualList && (k==VK_BACK || (alt && k==VK_UP))) dualUp();
    else {
        // Do not let global file commands operate on a different pane.
        TranslateMessage(m);
        DispatchMessageW(m);
    }
    return 1;
}
