// Native controls, custom paint. Locations and styles stay at system DPI.
static HFONT glyph, brand, mini;
static const WCHAR *labels(int i) {
    const WCHAR *names[] = {
    L"+",        L"×",          UI(106),      UI(107),   UI(108), UI(109), UI(110),
    UI(45), UI(111), UI(112),    UI(113),   UI(114), UI(115),   UI(116),
    UI(117),    UI(118),    UI(119), UI(120)};
    return names[i];
}
static const int commands[] = {20, 21, 1, 2, 3, 4, 30, 51, 52, 53, 55, 58, 47, 46, 48, 50, 70, 72};
static const WCHAR symbols[] = {0xe710, 0xe711, 0xe72b, 0xe72a, 0xe74a, 0xe72c, 0xe8f4, 0xe7b3, 0xe7a7,
                                0xe756, 0xf012, 0xe712, 0xe721, 0xe718, 0xe897, 0xe80a, 0xe721, 0xe8c8};
static void initDesign(void)
{
    glyph =
        CreateFontW(-px(16), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe Fluent Icons");
    brand = CreateFontW(-px(22), 0, 0, 0, 650, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    mini = CreateFontW(-px(12), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
}
static void box(HDC dc, RECT r, COLORREF color, int corner)
{
    int state = SaveDC(dc);
    SelectObject(dc, GetStockObject(NULL_PEN));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCBrushColor(dc, color);
    RoundRect(dc, r.left, r.top, r.right + 1, r.bottom + 1, px(corner), px(corner));
    RestoreDC(dc, state);
}
static void textAt(HDC dc, RECT r, HFONT face, const WCHAR *s, COLORREF c, UINT align)
{
    int state = SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, c);
    SelectObject(dc, face);
    DrawTextW(dc, s, -1, &r, DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS | align);
    RestoreDC(dc, state);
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
static void measureFrame(FrameLayout *frame)
{
    RECT r;
    GetClientRect(win, &r);
    int w = r.right, h = r.bottom, s = px(198), x = s + px(14);
    frame->tabs = (Bounds){x, px(6), w - x - px(90), px(40)};
    frame->buttons[0] = (Bounds){w - px(84), px(7), px(35), px(33)};
    frame->buttons[1] = (Bounds){w - px(46), px(7), px(35), px(33)};
    for (int i = 2; i < 6; i++)
        frame->buttons[i] = (Bounds){x + (i - 2) * px(37), px(58), px(34), px(34)};
    int aw = max(px(80), w - s - px(514));
    frame->addr = (Bounds){s + px(177), px(65), aw, px(22)};
    frame->pathBar = (Bounds){s + px(177), px(59), aw, px(32)};
    frame->filter = (Bounds){w - px(282), px(65), px(135), px(22)};
    frame->buttons[12] = (Bounds){w - px(129), px(57), px(112), px(36)};
    frame->buttons[13] = (Bounds){s - px(44), px(49), px(32), px(32)};
    frame->buttons[16] = (Bounds){px(10), px(8), s - px(20), px(36)};
    frame->buttons[17] = (Bounds){px(10), h - px(53), s - px(20), px(42)};
    frame->buttons[14] = (Bounds){w - px(48), h - px(35), px(32), px(30)};
    int widths[] = {151, 119, 111, 108, 76, 45};
    for (int i = 6; i < 12; i++)
    {
        frame->buttons[i] = (Bounds){x, px(101), px(widths[i - 6]), px(33)};
        x += px(widths[i - 6] + 3);
    }
    frame->buttons[15] = (Bounds){w - px(127), px(101), px(110), px(33)};
    frame->side = (Bounds){0, px(83), s, h - px(143)};
    frame->list = (Bounds){s + px(16), px(149), w - s - px(32), h - px(192)};
    frame->status = (Bounds){s + px(14), h - px(29), w - s - px(vDialog?254:70), px(23)};
    frame->vPick = (Bounds){w-px(233),h-px(36),px(176),px(32)};
    frame->width = w;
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
static LRESULT CALLBACK hoverProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data)
{
    if (m == WM_MOUSEMOVE)
    {
        TRACKMOUSEEVENT t = {sizeof t, TME_LEAVE, h, 0};
        TrackMouseEvent(&t);
        InvalidateRect(h, NULL, FALSE);
    }
    if (m == WM_MOUSELEAVE)
        InvalidateRect(h, NULL, FALSE);
    return DefSubclassProc(h, m, w, l);
}
static LRESULT CALLBACK tabsProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data)
{
    if (m == WM_ERASEBKGND)
        return 1;
    if (m != WM_PAINT && m != WM_PRINTCLIENT)
        return DefSubclassProc(h, m, w, l);
    PAINTSTRUCT ps;
    HDC dc = m == WM_PAINT ? BeginPaint(h, &ps) : (HDC)w;
    RECT r;
    GetClientRect(h, &r);
    FillRect(dc, &r, pale);
    int active = TabCtrl_GetCurSel(h);
    for (int i = 0; i < TabCtrl_GetItemCount(h); i++)
    {
        RECT b;
        TabCtrl_GetItemRect(h, i, &b);
        if (b.right < 0 || b.left >= r.right)
            continue;
        WCHAR label[300];
        TCITEMW item = {.mask = TCIF_TEXT, .pszText = label, .cchTextMax = 300};
        if (!TabCtrl_GetItem(h, i, &item))
            continue;
        b.top = px(1);
        b.bottom = r.bottom + px(6);
        b.right -= px(4);
        if (i == active)
            box(dc, b, surface, 15);
        b.bottom = r.bottom;
        sym(dc, (RECT){b.left + px(8), 0, b.left + px(39), b.bottom}, 0xe8b7, i == active ? teal : muted);
        b.left += px(43);
        b.right -= px(10);
        textAt(dc, b, i == active ? bold : font, label, i == active ? ink : muted, 0);
    }
    if (m == WM_PAINT)
        EndPaint(h, &ps);
    return 0;
}
static void setupDesign(Bounds bar)
{
    pathBar = CreateWindowW(L"BUTTON", UI(128), WS_CHILD | WS_VISIBLE | BS_OWNERDRAW, bar.x,bar.y,bar.w,bar.h, win, (HMENU)120,
                            GetModuleHandleW(NULL), NULL);
    SetWindowSubclass(tabs, tabsProc, 1, 0);
    TabCtrl_SetItemSize(tabs, px(174), px(38));
    for (int i = 0; i < 18; i++)
        SetWindowSubclass(buttons[i], hoverProc, 1, 0);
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
