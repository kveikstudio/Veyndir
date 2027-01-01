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

static void shelfChanged(void)
{
    for (size_t i = 0; i < ARRAYSIZE(buttons); i++)
        if (buttons[i])
            InvalidateRect(buttons[i], NULL, TRUE);
}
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
void lx_shelf_status(int added, int duplicate, int skipped)
{
    WCHAR message[300];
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

int lx_shelf_probe(int i)
{
    ShelfItem *item = &shelfItems[i];
    UndoStep check = {.kind = UN_MOVE, .current = item->path, .stamp = item->stamp};
    if (!undoUnchanged(&check))
        return 0;
    return lx_shelf_relation(item->path,item->path,wcslen(item->path),cwd,wcslen(cwd),
                             !!(item->stamp.dwFileAttributes & DIR));
}
int lx_shelf_nested(int parent,int row)
{
    const WCHAR *a=shelfItems[parent].path,*b=shelfItems[row].path;
    return lx_shelf_relation(a,a,wcslen(a),b,wcslen(b),1) & 8;
}
int lx_shelf_destination(void)
{
    UndoStep check = {.kind = UN_MOVE, .current = cwd, .stamp = shelfDestination};
    return shelfHasDestination && (shelfDestination.dwFileAttributes & DIR) && undoUnchanged(&check);
}
int lx_shelf_confirm(void)
{
    WCHAR prompt[N + 256];
    fmt(prompt, UI(189), shelfCount, cwd);
    return MessageBoxW(shelfWindow, prompt, UI(190), MB_YESNO | MB_ICONQUESTION | MB_DEFBUTTON2) == IDYES;
}
int lx_shelf_execute(WCHAR **paths,BYTE *completed, int moving)
{
    return undoBatchDetailed(moving ? UN_MOVE : UN_COPY, paths, (UINT)shelfCount, 1, completed);
}
void lx_shelf_resize(int kept)
{
    shelfCount = kept;
    if (!kept)
    {
        free(shelfItems);
        shelfItems = NULL;
        shelfCapacity = 0;
    }
    lx_shelf_refresh();
    shelfChanged();
}
void lx_shelf_report(int transferred, int result)
{
    shelfNeedsRefresh = 1;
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
}
static int shelfDispatch(int command)
{
    if (shelfRunning)
        return 1;
    shelfRunning = 1;
    int handled = lx_shelf_action(command,shelfCount);
    shelfRunning = 0;
    return handled;
}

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
