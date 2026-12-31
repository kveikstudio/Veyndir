#pragma once
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <windowsx.h>

// An isolated source reader decodes one local video stream only. No audio
// renderer or media player is created. Worker and child each own a reference.
typedef struct
{
    HWND h;
    LONG refs;
    HANDLE wake;
    SRWLOCK lock;
    int quit, playing, ended, error, width, height;
    LONGLONG duration, position, seek;
    BYTE *data;
    WCHAR name[N];
} VeyndirVideo;
static VeyndirVideo *videoCurrent;
static int videoType(const WCHAR *name)
{
    return PathMatchSpecW(name, L"*.mp4;*.mov;*.m4v;*.wmv;*.avi;*.mkv;*.webm;*.mpg;*.mpeg;*.3gp;*.m2ts;*.mts");
}
static void videoRelease(VeyndirVideo *v)
{
    if (!InterlockedDecrement(&v->refs))
    {
        CloseHandle(v->wake);
        free(v->data);
        free(v);
    }
}
static void videoChanged(VeyndirVideo *v)
{
    if (!v->quit)
        InvalidateRect(v->h, NULL, FALSE);
}
static BOOL videoFormat(IMFSourceReader *reader, UINT *w, UINT *h, LONG *stride, RECT *crop)
{
    IMFMediaType *type = NULL;
    if (FAILED(IMFSourceReader_GetCurrentMediaType(reader, MF_SOURCE_READER_FIRST_VIDEO_STREAM, &type)))
        return FALSE;
    UINT64 size = 0;
    UINT32 pitch = 0;
    GUID format = {0};
    IMFMediaType_GetGUID(type, &MF_MT_SUBTYPE, &format);
    IMFMediaType_GetUINT64(type, &MF_MT_FRAME_SIZE, &size);
    IMFMediaType_GetUINT32(type, &MF_MT_DEFAULT_STRIDE, &pitch);
    MFVideoArea area = {0};
    if (FAILED(IMFMediaType_GetBlob(type, &MF_MT_MINIMUM_DISPLAY_APERTURE, (BYTE *)&area, sizeof area, NULL)))
        IMFMediaType_GetBlob(type, &MF_MT_GEOMETRIC_APERTURE, (BYTE *)&area, sizeof area, NULL);
    IMFMediaType_Release(type);
    *w = (UINT)(size >> 32);
    *h = (UINT)size;
    // Codecs can pad the decoded surface to a macroblock boundary.
    *crop = (RECT){0, 0, (LONG)*w, (LONG)*h};
    int x = area.OffsetX.value, y = area.OffsetY.value;
    if (x >= 0 && y >= 0 && area.Area.cx > 0 && area.Area.cy > 0 && (UINT64)x + area.Area.cx <= *w &&
        (UINT64)y + area.Area.cy <= *h)
        *crop = (RECT){x, y, x + area.Area.cx, y + area.Area.cy};
    *stride = pitch ? (LONG)pitch : -(LONG)(*w * 4);
    return IsEqualGUID(&format, &MFVideoFormat_RGB32) && *w && *h && *w <= 8192 && *h <= 8192 &&
           (UINT64)*w * *h <= 16777216 && *stride >= -131072 && *stride <= 131072 && abs(*stride) >= *w * 4;
}
static BYTE *videoFrame(IMFSample *sample, UINT w, UINT h, LONG stride, RECT crop, int *outW, int *outH)
{
    IMFMediaBuffer *buffer = NULL;
    if (FAILED(IMFSample_ConvertToContiguousBuffer(sample, &buffer)))
        return NULL;
    BYTE *src = NULL, *frame = NULL;
    DWORD len = 0;
    if (SUCCEEDED(IMFMediaBuffer_Lock(buffer, &src, NULL, &len)))
    {
        if ((UINT64)abs(stride) * (h - 1) + w * 4 <= len)
        {
            if (stride < 0)
                src += abs(stride) * (h - 1);
            src += crop.top * stride + crop.left * 4;
            w = crop.right - crop.left;
            h = crop.bottom - crop.top;
            int scale = max((w + 1439) / 1440, (h + 1079) / 1080);
            *outW = max(1, (int)w / scale);
            *outH = max(1, (int)h / scale);
            frame = malloc((size_t)*outW * *outH * 4);
            if (frame)
                for (int y = 0; y < *outH; y++)
                {
                    DWORD *from = (DWORD *)(src + y * scale * stride);
                    DWORD *to = (DWORD *)frame + y * *outW;
                    if (scale == 1)
                        memcpy(to, from, *outW * 4);
                    else
                        for (int x = 0; x < *outW; x++)
                            to[x] = from[x * scale];
                }
        }
        IMFMediaBuffer_Unlock(buffer);
    }
    IMFMediaBuffer_Release(buffer);
    return frame;
}
static DWORD WINAPI videoWorker(void *param)
{
    VeyndirVideo *v = param;
    HRESULT init = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    HMODULE platform = LoadLibraryExW(L"mfplat.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    HMODULE rw = LoadLibraryExW(L"mfreadwrite.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    IMFSourceReader *reader = NULL;
    IMFAttributes *attr = NULL;
    IMFMediaType *type = NULL;
    UINT w, h;
    LONG stride;
    RECT crop;
    BOOL started = FALSE, failed = TRUE;
    if (FAILED(init) || !platform || !rw)
        goto done;
    HRESULT(WINAPI * start)(ULONG, DWORD) = (void *)GetProcAddress(platform, "MFStartup");
    HRESULT(WINAPI * stop)(void) = (void *)GetProcAddress(platform, "MFShutdown");
    HRESULT(WINAPI * attributes)(IMFAttributes **, UINT32) = (void *)GetProcAddress(platform, "MFCreateAttributes");
    HRESULT(WINAPI * mediaType)(IMFMediaType **) = (void *)GetProcAddress(platform, "MFCreateMediaType");
    HRESULT(WINAPI * source)(LPCWSTR, IMFAttributes *, IMFSourceReader **) =
        (void *)GetProcAddress(rw, "MFCreateSourceReaderFromURL");
    if (!start || !stop || !attributes || !mediaType || !source)
        goto done;
    DWORD a = GetFileAttributesW(v->name);
    if (a == INVALID_FILE_ATTRIBUTES ||
        (a & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS |
              FILE_ATTRIBUTE_RECALL_ON_OPEN)) ||
        PathIsUNCW(v->name) || v->name[1] != ':' || v->name[2] != '\\' ||
        GetDriveTypeW((WCHAR[]){v->name[0], ':', '\\', 0}) == DRIVE_REMOTE)
        goto done;
    if (FAILED(start(MF_VERSION, MFSTARTUP_LITE)))
        goto done;
    started = TRUE;
    DWORD stream = MF_SOURCE_READER_FIRST_VIDEO_STREAM;
    if (FAILED(attributes(&attr, 1)) ||
        FAILED(IMFAttributes_SetUINT32(attr, &MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING, TRUE)) ||
        FAILED(source(v->name, attr, &reader)) ||
        FAILED(IMFSourceReader_SetStreamSelection(reader, MF_SOURCE_READER_ALL_STREAMS, FALSE)) ||
        FAILED(IMFSourceReader_SetStreamSelection(reader, stream, TRUE)) || FAILED(mediaType(&type)) ||
        FAILED(IMFMediaType_SetGUID(type, &MF_MT_MAJOR_TYPE, &MFMediaType_Video)) ||
        FAILED(IMFMediaType_SetGUID(type, &MF_MT_SUBTYPE, &MFVideoFormat_RGB32)) ||
        FAILED(IMFSourceReader_SetCurrentMediaType(reader, stream, NULL, type)) ||
        !videoFormat(reader, &w, &h, &stride, &crop))
        goto done;
    PROPVARIANT pv = {0};
    if (SUCCEEDED(
            IMFSourceReader_GetPresentationAttribute(reader, MF_SOURCE_READER_MEDIASOURCE, &MF_PD_DURATION, &pv)) &&
        pv.vt == VT_UI8 && pv.uhVal.QuadPart < 86400000000000ULL)
    {
        AcquireSRWLockExclusive(&v->lock);
        v->duration = pv.uhVal.QuadPart;
        ReleaseSRWLockExclusive(&v->lock);
    }
    PropVariantClear(&pv);
    LONGLONG target = 0, origin = -1;
    ULONGLONG clock = 0;
    BOOL need = TRUE;
    int skips = 0;
    for (;;)
    {
        AcquireSRWLockShared(&v->lock);
        int quit = v->quit, playing = v->playing;
        LONGLONG seek = v->seek, position = v->position;
        ReleaseSRWLockShared(&v->lock);
        if (quit)
        {
            failed = FALSE;
            break;
        }
        if (seek >= 0)
        {
            AcquireSRWLockExclusive(&v->lock);
            target = v->seek;
            v->seek = -1;
            v->ended = 0;
            ReleaseSRWLockExclusive(&v->lock);
            PROPVARIANT at = {.vt = VT_I8};
            at.hVal.QuadPart = target;
            static const GUID timeFormat = {0};
            if (FAILED(IMFSourceReader_SetCurrentPosition(reader, &timeFormat, &at)))
                target = 0;
            need = TRUE;
            origin = -1;
            skips = 0;
        }
        if (!playing && !need)
        {
            origin = -1;
            WaitForSingleObject(v->wake, INFINITE);
            continue;
        }
        if (playing && origin < 0)
        {
            origin = need ? target : position;
            clock = GetTickCount64();
        }
        DWORD flags = 0;
        LONGLONG stamp = 0;
        IMFSample *sample = NULL;
        HRESULT hr = IMFSourceReader_ReadSample(reader, stream, 0, NULL, &flags, &stamp, &sample);
        if (FAILED(hr) || (flags & MF_SOURCE_READERF_ERROR) ||
            ((flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) && !videoFormat(reader, &w, &h, &stride, &crop)))
        {
            if (sample)
                IMFSample_Release(sample);
            break;
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
        {
            if (sample)
                IMFSample_Release(sample);
            if (!v->data)
                break;
            AcquireSRWLockExclusive(&v->lock);
            v->playing = 0;
            v->ended = 1;
            videoChanged(v);
            ReleaseSRWLockExclusive(&v->lock);
            need = FALSE;
            continue;
        }
        if (!sample)
        {
            if (++skips > 512)
                break;
            continue;
        }
        if (stamp < target - 330000 && ++skips < 240)
        {
            IMFSample_Release(sample);
            continue;
        }
        int outW = 0, outH = 0;
        BYTE *data = videoFrame(sample, w, h, stride, crop, &outW, &outH);
        IMFSample_Release(sample);
        if (!data)
            break;
        if (playing && !need && stamp > origin)
        {
            LONGLONG wait = (stamp - origin) / 10000 - (LONGLONG)(GetTickCount64() - clock);
            if (wait > 0)
                WaitForSingleObject(v->wake, (DWORD)min(wait, 1000));
        }
        AcquireSRWLockExclusive(&v->lock);
        if (!v->quit && v->seek < 0 && (need || v->playing))
        {
            free(v->data);
            v->data = data;
            data = NULL;
            v->width = outW;
            v->height = outH;
            v->position = max(0, stamp);
            need = FALSE;
            skips = 0;
            target = 0;
            videoChanged(v);
        }
        ReleaseSRWLockExclusive(&v->lock);
        free(data);
    }
done:
    if (failed)
    {
        AcquireSRWLockExclusive(&v->lock);
        v->error = 1;
        v->playing = 0;
        videoChanged(v);
        ReleaseSRWLockExclusive(&v->lock);
    }
    if (type)
        IMFMediaType_Release(type);
    if (reader)
        IMFSourceReader_Release(reader);
    if (attr)
        IMFAttributes_Release(attr);
    if (started)
        stop();
    if (SUCCEEDED(init))
        CoUninitialize();
    if (rw)
        FreeLibrary(rw);
    if (platform)
        FreeLibrary(platform);
    videoRelease(v);
    return 0;
}

static void videoControl(VeyndirVideo *v, int delta, int permille)
{
    AcquireSRWLockExclusive(&v->lock);
    if (!v->error)
    {
        if (delta || permille >= 0)
        {
            if (v->duration > 0)
            {
                LONGLONG to = delta ? v->position + delta * 10000000LL : v->duration * permille / 1000;
                v->seek = max(0, min(to, v->duration - 500000));
            }
        }
        else
        {
            if (v->ended)
                v->seek = 0;
            v->playing = !v->playing;
        }
        SetEvent(v->wake);
    }
    ReleaseSRWLockExclusive(&v->lock);
    InvalidateRect(v->h, NULL, FALSE);
}
static int videoKey(int vk)
{
    if (!videoCurrent || (vk != 'P' && vk != 'K' && vk != 'J' && vk != 'L'))
        return 0;
    videoControl(videoCurrent, vk == 'J' ? -5 : vk == 'L' ? 5 : 0, -1);
    return 1;
}
static void videoPaint(VeyndirVideo *v, HDC dc)
{
    RECT r;
    GetClientRect(v->h, &r);
    int w = r.right, y = r.bottom - px(46), mid = y + px(23);
    int save = SaveDC(dc);
    HBRUSH bg = GetStockObject(DC_BRUSH);
    SetDCBrushColor(dc, RGB(21, 25, 29));
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, RGB(201, 218, 222));
    SelectObject(dc, font);
    AcquireSRWLockShared(&v->lock);
    if (v->data && y > 0 && w > 0)
    {
        int dw = w, dh = MulDiv(dw, v->height, v->width);
        if (dh > y)
        {
            dh = y;
            dw = MulDiv(dh, v->width, v->height);
        }
        int dx = (w - dw) / 2, dy = (y - dh) / 2;
        FillRect(dc, &(RECT){0, 0, w, dy}, bg);
        FillRect(dc, &(RECT){0, dy + dh, w, y}, bg);
        FillRect(dc, &(RECT){0, dy, dx, dy + dh}, bg);
        FillRect(dc, &(RECT){dx + dw, dy, w, dy + dh}, bg);
        BITMAPINFO bi = {0};
        bi.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), v->width, -v->height, 1, 32, BI_RGB};
        SetStretchBltMode(dc, v->playing ? COLORONCOLOR : HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        StretchDIBits(dc, dx, dy, dw, dh, 0, 0, v->width, v->height, v->data, &bi, DIB_RGB_COLORS, SRCCOPY);
    }
    else
    {
        FillRect(dc, &r, bg);
        DrawTextW(dc, v->error ? UI(41) : UI(530), -1, &r,
                  DT_SINGLELINE | DT_CENTER | DT_VCENTER);
    }
    int playing = v->playing;
    LONGLONG pos = v->position, duration = v->duration;
    ReleaseSRWLockShared(&v->lock);
    int left = px(139), right = w - px(157);
    FillRect(dc, &(RECT){0, y, w, r.bottom}, bg);
    SetDCBrushColor(dc, RGB(75, 90, 98));
    FillRect(dc, &(RECT){left, mid - px(2), right, mid + px(2)}, bg);
    int end = duration > 0 ? left + (int)((right - left) * min(duration, pos) / duration) : left;
    SetDCBrushColor(dc, RGB(117, 220, 191));
    FillRect(dc, &(RECT){left, mid - px(2), end, mid + px(2)}, bg);
    SelectObject(dc, GetStockObject(NULL_PEN));
    SelectObject(dc, bg);
    Ellipse(dc, end - px(5), mid - px(5), end + px(5), mid + px(5));
    if (playing)
    {
        FillRect(dc, &(RECT){px(21), mid - px(7), px(26), mid + px(7)}, bg);
        FillRect(dc, &(RECT){px(30), mid - px(7), px(35), mid + px(7)}, bg);
    }
    else
    {
        POINT pts[] = {{px(22), mid - px(8)}, {px(36), mid}, {px(22), mid + px(8)}};
        Polygon(dc, pts, 3);
    }
    WCHAR time[50];
    int elapsed = (int)(pos / 10000000), length = (int)(duration / 10000000);
    fmt(time, L"%d:%02d", elapsed / 60, elapsed % 60);
    DrawTextW(dc, time, -1, &(RECT){px(52), y, left - px(8), r.bottom}, DT_SINGLELINE | DT_VCENTER);
    fmt(time, UI(532), length / 60, length % 60);
    DrawTextW(dc, time, -1, &(RECT){right + px(9), y, w - px(18), r.bottom}, DT_SINGLELINE | DT_VCENTER | DT_RIGHT);
    RestoreDC(dc, save);
}
static LRESULT CALLBACK videoProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (m == WM_NCCREATE)
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)((CREATESTRUCTW *)l)->lpCreateParams);
    VeyndirVideo *v = (VeyndirVideo *)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (!v)
        return DefWindowProcW(h, m, w, l);
    switch (m)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PRINTCLIENT:
        videoPaint(v, (HDC)w);
        return 0;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        videoPaint(v, dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_LBUTTONDOWN: {
        RECT r;
        GetClientRect(h, &r);
        int left = px(139), right = r.right - px(157), x = GET_X_LPARAM(l);
        if (GET_Y_LPARAM(l) >= r.bottom - px(46) && x >= left && x < right)
            videoControl(v, 0, MulDiv(x - left, 1000, right - left));
        else
            videoControl(v, 0, -1);
        return 0;
    }
    case WM_DESTROY:
        AcquireSRWLockExclusive(&v->lock);
        v->quit = 1;
        SetEvent(v->wake);
        ReleaseSRWLockExclusive(&v->lock);
        if (videoCurrent == v)
            videoCurrent = NULL;
        SetWindowLongPtrW(h, GWLP_USERDATA, 0);
        videoRelease(v);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}
static void videoClose(void)
{
    if (videoCurrent)
        DestroyWindow(videoCurrent->h);
}
static HWND videoOpen(HWND parent, const WCHAR *full)
{
    videoClose();
    VeyndirVideo *v = calloc(1, sizeof *v);
    if (!v)
        return NULL;
    v->refs = 1;
    v->seek = -1;
    cp(v->name, full);
    v->wake = CreateEventW(NULL, FALSE, FALSE, NULL);
    if (!v->wake)
    {
        free(v);
        return NULL;
    }
    WNDCLASSW cls = {.lpfnWndProc = videoProc,
                     .lpszClassName = L"VeyndirLocalVideo",
                     .hInstance = GetModuleHandleW(NULL),
                     .hCursor = LoadCursorW(NULL, IDC_HAND)};
    RegisterClassW(&cls);
    RECT r;
    GetClientRect(parent, &r);
    HWND h = CreateWindowExW(0, cls.lpszClassName, UI(534), WS_CHILD, 1, px(54), r.right - 2,
                             r.bottom - px(96), parent, NULL, cls.hInstance, v);
    if (!h)
    {
        videoRelease(v);
        return NULL;
    }
    v->h = h;
    videoCurrent = v;
    InterlockedIncrement(&v->refs);
    HANDLE worker = CreateThread(NULL, 0, videoWorker, v, 0, NULL);
    if (worker)
        CloseHandle(worker);
    else
    {
        v->error = 1;
        videoRelease(v);
    }
    ShowWindow(h, SW_SHOWNA);
    return h;
}
