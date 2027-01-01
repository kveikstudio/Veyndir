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

static U threshold, largest;
static int filterKind;
extern int lx_filter_kind(const WCHAR *,size_t);
static HANDLE change;
static int bench;
static int busy;
static void diagnostics(void);
static int dropReady;
extern void lx_folder_drop(void);
static void registerFolder(void){lx_folder_drop();}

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
extern int lx_compare_rows(Row *,Row *,int,int);
const WCHAR *lx_row_kind(Row *r){return kind(r);}
static int compare(const void *x,const void *y)
{
    return lx_compare_rows(*(Row *const *)x,*(Row *const *)y,column,descending);
}
extern int lx_view_summary(U *);
extern int lx_view_status(int,int,int,int,int,int);
extern int lx_view_build(Row **,size_t,Row **,size_t,U,U,int,int,int,U,int,int,int,int,U *);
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
                        rxInvalid?-1:!!rxLocal,threshold,query[0]=='>',finalPage,column,descending,&largest);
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
_Static_assert(sizeof(HDITEMW)==72 && offsetof(HDITEMW,fmt)==28,"Blood header item ABI");
HWND lx_list_column(int col,int desc){column=col;descending=desc;return list;}
void lx_list_quiet(int value){quiet=value;}
extern void lx_select_name(const WCHAR *,int);
#define selectName lx_select_name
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
int lx_list_page(int *first)
{
    if(!loading || ((busy || !IsWindowEnabled(win)) && !usageWindow) || previewWindow || ListView_GetEditControl(list))return -1;
    *first=count;
    readPage(4096);
    return loading;
}
int lx_list_extend(int first){buildView(first,0);return visible;}
void lx_list_sizes(void){reuseSizes(listingForce);}
void lx_list_finish(int keep)
{
    if(!keep && *deferredName)selectName(deferredName,deferredEdit);
    schedule();
}
extern void lx_list_more(void);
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
extern void lx_shell_command(const char *);
extern void lx_tree_command(void);
static void shell(const char *verb){lx_shell_command(verb);}
static void searchTree(void){lx_tree_command();}
typedef struct {
    HWND owner,list,filter,button;
    WCHAR *cwd,*query;
    RxProgram *rx;
    U limit;
    int flags,extension,invalid,registered;
} ShellState;
void lx_shell_state(ShellState *s){
    *s=(ShellState){win,list,filter,buttons[12],cwd,query,rxLocal,threshold,flags,filterKind==1,rxInvalid,dropReady};
}
void lx_shell_registered(int ready){dropReady=ready;}
const IID *lx_shell_guid(int id){
    static const IID *const ids[]={&IID_IShellFolder,&IID_IDropTarget,&IID_IShellView,&IID_IDataObject,&IID_IContextMenu};
    return ids[id];
}
WCHAR *lx_shell_row(int index){return index>=0 && index<visible?view[index]->name:NULL;}
int lx_shell_archive(const WCHAR *name){return archiveType(name);}
void lx_shell_tags(HMENU menu){tagsShellMenu(menu);}
int lx_shell_tag_query(void){return tagsQuery(query);}
_Static_assert(sizeof(CMINVOKECOMMANDINFO)==56 && offsetof(CMINVOKECOMMANDINFO,lpVerb)==16,"shell command ABI");
_Static_assert(sizeof(Job)==66632 && offsetof(Job,path)==24 && offsetof(Job,term)==65560 &&
    offsetof(Job,byExtension)==66584 && offsetof(Job,regex)==66592 && offsetof(Job,hits)==66600 &&
    offsetof(Job,offset)==66612 && offsetof(Job,hidden)==66616 && offsetof(Job,limit)==66624,"search job ABI");
void lx_tree_begin(Job *j){stopListing();j->generation=resetJobs();}
void lx_tree_reset(void){searchMode=1;partialSearch=pending=visible=dirty=0;}
int lx_tree_queue(Job *j){return submitJob(j);}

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
extern void lx_shell_window(int,int);
void lx_ui_new_window(void){lx_shell_window(0,0);}
void lx_ui_reveal_item(int value){lx_shell_window(1,value);}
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
void lx_ui_explore_here(void){lx_shell_window(2,0);}
void lx_ui_drag_files(void) { busy=1;shell("drag");busy=0; }
void lx_ui_pin_here(void) { togglePin(); }
void lx_ui_show_help(void) { MessageBoxW(win,UI(261),UI(262),MB_OK); }
HWND lx_address(void){return addr;}
int lx_special_start(void){return vDesktop?1:vDialog?2:0;}
const WCHAR *lx_path_source(int code)
{
    if(code==10)return places[0];
    if(code==3)return cwd;
    if(code==8||code==28)return crumbTarget;
    if(code!=7)return NULL;
    int k=(int)SendMessageW(side,LB_GETCURSEL,0,0);
    return k>=0 && k<placeCount?places[k]:NULL;
}
Row *lx_path_selected(void){int i=selected();return i>=0 && i<visible?view[i]:NULL;}
_Static_assert(sizeof(TCITEMW)==40 && offsetof(TCITEMW,pszText)==16,"Blood tab item ABI");
HWND lx_tabs_handle(void){return tabs;}
void lx_open_file(const WCHAR *path)
{
    if(vDialog)vTransfer();
    else if(archiveType(path))archiveBrowse(path);
    else if((INT_PTR)ShellExecuteW(win,L"open",path,NULL,cwd,SW_SHOWNORMAL)<=32)issue(UI(264));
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
_Static_assert(offsetof(NMLVDISPINFOW,item)==24 && offsetof(LVITEMW,iImage)==36 &&
    offsetof(Row,name)==28 && sizeof(Row)==32,"Blood list cell ABI");
int lx_cell_image(int i,int fallback){return gallery?galleryImage(i):fallback;}
const WCHAR *lx_cell_kind(Row *r){return kind(r);}
int lx_cell_estimate(Row *r,U *out){return sizeEstimate(r,out);}
extern int lx_rename_single(const WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t);
void lx_remember_rename(const WCHAR *from,const WCHAR *to){rememberRename(from,to);}
int lx_cell_rename(const WCHAR *old,const WCHAR *name)
{
    return lx_rename_single(cwd,wcslen(cwd),old,wcslen(old),name,wcslen(name));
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
LRESULT lx_main_peek(QPeek *data){return qReceive(data);}
LRESULT lx_main_tile(void *data){return galleryReady(data);}
void lx_main_archive(void *data){finishArchive(data);}
void lx_main_welcome(void){welcome();}
void lx_main_places(void){loadPlaces();}
void lx_main_more(void){lx_list_more();}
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
    if (!path || !*path || placeCount >= ARRAYSIZE(places)) return;
    cp(places[placeCount], path);
    placeCount++;
    SendMessageW(side, LB_ADDSTRING, 0, (LPARAM)name);
}
const KNOWNFOLDERID *lx_place_key(int index)
{
    static const KNOWNFOLDERID *const keys[] = {&FOLDERID_Desktop, &FOLDERID_Downloads,
        &FOLDERID_Documents, &FOLDERID_Pictures, &FOLDERID_Music, &FOLDERID_Videos};
    return keys[index];
}
void lx_place_known(int index,const WCHAR *path){place(UI(276+index),path);}
void lx_place_drive(const WCHAR *path)
{
    WCHAR label[32];
    fmt(label, UI(282), path[0]);
    place(label,path);
}
void lx_pin_add(const WCHAR *path)
{
    WCHAR label[320];
    fmt(label,L"★   %s",PathFindFileNameW(path));
    place(label,path);
}
int lx_places_count(void){return placeCount;}
void lx_places_truncate(int n){placeCount=n;}
int lx_places_seal(void){return basePlaces=placeCount;}
extern void lx_places_update(HWND,int,int,WCHAR *,size_t,const WCHAR *,size_t,int);
static void updatePlaces(int action)
{
    lx_places_update(side,basePlaces,ARRAYSIZE(places),pinFile,MAX_PATH,cwd,N,action);
}
static void pins(void){updatePlaces(1);}
static void togglePin(void){updatePlaces(2);}
static void loadPlaces(void){updatePlaces(0);}
#include "windows/pindrop.h"
#ifdef VEYNDIR_CONFLICT_TEST
extern int lx_pins_apply(const WCHAR *,size_t,const WCHAR *,size_t,int,int,int,UINT *,UINT *,int *);
static int applyPins(const WCHAR (*paths)[MAX_PATH],int n,UINT *duplicates,UINT *overflow,int *last)
{
    if(!*pinFile || n <= 0 || n > 10 || (!paths && n != 1)) return 0;
    return lx_pins_apply(pinFile,wcslen(pinFile)+1,paths ? paths[0] : cwd,(size_t)n*MAX_PATH,
                         n,(int)ARRAYSIZE(places)-basePlaces,!paths,duplicates,overflow,last);
}
#endif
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
