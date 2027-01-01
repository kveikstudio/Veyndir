// The sidebar represents links, not destination folders. Never return MOVE,
// never copy the data, and never invoke the target folder's shell handler.
#pragma once

typedef struct
{
    IDropTarget iface;
    LONG refs;
    BOOL hovering;
} PinTarget;

typedef struct { IDataObject *data; STGMEDIUM medium; } PinData;

HDROP lx_pin_acquire(PinData *ctx)
{
    FORMATETC type = {CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    if (!ctx->data || FAILED(IDataObject_GetData(ctx->data, &type, &ctx->medium))) return NULL;
    if (!ctx->medium.hGlobal) { ReleaseStgMedium(&ctx->medium); return NULL; }
    return (HDROP)ctx->medium.hGlobal;
}
void lx_pin_release(PinData *ctx) { ReleaseStgMedium(&ctx->medium); }
const WCHAR *lx_pin_place(int i) { return i >= 0 && i < placeCount ? places[i] : NULL; }
void lx_pin_reload(void) { pins(); }
void lx_pin_format(WCHAR *text, int added, int full, int skipped)
{
    StringCchPrintfW(text, 240, UI(520), (UINT)added, full ? UI(full) : L"", skipped ? UI(skipped) : L"");
}
extern DWORD lx_pin_drop(PinData *, int, DWORD, HWND, HWND, const WCHAR *, size_t, const WCHAR *, size_t, int);
static DWORD pinDispatch(IDataObject *data, int hover, DWORD allowed)
{
    PinData ctx = {.data=data};
    return lx_pin_drop(&ctx, hover, allowed, side, status, pinFile, wcslen(pinFile)+1,
                       cwd, wcslen(cwd)+1, (int)ARRAYSIZE(places)-basePlaces);
}

static ULONG STDMETHODCALLTYPE pinAddRef(IDropTarget *p)
{
    return InterlockedIncrement(&((PinTarget *)p)->refs);
}
static ULONG STDMETHODCALLTYPE pinRelease(IDropTarget *p)
{
    // The target has static storage for the lifetime of the sidebar.
    return InterlockedDecrement(&((PinTarget *)p)->refs);
}
static HRESULT STDMETHODCALLTYPE pinQuery(IDropTarget *p, REFIID iid, void **out)
{
    if (!out)
        return E_POINTER;
    *out = NULL;
    if (!IsEqualIID(iid, &IID_IUnknown) && !IsEqualIID(iid, &IID_IDropTarget))
        return E_NOINTERFACE;
    *out = p;
    pinAddRef(p);
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE pinOver(IDropTarget *p, DWORD keys, POINTL pt, DWORD *effect)
{
    if (!effect)
        return E_POINTER;
    *effect = ((PinTarget *)p)->hovering ? *effect & DROPEFFECT_LINK : DROPEFFECT_NONE;
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE pinEnter(IDropTarget *p, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect)
{
    ((PinTarget *)p)->hovering = pinDispatch(data, 1, effect ? *effect : 0) != 0;
    return pinOver(p, keys, pt, effect);
}
static HRESULT STDMETHODCALLTYPE pinLeave(IDropTarget *p)
{
    ((PinTarget *)p)->hovering = FALSE;
    summary();
    return S_OK;
}
static HRESULT STDMETHODCALLTYPE pinDrop(IDropTarget *p, IDataObject *data, DWORD keys, POINTL pt, DWORD *effect)
{
    if (!effect) return E_POINTER;
    ((PinTarget *)p)->hovering = FALSE;
    *effect = pinDispatch(data, 0, *effect);
    return S_OK;
}
extern LRESULT CALLBACK lx_win_pin(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
extern void lx_register_pin_drop(HWND, IDropTarget *, SUBCLASSPROC);
static void registerPinDrop(void)
{
    static IDropTargetVtbl methods = {pinQuery, pinAddRef, pinRelease, pinEnter, pinOver, pinLeave, pinDrop};
    static PinTarget target = {{&methods}, 1, FALSE};
    lx_register_pin_drop(side, &target.iface, lx_win_pin);
}
