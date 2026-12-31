#pragma once
// Path tags are owned by the UI thread. Lazily read only this directory's
// record. No file handles, ADS writes, timestamps or cloud downloads.
static int searchMode;
static void rebuild(void);
#define TAG_MAX 4096
#define TAG_MAX_BYTES (1024*1024)
static const WCHAR tagRoot[]=L"Software\\Veyndir\\Tags";
static const COLORREF tagColors[]={
    0,RGB(227,68,79),RGB(239,126,37),RGB(236,179,17),RGB(37,172,111),
    RGB(43,137,231),RGB(154,95,223),RGB(221,87,164)
};
typedef struct { const WCHAR *name; int color; } TagEntry;
static struct { WCHAR *data; TagEntry *items; int count,loaded; } tagCache;
static void tagsReset(void)
{
    free(tagCache.items);
    free(tagCache.data);
    ZeroMemory(&tagCache,sizeof tagCache);
}
static int tagsOrder(const void *a,const void *b)
{
    return wcscmp(((const TagEntry*)a)->name,((const TagEntry*)b)->name);
}
// Index by directory hash. Always validate the original directory before use.
static void tagsKey(WCHAR *key)
{
    U h=14695981039346656037ULL;
    for(const WCHAR *s=cwd;*s;s++) h=(h^*s)*1099511628211ULL;
    StringCchPrintfW(key,32,L"%016llX",h);
}
static int tagsLoad(void)
{
    if(tagCache.loaded)return tagCache.loaded>0;
    tagCache.loaded=-1;
    WCHAR key[32];tagsKey(key);
    DWORD bytes=0;
    LONG err=RegGetValueW(HKEY_CURRENT_USER,tagRoot,key,RRF_RT_REG_BINARY,NULL,NULL,&bytes);
    if(err==ERROR_FILE_NOT_FOUND || err==ERROR_PATH_NOT_FOUND){tagCache.loaded=1;return 1;}
    if(err || bytes>TAG_MAX_BYTES || bytes<2 || bytes%2)return 0;
    WCHAR *data=malloc(bytes);
    if(!data)return 0;
    err=RegGetValueW(HKEY_CURRENT_USER,tagRoot,key,RRF_RT_REG_BINARY,NULL,data,&bytes);
    if(err || bytes<2 || bytes%2 || data[bytes/2-1] || wcscmp(cwd,data)){free(data);return 0;}
    // UTF-16 folder + NUL, then repeated [color code][leaf name][NUL].
    WCHAR *first=data+wcslen(data)+1,*end=data+bytes/2;
    int n=0;
    for(WCHAR *p=first;p<end;p+=wcslen(p)+1){
        if(p+1>=end || *p<1 || *p>7 || !p[1] || wcslen(p)>260 || ++n>TAG_MAX){free(data);return 0;}
    }
    TagEntry *entries=calloc(n?n:1,sizeof *entries);
    if(!entries){free(data);return 0;}
    int i=0;
    for(WCHAR *p=first;p<end;p+=wcslen(p)+1)entries[i++]=(TagEntry){p+1,*p};
    qsort(entries,n,sizeof *entries,tagsOrder);
    tagCache.data=data;
    tagCache.items=entries;
    tagCache.count=n;
    tagCache.loaded=1;
    return 1;
}
static TagEntry *tagsFind(const WCHAR *name)
{
    if(!tagCache.count)return NULL;
    TagEntry probe={name,0};
    return bsearch(&probe,tagCache.items,tagCache.count,sizeof probe,tagsOrder);
}
static int tagsColor(Row *r)
{
    if(searchMode || !tagsLoad())return 0;
    TagEntry *t=tagsFind(r->name);
    return t?t->color:0;
}
static int tagsQuery(const WCHAR *s){return !_wcsnicmp(s,L"tag:",4);}
static int tagsMatches(Row *r)
{
    static const WCHAR *const aliases[]={L"",L"red",L"orange",L"yellow",L"green",L"blue",L"purple",L"pink"};
    int c=tagsColor(r);
    const WCHAR *q=query+4;
    return c && (!*q || !wcscmp(q,L"*") || !lstrcmpiW(q,UI(660+c)) || !lstrcmpiW(q,aliases[c]));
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
static int tagsWrite(int color)
{
    tagsReset();
    if(!tagsLoad())return 0;
    if(color<0){
        WCHAR key[32];tagsKey(key);
        LONG result=RegDeleteKeyValueW(HKEY_CURRENT_USER,tagRoot,key);
        return !result || result==ERROR_FILE_NOT_FOUND || result==ERROR_PATH_NOT_FOUND;
    }
    UINT n=ListView_GetSelectedCount(list);
    if(!n || (color && n>TAG_MAX))return 0;
    int total=tagCache.count;
    if(color){
        TagEntry *arr=realloc(tagCache.items,(total+n)*sizeof *arr);
        if(!arr)return 0;
        tagCache.items=arr;
    }
    for(int i=selected();i>=0;i=ListView_GetNextItem(list,i,LVNI_SELECTED)){
        if(i>=visible)return 0;
        const WCHAR *name=view[i]->name;
        TagEntry *t=tagsFind(name);
        if(t)t->color=color;
        else if(color){
            if(total>=TAG_MAX || total>=tagCache.count+(int)n)return 0;
            tagCache.items[total++]=(TagEntry){name,color};
        }
    }
    size_t dirChars=wcslen(cwd)+1,chars=dirChars;
    for(int i=0;i<total;i++)if(tagCache.items[i].color)
        chars+=wcslen(tagCache.items[i].name)+2;
    if(chars*sizeof(WCHAR)>TAG_MAX_BYTES)return 0;
    WCHAR key[32];tagsKey(key);
    if(chars==dirChars){
        LONG code=RegDeleteKeyValueW(HKEY_CURRENT_USER,tagRoot,key);
        return !code || code==ERROR_FILE_NOT_FOUND || code==ERROR_PATH_NOT_FOUND;
    }
    WCHAR *data=malloc(chars*sizeof *data);
    if(!data)return 0;
    memcpy(data,cwd,dirChars*sizeof *data);
    WCHAR *p=data+dirChars;
    for(int i=0;i<total;i++){
        TagEntry t=tagCache.items[i];
        if(!t.color)continue;
        *p++=(WCHAR)t.color;
        size_t len=wcslen(t.name)+1;
        memcpy(p,t.name,len*sizeof *p);p+=len;
    }
    LONG code=RegSetKeyValueW(HKEY_CURRENT_USER,tagRoot,key,REG_BINARY,data,(DWORD)(chars*sizeof *data));
    free(data);
    return !code;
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
