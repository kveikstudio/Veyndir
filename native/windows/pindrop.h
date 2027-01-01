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
DWORD lx_pin_dispatch(IDataObject *data, int hover, DWORD allowed)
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
_Static_assert(offsetof(PinTarget,hovering)==12 && sizeof(POINTL)==8,"Blood IDropTarget ABI");
extern HRESULT STDMETHODCALLTYPE lx_pin_over(IDropTarget *,DWORD,POINTL,DWORD *);
extern HRESULT STDMETHODCALLTYPE lx_pin_enter(IDropTarget *,IDataObject *,DWORD,POINTL,DWORD *);
extern HRESULT STDMETHODCALLTYPE lx_pin_leave(IDropTarget *);
extern HRESULT STDMETHODCALLTYPE lx_pin_commit(IDropTarget *,IDataObject *,DWORD,POINTL,DWORD *);
extern LRESULT CALLBACK lx_win_pin(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
extern void lx_register_pin_drop(HWND, IDropTarget *, SUBCLASSPROC);
void lx_places_register(void)
{
    static IDropTargetVtbl methods = {pinQuery, pinAddRef, pinRelease, lx_pin_enter, lx_pin_over, lx_pin_leave, lx_pin_commit};
    static PinTarget target = {{&methods}, 1, FALSE};
    lx_register_pin_drop(side, &target.iface, lx_win_pin);
}
