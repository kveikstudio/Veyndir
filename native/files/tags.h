#pragma once
// Path tags are owned by the UI thread. Lazily read only this directory's
// record. No file handles, ADS writes, timestamps or cloud downloads.
static int searchMode;
static void rebuild(void);
static const WCHAR *tagRoot=L"Software\\Veyndir\\Tags";
extern void lx_tag_action(int,int,int,HWND,HWND,HWND);
extern void lx_tag_menu(HMENU,UINT,int,int,int,int,int,int,HBITMAP *,size_t);
extern void lx_tag_badge(HDC,HWND,int,int,COLORREF,int,const RECT *);
// The index borrows offsets in the original UTF-16 record. Allocate both
// buffers on first use and keep ownership on the UI thread.
static struct { WCHAR *data; UINT *order; int units,count,loaded; } tagCache;
extern int lx_tag_size(HKEY,const WCHAR *,size_t,const WCHAR *,size_t,WCHAR *,size_t);
extern int lx_tag_read(HKEY,const WCHAR *,size_t,const WCHAR *,size_t,WCHAR *,size_t,const WCHAR *,size_t);
extern int lx_tag_index(const WCHAR *,size_t,U,UINT *,size_t);
extern int lx_tag_color(const WCHAR *,size_t,const UINT *,size_t,const WCHAR *,size_t);
extern int lx_tag_edit(HKEY,const WCHAR *,size_t,const WCHAR *,size_t,
                       WCHAR *,size_t,const UINT *,size_t,int,HWND);
extern int lx_tag_filter(int,const WCHAR *,size_t,int);
static void tagsReset(void)
{
    free(tagCache.order);
    free(tagCache.data);
    ZeroMemory(&tagCache,sizeof tagCache);
}
static int tagsLoad(void)
{
    if(tagCache.loaded)return tagCache.loaded>0;
    tagCache.loaded=-1;
    WCHAR key[17];
    size_t dir=wcslen(cwd),root=wcslen(tagRoot)+1;
    int units=lx_tag_size(HKEY_CURRENT_USER,tagRoot,root,cwd,dir,key,ARRAYSIZE(key));
    if(units<0)return 0;
    if(units){
        WCHAR *data=malloc((size_t)units*sizeof *data);
        if(!data)return 0;
        int n=lx_tag_read(HKEY_CURRENT_USER,tagRoot,root,key,ARRAYSIZE(key),data,units,cwd,dir);
        if(n<0){free(data);return 0;}
        UINT *order=n?malloc((size_t)n*sizeof *order):NULL;
        if(n && (!order || !lx_tag_index(data,units,dir+1,order,n))){
            free(data);free(order);return 0;
        }
        tagCache.data=data;
        tagCache.units=units;
        tagCache.order=order;
        tagCache.count=n;
    }
    tagCache.loaded=1;
    return 1;
}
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
static int tagsWrite(int color)
{
    tagsReset();
    if(!tagsLoad())return 0;
    return lx_tag_edit(HKEY_CURRENT_USER,tagRoot,wcslen(tagRoot)+1,cwd,wcslen(cwd),
                       tagCache.data,tagCache.units,tagCache.order,tagCache.count,color,list);
}
int lx_tag_apply(int color)
{
    int ok=tagsWrite(color);
    tagsReset();
    return ok;
}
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
    int i=selected();
    int valid=!searchMode && i>=0 && i<visible;
    int current=valid && ListView_GetSelectedCount(list)==1?tagsColor(view[i]):0;
    int n=!searchMode && tagsLoad()?tagCache.count:0;
    lx_tag_menu(parent,first,searchMode,valid,current,tagsQuery(query),n,px(14),bitmap,ARRAYSIZE(bitmap));
}
static void tagsMenu(HMENU parent){tagsMenuAt(parent,211);}
static void tagsShellMenu(HMENU parent){tagsMenuAt(parent,0x7110);}
