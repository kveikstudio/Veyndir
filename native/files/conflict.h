// Synchronous clipboard and shelf plans. C supplies the shared record ABI,
// addresses of native resources and a bounded adapter for the locale format.
#pragma once

typedef struct ConflictEntry {
    const WCHAR *source, *leaf;
    WCHAR *alternate;
    BY_HANDLE_FILE_INFORMATION stamp;
    WIN32_FILE_ATTRIBUTE_DATA existing;
    const WCHAR *otherSource;
} ConflictEntry;

typedef struct ConflictPlan {
    ConflictEntry *entries, **conflicts;
    BY_HANDLE_FILE_INFORMATION destination;
    UINT countItems, countConflicts;
    int moving, choice;
    HWND dialog, table, source, other, details;
} ConflictPlan;
_Static_assert(sizeof(ConflictPlan)==128 && offsetof(ConflictPlan,conflicts)==8 &&
               offsetof(ConflictPlan,countConflicts)==72 && offsetof(ConflictPlan,choice)==80 &&
               offsetof(ConflictPlan,dialog)==88 && offsetof(ConflictPlan,table)==96 &&
               offsetof(ConflictPlan,source)==104 && offsetof(ConflictPlan,other)==112 &&
               offsetof(ConflictPlan,details)==120, "Conflict dialog layout");
_Static_assert(offsetof(DRAWITEMSTRUCT,hwndItem)==24 && offsetof(DRAWITEMSTRUCT,hDC)==32 &&
               offsetof(DRAWITEMSTRUCT,rcItem)==40, "Conflict button draw layout");
_Static_assert(sizeof(ConflictEntry) == 120 && offsetof(ConflictEntry,leaf) == 8 &&
               offsetof(ConflictEntry,alternate) == 16 && offsetof(ConflictEntry,stamp) == 24 &&
               offsetof(ConflictEntry,existing) == 76 && offsetof(ConflictEntry,otherSource) == 112 &&
               sizeof(WIN32_FILE_ATTRIBUTE_DATA) == 36 && offsetof(ConflictPlan,destination)==16 &&
               offsetof(ConflictPlan,countItems)==68 && offsetof(ConflictPlan,moving)==76,
               "Blood conflict record layout");

extern HWND lx_cf_owner(HWND);
static HWND conflictOwner(void){return lx_cf_owner(win);}
const WCHAR *lx_cf_dest(void){return undoDestination();}
void lx_cf_head(WCHAR *out,int verb,UINT conflicts,int label,UINT total,int items)
{
    StringCchPrintfW(out,150,UI(387),UI(verb),conflicts,UI(label),total,UI(items));
}
#ifdef VEYNDIR_CONFLICT_TEST
static int conflictTestChoice;
static int conflictChoose(ConflictPlan *plan){return conflictTestChoice;}
#else
extern LRESULT CALLBACK lx_win_conflict(HWND,UINT,WPARAM,LPARAM);
extern int lx_cf_choose(ConflictPlan *, HWND, const WCHAR *, WNDPROC,HBRUSH);
static int conflictChoose(ConflictPlan *p)
{
    return lx_cf_choose(p,win,L"VeyndirConflicts",lx_win_conflict,white);
}
#endif
int lx_cf_join(WCHAR *out,const WCHAR *folder,const WCHAR *leaf){return SUCCEEDED(join(out,folder,leaf));}
extern int lx_cf_plan(ConflictPlan *,WCHAR **,size_t,const WCHAR *,size_t,
                      ConflictEntry *,size_t,UINT *,size_t,int);
int lx_cf_resolve(ConflictPlan *plan,WCHAR **paths,size_t n,const WCHAR *dest,UINT *order)
{
    return lx_cf_plan(plan,paths,n,dest,wcslen(dest),plan->entries,n,order,n,plan->moving);
}
extern void lx_cf_clear(ConflictPlan *);
extern int lx_cf_build(ConflictPlan *,WCHAR **,UINT,int);
extern int lx_cf_ready(const ConflictEntry *);
#define conflictFree lx_cf_clear
#define conflictBuild lx_cf_build
#define conflictReady lx_cf_ready
