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
static HFONT font;
static HBRUSH white;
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
extern void lx_pretty(U,WCHAR *,size_t);
static void pretty(U size,WCHAR *out){lx_pretty(size,out,48);}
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
extern void lx_discard_job(Job *);
static void discard(Job *job){lx_discard_job(job);}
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
extern int lx_stale(Job *);
#include "files/sizes.h"
extern const WCHAR *lx_kind(Row *);

extern int lx_compare_rows(Row *,Row *,int,int);
const WCHAR *lx_row_kind(Row *r){return lx_kind(r);}
static int compare(const void *x,const void *y)
{
    return lx_compare_rows(*(Row *const *)x,*(Row *const *)y,column,descending);
}
extern int lx_view_build(Row **,size_t,Row **,size_t,U,U,int,int,int,U,int,int,int,int,U *);
extern void lx_summary(HWND,HWND,Row **,int,int,int,int,int,int,int,int,WCHAR *);
static void summary(void)
{
    WCHAR scratch[160];
    lx_summary(status,list,view,visible,searchMode,rxInvalid,loading,listingError,pending,flags,partialSearch,scratch);
}
int lx_view_text(Row *r,int mode)
{
    switch(mode){
    case 1:return !lstrcmpiW(lx_kind(r),query+4);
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
void lx_rebuild_begin(void){galleryReset();quiet=1;}
int lx_rebuild_refresh(const WCHAR *text,size_t units,U limit,int mode)
{
    visible=0;
    memcpy(query,text,(units+1)*sizeof(WCHAR));
    threshold=limit;
    filterKind=mode;
    rxFilter(searchMode ? L"" : query);
    buildView(0,1);
    return visible;
}
extern void lx_rebuild(HWND,HWND);
static void rebuild(void){lx_rebuild(list,filter);}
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
    searchMode=0;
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
void lx_nav_sidebar(HANDLE watch){change=watch;}
WCHAR *lx_nav_edit_name(void){return editName;}
void lx_nav_defer(const WCHAR *highlight,int editing)
{
    deferredEdit=editing;
    cp(deferredName,editing?editName:highlight);
}
int lx_nav_registered(void){return dropReady;}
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

void lx_folder_created(const WCHAR *path,const WCHAR *leaf)
{
    cp(editName,leaf);
    rememberNew(path);
}
void lx_ui_alert_user(int value) { issue(UI(value)); }
void lx_ui_set_status(int value) { SetWindowTextW(status,UI(value)); }
void lx_ui_thumb_options(int value) { thumbSetting(value); }
void lx_ui_use_tag(int value) { tagsAction(value); }
void lx_ui_theme_options(int value) { themeAction(value); }
void lx_ui_save_theme(int value) { themeSave(value); }
void lx_ui_save_language(int value) { languageSave(win,value); }
void lx_ui_show_gallery(int value) { galleryMode(value);layout(); }
void lx_ui_open_quick(void) { qOpen(); }
void lx_ui_stage_files(void) { shelfAdd(); }
void lx_ui_show_shelf(void) { shelfOpen(); }
void lx_ui_show_preview(void) { previewOpen(); }
void lx_ui_open_terminal(void) { terminalHere(cwd); }
void lx_ui_show_folders(void) { folderMenu(); }
void lx_ui_show_extras(void) { extraMenu(); }
void lx_ui_undo_last_batch(void) { undoLast(); }
void lx_ui_pack_files(void) { archiveCreate(); }
void lx_ui_terminal_at(const WCHAR *path) { terminalHere(path); }
void lx_ui_unpack_file(const WCHAR *path) { archiveExtract(path); }
void lx_ui_search_tree(void) { searchTree(); }
void lx_ui_shell(const char *verb) { shell(verb); }
void lx_ui_busy(int value) { busy=value; }
void lx_ui_transfer_files(int value) { mainSelection(value); }
void lx_ui_pin_here(void) { togglePin(); }
HWND lx_ui_button(int i){return buttons[i];}
HWND lx_ui_owner(void){return win;}
HWND lx_address(void){return addr;}
int lx_special_start(void){return vDesktop?1:vDialog?2:0;}
const WCHAR *lx_path_source(int code)
{
    if(code==10)return places[0];
    if(code==3)return cwd;
    if(code==8||code==28)return crumbTarget;
    return NULL;
}
_Static_assert(sizeof(places[0])==520,"Blood place stride");
_Static_assert(sizeof(TCITEMW)==40 && offsetof(TCITEMW,pszText)==16,"Blood tab item ABI");
HWND lx_tabs_handle(void){return tabs;}
void lx_open_archive(const WCHAR *path){archiveBrowse(path);}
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
void lx_browser_action(ArBrowser *browser,int command){abAction(browser,command);}
int lx_dialog_shelf(int command){return shelfDispatch(command);}
void lx_tour_action(Tour *t,int command){tourAction(t,command);}
void lx_tool_duplicates(void){duplicatesOpen();}
void lx_tool_panes(void){dualToggle();}
void lx_tool_compare(void){compareOpen(dualPath());}
void lx_tool_usage(void){usageOpen();}
void lx_tool_rename(void){renameOpen();}
void lx_tool_grep(void){grepOpen();}
void lx_tool_session(void){sessionToggle();}
void lx_tool_association(void){shellOptionToggle();}
void lx_tool_toggle(int flag){vToggle(flag);}
void lx_tool_desktop(void){vToggleDesk();}

_Static_assert(offsetof(NMLVDISPINFOW,item)==24 && offsetof(LVITEMW,iImage)==36 &&
    offsetof(Row,name)==28 && sizeof(Row)==32,"Blood list cell ABI");
int lx_cell_image(int i,int fallback){return gallery?0:fallback;}
const WCHAR *lx_cell_kind(Row *r){return lx_kind(r);}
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
int lx_main_archiving(void){return archiveRunning();}
void lx_main_close_views(void){qClose();previewClose();}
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
typedef struct {HWND list;Row **rows;U largest;int generation,count;} ResultOwner;
_Static_assert(sizeof(ResultOwner)==32 && offsetof(Job,partial)==8 && offsetof(Job,hits)==66600 &&
               offsetof(Job,found)==66608,"Blood result ABI");
void lx_main_results(ResultOwner *s){*s=(ResultOwner){list,rows,largest,generation,count};}
void lx_main_install(Row **hits,Row **next,int found,int partial)
{
    lx_rows_free(rows,view,count);
    rows=hits;
    view=next;
    count=found;
    active=0;
    partialSearch=partial;
    searchMode=2;
}
void lx_main_sized(Row *row,U maximum)
{
    largest=maximum;
    rememberSize(row);
    active--;
    pending--;
    dirty=1;
}

_Static_assert(ARRAYSIZE(places)==48 && MAX_PATH==260,"Blood sidebar table ABI");
WCHAR *lx_places_buffer(void){return places[0];}
extern void lx_place_home(HWND,const WCHAR *,const WCHAR *);
static void place(const WCHAR *name,const WCHAR *path){lx_place_home(side,name,path);}
const KNOWNFOLDERID *lx_place_key(int index)
{
    static const KNOWNFOLDERID *const keys[] = {&FOLDERID_Desktop, &FOLDERID_Downloads,
        &FOLDERID_Documents, &FOLDERID_Pictures, &FOLDERID_Music, &FOLDERID_Videos};
    return keys[index];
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
typedef struct {
    WNDPROC proc;
    SUBCLASSPROC tabProc,hover;
    const WCHAR *fileClass,*desktopClass,*title;
    HICON icon;
    HFONT font;
    const WCHAR *classes[6];
    int desktop,picker,dark;
    DWORD appearance;
} StartContext;
_Static_assert(sizeof(StartContext)==128 && offsetof(StartContext,desktop)==112,"Blood startup snapshot");
extern int lx_boot(void);
int lx_start(void){thumbChild();return lx_boot();}
void lx_start_language(void){languageInit();}
int lx_start_mode(void){return vMode();}
void lx_start_cloud(void){exposeCloudMetadata();}
void lx_start_context(int scale,StartContext *state)
{
    dpi=scale;
    initDesign();
    themeInit();
    thumbSettingsInit();
    *state=(StartContext){lx_win_main,lx_win_tabs,lx_win_hover,L"VeyndirFiles",vDeskClass,L"Veyndir",vIcon(),font,
        {WC_TABCONTROLW,L"LISTBOX",L"BUTTON",L"EDIT",WC_LISTVIEWW,L"STATIC"},vDesktop,!!vDialog,night,appearance};
}
void lx_start_owner(HWND hwnd){win=hwnd;}
void lx_start_attach(const HWND *h)
{
    tabs=h[0];side=h[1];addr=h[2];pathBar=h[3];filter=h[4];list=h[5];status=h[6];vPick=h[7];
    memcpy(buttons,h+8,sizeof buttons);
}
void lx_start_theme(HWND h){themeChild(h,0);}
void lx_start_place(const WCHAR *title,const WCHAR *path){place(title,path);}
DWORD lx_start_seen(void){return prefNumber(L"WelcomeSeen");}
int lx_start_probe(void)
{
#if defined(VEYNDIR_TEST) || defined(VEYNDIR_SHOTS)
    bench = 1;
    SetTimer(win, 4, 50, NULL);
#endif
    return bench;
}

// The Blood message pump borrows each MSG until DispatchMessageW returns.
_Static_assert(sizeof(MSG) == 48 && offsetof(MSG, message) == 8 &&
               offsetof(MSG, wParam) == 16 && offsetof(MSG, lParam) == 24 &&
               offsetof(MSG, pt) == 36, "MSG layout for Windows x64");

int lx_event_probe(void){return bench;}
unsigned lx_event_active(void){return !!qp | (!!previewWindow<<1) | (!!dualHost<<2);}
void lx_event_tips(HWND target){ensureTips(target);}
int lx_event_quick(MSG *m){return qKey(m);}
int lx_event_preview(MSG *m){return previewKey(m);}
int lx_event_pane(MSG *m){return dualKey(m);}
void lx_event_close(void){post(21);}
int lx_event_zoom(HWND *owner,HWND *viewHandle,int *mode,DWORD *options)
{
    *owner=win;*viewHandle=list;*mode=gallery;*options=thumbFlags;
    return galZoom;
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
