extern LRESULT CALLBACK lx_win_search(HWND,UINT,WPARAM,LPARAM);
#define CHECK_SEARCH_STATE(T) _Static_assert(offsetof(T,h)==0 && offsetof(T,edit)==8 && \
    offsetof(T,button)==16 && offsetof(T,info)==24 && offsetof(T,table)==32 && \
    offsetof(T,thread)==40 && offsetof(T,closing)==48 && offsetof(T,stop)==56,"Blood search state ABI")
void lx_search_stop(void *ctx){InterlockedExchange((volatile LONG *)((BYTE *)ctx+56),1);}
typedef struct { HWND edit,button,info,table; } SearchControls;
extern int lx_search_controls(HWND,const WCHAR *,SearchControls *);
_Static_assert(sizeof(WNDCLASSW)==72 && offsetof(WNDCLASSW,lpfnWndProc)==8 &&
    offsetof(WNDCLASSW,lpszClassName)==64 && sizeof(MONITORINFO)==40 &&
    offsetof(MONITORINFO,rcWork)==20,"Blood popup ABI");
extern HWND lx_window_popup(HWND,const WCHAR *,WNDPROC,int,int,int,HBRUSH,UINT,DWORD,DWORD,int,void *);
extern void lx_modal_begin(HWND,HWND,HWND);
extern void lx_modal_end(HWND,HWND,HWND);
// SDK layouts and messages shared by Blood window procedures.
_Static_assert(sizeof(NMHDR)==24 && offsetof(NMLVDISPINFOW,item)==24 &&
    offsetof(LVITEMW,pszText)==24 && offsetof(LVITEMW,cchTextMax)==32 &&
    sizeof(LVCOLUMNW)==56 && offsetof(LVCOLUMNW,pszText)==16 &&
    LVN_GETDISPINFOW==0xffffff4f && LVM_INSERTCOLUMNW==0x1061 &&
    LVM_SETITEMCOUNT==0x102f && LVM_SETEXTENDEDLISTVIEWSTYLE==0x1036,"Blood list ABI");
const WCHAR *lx_ui_string(int index){return (UINT)index<ARRAYSIZE(messages[0])?UI(index):L"";}
void lx_theme_window(HWND hwnd){themeWindow(hwnd);}
// Native controls, custom paint. Locations and styles stay at system DPI.
static HFONT glyph, brand, mini;
static const WCHAR *labels(int i) {
    const WCHAR *names[] = {
    L"+",        L"×",          UI(106),      UI(107),   UI(108), UI(109), UI(110),
    UI(45), UI(111), UI(112),    UI(113),   UI(114), UI(115),   UI(116),
    UI(117),    UI(118),    UI(119), UI(120)};
    return names[i];
}
extern void lx_frame_fonts(int,HFONT *,size_t);
static void initDesign(void)
{
    HFONT faces[5];
    lx_frame_fonts(dpi,faces,ARRAYSIZE(faces));
    glyph=faces[0]; brand=faces[1]; mini=faces[2]; font=faces[3]; bold=faces[4];
}
typedef struct {
    HBRUSH background,bar;
    HFONT face,heavy,icon;
    COLORREF ink,muted,accent,surface,panel;
    int dpi;
    COLORREF edge,highlight,hot;
    HFONT mini;
} PaintStyle;
_Static_assert(sizeof(PaintStyle)==88 && offsetof(PaintStyle,mini)==80 && sizeof(PAINTSTRUCT)==72 && sizeof(TRACKMOUSEEVENT)==24 &&
               sizeof(RECT)==16 && TCM_GETITEMRECT==0x130a && TCM_GETCURSEL==0x130b &&
               TCM_GETITEMCOUNT==0x1304, "Blood painting ABI");
void lx_paint_style(PaintStyle *out)
{
    *out=(PaintStyle){white,pale,font,bold,glyph,ink,muted,teal,surface,panelColor,dpi,edge,highlight,themeHot,mini};
}
extern void lx_paint_box(HDC,const RECT *,COLORREF,int);
extern void lx_paint_label(HDC,const RECT *,HFONT,const WCHAR *,COLORREF,UINT);
static void box(HDC dc, RECT r, COLORREF color, int corner)
{
    lx_paint_box(dc,&r,color,px(corner));
}
static void textAt(HDC dc, RECT r, HFONT face, const WCHAR *s, COLORREF c, UINT align)
{
    lx_paint_label(dc,&r,face,s,c,align);
}
static void sym(HDC dc, RECT r, WCHAR c, COLORREF col)
{
    WCHAR s[] = {c, 0};
    textAt(dc, r, glyph, s, col, DT_CENTER);
}
extern void lx_frame_base(HWND,HDC);
static void paintBase(HWND h,HDC dc){lx_frame_base(h,dc);}
void lx_frame_split(int x,int y,int w,int h){dualLayout(x,y,w,h);}
void lx_frame_gallery(void){gallerySpacing();}
extern void lx_frame_resize(HWND,const HWND *,size_t,int,int,int,int *,size_t);
static void layout(void)
{
    static int columns[4];
    HWND controls[26]={tabs,side,addr,pathBar,filter,list,status,vPick};
    memcpy(controls+8,buttons,sizeof buttons);
    lx_frame_resize(win,controls,ARRAYSIZE(controls),dpi,!!dualHost,gallery,columns,ARRAYSIZE(columns));
}
extern void lx_frame_sync(HWND,HWND,const WCHAR *);
extern int lx_frame_path(HDC,const RECT *,const WCHAR *,size_t,int *,size_t);
extern int lx_frame_hit(HWND,const WCHAR *,size_t,const int *,size_t);
extern void lx_frame_place(HWND,HDC,const RECT *,int,int,int);
extern void lx_frame_button(HWND,HDC,const RECT *,size_t,const WCHAR *,unsigned,unsigned);
static void pathSync(void){lx_frame_sync(pathBar,addr,cwd);}
static int crumbs[9],crumbCount;
static void pathClick(void)
{
    int end=lx_frame_hit(pathBar,cwd,wcslen(cwd),crumbs,3*crumbCount);
    if(end>0){
        StringCchCopyNW(crumbTarget,N,cwd,end);
        post(8);
        return;
    }
    ShowWindow(pathBar,SW_HIDE);
    focusEdit(addr);
}
static void draw(DRAWITEMSTRUCT *d)
{
    int down=d->itemState & ODS_SELECTED;
    if(d->hwndItem==pathBar)
        crumbCount=lx_frame_path(d->hDC,&d->rcItem,cwd,wcslen(cwd),crumbs,ARRAYSIZE(crumbs));
    else if(d->hwndItem==side)
        lx_frame_place(side,d->hDC,&d->rcItem,(int)d->itemID,down,basePlaces);
    else if(d->CtlID>=100 && d->CtlID<=117) {
        UINT i=d->CtlID-100;
        unsigned flags=down | (uiLang?2:0) | (gallery?4:0) | (i==8&&!canUndo()?8:0) | (searchMode?16:0);
        lx_frame_button(d->hwndItem,d->hDC,&d->rcItem,i,labels(i),flags,shelfCount);
    }
}
_Static_assert(LVM_GETSUBITEMRECT==0x1038 && LVM_GETCOLUMNWIDTH==0x101d &&
    LVM_SETCOLUMNWIDTH==0x101e && CDDS_ITEMPOSTPAINT==0x10002 &&
    (CDDS_ITEMPREPAINT|CDDS_SUBITEM)==0x30001, "Blood detail ABI");
extern int lx_frame_detail(UINT,int,DWORD,U,U,HWND,size_t,HDC,COLORREF *);
static LRESULT detailNotify(NMHDR *nm)
{
    NMLVCUSTOMDRAW *cd=(void *)nm;
    DWORD stage=cd->nmcd.dwDrawStage;
    size_t i=cd->nmcd.dwItemSpec;
    int sub=stage==(CDDS_ITEMPREPAINT|CDDS_SUBITEM);
    if(stage==CDDS_ITEMPOSTPAINT){
        if(thumbFlags&1) thumbDetail(cd);
        tagsDetail(cd);
    }
    Row *row=(sub || stage==CDDS_ITEMPOSTPAINT) && i<(size_t)visible ? view[i] : NULL;
    if(sub && !row) return CDRF_DODEFAULT;
    COLORREF color=0;
    int result=lx_frame_detail(stage,sub?cd->iSubItem:0,row?row->attr:0,row?row->bytes:0,
                               largest,list,i,cd->nmcd.hdc,&color);
    if(sub) cd->clrText=color;
    return result;
}
extern LRESULT CALLBACK lx_win_hover(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
extern LRESULT CALLBACK lx_win_tabs(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
int lx_tab_caption(HWND h,int index,WCHAR *label,size_t capacity)
{
    TCITEMW item={.mask=TCIF_TEXT,.pszText=label,.cchTextMax=(int)capacity};
    return TabCtrl_GetItem(h,index,&item);
}
extern void lx_frame_bind(HWND,SUBCLASSPROC,SUBCLASSPROC,int,const HWND *,size_t);
extern int lx_frame_tips(HWND,HWND,const HWND *,size_t,const WCHAR *const *,size_t);
_Static_assert(sizeof(TOOLINFOW)==72 && offsetof(TOOLINFOW,lpszText)==48 && TTM_ADDTOOLW==0x432 &&
               TCM_SETITEMSIZE==0x1329 && LB_GETTEXT==0x189 && LB_GETTEXTLEN==0x18a,"Blood toolbar ABI");
static void ensureTips(HWND target)
{
    static int ready;
    if(ready || GetParent(target)!=win) return;
    int id=GetDlgCtrlID(target);
    if(id<100 || id>=118) return;
    const WCHAR *names[18];
    for(int i=0;i<18;i++) names[i]=labels(i);
    ready=lx_frame_tips(win,target,buttons,ARRAYSIZE(buttons),names,ARRAYSIZE(names));
}
