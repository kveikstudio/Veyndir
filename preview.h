#pragma once
#include <wincodec.h>
#include <windowsx.h>

// Quick Look is entirely lazy. The worker keeps one active decode and at most
// one waiting request. It releases COM and exits when its queue empties.
typedef struct
{
    WCHAR path[N], title[300], size[64], date[64], note[192];
    WCHAR *text;
    BYTE *pixels;
    UINT page, pages, video;
    UINT width, height, sourceWidth, sourceHeight;
    DWORD attr;
    int index, count;
    LONG serial;
} PreviewData;
static HWND previewWindow, previewText;
static HFONT previewTitle, previewMono, previewGlyph;
static HBRUSH previewPaper;
static int previewReady, previewIndex, previewHover = -1;
static SRWLOCK previewLock = SRWLOCK_INIT;
static PreviewData *previewQueued, *previewResult, *previewCurrent;
static LONG previewSerial;
static int previewRunning;
static void previewFree(PreviewData *d)
{
    if (!d)
        return;
    free(d->pixels);
    free(d->text);
    free(d);
}
static void previewDecode(PreviewData *d)
{
    // Private GUIDs keep WindowsCodecs out of the import table at startup.
    static const GUID factoryClass = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
    static const GUID factoryIid = {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
    static const GUID pbgra = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10}};
    IWICImagingFactory *f = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *convert = NULL;
    IWICBitmapFlipRotator *rotator = NULL;
    IWICMetadataQueryReader *meta = NULL;
    if (FAILED(CoCreateInstance(&factoryClass, NULL, CLSCTX_INPROC_SERVER, &factoryIid, (void **)&f)) ||
        FAILED(IWICImagingFactory_CreateDecoderFromFilename(f, d->path, NULL, GENERIC_READ,
                                                            WICDecodeMetadataCacheOnDemand, &decoder)) ||
        FAILED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame)))
        goto done;
    IWICBitmapSource *src = (IWICBitmapSource *)frame;
    UINT w = 0, h = 0;
    if (FAILED(IWICBitmapSource_GetSize(src, &w, &h)) || !w || !h || (U)w * h > 120000000 || w > 65536 || h > 65536)
        goto done;
    int orientation = 1;
    if (SUCCEEDED(IWICBitmapFrameDecode_GetMetadataQueryReader(frame, &meta)))
    {
        PROPVARIANT v = {0};
        if (SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(meta, L"/app1/ifd/{ushort=274}", &v)) && v.vt == VT_UI2)
            orientation = v.uiVal;
        PropVariantClear(&v);
    }
    int swap = orientation >= 5 && orientation <= 8;
    d->sourceWidth = swap ? h : w;
    d->sourceHeight = swap ? w : h;
    UINT mx = swap ? d->height : d->width, my = swap ? d->width : d->height;
    if (w > mx || h > my)
    {
        if ((U)w * my > (U)h * mx)
        {
            h = max(1, (UINT)((U)h * mx / w));
            w = mx;
        }
        else
        {
            w = max(1, (UINT)((U)w * my / h));
            h = my;
        }
        if (FAILED(IWICImagingFactory_CreateBitmapScaler(f, &scaler)) ||
            FAILED(IWICBitmapScaler_Initialize(scaler, src, w, h, WICBitmapInterpolationModeFant)))
            goto done;
        src = (IWICBitmapSource *)scaler;
    }
    if (FAILED(IWICImagingFactory_CreateFormatConverter(f, &convert)) ||
        FAILED(IWICFormatConverter_Initialize(convert, src, &pbgra, WICBitmapDitherTypeNone, NULL, 0,
                                              WICBitmapPaletteTypeCustom)))
        goto done;
    src = (IWICBitmapSource *)convert;
    if (orientation > 1 && orientation <= 8)
    {
        static const DWORD transform[] = {0, 0, 8, 2, 16, 9, 1, 17, 3};
        if (FAILED(IWICImagingFactory_CreateBitmapFlipRotator(f, &rotator)) ||
            FAILED(IWICBitmapFlipRotator_Initialize(rotator, src, (WICBitmapTransformOptions)transform[orientation])))
            goto done;
        src = (IWICBitmapSource *)rotator;
    }
    d->width = swap ? h : w;
    d->height = swap ? w : h;
    d->pixels = malloc((size_t)w * h * 4);
    if (!d->pixels)
        goto done;
    if (FAILED(IWICBitmapSource_CopyPixels(src, NULL, d->width * 4, w * h * 4, d->pixels)))
    {
        free(d->pixels);
        d->pixels = NULL;
        goto done;
    }
    for (UINT i = 0; i < w * h; i++)
    {
        BYTE *p = d->pixels + i * 4;
        unsigned t = 255 - p[3];
        if (t)
        {
            p[0] += (t * 29) / 255;
            p[1] += (t * 25) / 255;
            p[2] += (t * 21) / 255;
        }
    }
done:
    if (meta)
        IWICMetadataQueryReader_Release(meta);
    if (rotator)
        IWICBitmapFlipRotator_Release(rotator);
    if (convert)
        IWICFormatConverter_Release(convert);
    if (scaler)
        IWICBitmapScaler_Release(scaler);
    if (frame)
        IWICBitmapFrameDecode_Release(frame);
    if (decoder)
        IWICBitmapDecoder_Release(decoder);
    if (f)
        IWICImagingFactory_Release(f);
}
static void previewReadText(PreviewData *d)
{
    HANDLE f = CreateFileW(d->path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                           OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return;
    const DWORD limit = 131072;
    BYTE *bytes = malloc(limit + 1);
    DWORD n = 0;
    BOOL ok = bytes && ReadFile(f, bytes, limit + 1, &n, NULL);
    CloseHandle(f);
    if (!ok)
    {
        free(bytes);
        return;
    }
    if (n > limit)
    {
        n = limit;
        cp(d->note, UI(18));
    }
    if (n >= 2 && bytes[0] == 0xff && bytes[1] == 0xfe)
    {
        d->text = calloc(n / 2 + 1, sizeof(WCHAR));
        if (d->text)
            memcpy(d->text, bytes + 2, (n - 2) & ~1u);
    }
    else if (!memchr(bytes, 0, n))
    {
        int skip = n >= 3 && !memcmp(bytes, "\xef\xbb\xbf", 3) ? 3 : 0;
        d->text = calloc(n + 1, sizeof(WCHAR));
        if (d->text && n > skip &&
            !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, (char *)bytes + skip, n - skip, d->text, n))
            MultiByteToWideChar(CP_ACP, 0, (char *)bytes + skip, n - skip, d->text, n);
    }
    free(bytes);
    if (!d->text)
        return;
    size_t len = wcslen(d->text);
    WCHAR *lines = calloc(len * 2 + 1, sizeof(WCHAR));
    if (!lines)
        return;
    for (size_t i = 0, j = 0; i < len; i++)
    {
        if (d->text[i] == '\n' && (!i || d->text[i - 1] != '\r'))
            lines[j++] = '\r';
        lines[j++] = d->text[i];
    }
    free(d->text);
    d->text = lines;
}
static void previewRead(PreviewData *d)
{
    if (d->attr & DIR)
    {
        cp(d->note, UI(19));
        return;
    }
    DWORD a = GetFileAttributesW(d->path);
    if (a == INVALID_FILE_ATTRIBUTES)
    {
        cp(d->note, UI(20));
        return;
    }
    if (a & (FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS | FILE_ATTRIBUTE_RECALL_ON_OPEN))
    {
        cp(d->note, UI(21));
        return;
    }
    if (videoType(d->path)) {
        d->video=1;
        return;
    }
    if (PathMatchSpecW(d->title,L"*.pdf")) {
        if (SUCCEEDED(pdfRender(d->path,d->page,&d->width,&d->height,&d->pixels,&d->pages)))
            fmt(d->note,UI(23),d->page+1,d->pages);
    }
    else if (officeType(d->path)) {
        d->text=officePreview(d->path);
        cp(d->note,officeType(d->path)==4?UI(24):UI(25));
    }
    else if (archiveType(d->path))
    {
        d->text = archiveListing(d->path);
        cp(d->note, UI(26));
    }
    else if (PathMatchSpecW(d->title, L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.ico;*.webp;*.avif;*.heic;*.heif;*.tif;*.tiff;*"
                                      L".jpe;*.jfif;*.wdp;*.jxr"))
        previewDecode(d);
    else if (PathMatchSpecW(d->title,
                            L"*.txt;*.md;*.csv;*.tsv;*.json;*.jsonl;*.yaml;*.yml;*.ini;*.log;*.html;*.htm;*.xml;*.toml;"
                            L"*.css;*.js;*.jsx;*.ts;*.tsx;*.py;*.c;*.cpp;*.h;*.hpp;*.blood;*.rs;*.go;*.ps1;*.cmd;*.bat;"
                            L"*.sh;*.cs;*.java;*.sql;*.svg;*.lua;*.rb;*.php;*.cfg;*.conf;*.srt;LICENSE;README"))
        previewReadText(d);
    if (!d->pixels && !d->text)
        cp(d->note, UI(29));
}
static DWORD WINAPI previewWorker(void *unused)
{
    HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    for (;;)
    {
        AcquireSRWLockExclusive(&previewLock);
        PreviewData *d = previewQueued;
        previewQueued = NULL;
        if (!d)
            previewRunning = 0;
        ReleaseSRWLockExclusive(&previewLock);
        if (!d)
            break;
        previewRead(d);
        AcquireSRWLockExclusive(&previewLock);
        if (d->serial == previewSerial)
        {
            previewResult = d;
            d = NULL;
        }
        ReleaseSRWLockExclusive(&previewLock);
        previewFree(d);
    }
    if (SUCCEEDED(hr))
        CoUninitialize();
    return 0;
}
static void previewClear(void)
{
    videoClose();
    KillTimer(previewWindow, 1);
    AcquireSRWLockExclusive(&previewLock);
    previewSerial++;
    previewFree(previewQueued);
    previewQueued = NULL;
    previewFree(previewResult);
    previewResult = NULL;
    ReleaseSRWLockExclusive(&previewLock);
    if (previewText)
        DestroyWindow(previewText);
    previewText = NULL;
    previewFree(previewCurrent);
    previewCurrent = NULL;
    previewReady = 0;
}
static void previewClose(void)
{
    if (previewWindow)
        DestroyWindow(previewWindow);
}
static void previewSelectPage(int i, UINT page)
{
    if (i < 0 || i >= visible || !previewWindow)
        return;
    previewClear();
    PreviewData *d = calloc(1, sizeof *d);
    if (!d || FAILED(join(d->path, cwd, view[i]->name)))
    {
        free(d);
        previewClose();
        return;
    }
    previewIndex = i;
    ListView_SetItemState(list, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_SetItemState(list, i, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(list, i, FALSE);
    Row *r = view[i];
    cp(d->title, PathFindFileNameW(r->name));
    d->page = page;
    d->index = i;
    d->count = visible;
    d->attr = r->attr;
    if (r->state == 1 || r->state == 3)
        cp(d->size, UI(19));
    else
        pretty(r->bytes, d->size);
    FILETIME local;
    SYSTEMTIME t;
    if (FileTimeToLocalFileTime(&r->time, &local) && FileTimeToSystemTime(&local, &t))
        fmt(d->date, L"%02d.%02d.%04d   %02d:%02d", t.wDay, t.wMonth, t.wYear, t.wHour, t.wMinute);
    RECT client;
    GetClientRect(previewWindow, &client);
    d->width = max(1, min(2400, client.right - px(36)));
    d->height = max(1, min(1800, client.bottom - px(126)));
    SetWindowTextW(previewWindow, d->title);
    AcquireSRWLockExclusive(&previewLock);
    d->serial = previewSerial;
    previewQueued = d;
    if (!previewRunning)
    {
        HANDLE thread = CreateThread(NULL, 0, previewWorker, NULL, 0, NULL);
        if (thread)
        {
            previewRunning = 1;
            CloseHandle(thread);
        }
        else
        {
            previewResult = d;
            previewQueued = NULL;
            cp(d->note, UI(31));
        }
    }
    ReleaseSRWLockExclusive(&previewLock);
    SetTimer(previewWindow, 1, 18, NULL);
    InvalidateRect(previewWindow, NULL, FALSE);
}
static void previewSelect(int i) { previewSelectPage(i,0); }
static RECT previewButton(int id, int width)
{
    int x = width - px(52 + (2 - id) * 40);
    return (RECT){x, px(10), x + px(34), px(44)};
}
static int previewHit(HWND h, LPARAM l)
{
    POINT p = {GET_X_LPARAM(l), GET_Y_LPARAM(l)};
    RECT r;
    GetClientRect(h, &r);
    for (int i = 0; i < 3; i++)
    {
        RECT b = previewButton(i, r.right);
        if (PtInRect(&b, p))
            return i;
    }
    return -1;
}
static void previewLabel(HDC dc, RECT r, HFONT face, const WCHAR *s, COLORREF color, UINT align)
{
    SetTextColor(dc, color);
    SelectObject(dc, face);
    DrawTextW(dc, s, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS | align);
}
static void previewPaint(HWND h, HDC dc)
{
    RECT r;
    GetClientRect(h, &r);
    int w = r.right, b = r.bottom;
    int a = px(54), z = b - px(42);
    int save = SaveDC(dc);
    SetBkMode(dc, TRANSPARENT);
    const COLORREF ink = RGB(240, 245, 247), quietInk = RGB(163, 180, 190), mint = RGB(117, 220, 191),
                   base = RGB(21, 25, 29);
    HBRUSH bg = GetStockObject(DC_BRUSH);
    SetDCBrushColor(dc, base);
    FillRect(dc, &r, bg);
    SetDCBrushColor(dc, RGB(31, 37, 43));
    FillRect(dc, &(RECT){0, 0, w, a}, bg);
    FillRect(dc, &(RECT){0, z, w, b}, bg);
    SetDCBrushColor(dc, RGB(56, 65, 72));
    FillRect(dc, &(RECT){0, a - 1, w, a}, bg);
    FillRect(dc, &(RECT){0, z, w, z + 1}, bg);
    FrameRect(dc, &r, bg);
    if (previewCurrent)
    {
        PreviewData *d = previewCurrent;
        WCHAR position[64], meta[200];
        fmt(position, L"%d   /   %d", d->index + 1, d->count);
        previewLabel(dc, (RECT){px(21), 0, w - px(264), a}, previewTitle, d->title, ink, DT_LEFT);
        previewLabel(dc, (RECT){w - px(259), 0, w - px(150), a}, bold, position, mint, DT_RIGHT);
        if (d->pixels)
        {
            BITMAPINFO bi = {0};
            bi.bmiHeader =
                (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), (LONG)d->width, -(LONG)d->height, 1, 32, BI_RGB};
            int x = (w - (int)d->width) / 2, y = a + (z - a - (int)d->height) / 2;
            SetDIBitsToDevice(dc, x, y, d->width, d->height, 0, 0, 0, d->height, d->pixels, &bi, DIB_RGB_COLORS);
            if(d->pages) fmt(meta,L"%s     ·     %s",d->note,d->size);
            else fmt(meta, L"%u × %u px     ·     %s     ·     %s", d->sourceWidth, d->sourceHeight, d->size, d->date);
        }
        else
        {
            if (!d->text)
                previewLabel(dc, (RECT){px(20), a, w - px(20), z}, previewTitle, d->note, quietInk, DT_CENTER);
            if (*d->note && d->text)
                fmt(meta, L"%s     ·     %s     ·     %s", d->note, d->size, d->date);
            else
                fmt(meta, L"%s     ·     %s", d->size, d->date);
        }
        previewLabel(dc, (RECT){px(21), z, w - px(212), b}, font, meta, quietInk, DT_LEFT);
        previewLabel(dc, (RECT){w - px(210), z, w - px(21), b}, font, UI(36), quietInk, DT_RIGHT);
    }
    else
        previewLabel(dc, r, font, UI(37), quietInk, DT_CENTER);
    SelectObject(dc, GetStockObject(NULL_PEN));
    SelectObject(dc, bg);
    for (int i = 0; i < 3; i++)
    {
        RECT pill = previewButton(i, w);
        SetDCBrushColor(dc, previewHover == i ? RGB(64, 78, 87) : RGB(42, 50, 58));
        RoundRect(dc, pill.left, pill.top, pill.right, pill.bottom, px(10), px(10));
        previewLabel(dc, pill, previewGlyph, i == 0 ? L"\ue76b" : i == 1 ? L"\ue76c" : L"\ue711", ink, DT_CENTER);
    }
    RestoreDC(dc, save);
}
static void previewStep(int delta)
{
    if (visible > 1)
        previewSelect((previewIndex + visible + delta) % visible);
}
static LRESULT CALLBACK previewProc(HWND h, UINT message, WPARAM w, LPARAM l)
{
    switch (message)
    {
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(h, &ps);
        previewPaint(h, dc);
        EndPaint(h, &ps);
        return 0;
    }
    case WM_PRINTCLIENT:
        previewPaint(h, (HDC)w);
        return 0;
    case WM_TIMER: {
        AcquireSRWLockExclusive(&previewLock);
        PreviewData *d = previewResult;
        previewResult = NULL;
        ReleaseSRWLockExclusive(&previewLock);
        if (!d)
            return 0;
        KillTimer(h, 1);
        previewCurrent = d;
        if(d->video && !videoOpen(h,d->path)) cp(d->note,UI(41));
        if (d->text)
        {
            RECT r;
            GetClientRect(h, &r);
            previewText = CreateWindowExW(0, L"EDIT", L"",
                                          WS_VISIBLE | WS_CHILD | WS_VSCROLL | WS_HSCROLL | ES_NOHIDESEL | ES_READONLY |
                                              ES_MULTILINE | ES_AUTOHSCROLL | ES_AUTOVSCROLL,
                                          px(20), px(68), r.right - px(40), r.bottom - px(123), h, NULL,
                                          GetModuleHandleW(NULL), NULL);
            if (previewText)
            {
                SendMessageW(previewText, WM_SETFONT, (WPARAM)previewMono, 0);
                SendMessageW(previewText, EM_SETLIMITTEXT, 1048576, 0);
                SetWindowTextW(previewText, d->text);
                SendMessageW(previewText, EM_SETSEL, 0, 0);
                SetWindowTheme(previewText, L"DarkMode_Explorer", NULL);
            }
        }
        previewReady = 1;
        InvalidateRect(h, NULL, FALSE);
        UpdateWindow(h);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)w, RGB(230, 239, 243));
        SetBkColor((HDC)w, RGB(21, 25, 29));
        return (LRESULT)previewPaper;
    case WM_MOUSEMOVE: {
        int target = previewHit(h, l);
        if (previewHover != target)
        {
            previewHover = target;
            InvalidateRect(h, NULL, FALSE);
            TRACKMOUSEEVENT track = {sizeof track, TME_LEAVE, h, 0};
            TrackMouseEvent(&track);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        previewHover = -1;
        InvalidateRect(h, NULL, FALSE);
        return 0;
    case WM_LBUTTONDOWN: {
        int target = previewHit(h, l);
        if (target == 2)
            previewClose();
        else if (target >= 0)
            previewStep(target == 1 ? 1 : -1);
        else if (GET_Y_LPARAM(l) < px(54))
            SendMessageW(h, WM_NCLBUTTONDOWN, HTCAPTION, l);
        return 0;
    }
    case WM_MOUSEWHEEL:
        if (previewText)
            SendMessageW(previewText, EM_LINESCROLL, 0, GET_WHEEL_DELTA_WPARAM(w) > 0 ? -3 : 3);
        else
            previewStep(GET_WHEEL_DELTA_WPARAM(w) > 0 ? -1 : 1);
        return 0;
    case WM_CLOSE:
        previewClose();
        return 0;
    case WM_DESTROY:
        previewClear();
        previewWindow = NULL;
        DeleteObject(previewTitle);
        DeleteObject(previewMono);
        DeleteObject(previewGlyph);
        DeleteObject(previewPaper);
        previewHover = -1;
        return 0;
    }
    return DefWindowProcW(h, message, w, l);
}
static int previewKey(MSG *m)
{
    if (!previewWindow)
        return 0;
    if (m->message == WM_LBUTTONDOWN || m->message == WM_RBUTTONDOWN || m->message == WM_MBUTTONDOWN)
    {
        if (m->hwnd != previewWindow && !IsChild(previewWindow, m->hwnd))
            previewClose();
        return 0;
    }
    if (m->message != WM_KEYDOWN)
        return 0;
    if(videoKey((int)m->wParam)) return 1;
    if(previewCurrent && previewCurrent->pages && (m->wParam==VK_PRIOR || m->wParam==VK_NEXT)) {
        int page=(int)previewCurrent->page+(m->wParam==VK_NEXT?1:-1);
        if(page>=0 && page<(int)previewCurrent->pages) previewSelectPage(previewIndex,(UINT)page);
        return 1;
    }
    switch (m->wParam)
    {
    case VK_ESCAPE:
    case VK_SPACE:
        if (!(m->lParam & (1L << 30)))
            previewClose();
        return 1;
    case VK_LEFT:
    case VK_RIGHT:
        previewStep(m->wParam == VK_LEFT ? -1 : 1);
        return 1;
    case VK_UP:
    case VK_DOWN:
    case VK_PRIOR:
    case VK_NEXT:
        if (previewText)
            SendMessageW(previewText, WM_VSCROLL,
                         m->wParam == VK_UP      ? SB_LINEUP
                         : m->wParam == VK_DOWN  ? SB_LINEDOWN
                         : m->wParam == VK_PRIOR ? SB_PAGEUP
                                                 : SB_PAGEDOWN,
                         0);
        else
            previewStep(m->wParam == VK_UP || m->wParam == VK_PRIOR ? -1 : 1);
        return 1;
    default:
        if (previewText && GetKeyState(VK_CONTROL) < 0)
        {
            if (m->wParam == 'A')
                SendMessageW(previewText, EM_SETSEL, 0, -1);
            if (m->wParam == 'C')
                SendMessageW(previewText, WM_COPY, 0, 0);
        }
        return 1;
    }
}
static void previewOpen(void)
{
    if (previewWindow)
    {
        previewClose();
        return;
    }
    int i = selected();
    if (i < 0 || i >= visible)
        return;
    WNDCLASSW cls = {.lpfnWndProc = previewProc,
                     .hInstance = GetModuleHandleW(NULL),
                     .lpszClassName = L"VeyndirQuickLook",
                     .hCursor = LoadCursorW(NULL, IDC_ARROW),
                     .style = CS_DROPSHADOW};
    RegisterClassW(&cls);
    RECT client;
    GetClientRect(win, &client);
    POINT pt = {0, 0};
    ClientToScreen(win, &pt);
    int width = min(px(1200), max(px(580), client.right - px(112)));
    int height = min(px(920), max(px(318), client.bottom - px(76)));
    previewWindow = CreateWindowExW(WS_EX_TOOLWINDOW, cls.lpszClassName, UI(45), WS_POPUP | WS_CLIPCHILDREN,
                                    pt.x + (client.right - width) / 2, pt.y + (client.bottom - height) / 2, width,
                                    height, win, NULL, cls.hInstance, NULL);
    if (!previewWindow)
        return;
    previewTitle =
        CreateFontW(-px(16), 0, 0, 0, 600, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
    previewGlyph =
        CreateFontW(-px(14), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe MDL2 Assets");
    previewMono = CreateFontW(-px(15), 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Consolas");
    previewPaper = CreateSolidBrush(RGB(21, 25, 29));
    previewSelect(i);
    if (previewWindow && IsWindowVisible(win))
    {
        ShowWindow(previewWindow, SW_SHOW);
        SetFocus(previewWindow);
    }
}
