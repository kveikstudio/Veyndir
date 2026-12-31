#pragma once
extern int lx_walk_kind(DWORD,DWORD,int,int);
static int cloudWalkKind(const WIN32_FIND_DATAW *d,int isSearch)
{
    return lx_walk_kind(d->dwFileAttributes,d->dwReserved0,
                        (d->dwFileAttributes & LINK)?cloudState(d):0,isSearch);
}

static HANDLE cloudFindFirst(const WCHAR *pattern, WIN32_FIND_DATAW *data, int isSearch)
{
    // Do not fall back to unrestricted enumeration on error. The caller
    // marks inaccessible branches as partial. Fetch in larger batches only
    // for explicit searches to preserve the background scanner's RAM budget.
    DWORD options = FIND_FIRST_EX_ON_DISK_ENTRIES_ONLY;
    if (isSearch)
        options |= FIND_FIRST_EX_LARGE_FETCH;
    return FindFirstFileExW(pattern, FindExInfoBasic, data, FindExSearchNameMatch, NULL, options);
}
