#pragma once

// Called only by the gallery worker. A folder gets one shallow enumeration
// and at most two decode attempts, even if the candidates are corrupt.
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
            entry.nFileSizeLow > 64 * 1024 * 1024 ||
            !PathMatchSpecW(entry.cFileName,
                            L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tiff;*.tif;*.webp;*.heic;*.avif;*.ico;*.jpe;*.jfif") ||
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
        int pad = max(1, width / 40);
        int frame = (width - (count + 1) * pad) / count;
        int inner = frame - 2 * pad, top = height / 7 + pad, depth = height * 3 / 5;
        for (int y = 0; y < height; ++y)
        {
            for (int x = 0; x < width; ++x)
            {
                int fold = height * 2 / 3 + (width - abs(2 * x - width)) / 12;
                DWORD color = 0xffe39924;
                if (y < height / 9 && x > width / 3 + y)
                    color = 0xfffff1ca;
                else if (y >= fold)
                    color = y == fold ? 0xffffedaa : 0xffffc240 + ((height - y) * 60 / height) * 0x0102;
                else if (y >= top - pad)
                {
                    int i = count == 2 && x >= width / 2;
                    int u = x - 2 * pad - i * (frame + pad), v = y - top;
                    if (u >= -pad && u < inner + pad)
                        color = 0xfffffdf7;
                    if (u >= 0 && u < inner && v >= 0)
                    {
                        // Center crop without distorting portrait or panoramic shots.
                        int sw = min(pw[i], max(1, ph[i] * inner / depth));
                        int sh = min(ph[i], max(1, pw[i] * depth / inner));
                        int sx = (pw[i] - sw) / 2 + u * sw / inner;
                        int sy = (ph[i] - sh) / 2 + min(v, depth - 1) * sh / depth;
                        color = photos[i][sy * pw[i] + sx] | 0xff000000;
                    }
                }
                pixels[y * width + x] = color;
            }
        }
        *w = width;
        *h = height;
    }
    for (int i = 0; i < count; ++i)
        free(photos[i]);
    return (BYTE *)pixels;
}
