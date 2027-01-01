// Isolated entry point. The production implementation and all adapters
// are included unchanged. Intercept startup and the application's confirmation
// dialogs in this test executable. The shell still executes real operations.
#define UNICODE
#define _UNICODE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
static int testReply=IDNO;
#define MessageBoxW(owner,body,caption,flags) testReply
#define VEYNDIR_CONFLICT_TEST
#define lx_start lx_desktop_start
#include "app.c"
#undef lx_start
#undef MessageBoxW
#include <stdio.h>

#define MUST(x) do {if(!(x)){fprintf(stderr,"failed at %d, win32 %lu\n",__LINE__,GetLastError());return 1;}}while(0)
static int officeTest(void)
{
    MUST(SUCCEEDED(CoInitializeEx(NULL,COINIT_APARTMENTTHREADED)));
    MUST(CreateDirectoryW(L"word",NULL));
    const char *xml[]={
        "<!DOCTYPE document [<!ENTITY x 'ignored'>]><document><p><t>&x;</t></p></document>",
        "<document><p><t>prefix</t></p><bad></document>",
        "<document><p><t>bounded</t></p></document>",
        "<document><p><t>"
    };
    for(int i=0;i<4;i++){
        FILE *f=_wfopen(L"word\\document.xml",L"wb");
        MUST(f && fputs(xml[i],f)>=0);
        if(i>=2){
            char chunk[4096];
            memset(chunk,i==2?' ':'X',sizeof chunk);
            for(int j=0;j<(i==2?1537:17);j++) MUST(fwrite(chunk,1,sizeof chunk,f)==sizeof chunk);
            if(i==3) MUST(fputs("</t></p></document>",f)>=0);
        }
        MUST(fclose(f)==0);
        LxArchiveJob *job=calloc(1,sizeof *job);
        MUST(job && GetCurrentDirectoryW(N,job->source));
        WCHAR *names[]={L"word"};
        job->names=names;
        job->count=1;
        MUST(arPack(job));
        WCHAR name[64],path[N];
        fmt(name,L"edge-%d.docx",i);
        MUST(GetFullPathNameW(name,N,path,NULL) && MoveFileW(job->output,path));
        free(job);
        WCHAR *preview=officePreview(path);
        if(i==0) MUST(!preview);
        else {
            MUST(preview && wcsstr(preview,UI(367)));
            if(i==1) MUST(!wcsncmp(preview,L"prefix",6));
            if(i==2) MUST(!wcsncmp(preview,L"bounded",7));
            if(i==3) MUST(wcsspn(preview,L"X")==65535);
        }
        free(preview);
    }
    CoUninitialize();
    puts("PASS DOCX rejects DTD, marks malformed XML, limits members to 6 MiB and output to 65535 units");
    return 0;
}
static int archiveTest(void)
{
    LxArchiveJob *j=calloc(1,sizeof *j);
    MUST(j);
    WCHAR root[MAX_PATH];
    DWORD length=GetCurrentDirectoryW(MAX_PATH,root);
    MUST(length && length<MAX_PATH);
    MUST(join(j->output,root,L"cases")==0);
    MUST(CreateDirectoryW(j->output,NULL));
    MUST(arPath(j,L"./",1));
    MUST(arPath(j,L"nested\\a/file",0));
    MUST(PathFileExistsW(L"cases\\nested\\a"));
    MUST(!arPath(j,L"missing/../unsafe",0));
    MUST(!PathFileExistsW(L"cases\\missing"));
    MUST(!arPath(j,L"/abs",0));
    MUST(!arPath(j,L"folder/CONIN$.txt",0));
    MUST(arPath(j,L"folder/na\u00efve.txt",0));
    MUST(arPath(j,L"folder/\u65e5\u672c",1));
    MUST(arPath(j,L"folder/\u65e5\u672c/x.txt",0));
    HANDLE f=CreateFileW(j->work,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    MUST(f!=INVALID_HANDLE_VALUE);
    enum { PAYLOAD=2*LX_AR_BUFFER+3 };
    BYTE *data=malloc(PAYLOAD),*restored=malloc(PAYLOAD+1);
    MUST(data && restored);
    for(int i=0;i<PAYLOAD;i++)data[i]=(BYTE)((i*37)^(i>>12));
    DWORD n=0; MUST(WriteFile(f,data,PAYLOAD,&n,NULL) && n==PAYLOAD); CloseHandle(f);
    cp(j->source,j->output);
    // Exercise collision handling and handle-only cleanup on a failed pack.
    f=lx_pack_output(j->source,wcslen(j->source),L"folder",6,j->output,N);
    MUST(f!=INVALID_HANDLE_VALUE && lx_pack_close(f,1)==1);
    WCHAR previous[MAX_PATH];
    cp(previous,j->output);
    f=lx_pack_output(j->source,wcslen(j->source),L"folder",6,j->output,N);
    MUST(f!=INVALID_HANDLE_VALUE && !wcscmp(PathFindFileNameW(j->output),L"folder (2).zip"));
    MUST(lx_pack_close(f,0)==-1 && !PathFileExistsW(j->output) && PathFileExistsW(previous));
    WCHAR *names[]={L"folder"};j->names=names;j->count=1;
    MUST(arPack(j));
    MUST(!wcscmp(PathFindFileNameW(j->output),L"folder (2).zip"));
    MUST(archiveType(j->output)==1);
    ArBrowser *b=calloc(1,sizeof *b); MUST(b); b->refs=2;
    cp(b->source,j->output);
    abRead(b);
    MUST(!b->failed&&b->count==3&&!b->incomplete);
    abRows(b); MUST(b->shown==1&&b->rows[0].folder);
    cp(b->prefix,L"folder/"); abRows(b); MUST(b->shown==1&&b->rows[0].folder);
    cp(b->prefix,L"folder/\u65e5\u672c/"); abRows(b); MUST(b->shown==1&&!b->rows[0].folder);
    abDrop(b);
    cp(j->source,j->output);
    j->selection=L"folder/\u65e5\u672c/";j->count=0;
    MUST(arUnpack(j));
    MUST(join(j->work,j->output,L"folder\\\u65e5\u672c\\x.txt")==0);
    f=CreateFileW(j->work,GENERIC_READ,0,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL); MUST(f!=INVALID_HANDLE_VALUE);
    MUST(ReadFile(f,restored,PAYLOAD+1,&n,NULL) && n==PAYLOAD && !memcmp(data,restored,PAYLOAD));
    CloseHandle(f);
    free(data);free(restored);
    free(j);
    puts("PASS native path validation, ZIP packing, archive browser, selective extraction and three-block byte equality");
    return 0;
}

static int storageTest(void)
{
    MUST(GetCurrentDirectoryW(MAX_PATH,pinFile)<MAX_PATH && *pinFile);
    MUST(PathAppendW(pinFile,L"places.ini"));
    MUST(!PathFileExistsW(pinFile));
    WCHAR candidates[10][MAX_PATH];
    for(int i=0;i<10;i++) fmt(candidates[i],L"C:\\demo%d",i);
    UINT duplicates=0,overflow=0;int last=-1;
    MUST(applyPins(candidates,10,&duplicates,&overflow,&last)==10 && last==9);
    cp(cwd,L"C:\\Demo3");
    MUST(applyPins(NULL,1,&duplicates,&overflow,&last)==1);
    cp(candidates[0],L"C:\\demo8");
    cp(candidates[1],L"C:\\Other");
    cp(candidates[2],L"C:\\other");
    cp(candidates[3],L"C:\\extra");
    MUST(applyPins(candidates,4,&duplicates,&overflow,&last)==1 && last==1 && duplicates==2 && overflow==1);
    WCHAR value[MAX_PATH];
    GetPrivateProfileStringW(L"Orte",L"3",L"",value,MAX_PATH,pinFile);
    MUST(!wcscmp(value,L"C:\\Other"));
    MUST(applyPins(NULL,1,&duplicates,&overflow,&last)==0 && overflow==2);
    cp(cwd,L"C:\\Other");
    MUST(applyPins(NULL,1,&duplicates,&overflow,&last)==1);
    cp(cwd,L"C:\\\u65e5\u672c\\\u00dcbersicht");
    MUST(applyPins(NULL,1,&duplicates,&overflow,&last)==1);
    MUST(!placeCount && !basePlaces);
    pins();
    MUST(placeCount==10 && !wcscmp(places[3],cwd));
    MUST(applyPins(NULL,1,&duplicates,&overflow,&last)==1);
    pins();
    MUST(placeCount==9 && !wcscmp(places[3],L"C:\\demo4"));
    placeCount=0;
    Row demo[13]={0};Row *ptr[13];
    for(int i=0;i<13;i++){demo[i].bytes=i+1;ptr[i]=&demo[i];}
    demo[0].state=1;demo[1].state=2;
    rows=ptr;count=13;
    UsagePanel p={0};
    usageRank(&p);
    MUST(p.n==10 && p.nboxes==11 && p.total==90 && p.items[10].value==5 && p.incomplete==1 && p.items[0].id==12);
    p.current=1;demo[12].bytes=1;usageRank(&p);
    MUST(p.current==0 && p.items[0].id==11);
    lx_usage_tiles(p.items,p.nboxes,p.total,0,0,1600,900);
    int area=0;
    for(int i=0;i<p.nboxes;i++){
        RECT r=p.items[i].tile;
        area+=(r.right-r.left)*(r.bottom-r.top);
    }
    MUST(area==1600*900);
    rows=NULL;
    count=0;
    puts("PASS favorite slots, duplicates, limits, Unicode sidebar reload, removal and treemap coverage");
    return 0;
}

extern UINT lx_test_drop(FileBatch *,HDROP);
extern U lx_test_lines(FileBatch *,UINT,WCHAR *,U);

static int galleryTest(void)
{
    IWICImagingFactory *factory=NULL;
    MUST(SUCCEEDED(CoCreateInstance(&galClass,NULL,CLSCTX_INPROC_SERVER,&galIID,(void **)&factory)));
    MUST(CreateDirectoryW(L"pictures",NULL));
    BYTE bitmap[58]={'B','M',58,[10]=54,[14]=40,[18]=1,[22]=1,[26]=1,[28]=24,[34]=4,[54]=7,37,173};
    DWORD written=0;
    HANDLE h=CreateFileW(L"pictures\\red.bmp",GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    MUST(h!=INVALID_HANDLE_VALUE && WriteFile(h,bitmap,sizeof bitmap,&written,NULL) && written==sizeof bitmap);
    CloseHandle(h);
    GalRequest *q=calloc(1,sizeof *q+MAX_PATH*sizeof(WCHAR));
    MUST(q && GetFullPathNameW(L"pictures",MAX_PATH,q->name,NULL));
    DecodeContext ctx={factory,q};
    lx_tile_decode_job(&ctx,COVER,0,8);
    MUST(q->data && q->w==157 && q->h==117);
    DWORD *pixels=(DWORD *)q->data;
    MUST(pixels[40*q->w+60]==0xffad2507);
    free(q->data);
    MUST(GetFullPathNameW(L"pictures\\red.bmp",MAX_PATH,q->name,NULL));
    lx_tile_decode_job(&ctx,PHOTO,1,0);
    MUST(q->data && q->w==1 && q->h==1);
    free(q->data);
    free(q);
    IWICImagingFactory_Release(factory);
    extern int lx_tile_lookup(BYTE *,size_t,const int *,size_t,int,const WCHAR *,size_t,U,DWORD,unsigned,int *);
    BYTE recent[2]={0};
    int items[2]={0},type=-1;
    MUST(lx_tile_lookup(recent,2,items,2,4,L"red.bmp",7,58,0,0,&type)==-1 && type==PHOTO);
    MUST(!lx_tile_lookup(recent,2,items,2,4,L"red.bmp",7,58,FILE_ATTRIBUTE_OFFLINE,0,&type));
    MUST(lx_tile_lookup(recent,2,items,2,4,L"pictures",8,0,DIR,8,&type)==-1 && type==COVER);
    puts("PASS WIC folder cover pixels, compact photo, cache slot and offline skip");
    return 0;
}

static int receivedCommand;
static LRESULT CALLBACK dialogProbe(HWND window,UINT message,WPARAM w,LPARAM l)
{
    if(message==WM_COMMAND && HIWORD(w)==0){
        receivedCommand=LOWORD(w);
        ShowWindow(window,SW_HIDE);
        return 0;
    }
    return DefWindowProcW(window,message,w,l);
}
static int modalTest(void)
{
    WNDCLASSW cls={.lpfnWndProc=dialogProbe,.hInstance=GetModuleHandleW(NULL),.lpszClassName=L"VeyndirTestModal"};
    MUST(RegisterClassW(&cls));
    HWND h=CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"",WS_POPUP,0,0,1,1,NULL,NULL,cls.hInstance,NULL);
    MUST(h);
    HWND btn=CreateWindowW(L"BUTTON",L"",WS_CHILD|WS_VISIBLE,0,0,1,1,h,(HMENU)IDCANCEL,cls.hInstance,NULL);
    MUST(btn);
    for(int i=0;i<2;i++){
        ShowWindow(h,SW_SHOWNOACTIVATE);
        receivedCommand=0;
        MUST(PostMessageW(i?btn:h,WM_KEYDOWN,VK_RETURN,0));
        MUST(PostMessageW(h,WM_KEYDOWN,VK_ESCAPE,0));
        lx_dialog(D_PASSWORD,h,btn,NULL);
        MUST(receivedCommand==(i?IDCANCEL:IDOK));
        MSG leftover;
        while(PeekMessageW(&leftover,h,WM_KEYDOWN,WM_KEYDOWN,PM_REMOVE)){}
    }
    ShowWindow(h,SW_SHOWNOACTIVATE);
    Tour tour={.h=h,.edit=btn,.matches=3};
    for(int i=0;i<3;i++)tour.button[i]=btn;
    MUST(PostMessageW(btn,WM_KEYDOWN,VK_UP,0) && PostMessageW(btn,WM_KEYDOWN,VK_ESCAPE,0));
    lx_dialog(D_TOUR,h,btn,&tour);
    MUST(tour.selected==2);
    MUST(PostMessageW(btn,WM_KEYDOWN,VK_ESCAPE,0));
    lx_dialog(D_BROWSER,h,btn,NULL);
    MUST(PostMessageW(h,WM_KEYDOWN,VK_ESCAPE,0));
    int choice=0;
    lx_dialog(D_CONFLICT,h,NULL,&choice);
    MUST(choice==0);
    PostQuitMessage(37);
    lx_dialog(D_STANDARD,h,NULL,NULL);
    MSG quit;
    MUST(PeekMessageW(&quit,NULL,WM_QUIT,WM_QUIT,PM_REMOVE) && quit.message==WM_QUIT && quit.wParam==37);
    DestroyWindow(h);
    puts("PASS dialog Enter and Cancel, tour wrap, browser and conflict Escape, preserved WM_QUIT code");
    return 0;
}
static int conflictTest(void)
{
    MUST(CreateDirectoryW(L"left-source",NULL) && CreateDirectoryW(L"right-source",NULL));
    MUST(CreateDirectoryW(L"target-dir",NULL));
    const WCHAR *relative[]={L"right-source\\Report.txt",L"left-source\\report.txt",
                             L"left-source\\Report (2).txt",L"left-source\\zz.txt"};
    WCHAR paths[4][MAX_PATH],target[MAX_PATH],*selection[4];
    MUST(GetFullPathNameW(L"target-dir",MAX_PATH,target,NULL)<MAX_PATH);
    for(int i=0;i<4;i++){
        MUST(GetFullPathNameW(relative[i],MAX_PATH,paths[i],NULL)<MAX_PATH);
        selection[i]=paths[i];
        FILE *f=_wfopen(paths[i],L"wb");
        MUST(f && fprintf(f,"%.*s",i+1,"abcd")==i+1 && !fclose(f));
    }
    undoTarget=target;
    ConflictPlan plan={0};
    MUST(conflictBuild(&plan,selection,4,0));
    MUST(plan.countConflicts==1 && plan.conflicts[0]==&plan.entries[1]);
    MUST(plan.entries[1].otherSource==paths[0] && plan.entries[1].existing.nFileSizeLow==1);
    MUST(!wcscmp(plan.entries[1].alternate,L"report (3).txt"));
    MUST(conflictReady(&plan.entries[1]));
    MUST(CopyFileW(paths[3],L"target-dir\\Report (3).txt",TRUE));
    MUST(!conflictReady(&plan.entries[1]));
    conflictFree(&plan);
    MUST(CopyFileW(paths[3],L"target-dir\\Report.txt",TRUE));
    MUST(conflictBuild(&plan,selection,4,0));
    MUST(plan.countConflicts==2 && !plan.entries[0].otherSource && plan.entries[0].existing.nFileSizeLow==4);
    MUST(!wcscmp(plan.entries[0].alternate,L"Report (4).txt"));
    MUST(!wcscmp(plan.entries[1].alternate,L"report (5).txt"));
    conflictFree(&plan);
    BYTE flags[4];
    conflictTestChoice=-1;
    MUST(undoBatchDetailed(UN_COPY,selection,4,1,flags)==-1 && !canUndo());
    conflictTestChoice=2;
    MUST(undoBatchDetailed(UN_COPY,selection,4,1,flags)==2 && canUndo());
    MUST(!flags[0] && !flags[1] && flags[2] && flags[3]);
    undoLast();
    MUST(!canUndo() && !PathFileExistsW(L"target-dir\\Report (2).txt"));
    conflictTestChoice=1;
    MUST(undoBatchDetailed(UN_COPY,selection,4,1,flags)==1 && canUndo());
    MUST(PathFileExistsW(L"target-dir\\Report (4).txt") && PathFileExistsW(L"target-dir\\Report (5).txt"));
    undoLast();
    MUST(!canUndo() && !PathFileExistsW(L"target-dir\\Report (4).txt") && !PathFileExistsW(L"target-dir\\Report (5).txt"));
    MUST(PathFileExistsW(L"target-dir\\Report.txt") && PathFileExistsW(L"target-dir\\Report (3).txt"));
    WCHAR *self[]={target};
    MUST(!conflictBuild(&plan,self,1,0));
    conflictFree(&plan);
    undoTarget=NULL;
    puts("PASS same-name selection, reserved names, late collision, cancel, skip, keep both and undo");
    return 0;
}

static int identityTest(void)
{
    WCHAR a[N],b[N],hold[N],sub[N];
    MUST(SUCCEEDED(join(a,cwd,L"guard-a.txt")));
    MUST(SUCCEEDED(join(b,cwd,L"guard-\u65e5.txt")));
    MUST(SUCCEEDED(join(hold,cwd,L"guard-held.txt")));
    HANDLE f=CreateFileW(a,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    MUST(f!=INVALID_HANDLE_VALUE);
    CloseHandle(f);
    RnItem entry={.leaf=L"guard-a.txt"};
    MUST(undoStamp(a,&entry.stamp));
    UndoStep step={.kind=UN_RENAME,.original=a,.current=b};
    // Keep the original alive under a different name to rule out ID reuse.
    MUST(MoveFileW(a,hold) && CopyFileW(hold,a,TRUE));
    MUST(!rnMove(&entry,&step) && PathFileExistsW(a) && !PathFileExistsW(b));
    MUST(MoveFileW(a,b) && MoveFileW(hold,a));
    MUST(!rnMove(&entry,&step) && PathFileExistsW(a) && PathFileExistsW(b));
    MUST(MoveFileW(b,hold));
    MUST(rnMove(&entry,&step) && !PathFileExistsW(a) && PathFileExistsW(b));
    MUST(CopyFileW(hold,a,TRUE));
    MUST(lx_undo_inverse((U)&step)==0 && PathFileExistsW(a) && PathFileExistsW(b));
    MUST(MoveFileW(a,L"guard-obstacle.txt"));
    MUST(lx_undo_inverse((U)&step)==1 && PathFileExistsW(a) && !PathFileExistsW(b));

    MUST(SUCCEEDED(join(a,cwd,L"guard-dir")));
    MUST(SUCCEEDED(join(sub,a,L"child")));
    MUST(CreateDirectoryW(a,NULL));
    UndoStep dir={.kind=UN_MKDIR,.current=a};
    MUST(undoStamp(a,&dir.stamp) && CreateDirectoryW(sub,NULL));
    MUST(!lx_undo_inverse((U)&dir) && PathFileExistsW(sub));
    MUST(MoveFileW(sub,L"guard-child"));
    MUST(lx_undo_inverse((U)&dir)==1 && !PathFileExistsW(a));
    MUST(CreateDirectoryW(a,NULL));
    rememberNew(a);
    MUST(canUndo());
    undoLast();
    MUST(!canUndo() && !PathFileExistsW(a));
    puts("PASS handle-bound rename, replaced source, occupied destination, undo retry and empty folder guard");
    return 0;
}

static int tagsTest(HWND control,Row **items)
{
    WCHAR temp[128],key[17],labels[256];
    fmt(temp,L"Software\\VeyndirTest-%lu-%llu",GetCurrentProcessId(),GetTickCount64());
    HKEY registry=NULL;
    DWORD created=0;
    MUST(RegCreateKeyExW(HKEY_CURRENT_USER,temp,0,NULL,REG_OPTION_VOLATILE,KEY_ALL_ACCESS,NULL,
                         &registry,&created)==ERROR_SUCCESS && created==REG_CREATED_NEW_KEY);
    const WCHAR *savedRoot=tagRoot;
    HWND savedList=list;
    Row **savedView=view;
    int savedVisible=visible;
    tagRoot=temp;list=control;view=items;visible=2;
    U hash=14695981039346656037ULL;
    for(const WCHAR *p=cwd;*p;p++)hash=(hash^*p)*1099511628211ULL;
    fmt(key,L"%016llX",hash);
    MUST(tagsWrite(3));
    tagsReset();
    MUST(tagsColor(items[0])==3 && tagsColor(items[1])==3 && tagCache.count==2);
    cp(query,L"tag:YeLLoW");
    MUST(tagsMatches(items[1]));
    cp(query,L"tag:*");
    MUST(tagsMatches(items[0]));
    *query=0;
    ListView_SetItemState(control,1,0,LVIS_SELECTED);
    MUST(tagsWrite(5));
    tagsReset();
    MUST(tagsColor(items[0])==5 && tagsColor(items[1])==3);
    MUST(tagsWrite(0));
    tagsReset();
    MUST(!tagsColor(items[0]) && tagsColor(items[1])==3 && tagCache.count==1);
    MUST(tagsWrite(7));
    tagsReset();
    MUST(tagsColor(items[0])==7 && tagsColor(items[1])==3);
    DWORD bytes=sizeof labels,kind=0;
    MUST(RegQueryValueExW(registry,key,NULL,&kind,(BYTE *)labels,&bytes)==0 && kind==REG_BINARY);
    MUST(!wcscmp(labels,cwd));
    WCHAR *first=labels+wcslen(labels)+1;
    MUST(*first==7 && !wcscmp(first+1,items[0]->name));
    MUST(tagsWrite(-1));
    tagsReset();
    MUST(!tagsColor(items[0]) && !tagCache.count);
    MUST(RegQueryValueExW(registry,key,NULL,NULL,NULL,NULL)==ERROR_FILE_NOT_FOUND);
    // Simulate a key collision. Neither editing nor clearing may replace it.
    WCHAR other[]={L'X',0,1,L'x',0};
    MUST(RegSetValueExW(registry,key,0,REG_BINARY,(BYTE *)other,sizeof other)==0);
    MUST(!tagsWrite(1) && !tagsWrite(-1));
    bytes=sizeof labels;
    MUST(RegQueryValueExW(registry,key,NULL,NULL,(BYTE *)labels,&bytes)==0 &&
         bytes==sizeof other && !memcmp(labels,other,bytes));
    MUST(RegSetValueExW(registry,key,0,REG_BINARY,(BYTE *)other,3)==0 && !tagsWrite(2));
    tagsReset();
    tagRoot=savedRoot;list=savedList;view=savedView;visible=savedVisible;
    RegCloseKey(registry);
    MUST(RegDeleteKeyW(HKEY_CURRENT_USER,temp)==ERROR_SUCCESS);
    ListView_SetItemState(control,-1,LVIS_SELECTED,LVIS_SELECTED);
    puts("PASS isolated registry color tags, legacy key, Unicode records, edits, filters, removal and malformed data");
    return 0;
}

static int transferTest(void)
{
    MUST(SUCCEEDED(OleInitialize(NULL)));
    MUST(!galleryTest());
    INITCOMMONCONTROLSEX init={sizeof init,ICC_LISTVIEW_CLASSES};
    MUST(InitCommonControlsEx(&init));
    MUST(GetCurrentDirectoryW(N,cwd) && wcslen(cwd)<MAX_PATH);
    WCHAR original[N],renamed[N],destination[N],copied[N];
    WCHAR leaf[]=L"probe-\u03b1.txt",other[]=L"renamed.txt";
    MUST(SUCCEEDED(join(original,cwd,leaf)));
    MUST(SUCCEEDED(join(renamed,cwd,other)));
    MUST(SUCCEEDED(join(destination,cwd,L"transfer")));
    MUST(SUCCEEDED(join(copied,destination,leaf)));
    MUST(CreateDirectoryW(destination,NULL));
    HANDLE file=CreateFileW(original,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    MUST(file!=INVALID_HANDLE_VALUE);
    DWORD written=0;
    MUST(WriteFile(file,"sample",6,&written,NULL) && written==6);
    CloseHandle(file);
    testReply=IDYES;
    MUST(!modalTest());
    MUST(!identityTest());
    MUST(!conflictTest());
    MUST(lx_rename_single(cwd,wcslen(cwd),leaf,wcslen(leaf),other,wcslen(other)));
    MUST(canUndo() && PathFileExistsW(renamed) && !PathFileExistsW(original));
    undoLast();
    MUST(!canUndo() && PathFileExistsW(original) && !PathFileExistsW(renamed));

    // The test owns this block. It never replaces clipboard contents.
    size_t units=wcslen(original)+2;
    HGLOBAL block=GlobalAlloc(GMEM_MOVEABLE|GMEM_ZEROINIT,sizeof(DROPFILES)+units*2);
    MUST(block);
    DROPFILES *drop=GlobalLock(block);
    MUST(drop);
    drop->pFiles=sizeof *drop;
    drop->fWide=TRUE;
    wcscpy((WCHAR *)(drop+1),original);
    GlobalUnlock(block);
    FileBatch batch={.target=destination};
    MUST(lx_test_drop(&batch,(HDROP)block)==1 && batch.used==1);
    MUST(!wcscmp(batch.paths[0],original));
    GlobalFree(block);
    UINT done=0;
    MUST(lx_batch_run(&batch,UN_MOVE,1,&done)==1);
    MUST(canUndo() && !PathFileExistsW(original) && PathFileExistsW(copied));
    undoLast();
    MUST(!canUndo() && PathFileExistsW(original) && !PathFileExistsW(copied));
    free(batch.paths[0]);free(batch.paths);free(batch.results);

    HWND control=CreateWindowW(WC_LISTVIEWW,L"",WS_POPUP|LVS_REPORT|LVS_OWNERDATA,
                              0,0,320,200,NULL,NULL,GetModuleHandleW(NULL),NULL);
    MUST(control);
    Row *items[2]={calloc(1,sizeof(Row)+sizeof leaf),calloc(1,sizeof(Row)+sizeof other)};
    MUST(items[0] && items[1]);
    wcscpy(items[0]->name,leaf);
    wcscpy(items[1]->name,other);
    ListView_SetItemCount(control,2);
    ListView_SetItemState(control,-1,LVIS_SELECTED,LVIS_SELECTED);
    MUST(!tagsTest(control,items));
    FileBatch source={.source=cwd,.list=control,.rows=items,.visible=2};
    WCHAR buffer[1024],expected[1024];
    fmt(expected,L"%s\r\n%s",original,renamed);
    U size=lx_test_lines(&source,2,NULL,0);
    MUST(size==wcslen(expected)+1);
    MUST(lx_test_lines(&source,2,buffer,size-1)==0);
    MUST(lx_test_lines(&source,2,buffer,size)==size && !wcscmp(buffer,expected));
    ListView_SetItemState(control,1,0,LVIS_SELECTED);
    FileBatch pane=source;
    pane.target=destination;
    MUST(selectionCommand(&pane,1));
    MUST(canUndo() && PathFileExistsW(original) && PathFileExistsW(copied));
    undoLast();
    MUST(!canUndo() && PathFileExistsW(original) && !PathFileExistsW(copied));
    testReply=IDNO;
    MUST(!selectionCommand(&source,36) && PathFileExistsW(original));
    testReply=IDYES;
    MUST(selectionCommand(&source,36) && canUndo() && !PathFileExistsW(original));
    undoLast();
    MUST(!canUndo() && PathFileExistsW(original));
    file=CreateFileW(original,GENERIC_READ,FILE_SHARE_READ,NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    MUST(file!=INVALID_HANDLE_VALUE);
    BYTE data[8];
    MUST(ReadFile(file,data,sizeof data,&written,NULL) && written==6 && !memcmp(data,"sample",6));
    CloseHandle(file);
    // Real shell copy plus a deterministic partial-completion mask.
    extern int lx_test_append(const WCHAR *,size_t,int,int);
    enum { SHELF_CLEAR=402,SHELF_COPY=403 };
    extern int lx_test_keep(const BYTE *,size_t);
    shelfWindow=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,300,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
    MUST(shelfWindow);
    shelfList=control;
    MUST(lx_test_append(original,wcslen(original)+1,shelfCount,shelfCapacity)==1 && lx_test_append(destination,wcslen(destination)+1,shelfCount,shelfCapacity)==1);
    MUST(lx_shelf_probe(0)==3);
    MUST(lx_test_keep((BYTE[]){1,0},2)==1 && shelfCount==1 && !wcscmp(shelfItems[0].path,destination));
    WCHAR saved[N];
    cp(saved,cwd);
    cp(cwd,destination);
    MUST((lx_shelf_probe(0)&12)==12);
    MUST(shelfDispatch(SHELF_CLEAR) && !shelfCount && !shelfCapacity);
    MUST(lx_test_append(original,wcslen(original)+1,shelfCount,shelfCapacity)==1);
    shelfHasDestination=undoStamp(cwd,&shelfDestination);
    MUST(shelfHasDestination && shelfDispatch(SHELF_COPY));
    MUST(!shelfCount && !shelfItems && PathFileExistsW(copied) && canUndo());
    shelfWindow=shelfList=NULL;
    cp(cwd,saved);
    undoLast();
    MUST(!canUndo() && !PathFileExistsW(copied) && PathFileExistsW(original));
    puts("PASS shelf parent and self protection, partial compaction, copy and undo");
    DestroyWindow(control);
    free(items[0]);free(items[1]);
    OleUninitialize();
    puts("PASS rename, memory HDROP, path list, pane copy, move, cancel, recycle and undo");
    return 0;
}

static int quickListTest(void)
{
    qp=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,320,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
    MUST(qp);
    ql=CreateWindowW(L"LISTBOX",L"",WS_CHILD|LBS_NODATA|LBS_OWNERDRAWFIXED,
                     0,0,320,120,qp,NULL,GetModuleHandleW(NULL),NULL);
    MUST(ql);
    qItems=calloc(4,sizeof *qItems);
    MUST(qItems);
    QHit hits[4]={{.rank=20},{.rank=10},{.rank=2},{.rank=1}};
    for(int i=0;i<4;i++)qItems[i]=&hits[i];
    qCount=2;
    lx_quick_update(qp,ql,0,2,0,1);
    MUST(SendMessageW(ql,LB_GETCOUNT,0,0)==2 && qItems[0]==&hits[1]);
    qChoose(1);
    qCount=4;
    lx_quick_update(qp,ql,2,4,qManual,0);
    MUST(SendMessageW(ql,LB_GETCURSEL,0,0)==1 && qItems[1]==&hits[0]);
    MUST(qItems[2]==&hits[3] && qItems[3]==&hits[2]);
    qClear();
    lx_quick_update(qp,ql,0,0,0,0);
    MUST(!SendMessageW(ql,LB_GETCOUNT,0,0));
    DestroyWindow(qp);
    qp=ql=NULL;
    for(int i=0;i<26;i++){
        WCHAR name[64];
        fmt(name,L"C:\\Example%d",i);
        qRemember(name);
    }
    qRemember(L"C:\\example2");
    MUST(qRecentCount==24 && !wcscmp(qRecent[0],L"C:\\example2") && !wcscmp(qRecent[1],L"C:\\Example25"));
    puts("PASS delayed higher-ranked hits preserve manual selection, neighbours and bounded path history");
    return 0;
}

static int pageTest(const WCHAR *path,int showHidden)
{
    HWND owner=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,320,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
    MUST(owner && !rows && !view && !count && !cap);
    WIN32_FIND_DATAW data;
    HANDLE scan=lx_listing_open(path,wcslen(path),&data,sizeof data/sizeof(WCHAR));
    MUST(scan && scan!=INVALID_HANDLE_VALUE);
    int status,pages=0;
    do{
        status=lx_read_page(owner,scan,&data,sizeof data/sizeof(WCHAR),1,showHidden,1);
        MUST(++pages<32);
    }while(status>0);
    KillTimer(owner,6);
    DestroyWindow(owner);
    FindClose(scan);
    MUST(!status && pages>=13 && count==12+showHidden);
    int dirs=0,hidden=0;
    for(int i=0;i<count;i++){
        for(int j=0;j<i;j++)MUST(wcscmp(rows[i]->name,rows[j]->name));
        dirs+=!!(rows[i]->attr&DIR);
        hidden+=!!(rows[i]->attr&FILE_ATTRIBUTE_HIDDEN);
    }
    MUST(dirs==1 && hidden==showHidden);
    DualData *pane=calloc(1,sizeof *pane);
    MUST(pane);
    MUST(lx_pane_path(L"relative",9,pane->path,N)==411);
    MUST(lx_pane_path(path,wcslen(path)+1,pane->path,N)==0);
    pane->serial=dualSerial+1;
    lx_pane_scan_native(pane);
    MUST(pane->failed && !pane->count && !pane->watch);
    pane->serial=dualSerial;
    pane->hidden=showHidden;
    lx_pane_scan_native(pane);
    MUST(!pane->failed && pane->count==count && (pane->rows[0]->attr & DIR));
    for(int i=1;i<count;i++){
        WCHAR expected[32];
        fmt(expected,L"%d.txt",i-showHidden);
        MUST(!wcscmp(pane->rows[i]->name,expected));
    }
    dualFree(pane);
    for(int i=0;i<count;i++)free(rows[i]);
    free(rows);free(view);
    rows=view=NULL;
    count=cap=0;
    return 0;
}

static int measureTest(void)
{
    MUST(CreateDirectoryW(L"totals",NULL) && CreateDirectoryW(L"totals\\nested",NULL));
    const WCHAR *paths[]={L"totals\\one.txt",L"totals\\nested\\two.TxT",L"totals\\nested\\other.bin"};
    for(int i=0;i<3;i++){
        HANDLE f=CreateFileW(paths[i],GENERIC_WRITE,0,NULL,CREATE_NEW,
                        i==2 ? FILE_ATTRIBUTE_HIDDEN : FILE_ATTRIBUTE_NORMAL,NULL);
        MUST(f!=INVALID_HANDLE_VALUE);
        DWORD written=0;
        MUST(WriteFile(f,"ABC",i+1,&written,NULL) && written==i+1);
        CloseHandle(f);
    }
    WCHAR path[MAX_PATH];
    DWORD len=GetFullPathNameW(L"totals",MAX_PATH,path,NULL);
    MUST(len && len<MAX_PATH);
    for(int mode=0;mode<6;mode++){
        Job *j=calloc(1,sizeof *j);
        MUST(j);
        j->generation=generation;
        cp(j->path,path);
        j->offset=(int)len;
        if(mode==0){
            MUST(measureJob(j)==6 && !j->partial);
            j->generation--;
            MUST(measureJob(j)==0);
        }else{
            j->hits=calloc(4097,sizeof *j->hits);
            MUST(j->hits);
            if(mode==1){cp(j->term,L"ext:txt");j->byExtension=1;}
            if(mode==2)cp(j->term,L"TWO");
            if(mode==3 || mode==4){cp(j->term,L"other");j->hidden=mode==4;}
            if(mode==5){cp(j->term,L">1");j->limit=2;}
            measureJob(j);
            MUST(!j->partial && j->found==(mode==1?2:mode==3?0:1));
            if(mode==2 || mode==5)MUST(!wcscmp(j->hits[0]->name,L"nested\\two.TxT") && j->hits[0]->bytes==2);
            if(mode==4)MUST(!wcscmp(j->hits[0]->name,L"nested\\other.bin"));
        }
        MUST(!wcscmp(j->path,path));
        discard(j);
    }
    puts("PASS recursive totals, cancellation, nested names, size, extension and hidden filters");
    return 0;
}

static int directoryTest(void)
{
    QPeek *p=calloc(1,sizeof *p);
    MUST(p);
    MUST(CreateDirectoryW(L"peek",NULL));
    MUST(CreateDirectoryW(L"peek\\\u65e5\u672c",NULL));
    for(int i=0;i<12;i++){
        WCHAR name[64];
        fmt(name,L"peek\\%d.txt",i);
        HANDLE h=CreateFileW(name,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        MUST(h!=INVALID_HANDLE_VALUE);
        CloseHandle(h);
    }
    WCHAR path[MAX_PATH];
    DWORD n=GetFullPathNameW(L"peek",MAX_PATH,path,NULL);
    MUST(n && n<MAX_PATH);
    MUST(SetFileAttributesW(L"peek\\0.txt",FILE_ATTRIBUTE_HIDDEN));
    MUST(!pageTest(path,0) && !pageTest(path,1));
    puts("PASS one-entry listing pages with hidden files enabled and disabled, no repeats, right pane sort and cancellation");
    cp(p->full,path);
    lx_quick_peek(qSerial+1,p->full,N,p->counts,4,p->labels,5200);
    MUST(!p->files && !p->folders && !p->denied);
    lx_quick_peek(qSerial,p->full,N,p->counts,4,p->labels,5200);
    MUST(!p->denied && !p->more && p->files==12 && p->folders==1);
    MUST(!wcscmp(p->dirs[0],L"\u65e5\u672c") && *p->names[9] && !wcscmp(p->full,path));
    DWORD before,after;
    MUST(GetProcessHandleCount(GetCurrentProcess(),&before));
    for(int i=0;i<50;i++){
        ZeroMemory(p->counts,sizeof p->counts);
        p->files=511;
        lx_quick_peek(qSerial,p->full,N,p->counts,4,p->labels,5200);
        MUST(p->more && p->files+p->folders==512 && !wcscmp(p->full,path));
    }
    MUST(GetProcessHandleCount(GetCurrentProcess(),&after) && after<=before);
    QTask *job=calloc(1,sizeof *job);
    MUST(job);
    cp(job->base,path);
    job->query.source=2;
    job->query.id=qVersion;
    lx_quick_tree(job,0,job->base,wcslen(job->base)+1,job->home,wcslen(job->home)+1);
    MUST(qTotal==1 && qNew && !wcscmp(PathFindFileNameW(qNew->path),L"\u65e5\u672c"));
    qClear();
    lx_quick_tree(job,0,job->base,wcslen(job->base)+1,job->home,wcslen(job->home)+1);
    MUST(!qTotal);
    free(job);
    free(p);
    puts("PASS folder-only traversal, Unicode preview, cancellation and 50 bounded scans without handle growth");
    return 0;
}

static int compareTest(void)
{
    MUST(CreateDirectoryW(L"cmpA",NULL) && CreateDirectoryW(L"cmpB",NULL));
    const WCHAR *names[]={L"01-type",L"02-newer",L"03-older",L"04-\u00e4",L"05-same"};
    for(int side=0;side<2;side++){
        for(int i=4;i>=0;i--){
            WCHAR path[MAX_PATH];
            fmt(path,L"cmp%c\\%s",side?L'B':L'A',names[i]);
            if(!side && !i){ MUST(CreateDirectoryW(path,NULL)); continue; }
            HANDLE h=CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_NEW,0,NULL);
            MUST(h!=INVALID_HANDLE_VALUE);
            DWORD n;
            MUST(WriteFile(h,"ab",1+(i==3 && side),&n,NULL));
            FILETIME time={42,31000000u+(i==1 && !side)+(i==2 && side)};
            MUST(SetFileTime(h,NULL,NULL,&time) && CloseHandle(h));
        }
    }
    for(int i=0;i<70;i++){
        WCHAR name[MAX_PATH];
        fmt(name,L"cmpA\\z%02d",69-i);
        MUST(CreateDirectoryW(name,NULL));
    }
    INITCOMMONCONTROLSEX init={sizeof init,ICC_LISTVIEW_CLASSES};
    MUST(InitCommonControlsEx(&init));
    CompareJob *c=calloc(1,sizeof *c);
    MUST(c);
    c->refs=2;
    MUST(GetFullPathNameW(L"cmpA",N,c->a,NULL) && GetFullPathNameW(L"cmpB",N,c->b,NULL));
    MUST(lx_compare_root(c->a,N) && lx_compare_root(c->b,N));
    int oldDpi=dpi;
    dpi=96;
    HWND h=compareDialog(c);
    MUST(h && c->ui.headline && c->ui.button && c->ui.table);
    MUST(Header_GetItemCount(ListView_GetHeader(c->ui.table))==4);
    SendMessageW(h,WM_TIMER,1,0);
    MUST(!ListView_GetItemCount(c->ui.table));
    HANDLE t=CreateThread(NULL,0,compareWorker,c,0,NULL);
    MUST(t && WaitForSingleObject(t,15000)==WAIT_OBJECT_0 && CloseHandle(t));
    MUST(c->ready && c->checked==75 && c->stats.used==74 && !c->stats.limited && !c->stats.scratch);
    MUST(c->diffs[0]->reason==CMP_TYPE && (c->diffs[0]->left.attr&DIR));
    MUST(c->diffs[1]->reason==CMP_NEW_LEFT && c->diffs[2]->reason==CMP_NEW_RIGHT);
    MUST(c->diffs[3]->reason==CMP_SIZE && c->diffs[3]->left.size==1 && c->diffs[3]->right.size==2);
    MUST(c->diffs[3]->left.time.dwLowDateTime==42 && c->diffs[3]->right.time.dwHighDateTime==31000000);
    MUST(!wcscmp(c->diffs[4]->name,L"z00") && !wcscmp(c->diffs[73]->name,L"z69"));
    MUST(Header_GetItemCount(ListView_GetHeader(c->ui.table))==4);
    SendMessageW(h,WM_TIMER,1,0);
    MUST(ListView_GetItemCount(c->ui.table)==74);
    WCHAR value[160];
    GetWindowTextW(c->ui.button,value,ARRAYSIZE(value));
    MUST(!wcscmp(value,UI(210)));
    for(int col=0;col<4;col++){
        NMLVDISPINFOW info={0};
        info.hdr.hwndFrom=c->ui.table;
        info.hdr.code=LVN_GETDISPINFOW;
        info.item.mask=LVIF_TEXT;
        info.item.iItem=3;
        info.item.iSubItem=col;
        info.item.pszText=value;
        info.item.cchTextMax=ARRAYSIZE(value);
        value[0]=0;
        SendMessageW(h,WM_NOTIFY,400,(LPARAM)&info);
        if(!col) MUST(!wcscmp(value,names[3]));
        if(col==1) MUST(!wcscmp(value,UI(502)));
        if(col>=2) MUST(!wcsncmp(value,col==2?L"1 B":L"2 B",3));
    }
    SendMessageW(h,WM_COMMAND,IDCANCEL,0);
    MUST(!IsWindow(h) && c->cancel);
    dpi=oldDpi;
    compareRelease(c);
    puts("PASS compare worker, 75 sorted entries, timestamps, size, type and hidden dialog columns");
    return 0;
}


static DWORD WINAPI waitForSearchStop(void *arg)
{
    volatile LONG *stop=arg;
    for(int i=0;i<500 && !*stop;i++) Sleep(10);
    return *stop?0:1;
}

static int duplicateDialogTest(DupScan *d,HANDLE worker)
{
    INITCOMMONCONTROLSEX init={sizeof init,ICC_LISTVIEW_CLASSES};
    MUST(InitCommonControlsEx(&init));
    int oldDpi=dpi;
    dpi=96;
    HWND h=d->h=lx_window_popup(NULL,L"VeyndirDuplicates",lx_win_search,630,996,576,NULL,0,
        WS_EX_DLGMODALFRAME,WS_POPUP|WS_CAPTION|WS_SYSMENU,0,NULL);
    SearchControls ui={0};
    MUST(h && lx_search_controls(h,d->path,&ui));
    d->table=ui.table;d->info=ui.info;d->button=ui.button;d->thread=worker;
    SetWindowLongPtrW(h,GWLP_USERDATA,(LONG_PTR)d);
    SendMessageW(h,WM_TIMER,1,0);
    MUST(!d->thread && ListView_GetItemCount(d->table)==2);
    MUST(Header_GetItemCount(ListView_GetHeader(d->table))==3);
    for(int col=0;col<3;col++){
        WCHAR buf[N]={0};
        NMLVDISPINFOW info={0};
        info.hdr.hwndFrom=d->table;
        info.hdr.code=LVN_GETDISPINFOW;
        info.item.mask=LVIF_TEXT;
        info.item.iSubItem=col;
        info.item.pszText=buf;
        info.item.cchTextMax=N;
        SendMessageW(h,WM_NOTIFY,0,(LPARAM)&info);
        MUST(*buf);
        if(!col) MUST(!wcscmp(buf,L"1"));
        if(col==2) MUST(!wcscmp(buf,d->rows[0].path));
    }
    for(int close=0;close<2;close++){
        d->stop=0;
        d->thread=CreateThread(NULL,0,waitForSearchStop,(void*)&d->stop,0,NULL);
        MUST(d->thread);
        SendMessageW(h,close?WM_CLOSE:WM_COMMAND,IDOK,0);
        MUST(d->stop && d->closing==close && IsWindow(h) && !IsWindowEnabled(d->button));
        MUST(WaitForSingleObject(d->thread,5000)==WAIT_OBJECT_0);
        SendMessageW(h,WM_TIMER,1,0);
        MUST(!d->thread && !!IsWindow(h)==!close);
        if(!close) MUST(IsWindowEnabled(d->button));
    }
    dpi=oldDpi;
    puts("PASS duplicate virtual columns, stop without closing, delayed close after worker exit");
    return 0;
}

static int treeTest(void)
{
    MUST(CreateDirectoryW(L"left",NULL) && CreateDirectoryW(L"right",NULL));
    MUST(CreateDirectoryW(L"left\\child",NULL) && CreateDirectoryW(L"right\\child",NULL));
    const WCHAR *names[]={L"left\\child\\one.txt",L"left\\two.txt",L"left\\three.txt",L"left\\zero",L"right\\child\\other.txt"};
    BYTE *block=calloc(1,DUP_CHUNK);
    MUST(block);
    for(int i=0;i<5;i++){
        HANDLE f=CreateFileW(names[i],GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        MUST(f!=INVALID_HANDLE_VALUE);
        DWORD written=0;
        if(i!=3){
            MUST(WriteFile(f,block,DUP_CHUNK,&written,NULL) && written==DUP_CHUNK);
            MUST(WriteFile(f,i==2?"ABX":"ABC",3,&written,NULL) && written==3);
        }
        CloseHandle(f);
    }
    free(block);
    WCHAR left[MAX_PATH],right[MAX_PATH];
    DWORD a=GetFullPathNameW(L"left",MAX_PATH,left,NULL),b=GetFullPathNameW(L"right",MAX_PATH,right,NULL);
    MUST(a && a<MAX_PATH && b && b<MAX_PATH);
    DupScan *d=calloc(1,sizeof *d);
    MUST(d);cp(d->path,left);
    d->stop=1;
    lx_dup_paths(d,d->path,N);
    MUST(!d->files && !wcscmp(d->path,left));
    d->stop=0;
    HANDLE worker=CreateThread(NULL,0,dupWorker,d,0,NULL);
    MUST(worker && WaitForSingleObject(worker,15000)==WAIT_OBJECT_0);
    MUST(!duplicateDialogTest(d,worker));
    MUST(!d->error && !d->limited && d->files==3 && d->skipped==1);
    MUST(d->hashed==3 && d->groups==1 && d->shown==2 && !wcscmp(d->path,left));
    for(int i=0;i<2;i++){
        MUST(!wcsstr(d->rows[i].path,L"three") && d->rows[i].size==DUP_CHUNK+3);
        free(d->rows[i].path);
    }
    free(d);
    for(int mode=0;mode<4;mode++){
        CompareJob *c=calloc(1,sizeof *c);
        MUST(c);
        c->refs=1;
        fmt(c->a,L"%s\\",left);
        fmt(c->b,mode==1?L"%s\\absent\\":L"%s\\",right);
        MUST(lx_compare_root(c->a,N) && (mode==1 || lx_compare_root(c->b,N)));
        c->cancel=mode==2;
        c->stats.scratch=mode==3 ? 12*1024*1024 : 0;
        compareRun(c);
        if(mode==0){
            MUST(c->stats.used==5 && !c->stats.skips && !c->stats.limited);
            MUST(!wcscmp(c->diffs[0]->name,L"child\\one.txt") && c->diffs[0]->reason==CMP_LEFT);
            MUST(!wcscmp(c->diffs[1]->name,L"child\\other.txt") && c->diffs[1]->reason==CMP_RIGHT);
        }
        if(mode==1)MUST(c->stats.used==1 && c->stats.skips==1 && c->diffs[0]->reason==CMP_SKIP);
        if(mode==2)MUST(!c->stats.used && !c->stats.limited);
        if(mode==3)MUST(!c->stats.used && c->stats.limited);
        MUST(c->stats.scratch==(mode==3?12*1024*1024:0));
        compareRelease(c);
    }
    puts("PASS duplicate byte confirmation, empty files, nested comparison, missing side, cancellation and memory limit");
    return 0;
}

// Optional: run with a local two-to-five-second MP4 fixture.
extern void lx_test_movie(void *,int,int);
static int videoTest(void)
{
    if(!PathFileExistsW(L"sample.mp4"))return 0;
    VeyndirVideo *v=calloc(1,sizeof *v);
    MUST(v);
    v->refs=2;
    v->seek=-1;
    v->wake=CreateEventW(NULL,FALSE,FALSE,NULL);
    v->h=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,320,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
    MUST(v->wake && v->h && GetFullPathNameW(L"sample.mp4",N,v->name,NULL));
    HANDLE worker=CreateThread(NULL,0,videoWorker,v,0,NULL);
    MUST(worker);
    for(int stage=0;stage<5;stage++){
        if(stage==1)lx_test_movie(v,0,500);
        if(stage==2 || stage==3 || stage==4)lx_test_movie(v,0,-1);
        int ready=0;
        for(int i=0;i<500 && !ready;i++){
            Sleep(20);
            AcquireSRWLockShared(&v->lock);
            int failed=v->error;
            if(stage==0)ready=v->data && v->width && v->height && v->duration>0 && !v->playing;
            if(stage==1)ready=!v->playing && v->position>=v->duration/2-330000;
            if(stage==2)ready=v->ended && !v->playing;
            if(stage==3)ready=v->playing && !v->ended && v->position<v->duration/2;
            if(stage==4)ready=!v->playing;
            ReleaseSRWLockShared(&v->lock);
            MUST(!failed);
        }
        if(!ready)fprintf(stderr,"video stage %d timeout\n",stage);
        MUST(ready);
    }
    AcquireSRWLockExclusive(&v->lock);
    v->quit=1;
    SetEvent(v->wake);
    ReleaseSRWLockExclusive(&v->lock);
    MUST(WaitForSingleObject(worker,5000)==WAIT_OBJECT_0 && v->refs==1);
    CloseHandle(worker);
    DestroyWindow(v->h);
    videoRelease(v);
    puts("PASS Media Foundation first frame, paused seek, playback, end, replay, pause and shutdown");
    return 0;
}

static int textTest(void)
{
    const BYTE utf8[]={239,187,191,195,164,10,65,13,10};
    const BYTE utf16[]={255,254,0xe5,0x65,10,0,65,0,42};
    const BYTE binary[]={65,0,66};
    BYTE *large=malloc(131073);
    MUST(large);
    memset(large,'x',131073);
    const BYTE *content[]={utf8,utf16,binary,binary,large,large};
    DWORD lengths[]={sizeof utf8,sizeof utf16,sizeof binary,0,131072,131073};
    for(int i=0;i<6;i++){
        PreviewData *d=calloc(1,sizeof *d);
        MUST(d);
        fmt(d->title,L"text-%d.txt",i);
        MUST(GetFullPathNameW(d->title,N,d->path,NULL));
        HANDLE f=CreateFileW(d->path,GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
        MUST(f!=INVALID_HANDLE_VALUE);
        DWORD written=0;
        MUST(WriteFile(f,content[i],lengths[i],&written,NULL) && written==lengths[i]);
        CloseHandle(f);
        int note=lx_preview_read(d,d->path,wcslen(d->path)+1,d->title,wcslen(d->title),0);
        if(i==2){MUST(note==29 && !d->text);}
        else{
            MUST(d->text && note==(i==5?18:0));
            if(i==0)MUST(!wcscmp(d->text,L"\u00e4\r\nA\r\n"));
            if(i==1)MUST(!wcscmp(d->text,L"\u65e5\r\nA"));
            if(i==3)MUST(!*d->text);
            if(i>=4)MUST(wcslen(d->text)==131072);
        }
        lx_preview_free(d);
    }
    free(large);
    puts("PASS text preview UTF-8 BOM, odd UTF-16LE, binary, empty, exact limit and truncation");
    return 0;
}

static int workerTest(void)
{
    HWND saved=win;
    win=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,NULL,NULL,NULL);
    MUST(win);
    // Navigate repeatedly with two submitted jobs. Results already posted
    // before cancellation may arrive, but only the last pair can count.
    for(int round=0;round<40;round++){
        LONG gen=resetJobs();
        for(int i=0;i<2;i++){
            Job *j=calloc(1,sizeof *j);
            MUST(j && GetFullPathNameW(L"totals",N,j->path,NULL));
            j->generation=gen;
            j->id=i;
            MUST(submitJob(j));
        }
    }
    U until=GetTickCount64()+10000;
    int seen=0;
    while(GetTickCount64()<until){
        MSG msg;
        while(PeekMessageW(&msg,win,DONE,DONE,PM_REMOVE)){
            Job *j=(Job *)msg.lParam;
            if(!lx_stale(j)){
                MUST(j->total==6 && !j->partial && (j->id==0 || j->id==1));
                MUST(!(seen & (1<<j->id)));
                seen|=1<<j->id;
                active--;
            }
            discard(j);
        }
        AcquireSRWLockExclusive(&pool.lock);
        int remaining=pool.workers,queued=pool.waiting;
        ReleaseSRWLockExclusive(&pool.lock);
        MUST(remaining>=0 && remaining<=2 && queued>=0 && queued<=2);
        if(!remaining && !queued && !active) break;
        Sleep(10);
    }
    if(seen!=3 || active || GetTickCount64()>=until) fprintf(stderr,"seen=%d active=%d workers=%d waiting=%d first=%p second=%p\n",seen,active,pool.workers,pool.waiting,pool.first,pool.second);
    MUST(seen==3 && !active && GetTickCount64()<until);
    MUST(DestroyWindow(win));
    win=saved;
    puts("PASS two real workers, 40 generations, stale results and idle shutdown");
    return 0;
}

static int sizeWatchTest(void)
{
    WCHAR path[N];
    Row fileRow={.bytes=77}, skip={.bytes=5,.attr=DIR,.state=3},
        folder={.bytes=42,.attr=DIR,.state=2,.marked=3,.rowId=-1};
    Row *sample[]={&fileRow,&skip,&folder};
    MUST(lx_size_refresh(sample,3)==1);
    MUST(folder.rowId==2 && folder.marked==3 && folder.state==1 && folder.bytes==0);
    MUST(fileRow.bytes==77 && !fileRow.state && skip.bytes==5 && skip.state==3);
    MUST(CreateDirectoryW(L"watch",NULL) && GetFullPathNameW(L"watch",N,path,NULL));
    MUST(CreateDirectoryW(L"watch\\AB",NULL));
    currentGroup=lx_size_visit(SIZE_CACHE,path,wcslen(path)+1,0);
    MUST(currentGroup==1);
    U value=0;
    lx_size_store(SIZE_SLOTS,L"AB",3,123);
    MUST(lx_size_lookup(SIZE_SLOTS,L"AB",3,1,&value) && value==123);
    Row *hit=calloc(1,sizeof(Row)+6);
    MUST(hit);
    hit->state=1; hit->marked=2; hit->rowId=7;
    wcscpy(hit->name,L"AB");
    MUST(lx_size_restore(SIZE_SLOTS,&hit,1)==1 && hit->bytes==123 && !hit->state);
    MUST(hit->marked==2 && hit->rowId==7 && !lx_size_restore(SIZE_SLOTS,&hit,1));
    free(hit);
    MUST(!lx_size_lookup(SIZE_SLOTS,L"\u00c1" L"B",3,0,&value));
    lx_size_store(SIZE_SLOTS,L"\u00c1" L"B",3,456);
    MUST(!lx_size_lookup(SIZE_SLOTS,L"AB",3,1,&value));
    lx_size_store(SIZE_SLOTS,L"AB",3,789);
    MUST(lx_size_visit(SIZE_CACHE,path,wcslen(path)+1,0)==1);
    MUST(lx_size_lookup(SIZE_SLOTS,L"AB",3,1,&value) && value==789);
    HANDLE file=CreateFileW(L"watch\\AB\\change",GENERIC_WRITE,0,NULL,CREATE_NEW,0,NULL);
    MUST(file!=INVALID_HANDLE_VALUE && CloseHandle(file));
    MUST(WaitForSingleObject(groups[0].watch,3000)==WAIT_OBJECT_0);
    MUST(lx_size_visit(SIZE_CACHE,path,wcslen(path)+1,0)==1);
    MUST(!lx_size_lookup(SIZE_SLOTS,L"AB",3,1,&value));
    MUST(lx_size_lookup(SIZE_SLOTS,L"AB",3,0,&value) && value==789);
    lx_size_store(SIZE_SLOTS,L"AB",3,0);
    MUST(lx_size_lookup(SIZE_SLOTS,L"AB",3,1,&value) && !value);
    MUST(lx_size_visit(SIZE_CACHE,path,wcslen(path)+1,1)==1);
    MUST(!lx_size_lookup(SIZE_SLOTS,L"AB",3,1,&value));
    MUST(FindCloseChangeNotification(groups[0].watch));
    groups[0].watch=NULL;
    MUST(lx_size_idle(SIZE_CACHE,1)==-1 && !groups[0].path);
    for(int i=0;i<128;i++) MUST(!sizeEntries[i].name);
    currentGroup=0;
    puts("PASS size cache collision, nested change, estimate, zero, force and broken watcher");
    return 0;
}

int lx_start(void)
{
    if(sizeWatchTest() || textTest() || officeTest() || videoTest() || treeTest() || compareTest() || measureTest() || workerTest() || quickListTest() || directoryTest() || storageTest() || archiveTest() || transferTest()) ExitProcess(1);
    HANDLE ok=CreateFileW(L"checks.passed",GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(ok==INVALID_HANDLE_VALUE) ExitProcess(2);
    CloseHandle(ok);
    ExitProcess(0);
}
