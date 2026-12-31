#pragma once
// Both the UI and the worker call exposeCloudMetadata() on startup. A Cloud
// Files reparse point is not a symlink. Restrict traversal to the cloud-tag
// family (#0 through #F) rather than treating every reparse point as safe.
static int lxCloudTag(DWORD tag)
{
    return (tag & ~IO_REPARSE_TAG_CLOUD_MASK) == IO_REPARSE_TAG_CLOUD;
}

// Branch only on already-enumerated metadata. No file handles, streams,
// thumbnail or content requests. Pinned alone does not mean available.
static int cloudWalkKind(const WIN32_FIND_DATAW *d, int isSearch)
{
    const DWORD a = d->dwFileAttributes;
    const int folder = (a & FILE_ATTRIBUTE_DIRECTORY) != 0;
    if ((a & FILE_ATTRIBUTE_REPARSE_POINT) && !lxCloudTag(d->dwReserved0))
        return 3;
    // Search may list a file name that is already present in directory
    // metadata. It must not enumerate the contents of an offline directory.
    if (!folder && isSearch)
        return 1;
    if (a & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))
        return 3;
    if (a & FILE_ATTRIBUTE_REPARSE_POINT)
    {
        int state = cloudState(d);
        if (state < 3) // Unrecognized, offline or partial.
            return 3;
    }
    return folder ? 2 : 1;
}

static int cloudSizeEligible(const WIN32_FIND_DATAW *d)
{
    return (d->dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && cloudWalkKind(d, 0) == 2;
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
