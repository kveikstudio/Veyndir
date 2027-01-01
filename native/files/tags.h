#pragma once
// Path tags are owned by the UI thread. Lazily read only this directory's
// record. No file handles, ADS writes, timestamps or cloud downloads.
static int searchMode;
static void rebuild(void);
static const WCHAR *tagRoot=L"Software\\Veyndir\\Tags";
extern void lx_tag_action(int,int,int,HWND,HWND,HWND);
extern void lx_tag_controls(HMENU,UINT,int,int,int,HWND,int,int,HBITMAP *,size_t);
extern void lx_tag_badge(HDC,HWND,int,int,COLORREF,int,const RECT *);
// The index borrows offsets in the original UTF-16 record. Allocate both
// buffers on first use and keep ownership on the UI thread.
typedef struct { WCHAR *data; UINT *order; int units,count,loaded,padding; } TagSnapshot;
static TagSnapshot tagCache;
extern void lx_tag_reset(TagSnapshot *);
extern int lx_tag_snapshot(TagSnapshot *,HKEY,const WCHAR *,size_t,const WCHAR *,size_t,int,int);
extern int lx_tag_read(HKEY,const WCHAR *,size_t,const WCHAR *,size_t,WCHAR *,size_t,const WCHAR *,size_t);
extern int lx_tag_index(const WCHAR *,size_t,U,UINT *,size_t);
extern int lx_tag_color(const WCHAR *,size_t,const UINT *,size_t,const WCHAR *,size_t);
extern int lx_tag_edit(HKEY,const WCHAR *,size_t,const WCHAR *,size_t,
                       WCHAR *,size_t,const UINT *,size_t,int,HWND);
extern int lx_tag_filter(int,const WCHAR *,size_t,int);
// Typed slice bridges for the Blood-owned allocations.
int lx_tag_retrieve(const WCHAR *key,WCHAR *data,size_t units)
{
    return lx_tag_read(HKEY_CURRENT_USER,tagRoot,wcslen(tagRoot)+1,key,17,data,units,cwd,wcslen(cwd));
}
int lx_tag_sort_record(const WCHAR *data,size_t units,U start,UINT *order,size_t count)
{
    return lx_tag_index(data,units,start,order,count);
}
int lx_tag_save_record(const TagSnapshot *s,int color)
{
    return lx_tag_edit(HKEY_CURRENT_USER,tagRoot,wcslen(tagRoot)+1,cwd,wcslen(cwd),
                       s->data,s->units,s->order,s->count,color,list);
}
static void tagsReset(void){lx_tag_reset(&tagCache);}
static int tagSnapshot(int write,int color)
{
    return lx_tag_snapshot(&tagCache,HKEY_CURRENT_USER,tagRoot,wcslen(tagRoot)+1,cwd,wcslen(cwd),write,color);
}
static int tagsLoad(void){return tagCache.loaded?tagCache.loaded>0:tagSnapshot(0,0);}
static int tagsColor(Row *r)
{
    if(searchMode || !tagsLoad() || !tagCache.count)return 0;
    return lx_tag_color(tagCache.data,tagCache.units,tagCache.order,tagCache.count,r->name,wcslen(r->name));
}
static int tagsQuery(const WCHAR *s){return !_wcsnicmp(s,L"tag:",4);}
static int tagsMatches(Row *r)
{
    int c=tagsColor(r);
    const WCHAR *q=query+4;
    return c && lx_tag_filter(c,q,wcslen(q),!lstrcmpiW(q,UI(660+c)));
}
static void tagsDetail(NMLVCUSTOMDRAW *cd)
{
    int i=(int)cd->nmcd.dwItemSpec;
    if(i<0 || i>=visible)return;
    int c=tagsColor(view[i]);
    if(c)lx_tag_badge(cd->nmcd.hdc,list,i,c,surface,dpi,&(RECT){0});
}
static void tagsTile(HDC dc,int i,RECT tile)
{
    int c=tagsColor(view[i]);
    if(c)lx_tag_badge(dc,list,-1,c,surface,dpi,&tile);
}
// Re-read under a writer lock. Each edit replaces one value or leaves the
// existing value untouched if allocation fails or the size cap is exceeded.
int lx_tag_name(int i,WCHAR *name,size_t capacity)
{
    return i>=0 && i<visible && SUCCEEDED(StringCchCopyW(name,capacity,view[i]->name));
}
static int tagsWrite(int color){return tagSnapshot(1,color);}
int lx_tag_apply(int color){return tagsWrite(color);}
int lx_tag_count(void){return tagsLoad()?tagCache.count:0;}
int lx_tag_at(int i){return i>=0 && i<visible?tagsColor(view[i]):0;}
int lx_tag_refresh(void)
{
    if(!tagsQuery(query))return 0;
    rebuild();
    return 1;
}
static void tagsAction(int code)
{
    lx_tag_action(code,searchMode,selected(),win,list,filter);
}
static void tagsMenuAt(HMENU parent,UINT first)
{
    static HBITMAP bitmap[8];
    lx_tag_controls(parent,first,searchMode,selected(),visible,list,tagsQuery(query),px(14),bitmap,ARRAYSIZE(bitmap));
}
static void tagsMenu(HMENU parent){tagsMenuAt(parent,211);}
static void tagsShellMenu(HMENU parent){tagsMenuAt(parent,0x7110);}
