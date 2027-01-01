#pragma once

// On-demand view of the existing size jobs. Keep only the largest entries and
// one aggregate, even for very large directories. No new scans or bitmaps.
enum { USAGE_TOP = 10, USAGE_ACTION = 82 };
static HWND usageWindow;
typedef struct
{
    int id, partial;
    U value;
    RECT tile, line;
} UsageBox;
typedef struct
{
    UsageBox items[USAGE_TOP+1];
    LONG serial;
    int n, nboxes, current, action, incomplete, seen, left, loadingNow;
    U total;
} UsagePanel;

_Static_assert(sizeof(UsageBox)==48, "Blood UsageBox layout");
extern int lx_usage_rank(UsageBox *,size_t,int,int,int *,int *,int *,U *);
extern void lx_usage_tiles(UsageBox *,size_t,U,int,int,int,int);
U lx_usage_read(int i,int *state)
{
    *state=rows[i]->state;
    return rows[i]->bytes;
}
static void usageRank(UsagePanel *p)
{
    int prev = p->n ? p->items[p->current].id : -1;
    p->seen = count;
    p->left = pending;
    p->loadingNow = loading;
    p->n=lx_usage_rank(p->items,ARRAYSIZE(p->items),count,prev,&p->current,
                       &p->incomplete,&p->nboxes,&p->total);
}
_Static_assert(offsetof(UsagePanel,serial)==528 && offsetof(UsagePanel,total)==568 &&
               sizeof(UsagePanel)==576, "Blood UsageState layout");
extern LRESULT CALLBACK lx_win_usage(HWND,UINT,WPARAM,LPARAM);
extern void lx_usage_modal(HWND,HWND,HWND);
#define usageProc lx_win_usage

void lx_usage_snapshot(int *n,int *left,int *reading){*n=count;*left=pending;*reading=loading;}
void lx_usage_update(UsagePanel *p){usageRank(p);}
void lx_usage_attach(HWND h){usageWindow=h;busy=h!=NULL;}
COLORREF lx_usage_highlight(void) { return highlight; }

// Text formatting uses the active native locale and the shared size formatter.
const WCHAR *lx_usage_caption(UsagePanel *p,int index,unsigned per,WCHAR *size,WCHAR *text)
{
    if(index==-1) {
        pretty(p->total,size);
        StringCchPrintfW(text,512,UI(0),(p->left||p->loadingNow||p->incomplete)?L"≥ ":L"",size,p->seen);
        return cwd;
    }
    if(index==-2) {
        StringCchPrintfW(text,512,UI(8),p->loadingNow?UI(9):L"",p->left,p->incomplete,(flags&1)?L"":UI(10));
        return NULL;
    }
    const UsageBox *item=&p->items[index];
    pretty(item->value,size);
    StringCchPrintfW(text,512,L"%s%s  ·  %u,%u %%",item->partial?L"≥ ":L"",size,per/10,per%10);
    return item->id<0 ? UI(6) : rows[item->id]->name;
}
int lx_usage_reveal(int id)
{
    if(id<0 || id>=count) return 0;
    Row *r=rows[id];
    if(r->attr & DIR) return SUCCEEDED(join(crumbTarget,cwd,r->name));
    if(*query) { SetWindowTextW(filter,L""); rebuild(); }
    selectName(r->name,0);
    return 0;
}
extern void lx_usage_open(HWND,HWND,const WCHAR *,WNDPROC,UsagePanel *,const WCHAR *,int,int);
static void usageOpen(void)
{
    if(busy) return;
    UsagePanel panel={0};
    lx_usage_open(win,list,L"VeyndirUsage",usageProc,&panel,cwd,flags,searchMode);
}
