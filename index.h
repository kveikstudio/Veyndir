#pragma once
// Windows Search runs out of process. Only ask its existing index for directory
// paths. The caller owns the MTA and may stop early on cancellation or a full UI.
#include <oledb.h>
#include <msdasc.h>

// Keep short and explicit paths literal. For abbreviations, a token must fit
// inside one component. The rightmost token always describes the actual folder.
static int qAbbrevAllowed(const WCHAR *s)
{
    int letters = 0;
    for (; *s; s++) {
        if (*s == L'\\' || *s == L'/' || *s == L':') return 0;
        if (*s != L' ' && *s != L'\t') letters++;
    }
    return letters >= 3;
}
static int qSameLetter(WCHAR a, WCHAR b)
{
    if (a == b) return 1;
    if (a < 128 && b < 128)
        return (a | 32) == (b | 32) && (a | 32) >= 'a' && (a | 32) <= 'z';
    return CompareStringOrdinal(&a, 1, &b, 1, TRUE) == CSTR_EQUAL;
}
static int qAbbrevRank(const WCHAR *path, const WCHAR *term)
{
    if (!qAbbrevAllowed(term)) return -1;
    const WCHAR *end = path + wcslen(path), *t = term + wcslen(term);
    int score = 10, last = 1;
    while (t > term) {
        while (t > term && (t[-1] == L' ' || t[-1] == L'\t')) t--;
        if (t == term) break;
        const WCHAR *stop = t;
        while (t > term && t[-1] != L' ' && t[-1] != L'\t') t--;
        for (;;) {
            const WCHAR *p = end, *k = stop, *tail = NULL;
            while (p > path && p[-1] != L'\\' && k > t) {
                --p;
                if (qSameLetter(*p, k[-1])) {
                    if (!tail) tail = p + 1;
                    --k;
                }
            }
            if (k == t) {
                score += (int)((tail - p) - (stop - t));
                if (p > path && !wcschr(L"\\ -_.", p[-1])) score += 12;
                end = p;
                last = 0;
                break;
            }
            if (last || p == path) return -1;
            end = p - 1;
            score += 2;
        }
    }
    return score;
}

#define LX_OLE_IID(n) {(n), 0x2a1c, 0x11ce, {0xad, 0xe5, 0, 0xaa, 0, 0x44, 0x77, 0x3d}}
static int indexFolders(const WCHAR *query, void *ctx, int (*accept)(void *, const WCHAR *))
{
    static const CLSID cls = {0x2206cdb0, 0x19c1, 0x11d1, {0x89, 0xe0, 0, 0xc0, 0x4f, 0xd7, 0xa8, 0x29}};
    static const IID data = {0x2206ccb1, 0x19c1, 0x11d1, {0x89, 0xe0, 0, 0xc0, 0x4f, 0xd7, 0xa8, 0x29}};
    static const GUID dialect = {0xc8b521fb, 0x5cf3, 0x11ce, {0xad, 0xe5, 0, 0xaa, 0, 0x44, 0x77, 0x3d}};
    static const IID db = LX_OLE_IID(0x0c733a8b), session = LX_OLE_IID(0x0c733a5d), command = LX_OLE_IID(0x0c733a1d),
                     txt = LX_OLE_IID(0x0c733a27), set = LX_OLE_IID(0x0c733a7c), accessor = LX_OLE_IID(0x0c733a8c);
    if (!query || !*query || !accept)
        return 0;
    // Let Windows Search prefilter short abbreviations too. Validate all
    // candidates against the decoded path before requesting their metadata.
    WCHAR filterText[512], sql[800];
    size_t n = 0;
    int fuzzy = wcslen(query) <= 24 && qAbbrevAllowed(query);
    for (size_t i = 0; query[i] && n < ARRAYSIZE(filterText) - 1; i++)
    {
        WCHAR c = query[i];
        if (fuzzy && (c == L' ' || c == L'\t')) continue;
        if (fuzzy && n && filterText[n-1] != L'%') filterText[n++] = L'%';
        filterText[n++] = (c < 32 || wcschr(L"'%_[]\\", c)) ? L'%' : c;
    }
    filterText[n] = 0;
    // Display paths can be localized, including their parent folders. The URL
    // is the file-system identity; convert it before matching and opening.
    StringCchPrintfW(sql, ARRAYSIZE(sql),
                     L"SELECT System.ItemUrl FROM SYSTEMINDEX WHERE System.ItemType = 'Directory' "
                     L"AND System.ItemUrl LIKE '%%%s%%'",
                     filterText);
    typedef struct
    {
        DBSTATUS status;
        WCHAR url[32768], path[32768];
    } LxSearchRow;
    LxSearchRow *row = calloc(1, sizeof *row);
    if (!row)
        return -1;
    IDataInitialize *factory = NULL;
    IDBInitialize *source = NULL;
    IDBCreateSession *creator = NULL;
    IDBCreateCommand *builder = NULL;
    ICommandText *stmt = NULL;
    IRowset *rs = NULL;
    IAccessor *acc = NULL;
    HACCESSOR handle = 0;
    int total = -1, ready = 0, stop = 0;
    DBBINDING bind = {.iOrdinal = 1,
                      .obStatus = offsetof(LxSearchRow, status),
                      .obValue = offsetof(LxSearchRow, url),
                      .dwPart = DBPART_VALUE | DBPART_STATUS,
                      .dwMemOwner = DBMEMOWNER_CLIENTOWNED,
                      .eParamIO = DBPARAMIO_NOTPARAM,
                      .cbMaxLen = sizeof row->url,
                      .wType = DBTYPE_WSTR};
    DBBINDSTATUS status;
    HRESULT hr;
#define LX_QUERY(call)                                                                                                 \
    do                                                                                                                 \
    {                                                                                                                  \
        hr = (call);                                                                                                   \
        if (FAILED(hr))                                                                                                \
            goto cleanup;                                                                                              \
    } while (0)
    LX_QUERY(CoCreateInstance(&cls, NULL, CLSCTX_INPROC_SERVER, &data, (void **)&factory));
    LX_QUERY(IDataInitialize_GetDataSource(factory, NULL, CLSCTX_INPROC_SERVER,
                                           L"Provider=Search.CollatorDSO;Extended Properties='Application=Windows';",
                                           &db, (IUnknown **)&source));
    LX_QUERY(IDBInitialize_Initialize(source));
    ready = 1;
    LX_QUERY(IDBInitialize_QueryInterface(source, &session, (void **)&creator));
    LX_QUERY(IDBCreateSession_CreateSession(creator, NULL, &command, (IUnknown **)&builder));
    LX_QUERY(IDBCreateCommand_CreateCommand(builder, NULL, &txt, (IUnknown **)&stmt));
    LX_QUERY(ICommandText_SetCommandText(stmt, &dialect, sql));
    LX_QUERY(ICommandText_Execute(stmt, NULL, &set, NULL, NULL, (IUnknown **)&rs));
    LX_QUERY(IRowset_QueryInterface(rs, &accessor, (void **)&acc));
    LX_QUERY(IAccessor_CreateAccessor(acc, DBACCESSOR_ROWDATA, 1, &bind, sizeof *row, &handle, &status));
    if (status != DBBINDSTATUS_OK)
        goto cleanup;
    total = 0;
    while (!stop)
    {
        HROW *batch = NULL;
        DBCOUNTITEM got = 0;
        hr = IRowset_GetNextRows(rs, DB_NULL_HCHAPTER, 0, 32, &got, &batch);
        if (FAILED(hr) || !got)
        {
            CoTaskMemFree(batch);
            if (FAILED(hr))
                total = -1;
            break;
        }
        for (DBCOUNTITEM i = 0; i < got; i++)
        {
            if (FAILED(IRowset_GetData(rs, batch[i], handle, row)) || row->status != DBSTATUS_S_OK)
                continue;
            WCHAR *path = row->path;
            DWORD length = ARRAYSIZE(row->path);
            if (_wcsnicmp(row->url, L"file:", 5) || FAILED(PathCreateFromUrlW(row->url, path, &length, 0)))
                continue;
            if (length < 3 || path[1] != ':' || path[2] != '\\' ||
                (!StrStrIW(path, query) && (!fuzzy || qAbbrevRank(path, query) < 0)))
                continue;
            DWORD attrs = GetFileAttributesW(path);
            if (attrs == INVALID_FILE_ATTRIBUTES || !(attrs & FILE_ATTRIBUTE_DIRECTORY))
                continue;
            total++;
            if (!accept(ctx, path))
            {
                stop = 1;
                break;
            }
        }
        IRowset_ReleaseRows(rs, got, batch, NULL, NULL, NULL);
        CoTaskMemFree(batch);
    }
cleanup:
    if (handle && acc)
        IAccessor_ReleaseAccessor(acc, handle, NULL);
    if (acc)
        IAccessor_Release(acc);
    if (rs)
        IRowset_Release(rs);
    if (stmt)
        ICommandText_Release(stmt);
    if (builder)
        IDBCreateCommand_Release(builder);
    if (creator)
        IDBCreateSession_Release(creator);
    if (ready)
        IDBInitialize_Uninitialize(source);
    if (source)
        IDBInitialize_Release(source);
    if (factory)
        IDataInitialize_Release(factory);
    free(row);
    return total;
#undef LX_QUERY
}
#undef LX_OLE_IID
