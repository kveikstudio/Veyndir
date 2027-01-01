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

// Blood keeps only borrowed scalar pointers into this synchronous dialog.
_Static_assert(sizeof(ConflictPlan)==128 && offsetof(ConflictPlan,conflicts)==8 &&
               offsetof(ConflictPlan,countConflicts)==72 && offsetof(ConflictPlan,choice)==80 &&
               offsetof(ConflictPlan,dialog)==88 && offsetof(ConflictPlan,table)==96 &&
               offsetof(ConflictPlan,source)==104 && offsetof(ConflictPlan,other)==112 &&
               offsetof(ConflictPlan,details)==120, "Conflict dialog layout");
_Static_assert(offsetof(DRAWITEMSTRUCT,hwndItem)==24 && offsetof(DRAWITEMSTRUCT,hDC)==32 &&
               offsetof(DRAWITEMSTRUCT,rcItem)==40, "Conflict button draw layout");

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
void lx_cf_value(const ConflictEntry *e, int column, WCHAR *out, int capacity)
{
    WCHAR value[96];
    if (column == 1)
        conflictFormat(value, e->stamp.dwFileAttributes, e->stamp.nFileSizeHigh, e->stamp.nFileSizeLow,
                       e->stamp.ftLastWriteTime);
    else
        conflictFormat(value, e->existing.dwFileAttributes, e->existing.nFileSizeHigh,
                       e->existing.nFileSizeLow, e->existing.ftLastWriteTime);
    StringCchCopyW(out, capacity, value);
}
const WCHAR *lx_cf_dest(void) { return undoDestination(); }

#ifdef VEYNDIR_CONFLICT_TEST
static int conflictTestChoice;
static int conflictChoose(ConflictPlan *plan) { return conflictTestChoice; }
#else
extern HWND lx_window_popup(HWND,const WCHAR *,WNDPROC,int,int,int,HBRUSH,UINT,DWORD,DWORD,int,void *);
extern LRESULT CALLBACK lx_win_conflict(HWND,UINT,WPARAM,LPARAM);
extern int lx_cf_show(ConflictPlan *, HWND, HWND, const WCHAR *);
static int conflictChoose(ConflictPlan *p)
{
    HWND owner = conflictOwner();
    HWND h = lx_window_popup(owner,L"VeyndirConflicts",lx_win_conflict,386,922,484,white,0,
                             WS_EX_CONTROLPARENT,WS_POPUP|WS_CAPTION|WS_SYSMENU|WS_CLIPCHILDREN,1,p);
    if (!h)
        return -1;
    WCHAR head[150];
    fmt(head, UI(387), p->moving ? UI(149) : UI(148), p->countConflicts,
        p->countConflicts == 1 ? UI(388) : UI(389), p->countItems,
        p->countItems == 1 ? UI(390) : UI(391));
    return lx_cf_show(p,owner,h,head);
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
_Static_assert(sizeof(ConflictEntry) == 120 && offsetof(ConflictEntry,leaf) == 8 &&
               offsetof(ConflictEntry,alternate) == 16 && offsetof(ConflictEntry,stamp) == 24 &&
               offsetof(ConflictEntry,existing) == 76 && offsetof(ConflictEntry,otherSource) == 112 &&
               sizeof(WIN32_FILE_ATTRIBUTE_DATA) == 36, "Blood conflict record layout");
extern int lx_cf_plan(ConflictPlan *,WCHAR **,size_t,const WCHAR *,size_t,
                      ConflictEntry *,size_t,UINT *,size_t,int);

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
