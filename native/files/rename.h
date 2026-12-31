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
    HWND pattern, find, replace, grid, summary, apply;
    WCHAR folder[N];
} RnPlan;

static int rnValid(const WCHAR *s)
{
    size_t n=wcslen(s);
    if(!n || n>255 || s[n-1]=='.' || s[n-1]==' ' || wcspbrk(s,L"\\/:*?\"<>|")) return 0;
    for(const WCHAR *p=s;*p;p++) if(*p<32) return 0;
    size_t len=wcscspn(s,L".");
    while(len && s[len-1]==' ') --len;
    if(len==3 && (!_wcsnicmp(s,L"CON",3)||!_wcsnicmp(s,L"PRN",3)||!_wcsnicmp(s,L"AUX",3)||!_wcsnicmp(s,L"NUL",3))) return 0;
    if(len==4 && (!_wcsnicmp(s,L"COM",3)||!_wcsnicmp(s,L"LPT",3)) && wcschr(L"0123456789¹²³",s[3])) return 0;
    return !(len==6 && !_wcsnicmp(s,L"CONIN$",6)) && !(len==7 && !_wcsnicmp(s,L"CONOUT$",7));
}
static int rnAppend(WCHAR *s,const WCHAR *v,size_t len)
{
    size_t n=wcslen(s);
    if(n+len>255) return 0;
    memcpy(s+n,v,len*sizeof(WCHAR));
    s[n+len]=0;
    return 1;
}
static int rnMake(RnItem *e,int i,const WCHAR *pattern,const WCHAR *find,const WCHAR *replace)
{
    const WCHAR *ext=(e->stamp.dwFileAttributes&DIR)?NULL:wcsrchr(e->leaf,'.');
    if(!ext || ext==e->leaf) ext=e->leaf+wcslen(e->leaf);
    WCHAR stem[256]={0},num[16];
    e->target[0]=0;
    size_t fl=wcslen(find);
    for(const WCHAR *p=e->leaf;p<ext;) {
        if(fl && fl<=(size_t)(ext-p) && !wcsncmp(p,find,fl)) {
            if(!rnAppend(stem,replace,wcslen(replace))) return 0;
            p+=fl;
        } else if(!rnAppend(stem,p++,1)) return 0;
    }
    for(const WCHAR *p=pattern;*p;) {
        if(!wcsncmp(p,L"{name}",6)) {
            if(!rnAppend(e->target,stem,wcslen(stem))) return 0;
            p+=6;
        } else if(!wcsncmp(p,L"{n}",3)||!wcsncmp(p,L"{n:03}",6)) {
            int pad=p[2]==':';
            fmt(num,L"%0*d",pad?3:1,i+1);
            if(!rnAppend(e->target,num,wcslen(num))) return 0;
            p+=pad?6:3;
        } else if(!rnAppend(e->target,p++,1)) return 0;
    }
    return *e->target && rnAppend(e->target,ext,wcslen(ext)) && rnValid(e->target);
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
    HANDLE f=CreateFileW(s->original,DELETE|FILE_READ_ATTRIBUTES,FILE_SHARE_READ|FILE_SHARE_WRITE,
        NULL,OPEN_EXISTING,FILE_FLAG_OPEN_REPARSE_POINT|FILE_FLAG_BACKUP_SEMANTICS,NULL);
    if(f==INVALID_HANDLE_VALUE) return 0;
    BY_HANDLE_FILE_INFORMATION now,old=e->stamp;
    DWORD length=(DWORD)(wcslen(s->current)*sizeof(WCHAR));
    DWORD capacity=sizeof(FILE_RENAME_INFO)+length;
    FILE_RENAME_INFO *info=calloc(1,capacity);
    int ok=0;
    if(info && GetFileInformationByHandle(f,&now) && now.dwVolumeSerialNumber==old.dwVolumeSerialNumber &&
        now.nFileIndexHigh==old.nFileIndexHigh && now.nFileIndexLow==old.nFileIndexLow &&
        !CompareFileTime(&old.ftCreationTime,&now.ftCreationTime)) {
        info->FileNameLength=length;
        memcpy(info->FileName,s->current,length);
        ok=SetFileInformationByHandle(f,FileRenameInfo,info,capacity);
        s->stamp=now;
    }
    free(info);
    CloseHandle(f);
    return ok;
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
static void rnRefresh(RnPlan *p)
{
    WCHAR pattern[256],find[256],replace[256],label[128];
    GetWindowTextW(p->pattern,pattern,256);
    GetWindowTextW(p->find,find,256);
    GetWindowTextW(p->replace,replace,256);
    rnBuild(p,pattern,find,replace);
    if(p->errors) fmt(label,UI(446),p->errors,p->n);
    else fmt(label,UI(447),p->changed,p->n);
    SetWindowTextW(p->summary,label);
    EnableWindow(p->apply,p->changed && !p->errors);
    InvalidateRect(p->grid,NULL,TRUE);
}
static LRESULT CALLBACK rnProc(HWND h,UINT msg,WPARAM w,LPARAM l)
{
    if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLOREDIT){
        SetTextColor((HDC)w,ink);SetBkColor((HDC)w,surface);return (LRESULT)white;
    }
    if(msg==WM_ERASEBKGND){RECT r;GetClientRect(h,&r);FillRect((HDC)w,&r,white);return 1;}
    RnPlan *p=(RnPlan*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(p) {
        if(msg==WM_CLOSE) {p->close=-1;return 0;}
        if(msg==WM_TIMER && w==1) {KillTimer(h,1);rnRefresh(p);return 0;}
        if(msg==WM_COMMAND) {
            if(HIWORD(w)==EN_CHANGE && p->apply) {
                EnableWindow(p->apply,FALSE);
                SetTimer(h,1,100,NULL);
            } else if(LOWORD(w)==IDCANCEL) p->close=-1;
            else if(LOWORD(w)==IDOK && IsWindowEnabled(p->apply)) {
                rnRefresh(p);
                if(p->changed && !p->errors) p->close=1;
            }
            return 0;
        }
        if(msg==WM_NOTIFY && ((NMHDR*)l)->code==LVN_GETDISPINFOW) {
            LVITEMW *item=&((NMLVDISPINFOW*)l)->item;
            if((item->mask&LVIF_TEXT) && (UINT)item->iItem<(UINT)p->n) {
                RnItem *e=p->items+item->iItem;
                const WCHAR *note=e->problem?e->problem:wcscmp(e->leaf,e->target)?UI(448):UI(449);
                StringCchCopyW(item->pszText,item->cchTextMax,item->iSubItem==0?e->leaf:item->iSubItem==1?e->target:note);
            }
            return 0;
        }
    }
    return DefWindowProcW(h,msg,w,l);
}
static HWND rnControl(HWND h,const WCHAR *cls,const WCHAR *title,int id,DWORD style,int x,int y,int width,int height)
{
    HWND c=CreateWindowExW(0,cls,title,style|WS_CHILD|WS_VISIBLE,px(x),px(y),px(width),px(height),
                           h,(HMENU)(INT_PTR)id,GetModuleHandleW(NULL),NULL);
    SendMessageW(c,WM_SETFONT,(WPARAM)font,FALSE);
    if(!wcscmp(cls,L"EDIT")) SendMessageW(c,EM_SETLIMITTEXT,255,0);
    return c;
}
static HWND rnCreate(RnPlan *p)
{
    WNDCLASSW cls={.lpfnWndProc=rnProc,.lpszClassName=L"VeyndirBatchRename",.hInstance=GetModuleHandleW(NULL),
                   .hCursor=LoadCursorW(NULL,IDC_ARROW),.hbrBackground=white};
    RegisterClassW(&cls);
    DWORD style=WS_CAPTION|WS_SYSMENU|WS_POPUP;
    RECT r={0,0,px(726),px(446)},parent;
    AdjustWindowRect(&r,style,FALSE);
    GetWindowRect(win,&parent);
    int width=r.right-r.left,height=r.bottom-r.top;
    HWND h=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,UI(451),style,
            (parent.left+parent.right-width)/2,(parent.top+parent.bottom-height)/2,width,height,win,NULL,cls.hInstance,NULL);
    if(!h) return NULL;
    SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)p);
    DWORD edit=WS_TABSTOP|WS_BORDER|ES_AUTOHSCROLL;
    rnControl(h,L"STATIC",UI(166),0,0,18,14,174,21);
    rnControl(h,L"STATIC",UI(452),0,0,203,14,173,21);
    rnControl(h,L"STATIC",UI(453),0,0,388,14,300,21);
    p->find=rnControl(h,L"EDIT",L"",10,edit,18,38,172,26);
    p->replace=rnControl(h,L"EDIT",L"",11,edit,203,38,172,26);
    p->pattern=rnControl(h,L"EDIT",L"{name}",12,edit,388,38,320,26);
    rnControl(h,L"STATIC",UI(454),0,0,18,75,690,27);
    p->grid=rnControl(h,WC_LISTVIEWW,L"",13,WS_TABSTOP|WS_BORDER|LVS_REPORT|LVS_OWNERDATA|LVS_NOSORTHEADER,18,105,690,275);
    themeWindow(h);
    ListView_SetExtendedListViewStyle(p->grid,LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
    for(int i=0;i<3;i++) {
        LVCOLUMNW col={.mask=LVCF_TEXT|LVCF_WIDTH,.cx=px(i==2?104:278),.pszText=i==0?UI(455):i==1?UI(45):UI(456)};
        ListView_InsertColumn(p->grid,i,&col);
    }
    ListView_SetItemCount(p->grid,p->n);
    p->summary=rnControl(h,L"STATIC",L"",0,0,18,402,360,25);
    rnControl(h,L"BUTTON",UI(396),IDCANCEL,WS_TABSTOP,448,395,118,34);
    p->apply=rnControl(h,L"BUTTON",UI(146),IDOK,WS_TABSTOP|BS_DEFPUSHBUTTON,577,395,131,34);
    if(!p->pattern||!p->grid||!p->find||!p->replace||!p->apply) {DestroyWindow(h);return NULL;}
    rnRefresh(p);
    return h;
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
    HWND h=NULL;
    if(p.items && p.order) {
        for(int k=0;k<p.n;k++) {
            i=ListView_GetNextItem(list,i,LVNI_SELECTED);
            RnItem *e=p.items+k;
            if(i<0 || i>=visible || !rnValid(view[i]->name) || !(e->leaf=_wcsdup(view[i]->name)) ||
               FAILED(join(path,p.folder,e->leaf)) || !undoStamp(path,&e->stamp)) goto finish;
        }
        h=rnCreate(&p);
    }
finish:
    if(h) {
        EnableWindow(win,FALSE);
        ShowWindow(h,SW_SHOW);
        focusEdit(p.find);
        MSG m;
        while(!p.close) {
            int rc=GetMessageW(&m,NULL,0,0);
            if(rc<=0) {if(!rc) PostQuitMessage((int)m.wParam);break;}
            if(m.message==WM_KEYDOWN && m.wParam==VK_ESCAPE) break;
            if(!IsDialogMessageW(h,&m)) {TranslateMessage(&m);DispatchMessageW(&m);}
        }
        EnableWindow(win,TRUE);
        DestroyWindow(h);
        SetActiveWindow(win);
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
