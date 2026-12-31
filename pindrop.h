// The sidebar represents links, not destination folders. Never return MOVE,
// never copy the data, and never invoke the target folder's shell handler.
#pragma once

typedef struct
{
    IDropTarget iface;
    LONG refs;
    BOOL hovering;
} PinTarget;

typedef struct
{
    WCHAR folders[10][MAX_PATH];
    UINT used, duplicates, ignored, overflow;
    int last;
} PinBatch;

static int pinIndex(const WCHAR *path)
{
    for (int i = 0; i < placeCount; i++)
        if (!lstrcmpiW(places[i], path))
            return i;
    return -1;
}

static void pinCandidates(IDataObject *data, PinBatch *batch)
{
    batch->last = -1;
    FORMATETC type = {CF_HDROP, NULL, DVASPECT_CONTENT, -1, TYMED_HGLOBAL};
    STGMEDIUM stg = {0};
    if (!data || FAILED(IDataObject_GetData(data, &type, &stg)))
        return;
    HDROP drop = (HDROP)stg.hGlobal;
    UINT countPaths = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
    for (UINT i = 0; i < countPaths; i++)
    {
        WCHAR raw[MAX_PATH], path[MAX_PATH];
        UINT size = DragQueryFileW(drop, i, NULL, 0);
        if (!size || size >= MAX_PATH || DragQueryFileW(drop, i, raw, MAX_PATH) != size ||
            PathIsRelativeW(raw) || wcspbrk(raw, L"\r\n"))
        {
            batch->ignored++;
            continue;
        }
        DWORD length = GetFullPathNameW(raw, MAX_PATH, path, NULL);
        if (!length || length >= MAX_PATH)
        {
            batch->ignored++;
            continue;
        }
        PathRemoveBackslashW(path);
        int idx = pinIndex(path);
        if (idx >= 0)
        {
            batch->duplicates++;
            batch->last = idx;
            continue;
        }
        UINT k = 0;
        while (k < batch->used && lstrcmpiW(batch->folders[k], path))
            k++;
        if (k < batch->used)
        {
            batch->duplicates++;
            continue;
        }
        DWORD attr = GetFileAttributesW(path);
        if (attr == INVALID_FILE_ATTRIBUTES || !(attr & FILE_ATTRIBUTE_DIRECTORY))
        {
            batch->ignored++;
            continue;
        }
        if (batch->used >= ARRAYSIZE(batch->folders))
        {
            batch->overflow++;
            continue;
        }
        StringCchCopyW(batch->folders[batch->used++], MAX_PATH, path);
    }
    ReleaseStgMedium(&stg);
}

// Re-read the current INI before inserting. Another Veyndir window might have
// made changes since this one was opened. Only unoccupied keys are eligible.
static UINT pinCommit(PinBatch *batch)
{
    if (!*pinFile || !batch->used)
        return 0;
    HANDLE fd = CreateFileW(pinFile, GENERIC_WRITE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
    if (fd != INVALID_HANDLE_VALUE)
    {
        WORD bom = 0xFEFF;
        DWORD written;
        BOOL ok = WriteFile(fd, &bom, sizeof bom, &written, NULL);
        CloseHandle(fd);
        if (!ok || written != sizeof bom)
            return 0;
    }
    WCHAR key[8], stored[10][MAX_PATH] = {0};
    UINT slots = 0, added = 0, last = 0;
    for (int i = 0; i < 10; i++)
    {
        fmt(key, L"%d", i);
        if (GetPrivateProfileStringW(L"Orte", key, L"", stored[i], MAX_PATH, pinFile))
            slots++;
    }
    for (UINT i = 0; i < batch->used; i++)
    {
        int freeSlot = -1, duplicate = 0;
        for (int k = 0; k < 10; k++)
        {
            if (!stored[k][0] && freeSlot < 0)
                freeSlot = k;
            if (!lstrcmpiW(stored[k], batch->folders[i]))
                duplicate = 1;
        }
        if (duplicate)
        {
            batch->duplicates++;
            continue;
        }
        if (freeSlot < 0 || basePlaces + slots >= ARRAYSIZE(places))
        {
            batch->overflow++;
            continue;
        }
        fmt(key, L"%d", freeSlot);
        if (!WritePrivateProfileStringW(L"Orte", key, batch->folders[i], pinFile))
            break;
        StringCchCopyW(stored[freeSlot], MAX_PATH, batch->folders[i]);
        slots++;
        added++;
        last = i;
    }
    if (added)
    {
        pins();
        int current = pinIndex(cwd);
        SendMessageW(side, LB_SETCURSEL, current, 0);
        batch->last = pinIndex(batch->folders[last]);
    }
    return added;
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
    PinBatch batch = {0};
    if (effect && (*effect & DROPEFFECT_LINK) && *pinFile)
        pinCandidates(data, &batch);
    ((PinTarget *)p)->hovering = batch.used > 0;
    SetWindowTextW(status, batch.used ? UI(517)
                                      : batch.duplicates ? UI(518)
                                                         : UI(519));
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
    if (!effect)
        return E_POINTER;
    PinBatch batch = {0};
    batch.last = -1;
    if ((*effect & DROPEFFECT_LINK) && *pinFile)
        pinCandidates(data, &batch);
    ((PinTarget *)p)->hovering = FALSE;
    UINT added = pinCommit(&batch);
    *effect = added ? DROPEFFECT_LINK : DROPEFFECT_NONE;
    if (batch.last >= 0)
    {
        RECT row, client;
        GetClientRect(side, &client);
        if (SendMessageW(side, LB_GETITEMRECT, batch.last, (LPARAM)&row) != LB_ERR &&
            (row.top < 0 || row.bottom > client.bottom))
            SendMessageW(side, LB_SETTOPINDEX, batch.last, 0);
    }
    WCHAR text[240];
    if (added)
        fmt(text, UI(520), added,
            batch.overflow ? UI(521) : L"",
            (batch.ignored || batch.duplicates) ? UI(522) : L"");
    else
        cp(text, batch.overflow ? UI(523)
                 : batch.duplicates ? UI(518)
                 : batch.used ? UI(524)
                              : UI(525));
    SetWindowTextW(status, text);
    return S_OK;
}
static LRESULT CALLBACK pinLifecycle(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR data)
{
    if (m == WM_DESTROY)
    {
        RevokeDragDrop(h);
        RemoveWindowSubclass(h, pinLifecycle, id);
    }
    return DefSubclassProc(h, m, w, l);
}
static void registerPinDrop(void)
{
    static IDropTargetVtbl methods = {pinQuery, pinAddRef, pinRelease, pinEnter, pinOver, pinLeave, pinDrop};
    static PinTarget target = {{&methods}, 1, FALSE};
    if (SUCCEEDED(RegisterDragDrop(side, &target.iface)))
        SetWindowSubclass(side, pinLifecycle, 1, 0);
}

