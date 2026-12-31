#pragma once
#include <wincrypt.h>

// All state is allocated on demand. A worker first lists metadata and opens only
// files whose size occurs more than once. SHA-256 narrows the candidate set;
// only byte-for-byte matches appear in the read-only list.
#define DUP_MAX_FILES 65536
#define DUP_MAX_PATH_BYTES (8u*1024*1024)
#define DUP_MAX_RESULTS 4096
#define DUP_CHUNK 65536
typedef struct {
    WCHAR *path;
    U size,id;
    BYTE digest[32];
} DupFile;
typedef struct { WCHAR *path; U size; int group; } DupRow;
typedef struct {
    HWND h,table,info,button;
    BOOL closing;
    HANDLE thread;
    HCRYPTPROV provider;
    volatile LONG stop,files,hashed,skipped,shown,groups,limited,error,phase;
    DupFile *all;
    int capacity;
    size_t names;
    WCHAR path[N];
    BYTE left[DUP_CHUNK],right[DUP_CHUNK];
    DupRow rows[DUP_MAX_RESULTS];
} DupScan;

static BOOL dupAllowed(DWORD a)
{
    return a!=INVALID_FILE_ATTRIBUTES &&
        !(a&(LINK|FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS));
}
static void dupAdd(DupScan *d,U size)
{
    size_t cost=(wcslen(d->path)+1)*sizeof(WCHAR);
    if(d->files>=DUP_MAX_FILES || d->names+cost>DUP_MAX_PATH_BYTES) {
        InterlockedExchange(&d->limited,1);return;
    }
    if(d->files==d->capacity){
        int n=d->capacity?d->capacity*2:128;
        DupFile *p=realloc(d->all,n*sizeof *p);
        if(!p){InterlockedExchange(&d->error,1);return;}
        d->all=p;d->capacity=n;
    }
    WCHAR *name=_wcsdup(d->path);
    if(!name){InterlockedExchange(&d->error,1);return;}
    d->all[d->files]=(DupFile){.path=name,.size=size};
    d->names+=cost;
    InterlockedIncrement(&d->files);
}
static void dupWalk(DupScan *d,int depth)
{
    size_t len=wcslen(d->path);
    if(!len || len>N-265 || depth>=128){InterlockedIncrement(&d->skipped);return;}
    if(d->path[len-1]!='\\')d->path[len++]='\\';
    wcscpy(d->path+len,L"*");
    WIN32_FIND_DATAW f;
    HANDLE find=cloudFindFirst(d->path,&f,0);
    if(find==INVALID_HANDLE_VALUE){
        if(GetLastError()!=ERROR_FILE_NOT_FOUND)InterlockedIncrement(&d->skipped);
        return;
    }
    for(;;){
        if(d->stop || d->error || d->limited)break;
        if(!dots(f.cFileName)){
            if(!dupAllowed(f.dwFileAttributes))InterlockedIncrement(&d->skipped);
            else{
                wcscpy(d->path+len,f.cFileName);
                if(f.dwFileAttributes&DIR)dupWalk(d,depth+1);
                else if(bytes(&f))dupAdd(d,bytes(&f));
                else InterlockedIncrement(&d->skipped);
            }
        }
        if(!FindNextFileW(find,&f)){
            if(GetLastError()!=ERROR_NO_MORE_FILES)InterlockedIncrement(&d->skipped);
            break;
        }
    }
    FindClose(find);
}
static int dupSizeOrder(const void *a,const void *b)
{
    U x=((const DupFile*)a)->size,y=((const DupFile*)b)->size;
    return (y>x)-(y<x);
}
static int dupHashOrder(const void *a,const void *b)
{
    const DupFile *x=a,*y=b;
    int order=memcmp(x->digest,y->digest,32);
    if(order)return order;
    return (x->id>y->id)-(x->id<y->id);
}
// Bind size and identity to the open handle. Deny concurrent writers and do not
// follow a replacement reparse point, even when the path changed after listing.
static HANDLE dupReadHandle(DupFile *f,BOOL first)
{
    HANDLE h=CreateFileW(f->path,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,
        FILE_FLAG_SEQUENTIAL_SCAN|FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_OPEN_NO_RECALL,NULL);
    if(h==INVALID_HANDLE_VALUE)return h;
    BY_HANDLE_FILE_INFORMATION info;
    if(GetFileInformationByHandle(h,&info) && dupAllowed(info.dwFileAttributes) &&
       !(info.dwFileAttributes&DIR) && f->size==(((U)info.nFileSizeHigh<<32)|info.nFileSizeLow)){
        U id=((U)info.nFileIndexHigh<<32)|info.nFileIndexLow;
        if(first) f->id=id;
        if(f->id==id)return h;
    }
    CloseHandle(h);return INVALID_HANDLE_VALUE;
}
static BOOL dupHash(DupScan *d,DupFile *f)
{
    HANDLE h=dupReadHandle(f,TRUE);
    if(h==INVALID_HANDLE_VALUE)return FALSE;
    HCRYPTHASH hash=0;
    BOOL ok=FALSE;
    if(!CryptCreateHash(d->provider,CALG_SHA_256,0,0,&hash)){
        InterlockedExchange(&d->error,1);
    }else{
        U remaining=f->size;
        while(remaining && !d->stop){
            DWORD n=0,want=(DWORD)min(remaining,DUP_CHUNK);
            if(!ReadFile(h,d->left,want,&n,NULL) || !n)break;
            if(!CryptHashData(hash,d->left,n,0)){InterlockedExchange(&d->error,1);break;}
            remaining-=n;
        }
        DWORD n=32;
        if(!remaining){
            ok=CryptGetHashParam(hash,HP_HASHVAL,f->digest,&n,0) && n==32;
            if(!ok)InterlockedExchange(&d->error,1);
        }
        CryptDestroyHash(hash);
    }
    CloseHandle(h);
    if(ok)InterlockedIncrement(&d->hashed);
    return ok;
}
static BOOL dupSame(DupScan *d,HANDLE left,DupFile *other)
{
    HANDLE right=dupReadHandle(other,FALSE);
    if(right==INVALID_HANDLE_VALUE){InterlockedIncrement(&d->skipped);return FALSE;}
    U remain=other->size;
    LARGE_INTEGER zero={0};
    if(SetFilePointerEx(left,zero,NULL,FILE_BEGIN)){
        while(remain && !d->stop){
            DWORD n=0,m=0,want=(DWORD)min(remain,DUP_CHUNK);
            if(!ReadFile(left,d->left,want,&n,NULL) || n!=want ||
               !ReadFile(right,d->right,want,&m,NULL) || m!=want || memcmp(d->left,d->right,n))break;
            remain-=n;
        }
    }
    CloseHandle(right);
    if(remain)InterlockedIncrement(&d->skipped);
    return remain==0;
}
static void dupConfirm(DupScan *d,DupFile *set,int n)
{
    qsort(set,n,sizeof *set,dupHashOrder);
    for(int i=0;i<n-1 && !d->stop;){
        int end=i+1;
        while(end<n && !memcmp(set[i].digest,set[end].digest,32))end++;
        if(end>i+1){
            HANDLE left=dupReadHandle(set+i,FALSE);
            if(left==INVALID_HANDLE_VALUE)InterlockedExchangeAdd(&d->skipped,end-i);
            else{
                int group=0;
                for(int j=i+1;j<end && !d->stop;j++){
                    // Within one fixed volume, hard links to the same file count once.
                    if(set[j].id && set[j].id==set[j-1].id){InterlockedIncrement(&d->skipped);continue;}
                    if(d->shown>DUP_MAX_RESULTS-(group?1:2)){
                        InterlockedExchange(&d->limited,2);break;
                    }
                    if(!dupSame(d,left,set+j))continue;
                    LONG next=d->shown;
                    if(!group){
                        group=InterlockedIncrement(&d->groups);
                        d->rows[next++]=(DupRow){set[i].path,set[i].size,group};
                        set[i].path=NULL;
                    }
                    d->rows[next++]=(DupRow){set[j].path,set[j].size,group};
                    set[j].path=NULL;
                    // Publish only fully initialized rows. UI owns them until close.
                    InterlockedExchange(&d->shown,next);
                }
                CloseHandle(left);
            }
        }
        if(d->limited==2)return;
        i=end;
    }
}
static DWORD WINAPI dupWorker(void *arg)
{
    DupScan *d=arg;
    SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_BEGIN);
    exposeCloudMetadata();
    dupWalk(d,0);
    if(!d->stop && !d->error && d->files>1){
        InterlockedExchange(&d->phase,1);
        qsort(d->all,d->files,sizeof *d->all,dupSizeOrder);
        for(int i=0;i<d->files && !d->stop && !d->error && d->limited!=2;){
            int end=i+1;
            while(end<d->files && d->all[end].size==d->all[i].size)end++;
            if(end>i+1){
                if(!d->provider && !CryptAcquireContextW(&d->provider,NULL,NULL,PROV_RSA_AES,CRYPT_VERIFYCONTEXT|CRYPT_SILENT)){
                    InterlockedExchange(&d->error,1);break;
                }
                int used=0;
                for(int j=i;j<end && !d->stop && !d->error;j++){
                    if(dupHash(d,d->all+j)){
                        DupFile tmp=d->all[i+used];d->all[i+used++]=d->all[j];d->all[j]=tmp;
                    }else InterlockedIncrement(&d->skipped);
                }
                if(used>1 && !d->stop && !d->error)dupConfirm(d,d->all+i,used);
            }
            i=end;
        }
    }
    if(d->provider)CryptReleaseContext(d->provider,0);
    for(int i=0;i<d->files;i++)free(d->all[i].path);
    free(d->all);d->all=NULL;
    return 0;
}

static void dupTick(DupScan *d)
{
    BOOL done=WaitForSingleObject(d->thread,0)==WAIT_OBJECT_0;
    LONG count=InterlockedCompareExchange(&d->shown,0,0);
    if(ListView_GetItemCount(d->table)!=count)
        ListView_SetItemCountEx(d->table,count,LVSICF_NOSCROLL|LVSICF_NOINVALIDATEALL);
    WCHAR info[512];
    const WCHAR *state=done ? d->error?UI(635):d->stop?UI(164):d->limited?UI(163):count?UI(165):UI(637)
                            : d->stop?UI(638):d->phase?UI(633):UI(632);
    fmt(info,UI(634),state,d->files,d->hashed,d->groups,count,d->skipped);
    SetWindowTextW(d->info,info);
    if(done){
        KillTimer(d->h,1);
        CloseHandle(d->thread);d->thread=NULL;
        if(d->closing){DestroyWindow(d->h);return;}
        SetWindowTextW(d->button,UI(210));
        EnableWindow(d->button,TRUE);
        SetFocus(count?d->table:d->button);
    }
}
static LRESULT CALLBACK dupProc(HWND h,UINT msg,WPARAM w,LPARAM l)
{
    DupScan *d=(DupScan*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(!d)return DefWindowProcW(h,msg,w,l);
    if(msg==WM_CTLCOLORSTATIC){
        SetTextColor((HDC)w,ink);SetBkColor((HDC)w,surface);return (LRESULT)white;
    }
    if(msg==WM_ERASEBKGND){RECT r;GetClientRect(h,&r);FillRect((HDC)w,&r,white);return 1;}
    if(msg==WM_TIMER && d->thread){dupTick(d);return 0;}
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(w)==IDOK)){
        if(!d->thread)DestroyWindow(h);
        else{
            if(msg==WM_CLOSE)d->closing=TRUE;
            InterlockedExchange(&d->stop,1);
            CancelSynchronousIo(d->thread);
            EnableWindow(d->button,FALSE);
        }
        return 0;
    }
    if(msg==WM_NOTIFY && ((NMHDR*)l)->hwndFrom==d->table){
        NMHDR *note=(NMHDR*)l;
        if(note->code==LVN_GETDISPINFOW){
            LVITEMW *item=&((NMLVDISPINFOW*)l)->item;
            if((item->mask&LVIF_TEXT) && item->iItem>=0 && item->iItem<ListView_GetItemCount(d->table)){
                DupRow *row=&d->rows[item->iItem];
                WCHAR value[48];
                if(item->iSubItem==0)fmt(value,L"%d",row->group);
                if(item->iSubItem==1)pretty(row->size,value);
                StringCchCopyW(item->pszText,item->cchTextMax,item->iSubItem==2?row->path:value);
            }
            return 0;
        }
        if(note->code==NM_DBLCLK || note->code==NM_RETURN){
            int i=note->code==NM_DBLCLK ? ((NMITEMACTIVATE*)l)->iItem:ListView_GetNextItem(d->table,-1,LVNI_SELECTED);
            if(i>=0 && i<ListView_GetItemCount(d->table)){
                const WCHAR *path=d->rows[i].path;
                PIDLIST_ABSOLUTE pid=NULL;
                if(dupAllowed(GetFileAttributesW(path)) && SUCCEEDED(SHParseDisplayName(path,NULL,&pid,0,NULL))){
                    SHOpenFolderAndSelectItems(pid,0,NULL,0);CoTaskMemFree(pid);
                }
            }
            return 0;
        }
    }
    return DefWindowProcW(h,msg,w,l);
}
static void duplicatesOpen(void)
{
    if(cwd[1]!=':' || GetDriveTypeW((WCHAR[]){cwd[0],':','\\',0})!=DRIVE_FIXED ||
       !dupAllowed(GetFileAttributesW(cwd))){issue(UI(636));return;}
    DupScan *d=calloc(1,sizeof *d);
    if(!d){issue(UI(635));return;}
    cp(d->path,cwd);
    HINSTANCE inst=GetModuleHandleW(NULL);
    WNDCLASSW cls={.lpfnWndProc=dupProc,.hInstance=inst,.lpszClassName=L"VeyndirDuplicates",
        .hCursor=LoadCursorW(NULL,IDC_ARROW)};
    RegisterClassW(&cls);
    MONITORINFO mi={.cbSize=sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(win,MONITOR_DEFAULTTONEAREST),&mi);
    RECT work=mi.rcWork;
    int width=min(px(996),work.right-work.left),height=min(px(576),work.bottom-work.top);
    HWND h=d->h=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,UI(630),
        WS_POPUP|WS_CAPTION|WS_SYSMENU,(work.right+work.left-width)/2,(work.top+work.bottom-height)/2,width,height,win,NULL,inst,NULL);
    if(!h){free(d);issue(UI(635));return;}
    SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)d);
    GetClientRect(h,&work);
    int pad=px(16),w=work.right-2*pad;
    DWORD style=WS_CHILD|WS_VISIBLE;
    HWND title=CreateWindowW(L"STATIC",cwd,style|SS_PATHELLIPSIS|SS_NOPREFIX,pad,pad,w-px(144),px(26),h,NULL,inst,NULL);
    d->button=CreateWindowW(L"BUTTON",UI(168),style|WS_TABSTOP,pad+w-px(128),px(12),px(128),px(32),h,(HMENU)IDOK,inst,NULL);
    d->info=CreateWindowW(L"STATIC",UI(632),style,pad,px(51),w,px(40),h,NULL,inst,NULL);
    d->table=CreateWindowExW(WS_EX_CLIENTEDGE,WC_LISTVIEWW,NULL,style|WS_TABSTOP|LVS_REPORT|LVS_OWNERDATA|
        LVS_SINGLESEL|LVS_SHOWSELALWAYS|LVS_NOSORTHEADER,pad,px(92),w,work.bottom-px(155),h,NULL,inst,NULL);
    HWND help=CreateWindowW(L"STATIC",UI(639),style,pad,work.bottom-px(53),w,px(46),h,NULL,inst,NULL);
    HWND controls[]={title,d->button,d->info,d->table,help};
    for(int i=0;i<5;i++)SendMessageW(controls[i],WM_SETFONT,(WPARAM)(i?font:bold),FALSE);
    themeWindow(h);
    ListView_SetExtendedListViewStyle(d->table,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
    const WCHAR *names[]={UI(631),UI(289),UI(207)};
    for(int i=0;i<3;i++){
        LVCOLUMNW col={.mask=LVCF_WIDTH|LVCF_TEXT,.pszText=(WCHAR*)names[i],.cx=i==0?px(90):i==1?px(121):w-px(236)};
        ListView_InsertColumn(d->table,i,&col);
    }
    if(!d->table || !d->button || !SetTimer(h,1,100,NULL) || !(d->thread=CreateThread(NULL,0,dupWorker,d,0,NULL))){
        DestroyWindow(h);free(d);issue(UI(635));return;
    }
    int was=busy;busy=1;
    EnableWindow(win,FALSE);ShowWindow(h,SW_SHOW);SetFocus(d->table);
    MSG m;
    while(IsWindow(h)){
        if(GetMessageW(&m,NULL,0,0)<=0){PostQuitMessage(0);break;}
        if(m.message==WM_KEYDOWN && m.wParam==VK_ESCAPE){SendMessageW(h,WM_CLOSE,0,0);continue;}
        if(m.message==WM_KEYDOWN && m.wParam==VK_TAB){SetFocus(GetNextDlgTabItem(h,m.hwnd,GetKeyState(VK_SHIFT)<0));continue;}
        if(m.message==WM_KEYDOWN && m.wParam==VK_RETURN && m.hwnd==d->button){SendMessageW(h,WM_COMMAND,IDOK,0);continue;}
        TranslateMessage(&m);DispatchMessageW(&m);
    }
    if(d->thread){InterlockedExchange(&d->stop,1);CancelSynchronousIo(d->thread);WaitForSingleObject(d->thread,INFINITE);CloseHandle(d->thread);}
    if(IsWindow(h))DestroyWindow(h);
    EnableWindow(win,TRUE);SetActiveWindow(win);SetFocus(list);busy=was;
    for(int i=0;i<d->shown;i++)free(d->rows[i].path);
    free(d);
}
