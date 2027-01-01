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
extern void lx_shelf_refresh(void);
static BY_HANDLE_FILE_INFORMATION shelfDestination;
static int shelfHasDestination;

extern void lx_shelf_changed(HWND *,size_t);
extern void lx_shelf_add(int,int,int);
extern int lx_shelf_action(int,int);
extern int lx_shelf_relation(const WCHAR *,const WCHAR *,size_t,const WCHAR *,size_t,int);

const WCHAR *lx_shelf_stored(int row){return shelfItems[row].path;}
_Static_assert(sizeof(ShelfItem)==64 && offsetof(ShelfItem,stamp)==8,"ShelfEntry layout");
ShelfItem *lx_shelf_items(void){return shelfItems;}
void lx_shelf_append(ShelfItem *items,int size)
{
    shelfItems=items;
    shelfCapacity=size;
    shelfCount++;
}
static void shelfAdd(void)
{
    if (!busy && !shelfWindow)
        lx_shelf_add(visible,shelfCount,shelfCapacity);
}
int lx_shelf_next(int row)
{
    return row < 0 ? selected() : ListView_GetNextItem(list, row, LVNI_SELECTED);
}
int lx_shelf_candidate(int row,WCHAR *path)
{
    return row>=0 && row<visible && SUCCEEDED(join(path,cwd,view[row]->name));
}
void lx_shelf_changed_ui(void){lx_shelf_changed(buttons,ARRAYSIZE(buttons));}
HWND lx_shelf_summary(WCHAR *message,HWND *label,int added,int duplicate,int skipped)
{
    if(added + skipped + duplicate)
        StringCchPrintfW(message,300,UI(180),added,shelfCount,duplicate?UI(181):L"",skipped?UI(182):L"");
    else StringCchCopyW(message,300,UI(183));
    *label=status;
    return win;
}
extern int lx_shelf_check(const WCHAR *,const WCHAR *,size_t,const WCHAR *,size_t,const BY_HANDLE_FILE_INFORMATION *);
int lx_shelf_probe(int i)
{
    ShelfItem *item=&shelfItems[i];
    return lx_shelf_check(item->path,item->path,wcslen(item->path)+1,cwd,wcslen(cwd),&item->stamp);
}
int lx_shelf_nested(int parent,int row)
{
    const WCHAR *a=shelfItems[parent].path,*b=shelfItems[row].path;
    return lx_shelf_relation(a,a,wcslen(a),b,wcslen(b),1) & 8;
}
extern int lx_shelf_target(const WCHAR *,size_t,const BY_HANDLE_FILE_INFORMATION *,int);
int lx_shelf_destination(void)
{
    return lx_shelf_target(cwd,wcslen(cwd)+1,&shelfDestination,shelfHasDestination);
}
void lx_shelf_prompt(WCHAR *prompt){StringCchPrintfW(prompt,N+256,UI(189),shelfCount,cwd);}
int lx_shelf_execute(WCHAR **paths,BYTE *completed, int moving)
{
    return undoBatchDetailed(moving ? UN_MOVE : UN_COPY, paths, (UINT)shelfCount, 1, completed);
}
extern void lx_shelf_shrink(int,int *,int *,ShelfItem **);
void lx_shelf_resize(int kept)
{
    lx_shelf_shrink(kept,&shelfCount,&shelfCapacity,&shelfItems);
    lx_shelf_refresh();
    lx_shelf_changed_ui();
}
int lx_shelf_finish(void){shelfNeedsRefresh=1;return undoMissingCount;}
void lx_shelf_report(WCHAR *msg,int transferred,int missing)
{
    WCHAR note[192]=L"";
    if(missing)fmt(note,UI(195),missing);
    StringCchPrintfW(msg,640,UI(196),transferred,shelfCount,shelfCount?UI(197):L"",note);
}
extern int lx_shelf_dispatch(int,int,int *);
static int shelfDispatch(int command){return lx_shelf_dispatch(command,shelfCount,&shelfRunning);}

// Mirrors ShelfUi, DRAWITEMSTRUCT and LVITEMW in shelf_window.blood.
typedef struct {
    HWND hwnd,table,path;
    const WCHAR *directory;
    HFONT heading,smallFace;
    int count,running;
    COLORREF selected;
    unsigned padding;
} ShelfUi;
_Static_assert(sizeof(ShelfUi)==64 && sizeof(LVITEMW)==88 &&
    offsetof(DRAWITEMSTRUCT,hDC)==32 && offsetof(DRAWITEMSTRUCT,rcItem)==40,"Shelf layout");

void lx_shelf_info(ShelfUi *v)
{
    *v=(ShelfUi){shelfWindow,shelfList,shelfPath,cwd,brand,mini,shelfCount,shelfRunning,highlight,0};
}
int lx_shelf_folder(int row){return !!(shelfItems[row].stamp.dwFileAttributes & DIR);}
void lx_shelf_heading(WCHAR *text){StringCchPrintfW(text,100,UI(198),shelfCount);}
void lx_shelf_attach(HWND h,HWND table,HWND path)
{
    shelfWindow=h;
    shelfList=table;
    shelfPath=path;
    shelfHasDestination=undoStamp(cwd,&shelfDestination);
    busy=1;
}
extern LRESULT CALLBACK lx_win_shelf(HWND,UINT,WPARAM,LPARAM);
extern void lx_shelf_open(HWND,HWND,const WCHAR *,WNDPROC);
static void shelfOpen(void)
{
    if (busy || shelfWindow) return;
    lx_shelf_open(win,list,L"VeyndirShelf",lx_win_shelf);
    shelfList = shelfWindow = shelfPath = NULL;
    busy = 0;
    if (shelfNeedsRefresh)
    {
        shelfNeedsRefresh = 0;
        post(4);
    }
}
