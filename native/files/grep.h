#pragma once
// No search process at startup. Batches hold only explicit local paths, never
// an unrestricted directory argument. The child has no shell or config file.
typedef struct {
    HWND h,edit,button,info,table;
    HANDLE thread;
    int closing,padding;
    volatile LONG stop,hits,files,errors,skipped;
    int shown,base,pos,used;
    WCHAR exe[N],root[N],path[N],line[256],args[N],cmd[N];
    WCHAR *rows[500];
    char incoming[36000];
} Grep;
CHECK_SEARCH_STATE(Grep);
extern int lx_grep_line(WCHAR *,size_t);
extern int lx_grep_quote(const WCHAR *,size_t,WCHAR *,size_t);
extern void lx_grep_search(Grep *,WCHAR *,size_t);
static void grepLine(Grep *g)
{
    if(g->hits>=500 || !g->used) return;
    int n=MultiByteToWideChar(CP_UTF8,0,g->incoming,g->used,NULL,0);
    WCHAR *p=calloc(n+1,sizeof(WCHAR));
    if(!p) { InterlockedExchange(&g->stop,1); return; }
    MultiByteToWideChar(CP_UTF8,0,g->incoming,g->used,p,n);
    if(!lx_grep_line(p,n)){free(p);return;}
    g->rows[g->hits]=p;
    InterlockedIncrement(&g->hits);
}
int lx_grep_done(Grep *g) { return g->stop || g->hits>=500; }
void lx_grep_batch(Grep *g)
{
    if(lx_grep_done(g)||g->pos==g->base)return;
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
        if(lx_grep_done(g)) { TerminateProcess(pi.hProcess,1); break; }
        if(!PeekNamedPipe(rd,NULL,0,NULL,&avail,NULL))break;
        if(!avail) { WaitForSingleObject(pi.hProcess,10); continue; }
        if(!ReadFile(rd,buf,sizeof buf,&n,NULL)||!n)break;
        for(DWORD i=0;i<n;i++) {
            if(buf[i]=='\n') {grepLine(g);g->used=0;}
            else if(g->used<sizeof g->incoming) g->incoming[g->used++]=buf[i];
        }
    }
    if(!lx_grep_done(g)) grepLine(g);
    CloseHandle(rd); rd=NULL;
    while(WaitForSingleObject(pi.hProcess,40)==WAIT_TIMEOUT)
        if(lx_grep_done(g))TerminateProcess(pi.hProcess,1);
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
void lx_grep_error(Grep *g){InterlockedIncrement(&g->errors);}
void lx_grep_skip(Grep *g){InterlockedIncrement(&g->skipped);}
int lx_grep_position(Grep *g){return g->pos;}
void lx_grep_add(Grep *g,const WCHAR *path,int len)
{
    StringCchPrintfW(g->args+g->pos,N-g->pos,L" \"%s\"",path);
    g->pos+=len+3;
    InterlockedIncrement(&g->files);
}
static DWORD WINAPI grepWorker(void *arg)
{
    Grep *g=arg;
    exposeCloudMetadata();
    cp(g->path,g->root);
    // Escape the literal according to the Windows argv quoting rules.
    fmt(g->args,L"bgrep.exe --no-config -F -i -n -H --color never --no-heading -j 1 -m 100 --max-columns 320 --max-columns-preview -e \"");
    WCHAR *out=g->args+wcslen(g->args);
    int n=lx_grep_quote(g->line,wcslen(g->line),out,N-wcslen(g->args)-5);
    if(n<0){InterlockedIncrement(&g->errors);return 0;}
    out+=n;
    wcscpy(out,L"\" --");
    g->pos=g->base=(int)wcslen(g->args);
    lx_grep_search(g,g->path,N);
    return 0;
}
static void grepClear(Grep *g)
{
    ListView_DeleteAllItems(g->table);
    for(int i=0;i<g->hits;i++)free(g->rows[i]);
    g->shown=g->hits=g->errors=g->files=g->stop=g->skipped=0;
}
void lx_grep_tick(Grep *g,int done)
{
    while(g->shown<g->hits){
        int i=g->shown++;
        WCHAR *p=g->rows[i],*num=p+wcslen(p)+1,*txt=num+wcslen(num)+1;
        size_t offset=wcslen(g->root);
        if(!_wcsnicmp(g->root,p,offset)) {p+=offset; if(*p=='\\')p++;}
        LVITEMW item={.mask=LVIF_TEXT,.iItem=i,.pszText=p};
        ListView_InsertItem(g->table,&item);
        ListView_SetItemText(g->table,i,1,num);
        ListView_SetItemText(g->table,i,2,txt);
    }
    WCHAR label[240];
    fmt(label,UI(161),
       !done?UI(162):g->hits==500?UI(163):g->stop?UI(164):UI(165),
       g->hits,g->files,g->skipped,g->errors);
    SetWindowTextW(g->info,label);
}
const WCHAR *lx_grep_path(Grep *g,int row)
{
    return (UINT)row<(UINT)g->shown?g->rows[row]:NULL;
}
int lx_grep_start(Grep *g)
{
    if(!GetWindowTextW(g->edit,g->line,256))return 0;
    grepClear(g);
    if(SetTimer(g->h,1,80,NULL))g->thread=CreateThread(NULL,0,grepWorker,g,0,NULL);
    return g->thread?1:-1;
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
    HWND h=g->h=lx_window_popup(win,L"VeyndirTextSearch",lx_win_search,173,980,580,white,0,
        WS_EX_DLGMODALFRAME,WS_POPUP|WS_CAPTION|WS_SYSMENU,0,NULL);
    if(!h){free(g);return;}
    SearchControls ui={0};
    if(!lx_search_controls(h,NULL,&ui)){DestroyWindow(h);free(g);return;}
    g->edit=ui.edit;g->button=ui.button;g->info=ui.info;g->table=ui.table;
    SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)g);
    int was=busy;busy=1;
    lx_modal_begin(win,h,g->edit);
    lx_dialog(D_SEARCH,h,g->edit,NULL);
    if(g->thread){InterlockedExchange(&g->stop,1);WaitForSingleObject(g->thread,INFINITE);CloseHandle(g->thread);}
    lx_modal_end(win,h,list);busy=was;
    g->table=NULL;grepClear(g);free(g);
}
