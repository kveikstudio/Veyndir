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
static const WCHAR symbols[] = {0xe710, 0xe711, 0xe72b, 0xe72a, 0xe74a, 0xe72c, 0xe8f4, 0xe7b3, 0xe7a7,
                                0xe756, 0xf012, 0xe712, 0xe721, 0xe718, 0xe897, 0xe80a, 0xe721, 0xe8c8};
static void initDesign(void)
{
    glyph =
        CreateFontW(-px(16), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe Fluent Icons");
    brand = CreateFontW(-px(22), 0, 0, 0, 650, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    mini = CreateFontW(-px(12), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}
typedef struct {
    HBRUSH background,bar;
    HFONT face,heavy,icon;
    COLORREF ink,muted,accent,surface,panel;
    int dpi;
} PaintStyle;
_Static_assert(sizeof(PaintStyle)==64 && sizeof(PAINTSTRUCT)==72 && sizeof(TRACKMOUSEEVENT)==24 &&
               sizeof(RECT)==16 && TCM_GETITEMRECT==0x130a && TCM_GETCURSEL==0x130b &&
               TCM_GETITEMCOUNT==0x1304, "Blood painting ABI");
void lx_paint_style(PaintStyle *out)
{
    *out=(PaintStyle){white,pale,font,bold,glyph,ink,muted,teal,surface,panelColor,dpi};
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
static void paintBase(HWND h, HDC dc)
{
    RECT r;
    GetClientRect(h, &r);
    FillRect(dc, &r, white);
    int s = px(198);
    RECT nav = {0, 0, s, r.bottom};
    FillRect(dc, &nav, pale);
    textAt(dc, (RECT){px(21), px(49), px(145), px(82)}, mini, UI(122), muted, 0);
    box(dc, (RECT){s, 0, r.right, px(46)}, panelColor, 0);
    box(dc, (RECT){s + px(171), px(57), r.right - px(331), px(93)}, panelColor, 12);
    box(dc, (RECT){r.right - px(320), px(57), r.right - px(139), px(93)}, panelColor, 12);
    sym(dc, (RECT){r.right - px(318), px(57), r.right - px(284), px(93)}, 0xe721, muted);
    box(dc, (RECT){s + px(16), px(142), r.right - px(16), px(143)}, edge, 0);
    box(dc, (RECT){s, r.bottom - px(39), r.right, r.bottom - px(38)}, edge, 0);
}
// Use the same geometry for initial creation and resizing. In particular,
// avoid creating 25 tiny controls and repainting each at its final size.
typedef struct { int x,y,w,h; } Bounds;
typedef struct {
    Bounds tabs,side,addr,pathBar,filter,list,status,vPick,buttons[18];
    int width;
} FrameLayout;
extern void lx_measure_frame(int *bounds, size_t count, int width, int height, int dpi, int picker);
static void measureFrame(FrameLayout *frame)
{
    RECT r;
    GetClientRect(win, &r);
    int bounds[26 * 4];
    _Static_assert(offsetof(FrameLayout, width) == sizeof(bounds), "Blood frame ABI");
    lx_measure_frame(bounds, ARRAYSIZE(bounds), r.right, r.bottom, dpi, !!vDialog);
    memcpy(frame, bounds, sizeof(bounds));
    frame->width = r.right;
}
static void positionChild(HWND control, Bounds b)
{
    MoveWindow(control,b.x,b.y,b.w,b.h,FALSE);
}
static void layout(void)
{
    FrameLayout f;
    measureFrame(&f);
    int w=f.width,s=px(198);
    positionChild(tabs,f.tabs);
    for(int i=0;i<18;i++) positionChild(buttons[i],f.buttons[i]);
    positionChild(addr,f.addr);
    positionChild(pathBar,f.pathBar);
    positionChild(filter,f.filter);
    positionChild(side,f.side);
    dualLayout(f.list.x,f.list.y,f.list.w,f.list.h);
    positionChild(status,f.status);
    if(vPick) positionChild(vPick,f.vPick);
    if (!gallery)
    {
        static int compact, saved[3];
        if(compact != !!dualHost) {
            compact=!!dualHost;
            for(int i=2;i<5;i++){
                if(compact) saved[i-2]=ListView_GetColumnWidth(list,i);
                ListView_SetColumnWidth(list,i,compact ? 0 : saved[i-2]);
            }
        }
        RECT area;
        GetClientRect(list,&area);
        ListView_SetColumnWidth(list,0,compact? max(px(120),area.right-ListView_GetColumnWidth(list,1)-px(19)) : max(px(194),w-s-px(550)));
    }
    else
        gallerySpacing();
    RedrawWindow(win,NULL,NULL,RDW_INVALIDATE|RDW_ERASE|RDW_ALLCHILDREN);
}
static void pathSync(void)
{
    if (!pathBar)
        return;
    SetWindowTextW(addr, cwd);
    ShowWindow(addr, SW_HIDE);
    ShowWindow(pathBar, SW_SHOWNOACTIVATE);
    InvalidateRect(pathBar, NULL, TRUE);
}
static int crumbX[8], crumbR[8], crumbEnd[8], crumbCount;
static void pathPaint(HDC dc, RECT r)
{
    FillRect(dc, &r, pale);
    sym(dc, (RECT){px(1), 0, px(30), r.bottom}, 0xe8b7, teal);
    // Keep the most specific locations visible. Ctrl+L always gives the whole path.
    r.left += px(34);
    int end = (int)wcslen(cwd), n = 0;
    int from[8], lengths[8], widths[8], room = r.right - r.left - px(50);
    HFONT last = SelectObject(dc, font);
    while (end > 0 && n < 8)
    {
        while (end && cwd[end - 1] == '\\')
            end--;
        if (!end)
            break;
        int start = end;
        while (start && cwd[start - 1] != '\\')
            start--;
        SIZE size;
        GetTextExtentPoint32W(dc, cwd + start, end - start, &size);
        int width = min(size.cx + px(3), room);
        if (n && (size.cx + px(2) > room || n == 3 || (n >= 2 && size.cx > px(140))))
            break;
        from[n] = start;
        lengths[n] = end - start;
        widths[n] = width;
        n++;
        room -= width + px(26);
        end = start;
        if (room < px(35))
            break;
    }
    SelectObject(dc, last);
    if (end > 0)
    {
        textAt(dc, (RECT){r.left, 0, r.left + px(22), r.bottom}, font, L"…", muted, DT_CENTER);
        r.left += px(24);
        sym(dc, (RECT){r.left, 0, r.left + px(19), r.bottom}, 0xe76c, muted);
        r.left += px(24);
    }
    crumbCount = 0;
    for (int i = n - 1; i >= 0; i--)
    {
        WCHAR part[512];
        StringCchCopyNW(part, 512, cwd + from[i], min(lengths[i], 510));
        if (i == 0)
            widths[i] = r.right - r.left;
        else
        {
            crumbX[crumbCount] = r.left;
            crumbR[crumbCount] = r.left + widths[i];
            crumbEnd[crumbCount++] = from[i] + lengths[i];
        }
        textAt(dc, (RECT){r.left, 0, r.left + widths[i], r.bottom}, i ? font : bold, part, i ? muted : ink, 0);
        r.left += widths[i];
        if (i)
        {
            sym(dc, (RECT){r.left, 0, r.left + px(26), r.bottom}, 0xe76c, muted);
            r.left += px(26);
        }
    }
}
static void pathClick(void)
{
    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(pathBar, &pt);
    for (int i = 0; i < crumbCount; i++)
    {
        if (pt.x >= crumbX[i] && pt.x < crumbR[i] && crumbEnd[i] < (int)wcslen(cwd))
        {
            int end = crumbEnd[i];
            if (end == 2 && cwd[1] == ':')
                end++;
            StringCchCopyNW(crumbTarget, N, cwd, end);
            post(8);
            return;
        }
    }
    ShowWindow(pathBar, SW_HIDE);
    focusEdit(addr);
}
static void draw(DRAWITEMSTRUCT *d)
{
    RECT r = d->rcItem;
    HDC dc = d->hDC;
    if (d->hwndItem == pathBar)
    {
        pathPaint(dc, r);
        return;
    }
    if (d->hwndItem == side)
    {
        if (d->itemID == (UINT)-1)
            return;
        WCHAR text[512];
        SendMessageW(side, LB_GETTEXT, d->itemID, (LPARAM)text);
        int idx = d->itemID, active = d->itemState & ODS_SELECTED;
        static const WCHAR icon[] = {0xe80f, 0xe7f4, 0xe896, 0xe8a5, 0xeb9f, 0xe8d6, 0xe714};
        FillRect(dc, &r, pale);
        InflateRect(&r, -px(10), -px(2));
        if (active)
            box(dc, r, highlight, 14);
        sym(dc, (RECT){px(16), r.top, px(49), r.bottom},
            idx >= basePlaces ? 0xe718
            : idx < 7         ? icon[idx]
                              : 0xeda2,
            active ? teal : muted);
        r.left = px(54);
        r.right -= px(4);
        textAt(dc, r, active ? bold : font, text[0] == 0x2605 ? text + 4 : text, active ? teal : ink, 0);
        return;
    }
    if (d->CtlID < 100 || d->CtlID > 117)
        return;
    int i = d->CtlID - 100;
    POINT pt;
    GetCursorPos(&pt);
    ScreenToClient(d->hwndItem, &pt);
    int hot = PtInRect(&r, pt), down = d->itemState & ODS_SELECTED;
    if (i == 16 || i == 17)
    {
        FillRect(dc, &r, pale);
        box(dc, r, hot || down ? highlight : surface, 13);
        sym(dc, (RECT){px(5), 0, px(36), r.bottom}, symbols[i], teal);
        textAt(dc, (RECT){px(40), 0, r.right - px(57), r.bottom}, i==16 && uiLang ? font : bold, labels(i), ink, DT_LEFT);
        WCHAR countLabel[32];
        if (i == 16)
            cp(countLabel, UI(124));
        else
            fmt(countLabel, L"%d", shelfCount);
        textAt(dc, (RECT){r.right - px(60), 0, r.right - px(11), r.bottom}, mini, countLabel, teal, DT_RIGHT);
        return;
    }
    int dark = i == 12, active = i == 15 && gallery;
    FillRect(dc, &r, i == 13 || i <= 1 ? pale : white);
    if (dark || active || hot || down || i == 15)
        box(dc, r,
            dark             ? (hot ? themeHot : teal)
            : down || active ? highlight
            : hot            ? edge
                             : panelColor,
            13);
    COLORREF color = dark ? surface : i == 15 ? teal : i == 8 && !canUndo() ? RGB(135, 148, 158) : ink;
    const WCHAR *title = i == 12 && searchMode ? UI(106) : i == 15 && gallery ? UI(126) : labels(i);
    if (i < 6 || i == 11 || i == 13 || i == 14)
    {
        sym(dc, r, symbols[i], color);
        return;
    }
    if (i == 12)
    {
        textAt(dc, r, bold, title, color, DT_CENTER);
        return;
    }
    int start = r.left + px(6);
    sym(dc, (RECT){start, 0, start + px(27), r.bottom}, i == 15 && gallery ? 0xe8fd : symbols[i], color);
    r.left = start + px(31);
    textAt(dc, r, i == 15 ? bold : font, title, color, 0);
}
static LRESULT detailNotify(NMHDR *nm)
{
    NMLVCUSTOMDRAW *cd = (void *)nm;
    if (cd->nmcd.dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;
    if (cd->nmcd.dwDrawStage == CDDS_ITEMPREPAINT)
        return CDRF_NOTIFYSUBITEMDRAW | CDRF_NOTIFYPOSTPAINT;
    if (cd->nmcd.dwDrawStage == CDDS_ITEMPOSTPAINT) {
        if (thumbFlags & 1) thumbDetail(cd);
        tagsDetail(cd);
    }
    if (cd->nmcd.dwDrawStage == CDDS_ITEMPOSTPAINT && largest)
    {
        int i = (int)cd->nmcd.dwItemSpec;
        RECT rect;
        if (i >= 0 && i < visible && view[i]->bytes && (view[i]->attr & DIR) &&
            ListView_GetSubItemRect(list, i, 1, LVIR_BOUNDS, &rect))
        {
            int x = rect.left + px(10), right = rect.right - px(7), y = rect.bottom - px(5);
            box(cd->nmcd.hdc, (RECT){x, y, right, y + px(2)}, edge, 2);
            box(cd->nmcd.hdc,
                (RECT){x, y, x + max(2, (int)((double)(right - x) * view[i]->bytes / largest)), y + px(2)},
                teal, 2);
        }
    }
    if (cd->nmcd.dwDrawStage == (CDDS_ITEMPREPAINT | CDDS_SUBITEM))
    {
        int i = (int)cd->nmcd.dwItemSpec;
        if (i >= 0 && i < visible)
            cd->clrText = cd->iSubItem == 4                                            ? teal
                          : cd->iSubItem >= 2 || view[i]->attr & FILE_ATTRIBUTE_HIDDEN ? muted
                                                                                       : ink;
    }
    return CDRF_DODEFAULT;
}
extern LRESULT CALLBACK lx_win_hover(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
extern LRESULT CALLBACK lx_win_tabs(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
int lx_tab_caption(HWND h,int index,WCHAR *label,size_t capacity)
{
    TCITEMW item={.mask=TCIF_TEXT,.pszText=label,.cchTextMax=(int)capacity};
    return TabCtrl_GetItem(h,index,&item);
}
static void setupDesign(Bounds bar)
{
    pathBar = CreateWindowW(L"BUTTON", UI(128), WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, bar.x,bar.y,bar.w,bar.h, win, (HMENU)120,
                            GetModuleHandleW(NULL), NULL);
    SetWindowSubclass(tabs, lx_win_tabs, 1, 0);
    TabCtrl_SetItemSize(tabs, px(174), px(38));
    for (int i = 0; i < 18; i++)
        SetWindowSubclass(buttons[i], lx_win_hover, 1, 0);
    pathSync();
}
// Called before dispatching the first toolbar mouse move so the tooltip
// subclass receives that message, even if the pointer then stays still.
static void ensureTips(HWND target)
{
    static int ready;
    if (ready || GetParent(target) != win) return;
    int id = GetDlgCtrlID(target);
    if (id < 100 || id >= 118 || buttons[id-100] != target) return;
    HWND tips = CreateWindowExW(WS_EX_TOPMOST, TOOLTIPS_CLASS, NULL, WS_POPUP | TTS_ALWAYSTIP | TTS_NOPREFIX, 0, 0, 0,
                                0, win, NULL, NULL, NULL);
    if (!tips) return;
    ready = 1;
    for (int i = 0; i < 18; i++)
    {
        TOOLINFOW ti = {.cbSize = sizeof ti,
                        .uFlags = TTF_IDISHWND | TTF_SUBCLASS,
                        .hwnd = win,
                        .uId = (UINT_PTR)buttons[i],
                        .lpszText = (WCHAR *)(i == 0    ? UI(129)
                                              : i == 1  ? UI(130)
                                              : i == 15 ? UI(131)
                                                        : labels(i))};
        SendMessageW(tips, TTM_ADDTOOLW, 0, (LPARAM)&ti);
    }
}
