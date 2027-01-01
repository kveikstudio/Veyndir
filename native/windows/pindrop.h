// The sidebar represents links, not destination folders. Never return MOVE.
#pragma once
typedef struct { IDropTarget iface; LONG refs; BOOL hovering; } PinTarget;

_Static_assert(offsetof(PinTarget,hovering)==12 && sizeof(POINTL)==8,"Blood IDropTarget ABI");
_Static_assert(offsetof(IDataObjectVtbl,GetData)==24 && sizeof(FORMATETC)==32 &&
    offsetof(FORMATETC,dwAspect)==16 && offsetof(FORMATETC,lindex)==20 &&
    offsetof(FORMATETC,tymed)==24 && sizeof(STGMEDIUM)==24 &&
    offsetof(STGMEDIUM,hGlobal)==8,"Blood CF_HDROP ABI");

const WCHAR *lx_pin_place(int i) { return i >= 0 && i < placeCount ? places[i] : NULL; }
void lx_pin_reload(void) { pins(); }
extern DWORD lx_pin_drop(IDataObject *,int,DWORD,HWND,HWND,const WCHAR *,size_t,const WCHAR *,size_t,int);
DWORD lx_pin_dispatch(IDataObject *data,int hover,DWORD allowed)
{
    return lx_pin_drop(data,hover,allowed,side,status,pinFile,wcslen(pinFile)+1,
                       cwd,wcslen(cwd)+1,(int)ARRAYSIZE(places)-basePlaces);
}

ULONG STDMETHODCALLTYPE lx_pin_retain(IDropTarget *p){return InterlockedIncrement(&((PinTarget *)p)->refs);}
static ULONG STDMETHODCALLTYPE pinRelease(IDropTarget *p){return InterlockedDecrement(&((PinTarget *)p)->refs);}
extern HRESULT STDMETHODCALLTYPE lx_pin_query(IDropTarget *,REFIID,void **);
extern HRESULT STDMETHODCALLTYPE lx_pin_over(IDropTarget *,DWORD,POINTL,DWORD *);
extern HRESULT STDMETHODCALLTYPE lx_pin_enter(IDropTarget *,IDataObject *,DWORD,POINTL,DWORD *);
extern HRESULT STDMETHODCALLTYPE lx_pin_leave(IDropTarget *);
extern HRESULT STDMETHODCALLTYPE lx_pin_commit(IDropTarget *,IDataObject *,DWORD,POINTL,DWORD *);
extern LRESULT CALLBACK lx_win_pin(HWND,UINT,WPARAM,LPARAM,UINT_PTR,DWORD_PTR);
extern void lx_register_pin_drop(HWND, IDropTarget *, SUBCLASSPROC);
void lx_places_register(void)
{
    static IDropTargetVtbl methods = {lx_pin_query, lx_pin_retain, pinRelease, lx_pin_enter, lx_pin_over, lx_pin_leave, lx_pin_commit};
    static PinTarget target = {{&methods}, 1, FALSE};
    lx_register_pin_drop(side, &target.iface, lx_win_pin);
}
