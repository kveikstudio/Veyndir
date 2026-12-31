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
#define lx_start lx_desktop_start
#include "app.c"
#undef lx_start
#undef MessageBoxW
#include <stdio.h>

#define MUST(x) do {if(!(x)){fprintf(stderr,"failed at %d, win32 %lu\n",__LINE__,GetLastError());return 1;}}while(0)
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
    DWORD n=0; MUST(WriteFile(f,"ABCDEF",6,&n,NULL)); CloseHandle(f);
    cp(j->source,j->output);
    WCHAR *names[]={L"folder"};j->names=names;j->count=1;
    MUST(arPack(j));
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
    BYTE buf[12]; MUST(ReadFile(f,buf,sizeof buf,&n,NULL)&&n==6&&!memcmp(buf,"ABCDEF",6)); CloseHandle(f);
    free(j);
    puts("PASS native path validation, ZIP packing, archive browser, selective extraction and content check");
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
    puts("PASS favorite slots, duplicates, limits and treemap coverage");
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
    BYTE recent[2]={0};
    int items[2]={0},type=-1;
    MUST(lx_tile_lookup(recent,2,items,2,4,L"red.bmp",7,58,0,0,&type)==-1 && type==PHOTO);
    MUST(!lx_tile_lookup(recent,2,items,2,4,L"red.bmp",7,58,FILE_ATTRIBUTE_OFFLINE,0,&type));
    MUST(lx_tile_lookup(recent,2,items,2,4,L"pictures",8,0,DIR,8,&type)==-1 && type==COVER);
    puts("PASS WIC folder cover pixels, compact photo, cache slot and offline skip");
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
    extern int lx_test_keep(const BYTE *,size_t);
    shelfWindow=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,300,120,NULL,NULL,GetModuleHandleW(NULL),NULL);
    MUST(shelfWindow);
    shelfList=control;
    MUST(lx_shelf_append(original,16) && lx_shelf_append(destination,16));
    MUST(lx_shelf_probe(0)==3);
    MUST(lx_test_keep((BYTE[]){1,0},2)==1 && shelfCount==1 && !wcscmp(shelfItems[0].path,destination));
    WCHAR saved[N];
    cp(saved,cwd);
    cp(cwd,destination);
    MUST((lx_shelf_probe(0)&12)==12);
    MUST(shelfDispatch(SHELF_CLEAR) && !shelfCount && !shelfCapacity);
    MUST(lx_shelf_append(original,16));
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
    dualRead(pane);
    MUST(pane->failed && !pane->count && !pane->watch);
    pane->serial=dualSerial;
    pane->hidden=showHidden;
    dualRead(pane);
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
    lx_quick_tree(job,0);
    MUST(qTotal==1 && qNew && !wcscmp(PathFindFileNameW(qNew->path),L"\u65e5\u672c"));
    qClear();
    lx_quick_tree(job,0);
    MUST(!qTotal);
    free(job);
    free(p);
    puts("PASS folder-only traversal, Unicode preview, cancellation and 50 bounded scans without handle growth");
    return 0;
}

int lx_start(void)
{
    if(measureTest() || quickListTest() || directoryTest() || storageTest() || archiveTest() || transferTest()) ExitProcess(1);
    HANDLE ok=CreateFileW(L"checks.passed",GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(ok==INVALID_HANDLE_VALUE) ExitProcess(2);
    CloseHandle(ok);
    ExitProcess(0);
}
