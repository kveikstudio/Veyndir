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
    OF_PARTS = 128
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
    unsigned nodes, slots;
    HRESULT(WINAPI *create)(REFIID, void **, IMalloc *);
} OfDoc;
extern int lx_office_type(const WCHAR *,size_t);
static int officeType(const WCHAR *path)
{
    return lx_office_type(path,wcslen(path));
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
typedef struct { int text,value,stringItem,cell,formula; } OfficeState;
extern int lx_office_part(int,const WCHAR *,size_t,int);
extern int lx_office_tag(OfficeState *,int,int,const WCHAR *,size_t,int,int);
extern int lx_office_text(OfficeState *,int,int,int,const WCHAR *,size_t,int);
// The archive owns the current header. The document owns every allocated
// part until officePreview releases it, including short reads.
typedef struct { void *zip; OfDoc *doc; OfPart *part; } OfStream;
extern int lx_office_unpack(OfStream *, int, int *);
int lx_office_next(OfStream *s, int *index, int64_t *length)
{
    void *e = NULL;
    int status = ar.read_next_header(s->zip, &e);
    if (status != 0)
        return status == 1 ? 0 : -1;
    const WCHAR *name = ar.entry_pathname_w(e);
    *index = name && !ar.entry_is_encrypted(e) && ar.entry_filetype(e) == LX_AR_FILE
        ? lx_office_part(s->doc->type, name, wcslen(name), 0) : 0;
    *length = ar.entry_size(e);
    return 1;
}
int lx_office_alloc(OfStream *s, int index, unsigned capacity)
{
    OfDoc *d = s->doc;
    OfPart *p;
    switch (index)
    {
    case -1: p = &d->sst; break;
    case -2: p = &d->book; break;
    case -3: p = &d->rels; break;
    default:
        if (index <= 0 || d->count >= OF_PARTS)
            return -1;
        p = &d->pages[d->count];
        break;
    }
    if (p->p)
        return 0;
    p->p = malloc(capacity);
    if (!p->p)
        return -1;
    if (index > 0)
    {
        p->number = index;
        ++d->count;
    }
    s->part = p;
    return 1;
}
int lx_office_chunk(OfStream *s, unsigned bytes)
{
    OfPart *p = s->part;
    intptr_t got = ar.read_data(s->zip, p->p + p->n, bytes);
    if (got <= 0 || (size_t)got > bytes)
        return 0;
    p->n += (unsigned)got;
    return (int)got;
}
static int ofUnpack(OfDoc *d, const WCHAR *path)
{
    if (!InitOnceExecuteOnce(&arOnce, lxArchiveLoad, NULL, NULL))
        return 0;
    OfStream s = {ar.read_new(), d};
    if (!s.zip)
        return 0;
    ar.read_support_format_zip(s.zip);
    int ok = ar.read_open_filename_w(s.zip, path, LX_AR_BUFFER) == 0 &&
             lx_office_unpack(&s, d->type, &d->partial);
    ar.read_free(s.zip);
    return ok;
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
        unsigned n=lx_office_part(d->type,file,wcslen(file),1);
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
typedef struct {
    size_t used, stored, before, formula;
    int count, clipped, partial;
} OfficeOutput;
extern int lx_office_emit(OfficeOutput *, int, const WCHAR *, size_t, WCHAR *, size_t,
                          WCHAR *, size_t, unsigned *, size_t, WCHAR *, size_t);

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
    int shared = p == &d->sst, map = p == &d->book || p == &d->rels;
    OfficeState state = {0};
    OfficeOutput sink = {d->out.n, d->strings.n, 0, 0, d->sharedCount};
    WCHAR address[24], formula[256];
    int cellType = 0;
    HRESULT hr = S_OK;
    while (!sink.clipped && ++d->nodes <= 350000 && (hr = IXmlReader_Read(r, &node)) == S_OK)
    {
        const WCHAR *data = L"";
        UINT n = 0;
        int op;
        if (node == XmlNodeType_Element || node == XmlNodeType_EndElement)
        {
            const WCHAR *local = NULL;
            UINT length = 0;
            if (IXmlReader_GetLocalName(r, &local, &length) != S_OK || !local)
                continue;
            int open = node == XmlNodeType_Element;
            if (map)
            {
                if (open)
                    ofMap(d, r, local, p == &d->rels);
                continue;
            }
            op = lx_office_tag(&state, d->type, shared, local, length, open, open && IXmlReader_IsEmptyElement(r));
            if (!op)
                continue;
            if (op == 4)
            {
                WCHAR type[24];
                ofAttr(r, L"t", type, ARRAYSIZE(type), 0);
                cellType = type[0] && !type[1] ? type[0] : 0;
                ofAttr(r, L"r", address, ARRAYSIZE(address), 0);
                data = address;
                n = (UINT)wcslen(data);
            }
        }
        else if ((node == XmlNodeType_Text || node == XmlNodeType_CDATA || node == XmlNodeType_Whitespace)
                 && (state.text || state.value || state.formula))
        {
            if (IXmlReader_GetValue(r, &data, &n) != S_OK || !data || !n)
                continue;
            op = lx_office_text(&state, d->type, shared, cellType, data, n, sink.count);
            if (op == -6 || op == -7)
            {
                data = op == -6 ? UI(360) : UI(361);
                n = (UINT)wcslen(data);
            }
        }
        else
            continue;
        if (!lx_office_emit(&sink, op, data, n, d->out.p, d->out.cap,
                            d->strings.p, d->strings.p ? d->strings.cap : 0,
                            d->offset, d->slots, formula, ARRAYSIZE(formula)))
            break;
    }
    d->out.n = sink.used;
    d->out.clipped = sink.clipped;
    d->strings.n = sink.stored;
    d->sharedCount = sink.count;
    if (sink.partial || FAILED(hr) || d->nodes >= 350000)
        d->partial = 1;
cleanup:
    if (r)
        IXmlReader_Release(r);
    IStream_Release(stm);
}
extern void lx_office_order(OfDoc *, int, int, unsigned);
int lx_office_strings(OfDoc *d, unsigned chars, unsigned slots)
{
    d->strings.p = calloc(chars, sizeof(WCHAR));
    d->offset = calloc(slots, sizeof(unsigned));
    if (!d->strings.p || !d->offset)
    {
        d->partial = 1;
        return 0;
    }
    d->strings.cap = chars;
    d->slots = slots;
    return 1;
}
void lx_office_consume(OfDoc *d, int index)
{
    OfPart *p = index == -2 ? &d->book : index == -3 ? &d->rels :
                index == -1 ? &d->sst : &d->pages[index];
    ofParse(d, p);
    free(p->p);
    p->p = NULL;
    p->n = 0;
}
int lx_office_number(OfDoc *d,int i){return d->pages[i].n?d->pages[i].number:0;}
int lx_office_match(OfDoc *d,int pos,int i){return *d->ids[pos]&&!wcscmp(d->pages[i].id,d->ids[pos]);}
int lx_office_render(OfDoc *d,int pos,int i,int matched)
{
    if(d->out.clipped || d->nodes>=350000)return 0;
    WCHAR label[160];
    fmt(label,L"%s %d%s%s\r\n\r\n",d->type==OF_XL?UI(364):UI(365),pos+1,
        matched && *d->names[pos]?L"    ·    ":L"",matched?d->names[pos]:L"");
    if(pos)ofSay(&d->out,L"\r\n");
    ofSay(&d->out,label);
    lx_office_consume(d, i);
    return 1;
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
    lx_office_order(d, type, d->count, d->sst.n);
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
