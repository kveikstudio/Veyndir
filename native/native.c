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
#define VEYNDIR_BLOOD 1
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
static U threshold, largest;
static int filterKind;
extern int lx_filter_kind(const WCHAR *,size_t);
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
extern int lx_join(WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t);
static HRESULT join(WCHAR *out, const WCHAR *dir, const WCHAR *leaf)
{
    return lx_join(out,N,dir,wcslen(dir),leaf,wcslen(leaf)) ? S_OK : E_INVALIDARG;
}
static U bytes(const WIN32_FIND_DATAW *d)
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
extern int lx_size_parts(U,U *,unsigned *);
static void pretty(U size, WCHAR *s)
{
    static const WCHAR *units[] = {L"B", L"KiB", L"MiB", L"GiB", L"TiB", L"PiB", L"EiB"};
    U whole;
    unsigned digit;
    int i=lx_size_parts(size,&whole,&digit);
    if(!i) StringCchPrintfW(s,48,L"%llu B",whole);
    else StringCchPrintfW(s,48,L"%llu,%u %s",whole,digit,units[i]);
}
enum DialogMode { D_RAW, D_STANDARD, D_CONFLICT, D_SEARCH, D_PASSWORD, D_BROWSER, D_SHELF, D_TOUR };
extern void lx_dialog(int,HWND,HWND,void *);
#include "files/archive.h"
#include "files/archivebrowser.h"
#include "media/office.h"
#include "media/pdf.h"
typedef struct { int width, height, swap, transform; } RasterPlan;
extern int lx_raster_plan(int, int, int, int, int, int, RasterPlan *);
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
    int byExtension;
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
_Static_assert(FIND_FIRST_EX_ON_DISK_ENTRIES_ONLY==4 && FIND_FIRST_EX_LARGE_FETCH==2,"Blood directory flags");
static volatile LONG generation;
static int nextRow, dirty;
extern U lx_measure(Job *,WCHAR *,size_t,int,int,const WCHAR *,size_t,U);
static U measureJob(Job *j)
{
    int mode=!j->hits ? 0 : j->byExtension ? 2 : j->regex ? 3 : 1;
    return lx_measure(j,j->path,N,mode,j->hidden,j->term,ARRAYSIZE(j->term),j->limit);
}
int lx_search_regex(Job *j,const WCHAR *name){return rxMatch(j->regex,name);}
int lx_stale(Job *j)
{
    return j->generation != generation || j->found >= 4096;
}
void lx_collect(Job *j,const WIN32_FIND_DATAW *d,const WCHAR *parent,size_t length,int type)
{
    const WCHAR *name = d->cFileName;
    int n = (int)length - 1 - j->offset;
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
        StringCchPrintfW(r->name, len, L"%s\\%s", parent + j->offset + 1, name);
    else
        StringCchCopyW(r->name, len, name);
    j->hits[j->found++] = r;
}
void lx_partial(Job *j)
{
    j->partial = 1;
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
extern int lx_view_summary(U *);
extern int lx_view_status(int,int,int,int,int,int);
extern int lx_view_build(Row **,size_t,Row **,size_t,U,U,int,int,int,U,int,int,U *);
int lx_view_selected(int after,U *value,int *state)
{
    int i=ListView_GetNextItem(list,after,LVNI_SELECTED);
    if(i<0 || i>=visible) return -1;
    *value=view[i]->bytes;
    *state=view[i]->state;
    return i;
}
static void summary(void)
{
    WCHAR info[512],sz[48],extra[100]=L"";
    int id=lx_view_status(searchMode,rxInvalid,loading,listingError,pending,flags);
    if(searchMode) fmt(info,UI(233),UI(id),visible,partialSearch?UI(236):L"");
    else if(id==750) cp(info,UI(id));
    else {
        int n=ListView_GetSelectedCount(list);
        if(n){
            U sum;
            int unknown=lx_view_summary(&sum);
            pretty(sum,sz);
            fmt(extra,UI(226),n,unknown?L"≥ ":L"",sz);
        }
        fmt(info,UI(227),visible,extra,UI(id));
    }
    SetWindowTextW(status,info);
}
U lx_view_info(Row *row,DWORD *attr,int *state)
{
    *attr=row->attr;
    *state=row->state;
    return row->bytes;
}
int lx_view_order(Row *a,Row *b){return compare(&a,&b);}
int lx_view_text(Row *r,int mode)
{
    switch(mode){
    case 1:return !lstrcmpiW(kind(r),query+4);
    case 4:return tagsMatches(r);
    case 6:return rxMatch(rxLocal,r->name);
    default:return StrStrIW(r->name,query)!=NULL;
    }
}
static void buildView(int first,int finalPage)
{
    if(!count){visible=0;largest=0;return;}
    int n=lx_view_build(rows,count,view,count,first,visible,filterKind,searchMode,
                        rxInvalid?-1:!!rxLocal,threshold,query[0]=='>',finalPage,&largest);
    visible=n<0?-n:n;
    if(n<0) qsort(view,visible,sizeof *view,compare);
}
static void rebuild(void)
{
    galleryReset();
    quiet = 1;
    ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    visible = 0;
    GetWindowTextW(filter, query, 512);
    size_t units = wcslen(query);
    threshold = lx_threshold(query,units);
    filterKind = lx_filter_kind(query,units);
    rxFilter(searchMode ? L"" : query);
    buildView(0,1);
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
extern HANDLE lx_listing_open(const WCHAR *,size_t,WIN32_FIND_DATAW *,size_t);
extern int lx_read_page(HWND,HANDLE,WIN32_FIND_DATAW *,size_t,int,int,int);
int lx_listing_cloud(const WIN32_FIND_DATAW *d){return cloudState(d);}
typedef struct { Row **rows,**view; int count,capacity,pending,padding; } ListingRows;
_Static_assert(sizeof(ListingRows)==32 && sizeof(Row)==32 && offsetof(Row,time)==8 &&
    offsetof(Row,name)==28 && sizeof(WIN32_FIND_DATAW)==592,"Blood row storage ABI");
void lx_rows_borrow(ListingRows *out){*out=(ListingRows){rows,view,count,cap,pending,0};}
void lx_rows_commit(const ListingRows *s)
{
    rows=s->rows;view=s->view;count=s->count;cap=s->capacity;pending=s->pending;
}
extern void lx_rows_free(Row **,Row **,int);
static void readPage(int limit)
{
    if(listing==INVALID_HANDLE_VALUE) return;
    int status=lx_read_page(win,listing,&entry,sizeof entry/sizeof(WCHAR),limit,flags,listingLocal);
    if(status>0){loading=1;return;}
    if(status<0) listingError=1;
    stopListing();
}
static void moreRows(void)
{
    if(!loading || ((busy || !IsWindowEnabled(win)) && !usageWindow) || previewWindow || ListView_GetEditControl(list)) return;
    int first=count;
    readPage(4096);
    if(loading) {
        buildView(first,0);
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
void lx_nav_failed(void){issue(UI(239));SetWindowTextW(addr,cwd);}
HWND lx_nav_reset(void)
{
    previewClose();
    galleryReset();
    stopListing();
    resetJobs();
    nextRow = pending = 0;
    quiet = 1;
    return win;
}
void lx_nav_install(const WCHAR *path,int options)
{
    change=NULL;
    visible = 0;
    lx_rows_free(rows,view,count);
    rows = view = NULL;
    count = cap = 0;
    tagsReset();
    cp(cwd, path);
    qRemember(path);
    flags = options & 3;
    SetWindowTextW(addr, path);
    pathSync();
    searchMode = 0;
    InvalidateRect(buttons[12], NULL, TRUE);
    WCHAR title[600];
    fmt(title, L"%s  —  Veyndir%s", PathFindFileNameW(path),vDialog?UI(241):vDesktop?UI(242):L"");
    SetWindowTextW(win, title);
}
void lx_nav_page(HANDLE h,const WIN32_FIND_DATAW *data,int local,int force)
{
    listing=h;
    if(h!=INVALID_HANDLE_VALUE) entry=*data;
    listingLocal=local;
    listingForce=force;
    listingError=0;
    readPage(4096);
}
void lx_nav_reuse(int force){reuseSizes(force);}
void lx_nav_schedule(void){schedule();}
void lx_nav_sidebar(const WCHAR *path,HANDLE watch)
{
    change=watch;
    for (int i = 0; i < placeCount; i++)
        if (!lstrcmpiW(path, places[i]))
        {
            SendMessageW(side, LB_SETCURSEL, i, 0);
            break;
        }
        else
            SendMessageW(side, LB_SETCURSEL, -1, 0);
}
int lx_nav_select(const WCHAR *highlight)
{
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
    return dropReady;
}
void lx_nav_unregistered(void){dropReady=0;}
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
    j->byExtension = filterKind == 1;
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
int lx_folder_name(int k,WCHAR *path)
{
    if (k == 1) cp(editName, UI(110));
    else fmt(editName, UI(258), k);
    return SUCCEEDED(join(path,cwd,editName));
}
void lx_folder_created(const WCHAR *path)
{
    rememberNew(path);
    SetWindowTextW(filter, L"");
    post(4);
}
void lx_create_error(void)
{
    *editName = 0;
    issue(UI(259));
}

int lx_ui_searching(void) { return searchMode; }
int lx_ui_multiple_rows(void) { return ListView_GetSelectedCount(list)>1; }
int lx_ui_current_row(void) { int i=selected();return i>=0 && i<visible ? i : -1; }
void lx_ui_alert_user(int value) { issue(UI(value)); }
void lx_ui_set_status(int value) { SetWindowTextW(status,UI(value)); }
void lx_ui_thumb_options(int value) { thumbSetting(value); }
void lx_ui_use_tools(int value) { toolsAction(value); }
void lx_ui_use_tag(int value) { tagsAction(value); }
void lx_ui_theme_options(int value) { themeAction(value); }
void lx_ui_save_theme(int value) { themeSave(value); }
void lx_ui_show_welcome(void) { welcome(); }
void lx_ui_save_language(int value) { languageSave(win,value); }
void lx_ui_show_gallery(int value) { galleryMode(value);layout();InvalidateRect(buttons[15],NULL,TRUE);SetFocus(list); }
void lx_ui_open_quick(void) { qOpen(); }
void lx_ui_stage_files(void) { shelfAdd(); }
void lx_ui_show_shelf(void) { shelfOpen(); }
void lx_ui_show_preview(void) { previewOpen(); }
void lx_ui_open_terminal(void) { terminalHere(cwd); }
void lx_ui_show_folders(void) { folderMenu(); }
void lx_ui_show_extras(void) { extraMenu(); }
void lx_ui_edit_address(void) { focusEdit(addr); }
void lx_ui_undo_last_batch(void) { undoLast();InvalidateRect(buttons[8],NULL,TRUE); }
void lx_ui_new_window(void) {
        WCHAR exe[N], arg[N];
        DWORD n = GetModuleFileNameW(NULL, exe, N);
        if (n && n < N && SUCCEEDED(fmt(arg, L"\"%s%s\"", cwd, cwd[wcslen(cwd) - 1] == '\\' ? L"\\" : L"")))
            ShellExecuteW(win, L"open", exe, arg, NULL, SW_SHOWNORMAL);
}
void lx_ui_reveal_item(int value) {
    WCHAR full[N];
    if(FAILED(join(full,cwd,view[value]->name)))return;
    PIDLIST_ABSOLUTE pid=ILCreateFromPathW(full);
    if(pid){
        SHOpenFolderAndSelectItems(pid,0,NULL,0);
        ILFree(pid);
    }
}
void lx_ui_pack_files(void) { archiveCreate(); }
int lx_ui_selected_folder(int value) { return !!(view[value]->attr & DIR); }
void lx_ui_terminal_at(int value) { WCHAR path[N];if(SUCCEEDED(join(path,cwd,view[value]->name)))terminalHere(path); }
void lx_ui_unpack_file(int value) { WCHAR path[N];if(SUCCEEDED(join(path,cwd,view[value]->name)) && archiveType(path))archiveExtract(path); }
void lx_ui_search_tree(void) { searchTree(); }
void lx_ui_shell_menu(void) { shell(NULL); }
void lx_ui_edit_name_at(int value) { ListView_EditLabel(list,value); }
void lx_ui_shell_copy(void) { shell("copy"); }
void lx_ui_shell_cut(void) { shell("cut"); }
void lx_ui_transfer_files(int value) { mainSelection(value); }
void lx_ui_properties(void) { shell("properties"); }
void lx_ui_explore_here(void) { ShellExecuteW(win,L"explore",cwd,NULL,NULL,SW_SHOWNORMAL); }
void lx_ui_drag_files(void) { busy=1;shell("drag");busy=0; }
void lx_ui_pin_here(void) { togglePin(); }
void lx_ui_show_help(void) { MessageBoxW(win,UI(261),UI(262),MB_OK); }
HWND lx_address(void){return addr;}
int lx_seed(int code,WCHAR *out,size_t cap)
{
    if(cap!=N)return 0;
    switch(code){
    case 0:{
        if(vDesktop && SUCCEEDED(SHGetFolderPathW(NULL,CSIDL_DESKTOPDIRECTORY,NULL,0,out)))return 1;
        if(vDesktop || vDialog)return SUCCEEDED(StringCchCopyW(out,cap,places[0]));
        int n=0;
        WCHAR **v=CommandLineToArgvW(GetCommandLineW(),&n);
        if(v && n>1){
            BOOL ok=SUCCEEDED(StringCchCopyW(out,cap,v[1]));
            LocalFree(v);
            return ok;
        }
        LocalFree(v);
        DWORD len=GetEnvironmentVariableW(L"USERPROFILE",out,N);
        return len && len<cap;
    }
    case 10:return SUCCEEDED(StringCchCopyW(out,cap,places[0]));
    case 3:return SUCCEEDED(StringCchCopyW(out,cap,cwd));
    case 8:case 28:return SUCCEEDED(StringCchCopyW(out,cap,crumbTarget));
    case 7:{
        int k=(int)SendMessageW(side,LB_GETCURSEL,0,0);
        return k>=0 && k<placeCount && SUCCEEDED(StringCchCopyW(out,cap,places[k]));
    }
    case 5:case 22:{
        int i=selected();
        if(i<0 || i>=visible || FAILED(join(out,cwd,view[i]->name)))return 0;
        return (view[i]->attr&DIR)?1:2;
    }
    default:return 0;
    }
}
void lx_open_file(const WCHAR *path)
{
    if(vDialog)vTransfer();
    else if(archiveType(path))archiveBrowse(path);
    else if((INT_PTR)ShellExecuteW(win,L"open",path,NULL,cwd,SW_SHOWNORMAL)<=32)issue(UI(264));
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

// Borrowed state is valid until the synchronous modal loop returns.
int lx_dialog_done(const int *state) { return state && *state; }
void lx_browser_action(ArBrowser *browser,int command) { abAction(browser,command); }
int lx_dialog_shelf(int command)
{
    if (command != -1) return shelfDispatch(command);
    ListView_SetItemState(shelfList,-1,LVIS_SELECTED,LVIS_SELECTED);
    return 1;
}
int lx_tour_state(Tour *t,int *selected,int *matches)
{
    *selected=t->selected;
    *matches=t->matches;
    return t->page;
}
void lx_tour_select(Tour *t,int index)
{
    t->selected=index;
    for(int i=0;i<t->matches;i++) InvalidateRect(t->button[i],NULL,FALSE);
    SetFocus(t->edit);
}
void lx_tour_action(Tour *t,int command)
{
    if(command>=0) tourAction(t,command);
    else {t->preview=!t->preview;InvalidateRect(t->h,NULL,FALSE);}
}
static void toolsAction(int code)
{
    switch(code){
    case 210: duplicatesOpen(); break;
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
extern int lx_rename_single(const WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t);
void lx_remember_rename(const WCHAR *from,const WCHAR *to){rememberRename(from,to);}
static void renameItem(NMLVDISPINFOW *info)
{
    int i=info->item.iItem;
    WCHAR *name=info->item.pszText;
    if(!name || !*name || i<0 || i>=visible)return;
    const WCHAR *old=view[i]->name;
    if(lx_rename_single(cwd,wcslen(cwd),old,wcslen(old),name,wcslen(name)))post(4);
    else issue(UI(269));
}

typedef struct {
    HWND list,tabs,address,filter,side,status,pick,bar;
    HANDLE watch;
    Row **rows;
    int visible,desktop,search,quiet,theme,bench,busy,dirty,pending,loading,first,resort;
} MainState;
_Static_assert(sizeof(MainState)==128 && offsetof(MINMAXINFO,ptMinTrackSize)==24 &&
    offsetof(NMLVFINDITEMW,iStart)==24 && offsetof(NMLVFINDITEMW,lvfi)==32 &&
    offsetof(LVFINDINFOW,psz)==8 && offsetof(NMLISTVIEW,iSubItem)==28 &&
    TCN_SELCHANGE==0xfffffdd9 && LVN_ODFINDITEMW==0xffffff4d && LVN_ODSTATECHANGED==0xffffff8d &&
    LVN_BEGINLABELEDITW==0xffffff51 && LVN_ENDLABELEDITW==0xffffff50 &&
    LVN_COLUMNCLICK==0xffffff94 && LVN_BEGINDRAG==0xffffff93,"Blood main window ABI");
extern LRESULT CALLBACK lx_win_main(HWND,UINT,WPARAM,LPARAM);
void lx_main_state(MainState *s)
{
    *s=(MainState){list,tabs,addr,filter,side,status,vPick,pathBar,change,view,
        visible,vDesktop,searchMode,quiet,!appearance||themeAccent==1,bench,busy||previewWindow,
        dirty,pending,loading,generation==1,column==1||threshold};
}
void lx_main_refresh(void){themeRefresh();}
void lx_main_bounds(void){if(win)vDesktopBounds();}
void lx_main_resize(void){layout();}
int lx_main_quit(void)
{
    if(archiveRunning()){issue(UI(270));return 0;}
    qClose();
    previewClose();
    return 1;
}
void lx_main_base(HWND h,HDC dc){paintBase(h,dc);}
void lx_main_draw(DRAWITEMSTRUCT *d){draw(d);}
void lx_main_transfer(void){vTransfer();}
void lx_main_path(void){pathClick();}
void lx_main_sync(void){pathSync();}
void lx_main_rebuild(void){rebuild();}
LRESULT lx_main_custom(NMHDR *n){return gallery?galleryNotify(n):detailNotify(n);}
void lx_main_cell(NMLVDISPINFOW *data){cell(data);}
void lx_main_rename(NMLVDISPINFOW *data){renameItem(data);}
LRESULT lx_main_peek(QPeek *data){return qReceive(data);}
LRESULT lx_main_tile(void *data){return galleryReady(data);}
void lx_main_archive(void *data){finishArchive(data);}
void lx_main_welcome(void){welcome();}
void lx_main_places(void){loadPlaces();}
void lx_main_more(void){moreRows();}
void lx_main_sizes(void){reuseSizes(0);schedule();}
void lx_main_register(void){registerFolder();}
void lx_main_diagnostics(void){diagnostics();}
void lx_main_summary(void){summary();}
void lx_main_clean(void){dirty=0;}
void lx_main_changed(void){refreshChangedSizes();}
void lx_main_ready(Job *j)
{
    if (j->hits && j->generation == generation)
    {
        ListView_SetItemCount(list, 0);
        lx_rows_free(rows,view,count);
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
}
static void place(const WCHAR *name, const WCHAR *path)
{
    if (!path || !*path || placeCount >= ARRAYSIZE(places))
        return;
    cp(places[placeCount], path);
    placeCount++;
    SendMessageW(side, LB_ADDSTRING, 0, (LPARAM)name);
}
extern void lx_places(void);
extern void lx_pins_load(const WCHAR *,size_t);
extern int lx_pins_apply(const WCHAR *,size_t,const WCHAR *,size_t,int,int,int,UINT *,UINT *,int *);
extern int lx_pin_notice(int,int,int,int);
void lx_place_known(int index)
{
    const KNOWNFOLDERID *keys[] = {&FOLDERID_Desktop,  &FOLDERID_Downloads, &FOLDERID_Documents,
                                   &FOLDERID_Pictures, &FOLDERID_Music,     &FOLDERID_Videos};
    WCHAR *path = NULL;
    if (SUCCEEDED(SHGetKnownFolderPath(keys[index], KF_FLAG_DONT_VERIFY, NULL, &path)))
    {
        place(UI(276 + index), path);
        CoTaskMemFree(path);
    }
}
void lx_place_drive(const WCHAR *path)
{
    WCHAR label[32];
    fmt(label, UI(282), path[0]);
    place(label, path);
}
void lx_pin_add(const WCHAR *path)
{
    WCHAR label[320];
    fmt(label, L"★   %s", PathFindFileNameW(path));
    place(label, path);
}
static void pins(void)
{
    while (placeCount > basePlaces)
        SendMessageW(side, LB_DELETESTRING, --placeCount, 0);
    lx_pins_load(pinFile, wcslen(pinFile)+1);
}
int lx_pin_save(const WCHAR *section,const WCHAR *key,const WCHAR *path,const WCHAR *file,int remove)
{
    return WritePrivateProfileStringW(section,key,remove ? NULL : path,file);
}
static int applyPins(const WCHAR (*paths)[MAX_PATH],int n,UINT *duplicates,UINT *overflow,int *last)
{
    if(!*pinFile || n <= 0 || n > 10 || (!paths && n != 1)) return 0;
    return lx_pins_apply(pinFile,wcslen(pinFile)+1,paths ? paths[0] : cwd,(size_t)n*MAX_PATH,
                         n,(int)ARRAYSIZE(places)-basePlaces,!paths,duplicates,overflow,last);
}
static void togglePin(void)
{
    if(!basePlaces) loadPlaces();
    if(!*pinFile || wcslen(cwd)>=MAX_PATH){ issue(UI(273)); return; }
    UINT duplicates=0,overflow=0;
    int last=-1;
    if(applyPins(NULL,1,&duplicates,&overflow,&last)) pins();
    else issue(overflow?UI(274):UI(275));
}
#include "windows/pindrop.h"
static void loadPlaces(void)
{
    if(basePlaces) return;
    SendMessageW(side,WM_SETREDRAW,FALSE,0);
    lx_places();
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
_Static_assert((ICC_LISTVIEW_CLASSES|ICC_TAB_CLASSES|ICC_STANDARD_CLASSES)==0x4009 &&
    (TCS_SINGLELINE|TCS_FIXEDWIDTH|TCS_FOCUSNEVER)==0x8400 &&
    (LBS_NOTIFY|LBS_OWNERDRAWFIXED|LBS_HASSTRINGS|LBS_NOINTEGRALHEIGHT|WS_VSCROLL)==0x200151 &&
    (LVS_REPORT|LVS_OWNERDATA|LVS_SHOWSELALWAYS|LVS_EDITLABELS)==0x1209 &&
    (LVS_EX_FULLROWSELECT|LVS_EX_DOUBLEBUFFER|LVS_EX_HEADERDRAGDROP)==0x10030 &&
    LB_SETITEMHEIGHT==0x1a0 && EM_SETMARGINS==0xd3,"Blood startup ABI");
extern int lx_main_initialize(void);
extern HWND lx_main_create(WNDPROC,const WCHAR *,const WCHAR *,HICON,int,int);
extern int lx_main_children(HWND,HFONT,int,int,const WCHAR *const *,size_t,const WCHAR *const *,size_t,HWND *,size_t);
int lx_start(void)
{
    thumbChild();
    languageInit();
    if(vMode())return 2;
    exposeCloudMetadata();
    dpi=lx_main_initialize();
    initDesign();
    themeInit();
    thumbSettingsInit();
    win=lx_main_create(lx_win_main,vDesktop?vDeskClass:L"VeyndirFiles",L"Veyndir",vIcon(),vDesktop,dpi);
    if(!win)return 0;
    const WCHAR *classes[]={WC_TABCONTROLW,L"LISTBOX",L"BUTTON",L"EDIT",WC_LISTVIEWW,L"STATIC"};
    const WCHAR *titles[18];
    for(int i=0;i<18;i++)titles[i]=labels(i);
    HWND handles[26]={0};
    if(!lx_main_children(win,font,dpi,!!vDialog,classes,ARRAYSIZE(classes),titles,18,handles,26)){
        DestroyWindow(win);
        return 0;
    }
    tabs=handles[0];side=handles[1];addr=handles[2];pathBar=handles[3];
    filter=handles[4];list=handles[5];status=handles[6];vPick=handles[7];
    memcpy(buttons,handles+8,sizeof buttons);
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
    lx_frame_bind(tabs,lx_win_tabs,lx_win_hover,dpi,buttons,ARRAYSIZE(buttons));
    pathSync();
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
// The Blood message pump borrows each MSG until DispatchMessageW returns.
_Static_assert(sizeof(MSG) == 48 && offsetof(MSG, message) == 8 &&
               offsetof(MSG, wParam) == 16 && offsetof(MSG, lParam) == 24 &&
               offsetof(MSG, pt) == 36, "MSG layout for Windows x64");

void lx_event_start(void) { if (bench) diagnostics(); }
int lx_event_filter(MSG *m)
{
    if (m->message == WM_MOUSEMOVE) ensureTips(m->hwnd);
    if (qp && qKey(m)) return 1;
    if (previewWindow && previewKey(m)) return 1;
    return !previewWindow && !qp && dualKey(m);
}
void lx_event_close(void) { post(21); }
int lx_event_zoom(HWND window)
{
    return gallery && (thumbFlags & 32) && (window == list || window == win) ? galZoom : 0;
}
void lx_event_scale(int zoom) { galleryZoom(zoom); }
void lx_event_reset_text(void){SetWindowTextW(filter,L"");SetWindowTextW(addr,cwd);}
void lx_event_wait_status(void){SetWindowTextW(status,UI(295));}
void lx_event_stop(void)
{
    stopListing();
    resetJobs();
    rxFilter(L"");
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
