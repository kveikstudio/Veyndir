#pragma once

// Called only by the gallery worker. A folder gets one shallow enumeration
// and at most two decode attempts, even if the candidates are corrupt.
extern void lx_folder_cover(DWORD *,size_t,int,int,const DWORD *,size_t,int,const DWORD *,size_t,int);
static BYTE *thumbFolder(IWICImagingFactory *f, const WCHAR *path, int maxW, int maxH, int *w, int *h)
{
    if (!f || !path || !path[0] || path[1] != ':' || path[2] != '\\' || maxW < 32 || maxH < 24)
        return NULL;
    WCHAR drive[] = {path[0], ':', '\\', 0};
    if (GetDriveTypeW(drive) != DRIVE_FIXED)
        return NULL;
    const DWORD skip = (GAL_SKIP & ~DIR) | FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM;
    DWORD attr = GetFileAttributesW(path);
    WCHAR child[N];
    if (!(attr & DIR) || (attr & skip) || FAILED(join(child, path, L"*")))
        return NULL;

    WIN32_FIND_DATAW entry;
    HANDLE scan = FindFirstFileExW(child, FindExInfoBasic, &entry, FindExSearchNameMatch, NULL, 0);
    if (scan == INVALID_HANDLE_VALUE)
        return NULL;
    int width = min(min(168, maxW), min(126, maxH) * 4 / 3);
    int height = width * 3 / 4;
    DWORD *photos[2];
    int pw[2], ph[2], count = 0, attempts = 0, budget = 64;
    do
    {
        if ((entry.dwFileAttributes & (skip | DIR)) || entry.nFileSizeHigh || !entry.nFileSizeLow ||
            lx_gallery_kind(entry.cFileName,wcslen(entry.cFileName),entry.nFileSizeLow,0,0) != PHOTO ||
            FAILED(join(child, path, entry.cFileName)))
            continue;
        ++attempts;
        photos[count] = (DWORD *)thumbImage(f, child, width, height, &pw[count], &ph[count]);
        if (photos[count])
            ++count;
    } while (attempts < 2 && --budget && FindNextFileW(scan, &entry));
    FindClose(scan);

    if (!count)
        return NULL;

    // Draw the tab, prints and folded front directly into one opaque DIB.
    DWORD *pixels = malloc(width * height * sizeof(DWORD));
    if (pixels)
    {
        int i=count-1;
        lx_folder_cover(pixels,width*height,width,height,photos[0],pw[0]*ph[0],pw[0],
                        photos[i],i?pw[i]*ph[i]:0,pw[i]);
        *w = width;
        *h = height;
    }
    for (int i = 0; i < count; ++i)
        free(photos[i]);
    return (BYTE *)pixels;
}
