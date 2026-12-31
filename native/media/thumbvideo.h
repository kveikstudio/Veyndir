#pragma once
#include <propsys.h>
#include <propkey.h>

// Called only by the gallery worker. Reject redirects in the path too, e.g.
// a junction on a fixed disk pointing at a share. Hold the file against
// replacement while the source reader or property store has it open.
static HANDLE thumbVideoLocal(const WCHAR *path)
{
    const DWORD skip = FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_REPARSE_POINT |
                       FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS;
    if (!path || !path[0] || path[1] != ':' || path[2] != '\\' ||
        GetDriveTypeW((WCHAR[]){path[0], ':', '\\', 0}) != DRIVE_FIXED || !videoType(path))
        return NULL;
    WCHAR *copy = _wcsdup(path);
    if (!copy)
        return NULL;
    for (WCHAR *p = copy + 3; ; p++)
    {
        if (*p && *p != '\\' && *p != '/')
            continue;
        WCHAR sep = *p;
        *p = 0;
        DWORD a = GetFileAttributesW(copy);
        *p = sep;
        if ((a & skip) || (!sep && (a & FILE_ATTRIBUTE_DIRECTORY)))
        {
            free(copy);
            return NULL;
        }
        if (!sep)
            break;
    }
    free(copy);
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                              FILE_FLAG_OPEN_NO_RECALL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (file == INVALID_HANDLE_VALUE)
        return NULL;
    BY_HANDLE_FILE_INFORMATION info;
    if (GetFileInformationByHandle(file, &info) && !(info.dwFileAttributes & skip))
        return file;
    CloseHandle(file);
    return NULL;
}

static U thumbVideoSeconds(PROPVARIANT *pv)
{
    U ticks = pv->vt == VT_UI8 ? pv->uhVal.QuadPart : 0;
    PropVariantClear(pv);
    return ticks && ticks < 86400000000000ULL ? max(1ULL, ticks / 10000000) : 0;
}

// A Shell cache hit should not require decoding a frame for the time badge.
static U thumbVideoDuration(const WCHAR *path)
{
    HANDLE file = thumbVideoLocal(path);
    if (!file)
        return 0;
    PROPVARIANT pv = {0};
    IPropertyStore *store = NULL;
    if (SUCCEEDED(SHGetPropertyStoreFromParsingName(path, NULL, GPS_HANDLERPROPERTIESONLY,
                                                   &IID_IPropertyStore, (void **)&store)))
    {
        IPropertyStore_GetValue(store, &PKEY_Media_Duration, &pv);
        IPropertyStore_Release(store);
    }
    CloseHandle(file);
    return thumbVideoSeconds(&pv);
}

// Scale directly from the locked RGB32 surface. No intermediate full-size
// frame or playback window. Sample four points per output pixel.
static BYTE *thumbVideoPixels(IMFSample *sample, UINT w, UINT h, LONG stride, RECT crop, int mw, int mh,
                              int *outW, int *outH)
{
    IMFMediaBuffer *buffer = NULL;
    if (FAILED(IMFSample_ConvertToContiguousBuffer(sample, &buffer)))
        return NULL;
    BYTE *data = NULL, *src = NULL;
    DWORD len = 0;
    if (SUCCEEDED(IMFMediaBuffer_Lock(buffer, &src, NULL, &len)))
    {
        int cw = crop.right - crop.left, ch = crop.bottom - crop.top;
        RasterPlan plan;
        if (lx_raster_plan(cw, ch, mw, mh, 1, 1, &plan) &&
            (U)abs(stride) * (h - 1) + w * 4 <= len && (data = malloc((size_t)plan.width * plan.height * 4)))
        {
            int dw = plan.width, dh = plan.height;
            if (stride < 0)
                src += abs(stride) * (h - 1);
            src += crop.top * stride + crop.left * 4;
            BYTE *dst = data;
            for (int y = 0; y < dh; y++)
            {
                BYTE *a = src + ((4 * y + 1) * ch / (4 * dh)) * stride;
                BYTE *b = src + ((4 * y + 3) * ch / (4 * dh)) * stride;
                for (int x = 0; x < dw; x++)
                {
                    int i = ((4 * x + 1) * cw / (4 * dw)) * 4;
                    int j = ((4 * x + 3) * cw / (4 * dw)) * 4;
                    for (int c = 0; c < 3; c++)
                        *dst++ = (BYTE)((a[i+c] + a[j+c] + b[i+c] + b[j+c] + 2) / 4);
                    *dst++ = 255;
                }
            }
            *outW = dw;
            *outH = dh;
        }
        IMFMediaBuffer_Unlock(buffer);
    }
    IMFMediaBuffer_Release(buffer);
    return data;
}

static BYTE *thumbVideo(const WCHAR *path, int maxW, int maxH, int *w, int *h, U *seconds)
{
    *w = *h = 0;
    *seconds = 0;
    if (maxW < 1 || maxH < 1 || maxW > 1024 || maxH > 1024)
        return NULL;
    HANDLE file = thumbVideoLocal(path);
    if (!file)
        return NULL;
    HMODULE platform = LoadLibraryExW(L"mfplat.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    HMODULE rw = LoadLibraryExW(L"mfreadwrite.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    IMFSourceReader *reader = NULL;
    IMFAttributes *attr = NULL;
    IMFMediaType *type = NULL;
    BYTE *data = NULL;
    BOOL started = FALSE;
    if (!platform || !rw)
        goto done;
    HRESULT(WINAPI * start)(ULONG, DWORD) = (void *)GetProcAddress(platform, "MFStartup");
    HRESULT(WINAPI * stop)(void) = (void *)GetProcAddress(platform, "MFShutdown");
    HRESULT(WINAPI * attributes)(IMFAttributes **, UINT32) = (void *)GetProcAddress(platform, "MFCreateAttributes");
    HRESULT(WINAPI * mediaType)(IMFMediaType **) = (void *)GetProcAddress(platform, "MFCreateMediaType");
    HRESULT(WINAPI * source)(LPCWSTR, IMFAttributes *, IMFSourceReader **) =
        (void *)GetProcAddress(rw, "MFCreateSourceReaderFromURL");
    if (!start || !stop || !attributes || !mediaType || !source || FAILED(start(MF_VERSION, MFSTARTUP_LITE)))
        goto done;
    started = TRUE;
    DWORD stream = MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    if (FAILED(attributes(&attr, 1)) ||
        FAILED(IMFAttributes_SetUINT32(attr, &MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE)) ||
        FAILED(source(path, attr, &reader)))
        goto done;
    PROPVARIANT pv = {0};
    IMFSourceReader_GetPresentationAttribute(reader, MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &pv);
    *seconds = thumbVideoSeconds(&pv);
    if (FAILED(IMFSourceReader_SetStreamSelection(reader, MF_SOURCE_READER_ALL_STREAMS, FALSE)) ||
        FAILED(IMFSourceReader_SetStreamSelection(reader, stream, TRUE)) || FAILED(mediaType(&type)) ||
        FAILED(IMFMediaType_SetGUID(type, &MF_MT_MAJOR_TYPE, &MFMediaType_Video)) ||
        FAILED(IMFMediaType_SetGUID(type, &MF_MT_SUBTYPE, &MFVideoFormat_RGB32)) ||
        FAILED(IMFSourceReader_SetCurrentMediaType(reader, stream, NULL, type)))
        goto done;
    UINT width, height;
    LONG stride;
    RECT crop;
    if (!videoFormat(reader, &width, &height, &stride, &crop))
        goto done;
    if (*seconds > 1)
    {
        static const GUID timeFormat = {0};
        PROPVARIANT at = {.vt = VT_I8};
        at.hVal.QuadPart = min(*seconds, 20ULL) * 1000000;
        IMFSourceReader_SetCurrentPosition(reader, &timeFormat, &at);
    }
    for (int i = 0; i < 8; i++)
    {
        IMFSample *sample = NULL;
        DWORD events = 0;
        HRESULT hr = IMFSourceReader_ReadSample(reader, stream, 0, NULL, &events, NULL, &sample);
        BOOL ended = FAILED(hr) || (events & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_ENDOFSTREAM)) ||
                     ((events & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) &&
                      !videoFormat(reader, &width, &height, &stride, &crop));
        if (sample)
        {
            if (!ended)
                data = thumbVideoPixels(sample, width, height, stride, crop, maxW, maxH, w, h);
            IMFSample_Release(sample);
            break;
        }
        if (ended)
            break;
    }
done:
    if (type)
        IMFMediaType_Release(type);
    if (reader)
        IMFSourceReader_Release(reader);
    if (attr)
        IMFAttributes_Release(attr);
    if (started)
        stop();
    if (rw)
        FreeLibrary(rw);
    if (platform)
        FreeLibrary(platform);
    CloseHandle(file);
    return data;
}
