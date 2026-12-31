// Optional Windows libarchive. Resolve at first use to keep the normal startup
// path and private working set independent of the archive codecs.
#pragma once
#define LX_ARCHIVE_DONE (WM_APP + 73)
#define LX_AR_BUFFER 65536
#define LX_AR_FILE 0100000
#define LX_AR_DIR 0040000
#define LX_AR_PREVIEW 65536
typedef intptr_t (*LxWriteFn)(void *, void *, const void *, size_t);
#define LX_ARCHIVE_API(X)                                                                                              \
    X(void *, read_new, (void))                                                                                        \
    X(int, read_support_format_zip, (void *))                                                                          \
    X(int, read_support_format_rar, (void *))                                                                          \
    X(int, read_support_format_rar5, (void *))                                                                         \
    X(int, read_open_filename_w, (void *, const WCHAR *, size_t))                                                      \
    X(int, read_next_header, (void *, void **))                                                                        \
    X(intptr_t, read_data, (void *, void *, size_t))                                                                   \
    X(int, read_free, (void *))                                                                                        \
    X(const WCHAR *, entry_pathname_w, (void *))                                                                       \
    X(int64_t, entry_size, (void *))                                                                                   \
    X(unsigned, entry_filetype, (void *))                                                                              \
    X(const WCHAR *, entry_hardlink_w, (void *))                                                                       \
    X(const WCHAR *, entry_symlink_w, (void *))                                                                        \
    X(int, entry_is_encrypted, (void *))                                                                               \
    X(int, entry_mtime_is_set, (void *))                                                                               \
    X(int64_t, entry_mtime, (void *))                                                                                  \
    X(void *, write_new, (void))                                                                                       \
    X(int, write_set_format_zip, (void *))                                                                             \
    X(int, write_set_bytes_per_block, (void *, int))                                                                   \
    X(int, write_set_format_option, (void *, const char *, const char *, const char *))                                \
    X(int, write_open, (void *, void *, void *, LxWriteFn, void *))                                                    \
    X(int, write_header, (void *, void *))                                                                             \
    X(intptr_t, write_data, (void *, const void *, size_t))                                                            \
    X(int, write_finish_entry, (void *))                                                                               \
    X(int, write_close, (void *))                                                                                      \
    X(int, write_free, (void *))                                                                                       \
    X(void *, entry_new, (void))                                                                                       \
    X(void, entry_free, (void *))                                                                                      \
    X(void, entry_copy_pathname_w, (void *, const WCHAR *))                                                            \
    X(void, entry_set_mtime, (void *, int64_t, long))                                                                  \
    X(void, entry_set_mode, (void *, unsigned))                                                                        \
    X(void, entry_set_size, (void *, int64_t))
typedef struct
{
#define LX_FIELD(ret, name, args) ret(*name) args;
    LX_ARCHIVE_API(LX_FIELD)
#undef LX_FIELD
    // Optional entry points are independent of old Windows ZIP/RAR support.
    int (*read_support_format_7zip)(void *);
    int (*read_support_format_tar)(void *);
    int (*read_support_filter_gzip)(void *);
    int (*read_support_filter_bzip2)(void *);
    int (*read_support_filter_xz)(void *);
    int (*read_support_filter_zstd)(void *);
    int (*read_add_passphrase)(void *,const char *);
    int (*read_has_encrypted_entries)(void *);
} LxArchive;
static LxArchive ar;
static INIT_ONCE arOnce = INIT_ONCE_STATIC_INIT;
static BOOL CALLBACK lxArchiveLoad(PINIT_ONCE once, void *param, void **result)
{
    HMODULE dll = LoadLibraryExW(L"archiveint.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!dll)
        return FALSE;
    LxArchive api = {0};
#define LX_LOAD(ret, name, args)                                                                                       \
    if (!(api.name = (ret(*) args)GetProcAddress(dll, "archive_" #name)))                                              \
    {                                                                                                                  \
        FreeLibrary(dll);                                                                                              \
        return FALSE;                                                                                                  \
    }
    LX_ARCHIVE_API(LX_LOAD)
#undef LX_LOAD
#define LX_CODEC(name) api.read_support_##name=(int(*)(void *))GetProcAddress(dll,"archive_read_support_" #name)
    LX_CODEC(format_7zip);
    LX_CODEC(format_tar);
    LX_CODEC(filter_gzip);
    LX_CODEC(filter_bzip2);
    LX_CODEC(filter_xz);
    LX_CODEC(filter_zstd);
#undef LX_CODEC
    api.read_add_passphrase=(int(*)(void *,const char *))GetProcAddress(dll,"archive_read_add_passphrase");
    api.read_has_encrypted_entries=(int(*)(void *))GetProcAddress(dll,"archive_read_has_encrypted_entries");
    ar = api;
    return TRUE;
}
#undef LX_ARCHIVE_API
enum {AR_ZIP=1, AR_RAR, AR_7Z, AR_TAR, AR_GZIP, AR_BZIP, AR_XZ, AR_ZSTD};
static int archiveType(const WCHAR *path)
{
    const WCHAR *e = wcsrchr(path,L'.');
    if(!e) return 0;
    if(!lstrcmpiW(e,L".zip")) return AR_ZIP;
    if(!lstrcmpiW(e,L".rar")) return AR_RAR;
    if(!lstrcmpiW(e,L".7z")) return AR_7Z;
    if(!lstrcmpiW(e,L".tar")) return AR_TAR;
    if(!lstrcmpiW(e,L".tgz")) return AR_GZIP;
    if(!lstrcmpiW(e,L".tbz2") || !lstrcmpiW(e,L".tbz")) return AR_BZIP;
    if(!lstrcmpiW(e,L".txz")) return AR_XZ;
    if(!lstrcmpiW(e,L".tzst")) return AR_ZSTD;
    if(e-path<4 || _wcsnicmp(e-4,L".tar",4)) return 0;
    if(!lstrcmpiW(e,L".gz")) return AR_GZIP;
    if(!lstrcmpiW(e,L".bz2")) return AR_BZIP;
    if(!lstrcmpiW(e,L".xz")) return AR_XZ;
    if(!lstrcmpiW(e,L".zst")) return AR_ZSTD;
    return 0;
}
static void *arOpenKey(const WCHAR *path,const char *key)
{
    if (!InitOnceExecuteOnce(&arOnce, lxArchiveLoad, NULL, NULL))
        return NULL;
    void *a = ar.read_new();
    if (!a) return NULL;
    int type=archiveType(path), ok=0;
    if(type==AR_ZIP) ok=ar.read_support_format_zip(a)==0;
    else if(type==AR_RAR){
        int rar=ar.read_support_format_rar(a);
        int rar5=ar.read_support_format_rar5(a);
        ok=!rar || !rar5;
    }
    else if(type==AR_7Z) ok=ar.read_support_format_7zip && ar.read_support_format_7zip(a)==0;
    else if(type>=AR_TAR && ar.read_support_format_tar && ar.read_support_format_tar(a)==0){
        // A warning here can indicate a missing built-in codec. Never invoke an external filter.
        int (*filter)(void*)=type==AR_GZIP?ar.read_support_filter_gzip:
            type==AR_BZIP?ar.read_support_filter_bzip2:type==AR_XZ?ar.read_support_filter_xz:ar.read_support_filter_zstd;
        ok=type==AR_TAR || (filter && filter(a)==0);
    }
    if (!ok || (key && *key && (!ar.read_add_passphrase || ar.read_add_passphrase(a,key)!=0)) ||
        ar.read_open_filename_w(a, path, LX_AR_BUFFER) != 0)
    {
        ar.read_free(a);
        return NULL;
    }
    return a;
}
static void *arOpen(const WCHAR *path) { return arOpenKey(path,NULL); }
static WCHAR *archiveListing(const WCHAR *path)
{
    WCHAR *out = calloc(LX_AR_PREVIEW, sizeof(WCHAR));
    if (!out)
        return NULL;
    void *a = arOpen(path);
    if (!a)
    {
        StringCchCopyW(out, LX_AR_PREVIEW, UI(576));
        return out;
    }
    size_t at = 0;
    void *e = NULL;
    int result = 0, n = 0;
    while (n < 1000 && at < LX_AR_PREVIEW - 1024 && (result = ar.read_next_header(a, &e)) == 0)
    {
        const WCHAR *name = ar.entry_pathname_w(e);
        WCHAR label[48], clean[720];
        if (ar.entry_is_encrypted(e))
            cp(label, UI(488));
        else if (ar.entry_filetype(e) == LX_AR_DIR)
            cp(label, UI(19));
        else if (ar.entry_size(e) < 0)
            cp(label, L"—");
        else
            pretty((U)ar.entry_size(e), label);
        StringCchCopyW(clean, ARRAYSIZE(clean), name ? name : UI(577));
        for (WCHAR *p = clean; *p; p++)
            if (*p < 32)
                *p = L' ';
        StringCchPrintfW(out + at, LX_AR_PREVIEW - at, L"%-13s  %s\r\n", label, clean);
        at += wcslen(out + at);
        n++;
    }
    ar.read_free(a);
    StringCchCopyW(out + at, LX_AR_PREVIEW - at,
                   result == 1  ? (n ? L"" : UI(579))
                   : result < 0 ? UI(580)
                                : UI(581));
    return out;
}
typedef struct
{
    WCHAR source[N], output[N], work[N];
    WCHAR **names;
    WCHAR *selection; // Optional archive-relative path, ending in '/' for folders.
    int count, skipped, ok;
    int askKey, invalidKey, external;
    char key[1024];
    HWND owner;
    unsigned char buffer[LX_AR_BUFFER];
} LxArchiveJob;
static int arRunning;
static int archiveRunning(void)
{
    return arRunning;
}
static void arDiscard(LxArchiveJob *j)
{
    if (!j)
        return;
    for (int k = 0; k < j->count; k++)
        free(j->names[k]);
    free(j->names);
    free(j->selection);
    SecureZeroMemory(j->key,sizeof j->key);
    free(j);
}
// Output is always a new sibling of the source. Never reuse an existing
// directory, and never let archive names supply a drive, stream or device.
static int arComponent(const WCHAR *name)
{
    size_t len = wcslen(name);
    if (!len || len > 255 || name[len - 1] == L'.' || name[len - 1] == L' ' || wcspbrk(name, L":*?\"<>|\\/"))
        return 0;
    for (const WCHAR *p = name; *p; p++)
        if (*p < 32)
            return 0;
    WCHAR base[256];
    cp(base, name);
    base[wcscspn(base, L". ")] = 0;
    if (!lstrcmpiW(base, L"CON") || !lstrcmpiW(base, L"NUL") || !lstrcmpiW(base, L"AUX") || !lstrcmpiW(base, L"PRN") ||
        !lstrcmpiW(base, L"CONIN$") || !lstrcmpiW(base, L"CONOUT$") || !lstrcmpiW(base, L"CLOCK$"))
        return 0;
    if (wcslen(base) == 4 && (!_wcsnicmp(base, L"COM", 3) || !_wcsnicmp(base, L"LPT", 3)) &&
        wcschr(L"0123456789¹²³", base[3]))
        return 0;
    return 1;
}
static int arPath(LxArchiveJob *j, const WCHAR *entry, int dir)
{
    if (!entry || !*entry || *entry == '/' || *entry == '\\')
        return 0;
    cp(j->work, j->output);
    const WCHAR *start = entry;
    while (*start)
    {
        size_t n = wcscspn(start, L"/\\");
        if (!n || n > 255)
            return 0;
        WCHAR component[256];
        StringCchCopyNW(component, 256, start, n);
        start += n;
        if (*start)
            start++;
        if (!wcscmp(component, L".") && (*start || dir))
            continue;
        if (!arComponent(component))
            return 0;
        size_t len = wcslen(j->work);
        if (len + n + 2 >= N)
            return 0;
        j->work[len] = L'\\';
        StringCchCopyW(j->work + len + 1, N - len - 1, component);
        if (*start || dir)
        {
            if (!CreateDirectoryW(j->work, NULL) && GetLastError() != ERROR_ALREADY_EXISTS)
                return 0;
            DWORD a = GetFileAttributesW(j->work);
            if (a == INVALID_FILE_ATTRIBUTES || (a & (LINK | DIR)) != DIR)
                return 0;
        }
    }
    return 1;
}
// Normalise separators and harmless ./ components, never '..' or absolute paths.
// The same canonical names drive folder navigation and selective extraction.
static int arCanonical(WCHAR *out, const WCHAR *raw, int dir)
{
    size_t used = 0;
    if (!raw || !*raw || *raw == '/' || *raw == '\\') return 0;
    while (*raw) {
        size_t n = wcscspn(raw,L"/\\");
        if (!n || n > 255 || used + n + 2 >= N) return 0;
        if (n != 1 || raw[0] != '.') {
            StringCchCopyNW(out+used,N-used,raw,n);
            if (!arComponent(out+used)) return 0;
            used += n;
            out[used++] = '/';
        }
        raw += n;
        if (*raw) raw++;
    }
    if (!used) return 0;
    out[used - !dir] = 0;
    return 1;
}
static int arChosen(LxArchiveJob *j,void *e)
{
    if(!j->selection)return 1;
    size_t n=wcslen(j->selection);
    if(!n || !arCanonical(j->work,ar.entry_pathname_w(e),ar.entry_filetype(e)==LX_AR_DIR))return 0;
    return j->selection[n-1]=='/' ? !wcsncmp(j->work,j->selection,n) : !wcscmp(j->work,j->selection);
}
// The first pass examines ZIP metadata without creating files. For encrypted ZIP
// entries check the password and authentication data first, even for mixed ZIPs.
// The check is bounded by the same limits as extraction and streams one buffer.
static int arCheckZip(LxArchiveJob *j)
{
    void *a=arOpenKey(j->source,j->key),*e=NULL;
    if(!a)return 0;
    unsigned count=0;
    U total=0;
    int rc;
    while((rc=ar.read_next_header(a,&e))==0){
        if(++count>100000)break;
        if(!ar.entry_is_encrypted(e) || !arChosen(j,e))continue;
        if(!ar.read_add_passphrase){j->external=1;break;}
        if(!*j->key){j->askKey=1;break;}
        intptr_t n;
        while((n=ar.read_data(a,j->buffer,sizeof j->buffer))>0 && (total+=n)<=(64ULL<<30)){}
        if(n!=0){j->invalidKey=n<0;break;}
    }
    ar.read_free(a);
    SecureZeroMemory(j->buffer,sizeof j->buffer);
    return rc==1;
}
static int arUnpack(LxArchiveJob *j)
{
    int typeCode=archiveType(j->source);
    if(typeCode==AR_ZIP && !arCheckZip(j))return 0;
    void *a = arOpenKey(j->source,j->key);
    if (!a){
        j->external=typeCode==AR_7Z || typeCode==AR_RAR;
        return 0;
    }
    WCHAR *dot = wcsrchr(j->source, '.');
    if(!dot){ar.read_free(a);return 0;}
    if(typeCode>AR_TAR && dot-j->source>=4 && !_wcsnicmp(dot-4,L".tar",4))dot-=4;
    int made = 0;
    for (int i = 1; i < 1000; i++)
    {
        if (FAILED(fmt(j->output, L"%.*s", (int)(dot - j->source), j->source)))
            break;
        if (i > 1)
        {
            WCHAR suffix[24];
            fmt(suffix, L" (%d)", i);
            if (FAILED(StringCchCatW(j->output, N, suffix)))
                break;
        }
        if (CreateDirectoryW(j->output, NULL))
        {
            made = 1;
            break;
        }
        if (GetLastError() != ERROR_ALREADY_EXISTS && GetLastError() != ERROR_FILE_EXISTS)
            break;
    }
    if (!made)
    {
        j->output[0] = 0;
        ar.read_free(a);
        return 0;
    }
    void *e = NULL;
    int result = 0;
    U total = 0;
    unsigned files = 0;
    int matched = 0;
    size_t wanted = j->selection ? wcslen(j->selection) : 0;
    while ((result = ar.read_next_header(a, &e)) == 0)
    {
        if (++files > 100000)
            break;
        unsigned type = ar.entry_filetype(e);
        if (!arChosen(j,e)) continue;
        if (ar.entry_is_encrypted(e) && (typeCode!=AR_ZIP || !*j->key)){
            j->external=1;
            break;
        }
        if ((type != LX_AR_FILE && type != LX_AR_DIR) || ar.entry_hardlink_w(e) || ar.entry_symlink_w(e))
        {
            j->skipped++;
            continue;
        }
        if (!arPath(j, ar.entry_pathname_w(e), type == LX_AR_DIR))
            break;
        matched = 1;
        if (type == LX_AR_DIR)
            continue;
        HANDLE f = CreateFileW(j->work, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (f == INVALID_HANDLE_VALUE)
            break;
        intptr_t n;
        while ((n = ar.read_data(a, j->buffer, sizeof j->buffer)) > 0)
        {
            DWORD written = 0;
            total += n;
            if (total > (64ULL << 30) || !WriteFile(f, j->buffer, (DWORD)n, &written, NULL) || written != (DWORD)n)
                break;
        }
        if (n == 0 && ar.entry_mtime_is_set(e))
        {
            int64_t seconds = ar.entry_mtime(e);
            if (seconds >= -11644473600LL && seconds <= 253402300799LL)
            {
                U stamp = (U)(seconds + 11644473600LL) * 10000000ULL;
                FILETIME last = {(DWORD)stamp, (DWORD)(stamp >> 32)};
                SetFileTime(f, NULL, NULL, &last);
            }
        }
        if(n!=0){
            FILE_DISPOSITION_INFO drop={TRUE};
            SetFileInformationByHandle(f,FileDispositionInfo,&drop,sizeof drop);
        }
        BOOL closed = CloseHandle(f);
        if (n != 0 || !closed)
            break;
    }
    if(result<0 && (typeCode==AR_7Z || typeCode==AR_RAR) &&
        (!files || (ar.read_has_encrypted_entries && ar.read_has_encrypted_entries(a)>0))) j->external=1;
    ar.read_free(a);
    int ok=result == 1 && (!wanted || matched);
    if(!ok && RemoveDirectoryW(j->output))j->output[0]=0;
    return ok;
}

static intptr_t arSend(void *zip, void *context, const void *data, size_t size)
{
    DWORD written = 0;
    return size <= MAXDWORD && WriteFile((HANDLE)context, data, (DWORD)size, &written, NULL) && written == size
               ? (intptr_t)size
               : -1;
}
static int arPackOne(LxArchiveJob *j, void *zip, size_t start, int depth)
{
    if (depth > 128)
        return 0;
    WIN32_FILE_ATTRIBUTE_DATA d;
    if (!GetFileAttributesExW(j->work, GetFileExInfoStandard, &d))
        return 0;
    if (d.dwFileAttributes & LINK)
    {
        j->skipped++;
        return 1;
    }
    int dir = !!(d.dwFileAttributes & DIR);
    void *e = ar.entry_new();
    if (!e)
        return 0;
    U length = dir ? 0 : ((U)d.nFileSizeHigh << 32) | d.nFileSizeLow;
    ar.entry_copy_pathname_w(e, j->work + start);
    ar.entry_set_mode(e, dir ? LX_AR_DIR | 0755 : LX_AR_FILE | 0644);
    ar.entry_set_size(e, length);
    U stamp = ((U)d.ftLastWriteTime.dwHighDateTime << 32) | d.ftLastWriteTime.dwLowDateTime;
    ar.entry_set_mtime(e, (int64_t)(stamp / 10000000ULL) - 11644473600LL, 0);
    int header = ar.write_header(zip, e);
    ar.entry_free(e);
    if (header != 0)
        return 0;
    if (!dir)
    {
        HANDLE f = CreateFileW(j->work, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING,
                               FILE_FLAG_SEQUENTIAL_SCAN | FILE_FLAG_OPEN_REPARSE_POINT, NULL);
        if (f == INVALID_HANDLE_VALUE)
            return 0;
        BY_HANDLE_FILE_INFORMATION info;
        int ok = GetFileInformationByHandle(f, &info) && !(info.dwFileAttributes & LINK) &&
                 (((U)info.nFileSizeHigh << 32) | info.nFileSizeLow) == length;
        while (ok && length)
        {
            DWORD got = 0;
            ok = ReadFile(f, j->buffer, sizeof j->buffer, &got, NULL) && got && got <= length &&
                 ar.write_data(zip, j->buffer, got) == got;
            length -= got;
        }
        CloseHandle(f);
        if (!ok)
            return 0;
    }
    if (ar.write_finish_entry(zip) != 0)
        return 0;
    if (!dir)
        return 1;
    size_t n = wcslen(j->work);
    if (n > N - 264)
        return 0;
    StringCchCopyW(j->work + n, N - n, L"\\*");
    WIN32_FIND_DATAW data;
    HANDLE h = FindFirstFileExW(j->work, FindExInfoBasic, &data, FindExSearchNameMatch, NULL, 0);
    if (h == INVALID_HANDLE_VALUE)
        return GetLastError() == ERROR_FILE_NOT_FOUND;
    int ok = 1;
    do
    {
        if (dots(data.cFileName))
            continue;
        StringCchCopyW(j->work + n + 1, N - n - 1, data.cFileName);
        if (!arPackOne(j, zip, start, depth + 1))
        {
            ok = 0;
            break;
        }
    } while (FindNextFileW(h, &data));
    ok = ok && GetLastError() == ERROR_NO_MORE_FILES;
    FindClose(h);
    j->work[n] = 0;
    return ok;
}
static int arPack(LxArchiveJob *j)
{
    if (!InitOnceExecuteOnce(&arOnce, lxArchiveLoad, NULL, NULL))
        return 0;
    WCHAR base[260]; cp(base, UI(588));
    if (j->count == 1)
    {
        cp(base, j->names[0]);
        WCHAR *dot = wcsrchr(base, '.');
        if (dot && dot != base)
            *dot = 0;
        if (!arComponent(base) || wcslen(base) > 230)
            cp(base, UI(588));
    }
    HANDLE f = INVALID_HANDLE_VALUE;
    for (int k = 1; k < 1000; k++)
    {
        WCHAR leaf[260];
        if (k == 1)
            fmt(leaf, L"%s.zip", base);
        else
            fmt(leaf, L"%s (%d).zip", base, k);
        if (FAILED(join(j->output, j->source, leaf)))
            break;
        f = CreateFileW(j->output, GENERIC_WRITE | DELETE, 0, NULL, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, NULL);
        if (f != INVALID_HANDLE_VALUE)
            break;
        if (GetLastError() != ERROR_FILE_EXISTS && GetLastError() != ERROR_ALREADY_EXISTS)
            break;
    }
    if (f == INVALID_HANDLE_VALUE)
    {
        j->output[0] = 0;
        return 0;
    }
    void *zip = ar.write_new();
    int ok = zip && ar.write_set_format_zip(zip) == 0 && ar.write_set_bytes_per_block(zip, 0) == 0 &&
             ar.write_set_format_option(zip, "zip", "hdrcharset", "UTF-8") == 0 &&
             ar.write_open(zip, f, NULL, arSend, NULL) == 0;
    for (int i = 0; ok && i < j->count; i++)
    {
        ok = SUCCEEDED(join(j->work, j->source, j->names[i])) &&
             arPackOne(j, zip, wcslen(j->work) - wcslen(j->names[i]), 0);
    }
    if (zip)
    {
        if (ar.write_close(zip) != 0)
            ok = 0;
        ar.write_free(zip);
    }
    if (!ok)
    {
        FILE_DISPOSITION_INFO drop = {TRUE};
        if (SetFileInformationByHandle(f, FileDispositionInfo, &drop, sizeof drop))
            j->output[0] = 0;
    }
    CloseHandle(f);
    return ok;
}
static DWORD WINAPI arWorker(void *data)
{
    LxArchiveJob *j = data;
    j->ok = j->count ? arPack(j) : arUnpack(j);
    SecureZeroMemory(j->key,sizeof j->key);
    if (!PostMessageW(j->owner, LX_ARCHIVE_DONE, 0, (LPARAM)j))
        arDiscard(j);
    return 0;
}
#include "archivepassword.h"
static void arStart(LxArchiveJob *j);
static void finishArchive(void *data)
{
    LxArchiveJob *j = data;
    if (j->askKey || j->invalidKey) {
        SetWindowTextW(status,L"");
        int retry=(!j->invalidKey || MessageBoxW(win,UI(692),UI(690),MB_ICONWARNING|MB_RETRYCANCEL)==IDRETRY)
                  && arPassword(j);
        arRunning=0;
        j->askKey=j->invalidKey=0;
        if(retry) arStart(j); else arDiscard(j);
        return;
    }
    if(j->external){
        SetWindowTextW(status,L"");
        if(*j->output) issue(UI(591));
        arOfferExternal(j->source);
        if(*j->output)post(4);
        arRunning=0;
        arDiscard(j);
        return;
    }
    arRunning = 0;
    if (!j->ok)
        issue(*j->output
                  ? UI(591)
                  : UI(592));
    else
    {
        if (j->skipped)
            issue(UI(593));
        WCHAR msg[520];
        fmt(msg, UI(594), PathFindFileNameW(j->output));
        SetWindowTextW(status, msg);
    }
    if (*j->output)
    {
        WCHAR *slash = wcsrchr(j->output, L'\\');
        if (slash)
        {
            if (slash == j->output + 2 && j->output[1] == ':')
                slash++;
            *slash = 0;
            if (!lstrcmpiW(cwd, j->output))
                post(4);
        }
    }
    arDiscard(j);
}
static void arStart(LxArchiveJob *j)
{
    if (arRunning)
    {
        arDiscard(j);
        issue(UI(595));
        return;
    }
    j->owner = win;
    HANDLE h = CreateThread(NULL, 0, arWorker, j, 0, NULL);
    if (h)
    {
        CloseHandle(h);
        arRunning = 1;
        SetWindowTextW(status, j->count ? UI(596) : UI(597));
    }
    else
    {
        arDiscard(j);
        issue(UI(598));
    }
}
static void archiveExtract(const WCHAR *path)
{
    if (!archiveType(path))return;
    DWORD attr=GetFileAttributesW(path);
    if(attr==INVALID_FILE_ATTRIBUTES || (attr&(FILE_ATTRIBUTE_OFFLINE|FILE_ATTRIBUTE_RECALL_ON_OPEN|FILE_ATTRIBUTE_RECALL_ON_DATA_ACCESS))){
        issue(UI(489));return;
    }
    LxArchiveJob *j = calloc(1, sizeof *j);
    if (!j)
        return;
    cp(j->source, path);
    arStart(j);
}
static void archiveCreate(void)
{
    int n = ListView_GetSelectedCount(list);
    if (!n)
    {
        issue(UI(257));
        return;
    }
    LxArchiveJob *j = calloc(1, sizeof *j);
    if (!j)
        return;
    cp(j->source, cwd);
    j->names = calloc(n, sizeof(WCHAR *));
    if (!j->names)
    {
        free(j);
        return;
    }
    for (int i = selected(); i >= 0 && i < visible && j->count < n; i = ListView_GetNextItem(list, i, LVNI_SELECTED))
    {
        if (!arComponent(view[i]->name) || !(j->names[j->count] = _wcsdup(view[i]->name)))
            break;
        j->count++;
    }
    if (j->count != n)
    {
        arDiscard(j);
        issue(UI(599));
        return;
    }
    arStart(j);
}
