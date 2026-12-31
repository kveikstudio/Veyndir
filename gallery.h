// The list owns no image pixels. A transparent image-list slot establishes
// native hit testing and the selection rectangle. Draw only the visible rows.
#pragma once
#include <wincodec.h>

#define GAL_READY (WM_APP + 42)
#define GAL_CAP 144
static int gallery;
static HIMAGELIST galImages;
static HICON galFolder, galFile;
static LONG galToken;
static U galClock;
typedef struct
{
    int item, w, h;
    LONG token;
    U stamp;
    BYTE *data;
} GalTile;
typedef struct GalRequest
{
    struct GalRequest *next;
    HWND recipient;
    GalTile tile;
    WCHAR name[1];
} GalRequest;
static GalTile galCache[GAL_CAP];
static GalRequest *galHead;
static SRWLOCK galLock = SRWLOCK_INIT;
static CONDITION_VARIABLE galWork = CONDITION_VARIABLE_INIT;
static int galRunning;

// Keep the codec library completely unloaded in list mode. WIC receives a
// non-recalling handle, never a path which could trigger a cloud download.
static const GUID galClass = {0xcacaf262, 0x9370, 0x4615, {0xa1, 0x3b, 0x9f, 0x55, 0x39, 0xda, 0x4c, 0x0a}};
static const GUID galIID = {0xec5ec8a9, 0xc395, 0x4314, {0x9c, 0x77, 0x54, 0xd7, 0xa9, 0x35, 0xff, 0x70}};
static const GUID galBGRA = {0x6fddc324, 0x4e03, 0x4bfe, {0xb1, 0x85, 0x3d, 0x77, 0x76, 0x8d, 0xc9, 0x10}};
#define GAL_SKIP                                                                                                       \
    (DIR | LINK | FILE_ATTRIBUTE_OFFLINE | FILE_ATTRIBUTE_RECALL_ON_OPEN | FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS)
static void galDecode(IWICImagingFactory *f, GalRequest *q)
{
    if (!f)
        return;
    HANDLE fd = CreateFileW(q->name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, NULL,
                            OPEN_EXISTING, FILE_FLAG_OPEN_NO_RECALL | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
    if (fd == INVALID_HANDLE_VALUE)
        return;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICBitmapScaler *scaler = NULL;
    IWICFormatConverter *convert = NULL;
    UINT w, h;
    BY_HANDLE_FILE_INFORMATION stat;
    if (!GetFileInformationByHandle(fd, &stat) || (stat.dwFileAttributes & GAL_SKIP) || stat.nFileSizeHigh ||
        stat.nFileSizeLow > 64 * 1024 * 1024 ||
        FAILED(IWICImagingFactory_CreateDecoderFromFileHandle(f, (ULONG_PTR)fd, NULL, WICDecodeMetadataCacheOnDemand,
                                                              &decoder)) ||
        FAILED(IWICBitmapDecoder_GetFrame(decoder, 0, &frame)) ||
        FAILED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) || !w || !h || (U)w * h > 64000000 || w > 65535 ||
        h > 65535)
        goto cleanup;
    // At most ~80 KiB per cached thumbnail, independent of screen DPI.
    int dw = min(168, (int)w), dh = max(1, MulDiv(dw, h, w));
    if (dh > 118)
    {
        dh = 118;
        dw = max(1, MulDiv(dh, w, h));
    }
    if (FAILED(IWICImagingFactory_CreateBitmapScaler(f, &scaler)) ||
        FAILED(
            IWICBitmapScaler_Initialize(scaler, (IWICBitmapSource *)frame, dw, dh, WICBitmapInterpolationModeFant)) ||
        FAILED(IWICImagingFactory_CreateFormatConverter(f, &convert)) ||
        FAILED(IWICFormatConverter_Initialize(convert, (IWICBitmapSource *)scaler, &galBGRA, WICBitmapDitherTypeNone,
                                              NULL, 0, WICBitmapPaletteTypeCustom)))
        goto cleanup;
    BYTE *p = malloc(dw * dh * 4);
    if (!p)
        goto cleanup;
    if (FAILED(IWICFormatConverter_CopyPixels(convert, NULL, dw * 4, dw * dh * 4, p)))
    {
        free(p);
        goto cleanup;
    }
    for (int k = 0; k < dw * dh * 4; k += 4)
    {
        int bg = 255 - p[k + 3];
        p[k] += bg;
        p[k + 1] += bg;
        p[k + 2] += bg;
    }
    q->tile.data = p;
    q->tile.w = dw;
    q->tile.h = dh;
cleanup:
    if (convert)
        IWICFormatConverter_Release(convert);
    if (scaler)
        IWICBitmapScaler_Release(scaler);
    if (frame)
        IWICBitmapFrameDecode_Release(frame);
    if (decoder)
        IWICBitmapDecoder_Release(decoder);
    CloseHandle(fd);
}
static DWORD WINAPI galWorker(void *unused)
{
    HRESULT init = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IWICImagingFactory *factory = NULL;
    if (SUCCEEDED(init))
        CoCreateInstance(&galClass, NULL, CLSCTX_INPROC_SERVER, &galIID, (void **)&factory);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
    for (;;)
    {
        AcquireSRWLockExclusive(&galLock);
        while (!galHead)
        {
            if (!SleepConditionVariableSRW(&galWork, &galLock, 4000, 0) && !galHead)
            {
                galRunning = 0;
                ReleaseSRWLockExclusive(&galLock);
                if (factory)
                    IWICImagingFactory_Release(factory);
                if (SUCCEEDED(init))
                    CoUninitialize();
                return 0;
            }
        }
        GalRequest *q = galHead;
        galHead = q->next;
        ReleaseSRWLockExclusive(&galLock);
        galDecode(factory, q);
        if (!PostMessageW(q->recipient, GAL_READY, 0, (LPARAM)q))
        {
            free(q->tile.data);
            free(q);
        }
    }
}
static void galleryReset(void)
{
    AcquireSRWLockExclusive(&galLock);
    while (galHead)
    {
        GalRequest *q = galHead;
        galHead = q->next;
        free(q);
    }
    ReleaseSRWLockExclusive(&galLock);
    for (int i = 0; i < GAL_CAP; i++)
    {
        free(galCache[i].data);
        galCache[i] = (GalTile){0};
    }
}
static LRESULT galleryReady(void *ptr)
{
    GalRequest *q = ptr;
    if (!q)
        return 0;
    for (int i = 0; i < GAL_CAP; i++)
    {
        GalTile *g = &galCache[i];
        if (g->token != q->tile.token)
            continue;
        g->data = q->tile.data;
        g->w = q->tile.w;
        g->h = q->tile.h;
        q->tile.data = NULL;
        if (gallery && g->item < visible)
            ListView_RedrawItems(list, g->item, g->item);
        break;
    }
    free(q->tile.data);
    free(q);
    return 0;
}
static GalTile *galGet(int i)
{
    Row *r = view[i];
    if ((r->attr & GAL_SKIP) || r->bytes > 64 * 1024 * 1024 ||
        !PathMatchSpecW(r->name,
                        L"*.png;*.jpg;*.jpeg;*.bmp;*.gif;*.tiff;*.tif;*.webp;*.heic;*.avif;*.ico;*.jpe;*.jfif"))
        return NULL;
    GalTile *slot = galCache;
    for (int k = 0; k < GAL_CAP; k++)
    {
        GalTile *g = &galCache[k];
        if (g->token && g->item == i)
        {
            g->stamp = ++galClock;
            return g;
        }
        if (g->stamp < slot->stamp)
            slot = g;
    }
    // Do not repeatedly evict and decode thumbnails on wall-sized displays.
    if (slot->token)
    {
        RECT area, bounds;
        GetClientRect(list, &area);
        if (ListView_GetItemRect(list, slot->item, &bounds, LVIR_BOUNDS) && IntersectRect(&bounds, &area, &bounds))
        {
            slot = NULL;
            for (int k = 0; k < GAL_CAP; k++)
            {
                GalTile *g = &galCache[k];
                if (!ListView_GetItemRect(list, g->item, &bounds, LVIR_BOUNDS) ||
                    !IntersectRect(&bounds, &area, &bounds))
                {
                    slot = g;
                    break;
                }
            }
            if (!slot)
                return NULL;
        }
    }
    size_t len = wcslen(cwd) + wcslen(r->name) + 2;
    if (len >= N)
        return NULL;
    GalRequest *q = calloc(1, sizeof *q + len * sizeof(WCHAR));
    if (!q)
        return NULL;
    StringCchPrintfW(q->name, len, L"%s%s%s", cwd, cwd[wcslen(cwd) - 1] == '\\' ? L"" : L"\\", r->name);
    q->recipient = win;
    LONG oldToken = slot->token;
    free(slot->data);
    *slot = (GalTile){.token = InterlockedIncrement(&galToken), .item = i, .stamp = ++galClock};
    q->tile = *slot;
    AcquireSRWLockExclusive(&galLock);
    GalRequest **pp = &galHead;
    while (*pp)
    {
        if ((*pp)->tile.token == oldToken)
        {
            GalRequest *drop = *pp;
            *pp = drop->next;
            free(drop);
        }
        else
            pp = &(*pp)->next;
    }
    q->next = galHead;
    galHead = q;
    if (!galRunning)
    {
        HANDLE thread = CreateThread(NULL, 0, galWorker, NULL, 0, NULL);
        if (thread)
        {
            galRunning = 1;
            CloseHandle(thread);
        }
    }
    WakeConditionVariable(&galWork);
    ReleaseSRWLockExclusive(&galLock);
    return slot;
}
static int galleryImage(int row)
{
    return gallery ? 0 : ((view[row]->attr & DIR) ? 0 : 1);
}
static LRESULT galleryNotify(NMHDR *nm)
{
    NMLVCUSTOMDRAW *cd = (void *)nm;
    if (!gallery)
        return CDRF_DODEFAULT;
    if (cd->nmcd.dwDrawStage == CDDS_PREPAINT)
        return CDRF_NOTIFYITEMDRAW;
    if (cd->nmcd.dwDrawStage != CDDS_ITEMPREPAINT)
        return CDRF_DODEFAULT;
    int i = (int)cd->nmcd.dwItemSpec;
    if (i < 0 || i >= visible)
        return CDRF_DODEFAULT;
    RECT icon;
    if (!ListView_GetItemRect(list, i, &icon, LVIR_ICON))
        return CDRF_DODEFAULT;
    HDC dc = cd->nmcd.hdc;
    int cx = (icon.left + icon.right) / 2, cy = (icon.top + icon.bottom) / 2;
    RECT tile = {cx - px(90), cy - px(62), cx + px(90), cy + px(87)};
    if (!RectVisible(dc, &tile))
        return CDRF_SKIPDEFAULT;
    int chosen = (ListView_GetItemState(list, i, LVIS_SELECTED) != 0);
    int hot = (ListView_GetHotItem(list) == i);
    int saved = SaveDC(dc);
    SelectObject(dc, GetStockObject(DC_PEN));
    SelectObject(dc, GetStockObject(DC_BRUSH));
    SetDCPenColor(dc, chosen ? teal : edge);
    SetDCBrushColor(dc, chosen ? highlight : hot ? panelColor : surface);
    RoundRect(dc, tile.left, tile.top, tile.right, tile.bottom, px(14), px(14));
    GalTile *g = galGet(i);
    if (g && g->data)
    {
        BITMAPINFO bi = {0};
        bi.bmiHeader = (BITMAPINFOHEADER){sizeof(BITMAPINFOHEADER), g->w, -g->h, 1, 32, BI_RGB};
        int w = px(g->w), h = px(g->h);
        SetStretchBltMode(dc, HALFTONE);
        SetBrushOrgEx(dc, 0, 0, NULL);
        StretchDIBits(dc, cx - w / 2, cy - h / 2, w, h, 0, 0, g->w, g->h, g->data, &bi, DIB_RGB_COLORS, SRCCOPY);
    }
    else
    {
        int dim = px(52);
        DrawIconEx(dc, cx - dim / 2, cy - dim / 2, (view[i]->attr & DIR) ? galFolder : galFile, dim, dim, 0, NULL,
                   DI_NORMAL);
    }
    RECT name = {tile.left + px(6), cy + px(59), tile.right - px(6), tile.bottom - px(3)};
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, chosen ? teal : ink);
    SelectObject(dc, chosen ? bold : font);
    DrawTextW(dc, view[i]->name, -1, &name, DT_CENTER | DT_NOPREFIX | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    tagsTile(dc,i,tile);
    RestoreDC(dc, saved);
    return CDRF_SKIPDEFAULT;
}
static void gallerySpacing(void){
 RECT rc;GetClientRect(list,&rc);int width=rc.right-GetSystemMetrics(SM_CXVSCROLL)-px(6);
 int cols=max(1,width/px(186));
 ListView_SetIconSpacing(list,max(px(184),width/cols),px(164));
}
static void galleryMode(int on)
{
    if (!!on == gallery)
        return;
    int pos = selected();
    SendMessageW(list, WM_SETREDRAW, FALSE, 0);
    gallery = !!on;
    galleryReset();
    if (gallery)
    {
        SHSTOCKICONINFO si = {.cbSize = sizeof si};
        if (SUCCEEDED(SHGetStockIconInfo(SIID_FOLDER, SHGSI_ICON | SHGSI_LARGEICON, &si)))
            galFolder = si.hIcon;
        if (SUCCEEDED(SHGetStockIconInfo(SIID_DOCNOASSOC, SHGSI_ICON | SHGSI_LARGEICON, &si)))
            galFile = si.hIcon;
        galImages = ImageList_Create(px(176), px(124), ILC_COLOR32, 1, 1);
        ImageList_SetImageCount(galImages, 1);
        ListView_SetImageList(list, galImages, LVSIL_NORMAL);
        SetWindowLongPtrW(list, GWL_STYLE, GetWindowLongPtrW(list, GWL_STYLE) | LVS_AUTOARRANGE);
        ListView_SetView(list, LV_VIEW_ICON);
        gallerySpacing();
        ListView_Arrange(list, LVA_DEFAULT);
    }
    else
    {
        ListView_SetView(list, LV_VIEW_DETAILS);
        ListView_SetImageList(list, NULL, LVSIL_NORMAL);
        if (galImages)
            ImageList_Destroy(galImages);
        galImages = NULL;
        if (galFolder)
            DestroyIcon(galFolder);
        galFolder = NULL;
        if (galFile)
            DestroyIcon(galFile);
        galFile = NULL;
    }
    SendMessageW(list, WM_SETREDRAW, TRUE, 0);
    if (pos >= 0)
        ListView_EnsureVisible(list, pos, FALSE);
    SetFocus(list);
    RedrawWindow(list, NULL, NULL, RDW_ERASE | RDW_INVALIDATE | RDW_ALLCHILDREN);
}
