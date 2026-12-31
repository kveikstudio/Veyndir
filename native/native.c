#define UNICODE
#define _UNICODE
#define COBJMACROS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <stdint.h>
#include <stdlib.h>
#include <strsafe.h>
#include <uxtheme.h>
#include <wchar.h>
#include "language.h"
#include "search/regex.h"

#define N 32768
#define DIR FILE_ATTRIBUTE_DIRECTORY
#define LINK FILE_ATTRIBUTE_REPARSE_POINT
#define CMD (WM_APP + 1)
#define DONE (WM_APP + 2)
#define fmt(a, ...) StringCchPrintfW(a, ARRAYSIZE(a), __VA_ARGS__)
#define cp(a, b) StringCchCopyW(a, ARRAYSIZE(a), b)
typedef unsigned long long U;
typedef struct
{
    U bytes;
    FILETIME time;
    DWORD attr;
    int cloud;
    unsigned state : 3;
    unsigned marked : 2;
    signed rowId : 27;
    WCHAR name[1];
} Row;
static HWND win, list, tabs, addr, filter, side, status, buttons[18];
static HFONT font, bold;
static HBRUSH pale, white, accent;
#include "ui/theme.h"
#include "media/thumbsettings.h"
static int dpi, flags, column, descending, visible, count, cap, pending, quiet;
static int loading, listingError;
static Row **rows, **view;
static WCHAR cwd[N], query[512], places[48][MAX_PATH], editName[260];
static int placeCount, basePlaces;
static WCHAR pinFile[MAX_PATH];
static void togglePin(void);
static int shelfCount;
static void shelfOpen(void);
static void shelfAdd(void);
static void qOpen(void);
static void qRemember(const WCHAR *path);
extern U lx_threshold(const WCHAR *, size_t);
extern int lx_rank(int, int, U, U, DWORD, DWORD, int, int);
extern int lx_match_size(U, int, U, int);
static U threshold, largest;
static HANDLE change;
static int bench;
static int busy;
static void diagnostics(void);
static int dropReady;
static void registerFolder(void)
{
    if (dropReady)
    {
        RevokeDragDrop(list);
        dropReady = 0;
    }
    if (wcslen(cwd) >= MAX_PATH)
        return;
    IShellFolder *f = NULL;
    IDropTarget *drop = NULL;
    PIDLIST_ABSOLUTE pid = NULL;
    if (SUCCEEDED(SHParseDisplayName(cwd, NULL, &pid, 0, NULL)))
    {
        if (SUCCEEDED(SHBindToObject(NULL, pid, NULL, &IID_IShellFolder, (void **)&f)))
        {
            if (SUCCEEDED(IShellFolder_CreateViewObject(f, win, &IID_IDropTarget, (void **)&drop)))
            {
                dropReady = SUCCEEDED(RegisterDragDrop(list, drop));
                IDropTarget_Release(drop);
            }
            IShellFolder_Release(f);
        }
        CoTaskMemFree(pid);
    }
}
static int px(int n)
{
    return MulDiv(n, dpi, 96);
}
static int dots(const WCHAR *s)
{
    return s[0] == '.' && (!s[1] || (s[1] == '.' && !s[2]));
}
static HRESULT join(WCHAR *out, const WCHAR *dir, const WCHAR *leaf)
{
    return StringCchPrintfW(out, N, L"%s%s%s", dir, dir[wcslen(dir) - 1] == '\\' ? L"" : L"\\", leaf);
}
static U bytes(WIN32_FIND_DATAW *d)
{
    return ((U)d->nFileSizeHigh << 32) | d->nFileSizeLow;
}
static int selected(void)
{
    return ListView_GetNextItem(list, -1, LVNI_SELECTED);
}
static void issue(const WCHAR *msg)
{
    MessageBoxW(win, msg, L"Veyndir", MB_ICONWARNING);
}
static void post(int id)
{
    PostMessageW(win, CMD, id, 0);
}
static void focusEdit(HWND h)
{
    if (h == addr)
        ShowWindow(addr, SW_SHOWNOACTIVATE);
    SetFocus(h);
    SendMessageW(h, EM_SETSEL, 0, -1);
}
static void pretty(U size, WCHAR *s)
{
    static const WCHAR *units[] = {L"B", L"KiB", L"MiB", L"GiB", L"TiB", L"PiB", L"EiB"};
    int i = 0;
    double v = (double)size;
    while (v >= 1024 && i < 6)
    {
        i++;
        v /= 1024;
    }
    if (!i)
        StringCchPrintfW(s, 48, L"%llu B", size);
    else
        StringCchPrintfW(s, 48, L"%llu,%u %s", (U)v, (unsigned)(v * 10) % 10, units[i]);
}
#include "files/archive.h"
#include "files/archivebrowser.h"
#include "media/office.h"
#include "media/pdf.h"
#include "media/video.h"
#include "media/preview.h"
#include "files/tags.h"
#include "media/gallery.h"
static const WCHAR *undoTarget;
static WCHAR *undoDestination(void){return undoTarget ? (WCHAR*)undoTarget : cwd;}
#include "files/undo.h"
static int searchMode;
#include "session.h"
#include "windows/shelloption.h"
#include "windows/integration.h"
static void welcome(void);
static const WCHAR *dualPath(void);
#include "files/actions.h"
#include "files/cloudsize.h"
static HWND pathBar;
static WCHAR crumbTarget[N];
static void pathSync(void);
static void layout(void);
static void loadPlaces(void);
// The worker never references list memory. One input slot and one result
// per folder, with generation checks to drop obsolete work.
typedef struct
{
    LONG generation;
    int id, partial;
    U total;
    WCHAR path[N];
    WCHAR term[512];
    RxProgram *regex;
    Row **hits;
    int found, offset, hidden;
    U limit;
} Job;
static int partialSearch;
static void discard(Job *j)
{
    if (!j)
        return;
    if (j->hits)
    {
        for (int i = 0; i < j->found; i++)
            free(j->hits[i]);
        free(j->hits);
    }
    free(j->regex);
    free(j);
}
typedef struct
{
    HANDLE h;
    WIN32_FIND_DATAW data;
    Job *job;
    size_t len;
    int first;
} Cursor;
static volatile LONG generation;
static SRWLOCK lock = SRWLOCK_INIT;
static int nextRow, dirty;
extern U lx_measure(Job *);
int lx_stale(Job *j)
{
    return j->generation != generation || j->found >= 4096;
}
int lx_searching(Job *j)
{
    return j->hits != NULL;
}
void lx_collect(Cursor *c, int type)
{
    Job *j = c->job;
    WIN32_FIND_DATAW *d = &c->data;
    const WCHAR *name = d->cFileName;
    if (j->limit)
    {
        if (type != 1 || !lx_match_size(j->limit, j->term[0] == '>', bytes(d), 0))
            return;
    }
    else if (!_wcsnicmp(j->term, L"ext:", 4))
    {
        const WCHAR *dot = wcsrchr(name, '.');
        if (!dot || type != 1 || lstrcmpiW(dot + 1, j->term + 4))
            return;
    }
    else if (j->regex ? !rxMatch(j->regex,name) : !StrStrIW(name, j->term))
        return;
    int n = (int)c->len - j->offset;
    size_t len = n + wcslen(name) + 2;
    Row *r = calloc(1, sizeof *r + len * 2);
    if (!r)
    {
        j->partial = 1;
        return;
    }
    r->attr = d->dwFileAttributes;
    r->cloud = cloudState(d);
    r->time = d->ftLastWriteTime;
    r->state = type == 2 ? 3 : 0;
    r->bytes = type == 1 ? bytes(d) : 0;
    if (n > 0)
        StringCchPrintfW(r->name, len, L"%s\\%s", j->path + j->offset + 1, name);
    else
        StringCchCopyW(r->name, len, name);
    j->hits[j->found++] = r;
}
void lx_partial(Job *j)
{
    j->partial = 1;
}
Cursor *lx_open(Job *j)
{
    size_t len = wcslen(j->path);
    if (len > N - 265)
        return NULL;
    Cursor *c = calloc(1, sizeof *c);
    if (!c)
        return NULL;
    c->job = j;
    c->len = len;
    c->first = 1;
    wcscpy(j->path + len, L"\\*");
    c->h = cloudFindFirst(j->path, &c->data, j->hits != NULL);
    j->path[len] = 0;
    if (c->h == INVALID_HANDLE_VALUE)
    {
        free(c);
        return NULL;
    }
    return c;
}
int lx_next(Cursor *c)
{
    c->job->path[c->len] = 0;
    do
    {
        if (!c->first && !FindNextFileW(c->h, &c->data))
        {
            if (GetLastError() != ERROR_NO_MORE_FILES)
                lx_partial(c->job);
            return 0;
        }
        c->first = 0;
    } while (dots(c->data.cFileName) || (c->job->hits && !c->job->hidden &&
                                         (c->data.dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))));
    return cloudWalkKind(&c->data, c->job->hits != NULL);
}
void lx_down(Cursor *c)
{
    WCHAR *p = c->job->path + c->len;
    *p++ = '\\';
    wcscpy(p, c->data.cFileName);
}
U lx_size(Cursor *c)
{
    return bytes(&c->data);
}
void lx_close(Cursor *c)
{
    FindClose(c->h);
    free(c);
}
#include "files/sizes.h"
static const WCHAR *kind(Row *r)
{
    if (r->attr & DIR)
        return (r->attr & LINK) && !r->cloud ? UI(225) : UI(19);
    const WCHAR *dot = wcsrchr(r->name, '.');
    return dot && dot[1] ? dot + 1 : UI(177);
}
static int compare(const void *x, const void *y)
{
    Row *a = *(Row **)x, *b = *(Row **)y;
    int diff = lx_rank(column, descending, a->bytes, b->bytes, a->attr, b->attr, a->state, b->state);
    if (diff)
        return diff;
    int d = 0;
    if (column == 2)
        d = lstrcmpiW(kind(a), kind(b));
    if (column == 4)
        d = a->cloud - b->cloud;
    if (column == 3)
        d = CompareFileTime(&a->time, &b->time);
    if (!d)
        d = StrCmpLogicalW(a->name, b->name);
    return descending ? -d : d;
}
static void summary(void)
{
    WCHAR info[512], sz[48], extra[100] = L"";
    int n = ListView_GetSelectedCount(list);
    U sum = 0;
    int unknown = 0;
    for (int i = selected(); i >= 0 && i < visible; i = ListView_GetNextItem(list, i, LVNI_SELECTED))
    {
        sum += view[i]->bytes;
        unknown |= view[i]->state;
    }
    pretty(sum, sz);
    if (n)
        fmt(extra, UI(226), n, unknown ? L"≥ " : L"", sz);
    fmt(info, UI(227), visible, extra,
        loading ? UI(228) : listingError ? UI(229) :
        pending       ? UI(230)
        : (flags & 2) ? UI(231)
                      : UI(232));
    if (searchMode)
        fmt(info, UI(233),
            searchMode == 1 ? UI(234) : UI(235), visible, partialSearch ? UI(236) : L"");
    if(!searchMode && rxInvalid) cp(info,UI(750));
    SetWindowTextW(status, info);
}
static int rowMatches(Row *r)
{
        if(!searchMode && tagsQuery(query))return tagsMatches(r);
        if(rxInvalid)return 0;
        if(rxLocal)return rxMatch(rxLocal,r->name);
        int match = !*query;
        if (threshold)
            match = lx_match_size(threshold, query[0] == '>', r->bytes, r->state);
        else if (!_wcsnicmp(query, L"ext:", 4))
            match = !(r->attr & DIR) && !lstrcmpiW(kind(r), query + 4);
        else if (!lstrcmpiW(query, L":ordner") || !lstrcmpiW(query, L":folders"))
            match = (r->attr & DIR) != 0;
        else if (!lstrcmpiW(query, L":dateien") || !lstrcmpiW(query, L":files"))
            match = !(r->attr & DIR);
        else if (!match)
            match = StrStrIW(r->name, query) != NULL;
        return match;
}
static void rebuild(void)
{
    galleryReset();
    quiet = 1;
    ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    visible = 0;
    GetWindowTextW(filter, query, 512);
    threshold = lx_threshold(query, wcslen(query));
    rxFilter(searchMode ? L"" : query);
    for (int i = 0; i < count; i++)
    {
        Row *r = rows[i];
        if (rowMatches(r) || searchMode == 2)
            view[visible++] = r;
    }
    largest = 0;
    for (int j = 0; j < visible; j++)
        if ((view[j]->attr & DIR) && view[j]->bytes > largest)
            largest = view[j]->bytes;
    if (visible > 1)
        qsort(view, visible, sizeof *view, compare);
    ListView_SetItemCountEx(list, visible, LVSICF_NOSCROLL);
    if (visible)
        ListView_EnsureVisible(list, 0, FALSE);
    InvalidateRect(list, NULL, TRUE);
    quiet = 0;
    summary();
}
void lx_sort(int col, int desc)
{
    column = col;
    descending = desc;
    for (int i = 0; i < 5; i++)
    {
        HDITEMW h = {.mask = HDI_FORMAT};
        HWND header = ListView_GetHeader(list);
        Header_GetItem(header, i, &h);
        h.fmt &= ~(HDF_SORTUP | HDF_SORTDOWN);
        if (i == col)
            h.fmt |= desc ? HDF_SORTDOWN : HDF_SORTUP;
        Header_SetItem(header, i, &h);
    }
    rebuild();
}
static void selectName(const WCHAR *name, int edit)
{
    for (int i = 0; i < visible; i++)
        if (!lstrcmpiW(view[i]->name, name))
        {
            ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_SetItemState(list, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
            ListView_EnsureVisible(list, i, FALSE);
            if (edit)
                ListView_EditLabel(list, i);
            break;
        }
}
// The UI owns the cursor. Bound work per dispatch, cancel immediately on navigation.
static HANDLE listing=INVALID_HANDLE_VALUE;
static HWND usageWindow;
static WIN32_FIND_DATAW entry;
static int listingLocal, listingForce, deferredEdit;
static WCHAR deferredName[260];
static void stopListing(void)
{
    KillTimer(win,6);
    if(listing!=INVALID_HANDLE_VALUE) FindClose(listing);
    listing=INVALID_HANDLE_VALUE;
    loading=0;
}
static void readPage(int limit)
{
    if(listing==INVALID_HANDLE_VALUE) return;
    LARGE_INTEGER start,now,hz;
    QueryPerformanceFrequency(&hz);
    QueryPerformanceCounter(&start);
    for(int scanned=0;;) {
        if(scanned && !FindNextFileW(listing,&entry)) {
            if(GetLastError()!=ERROR_NO_MORE_FILES) listingError=1;
            stopListing();
            return;
        }
        if(scanned>=limit || (scanned && !(scanned%128) && QueryPerformanceCounter(&now) && (now.QuadPart-start.QuadPart)*1000>=hz.QuadPart*7)) {
            if(SetTimer(win,6,10,NULL)) {loading=1;return;}
        }
        scanned++;
        WIN32_FIND_DATAW *data=&entry;
            if (dots(data->cFileName) ||
                (!(flags & 1) && (data->dwFileAttributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))))
                continue;
            if (count == cap)
            {
                int n = cap ? cap * 2 : 128;
                Row **p = realloc(rows, n * sizeof *p);
                if (!p) break;
                rows = p;
                Row **v=realloc(view,n*sizeof *v);
                if(!v) break;
                view=v;
                cap = n;
            }
            Row *r = calloc(1, sizeof *r + wcslen(data->cFileName) * 2);
            if (!r)
                break;
            wcscpy(r->name, data->cFileName);
            r->time = data->ftLastWriteTime;
            r->attr = data->dwFileAttributes;
            r->cloud = cloudState(data);
            if (r->attr & DIR)
            {
                if ((flags & 2) && listingLocal && cloudSizeEligible(data))
                {
                    r->rowId = count;
                    r->state = 1;
                    pending++;
                }
                else
                    r->state = 3;
            }
            else
                r->bytes = bytes(data);
            rows[count++] = r;

    }
    listingError=1;
    stopListing();
}
static void moreRows(void)
{
    if(!loading || ((busy || !IsWindowEnabled(win)) && !usageWindow) || previewWindow || ListView_GetEditControl(list)) return;
    int first=count;
    readPage(4096);
    if(loading) {
        for(int i=first;i<count;i++) if(rowMatches(rows[i])) view[visible++]=rows[i];
        ListView_SetItemCountEx(list,visible,LVSICF_NOSCROLL|LVSICF_NOINVALIDATEALL);
        summary();
        return;
    }
    int keep=ListView_GetSelectedCount(list);
    int top=ListView_GetTopIndex(list);
    Row *anchor=top>0 && top<visible?view[top]:NULL;
    for(int i=selected();i>=0 && i<visible;i=ListView_GetNextItem(list,i,LVNI_SELECTED))
        view[i]->marked=ListView_GetItemState(list,i,LVIS_SELECTED|LVIS_FOCUSED);
    reuseSizes(listingForce);
    rebuild();
    if(keep || anchor) {
        quiet=1;
        for(int i=0;i<visible;i++){
            Row *r=view[i];
            if(r==anchor || (r->marked & LVIS_FOCUSED)) ListView_EnsureVisible(list,i,FALSE);
            if(r->marked) ListView_SetItemState(list,i,r->marked,LVIS_SELECTED|LVIS_FOCUSED);
            r->marked=0;
        }
        quiet=0;
        summary();
    }
    if(!keep && *deferredName) selectName(deferredName,deferredEdit);
    schedule();
}
int lx_load(const WCHAR *path, int options)
{
    WCHAR pat[N];
    if (!*path || FAILED(join(pat, path, L"*")))
        return 0;
    WIN32_FIND_DATAW d;
    HANDLE h = FindFirstFileExW(pat, FindExInfoBasic, &d, FindExSearchNameMatch, NULL, 0);
    if (h == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_NOT_FOUND)
    {
        issue(UI(239));
        SetWindowTextW(addr, cwd);
        return 0;
    }
    int same = !lstrcmpiW(cwd, path);
    WCHAR highlight[260] = L"";
    if (!same && *cwd && PathIsPrefixW(path, cwd) && wcslen(cwd) < MAX_PATH)
    {
        WCHAR parent[MAX_PATH];
        cp(parent, cwd);
        PathRemoveFileSpecW(parent);
        if (!lstrcmpiW(path, parent))
            cp(highlight, PathFindFileNameW(cwd));
    }
    previewClose();
    galleryReset();
    stopListing();
    resetJobs();
    nextRow = pending = 0;
    quiet = 1;
    if (change && change != INVALID_HANDLE_VALUE)
        FindCloseChangeNotification(change);
    change = NULL;
    ListView_SetItemCount(list, 0);
    visible = 0;
    for (int i = 0; i < count; i++)
        free(rows[i]);
    free(rows);
    free(view);
    rows = view = NULL;
    count = cap = 0;
    tagsReset();
    cp(cwd, path);
    qRemember(path);
    flags = options & 3;
    SetWindowTextW(addr, path);
    pathSync();
    if (!same || searchMode)
        SetWindowTextW(filter, L"");
    searchMode = 0;
    InvalidateRect(buttons[12], NULL, TRUE);
    SendMessageW(filter, EM_SETREADONLY, FALSE, 0);
    WCHAR title[600];
    fmt(title, L"%s  —  Veyndir%s", PathFindFileNameW(path),vDialog?UI(241):vDesktop?UI(242):L"");
    SetWindowTextW(win, title);
    int local = path[1] == ':' && GetDriveTypeW((WCHAR[]){path[0], ':', '\\', 0}) == DRIVE_FIXED;
    listing=h;
    if(h!=INVALID_HANDLE_VALUE) entry=d;
    listingLocal=local;
    listingForce=options&4;
    listingError=0;
    readPage(4096);
    int deferSizes = loading || (generation == 1 && pending && SetTimer(win, 5, 16, NULL));
    if (!deferSizes) reuseSizes(options & 4);
    if (local)
        change = FindFirstChangeNotificationW(path, FALSE, FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME);
    for (int i = 0; i < placeCount; i++)
        if (!lstrcmpiW(path, places[i]))
        {
            SendMessageW(side, LB_SETCURSEL, i, 0);
            break;
        }
        else
            SendMessageW(side, LB_SETCURSEL, -1, 0);
    rebuild();
    SetFocus(list);
    if (!deferSizes) schedule();
    InvalidateRect(buttons[8], NULL, TRUE);
    InvalidateRect(buttons[9], NULL, TRUE);
    if(loading) {
        deferredEdit=!!*editName;
        cp(deferredName,deferredEdit ? editName : highlight);
        *editName=0;
    }
    else if (*editName)
    {
        selectName(editName, 1);
        *editName = 0;
    }
    else if (*highlight)
        selectName(highlight, 0);
    if (!same || !dropReady)
    {
        if (dropReady)
        {
            RevokeDragDrop(list);
            dropReady = 0;
        }
        SetTimer(win, 3, 200, NULL);
    }
    return 1;
}

static void shell(const char *verb)
{
    IShellFolder *folder = NULL;
    IContextMenu *cm = NULL;
    PIDLIST_ABSOLUTE root = NULL;
    if (FAILED(SHParseDisplayName(cwd, NULL, &root, 0, NULL)))
        return;
    if (FAILED(SHBindToObject(NULL, root, NULL, &IID_IShellFolder, (void **)&folder)))
    {
        CoTaskMemFree(root);
        return;
    }
    int n = ListView_GetSelectedCount(list), used = 0;
    PITEMID_CHILD *ids = calloc(n + 1, sizeof *ids);
    if (!ids)
        goto done;
    if (verb && !strcmp(verb, "paste"))
    {
        IShellView *sv = NULL;
        if (SUCCEEDED(IShellFolder_CreateViewObject(folder, win, &IID_IShellView, (void **)&sv)))
        {
            IShellView_GetItemObject(sv, SVGIO_BACKGROUND, &IID_IContextMenu, (void **)&cm);
            IShellView_Release(sv);
        }
    }
    else if (n)
    {
        for (int i = selected(); i >= 0 && used < n; i = ListView_GetNextItem(list, i, LVNI_SELECTED))
        {
            if (FAILED(IShellFolder_ParseDisplayName(folder, win, NULL, view[i]->name, NULL, &ids[used], NULL)))
                goto done;
            used++;
        }
        if (verb && !strcmp(verb, "drag"))
        {
            IDataObject *data = NULL;
            if (SUCCEEDED(IShellFolder_GetUIObjectOf(folder, win, used, (PCUITEMID_CHILD_ARRAY)ids, &IID_IDataObject,
                                                     NULL, (void **)&data)))
            {
                DWORD effect = 0;
                SHDoDragDrop(win, data, NULL, DROPEFFECT_COPY | DROPEFFECT_MOVE | DROPEFFECT_LINK, &effect);
                IDataObject_Release(data);
            }
            goto done;
        }
        IShellFolder_GetUIObjectOf(folder, win, used, (PCUITEMID_CHILD_ARRAY)ids, &IID_IContextMenu, NULL,
                                   (void **)&cm);
    }
    if (cm)
    {
        HMENU menu = CreatePopupMenu();
        IContextMenu_QueryContextMenu(cm, menu, 0, 1, 0x6fff, CMF_NORMAL);
        if (!verb)
        {
            POINT p;
            GetCursorPos(&p);
            AppendMenuW(menu, MF_SEPARATOR, 0, NULL);
            AppendMenuW(menu, MF_STRING, 0x7010, UI(243));
            AppendMenuW(menu, MF_STRING, 0x7011, n>1?UI(244):UI(245));
            if (n == 1 && (view[selected()]->attr & DIR))
                AppendMenuW(menu, MF_STRING, 0x7012, UI(246));
            if (n == 1 && (view[selected()]->attr & DIR))
                AppendMenuW(menu, MF_STRING, 0x7013, UI(247));
            if (n == 1)
                AppendMenuW(menu, MF_STRING, 0x7014, UI(248));
            AppendMenuW(menu, MF_STRING, 0x7017, UI(249));
            tagsShellMenu(menu);
            AppendMenuW(menu, MF_STRING, 0x7015, UI(250));
            if (n == 1 && archiveType(view[selected()]->name))
                AppendMenuW(menu, MF_STRING, 0x7016, UI(251));
            int id = TrackPopupMenu(menu, TPM_RETURNCMD | TPM_RIGHTBUTTON, p.x, p.y, 0, win, NULL);
            if (id >= 0x7110 && id <= 0x7122)
            {
                post(id - 0x7110 + 211);
                DestroyMenu(menu);
                goto done;
            }
            if (id >= 1 && id <= 0x6fff)
            {
                char verbName[80] = {0};
                if (SUCCEEDED(IContextMenu_GetCommandString(cm, id - 1, GCS_VERBA, NULL, verbName, 80)))
                {
                    if (!lstrcmpiA(verbName, "delete"))
                    {
                        post(36);
                        DestroyMenu(menu);
                        goto done;
                    }
                    if (!lstrcmpiA(verbName, "rename"))
                    {
                        post(32);
                        DestroyMenu(menu);
                        goto done;
                    }
                    if (!lstrcmpiA(verbName, "open") && n == 1)
                    {
                        post(5);
                        DestroyMenu(menu);
                        goto done;
                    }
                }
            }
            if (id == 0x7017)
                post(71);
            else if (id >= 0x7013 && id <= 0x7016)
                post((int[]){54, 51, 55, 56}[id - 0x7013]);
            else if (id == 0x7010)
                post(37);
            else if (id == 0x7011)
                post(32);
            else if (id == 0x7012)
                post(22);
            else if (id)
                verb = MAKEINTRESOURCEA(id - 1);
            if (id == 1)
            {
                char name[80] = {0};
                IContextMenu_GetCommandString(cm, 0, GCS_VERBA, NULL, name, 80);
                if (!lstrcmpiA(name, "open") && n == 1)
                {
                    post(5);
                    DestroyMenu(menu);
                    goto done;
                }
                CMINVOKECOMMANDINFO cmd = {
                    .cbSize = sizeof cmd, .hwnd = win, .lpVerb = MAKEINTRESOURCEA(0), .nShow = SW_SHOWNORMAL};
                IContextMenu_InvokeCommand(cm, &cmd);
                DestroyMenu(menu);
                goto done;
            }
        }
        if (verb)
        {
            CMINVOKECOMMANDINFO ci = {.cbSize = sizeof ci, .hwnd = win, .lpVerb = verb, .nShow = SW_SHOWNORMAL};
            if (FAILED(IContextMenu_InvokeCommand(cm, &ci)))
                SetWindowTextW(status, UI(252));
        }
        DestroyMenu(menu);
    }
done:
    if (cm)
        IContextMenu_Release(cm);
    for (int i = 0; i < used; i++)
        CoTaskMemFree(ids[i]);
    free(ids);
    IShellFolder_Release(folder);
    CoTaskMemFree(root);
}
static void copyPaths(void)
{
    size_t len = 1;
    for (int i = selected(); i >= 0; i = ListView_GetNextItem(list, i, LVNI_SELECTED))
        len += wcslen(cwd) + wcslen(view[i]->name) + 3;
    if (len == 1)
        len = wcslen(cwd) + 1;
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, len * 2);
    if (!block)
        return;
    WCHAR *p = GlobalLock(block);
    if (!p)
    {
        GlobalFree(block);
        return;
    }
    if (selected() < 0)
        wcscpy(p, cwd);
    else
        for (int i = selected(); i >= 0; i = ListView_GetNextItem(list, i, LVNI_SELECTED))
        {
            if (i != selected())
            {
                *p++ = 13;
                *p++ = 10;
            }
            wcscpy(p, cwd);
            p += wcslen(p);
            if (p[-1] != '\\')
                *p++ = '\\';
            wcscpy(p, view[i]->name);
            p += wcslen(p);
        }
    GlobalUnlock(block);
    if (OpenClipboard(win))
    {
        EmptyClipboard();
        if (SetClipboardData(CF_UNICODETEXT, block))
            block = NULL;
        CloseClipboard();
    }
    if (block)
        GlobalFree(block);
}
static void searchTree(void)
{
    if(tagsQuery(query)){issue(UI(674));return;}
    if(rxInvalid){
        focusEdit(filter);
        SetWindowTextW(status,UI(750));
        return;
    }
    if (!*query)
    {
        focusEdit(filter);
        SetWindowTextW(status, UI(253));
        return;
    }
    Job *j = calloc(1, sizeof *j);
    if (!j)
        return;
    j->hits = calloc(4097, sizeof(Row *));
    if (!j->hits)
    {
        free(j);
        return;
    }
    if(rxLocal){
        j->regex=malloc(sizeof *j->regex);
        if(!j->regex){discard(j);issue(UI(751));return;}
        *j->regex=*rxLocal;
    }
    cp(j->term, query);
    cp(j->path, cwd);
    j->offset = (int)wcslen(cwd);
    if (j->path[j->offset - 1] == '\\')
        j->path[--j->offset] = 0;
    j->hidden = flags & 1;
    j->limit = threshold;
    stopListing();
    j->generation = resetJobs();
    KillTimer(win, 3);
    if (dropReady)
    {
        RevokeDragDrop(list);
        dropReady = 0;
    }
    searchMode = 1;
    InvalidateRect(buttons[12], NULL, TRUE);
    partialSearch = 0;
    pending = 0;
    visible = 0;
    dirty = 0;
    ListView_SetItemCount(list, 0);
    SendMessageW(filter, EM_SETREADONLY, TRUE, 0);
    SetFocus(list);
    summary();
    if (!submitJob(j)) {
        j->partial=1;
        SendMessageW(win,DONE,0,(LPARAM)j);
    }
}
static void toolsAction(int code);
void lx_action(int code)
{
    if(code>=250 && code<=256){thumbSetting(code);return;}
    if(code==210){toolsAction(code);return;}
    if(code>=211 && code<=229){tagsAction(code);return;}
    if(code>=230 && code<=249){themeAction(code);return;}
    if(code>=200 && code<=202){themeSave(code-200);return;}
    if(code==203){welcome();return;}
    if(code>=90 && code<=98) { languageSave(win,code-90); return; }
    if(code>=80 && code<=89) {toolsAction(code);return;}
    if(code==32 && ListView_GetSelectedCount(list)>1) {toolsAction(83);return;}
    int i = selected();
    if (code == 60 || code == 61)
    {
        galleryMode(code == 61);
        layout();
        InvalidateRect(buttons[15], NULL, TRUE);
        SetFocus(list);
        return;
    }
    if (code == 70)
    {
        qOpen();
        return;
    }
    if (code == 71)
    {
        shelfAdd();
        return;
    }
    if (code == 72)
    {
        shelfOpen();
        return;
    }
    if (code == 51)
    {
        if (i >= 0 && i < visible)
            previewOpen();
        return;
    }
    if (code == 53)
    {
        terminalHere(cwd);
        return;
    }
    if (code == 57)
    {
        folderMenu();
        return;
    }
    if (code == 58)
    {
        extraMenu();
        return;
    }
    if (code == 59)
    {
        focusEdit(addr);
        return;
    }
    if (code == 52)
    {
        undoLast();
        InvalidateRect(buttons[8], NULL, TRUE);
        return;
    }
    if (code == 49)
    {
        WCHAR exe[N], arg[N];
        DWORD n = GetModuleFileNameW(NULL, exe, N);
        if (n && n < N && SUCCEEDED(fmt(arg, L"\"%s%s\"", cwd, cwd[wcslen(cwd) - 1] == '\\' ? L"\\" : L"")))
            ShellExecuteW(win, L"open", exe, arg, NULL, SW_SHOWNORMAL);
        return;
    }
    if (searchMode && code != 37 && code != 46 && code != 48)
    {
        if ((code == 31 || code == 39) && i >= 0)
        {
            WCHAR full[N];
            if (SUCCEEDED(join(full, cwd, view[i]->name)))
            {
                PIDLIST_ABSOLUTE pid = ILCreateFromPathW(full);
                if (pid)
                {
                    SHOpenFolderAndSelectItems(pid, 0, NULL, 0);
                    ILFree(pid);
                }
            }
        }
        else
            SetWindowTextW(status, UI(256));
        return;
    }
    if (code == 55)
    {
        if (i >= 0)
            archiveCreate();
        else
            issue(UI(257));
        return;
    }
    if ((code == 54 || code == 56) && i >= 0 && i < visible)
    {
        WCHAR p[N];
        if (SUCCEEDED(join(p, cwd, view[i]->name)))
        {
            if (code == 54 && (view[i]->attr & DIR))
                terminalHere(p);
            if (code == 56 && !(view[i]->attr & DIR) && archiveType(p))
                archiveExtract(p);
        }
        return;
    }
    if (code == 47)
    {
        searchTree();
        return;
    }
    if (code == 30)
    {
        WCHAR path[N];
        for (int k = 1; k < 10000; k++)
        {
            if (k == 1)
                cp(editName, UI(110));
            else
                fmt(editName, UI(258), k);
            if (SUCCEEDED(join(path, cwd, editName)) && CreateDirectoryW(path, NULL))
            {
                rememberNew(path);
                SetWindowTextW(filter, L"");
                post(4);
                return;
            }
            if (GetLastError() != ERROR_ALREADY_EXISTS)
                break;
        }
        *editName = 0;
        issue(UI(259));
    }
    if (code == 31)
        shell(NULL);
    if (code == 32 && i >= 0)
        ListView_EditLabel(list, i);
    if (code == 33)
        shell("copy");
    if (code == 34)
        shell("cut");
    if (code == 35)
        pasteSelection();
    if (code == 36 && i >= 0)
        recycleSelection();
    if (code == 37)
        copyPaths();
    if (code == 38)
        shell("properties");
    if (code == 39)
        ShellExecuteW(win, L"explore", cwd, NULL, NULL, SW_SHOWNORMAL);
    if (code == 45)
    {
        busy = 1;
        shell("drag");
        busy = 0;
    }
    if (code == 46)
        togglePin();
    if (code == 48)
        MessageBoxW(
            win,
            UI(261),
            UI(262), MB_OK);
}
U lx_path(int code, WCHAR *out)
{
    WCHAR path[N] = L"";
    *out = 0;
    if (code == 0)
    {
        int n = 0;
        WCHAR **v = CommandLineToArgvW(GetCommandLineW(), &n);
        if(vDesktop) {
            if(FAILED(SHGetFolderPathW(NULL,CSIDL_DESKTOPDIRECTORY,NULL,0,path)))cp(path,places[0]);
        }
        else if(vDialog) cp(path,places[0]);
        else if (n > 1)
            cp(path, v[1]);
        else
            GetEnvironmentVariableW(L"USERPROFILE", path, N);
        LocalFree(v);
    }
    if (code == 10)
        cp(path, places[0]);
    if (code == 3)
    {
        cp(path, cwd);
        PathRemoveFileSpecW(path);
    }
    if (code == 8 || code == 28)
        cp(path, crumbTarget);
    if (code == 6)
    {
        WCHAR typed[N];
        GetWindowTextW(addr, typed, N);
        PathUnquoteSpacesW(typed);
        if (ExpandEnvironmentStringsW(typed, path, N) > N)
            return 0;
        if (PathIsRelativeW(path))
        {
            cp(typed, path);
            if (FAILED(join(path, cwd, typed)))
                return 0;
        }
    }
    if (code == 7)
    {
        int k = (int)SendMessageW(side, LB_GETCURSEL, 0, 0);
        if (k >= 0 && k < placeCount)
            cp(path, places[k]);
    }
    if (code == 5 || code == 22)
    {
        int i = selected();
        if (i < 0 || i >= visible || FAILED(join(path, cwd, view[i]->name)))
            return 0;
        if (!(view[i]->attr & DIR))
        {
            if(code==5 && vDialog){vTransfer();return 0;}
            if (code == 5 && archiveType(path))
            {
                archiveBrowse(path);
                return 0;
            }
            if (code == 5 && (INT_PTR)ShellExecuteW(win, L"open", path, NULL, cwd, SW_SHOWNORMAL) <= 32)
                issue(UI(264));
            return 0;
        }
    }
    if (!*path)
        return 0;
    DWORD len = GetFullPathNameW(path, N, out, NULL);
    if (!len || len >= N)
        return 0;
    while (len > 3 && out[len - 1] == '\\')
        out[--len] = 0;
    return len;
}
void lx_tab(int i, const WCHAR *path, int mode)
{
    TCITEMW item = {.mask = TCIF_TEXT, .pszText = (WCHAR *)PathFindFileNameW(path)};
    if (mode == 2)
    {
        TabCtrl_DeleteItem(tabs, i);
        return;
    }
    if (mode == 1)
        TabCtrl_InsertItem(tabs, i, &item);
    else
        TabCtrl_SetItem(tabs, i, &item);
    TabCtrl_SetCurSel(tabs, i);
}
#include "ui/dual.h"
#include "ui/design.h"
#include "ui/listicons.h"
#include "ui/welcome.h"
#include "search/quick.h"
#include "ui/shelf.h"
#include "files/usage.h"
#include "files/compare.h"
#include "files/rename.h"
#include "files/grep.h"
#include "files/duplicates.h"
static void toolsAction(int code)
{
    if (searchMode && code<=84) {issue(UI(265));return;}
    switch(code){
    case 210: if(searchMode)issue(UI(265));else duplicatesOpen(); break;
    case 80: dualToggle(); break;
    case 81: compareOpen(dualPath()); break;
    case 82: usageOpen(); break;
    case 83: renameOpen(); break;
    case 84: grepOpen(); break;
    case 85: sessionToggle(); break;
    case 86: shellOptionToggle(); break;
    case 87: vToggle(1); break;
    case 88: vToggle(2); break;
    case 89: vToggleDesk(); break;
    }
}
static void cell(NMLVDISPINFOW *info)
{
    LVITEMW *it = &info->item;
    if (it->iItem < 0 || it->iItem >= visible)
        return;
    Row *r = view[it->iItem];
    WCHAR buf[512] = L"", number[48];
    if (it->mask & LVIF_IMAGE)
        it->iImage = gallery ? galleryImage(it->iItem) : ((r->attr & DIR) ? 0 : 1);
    if (!(it->mask & LVIF_TEXT))
        return;
    switch (it->iSubItem)
    {
    case 0:
        cp(buf, r->name);
        break;
    case 1:
        pretty(r->bytes, number);
        if (r->state == 1)
        {
            U estimate;
            if (sizeEstimate(r,&estimate)) {
                pretty(estimate,number);
                fmt(buf,L"≈ %s",number);
            } else cp(buf,L"…");
        }
        else if (r->state == 3)
            cp(buf, L"—");
        else
            fmt(buf, L"%s%s", r->state == 2 ? L"≥ " : L"", number);
        break;
    case 2:
        cp(buf, kind(r));
        break;
    case 4:
        cp(buf, cloudNames(r->cloud));
        break;
    case 3: {
        FILETIME lt;
        SYSTEMTIME t;
        FileTimeToLocalFileTime(&r->time, &lt);
        FileTimeToSystemTime(&lt, &t);
        fmt(buf, L"%02d.%02d.%04d   %02d:%02d", t.wDay, t.wMonth, t.wYear, t.wHour, t.wMinute);
        break;
    }
    }
    StringCchCopyW(it->pszText, it->cchTextMax, buf);
}
static void renameItem(NMLVDISPINFOW *info)
{
    int i = info->item.iItem;
    WCHAR *name = info->item.pszText;
    if (!name || !*name || i < 0 || i >= visible)
        return;
    WCHAR from[N], to[N];
    size_t n = wcslen(name);
    if (n >= 260 || wcspbrk(name, L"\\/:*?\"<>|") || name[n - 1] == '.' || name[n - 1] == ' ' ||
        FAILED(join(from, cwd, view[i]->name)) || FAILED(join(to, cwd, name)) || !MoveFileW(from, to))
    {
        issue(UI(269));
        return;
    }
    rememberRename(from, to);
    post(4);
}

static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    switch (m)
    {
    case WM_GETMINMAXINFO:
        ((MINMAXINFO *)l)->ptMinTrackSize = (POINT){px(990), px(350)};
        return 0;
    case WM_APP + 86:
        return qReceive((QPeek *)l);
    case WM_APP + 42:
        return galleryReady((void *)l);
    case WM_APP + 73:
        finishArchive((void *)l);
        return 0;
    case WM_HOTKEY:
        if(vDesktop && w==9){
            if(GetForegroundWindow()==win) ShowWindow(win,SW_MINIMIZE);
            else {ShowWindow(win,SW_RESTORE);SetForegroundWindow(win);}
        }
        return 0;
    case WM_DWMCOLORIZATIONCOLORCHANGED:
    case WM_DISPLAYCHANGE:
    case WM_SETTINGCHANGE:
        if((!appearance || themeAccent==1) && list && win) themeRefresh();
        if(vDesktop && win) vDesktopBounds();
        break;
    case WM_CLOSE:
        if (archiveRunning())
        {
            issue(UI(270));
            return 0;
        }
        if(vDesktop)UnregisterHotKey(win,9);
        qClose();
        RevokeDragDrop(side);
        previewClose();
        PostQuitMessage(0);
        return 0;
    case WM_SIZE:
        if (status && w != SIZE_MINIMIZED)
            layout();
        return 0;
    case WM_ERASEBKGND:
        paintBase(h, (HDC)w);
        return 1;
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w, ink);
        SetBkColor((HDC)w, panelColor);
        return (LRESULT)pale;
    case WM_CTLCOLORLISTBOX:
        return (LRESULT)pale;
    case WM_CTLCOLORSTATIC:
        SetTextColor((HDC)w, muted);
        SetBkMode((HDC)w, TRANSPARENT);
        return (LRESULT)white;
    case WM_DRAWITEM:
        draw((DRAWITEMSTRUCT *)l);
        return TRUE;
    case WM_COMMAND:
        if(vPick && (HWND)l==vPick && HIWORD(w)==BN_CLICKED){vTransfer();return 0;}
        if (LOWORD(w) >= 100 && LOWORD(w) < 118 && HIWORD(w) == BN_CLICKED)
            post(LOWORD(w) == 112 && searchMode ? 4 : commands[LOWORD(w) - 100]);
        if (LOWORD(w) == 120)
        {
            pathClick();
            return 0;
        }
        if ((HWND)l == addr && HIWORD(w) == EN_SETFOCUS)
            ShowWindow(pathBar, SW_HIDE);
        if ((HWND)l == addr && HIWORD(w) == EN_KILLFOCUS)
            pathSync();
        if ((HWND)l == filter && HIWORD(w) == EN_CHANGE && !quiet)
            rebuild();
        if ((HWND)l == side && HIWORD(w) == LBN_SELCHANGE)
            post(7);
        return 0;
    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)l;
        if (nm->hwndFrom == tabs && nm->code == TCN_SELCHANGE)
            post(1000 + TabCtrl_GetCurSel(tabs));
        if (nm->hwndFrom != list)
            break;
        switch (nm->code)
        {
        case NM_CUSTOMDRAW:
            return gallery ? galleryNotify(nm) : detailNotify(nm);
        case LVN_GETDISPINFOW:
            cell((void *)l);
            return 0;
        case LVN_BEGINDRAG:
            post(45);
            return 0;
        case LVN_ODFINDITEMW: {
            NMLVFINDITEMW *q = (void *)l;
            if ((q->lvfi.flags & LVFI_STRING) && q->lvfi.psz)
                for (int k = 0; k < visible; k++)
                {
                    int idx = (max(q->iStart, 0) + k) % visible;
                    if (StrStrIW(view[idx]->name, q->lvfi.psz) == view[idx]->name)
                        return idx;
                }
            return -1;
        }
        case LVN_BEGINLABELEDITW:
            return searchMode != 0;
        case LVN_ENDLABELEDITW:
            if (!searchMode)
                renameItem((void *)l);
            return FALSE;
        case LVN_COLUMNCLICK:
            post(40 + ((NMLISTVIEW *)l)->iSubItem);
            return 0;
        case NM_DBLCLK:
            if (((NMITEMACTIVATE *)l)->iItem >= 0)
                post(5);
            return 0;
        case NM_RCLICK:
            if (((NMITEMACTIVATE *)l)->iItem >= 0)
                post(31);
            else
                post(57);
            return 0;
        case LVN_ITEMCHANGED:
        case LVN_ODSTATECHANGED:
            if (!quiet)
                SetTimer(h, 2, 50, NULL);
            break;
        }
        break;
    }
    case DONE: {
        Job *j = (Job *)l;
        if (j->hits && j->generation == generation)
        {
            ListView_SetItemCount(list, 0);
            for (int i = 0; i < count; i++)
                free(rows[i]);
            free(rows);
            free(view);
            rows = j->hits;
            j->hits = NULL;
            count = j->found;
            view = calloc(count + 1, sizeof *view);
            if (!view)
                ExitProcess(8);
            active=0;
            partialSearch = j->partial || count == 4096;
            searchMode = 2;
            rebuild();
        }
        else if (!lx_stale(j))
        {
            Row *r = rows[j->id];
            r->bytes = j->total;
            if (r->bytes > largest)
                largest = r->bytes;
            r->state = j->partial ? 2 : 0;
            rememberSize(r);
            active--;
            pending--;
            dirty = 1;
            schedule();
        }
        discard(j);
        return 0;
    }
    case WM_TIMER:
        if(w==88){KillTimer(win,88);welcome();return 0;}
        if(w==7) {KillTimer(win,7);loadPlaces();return 0;}
        if(w==6) {moreRows();return 0;}
        if (w == 5) {
            KillTimer(h, 5);
            if (generation == 1 && pending && !loading) {
                reuseSizes(0);
                schedule();
            }
            return 0;
        }
        if (w == 3)
        {
            KillTimer(h, 3);
            registerFolder();
            return 0;
        }
        if (bench && w == 4)
        {
            diagnostics();
            return 0;
        }
        if (busy || searchMode || previewWindow)
            return 0;
        if (w == 2)
        {
            KillTimer(h, 2);
            summary();
            return 0;
        }
        if (dirty && !ListView_GetEditControl(list))
        {
            dirty = 0;
            if (!pending && (column == 1 || threshold) && selected() < 0)
                rebuild();
            else
            {
                InvalidateRect(list, NULL, FALSE);
                summary();
            }
        }
        if (change && change != INVALID_HANDLE_VALUE && GetFocus() != addr && GetFocus() != filter &&
            !ListView_GetEditControl(list) && WaitForSingleObject(change, 0) == WAIT_OBJECT_0)
        {
            FindNextChangeNotification(change);
            post(4);
        }
        else if (w == 1 && !loading && !pending && !ListView_GetEditControl(list)) refreshChangedSizes();
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static HWND child(Bounds b, const WCHAR *cls, DWORD style, int id, const WCHAR *label)
{
    HWND c = CreateWindowExW(0, cls, label, WS_CHILD | (id==12 ? 0 : WS_VISIBLE) | style, b.x,b.y,b.w,b.h, win, (HMENU)(INT_PTR)id,
                             GetModuleHandleW(NULL), NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)font, FALSE);
    return c;
}
static void place(const WCHAR *name, const WCHAR *path)
{
    if (!path || !*path || placeCount >= ARRAYSIZE(places))
        return;
    cp(places[placeCount], path);
    placeCount++;
    SendMessageW(side, LB_ADDSTRING, 0, (LPARAM)name);
}
static void pins(void)
{
    while (placeCount > basePlaces)
        SendMessageW(side, LB_DELETESTRING, --placeCount, 0);
    for (int i = 0; i < 10; i++)
    {
        WCHAR key[8], path[MAX_PATH], label[320];
        fmt(key, L"%d", i);
        if (GetPrivateProfileStringW(L"Orte", key, L"", path, MAX_PATH, pinFile))
        {
            fmt(label, L"★   %s", PathFindFileNameW(path));
            place(label, path);
        }
    }
}
static void togglePin(void)
{
    if (!basePlaces) loadPlaces();
    if (!*pinFile || wcslen(cwd) >= MAX_PATH)
    {
        issue(UI(273));
        return;
    }
    int slot = -1, remove = 0;
    WCHAR key[8], path[MAX_PATH];
    for (int i = 0; i < 10; i++)
    {
        fmt(key, L"%d", i);
        if (!GetPrivateProfileStringW(L"Orte", key, L"", path, MAX_PATH, pinFile) && slot < 0)
            slot = i;
        if (!lstrcmpiW(path, cwd))
        {
            slot = i;
            remove = 1;
            break;
        }
    }
    if (slot < 0)
    {
        issue(UI(274));
        return;
    }
    fmt(key, L"%d", slot);
    HANDLE fd = CreateFileW(pinFile, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (fd != INVALID_HANDLE_VALUE)
    {
        WORD bom = 0xfeff;
        DWORD written;
        WriteFile(fd, &bom, 2, &written, NULL);
        CloseHandle(fd);
    }
    if (WritePrivateProfileStringW(L"Orte", key, remove ? NULL : cwd, pinFile))
        pins();
    else
        issue(UI(275));
}
#include "windows/pindrop.h"
static void loadPlaces(void)
{
    if(basePlaces) return;
    SendMessageW(side,WM_SETREDRAW,FALSE,0);
    const KNOWNFOLDERID *keys[] = {&FOLDERID_Desktop,  &FOLDERID_Downloads, &FOLDERID_Documents,
                                   &FOLDERID_Pictures, &FOLDERID_Music,     &FOLDERID_Videos};
    WCHAR *titles[] = {UI(276), UI(277), UI(278), UI(279), UI(280), UI(281)};
    for (int i = 0; i < 6; i++)
    {
        WCHAR *p = NULL;
        if (SUCCEEDED(SHGetKnownFolderPath(keys[i], KF_FLAG_DONT_VERIFY, NULL, &p)))
        {
            place(titles[i], p);
            CoTaskMemFree(p);
        }
    }
    DWORD drives = GetLogicalDrives();
    for (int i = 0; i < 26; i++)
        if (drives & (1u << i))
        {
            WCHAR path[] = {L'A' + i, ':', '\\', 0}, label[32];
            fmt(label, UI(282), 'A' + i);
            place(label, path);
        }
    basePlaces = placeCount;
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_LOCAL_APPDATA, NULL, 0, pinFile)) &&
        PathAppendW(pinFile, L"Veyndir-Orte.ini"))
        pins();
    else
        *pinFile = 0;
    registerPinDrop();
    for(int i=0;i<placeCount;i++) if(!lstrcmpiW(cwd,places[i])) {
        SendMessageW(side,LB_SETCURSEL,i,0);
        break;
    }
    SendMessageW(side,WM_SETREDRAW,TRUE,0);
    InvalidateRect(side,NULL,TRUE);
}
int lx_start(void)
{
    thumbChild();
    languageInit();
    if(vMode())return 2;
    exposeCloudMetadata();
    SetProcessDPIAware();
    dpi = GetDpiForSystem();
    INITCOMMONCONTROLSEX init = {sizeof init, ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES | ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&init);
    OleInitialize(NULL);
    font = CreateFontW(-px(14), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    bold = CreateFontW(-px(14), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    initDesign();
    themeInit();
    thumbSettingsInit();
    WNDCLASSW cls = {.lpfnWndProc = proc,
                     .hInstance = GetModuleHandleW(NULL),
                     .hCursor = LoadCursorW(NULL, IDC_ARROW),
                     .lpszClassName = vDesktop ? vDeskClass : L"VeyndirFiles",
                     .hIcon = vIcon()};
    RegisterClassW(&cls);
    win = CreateWindowW(cls.lpszClassName, L"Veyndir", (vDesktop ? WS_POPUP : WS_OVERLAPPEDWINDOW) | WS_CLIPCHILDREN, CW_USEDEFAULT,
                        CW_USEDEFAULT, min(px(1220), GetSystemMetrics(SM_CXSCREEN)),
                        min(px(790), GetSystemMetrics(SM_CYSCREEN) - px(60)), NULL, NULL, cls.hInstance, NULL);
    if (!win)
        return 0;
    FrameLayout frame;
    measureFrame(&frame);
    tabs = child(frame.tabs, WC_TABCONTROLW, TCS_SINGLELINE | TCS_FIXEDWIDTH | TCS_FOCUSNEVER, 10, L"");
    side = child(frame.side, L"LISTBOX", LBS_NOTIFY | LBS_OWNERDRAWFIXED | LBS_HASSTRINGS | LBS_NOINTEGRALHEIGHT | WS_VSCROLL, 11,
                 L"");
    SendMessageW(side, LB_SETITEMHEIGHT, 0, px(36));
    for (int i = 0; i < 18; i++)
        buttons[i] = child(frame.buttons[i], L"BUTTON", BS_OWNERDRAW, 100 + i, labels(i));
    addr = child(frame.addr, L"EDIT", ES_AUTOHSCROLL | 0, 12, L"");
    filter = child(frame.filter, L"EDIT", ES_AUTOHSCROLL | 0, 13, L"");
    SendMessageW(addr, EM_SETMARGINS, EC_LEFTMARGIN, px(7));
    SendMessageW(filter, EM_SETMARGINS, EC_LEFTMARGIN, px(7));
    SendMessageW(filter, EM_SETLIMITTEXT, ARRAYSIZE(query)-1, 0);
    SendMessageW(filter, EM_SETCUEBANNER, TRUE, (LPARAM)UI(286));
    list = child(frame.list, WC_LISTVIEWW, LVS_REPORT | LVS_OWNERDATA | LVS_SHOWSELALWAYS | LVS_EDITLABELS, 14, L"");
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER | LVS_EX_HEADERDRAGDROP);
    if(night || appearance>2) {
        // Buttons and tabs are painted by Veyndir. Theme only native controls.
        DwmSetWindowAttribute(win,20,&night,sizeof night);
        themeChild(side,0);
        themeChild(addr,0);
        themeChild(filter,0);
        themeChild(list,0);
    }
    else SetWindowTheme(list,L"Explorer",NULL);
    addListIcons(list);
    WCHAR *names[] = {UI(205), UI(289), UI(206), UI(290), UI(291)};
    int widths[] = {355, 118, 100, 158, 124};
    for (int i = 0; i < 5; i++)
    {
        LVCOLUMNW c = {.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT,
                       .fmt = i == 1 ? LVCFMT_RIGHT : LVCFMT_LEFT,
                       .cx = i ? px(widths[i]) : max(px(194),frame.width-px(198)-px(550)),
                       .pszText = names[i]};
        ListView_InsertColumn(list, i, &c);
    }
    status = child(frame.status, L"STATIC", SS_LEFT, 15, L"");
    if(vDialog)vPick = child(frame.vPick, L"BUTTON",BS_DEFPUSHBUTTON,231,UI(292));
    setupDesign(frame.pathBar);
    if(vDesktop){
        vDesktopBounds();
        ShowWindow(win,SW_SHOWNOACTIVATE);
        if(!RegisterHotKey(win,9,MOD_CONTROL|MOD_ALT|MOD_NOREPEAT,'D'))
            issue(UI(293));
    }else ShowWindow(win, SW_SHOWNORMAL);
#if defined(VEYNDIR_TEST) || defined(VEYNDIR_SHOTS)
    bench = 1;
    SetTimer(win, 4, 50, NULL);
#else
    if(!vDesktop && !vDialog && !prefNumber(L"WelcomeSeen") && !GetEnvironmentVariableW(L"VEYNDIR_NO_WELCOME",NULL,0)) SetTimer(win,88,250,NULL);
#endif
    WCHAR home[MAX_PATH];
    GetEnvironmentVariableW(L"USERPROFILE", home, MAX_PATH);
    place(UI(604), home);
    if(!SetTimer(win,7,30,NULL)) loadPlaces();
    SetTimer(win, 1, 250, NULL);
    return vDesktop?3:1;
}
int lx_event(void)
{
    if (bench)
        diagnostics();
    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0)
    {
        if (m.message == WM_MOUSEMOVE) ensureTips(m.hwnd);
        if (qp && qKey(&m))
            continue;
        if (previewWindow && previewKey(&m))
            continue;
        if (!previewWindow && !qp && dualKey(&m)) continue;
        if (m.message == WM_MBUTTONUP && m.hwnd == tabs)
        {
            TCHITTESTINFO hit = {.pt = m.pt};
            ScreenToClient(tabs, &hit.pt);
            int idx = TabCtrl_HitTest(tabs, &hit);
            if (idx >= 0)
            {
                post(21);
                return 1000 + idx;
            }
            continue;
        }
        if (m.message == WM_MBUTTONUP && m.hwnd == list)
        {
            LVHITTESTINFO hit = {.pt = m.pt};
            ScreenToClient(list, &hit.pt);
            int idx = ListView_HitTest(list, &hit);
            if (idx >= 0 && idx < visible && (view[idx]->attr & DIR))
            {
                ListView_SetItemState(list, -1, 0, LVIS_SELECTED);
                ListView_SetItemState(list, idx, LVIS_SELECTED, LVIS_SELECTED);
                return 22;
            }
            continue;
        }
        if (m.message == WM_KEYDOWN && m.wParam == VK_F6 && GetFocus() == list)
            ShowWindow(pathBar, SW_HIDE);
        if (m.message == CMD)
            return (int)m.wParam;
        if (m.message == WM_MOUSEWHEEL && gallery && (thumbFlags & 32) &&
            (GET_KEYSTATE_WPARAM(m.wParam) & MK_CONTROL) && (m.hwnd == list || m.hwnd == win))
        {
            static int remainder;
            remainder += GET_WHEEL_DELTA_WPARAM(m.wParam) * 10;
            galleryZoom(galZoom + remainder / WHEEL_DELTA);
            remainder %= WHEEL_DELTA;
            continue;
        }
        if (m.message == WM_XBUTTONUP)
            return GET_XBUTTON_WPARAM(m.wParam) == XBUTTON1 ? 1 : 2;
        if ((m.message == WM_KEYDOWN || m.message == WM_SYSKEYDOWN) && !ListView_GetEditControl(list))
        {
            int k = (int)m.wParam, ctrl = GetKeyState(VK_CONTROL) < 0, alt = GetKeyState(VK_MENU) < 0,
                shift = GetKeyState(VK_SHIFT) < 0;
            if (ctrl && k == 'P')
                return 70;
            if (ctrl && k == VK_SPACE)
            {
                if (m.lParam & (1L << 30))
                    continue;
                return shift ? 72 : 71;
            }
            if (ctrl && k == 'G')
                return 50;
            if (ctrl && alt && k == 'T')
                return 53;
            if (ctrl && shift && k == 'T')
                return 26;
            if (ctrl && k >= '1' && k <= '9')
                return 1000 + k - '1';
            if (ctrl && k == VK_TAB && shift)
                return 27;
            if (ctrl && shift && k == 'F')
                return 47;
            if (ctrl && !shift && k == 'N')
                return 49;
            if(k==VK_F9) return 80;
            if(k==VK_F8) return 81;
            if(k==VK_F7) return 82;
            if(ctrl && k==VK_F2) return 83;
            if(ctrl && alt && k=='F') return 84;
            if (k == VK_F3)
            {
                focusEdit(filter);
                continue;
            }
            if (k == VK_F6)
            {
                if (m.hwnd == addr)
                    focusEdit(filter);
                else if (m.hwnd == filter)
                    SetFocus(list);
                else
                    focusEdit(addr);
                continue;
            }
            if (ctrl && k == 'L')
            {
                focusEdit(addr);
                continue;
            }
            if (ctrl && k == 'F')
            {
                focusEdit(filter);
                continue;
            }
            if (ctrl && k == 'T')
                return 20;
            if (ctrl && k == 'W')
                return 21;
            if (ctrl && k == VK_TAB)
                return 23;
            if (ctrl && k == 'D')
                return 46;
            if (alt && k == VK_LEFT)
                return 1;
            if (alt && k == VK_RIGHT)
                return 2;
            if (alt && k == VK_UP)
                return 3;
            if (k == VK_F5)
                return 4;
            if (k == VK_F1)
                return 48;
            if (k == VK_ESCAPE)
            {
                if (searchMode)
                    return 4;
                SetWindowTextW(filter, L"");
                SetWindowTextW(addr, cwd);
                SetFocus(list);
                continue;
            }
            if (m.hwnd == addr || m.hwnd == filter)
            {
                if (k == VK_RETURN)
                {
                    if (m.hwnd == addr)
                        return 6;
                    SetFocus(list);
                    if (visible)
                        ListView_SetItemState(list, 0, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
                    continue;
                }
                if (ctrl && k == 'A')
                {
                    if(loading){SetWindowTextW(status,UI(295));continue;}
                    focusEdit(m.hwnd);
                    continue;
                }
            }
            else
            {
                if (k == VK_SPACE)
                {
                    if (m.lParam & (1L << 30))
                        continue;
                    return 51;
                }
                if (ctrl && k == 'Z')
                    return 52;
                if (k == VK_RETURN)
                    return alt ? 38 : ctrl ? 22 : 5;
                if (k == VK_BACK)
                    return 3;
                if (k == VK_F2)
                    return 32;
                if (k == VK_DELETE)
                    return 36;
                if (ctrl && k == 'A')
                {
                    if(loading){SetWindowTextW(status,UI(295));continue;}
                    ListView_SetItemState(list, -1, LVIS_SELECTED, LVIS_SELECTED);
                    continue;
                }
                if (ctrl && k == 'C')
                    return shift ? 37 : 33;
                if (ctrl && k == 'X')
                    return 34;
                if (ctrl && k == 'V')
                    return 35;
                if (ctrl && shift && k == 'N')
                    return 30;
                if (ctrl && k == 'H')
                    return 24;
            }
        }
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    stopListing();
    resetJobs();
    rxFilter(L"");
    return 0;
}

#ifdef VEYNDIR_SHOTS
#include "shots.h"
#elif defined(VEYNDIR_TEST)
#include <psapi.h>
#include <stdio.h>
static void diagnostics(void)
{
    static int phase;
    if (!phase)
    {
        UpdateWindow(list);
        FILETIME create, exit, kernel, user, now;
        GetProcessTimes(GetCurrentProcess(), &create, &exit, &kernel, &user);
        GetSystemTimePreciseAsFileTime(&now);
        FILE *f = fopen("probe.log", "a");
        if (!f)
            return;
        fprintf(f, "%llu ms, count %d\n",
                (((U)now.dwHighDateTime << 32) + now.dwLowDateTime - ((U)create.dwHighDateTime << 32) -
                 create.dwLowDateTime) /
                    10000,
                count);
        fclose(f);
        phase++;
        return;
    }
    if (pending || searchMode == 1)
        return;
    if (phase++ < 12)
        return;
    PROCESS_MEMORY_COUNTERS_EX pm = {.cb = sizeof pm};
    K32GetProcessMemoryInfo(GetCurrentProcess(), (PROCESS_MEMORY_COUNTERS *)&pm, sizeof pm);
    FILE *f = fopen("probe.log", "a");
    if (!f)
        return;
    fprintf(f, "private %llu working %llu\n", pm.PrivateUsage, pm.WorkingSetSize);
    if (!searchMode)
        fprintf(f, "filter pass %d\n", lx_threshold(L">1MiB", 5) == 1048577);
    for (int i = 0; i < count; i++)
        if (rows[i]->attr & DIR)
            fprintf(f, "folder bytes %llu state %d\n", rows[i]->bytes, rows[i]->state);
    fclose(f);
    RECT r;
    GetClientRect(win, &r);
    int w = r.right, h = r.bottom;
    HDC src = GetDC(win), dc = CreateCompatibleDC(src);
    BITMAPINFO bi = {0};
    bi.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), w, -h, 1, 32, BI_RGB};
    void *bits = NULL;
    HBITMAP bmp = CreateDIBSection(src, &bi, DIB_RGB_COLORS, &bits, NULL, 0);
    HGDIOBJ old = SelectObject(dc, bmp);
    SendMessageW(win, WM_PRINT, (WPARAM)dc, PRF_CLIENT | PRF_CHILDREN | PRF_ERASEBKGND);
    GdiFlush();
    f = fopen("probe.bmp", "wb");
    BITMAPFILEHEADER hdr = {0x4d42, 54 + w * h * 4, 0, 0, 54};
    fwrite(&hdr, 14, 1, f);
    fwrite(&bi.bmiHeader, 40, 1, f);
    fwrite(bits, w * h * 4, 1, f);
    fclose(f);
    SelectObject(dc, old);
    DeleteObject(bmp);
    DeleteDC(dc);
    ReleaseDC(win, src);
    if (!searchMode)
    {
        SetWindowTextW(filter, L"ext:bin");
        searchTree();
        return;
    }
    if (searchMode == 1)
        return;
    f = fopen("probe.log", "a");
    fprintf(f, "search hits %d, sum %llu\n", visible, visible == 2 ? view[0]->bytes + view[1]->bytes : 0);
    fclose(f);
    KillTimer(win, 4);
    PostQuitMessage(0);
}
#else
static void diagnostics(void)
{
}
#endif
