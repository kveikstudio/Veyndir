// Native collision plan for clipboard and shelf transfers.
#pragma once

typedef struct ConflictEntry
{
    const WCHAR *source, *leaf;
    WCHAR *alternate;
    BY_HANDLE_FILE_INFORMATION stamp;
    WIN32_FILE_ATTRIBUTE_DATA existing;
    const WCHAR *otherSource;
} ConflictEntry;

typedef struct ConflictPlan
{
    ConflictEntry *entries, **conflicts;
    BY_HANDLE_FILE_INFORMATION destination;
    UINT countItems, countConflicts;
    int moving, choice;
    HWND dialog, table, source, other, details;
} ConflictPlan;

static HWND conflictOwner(void)
{
    HWND owner = win ? GetLastActivePopup(win) : NULL;
    return owner && IsWindow(owner) ? owner : win;
}

#ifdef VEYNDIR_CONFLICT_TEST
static int conflictTestChoice;
static int conflictChoose(ConflictPlan *plan)
{
    return conflictTestChoice;
}
#else
static int conflictChoose(ConflictPlan *plan);
#endif

#ifndef VEYNDIR_CONFLICT_TEST
enum
{
    CF_KEEP = 610,
    CF_SKIP,
    CF_CANCEL,
    CF_GRID
};
static void conflictFormat(WCHAR *out, DWORD attr, DWORD hi, DWORD lo, FILETIME ft)
{
    FILETIME local;
    SYSTEMTIME when;
    WCHAR size[48];
    if (attr & DIR)
        cp(size, UI(19));
    else
        pretty(((U)hi << 32) | lo, size);
    if (FileTimeToLocalFileTime(&ft, &local) && FileTimeToSystemTime(&local, &when))
        StringCchPrintfW(out, 96, L"%s  ·  %02u.%02u.%04u %02u:%02u", size, when.wDay, when.wMonth, when.wYear,
                         when.wHour, when.wMinute);
    else
        StringCchCopyW(out, 96, size);
}
static void conflictSelected(ConflictPlan *plan)
{
    int i = ListView_GetNextItem(plan->table, -1, LVNI_SELECTED);
    if (i < 0 || (UINT)i >= plan->countConflicts)
        return;
    ConflictEntry *e = plan->conflicts[i];
    SetWindowTextW(plan->source, e->source);
    WCHAR path[N];
    if (e->otherSource)
        SetWindowTextW(plan->other, e->otherSource);
    else if (SUCCEEDED(join(path, undoDestination(), e->leaf)))
        SetWindowTextW(plan->other, path);
    SetWindowTextW(plan->details, e->otherSource ? UI(383) : UI(384));
}
static LRESULT CALLBACK conflictProc(HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
    ConflictPlan *p = (ConflictPlan *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (msg == WM_NCCREATE)
    {
        p = (ConflictPlan *)((CREATESTRUCTW *)lp)->lpCreateParams;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)p);
    }
    if (!p)
        return DefWindowProcW(h, msg, wp, lp);
    switch (msg)
    {
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)wp, ink);
        SetBkColor((HDC)wp, surface);
        return (LRESULT)white;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d = (void *)lp;
        RECT r = d->rcItem;
        WCHAR label[56];
        GetWindowTextW(d->hwndItem, label, 56);
        int pressed = (d->itemState & ODS_SELECTED) != 0;
        int primary = d->CtlID == CF_KEEP;
        COLORREF bg = primary ? (pressed ? teal : teal)
                              : (pressed ? highlight : panelColor);
        HDC dc = d->hDC;
        int saved = SaveDC(dc);
        FillRect(dc, &r, white);
        SelectObject(dc, GetStockObject(NULL_PEN));
        SelectObject(dc, GetStockObject(DC_BRUSH));
        SetDCBrushColor(dc, bg);
        RoundRect(dc, 0, 0, r.right, r.bottom, px(12), px(12));
        SelectObject(dc, bold);
        SetTextColor(dc, primary ? surface : ink);
        SetBkMode(dc, TRANSPARENT);
        DrawTextW(dc, label, -1, &r, DT_SINGLELINE | DT_CENTER | DT_VCENTER | DT_NOPREFIX);
        if (d->itemState & ODS_FOCUS)
        {
            InflateRect(&r, -3, -3);
            DrawFocusRect(dc, &r);
        }
        RestoreDC(dc, saved);
        return TRUE;
    }
    case WM_NOTIFY: {
        NMHDR *nm = (void *)lp;
        if (nm->hwndFrom != p->table)
            break;
        if (nm->code == LVN_ITEMCHANGED)
        {
            conflictSelected(p);
            return 0;
        }
        if (nm->code == LVN_GETDISPINFOW)
        {
            LVITEMW *item = &((NMLVDISPINFOW *)lp)->item;
            if ((item->mask & LVIF_TEXT) && (UINT)item->iItem < p->countConflicts)
            {
                ConflictEntry *e = p->conflicts[item->iItem];
                WCHAR value[96] = L"";
                if (item->iSubItem == 1)
                    conflictFormat(value, e->stamp.dwFileAttributes, e->stamp.nFileSizeHigh, e->stamp.nFileSizeLow,
                                   e->stamp.ftLastWriteTime);
                if (item->iSubItem == 2)
                    conflictFormat(value, e->existing.dwFileAttributes, e->existing.nFileSizeHigh,
                                   e->existing.nFileSizeLow, e->existing.ftLastWriteTime);
                StringCchCopyW(item->pszText, item->cchTextMax,
                               item->iSubItem == 0   ? e->leaf
                               : item->iSubItem == 3 ? e->alternate
                                                     : value);
            }
            return 0;
        }
        break;
    }
    case WM_COMMAND:
        if (LOWORD(wp) == CF_KEEP || LOWORD(wp) == CF_SKIP || LOWORD(wp) == CF_CANCEL || LOWORD(wp) == IDCANCEL)
        {
            p->choice = LOWORD(wp) == CF_KEEP ? 1 : LOWORD(wp) == CF_SKIP ? 2 : -1;
            return 0;
        }
        break;
    case WM_CLOSE:
        p->choice = -1;
        return 0;
    }
    return DefWindowProcW(h, msg, wp, lp);
}

static HWND conflictControl(HWND dlg, const WCHAR *cls, const WCHAR *text, int id, DWORD style, int x, int y, int w,
                            int h, HFONT face)
{
    HWND c = CreateWindowExW(0, cls, text, style | WS_CHILD | WS_VISIBLE, x, y, w, h, dlg, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)face, TRUE);
    return c;
}
static HWND conflictCreate(ConflictPlan *p, HWND owner)
{
    WNDCLASSW cls = {.lpfnWndProc = conflictProc,
                     .hInstance = GetModuleHandleW(NULL),
                     .hCursor = LoadCursorW(NULL, IDC_ARROW),
                     .hbrBackground = white,
                     .lpszClassName = L"VeyndirConflicts"};
    RegisterClassW(&cls);
    RECT bounds;
    GetWindowRect(owner, &bounds);
    MONITORINFO mi = {.cbSize = sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST), &mi);
    RECT work = mi.rcWork;
    int width = min(px(922), work.right - work.left), height = min(px(484), work.bottom - work.top);
    int x = max(work.left, min(work.right - width, (bounds.left + bounds.right - width) / 2));
    int y = max(work.top, min(work.bottom - height, (bounds.top + bounds.bottom - height) / 2));
    HWND h = CreateWindowExW(WS_EX_CONTROLPARENT, cls.lpszClassName, UI(386),
                             WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, x, y, width, height, owner, NULL,
                             cls.hInstance, p);
    if (!h)
        return NULL;
    p->dialog = h;
    RECT rc;
    GetClientRect(h, &rc);
    int left = px(20), right = rc.right - left, w = right - left, b = rc.bottom;
    WCHAR head[150];
    fmt(head, UI(387), p->moving ? UI(149) : UI(148), p->countConflicts,
        p->countConflicts == 1 ? UI(388) : UI(389), p->countItems,
        p->countItems == 1 ? UI(390) : UI(391));
    conflictControl(h, L"STATIC", head, 0, SS_NOPREFIX, left, px(17), w, px(22), bold);
    conflictControl(h, L"STATIC", UI(200), 0, SS_NOPREFIX, left, px(46), px(98), px(22), bold);
    conflictControl(h, L"STATIC", undoDestination(), 0, SS_NOPREFIX | SS_PATHELLIPSIS, left + px(108), px(46), w - px(108), px(22),
                    font);
    p->table =
        conflictControl(h, WC_LISTVIEWW, L"", CF_GRID,
                        WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_OWNERDATA | LVS_SHOWSELALWAYS | LVS_NOSORTHEADER,
                        left, px(78), w, max(px(50), b - px(244)), font);
    if (!p->table)
    {
        DestroyWindow(h);
        return NULL;
    }
    ListView_SetExtendedListViewStyle(p->table, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_INFOTIP);
    themeWindow(h);
    WCHAR *columns[] = {UI(205), UI(392), UI(393), UI(394)};
    int a = max(px(150), (w - px(479)) / 2);
    int widths[] = {a, px(225), px(225), a};
    for (int col = 0; col < 4; col++)
    {
        LVCOLUMNW column = {.mask = LVCF_WIDTH | LVCF_TEXT, .pszText = columns[col], .cx = widths[col]};
        ListView_InsertColumn(p->table, col, &column);
    }
    conflictControl(h, L"STATIC", UI(392), 0, SS_NOPREFIX, left, b - px(151), px(105), px(22), bold);
    p->details = conflictControl(h, L"STATIC", UI(384), 0, SS_NOPREFIX, left, b - px(124), px(105), px(22), bold);
    p->source = conflictControl(h, L"EDIT", L"", 0, WS_TABSTOP | ES_AUTOHSCROLL | ES_READONLY, left + px(108),
                                b - px(151), w - px(108), px(22), font);
    p->other = conflictControl(h, L"EDIT", L"", 0, WS_TABSTOP | ES_AUTOHSCROLL | ES_READONLY, left + px(108),
                               b - px(124), w - px(108), px(22), font);
    conflictControl(h, L"STATIC", UI(395), 0,
                    SS_NOPREFIX, left, b - px(86), w, px(22), font);
    conflictControl(h, L"BUTTON", UI(396), CF_CANCEL, WS_TABSTOP | BS_OWNERDRAW, left, b - px(52), px(120), px(34),
                    bold);
    conflictControl(h, L"BUTTON", UI(397), CF_SKIP, WS_TABSTOP | BS_OWNERDRAW, right - px(351),
                    b - px(52), px(184), px(34), bold);
    conflictControl(h, L"BUTTON", UI(398), CF_KEEP, WS_TABSTOP | BS_OWNERDRAW, right - px(157), b - px(52),
                    px(157), px(34), bold);
    ListView_SetItemCount(p->table, p->countConflicts);
    ListView_SetItemState(p->table, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    conflictSelected(p);
    return h;
}
static int conflictChoose(ConflictPlan *plan)
{
    HWND owner = conflictOwner(), dlg = conflictCreate(plan, owner);
    if (!dlg)
        return -1;
    int enable = IsWindowEnabled(owner);
    if (enable)
        EnableWindow(owner, FALSE);
    ShowWindow(dlg, SW_SHOW);
    SetFocus(plan->table);
    lx_dialog(D_CONFLICT,dlg,NULL,&plan->choice);
    if (enable)
        EnableWindow(owner, TRUE);
    if (IsWindow(dlg))
        DestroyWindow(dlg);
    if (owner)
        SetActiveWindow(owner);
    return plan->choice ? plan->choice : -1;
}
#endif
static void conflictFree(ConflictPlan *plan)
{
    if (plan->entries)
        for (UINT i = 0; i < plan->countItems; i++)
            free(plan->entries[i].alternate);
    free(plan->entries);
    free(plan->conflicts);
    *plan = (ConflictPlan){0};
}
static int conflictCompare(const WCHAR *a, const WCHAR *b)
{
    return CompareStringOrdinal(a, -1, b, -1, TRUE) - CSTR_EQUAL;
}
static int conflictAbsent(const WCHAR *path)
{
    return GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND;
}

// The dialog owns the strings. Blood borrows this array, selects every
// target and fills the metadata displayed by the native controls.
_Static_assert(sizeof(ConflictEntry) == 120 && offsetof(ConflictEntry,stamp) == 24 &&
               offsetof(ConflictEntry,existing) == 76 && offsetof(ConflictEntry,otherSource) == 112 &&
               sizeof(WIN32_FILE_ATTRIBUTE_DATA) == 36, "Blood conflict record layout");
extern int lx_cf_plan(ConflictPlan *,WCHAR **,size_t,const WCHAR *,size_t,
                      ConflictEntry *,size_t,UINT *,size_t,int);

int lx_cf_copy(const WCHAR *source,WCHAR *out,size_t cap)
{
    return SUCCEEDED(StringCchCopyW(out,cap,source));
}
int lx_cf_used(ConflictPlan *plan,const WCHAR *name)
{
    for (UINT i = 0; i < plan->countConflicts; i++)
        if (!conflictCompare(plan->conflicts[i]->alternate,name))
            return 1;
    return 0;
}
int lx_cf_record(ConflictPlan *plan,UINT index,const WCHAR *name)
{
    ConflictEntry *e = &plan->entries[index];
    if (!(e->alternate = _wcsdup(name)))
        return 0;
    plan->conflicts[plan->countConflicts++] = e;
    return 1;
}

static int conflictBuild(ConflictPlan *plan, WCHAR **paths, UINT countItems, int moving)
{
    const WCHAR *dest = undoDestination();
    if (!countItems || countItems > INT_MAX || !undoStamp(dest, &plan->destination))
        return 0;
    plan->countItems = countItems;
    plan->moving = moving;
    plan->entries = calloc(countItems, sizeof *plan->entries);
    plan->conflicts = calloc(countItems, sizeof *plan->conflicts);
    UINT *order = calloc(countItems, sizeof *order);
    int ok = order && plan->entries && plan->conflicts &&
             lx_cf_plan(plan,paths,countItems,dest,wcslen(dest),plan->entries,countItems,order,countItems,moving);
    free(order);
    return ok;
}
static int conflictReady(const ConflictEntry *entry)
{
    UndoStep guard = {.kind = UN_COPY, .current = (WCHAR *)entry->source, .stamp = entry->stamp};
    WCHAR path[N];
    return undoUnchanged(&guard) && SUCCEEDED(join(path, undoDestination(), entry->alternate ? entry->alternate : entry->leaf)) &&
           conflictAbsent(path);
}
