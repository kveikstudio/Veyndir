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
    LPTHREAD_START_ROUTINE worker;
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
_Static_assert(offsetof(Grep,shown)==76 && offsetof(Grep,exe)==80 && offsetof(Grep,root)==65616 &&
    offsetof(Grep,line)==196688 && offsetof(Grep,rows)==197200 && offsetof(Grep,worker)==201200 &&
    sizeof(Grep)==201208 && sizeof(LVITEMW)==88,"Blood grep panel ABI");
int lx_grep_count(Grep *g){return g->hits;}
int lx_grep_busy(int value){int was=busy;busy=value;return was;}
void lx_grep_status(Grep *g,int done)
{
    WCHAR label[240];
    fmt(label,UI(161),
       !done?UI(162):g->hits==500?UI(163):g->stop?UI(164):UI(165),
       g->hits,g->files,g->skipped,g->errors);
    SetWindowTextW(g->info,label);
}
extern void lx_grep_open(HWND,HWND,const WCHAR *,WNDPROC,LPTHREAD_START_ROUTINE,HBRUSH,const WCHAR *,size_t);
static void grepOpen(void)
{
    lx_grep_open(win,list,L"VeyndirTextSearch",lx_win_search,grepWorker,white,cwd,wcslen(cwd)+1);
}
