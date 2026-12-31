// Native collision plan for clipboard and shelf transfers.
#pragma once

typedef struct ConflictEntry
{
    const WCHAR *source, *leaf;
    WCHAR *alternate;
    UINT index;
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
    MSG msg;
    while (IsWindow(dlg) && !plan->choice)
    {
        BOOL got = GetMessageW(&msg, NULL, 0, 0);
        if (got <= 0)
        {
            if (!got)
                PostQuitMessage((int)msg.wParam);
            break;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE)
        {
            plan->choice = -1;
            break;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN)
        {
            int id = GetDlgCtrlID(GetFocus());
            if (id >= CF_KEEP && id <= CF_CANCEL)
                SendMessageW(dlg, WM_COMMAND, id, 0);
            continue;
        }
        if (!IsDialogMessageW(dlg, &msg))
        {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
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
static int conflictOrder(const void *p, const void *q)
{
    const ConflictEntry *a = *(ConflictEntry *const *)p, *b = *(ConflictEntry *const *)q;
    int c = conflictCompare(a->leaf, b->leaf);
    return c ? c : (a->index > b->index) - (a->index < b->index);
}
static int conflictAbsent(const WCHAR *path)
{
    return GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES && GetLastError() == ERROR_FILE_NOT_FOUND;
}

// The synchronous Blood planner borrows the batch and the target metadata.
// Keep filesystem probes, Win32 comparisons and ownership of strings here.
typedef struct {
    ConflictPlan *plan;
    ConflictEntry **sorted;
    WIN32_FILE_ATTRIBUTE_DATA existing;
    WCHAR target[N];
} ConflictContext;

extern U lx_cf_leaf(const WCHAR *, size_t, const WCHAR *, size_t, int);
extern int lx_cf_plan(ConflictContext *, UINT, int);

int lx_cf_original(ConflictContext *ctx, UINT index)
{
    if (FAILED(join(ctx->target, undoDestination(), ctx->sorted[index]->leaf)))
        return -1;
    if (GetFileAttributesExW(ctx->target, GetFileExInfoStandard, &ctx->existing))
        return 1;
    return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : -1;
}
int lx_cf_same_source(ConflictContext *ctx, UINT index)
{
    return !conflictCompare(ctx->sorted[index]->source, ctx->target);
}
int lx_cf_same_leaf(ConflictContext *ctx, UINT first, UINT index)
{
    return !conflictCompare(ctx->sorted[first]->leaf, ctx->sorted[index]->leaf);
}
int lx_cf_read(ConflictContext *ctx, UINT index, WCHAR *leaf, size_t capacity)
{
    ConflictEntry *e = ctx->sorted[index];
    if (FAILED(StringCchCopyW(leaf, capacity, e->leaf)))
        return -1;
    return !!(e->stamp.dwFileAttributes & DIR);
}
int lx_cf_compare(ConflictContext *ctx, UINT index, const WCHAR *name)
{
    return conflictCompare(ctx->sorted[index]->leaf, name);
}
int lx_cf_probe(ConflictContext *ctx, const WCHAR *name)
{
    WCHAR path[N];
    if (FAILED(join(path, undoDestination(), name)))
        return -1;
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES)
        return 1;
    return GetLastError() == ERROR_FILE_NOT_FOUND ? 0 : -1;
}
int lx_cf_used(ConflictContext *ctx, const WCHAR *name)
{
    for (UINT i = 0; i < ctx->plan->countConflicts; i++)
        if (!conflictCompare(ctx->plan->conflicts[i]->alternate, name))
            return 1;
    return 0;
}
int lx_cf_record(ConflictContext *ctx, UINT index, UINT other, const WCHAR *name)
{
    ConflictEntry *e = ctx->sorted[index];
    if (index == other)
        e->existing = ctx->existing;
    else
    {
        BY_HANDLE_FILE_INFORMATION stamp = ctx->sorted[other]->stamp;
        e->otherSource = ctx->sorted[other]->source;
        e->existing.dwFileAttributes = stamp.dwFileAttributes;
        e->existing.nFileSizeHigh = stamp.nFileSizeHigh;
        e->existing.nFileSizeLow = stamp.nFileSizeLow;
        e->existing.ftLastWriteTime = stamp.ftLastWriteTime;
    }
    if (!(e->alternate = _wcsdup(name)))
        return 0;
    ctx->plan->conflicts[ctx->plan->countConflicts++] = e;
    return 1;
}

static int conflictBuild(ConflictPlan *plan, WCHAR **paths, UINT countItems, int moving)
{
    const WCHAR *dest = undoDestination();
    if (!countItems || countItems > INT_MAX || !undoStamp(dest, &plan->destination))
        return 0;
    const size_t destLen = wcslen(dest);
    plan->countItems = countItems;
    plan->moving = moving;
    plan->entries = calloc(countItems, sizeof *plan->entries);
    plan->conflicts = calloc(countItems, sizeof *plan->conflicts);
    ConflictEntry **sorted = calloc(countItems, sizeof *sorted);
    ConflictContext ctx;
    int ok = 0;
    if (!sorted || !plan->entries || !plan->conflicts)
        goto end;
    for (UINT k = 0; k < countItems; k++)
    {
        ConflictEntry *entry = plan->entries + k;
        sorted[k] = entry;
        entry->index = k;
        entry->source = paths[k];
        if (!paths[k] || !undoStamp(paths[k], &entry->stamp))
            goto end;
        size_t len = wcslen(paths[k]);
        int prefix = (entry->stamp.dwFileAttributes & DIR) && len <= destLen &&
                     CompareStringOrdinal(paths[k], -1, dest, (int)len, TRUE) == CSTR_EQUAL;
        U offset = lx_cf_leaf(paths[k], len, dest, destLen, prefix);
        if (!offset || offset >= len)
            goto end;
        entry->leaf = paths[k] + offset;
    }
    qsort(sorted, countItems, sizeof *sorted, conflictOrder);
    ctx.plan = plan;
    ctx.sorted = sorted;
    ok = lx_cf_plan(&ctx, countItems, moving);
end:
    free(sorted);
    return ok;
}
static int conflictReady(const ConflictEntry *entry)
{
    UndoStep guard = {.kind = UN_COPY, .current = (WCHAR *)entry->source, .stamp = entry->stamp};
    WCHAR path[N];
    return undoUnchanged(&guard) && SUCCEEDED(join(path, undoDestination(), entry->alternate ? entry->alternate : entry->leaf)) &&
           conflictAbsent(path);
}
