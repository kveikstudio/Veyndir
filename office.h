#pragma once
#include <xmllite.h>

// Only read whitelisted XML members from the container. Neither a relationship
// target nor an attribute value is ever used as a path or network address.
enum
{
    OF_WORD = 1,
    OF_XL,
    OF_PPT,
    OF_LEGACY,
    OF_LIMIT = 65536,
    OF_PARTS = 128,
    OF_DOC_BYTES = 16 << 20,
    OF_MEMBER_BYTES = 6 << 20,
    OF_SST = 16384,
    OF_SHARED = 512 * 1024
};
typedef struct
{
    WCHAR *p;
    size_t n, cap;
    int clipped;
} OfText;
typedef struct
{
    BYTE *p;
    UINT n;
    unsigned number;
    WCHAR id[80];
} OfPart;
typedef struct
{
    OfText out, strings;
    OfPart pages[OF_PARTS], book, rels, sst;
    int count, order, sharedCount, type, partial;
    WCHAR names[OF_PARTS][90], ids[OF_PARTS][80];
    unsigned *offset;
    unsigned nodes;
    HRESULT(WINAPI *create)(REFIID, void **, IMalloc *);
} OfDoc;
static int officeType(const WCHAR *path)
{
    const WCHAR *e = wcsrchr(path, L'.');
    if (!e)
        return 0;
    static const WCHAR *const suffix[][7] = {{L".docx", L".docm", L".dotx", L".dotm"},
                                             {L".xlsx", L".xlsm", L".xltx", L".xltm"},
                                             {L".pptx", L".pptm", L".ppsx", L".ppsm", L".potx", L".potm"},
                                             {L".doc", L".xls", L".ppt"}};
    for (int i = 0; i < 4; i++)
        for (int j = 0; suffix[i][j]; j++)
            if (!lstrcmpiW(e, suffix[i][j]))
                return i + 1;
    return 0;
}
static void ofWrite(OfText *t, const WCHAR *s, size_t n)
{
    if (!t->p || !s || t->clipped)
        return;
    if (n >= t->cap - t->n)
    {
        t->clipped = 1;
        n = t->cap - t->n - 1;
    }
    if (n)
    {
        memcpy(t->p + t->n, s, n * sizeof(WCHAR));
        t->n += n;
    }
    t->p[t->n] = 0;
}
static void ofSay(OfText *t, const WCHAR *s)
{
    if (s)
        ofWrite(t, s, wcslen(s));
}
static WCHAR *ofLegacy(const WCHAR *path)
{
    // Passive OLE properties only. No shell extensions or Office servers.
    IPropertySetStorage *sets = NULL;
    IPropertyStorage *props = NULL;
    const DWORD mode = STGM_READ | STGM_SHARE_DENY_WRITE;
    HRESULT hr = StgOpenStorageEx(path, mode, STGFMT_STORAGE, 0, NULL, NULL, &IID_IPropertySetStorage, (void **)&sets);
    if (FAILED(hr))
        return NULL;
    hr = IPropertySetStorage_Open(sets, &FMTID_SummaryInformation, STGM_READ | STGM_SHARE_EXCLUSIVE, &props);
    IPropertySetStorage_Release(sets);
    if (FAILED(hr))
        return NULL;
    OfText out = {calloc(8192, sizeof(WCHAR)), 0, 8192};
    const WCHAR *labels[] = {UI(315), UI(316), UI(317), UI(318), UI(319)};
    for (ULONG i = 0; i < ARRAYSIZE(labels); i++)
    {
        PROPSPEC s = {0};
        s.ulKind = PRSPEC_PROPID;
        s.propid = PIDSI_TITLE + i;
        PROPVARIANT v = {0};
        if (IPropertyStorage_ReadMultiple(props, 1, &s, &v) == S_OK)
        {
            WCHAR temp[1024] = {0};
            if (v.vt == VT_LPWSTR && v.pwszVal)
                StringCchCopyW(temp, ARRAYSIZE(temp), v.pwszVal);
            if (v.vt == VT_LPSTR && v.pszVal)
                MultiByteToWideChar(CP_ACP, 0, v.pszVal, -1, temp, ARRAYSIZE(temp) - 1);
            if (*temp)
            {
                ofSay(&out, labels[i]);
                ofSay(&out, L"    ");
                ofSay(&out, temp);
                ofSay(&out, L"\r\n");
            }
        }
        PropVariantClear(&v);
    }
    IPropertyStorage_Release(props);
    if (!out.n)
    {
        free(out.p);
        return NULL;
    }
    ofSay(&out, UI(322));
    return out.p;
}
static unsigned ofNumber(const WCHAR *path, const WCHAR *prefix)
{
    size_t n = wcslen(prefix);
    if (_wcsnicmp(path, prefix, n))
        return 0;
    path += n;
    unsigned k = 0;
    while (*path >= '0' && *path <= '9')
    {
        if (k > 1000000)
            return 0;
        k = k * 10 + (*path++ - '0');
    }
    return !lstrcmpiW(path, L".xml") ? k : 0;
}
static OfPart *ofPart(OfDoc *d, const WCHAR *name)
{
    unsigned index = 0;
    if (d->type == OF_WORD)
    {
        if (!lstrcmpiW(name, L"word/document.xml"))
            index = 1;
    }
    else if (d->type == OF_XL)
    {
        if (!lstrcmpiW(name, L"xl/sharedStrings.xml"))
            return &d->sst;
        if (!lstrcmpiW(name, L"xl/workbook.xml"))
            return &d->book;
        if (!lstrcmpiW(name, L"xl/_rels/workbook.xml.rels"))
            return &d->rels;
        index = ofNumber(name, L"xl/worksheets/sheet");
    }
    else
    {
        if (!lstrcmpiW(name, L"ppt/presentation.xml"))
            return &d->book;
        if (!lstrcmpiW(name, L"ppt/_rels/presentation.xml.rels"))
            return &d->rels;
        index = ofNumber(name, L"ppt/slides/slide");
    }
    if (!index)
        return NULL;
    if (d->count >= OF_PARTS)
    {
        d->partial = 1;
        return NULL;
    }
    OfPart *p = d->pages + d->count++;
    p->number = index;
    return p;
}
static int ofUnpack(OfDoc *d, const WCHAR *path)
{
    if (!InitOnceExecuteOnce(&arOnce, lxArchiveLoad, NULL, NULL))
        return 0;
    void *z = ar.read_new();
    if (!z)
        return 0;
    ar.read_support_format_zip(z);
    if (ar.read_open_filename_w(z, path, LX_AR_BUFFER) != 0)
    {
        ar.read_free(z);
        return 0;
    }
    void *e = NULL;
    size_t budget = OF_DOC_BYTES;
    int n = 0;
    while (++n <= 4096 && budget && ar.read_next_header(z, &e) == 0)
    {
        const WCHAR *name = ar.entry_pathname_w(e);
        if (!name || ar.entry_is_encrypted(e) || ar.entry_filetype(e) != LX_AR_FILE)
            continue;
        int64_t len = ar.entry_size(e);
        if (len <= 0)
            continue;
        OfPart *p = ofPart(d, name);
        if (!p || p->p)
            continue;
        size_t bytes = min((U)len, min((U)budget, (U)OF_MEMBER_BYTES));
        p->p = malloc(bytes);
        if (!p->p)
            break;
        budget -= bytes;
        while (p->n < bytes)
        {
            intptr_t got = ar.read_data(z, p->p + p->n, bytes - p->n);
            if (got <= 0)
                break;
            p->n += (UINT)got;
        }
        if ((int64_t)p->n != len)
            d->partial = 1;
        if (d->type == OF_WORD)
            break;
    }
    if (n > 4096 || !budget)
        d->partial = 1;
    ar.read_free(z);
    return d->count != 0;
}
static void ofAttr(IXmlReader *r, const WCHAR *attr, WCHAR *val, size_t capacity, int relationship)
{
    *val = 0;
    if (IXmlReader_MoveToFirstAttribute(r) != S_OK)
        return;
    do
    {
        const WCHAR *local = NULL, *text = NULL, *ns = NULL;
        if (IXmlReader_GetLocalName(r, &local, NULL) != S_OK || wcscmp(local, attr))
            continue;
        if (relationship && (IXmlReader_GetNamespaceUri(r, &ns, NULL) != S_OK || !ns || !*ns))
            continue;
        if (IXmlReader_GetValue(r, &text, NULL) == S_OK && text)
            StringCchCopyW(val, capacity, text);
        break;
    } while (IXmlReader_MoveToNextAttribute(r) == S_OK);
    IXmlReader_MoveToElement(r);
}
static void ofMap(OfDoc *d, IXmlReader *r, const WCHAR *name, int rels)
{
    if (rels)
    {
        if (wcscmp(name, L"Relationship"))
            return;
        WCHAR file[256], target[48];
        ofAttr(r, L"Target", file, ARRAYSIZE(file), 0);
        const WCHAR *p = wcsrchr(file, L'/');
        p = p ? p + 1 : file;
        unsigned n = ofNumber(p, d->type == OF_XL ? L"sheet" : L"slide");
        if (!n)
            return;
        ofAttr(r, L"TargetMode", target, ARRAYSIZE(target), 0);
        if (!lstrcmpiW(target, L"External"))
            return;
        for (int i = 0; i < d->count; i++)
            if (d->pages[i].number == n)
                ofAttr(r, L"Id", d->pages[i].id, ARRAYSIZE(d->pages[i].id), 0);
    }
    else if (d->order < OF_PARTS && !wcscmp(name, d->type == OF_XL ? L"sheet" : L"sldId"))
    {
        int i = d->order++;
        ofAttr(r, L"id", d->ids[i], ARRAYSIZE(d->ids[i]), 1);
        ofAttr(r, L"name", d->names[i], ARRAYSIZE(d->names[i]), 0);
    }
}
static void ofParse(OfDoc *d, OfPart *p)
{
    if (!p->n || d->out.clipped || d->nodes >= 350000)
        return;
    const IID iid = {0x7279fc81, 0x709d, 0x4095, {0xb6, 0x3d, 0x69, 0xfe, 0x4b, 0x0d, 0x90, 0x30}};
    IXmlReader *r = NULL;
    IStream *stm = SHCreateMemStream(p->p, p->n);
    if (!stm)
        return;
    if (FAILED(d->create(&iid, (void **)&r, NULL)))
        goto cleanup;
    if (FAILED(IXmlReader_SetProperty(r, XmlReaderProperty_DtdProcessing, DtdProcessing_Prohibit)) ||
        FAILED(IXmlReader_SetProperty(r, XmlReaderProperty_MaxElementDepth, 96)) ||
        FAILED(IXmlReader_SetInput(r, (IUnknown *)stm)))
        goto cleanup;
    XmlNodeType node;
    OfText *out = &d->out;
    int shared = p == &d->sst, map = p == &d->book || p == &d->rels;
    int inText = 0, inValue = 0, inString = 0, inCell = 0, inFormula = 0;
    WCHAR type[24] = {0}, address[24] = {0}, formula[256] = {0};
    size_t before = 0;
    HRESULT hr = S_OK;
    while (!out->clipped && ++d->nodes <= 350000 && (hr = IXmlReader_Read(r, &node)) == S_OK)
    {
        if (node == XmlNodeType_Element || node == XmlNodeType_EndElement)
        {
            const WCHAR *local = NULL;
            if (IXmlReader_GetLocalName(r, &local, NULL) != S_OK || !local)
                continue;
            int open = node == XmlNodeType_Element;
            if (map)
            {
                if (open)
                    ofMap(d, r, local, p == &d->rels);
                continue;
            }
            int empty = open && IXmlReader_IsEmptyElement(r);
            if (!wcscmp(local, L"t"))
                inText = open && !empty;
            else if (shared && !wcscmp(local, L"si"))
            {
                if (open)
                {
                    if (d->sharedCount == OF_SST || d->strings.clipped)
                    {
                        d->partial = 1;
                        break;
                    }
                    d->offset[d->sharedCount++] = (unsigned)d->strings.n;
                    inString = 1;
                }
                if (!open || empty)
                {
                    ofWrite(&d->strings, L"", 1);
                    inString = 0;
                }
            }
            else if (d->type == OF_XL && !shared)
            {
                if (!wcscmp(local, L"c"))
                {
                    if (open && !empty)
                    {
                        ofAttr(r, L"t", type, ARRAYSIZE(type), 0);
                        ofAttr(r, L"r", address, ARRAYSIZE(address), 0);
                        if (*address)
                        {
                            ofSay(out, address);
                            ofSay(out, L"   ");
                        }
                        before = out->n;
                        *formula = 0;
                        inCell = 1;
                    }
                    else if (!open && inCell)
                    {
                        if (before == out->n && *formula)
                        {
                            ofSay(out, L"=");
                            ofSay(out, formula);
                        }
                        ofSay(out, L"     │     ");
                        inCell = 0;
                        inText = inValue = inFormula = 0;
                    }
                }
                else if (!wcscmp(local, L"v"))
                    inValue = open && !empty;
                else if (!wcscmp(local, L"f"))
                    inFormula = open && !empty;
                else if (!wcscmp(local, L"row") && !open)
                {
                    const WCHAR *separator = L"     │     ";
                    size_t n = wcslen(separator);
                    if (out->n >= n && !wcscmp(out->p + out->n - n, separator))
                    {
                        out->n -= n;
                        out->p[out->n] = 0;
                        ofSay(out, L"\r\n");
                    }
                }
            }
            else if (!shared)
            {
                if (!open && !wcscmp(local, L"p"))
                    ofSay(out, L"\r\n");
                else if (open && !wcscmp(local, L"tab"))
                    ofSay(out, L"\t");
                else if (open && (!wcscmp(local, L"br") || !wcscmp(local, L"cr")))
                    ofSay(out, L"\r\n");
            }
        }
        else if ((node == XmlNodeType_Text || node == XmlNodeType_CDATA || node == XmlNodeType_Whitespace) &&
                 (inText || inValue || inFormula))
        {
            const WCHAR *s = NULL;
            UINT n = 0;
            if (IXmlReader_GetValue(r, &s, &n) != S_OK || !s || !n)
                continue;
            if (shared)
            {
                if (inString && inText)
                    ofWrite(&d->strings, s, n);
                continue;
            }
            if (d->type != OF_XL)
            {
                if (inText)
                    ofWrite(out, s, n);
                continue;
            }
            if (!inCell)
                continue;
            if (inFormula)
                StringCchCopyNW(formula, ARRAYSIZE(formula), s, n);
            else if (inValue && !wcscmp(type, L"s"))
            {
                unsigned k = 0;
                for (UINT i = 0; i < n; i++)
                {
                    if (s[i] < '0' || s[i] > '9' || k > OF_SST)
                    {
                        k = OF_SST;
                        break;
                    }
                    k = k * 10 + s[i] - '0';
                }
                if (k < (unsigned)d->sharedCount)
                    ofSay(out, d->strings.p + d->offset[k]);
                else
                    ofSay(out, L"[…]");
            }
            else if (inValue && !wcscmp(type, L"b"))
                ofSay(out, s[0] == '1' ? UI(360) : UI(361));
            else
                ofWrite(out, s, n);
        }
    }
    if (FAILED(hr) || d->nodes >= 350000)
        d->partial = 1;
cleanup:
    if (r)
        IXmlReader_Release(r);
    IStream_Release(stm);
}
static WCHAR *officePreview(const WCHAR *path)
{
    int type = officeType(path);
    if (!type)
        return NULL;
    if (type == OF_LEGACY)
        return ofLegacy(path);
    OfDoc *d = calloc(1, sizeof *d);
    if (!d)
        return NULL;
    d->type = type;
    WCHAR *result = NULL;
    HMODULE xml = LoadLibraryExW(L"xmllite.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!xml)
        goto done;
    d->create = (HRESULT(WINAPI *)(REFIID, void **, IMalloc *))GetProcAddress(xml, "CreateXmlReader");
    if (!d->create || !ofUnpack(d, path))
        goto done;
    d->out.p = calloc(OF_LIMIT + 80, sizeof(WCHAR));
    d->out.cap = OF_LIMIT;
    if (!d->out.p)
        goto done;
    if (type == OF_WORD)
        ofParse(d, &d->pages[0]);
    else
    {
        ofParse(d, &d->book);
        ofParse(d, &d->rels);
        if (d->sst.n)
        {
            d->strings.p = calloc(OF_SHARED, sizeof(WCHAR));
            d->strings.cap = OF_SHARED;
            d->offset = calloc(OF_SST, sizeof(unsigned));
            if (d->strings.p && d->offset)
                ofParse(d, &d->sst);
        }
        // Match actual document order via r:id, falling back to part numbers
        // for producers that omit relationship metadata.
        for (int i = 0; i < d->count && !d->out.clipped && d->nodes < 350000; i++)
        {
            int chosen = -1, matched = 0;
            for (int j = 0; j < d->count; j++)
            {
                if (!d->pages[j].n)
                    continue;
                if (*d->ids[i] && !wcscmp(d->pages[j].id, d->ids[i]))
                {
                    chosen = j;
                    matched = 1;
                    break;
                }
                if (chosen < 0 || d->pages[j].number < d->pages[chosen].number)
                    chosen = j;
            }
            if (chosen < 0)
                break;
            WCHAR label[160];
            fmt(label, L"%s %d%s%s\r\n\r\n", type == OF_XL ? UI(364) : UI(365), i + 1,
                matched && *d->names[i] ? L"    ·    " : L"", matched ? d->names[i] : L"");
            if (i)
                ofSay(&d->out, L"\r\n");
            ofSay(&d->out, label);
            ofParse(d, &d->pages[chosen]);
            d->pages[chosen].n = 0;
        }
    }
    if (d->out.n)
    {
        if (d->out.clipped || d->partial)
            StringCchCatW(d->out.p, OF_LIMIT + 80, UI(367));
        result = d->out.p;
        d->out.p = NULL;
    }
done:
    for (int i = 0; i < d->count; i++)
        free(d->pages[i].p);
    free(d->book.p);
    free(d->rels.p);
    free(d->sst.p);
    free(d->out.p);
    free(d->strings.p);
    free(d->offset);
    free(d);
    if (xml)
        FreeLibrary(xml);
    return result;
}
