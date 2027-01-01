#pragma once
// The UI owns the active view and snapshot. Tag names live in the
// validated UTF-16 record. The index borrows offsets into that record.
static int searchMode;
static void rebuild(void);
static const WCHAR *tagRoot=L"Software\\Veyndir\\Tags";
typedef struct { WCHAR *data; UINT *order; int units,count,loaded,padding; } TagSnapshot;
static TagSnapshot tagCache;
_Static_assert(sizeof(TagSnapshot)==32 && offsetof(TagSnapshot,loaded)==24,"Tag snapshot ABI");

extern void lx_tag_action(int,int,int,HWND,HWND,HWND);
extern void lx_tag_controls(HMENU,UINT,int,int,int,HWND,int,int,HBITMAP *,size_t);
extern void lx_tag_paint(HDC,HWND,int,int,Row **,int,int,COLORREF,int,const RECT *);
extern int lx_tag_resolve(Row *,int,const WCHAR *,size_t,int);
extern int lx_tag_query(const WCHAR *);
extern void lx_tag_reset(TagSnapshot *);
extern int lx_tag_snapshot(TagSnapshot *,HKEY,const WCHAR *,size_t,const WCHAR *,size_t,int,int);
extern int lx_tag_read(HKEY,const WCHAR *,size_t,const WCHAR *,size_t,WCHAR *,size_t,const WCHAR *,size_t);
extern int lx_tag_index(const WCHAR *,size_t,U,UINT *,size_t);
extern int lx_tag_color(const WCHAR *,size_t,const UINT *,size_t,const WCHAR *,size_t);
extern int lx_tag_edit(HKEY,const WCHAR *,size_t,const WCHAR *,size_t,
                       WCHAR *,size_t,const UINT *,size_t,int,HWND);

// Convert the owned allocations to Blood slices at the ABI boundary.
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
int lx_tag_cached(const Row *r)
{
    return lx_tag_color(tagCache.data,tagCache.units,tagCache.order,tagCache.count,r->name,wcslen(r->name));
}
static void tagsReset(void){lx_tag_reset(&tagCache);}
static int tagSnapshot(int write,int color)
{
    return lx_tag_snapshot(&tagCache,HKEY_CURRENT_USER,tagRoot,wcslen(tagRoot)+1,cwd,wcslen(cwd),write,color);
}
static int tagsWrite(int color){return tagSnapshot(1,color);}
int lx_tag_apply(int color){return tagsWrite(color);}
int lx_tag_load(void){return tagSnapshot(0,0);}
const TagSnapshot *lx_tag_current(void){return &tagCache;}
static int tagsColor(Row *r){return lx_tag_resolve(r,searchMode,NULL,0,0);}
static int tagsQuery(const WCHAR *s){return lx_tag_query(s);}
static int tagsMatches(Row *r){return lx_tag_resolve(r,searchMode,query,ARRAYSIZE(query),1);}
int lx_tag_filtered(void){return tagsQuery(query);}
static void tagsDetail(NMLVCUSTOMDRAW *cd)
{
    lx_tag_paint(cd->nmcd.hdc,list,(int)cd->nmcd.dwItemSpec,0,view,visible,searchMode,surface,dpi,&(RECT){0});
}
static void tagsTile(HDC dc,int i,RECT tile)
{
    lx_tag_paint(dc,list,i,1,view,visible,searchMode,surface,dpi,&tile);
}
static void tagsAction(int code){lx_tag_action(code,searchMode,selected(),win,list,filter);}
static void tagsMenuAt(HMENU parent,UINT first)
{
    static HBITMAP bitmap[8];
    lx_tag_controls(parent,first,searchMode,selected(),visible,list,tagsQuery(query),px(14),bitmap,ARRAYSIZE(bitmap));
}
static void tagsMenu(HMENU parent){tagsMenuAt(parent,211);}
static void tagsShellMenu(HMENU parent){tagsMenuAt(parent,0x7110);}
