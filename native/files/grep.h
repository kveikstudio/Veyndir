#pragma once
// No search process at startup. Batches hold only explicit local paths, never
// an unrestricted directory argument. The child has no shell or config file.
typedef struct {
    HWND h,edit,button,info,table;
    HANDLE thread;
    int closing,padding;
    volatile LONG stop,hits,files,errors,skipped;
    int shown;
    WCHAR exe[N],root[N],path[N],line[256];
    WCHAR *rows[500];
} Grep;
CHECK_SEARCH_STATE(Grep);
_Static_assert(sizeof(SECURITY_ATTRIBUTES)==24 && sizeof(STARTUPINFOEXW)==112 &&
    offsetof(STARTUPINFOW,dwFlags)==60 && offsetof(STARTUPINFOW,hStdInput)==80 &&
    offsetof(STARTUPINFOEXW,lpAttributeList)==104 && sizeof(PROCESS_INFORMATION)==24 &&
    PROC_THREAD_ATTRIBUTE_HANDLE_LIST==0x20002 &&
    (EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS)==0x08084000,
    "Blood search process ABI");
extern void lx_grep_search(Grep *,WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t);
int lx_grep_done(Grep *g){return g->stop || g->hits>=ARRAYSIZE(g->rows);}
void lx_grep_error(Grep *g){InterlockedIncrement(&g->errors);}
void lx_grep_skip(Grep *g){InterlockedIncrement(&g->skipped);}
void lx_grep_file(Grep *g){InterlockedIncrement(&g->files);}
void lx_grep_publish(Grep *g,const WCHAR *row,size_t units)
{
    if(lx_grep_done(g))return;
    WCHAR *p=malloc(units*sizeof *p);
    if(!p){lx_grep_error(g);InterlockedExchange(&g->stop,1);return;}
    memcpy(p,row,units*sizeof *p);
    g->rows[g->hits]=p;
    InterlockedIncrement(&g->hits);
}
static DWORD WINAPI grepWorker(void *arg)
{
    Grep *g=arg;
    exposeCloudMetadata();
    cp(g->path,g->root);
    lx_grep_search(g,g->path,N,g->exe,wcslen(g->exe)+1,g->line,wcslen(g->line));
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
