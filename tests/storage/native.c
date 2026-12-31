// Isolated entry point. The production implementation and all adapters
// are included unchanged. Only the test binary intercepts window startup.
#define lx_start lx_desktop_start
#include "app.c"
#undef lx_start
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

int lx_start(void)
{
    if(storageTest() || archiveTest()) ExitProcess(1);
    HANDLE ok=CreateFileW(L"checks.passed",GENERIC_WRITE,0,NULL,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,NULL);
    if(ok==INVALID_HANDLE_VALUE) ExitProcess(2);
    CloseHandle(ok);
    ExitProcess(0);
}
