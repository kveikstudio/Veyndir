// Temporary cross-folder selection. Keep the identity, not a handle or a
// clipboard object. A replacement at the same path must not be moved by mistake.
#pragma once
typedef struct
{
    WCHAR *path;
    BY_HANDLE_FILE_INFORMATION stamp;
} ShelfItem;
static ShelfItem *shelfItems;
static int shelfCount, shelfCapacity;
static HWND shelfWindow, shelfList, shelfPath;
static int shelfRunning, shelfNeedsRefresh;
static void shelfRefresh(void);
static BY_HANDLE_FILE_INFORMATION shelfDestination;
static int shelfHasDestination;

static void shelfChanged(void)
{
    for (size_t i = 0; i < ARRAYSIZE(buttons); i++)
        if (buttons[i])
            InvalidateRect(buttons[i], NULL, TRUE);
}
static void shelfClear(void)
{
    for (int i = 0; i < shelfCount; i++)
        free(shelfItems[i].path);
    free(shelfItems);
    shelfItems = NULL;
    shelfCount = shelfCapacity = 0;
    shelfChanged();
}
static int shelfSame(const WCHAR *a, const WCHAR *b)
{
    return CompareStringOrdinal(a, -1, b, -1, TRUE) == CSTR_EQUAL;
}
static int shelfContains(const WCHAR *parent, const WCHAR *child)
{
    size_t n = wcslen(parent);
    return wcslen(child) > n && child[n] == L'\\' &&
           CompareStringOrdinal(parent, (int)n, child, (int)n, TRUE) == CSTR_EQUAL;
}
static int shelfStage(const WCHAR *path)
{
    for (int i = 0; i < shelfCount; i++)
        if (shelfSame(shelfItems[i].path, path))
            return 0;
    ShelfItem entry = {0};
    if (!undoStamp(path, &entry.stamp) || !(entry.path = _wcsdup(path)))
        return -1;
    if (shelfCount == shelfCapacity)
    {
        int size = shelfCapacity ? shelfCapacity * 2 : 16;
        ShelfItem *next = realloc(shelfItems, (size_t)size * sizeof *next);
        if (!next)
        {
            free(entry.path);
            return -1;
        }
        shelfItems = next;
        shelfCapacity = size;
    }
    shelfItems[shelfCount++] = entry;
    return 1;
}
static void shelfAdd(void)
{
    if (busy || shelfWindow)
        return;
    int added = 0, skipped = 0, duplicate = 0;
    WCHAR path[N], message[300];
    for (int i = selected(); i >= 0 && i < visible; i = ListView_GetNextItem(list, i, LVNI_SELECTED))
    {
        int outcome = SUCCEEDED(join(path, cwd, view[i]->name)) ? shelfStage(path) : -1;
        added += outcome == 1;
        skipped += outcome == -1;
        duplicate += outcome == 0;
    }
    if (added + skipped + duplicate)
        fmt(message, UI(180), added, shelfCount,
            duplicate ? UI(181) : L"",
            skipped ? UI(182) : L"");
    else
        cp(message, UI(183));
    KillTimer(win, 2);
    SetWindowTextW(status, message);
    shelfChanged();
}

static const WCHAR *shelfCheck(int moving, int *bad)
{
    for (int i = 0; i < shelfCount; i++)
    {
        *bad = i;
        ShelfItem *item = &shelfItems[i];
        UndoStep check = {.kind = UN_MOVE, .current = item->path, .stamp = item->stamp};
        if (!undoUnchanged(&check))
            return UI(184);
        const WCHAR *slash = wcsrchr(item->path, L'\\');
        if (moving && slash)
        {
            int n = (int)(slash - item->path);
            if (n == 2 && item->path[1] == L':')
                n++;
            if (CompareStringOrdinal(item->path, n, cwd, -1, TRUE) == CSTR_EQUAL)
                return UI(185);
        }
        if (!(item->stamp.dwFileAttributes & DIR))
            continue;
        if (shelfSame(item->path, cwd) || shelfContains(item->path, cwd))
            return UI(186);
        for (int j = 0; j < shelfCount; j++)
            if (i != j && shelfContains(item->path, shelfItems[j].path))
            {
                *bad = j;
                return UI(187);
            }
    }
    return NULL;
}

// Remove only the exact entries the shell confirmed as transferred. Even an
// aborted operation may have already finished some files. Retain the stamps
// and stable order of every pending reference, including skipped conflicts.
static int shelfKeepPending(const BYTE *completed)
{
    int kept = 0, transferred = 0;
    for (int i = 0; i < shelfCount; i++)
    {
        if (completed[i])
        {
            free(shelfItems[i].path);
            transferred++;
        }
        else
            shelfItems[kept++] = shelfItems[i];
    }
    shelfCount = kept;
    if (!kept)
        shelfClear();
    return transferred;
}

static int shelfDestinationValid(void)
{
    UndoStep check = {.kind = UN_MOVE, .current = cwd, .stamp = shelfDestination};
    return shelfHasDestination && (shelfDestination.dwFileAttributes & DIR) && undoUnchanged(&check);
}
static void shelfTransfer(int moving)
{
    if (!shelfCount || shelfRunning)
        return;
    int bad = 0;
    const WCHAR *why = shelfCheck(moving, &bad);
    if (why)
    {
        ListView_SetItemState(shelfList, -1, 0, LVIS_SELECTED);
        ListView_SetItemState(shelfList, bad, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
        ListView_EnsureVisible(shelfList, bad, FALSE);
        MessageBoxW(shelfWindow, why, UI(188), MB_ICONWARNING);
        return;
    }
    if (moving)
    {
        WCHAR prompt[N + 256];
        fmt(prompt,
            UI(189),
            shelfCount, cwd);
        if (MessageBoxW(shelfWindow, prompt, UI(190), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) !=
            IDYES)
            return;
        if (shelfCheck(1, &bad))
        {
            MessageBoxW(shelfWindow, UI(191), UI(120),
                        MB_ICONWARNING);
            return;
        }
    }
    if (!shelfDestinationValid())
    {
        MessageBoxW(shelfWindow,
                    UI(192),
                    UI(193), MB_ICONWARNING);
        return;
    }
    WCHAR **paths = calloc(shelfCount, sizeof *paths);
    BYTE *completed = calloc(shelfCount, sizeof *completed);
    if (!paths || !completed)
    {
        free(paths);
        free(completed);
        MessageBoxW(shelfWindow, UI(194), UI(120), MB_ICONWARNING);
        return;
    }
    for (int i = 0; i < shelfCount; i++)
        paths[i] = shelfItems[i].path;
    shelfRunning = 1;
    int result = undoBatchDetailed(moving ? UN_MOVE : UN_COPY, paths, (UINT)shelfCount, 1, completed);
    shelfRunning = 0;
    free(paths);
    int transferred = shelfKeepPending(completed);
    free(completed);
    if (result < 0 && !transferred)
        return;
    shelfNeedsRefresh = 1;
    if (transferred)
        shelfRefresh();
    if (shelfCount || undoMissingCount)
    {
        WCHAR msg[640], note[192] = L"";
        if (undoMissingCount)
            fmt(note, UI(195), undoMissingCount);
        fmt(msg, UI(196), transferred, shelfCount,
            shelfCount
                ? UI(197)
                : L"",
            note);
        MessageBoxW(shelfWindow, msg, UI(120), !result || undoMissingCount ? MB_ICONWARNING : MB_ICONINFORMATION);
    }
    if (!shelfCount)
        DestroyWindow(shelfWindow);
}

enum
{
    SHELF_REMOVE = 401,
    SHELF_CLEAR,
    SHELF_COPY,
    SHELF_MOVE,
    SHELF_DONE
};
static void shelfUpdate(void)
{
    if (!shelfList || !shelfWindow)
        return;
    int chosen = ListView_GetNextItem(shelfList, -1, LVNI_SELECTED);
    SetWindowTextW(shelfPath, chosen >= 0 && chosen < shelfCount ? shelfItems[chosen].path : cwd);
    EnableWindow(GetDlgItem(shelfWindow, SHELF_REMOVE), chosen >= 0);
    for (int i = SHELF_CLEAR; i <= SHELF_MOVE; i++)
        EnableWindow(GetDlgItem(shelfWindow, i), shelfCount > 0);
}
static void shelfRefresh(void)
{
    ListView_SetItemState(shelfList, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemCount(shelfList, shelfCount);
    InvalidateRect(shelfList, NULL, TRUE);
    InvalidateRect(shelfWindow, NULL, TRUE);
    shelfUpdate();
    shelfChanged();
}
static void shelfRemove(void)
{
    int kept = 0;
    for (int i = 0; i < shelfCount; i++)
        if (ListView_GetItemState(shelfList, i, LVIS_SELECTED))
            free(shelfItems[i].path);
        else
            shelfItems[kept++] = shelfItems[i];
    shelfCount = kept;
    shelfRefresh();
}
static void shelfPaint(HWND h, HDC dc)
{
    RECT r;
    GetClientRect(h, &r);
    FillRect(dc, &r, white);
    WCHAR heading[100];
    fmt(heading, UI(198), shelfCount);
    textAt(dc, (RECT){px(22), px(12), r.right - px(20), px(46)}, brand, heading, ink, 0);
    textAt(dc, (RECT){px(22), px(46), r.right - px(20), px(70)}, font,
           UI(199), muted, 0);
    box(dc, (RECT){px(22), px(78), r.right - px(22), px(116)}, panelColor, 12);
    textAt(dc, (RECT){px(35), px(78), px(85), px(116)}, bold, UI(200), teal, 0);
    textAt(dc, (RECT){px(84), px(78), r.right - px(39), px(116)}, font, cwd, ink, DT_PATH_ELLIPSIS);
    textAt(dc, (RECT){px(22), r.bottom - px(113), r.right - px(22), r.bottom - px(90)}, mini,
           UI(201), muted, 0);
}
static LRESULT CALLBACK shelfProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m)
    {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        shelfPaint(h, dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_PRINTCLIENT:
        shelfPaint(h, (HDC)w);
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkColor((HDC)w, surface);
        SetTextColor((HDC)w, ink);
        return (LRESULT)white;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d = (DRAWITEMSTRUCT *)l;
        RECT r = d->rcItem;
        WCHAR label[72];
        GetWindowTextW(d->hwndItem, label, ARRAYSIZE(label));
        int dark = d->CtlID == SHELF_COPY && !(d->itemState & ODS_DISABLED);
        FillRect(d->hDC, &r, white);
        box(d->hDC, r, dark ? teal : (d->itemState & ODS_SELECTED) ? highlight : panelColor, 12);
        textAt(d->hDC, r, bold, label,
               dark                            ? surface
               : (d->itemState & ODS_DISABLED) ? muted
                                               : ink,
               DT_CENTER);
        if (d->itemState & ODS_FOCUS)
            DrawFocusRect(d->hDC, &r);
        return TRUE;
    }
    case WM_NOTIFY: {
        NMHDR *nm = (void *)l;
        if (nm->hwndFrom != shelfList)
            break;
        if (nm->code == LVN_GETDISPINFOW)
        {
            LVITEMW *item = &((NMLVDISPINFOW *)l)->item;
            if ((item->mask & LVIF_TEXT) && item->iItem >= 0 && item->iItem < shelfCount)
            {
                ShelfItem *e = &shelfItems[item->iItem];
                const WCHAR *name = wcsrchr(e->path, L'\\');
                const WCHAR *value = item->iSubItem == 0   ? (name ? name + 1 : e->path)
                                     : item->iSubItem == 1 ? (e->stamp.dwFileAttributes & DIR ? UI(19) : UI(177))
                                                           : e->path;
                StringCchCopyW(item->pszText, item->cchTextMax, value);
            }
            return 0;
        }
        if (nm->code == LVN_ITEMCHANGED || nm->code == LVN_ODSTATECHANGED)
            shelfUpdate();
        return 0;
    }
    case WM_COMMAND:
        if (shelfRunning)
            return 0;
        switch (LOWORD(w))
        {
        case SHELF_REMOVE:
            shelfRemove();
            return 0;
        case SHELF_CLEAR:
            shelfClear();
            shelfRefresh();
            return 0;
        case SHELF_COPY:
        case SHELF_MOVE:
            shelfTransfer(LOWORD(w) == SHELF_MOVE);
            return 0;
        case IDCANCEL:
        case SHELF_DONE:
            DestroyWindow(h);
            return 0;
        }
        break;
    case WM_CLOSE:
        if (!shelfRunning)
            DestroyWindow(h);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static HWND shelfControl(const WCHAR *type, const WCHAR *label, DWORD style, int id, int x, int y, int width,
                         int height)
{
    HWND h = CreateWindowExW(0, type, label, WS_CHILD | WS_VISIBLE | WS_TABSTOP | style, x, y, width, height,
                             shelfWindow, (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
    SendMessageW(h, WM_SETFONT, (WPARAM)font, TRUE);
    return h;
}
static void shelfOpen(void)
{
    if (busy || shelfWindow)
        return;
    WNDCLASSW cls = {.lpfnWndProc = shelfProc,
                     .hInstance = GetModuleHandleW(NULL),
                     .hCursor = LoadCursorW(NULL, IDC_ARROW),
                     .hbrBackground = white,
                     .lpszClassName = L"VeyndirShelf"};
    RegisterClassW(&cls);
    RECT owner;
    GetWindowRect(win, &owner);
    MONITORINFO mi = {.cbSize = sizeof mi};
    GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &mi);
    RECT work = mi.rcWork;
    int width = min(px(862), work.right - work.left), height = min(px(575), work.bottom - work.top);
    int x = max(work.left, min(work.right - width, (owner.left + owner.right - width) / 2));
    int y = max(work.top, min(work.bottom - height, (owner.top + owner.bottom - height) / 2));
    shelfWindow = CreateWindowExW(WS_EX_CONTROLPARENT, cls.lpszClassName, UI(203),
                                  WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_CLIPCHILDREN, x, y, width, height, win, NULL,
                                  cls.hInstance, NULL);
    if (!shelfWindow)
        return;
    shelfHasDestination = undoStamp(cwd, &shelfDestination);
    RECT rc;
    GetClientRect(shelfWindow, &rc);
    int right = rc.right - px(22), bottom = rc.bottom;
    shelfList = shelfControl(WC_LISTVIEWW, L"", LVS_REPORT | LVS_OWNERDATA | LVS_SHOWSELALWAYS, 390, px(22), px(129),
                             right - px(22), bottom - px(247));
    ListView_SetExtendedListViewStyle(shelfList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_INFOTIP);
    themeWindow(shelfWindow);
    WCHAR *names[] = {UI(205), UI(206), UI(207)};
    int widths[] = {px(202), px(84), max(px(180), right - px(332))};
    for (int i = 0; i < 3; i++)
    {
        LVCOLUMNW c = {.mask = LVCF_TEXT | LVCF_WIDTH, .cx = widths[i], .pszText = names[i]};
        ListView_InsertColumn(shelfList, i, &c);
    }
    shelfPath =
        shelfControl(L"EDIT", L"", ES_AUTOHSCROLL | ES_READONLY, 391, px(22), bottom - px(88), right - px(22), px(22));
    int b = bottom - px(51);
    shelfControl(L"BUTTON", UI(208), BS_OWNERDRAW, SHELF_REMOVE, px(22), b, px(96), px(34));
    shelfControl(L"BUTTON", UI(209), BS_OWNERDRAW, SHELF_CLEAR, px(126), b, px(76), px(34));
    shelfControl(L"BUTTON", UI(210), BS_OWNERDRAW, SHELF_DONE, right - px(435), b, px(97), px(34));
    shelfControl(L"BUTTON", UI(211), BS_OWNERDRAW, SHELF_MOVE, right - px(329), b, px(166), px(34));
    shelfControl(L"BUTTON", UI(212), BS_OWNERDRAW, SHELF_COPY, right - px(155), b, px(155), px(34));
    shelfRefresh();
    busy = 1;
    EnableWindow(win, FALSE);
    if (IsWindowVisible(win))
        ShowWindow(shelfWindow, SW_SHOW);
    SetFocus(shelfList);
    MSG m;
    while (IsWindow(shelfWindow))
    {
        BOOL got = GetMessageW(&m, NULL, 0, 0);
        if (got <= 0)
        {
            if (!got)
                PostQuitMessage((int)m.wParam);
            break;
        }
        if (m.message == WM_KEYDOWN)
        {
            if (m.wParam == VK_ESCAPE)
            {
                DestroyWindow(shelfWindow);
                continue;
            }
            if (m.hwnd == shelfList && m.wParam == VK_DELETE)
            {
                shelfRemove();
                continue;
            }
            if (m.hwnd == shelfList && m.wParam == 'A' && GetKeyState(VK_CONTROL) < 0)
            {
                ListView_SetItemState(shelfList, -1, LVIS_SELECTED, LVIS_SELECTED);
                continue;
            }
        }
        if (!IsDialogMessageW(shelfWindow, &m))
        {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (IsWindow(shelfWindow))
        DestroyWindow(shelfWindow);
    shelfList = shelfWindow = shelfPath = NULL;
    busy = 0;
    EnableWindow(win, TRUE);
    SetActiveWindow(win);
    SetFocus(list);
    if (shelfNeedsRefresh)
    {
        shelfNeedsRefresh = 0;
        post(4);
    }
}
