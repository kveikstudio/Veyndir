#pragma once
#include "index.h"
extern int lx_quick_abbreviate(const WCHAR *,size_t,int);
extern int lx_quick_rank(const WCHAR *,size_t,const WCHAR *,size_t,int,size_t,int,int);
extern int lx_quick_room(int,size_t,size_t);
extern int lx_quick_delay(int,int);
extern int lx_quick_anchor(int,int,int);
extern int lx_quick_step(unsigned,int,int);
typedef struct QHit
{
    struct QHit *next, *added;
    int rank;
    WCHAR path[1];
} QHit;
typedef struct
{
    LONG id;
    int source, abbreviate;
    size_t termLen;
    WCHAR term[512];
} QQuery;
typedef struct
{
    QQuery query;
    WCHAR base[N], home[MAX_PATH];
} QTask;
static HWND qp, qe, ql;
static LONG volatile qVersion;
static SRWLOCK qLock = SRWLOCK_INIT;
static QHit *qNew, *qTable[8192], **qItems;
static int qTotal, qCount, qPending, qManual, qFailed;
static size_t qAbbrevBytes;
static int qAbbrevCount;
static WCHAR qTerm[512], qRecent[24][MAX_PATH];
static int qRecentCount;
static void qRemember(const WCHAR *path)
{
    if (!*path || wcslen(path) >= MAX_PATH)
        return;
    int i = 0;
    while (i < qRecentCount && lstrcmpiW(qRecent[i], path))
        i++;
    if (i == qRecentCount && i < 24)
        qRecentCount++;
    if (i > 23)
        i = 23;
    memmove(qRecent[1], qRecent[0], sizeof(qRecent[0]) * i);
    cp(qRecent[0], path);
}
static void qPlanPeek(void);
static void qTimer(int timer,int active)
{
    int delay = lx_quick_delay(timer,active);
    if (delay) SetTimer(qp,timer,delay,NULL);
    else KillTimer(qp,timer);
}
static void qClear(void)
{
    InterlockedIncrement(&qVersion);
    AcquireSRWLockExclusive(&qLock);
    for (int i = 0; i < 8192; i++)
    {
        QHit *a = qTable[i];
        while (a)
        {
            QHit *next = a->next;
            free(a);
            a = next;
        }
        qTable[i] = NULL;
    }
    qNew = NULL;
    qAbbrevBytes = qAbbrevCount = 0;
    qTotal = qCount = qPending = qFailed = 0;
    ReleaseSRWLockExclusive(&qLock);
    free(qItems);
    qItems = NULL;
    qManual = 0;

}
static int qAccept(void *ptr, const WCHAR *path)
{
    QQuery *job = ptr;
    if (job->id != qVersion)
        return 0;
    if (!path || !*path)
        return 1;
    int offset = -2;
    size_t nameLen = 0;
    if (job->termLen && StrStrIW(path, job->term)) {
        const WCHAR *leaf = wcsrchr(path, L'\\');
        const WCHAR *name = leaf && leaf[1] ? leaf + 1 : path;
        const WCHAR *hit = StrStrIW(name,job->term);
        offset = hit ? (int)(hit-name) : -1;
        nameLen = wcslen(name);
    } else if (job->termLen && !job->abbreviate)
        return 1;
    size_t n = wcslen(path);
    if (n >= N)
        return 1;
    int rank = lx_quick_rank(path,n,job->term,job->termLen,offset,nameLen,job->source,job->abbreviate);
    if (rank < 0)
        return 1;
    int fuzzy = job->termLen && offset == -2;
    if (job->source == 0 || job->source == 1)
    {
        DWORD attr = GetFileAttributesW(path);
        if (attr == INVALID_FILE_ATTRIBUTES || !(attr & DIR))
            return 1;
    }
    unsigned hash = 0;
    for (size_t i = 0; i < n; ++i)
        hash = hash * 31 + (unsigned)towupper(path[i]);
    hash &= 8191;
    AcquireSRWLockExclusive(&qLock);
    if (job->id != qVersion)
    {
        ReleaseSRWLockExclusive(&qLock);
        return 0;
    }
    for (QHit *it = qTable[hash]; it; it = it->next)
        if (!lstrcmpiW(it->path, path))
        {
            ReleaseSRWLockExclusive(&qLock);
            return 1;
        }
    // Abbreviations can expand far beyond the literal result set. Bound the
    // extra storage only, so literal paths remain discoverable even afterwards.
    size_t bytesNeeded = sizeof(QHit) + n * sizeof(WCHAR);
    if (fuzzy && !lx_quick_room(qAbbrevCount,qAbbrevBytes,bytesNeeded)) {
        ReleaseSRWLockExclusive(&qLock);
        return 1;
    }
    QHit *newItem = calloc(1, bytesNeeded);
    if (newItem)
    {
        newItem->rank = rank;
        wcscpy(newItem->path, path);
        newItem->next = qTable[hash];
        qTable[hash] = newItem;
        newItem->added = qNew;
        qNew = newItem;
        if (fuzzy) {
            qAbbrevCount++;
            qAbbrevBytes += bytesNeeded;
        }
        qTotal++;
    }
    else
        qFailed = 1;
    ReleaseSRWLockExclusive(&qLock);
    return newItem != NULL;
}
static int qSort(const void *x, const void *y)
{
    const QHit *a = *(QHit **)x, *b = *(QHit **)y;
    if (a->rank != b->rank)
        return a->rank - b->rank;
    return lstrcmpiW(a->path, b->path);
}
static void qUpdate(void)
{
    int pending, failed, old = qCount;
    AcquireSRWLockExclusive(&qLock);
    pending = qPending;
    failed = qFailed;
    if (qCount < qTotal)
    {
        QHit **arr = realloc(qItems, qTotal * sizeof(*arr));
        if (arr)
        {
            qItems = arr;
            for (QHit *it = qNew; it; it = it->added)
                qItems[qCount++] = it;
            qNew = NULL;
        }
    }
    ReleaseSRWLockExclusive(&qLock);
    if (!qCount && SendMessageW(ql, LB_GETCOUNT, 0, 0)>0) {
        SendMessageW(ql,LB_SETCOUNT,0,0);
        InvalidateRect(ql,NULL,TRUE);
    }
    if (old != qCount)
    {
        int shrank = SendMessageW(ql,LB_GETCOUNT,0,0)>qCount;
        int prev = (int)SendMessageW(ql, LB_GETCURSEL, 0, 0), pos = 0;
        QHit *keep = prev >= 0 && prev < old ? qItems[prev] : NULL;
        // Once the user navigates, keep the current order, including neighbours.
        int start = qManual ? old : 0;
        qsort(qItems + start, qCount - start, sizeof *qItems, qSort);
        pos = lx_quick_anchor(qManual,prev,old);
        SendMessageW(ql, WM_SETREDRAW, FALSE, 0);
        SendMessageW(ql, LB_SETCOUNT, qCount, 0);
        SendMessageW(ql, LB_SETCURSEL, pos, 0);
        SendMessageW(ql, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(ql, NULL, shrank);
        if (keep != qItems[pos])
            qPlanPeek();
    }
    if (!pending)
        KillTimer(qp, 2);
    WCHAR line[200];
    if (!*qTerm)
        cp(line, UI(461));
    else
        fmt(line, UI(462), qCount,
            pending  ? UI(463)
            : failed ? UI(464)
                     : L"");
    WCHAR previous[200];
    GetWindowTextW(qp,previous,ARRAYSIZE(previous));
    if (wcscmp(line,previous)) {
        SetWindowTextW(qp,line);
        RECT r;
        GetClientRect(qp,&r);
        r.right=r.right*58/100;
        r.top=px(58);
        r.bottom=px(94);
        InvalidateRect(qp,&r,FALSE);
    }
}
// One bounded stack buffer per search, no in-memory tree. Search only real
// local directories. Do not follow junctions or traverse offline placeholders.
static void qWalk(QTask *j, WCHAR *path, int depth)
{
    size_t len = wcslen(path);
    if (depth > 220 || len > N - 270 || j->query.id != qVersion)
        return;
    int off = (int)len;
    if (path[len - 1] != L'\\')
        path[off++] = L'\\';
    path[off] = '*';
    path[off + 1] = 0;
    WIN32_FIND_DATAW d;
    HANDLE h =
        FindFirstFileExW(path, FindExInfoBasic, &d, FindExSearchLimitToDirectories, NULL, FIND_FIRST_EX_LARGE_FETCH);
    path[len] = 0;
    if (h == INVALID_HANDLE_VALUE)
        return;
    do
    {
        if (j->query.id != qVersion)
            break;
        if (!(d.dwFileAttributes & DIR) || dots(d.cFileName))
            continue;
        if (off > (int)len)
            path[len] = L'\\';
        wcscpy(path + off, d.cFileName);
        if (!qAccept(&j->query, path))
            break;
        if (!(d.dwFileAttributes &
              (LINK | FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS | FILE_ATTRIBUTE_RECALL_ON_OPEN)) &&
            lstrcmpiW(j->base, path) && lstrcmpiW(j->home, path))
            qWalk(j, path, depth + 1);
    } while (FindNextFileW(h, &d));
    FindClose(h);
    path[len] = 0;
}
static DWORD WINAPI qWorker(void *data)
{
    QTask *j = data;
    exposeCloudMetadata();
    if (j->query.source == 1)
    {
        HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
        if (SUCCEEDED(hr))
        {
            if (j->query.id == qVersion)
                indexFolders(j->query.term, &j->query, qAccept);
            CoUninitialize();
        }
    }
    else
    {
        SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
        WCHAR path[N];
        if (j->base[1] == ':' && j->base[3] && GetDriveTypeW((WCHAR[]){j->base[0], ':', '\\', 0}) == DRIVE_FIXED)
        {
            cp(path, j->base);
            qWalk(j, path, 0);
        }
        if (*j->home && lstrcmpiW(j->home, j->base))
        {
            cp(path, j->home);
            qWalk(j, path, 0);
        }
        DWORD mask = GetLogicalDrives();
        for (int k = 0; k < 26 && j->query.id == qVersion; k++)
            if (mask & (1u << k))
            {
                fmt(path, L"%c:\\", L'A' + k);
                if (GetDriveTypeW(path) == DRIVE_FIXED)
                {
                    qAccept(&j->query, path);
                    qWalk(j, path, 0);
                }
            }
    }
    AcquireSRWLockExclusive(&qLock);
    if (j->query.id == qVersion)
        qPending--;
    ReleaseSRWLockExclusive(&qLock);
    free(j);
    return 0;
}
static void qInitQuery(QQuery *query,int source)
{
    query->id = qVersion;
    query->source = source;
    cp(query->term,qTerm);
    query->termLen = wcslen(query->term);
    query->abbreviate = lx_quick_abbreviate(query->term,query->termLen,source);
}
static void qRun(int source)
{
    QTask *job = calloc(1, sizeof *job);
    if (!job)
        return;
    qInitQuery(&job->query,source);
    cp(job->base, cwd);
    cp(job->home, places[0]);
    AcquireSRWLockExclusive(&qLock);
    qPending++;
    ReleaseSRWLockExclusive(&qLock);
    HANDLE thread = CreateThread(NULL, 0, qWorker, job, 0, NULL);
    if (thread)
        CloseHandle(thread);
    else
    {
        free(job);
        AcquireSRWLockExclusive(&qLock);
        qPending--;
        qFailed = 1;
        ReleaseSRWLockExclusive(&qLock);
    }
    qTimer(2,1);
}
static void qQuery(void)
{
    KillTimer(qp, 1);
    KillTimer(qp, 2);
    KillTimer(qp, 3);
    qClear();
    qPlanPeek();
    GetWindowTextW(qe, qTerm, 512);
    StrTrimW(qTerm, L" \t");
    // Immediate results need only the query, not the walker's long paths.
    QQuery seed;
    qInitQuery(&seed,0);
    for (int i = 0; i < qRecentCount; i++)
    {
        seed.source = i + 3;
        qAccept(&seed, qRecent[i]);
    }
    seed.source = 32;
    for (int i = basePlaces; i < placeCount; i++)
        qAccept(&seed, places[i]);
    if (*qTerm)
    {
        seed.source = 33;
        for (int i = 0; i < basePlaces; i++)
            qAccept(&seed, places[i]);
        if (!searchMode)
        {
            WCHAR full[N];
            for (int i = 0; i < count; i++)
                if ((rows[i]->attr & DIR) && SUCCEEDED(join(full, cwd, rows[i]->name)))
                    qAccept(&seed, full);
        }
        qTimer(1,1);
        qTimer(3,1);
    }
    qUpdate();
}

typedef struct
{
    LONG seq;
    WCHAR full[N];
    int folders, files, more, denied;
    WCHAR dirs[10][260], names[10][260];
} QPeek;
static QPeek *qContent;
static volatile LONG qSerial;

static DWORD WINAPI qRead(void *data)
{
    QPeek *q = data;
    exposeCloudMetadata();
    DWORD a = GetFileAttributesW(q->full);
    if (a == INVALID_FILE_ATTRIBUTES ||
        a & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))
    {
        q->denied = 1;
    }
    else
    {
        WCHAR pattern[N];
        WIN32_FIND_DATAW d;
        HANDLE h = FAILED(join(pattern, q->full, L"*"))
                       ? INVALID_HANDLE_VALUE
                       : FindFirstFileExW(pattern, FindExInfoBasic, &d, FindExSearchNameMatch, NULL, 0);
        if (h == INVALID_HANDLE_VALUE)
            q->denied = GetLastError() != ERROR_FILE_NOT_FOUND;
        else
        {
            do
            {
                if (q->seq != qSerial)
                    break;
                if (dots(d.cFileName))
                    continue;
                if (d.dwFileAttributes & DIR)
                {
                    if (q->folders < 10)
                        cp(q->dirs[q->folders], d.cFileName);
                    q->folders++;
                }
                else
                {
                    if (q->files < 10)
                        cp(q->names[q->files], d.cFileName);
                    q->files++;
                }
                if (q->files + q->folders >= 512)
                {
                    q->more = 1;
                    break;
                }
            } while (FindNextFileW(h, &d));
            FindClose(h);
        }
    }
    if (q->seq != qSerial || !PostMessageW(win, WM_APP + 86, 0, (LPARAM)q))
        free(q);
    return 0;
}
static void qRefreshPreview(void)
{
    RECT r;
    GetClientRect(qp,&r);
    r.left=r.right*58/100;
    r.top=px(94);
    r.bottom-=px(45);
    InvalidateRect(qp,&r,FALSE);
}
static void qPlanPeek(void)
{
    InterlockedIncrement(&qSerial);
    free(qContent);
    qContent = NULL;
    qTimer(4,qCount);
    qRefreshPreview();
}
static void qPeekNow(void)
{
    int i = (int)SendMessageW(ql, LB_GETCURSEL, 0, 0);
    if (i < 0 || i >= qCount)
        return;
    QPeek *q = calloc(1, sizeof *q);
    if (!q)
        return;
    q->seq = qSerial;
    cp(q->full, qItems[i]->path);
    HANDLE t = CreateThread(NULL, 0, qRead, q, 0, NULL);
    if (t)
        CloseHandle(t);
    else
        free(q);
}
static LRESULT qReceive(QPeek *data)
{
    if (qp && data->seq == qSerial)
    {
        free(qContent);
        qContent = data;
        qRefreshPreview();
    }
    else
        free(data);
    return 0;
}
static void qChoose(int i)
{
    if (!qCount)
        return;
    i = max(0, min(i, qCount - 1));
    qManual = 1;
    SendMessageW(ql, LB_SETCURSEL, i, 0);
    qPlanPeek();
}
static void qClose(void)
{
    if (!qp)
        return;
    HWND h = qp;
    qp = NULL;
    InterlockedIncrement(&qSerial);
    free(qContent);
    qContent = NULL;
    ql = qe = NULL;
    qClear();
    DestroyWindow(h);
    SetFocus(list);
}
static void qGo(int tab)
{
    int i = (int)SendMessageW(ql, LB_GETCURSEL, 0, 0);
    if (i < 0 || i >= qCount)
        return;
    cp(crumbTarget, qItems[i]->path);
    qClose();
    post(tab ? 28 : 8);
}
static void qPaint(HWND h, HDC dc)
{
    RECT r;
    GetClientRect(h, &r);
    int w = r.right, b = r.bottom, x = w * 58 / 100;
    FillRect(dc, &r, white);
    FrameRect(dc, &r, GetSysColorBrush(COLOR_3DLIGHT));
    box(dc, (RECT){px(14), px(13), w - px(14), px(57)}, panelColor, 13);
    sym(dc, (RECT){px(17), px(13), px(58), px(57)}, 0xe721, teal);
    WCHAR note[220];
    GetWindowTextW(h, note, 220);
    textAt(dc, (RECT){px(24), px(60), x - px(8), px(94)}, mini, note, muted, 0);
    box(dc, (RECT){x, px(72), x + 1, b - px(51)}, edge, 0);
    textAt(dc, (RECT){x + px(20), px(60), w - px(12), px(94)}, mini, UI(467), muted, 0);
    if (!qCount)
        textAt(dc, (RECT){px(24), px(94), x - px(12), px(127)}, font, UI(468), muted, 0);
    int y = px(96);
    if (!qContent || qContent->denied)
    {
        textAt(dc, (RECT){x + px(20), y, w - px(12), y + px(32)}, font,
               !qCount    ? UI(469)
               : qContent ? UI(31)
                          : UI(470),
               muted, 0);
    }
    else
    {
        QPeek *p = qContent;
        WCHAR details[160];
        fmt(details, UI(471), p->folders, p->files, p->more ? UI(472) : L"");
        textAt(dc, (RECT){x + px(20), y, w - px(8), y + px(31)}, bold, details, ink, 0);
        y += px(41);
        for (int k = 0; k < 10 && k < p->folders + p->files && y + px(32) < b - px(42); k++, y += px(32))
        {
            int dir = k < p->folders;
            sym(dc, (RECT){x + px(13), y, x + px(43), y + px(31)}, dir ? 0xe8b7 : 0xe8a5, dir ? teal : muted);
            textAt(dc, (RECT){x + px(48), y, w - px(18), y + px(31)}, font, dir ? p->dirs[k] : p->names[k - p->folders],
                   ink, 0);
        }
    }
    box(dc, (RECT){1, b - px(42), w - 1, b - 1}, panelColor, 0);
    textAt(dc, (RECT){px(21), b - px(41), w - px(14), b}, font,
           UI(473), muted,
           0);
}
static LRESULT CALLBACK qWindow(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m)
    {
    case WM_CLOSE:
        qClose();
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PRINTCLIENT:
        qPaint(h, (HDC)w);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        qPaint(h, dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_CTLCOLORLISTBOX:
        return (LRESULT)white;
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w, ink);
        SetBkColor((HDC)w, panelColor);
        return (LRESULT)pale;
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT *d = (void *)l;
        int i = (int)d->itemID;
        if (i < 0 || i >= qCount)
            return TRUE;
        HDC dc = d->hDC;
        RECT r = d->rcItem;
        FillRect(dc, &r, white);
        int on = d->itemState & ODS_SELECTED;
        if (on)
        {
            InflateRect(&r, -px(2), -px(1));
            box(dc, r, highlight, 13);
        }
        WCHAR *p = qItems[i]->path, *name = wcsrchr(p, '\\');
        sym(dc, (RECT){px(6), r.top, px(41), r.bottom}, 0xe8b7, on ? teal : muted);
        r.left = px(46);
        r.right -= px(10);
        int top = r.top;
        r.top += px(3);
        r.bottom = top + px(27);
        textAt(dc, r, bold, name && name[1] ? name + 1 : p, on ? teal : ink, 0);
        r.top = top + px(26);
        r.bottom = top + px(50);
        int saved = SaveDC(dc);
        SetTextColor(dc, muted);
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, font);
        DrawTextW(dc, p, -1, &r, DT_SINGLELINE | DT_NOPREFIX | DT_VCENTER | DT_PATH_ELLIPSIS);
        RestoreDC(dc, saved);
        return TRUE;
    }
    case WM_COMMAND:
        if ((HWND)l == qe && HIWORD(w) == EN_CHANGE)
            qQuery();
        if ((HWND)l == ql && HIWORD(w) == LBN_SELCHANGE)
            qChoose((int)SendMessageW(ql, LB_GETCURSEL, 0, 0));
        if ((HWND)l == ql && HIWORD(w) == LBN_DBLCLK)
            qGo(0);
        return 0;
    case WM_TIMER:
        if (w == 1 || w == 3)
        {
            KillTimer(h, w);
            qRun(w == 1 ? 1 : 2);
        }
        if (w == 2)
            qUpdate();
        if (w == 4)
        {
            KillTimer(h, 4);
            qPeekNow();
        }
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void qOpen(void)
{
    if (qp)
    {
        SetFocus(qe);
        return;
    }
    WNDCLASSW cls = {.lpfnWndProc = qWindow,
                     .hInstance = GetModuleHandleW(NULL),
                     .lpszClassName = L"VeyndirQuickPath",
                     .hCursor = LoadCursorW(NULL, IDC_ARROW),
                     .style = CS_DROPSHADOW};
    RegisterClassW(&cls);
    RECT r;
    GetWindowRect(win, &r);
    int w = min(px(968), r.right - r.left - px(30)), b = min(px(536), max(px(314), r.bottom - r.top - px(32)));
    qp = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_COMPOSITED, cls.lpszClassName, UI(119), WS_POPUP | WS_CLIPCHILDREN,
                         r.left + (r.right - r.left - w) / 2, r.top + max(0, (r.bottom - r.top - b) / 3), w, b, win,
                         NULL, cls.hInstance, NULL);
    if (!qp)
        return;
    qe = CreateWindowW(L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, px(60), px(24), w - px(99), px(25), qp,
                       (HMENU)1, cls.hInstance, NULL);
    SendMessageW(qe, WM_SETFONT, (WPARAM)bold, 0);
    SendMessageW(qe, EM_SETLIMITTEXT, 510, 0);
    SendMessageW(qe, EM_SETCUEBANNER, TRUE, (LPARAM)UI(475));
    ql = CreateWindowW(L"LISTBOX", L"",
                       WS_CHILD | WS_VISIBLE | LBS_NODATA | LBS_OWNERDRAWFIXED | LBS_NOTIFY | WS_VSCROLL, px(12),
                       px(94), w * 58 / 100 - px(23), b - px(139), qp, (HMENU)2, cls.hInstance, NULL);
    SendMessageW(ql, LB_SETITEMHEIGHT, 0, px(55));
    MoveWindow(ql, px(12), px(94), w * 58 / 100 - px(23), b - px(139), TRUE);
    qQuery();
    if (IsWindowVisible(win))
    {
        {themeWindow(qp); ShowWindow(qp, SW_SHOW);}
        SetFocus(qe);
    }
}
static int qKey(MSG *m)
{
    if (!qp)
        return 0;
    if ((m->message == WM_LBUTTONDOWN || m->message == WM_RBUTTONDOWN || m->message == WM_MBUTTONDOWN) &&
        m->hwnd != qp && !IsChild(qp, m->hwnd))
    {
        qClose();
        return 0;
    }
    if (m->message != WM_KEYDOWN)
        return 0;
    int i = (int)SendMessageW(ql, LB_GETCURSEL, 0, 0);
    switch (m->wParam)
    {
    case VK_ESCAPE:
        qClose();
        return 1;
    case VK_RETURN:
        qGo(GetKeyState(VK_CONTROL) < 0);
        return 1;
    case VK_UP:
    case VK_DOWN:
    case VK_PRIOR:
    case VK_NEXT:
        qChoose(lx_quick_step((unsigned)m->wParam,i,qCount));
        return 1;
    case 'A':
        if (GetKeyState(VK_CONTROL) < 0)
        {
            focusEdit(qe);
            return 1;
        }
        break;
    }
    if (GetFocus() == ql)
    {
        SetFocus(qe);
        m->hwnd = qe;
    }
    TranslateMessage(m);
    DispatchMessageW(m);
    return 1;
}
