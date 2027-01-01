#pragma once
// Path tags are owned by the UI thread. Lazily read only this directory's
// record. No file handles, ADS writes, timestamps or cloud downloads.
static int searchMode;
static void rebuild(void);
static const WCHAR *tagRoot=L"Software\\Veyndir\\Tags";
static const COLORREF tagColors[]={
    0,RGB(227,68,79),RGB(239,126,37),RGB(236,179,17),RGB(37,172,111),
    RGB(43,137,231),RGB(154,95,223),RGB(221,87,164)
};
// The index borrows offsets in the original UTF-16 record. Allocate both
// buffers on first use and keep ownership on the UI thread.
static struct { WCHAR *data; UINT *order; int units,count,loaded; } tagCache;
extern void lx_tag_key(const WCHAR *,size_t,WCHAR *,size_t);
extern int lx_tag_size(HKEY,const WCHAR *,size_t,const WCHAR *,size_t);
extern int lx_tag_read(HKEY,const WCHAR *,size_t,const WCHAR *,size_t,WCHAR *,size_t,const WCHAR *,size_t);
extern int lx_tag_index(const WCHAR *,size_t,U,UINT *,size_t);
extern int lx_tag_color(const WCHAR *,size_t,const UINT *,size_t,const WCHAR *,size_t);
extern int lx_tag_edit(HKEY,const WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t,
                       WCHAR *,size_t,const UINT *,size_t,int,UINT);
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
    lx_tag_key(cwd,dir,key,ARRAYSIZE(key));
    int units=lx_tag_size(HKEY_CURRENT_USER,tagRoot,root,key,ARRAYSIZE(key));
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
static void tagsBadge(HDC dc,int color,int x,int y,int radius)
{
    int saved=SaveDC(dc);
    SelectObject(dc,GetStockObject(DC_BRUSH));
    SelectObject(dc,GetStockObject(DC_PEN));
    SetDCPenColor(dc,surface);
    SetDCBrushColor(dc,tagColors[color]);
    Ellipse(dc,x-radius,y-radius,x+radius+1,y+radius+1);
    RestoreDC(dc,saved);
}
static void tagsDetail(NMLVCUSTOMDRAW *cd)
{
    int i=(int)cd->nmcd.dwItemSpec;
    if(i<0 || i>=visible)return;
    int c=tagsColor(view[i]);
    RECT icon;
    if(c && ListView_GetItemRect(list,i,&icon,LVIR_ICON))
        tagsBadge(cd->nmcd.hdc,c,icon.right-px(6),(icon.top+icon.bottom)/2+px(6),px(6));
}
static void tagsTile(HDC dc,int i,RECT tile)
{
    int c=tagsColor(view[i]);
    if(c)tagsBadge(dc,c,tile.right-px(15),tile.top+px(15),px(8));
}
// Re-read under a writer lock. Each edit replaces one value or leaves the
// existing value untouched if allocation fails or the size cap is exceeded.
int lx_tag_selected(int previous,WCHAR *name,size_t capacity)
{
    int i=ListView_GetNextItem(list,previous,LVNI_SELECTED);
    if(i<0 || i>=visible || FAILED(StringCchCopyW(name,capacity,view[i]->name)))return -1;
    return i;
}
static int tagsWrite(int color)
{
    tagsReset();
    if(!tagsLoad())return 0;
    WCHAR key[17];
    size_t dir=wcslen(cwd);
    lx_tag_key(cwd,dir,key,ARRAYSIZE(key));
    return lx_tag_edit(HKEY_CURRENT_USER,tagRoot,wcslen(tagRoot)+1,key,ARRAYSIZE(key),cwd,dir,
                       tagCache.data,tagCache.units,tagCache.order,tagCache.count,color,ListView_GetSelectedCount(list));
}
static void tagsAction(int code)
{
    if(searchMode){issue(UI(674));return;}
    if(code>=219 && code<=227){
        WCHAR q[80]=L"";
        if(code!=227)fmt(q,L"tag:%s",code==219?L"*":UI(660+code-219));
        SetWindowTextW(filter,q);
        SetFocus(list);
        return;
    }
    if(code==228){
        if(MessageBoxW(win,UI(675),UI(660),MB_YESNO|MB_ICONQUESTION|MB_DEFBUTTON2)!=IDYES)return;
    }else if(code<211 || code>218 || selected()<0)return;
    HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\Veyndir.Tags.Write");
    DWORD state=mutex?WaitForSingleObject(mutex,250):WAIT_FAILED;
    int ok=0;
    if(state==WAIT_OBJECT_0 || state==WAIT_ABANDONED){
        ok=tagsWrite(code==228?-1:code==218?0:code-210);
        tagsReset();
        ReleaseMutex(mutex);
    }
    if(mutex)CloseHandle(mutex);
    if(!ok)issue(UI(673));
    if(tagsQuery(query))rebuild();
    else InvalidateRect(list,NULL,FALSE);
    SetFocus(list);
}
// Both assignments and filters show a swatch plus a localized text label.
// Cache only seven tiny GDI bitmaps, created on first menu use.
static void tagsSwatch(HMENU menu,UINT cmd,int c)
{
    static HBITMAP bitmap[8];
    if(!bitmap[c]){
        int dim=px(14);
        BITMAPINFO bi={0};
        bi.bmiHeader=(BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER),dim,-dim,1,32,BI_RGB};
        DWORD *bits=NULL;
        bitmap[c]=CreateDIBSection(NULL,&bi,DIB_RGB_COLORS,(void**)&bits,NULL,0);
        if(!bitmap[c])return;
        COLORREF rgb=tagColors[c];
        DWORD color=0xff000000u|(GetRValue(rgb)<<16)|(GetGValue(rgb)<<8)|GetBValue(rgb);
        for(int y=0;y<dim;y++)for(int x=0;x<dim;x++){
            int u=2*x+1-dim,v=2*y+1-dim;
            bits[y*dim+x]=u*u+v*v<=dim*dim?color:0;
        }
    }
    MENUITEMINFOW info={.cbSize=sizeof info,.fMask=MIIM_BITMAP,.hbmpItem=bitmap[c]};
    SetMenuItemInfoW(menu,cmd,FALSE,&info);
}
static void tagsMenuAt(HMENU parent,UINT first)
{
    HMENU menu=CreatePopupMenu(),find=CreatePopupMenu();
    if(!menu || !find){if(menu)DestroyMenu(menu);if(find)DestroyMenu(find);return;}
    int i=selected();
    int valid=!searchMode && i>=0 && i<visible;
    int current=valid && ListView_GetSelectedCount(list)==1?tagsColor(view[i]):0;
    AppendMenuW(find,MF_STRING,first+8,UI(670));
    for(int c=1;c<=7;c++){
        AppendMenuW(menu,MF_STRING|(valid?0:MF_GRAYED)|(current==c?MF_CHECKED:0),first+c-1,UI(660+c));
        AppendMenuW(find,MF_STRING,first+8+c,UI(660+c));
        tagsSwatch(menu,first+c-1,c);
        tagsSwatch(find,first+8+c,c);
    }
    AppendMenuW(menu,MF_STRING|(valid?0:MF_GRAYED),first+7,UI(668));
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_POPUP,(UINT_PTR)find,UI(669));
    AppendMenuW(menu,MF_STRING|(tagsQuery(query)?0:MF_GRAYED),first+16,UI(671));
    if(!searchMode && tagsLoad() && tagCache.count)AppendMenuW(menu,MF_STRING,first+17,UI(672));
    AppendMenuW(parent,MF_POPUP|(searchMode?MF_GRAYED:0),(UINT_PTR)menu,UI(660));
}
static void tagsMenu(HMENU parent){tagsMenuAt(parent,211);}
static void tagsShellMenu(HMENU parent){tagsMenuAt(parent,0x7110);}
