#pragma once

// Use the preview renderer only on the gallery worker. Keep the checked
// file open without write/delete sharing while pdfRender opens its stream.
static BYTE *thumbPdf(const WCHAR *path, int maxW, int maxH, int *w, int *h)
{
    *w = *h = 0;
    if (!path || maxW < 1 || maxH < 1 || PathGetDriveNumberW(path) < 0 || path[2] != L'\\')
        return NULL;
    WCHAR root[] = L"C:\\";
    root[0] = path[0];
    if (GetDriveTypeW(root) != DRIVE_FIXED)
        return NULL;
    HANDLE fd = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                            FILE_FLAG_OPEN_NO_RECALL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (fd == INVALID_HANDLE_VALUE)
        return NULL;
    BY_HANDLE_FILE_INFORMATION info;
    const DWORD skip = FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_OFFLINE |
                       FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
    UINT width = min(maxW, 512), height = min(maxH, 512), pages;
    BYTE *data = NULL;
    if (GetFileInformationByHandle(fd, &info) && !(info.dwFileAttributes & skip) && !info.nFileSizeHigh &&
        info.nFileSizeLow && info.nFileSizeLow <= 16 * 1024 * 1024 &&
        // A directory junction may lead off the drive. SMB has no volume GUID.
        GetFinalPathNameByHandleW(fd, NULL, 0, VOLUME_NAME_GUID | FILE_NAME_OPENED) &&
        SUCCEEDED(pdfRender(path, 0, &width, &height, &data, &pages)))
    {
        // pdfPixels returns straight BGRA. Composite transparency onto paper.
        for (UINT i = 0; i < width * height * 4; i += 4)
        {
            UINT a = data[i + 3];
            if (a == 255)
                continue;
            for (UINT c = 0; c < 3; ++c)
                data[i + c] = (BYTE)(255 - a + (data[i + c] * a + 127) / 255);
            data[i + 3] = 255;
        }
        *w = (int)width;
        *h = (int)height;
    }
    CloseHandle(fd);
    return data;
}
