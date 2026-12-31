#pragma once
// No search process at startup. Batches hold only explicit local paths, never
// an unrestricted directory argument. The child has no shell or config file.
typedef struct {
    HWND h,edit,go,results,info;
    HANDLE thread;
    volatile LONG stop,hits,files,errors,skipped;
    int shown,closing,base,pos,used;
    WCHAR exe[N],root[N],path[N],line[256],args[N],cmd[N];
    WCHAR *rows[500];
    char incoming[36000];
} Grep;
static void grepLine(Grep *g)
{
    if(g->hits>=500 || !g->used) return;
    int n=MultiByteToWideChar(CP_UTF8,0,g->incoming,g->used,NULL,0);
    WCHAR *p=calloc(n+1,sizeof(WCHAR));
    if(!p) { InterlockedExchange(&g->stop,1); return; }
    MultiByteToWideChar(CP_UTF8,0,g->incoming,g->used,p,n);
    WCHAR *a=n>3 && p[1]==':' ? wcschr(p+2,':'):NULL;
    WCHAR *b=a?wcschr(a+1,':'):NULL;
    if(!b || b==a+1 || b-a>12) { free(p); return; }
    *a=0; *b=0;
    if(n && p[n-1]=='\r') p[n-1]=0;
    g->rows[g->hits]=p;
    InterlockedIncrement(&g->hits);
}
static int grepDone(Grep *g) { return g->stop || g->hits>=500; }
static void grepBatch(Grep *g)
{
    if(grepDone(g)||g->pos==g->base)return;
    cp(g->cmd,g->args);
    g->pos=g->base; g->args[g->pos]=0;
    SECURITY_ATTRIBUTES sa={sizeof sa,NULL,TRUE};
    STARTUPINFOEXW si={0};
    si.StartupInfo.cb=sizeof si;
    si.StartupInfo.dwFlags=STARTF_USESTDHANDLES;
    HANDLE rd=NULL,wr=NULL,nil=NULL;
    HANDLE inherit[2];
    PROCESS_INFORMATION pi={0};
    SIZE_T length=0;
    DWORD result=2;
    BOOL ready=FALSE;
    if(!CreatePipe(&rd,&wr,&sa,0) || !SetHandleInformation(rd,HANDLE_FLAG_INHERIT,0))goto end;
    nil=CreateFileW(L"NUL",GENERIC_READ|GENERIC_WRITE,FILE_SHARE_READ|FILE_SHARE_WRITE,&sa,OPEN_EXISTING,0,NULL);
    if(nil==INVALID_HANDLE_VALUE)goto end;
    si.StartupInfo.hStdInput=si.StartupInfo.hStdError=nil;
    si.StartupInfo.hStdOutput=wr;
    inherit[0]=nil; inherit[1]=wr;
    InitializeProcThreadAttributeList(NULL,1,0,&length);
    si.lpAttributeList=malloc(length);
    if(!si.lpAttributeList || !(ready=InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&length)) ||
       !UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,inherit,sizeof inherit,NULL,NULL))goto end;
    if(!CreateProcessW(g->exe,g->cmd,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,
                       NULL,NULL,&si.StartupInfo,&pi))goto end;
    CloseHandle(wr); wr=NULL;
    CloseHandle(pi.hThread);
    g->used=0;
    for(;;) {
        char buf[4096];
        DWORD avail=0,n=0;
        if(grepDone(g)) { TerminateProcess(pi.hProcess,1); break; }
        if(!PeekNamedPipe(rd,NULL,0,NULL,&avail,NULL))break;
        if(!avail) { WaitForSingleObject(pi.hProcess,10); continue; }
        if(!ReadFile(rd,buf,sizeof buf,&n,NULL)||!n)break;
        for(DWORD i=0;i<n;i++) {
            if(buf[i]=='\n') {grepLine(g);g->used=0;}
            else if(g->used<sizeof g->incoming) g->incoming[g->used++]=buf[i];
        }
    }
    if(!grepDone(g)) grepLine(g);
    CloseHandle(rd); rd=NULL;
    while(WaitForSingleObject(pi.hProcess,40)==WAIT_TIMEOUT)
        if(grepDone(g))TerminateProcess(pi.hProcess,1);
    GetExitCodeProcess(pi.hProcess,&result);
    CloseHandle(pi.hProcess);
end:
    if(ready) DeleteProcThreadAttributeList(si.lpAttributeList);
    free(si.lpAttributeList);
    if(rd) CloseHandle(rd);
    if(wr) CloseHandle(wr);
    if(nil && nil!=INVALID_HANDLE_VALUE) CloseHandle(nil);
    if(result>1) InterlockedIncrement(&g->errors);
    if(!pi.hProcess) InterlockedExchange(&g->stop,1);
}
static void grepWalk(Grep *g,int depth)
{
    int len=(int)wcslen(g->path);
    if(len>N-265 || depth>=128) {InterlockedIncrement(&g->skipped);return;}
    if(g->path[len-1]!='\\')g->path[len++]='\\';
    wcscpy(g->path+len,L"*");
    WIN32_FIND_DATAW d;
    HANDLE h=cloudFindFirst(g->path,&d,0);
    if(h==INVALID_HANDLE_VALUE) {if(GetLastError()!=ERROR_FILE_NOT_FOUND)InterlockedIncrement(&g->errors);return;}
    do {
        if(grepDone(g)) break;
        if(dots(d.cFileName)) continue;
        int kind=cloudWalkKind(&d,0);
        if(kind==3 || (kind==1 && bytes(&d)>64ULL*1024*1024)) {InterlockedIncrement(&g->skipped);continue;}
        wcscpy(g->path+len,d.cFileName);
        if(kind==2) {grepWalk(g,depth+1);continue;}
        int n=(int)wcslen(g->path);
        if(g->pos+n+4>=N) grepBatch(g);
        if(grepDone(g))break;
        if(g->pos+n+4>=N){InterlockedIncrement(&g->skipped);continue;}
        StringCchPrintfW(g->args+g->pos,N-g->pos,L" \"%s\"",g->path);
        g->pos+=n+3;
        InterlockedIncrement(&g->files);
    }while(FindNextFileW(h,&d));
    FindClose(h);
}
static DWORD WINAPI grepWorker(void *arg)
{
    Grep *g=arg;
    exposeCloudMetadata();
    cp(g->path,g->root);
    // Escape the literal according to the Windows argv quoting rules.
    fmt(g->args,L"bgrep.exe --no-config -F -i -n -H --color never --no-heading -j 1 -m 100 --max-columns 320 --max-columns-preview -e \"");
    WCHAR *out=g->args+wcslen(g->args);
    for(const WCHAR *s=g->line;;s++){
        int sl=0;
        while(*s=='\\'){sl++;s++;}
        if(!*s || *s=='"') sl*=2;
        while(sl--)*out++='\\';
        if(!*s)break;
        if(*s=='"')*out++='\\';
        *out++=*s;
    }
    wcscpy(out,L"\" --");
    g->pos=g->base=(int)wcslen(g->args);
    grepWalk(g,0);
    grepBatch(g);
    return 0;
}
static void grepClear(Grep *g)
{
    ListView_DeleteAllItems(g->results);
    for(int i=0;i<g->hits;i++)free(g->rows[i]);
    g->shown=g->hits=g->errors=g->files=g->stop=g->skipped=0;
}
static void grepTick(Grep *g)
{
    BOOL done=WaitForSingleObject(g->thread,0)==WAIT_OBJECT_0;
    while(g->shown<g->hits){
        int i=g->shown++;
        WCHAR *p=g->rows[i],*num=p+wcslen(p)+1,*txt=num+wcslen(num)+1;
        size_t offset=wcslen(g->root);
        if(!_wcsnicmp(g->root,p,offset)) {p+=offset; if(*p=='\\')p++;}
        LVITEMW item={.mask=LVIF_TEXT,.iItem=i,.pszText=p};
        ListView_InsertItem(g->results,&item);
        ListView_SetItemText(g->results,i,1,num);
        ListView_SetItemText(g->results,i,2,txt);
    }
    WCHAR label[240];
    fmt(label,UI(161),
       !done?UI(162):g->hits==500?UI(163):g->stop?UI(164):UI(165),
       g->hits,g->files,g->skipped,g->errors);
    SetWindowTextW(g->info,label);
    if(done){
        KillTimer(g->h,1);
        CloseHandle(g->thread);g->thread=NULL;
        SetWindowTextW(g->go,UI(166));
        EnableWindow(g->edit,TRUE);
        if(g->closing)DestroyWindow(g->h);
        else SetFocus(g->results);
    }
}
static LRESULT CALLBACK grepProc(HWND h,UINT msg,WPARAM w,LPARAM l)
{
    if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLOREDIT){
        SetTextColor((HDC)w,ink);SetBkColor((HDC)w,surface);return (LRESULT)white;
    }
    if(msg==WM_ERASEBKGND){RECT r;GetClientRect(h,&r);FillRect((HDC)w,&r,white);return 1;}
    Grep *g=(Grep*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(!g)return DefWindowProcW(h,msg,w,l);
    if(msg==WM_TIMER && g->thread){grepTick(g);return 0;}
    if(msg==WM_CLOSE){
        if(!g->thread)DestroyWindow(h);
        else {g->closing=1;InterlockedExchange(&g->stop,1);}
        return 0;
    }
    if(msg==WM_COMMAND && LOWORD(w)==IDOK){
        if(g->thread){InterlockedExchange(&g->stop,1);return 0;}
        if(!GetWindowTextW(g->edit,g->line,256))return 0;
        grepClear(g);
        if(SetTimer(h,1,80,NULL))g->thread=CreateThread(NULL,0,grepWorker,g,0,NULL);
        if(!g->thread){KillTimer(h,1);SetWindowTextW(g->info,UI(167));return 0;}
        SetWindowTextW(g->go,UI(168));
        EnableWindow(g->edit,FALSE);SetFocus(g->go);
        return 0;
    }
    if(msg==WM_NOTIFY && (((NMHDR*)l)->code==NM_DBLCLK || ((NMHDR*)l)->code==NM_RETURN)){
        int i=ListView_GetNextItem(g->results,-1,LVNI_SELECTED);
        if(i>=0 && i<g->shown) {
            PIDLIST_ABSOLUTE pid=NULL;
            if(SUCCEEDED(SHParseDisplayName(g->rows[i],NULL,&pid,0,NULL))){
                SHOpenFolderAndSelectItems(pid,0,NULL,0);
                CoTaskMemFree(pid);
            }
        }
        return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
static void grepOpen(void)
{
    if(cwd[1]!=':' || GetDriveTypeW((WCHAR[]){cwd[0],':','\\',0})!=DRIVE_FIXED){
        issue(UI(169));return;
    }
    Grep *g=calloc(1,sizeof *g);
    if(!g)return;
    cp(g->root,cwd);
    DWORD n=GetModuleFileNameW(NULL,g->exe,N);
    if(!n || n>=N-24){free(g);return;}
    wcscpy(wcsrchr(g->exe,'\\')+1,L"tools\\bgrep.exe");
    if(GetFileAttributesW(g->exe)==INVALID_FILE_ATTRIBUTES){free(g);issue(UI(171));return;}
    HINSTANCE inst=GetModuleHandleW(NULL);
    WNDCLASSW cls={.lpfnWndProc=grepProc,.hInstance=inst,.lpszClassName=L"VeyndirTextSearch",
        .hbrBackground=white,.hCursor=LoadCursorW(NULL,IDC_ARROW)};
    RegisterClassW(&cls);
    RECT work;
    MONITORINFO mi={.cbSize=sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
    work=mi.rcWork;
    int width=min(px(980),work.right-work.left),height=min(px(580),work.bottom-work.top);
    HWND h=g->h=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,UI(173),
        WS_POPUP|WS_CAPTION|WS_SYSMENU,(work.right+work.left-width)/2,(work.top+work.bottom-height)/2,width,height,win,NULL,inst,NULL);
    if(!h){free(g);return;}
    GetClientRect(h,&work);
    int pad=px(16),w=work.right-2*pad;
    DWORD style=WS_CHILD|WS_VISIBLE|WS_TABSTOP;
    g->edit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",NULL,style|ES_AUTOHSCROLL,pad,pad,w-px(116),px(30),h,NULL,inst,NULL);
    SendMessageW(g->edit,EM_SETLIMITTEXT,255,0);
    SendMessageW(g->edit,EM_SETCUEBANNER,TRUE,(LPARAM)UI(174));
    g->go=CreateWindowW(L"BUTTON",UI(166),style|BS_DEFPUSHBUTTON,pad+w-px(104),pad,px(104),px(30),h,(HMENU)IDOK,inst,NULL);
    g->info=CreateWindowW(L"STATIC",UI(176),
        WS_VISIBLE|WS_CHILD,pad,px(56),w,px(24),h,NULL,inst,NULL);
    g->results=CreateWindowExW(WS_EX_CLIENTEDGE,WC_LISTVIEWW,NULL,style|LVS_REPORT|LVS_SINGLESEL|LVS_SHOWSELALWAYS|LVS_NOSORTHEADER,
        pad,px(84),w,work.bottom-px(100),h,NULL,inst,NULL);
    HWND ctrls[]={g->edit,g->go,g->info,g->results};
    for(int i=0;i<4;i++)SendMessageW(ctrls[i],WM_SETFONT,(WPARAM)font,FALSE);
    themeWindow(h);
    ListView_SetExtendedListViewStyle(g->results,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
    WCHAR *names[]={UI(177),UI(178),UI(179)};
    for(int i=0;i<3;i++){
        LVCOLUMNW c={.mask=LVCF_WIDTH|LVCF_TEXT,.pszText=names[i],.cx=i==0?w/3:i==1?px(76):w-w/3-px(102)};
        ListView_InsertColumn(g->results,i,&c);
    }
    SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)g);
    int was=busy;busy=1;
    EnableWindow(win,FALSE);ShowWindow(h,SW_SHOW);SetFocus(g->edit);
    MSG m;
    while(IsWindow(h)){
        if(GetMessageW(&m,NULL,0,0)<=0){PostQuitMessage(0);break;}
        if(m.message==WM_KEYDOWN && m.wParam==VK_ESCAPE){SendMessageW(h,WM_CLOSE,0,0);continue;}
        if(m.message==WM_KEYDOWN && m.wParam==VK_RETURN && m.hwnd==g->edit){SendMessageW(h,WM_COMMAND,IDOK,0);continue;}
        if(m.message==WM_KEYDOWN && m.wParam==VK_TAB){SetFocus(GetNextDlgTabItem(h,m.hwnd,GetKeyState(VK_SHIFT)<0));continue;}
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    if(g->thread){InterlockedExchange(&g->stop,1);WaitForSingleObject(g->thread,INFINITE);CloseHandle(g->thread);}
    if(IsWindow(h))DestroyWindow(h);
    EnableWindow(win,TRUE);SetActiveWindow(win);SetFocus(list);busy=was;
    g->results=NULL;grepClear(g);free(g);
}
