#pragma once

// ABI only. The nested message pump borrows this stack panel until it exits.
enum { USAGE_TOP = 10, USAGE_ACTION = 82 };
static HWND usageWindow;
typedef struct { int id,partial; U value; RECT tile,line; } UsageBox;
typedef struct {
    UsageBox items[USAGE_TOP+1];
    LONG serial;
    int n,nboxes,current,action,incomplete,seen,left,loadingNow;
    U total;
} UsagePanel;
_Static_assert(sizeof(UsageBox)==48 && offsetof(UsagePanel,serial)==528 &&
               offsetof(UsagePanel,total)==568 && sizeof(UsagePanel)==576,"Blood treemap ABI");

typedef struct {
    Row **rows;
    WCHAR *cwd,*target;
    HWND filter;
    int count,left,loading,flags,filtered;
    COLORREF highlight;
} UsageSource;
_Static_assert(sizeof(UsageSource)==56,"Blood treemap source ABI");
void lx_usage_snapshot(UsageSource *out){
    *out=(UsageSource){rows,cwd,crumbTarget,filter,count,pending,loading,flags,*query,highlight};
}
void lx_usage_attach(HWND h){usageWindow=h;busy=h!=NULL;}
void lx_usage_select(const WCHAR *name){selectName(name,0);}
extern LRESULT CALLBACK lx_win_usage(HWND,UINT,WPARAM,LPARAM);
#define usageProc lx_win_usage
extern void lx_usage_open(HWND,HWND,const WCHAR *,WNDPROC,UsagePanel *,const WCHAR *,int,int,int);
static void usageOpen(void)
{
    UsagePanel panel={0};
    lx_usage_open(win,list,L"VeyndirUsage",usageProc,&panel,cwd,flags,searchMode,busy);
}
#ifdef VEYNDIR_CONFLICT_TEST
extern void lx_usage_update(UsagePanel *);
#define usageRank lx_usage_update
extern void lx_usage_tiles(UsageBox *,size_t,U,int,int,int,int);
#endif
