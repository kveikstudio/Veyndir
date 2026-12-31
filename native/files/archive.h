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
extern int lx_archive_type(const WCHAR *,size_t);
extern int lx_archive_part(const WCHAR *,size_t);
extern size_t lx_archive_canonical(const WCHAR *,size_t,WCHAR *,size_t,int);
extern int lx_archive_selected(const WCHAR *,size_t,const WCHAR *,size_t);
static int archiveType(const WCHAR *path)
{
    return lx_archive_type(path,wcslen(path));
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
// Blood rejects all ordinary device names. Keep the legacy Windows
// collation check for non-ASCII aliases (such as ignorable characters).
static int arLocaleSafe(const WCHAR *name,size_t n)
{
    size_t i=0;
    while(i<n && name[i]!='.' && name[i]!=' ' && name[i]<128) i++;
    if(i==n || name[i]=='.' || name[i]==' ') return 1;
    while(i<n && name[i]!='.' && name[i]!=' ') i++;
    n=i;
    WCHAR base[256];
    StringCchCopyNW(base, ARRAYSIZE(base), name, n);
    if (!lstrcmpiW(base, L"CON") || !lstrcmpiW(base, L"NUL") || !lstrcmpiW(base, L"AUX") || !lstrcmpiW(base, L"PRN") ||
        !lstrcmpiW(base, L"CONIN$") || !lstrcmpiW(base, L"CONOUT$") || !lstrcmpiW(base, L"CLOCK$"))
        return 0;
    if (wcslen(base) == 4 && (!_wcsnicmp(base, L"COM", 3) || !_wcsnicmp(base, L"LPT", 3)) &&
        wcschr(L"0123456789¹²³", base[3]))
        return 0;
    return 1;
}
static int arComponent(const WCHAR *name)
{
    size_t n=wcslen(name);
    return lx_archive_part(name,n) && arLocaleSafe(name,n);
}
// Count includes the terminating NUL. The root ./ is valid on extraction
// but has no corresponding row in the archive browser.
static size_t arNormalize(WCHAR *out,size_t cap,const WCHAR *raw,int dir)
{
    if(!raw) return 0;
    size_t count=lx_archive_canonical(raw,wcslen(raw),out,cap,dir);
    if(!count) return 0;
    for(const WCHAR *part=out;*part;){
        size_t n=wcscspn(part,L"/");
        if(!arLocaleSafe(part,n)) return 0;
        part+=n;
        if(*part) part++;
    }
    return count;
}
static int arPath(LxArchiveJob *j, const WCHAR *entry, int dir)
{
    size_t len=wcslen(j->output);
    if(len+1>=N) return 0;
    cp(j->work,j->output);
    j->work[len++]='\\';
    WCHAR *relative=j->work+len;
    if(!arNormalize(relative,N-len,entry,dir)) return 0;
    // The full path was checked before creating anything. Verify each
    // newly visited directory against the filesystem, including links.
    for(WCHAR *p=relative;*p;p++) {
        if(*p!='/') continue;
        *p=0;
        if(!CreateDirectoryW(j->work,NULL) && GetLastError()!=ERROR_ALREADY_EXISTS) return 0;
        DWORD a=GetFileAttributesW(j->work);
        if(a==INVALID_FILE_ATTRIBUTES || (a & (LINK|DIR))!=DIR) return 0;
        if(!p[1]) break;
        *p='\\';
    }
    return 1;
}
static int arChosen(LxArchiveJob *j,void *e)
{
    if(!j->selection)return 1;
    size_t count=arNormalize(j->work,N,ar.entry_pathname_w(e),ar.entry_filetype(e)==LX_AR_DIR);
    return count>1 && lx_archive_selected(j->work,count-1,j->selection,wcslen(j->selection));
}
// The first pass examines ZIP metadata without creating files. For encrypted ZIP
// entries check the password and authentication data first, even for mixed ZIPs.
// The check is bounded by the same limits as extraction and streams one buffer.
typedef struct {
    LxArchiveJob *job;
    void *reader,*entry;
    HANDLE file;
    int status,prefix;
    unsigned seen;
} ArchiveStream;
extern int lx_archive_stream(ArchiveStream *,int,int,int,int,int);
extern int lx_archive_create(ArchiveStream *);
int lx_ar_header(ArchiveStream *s,DWORD *flags)
{
    s->status=ar.read_next_header(s->reader,&s->entry);
    if(s->status)return s->status;
    s->seen++;
    void *e=s->entry;
    unsigned type=ar.entry_filetype(e);
    *flags=(arChosen(s->job,e)?1:0)|(ar.entry_is_encrypted(e)?2:0)|
        (type==LX_AR_FILE?4:0)|(type==LX_AR_DIR?8:0)|
        ((ar.entry_hardlink_w(e)||ar.entry_symlink_w(e))?16:0);
    return 0;
}
void lx_ar_skip(ArchiveStream *s){s->job->skipped++;}
int lx_ar_path(ArchiveStream *s,int dir)
{
    if(!arPath(s->job,ar.entry_pathname_w(s->entry),dir))return 0;
    if(dir)return 1;
    s->file=CreateFileW(s->job->work,GENERIC_WRITE|DELETE,0,NULL,CREATE_NEW,FILE_FLAG_OPEN_REPARSE_POINT,NULL);
    return s->file!=INVALID_HANDLE_VALUE;
}
int lx_ar_read(ArchiveStream *s)
{
    return (int)ar.read_data(s->reader,s->job->buffer,sizeof s->job->buffer);
}
int lx_ar_write(ArchiveStream *s,DWORD count)
{
    DWORD written=0;
    return count<=sizeof s->job->buffer && WriteFile(s->file,s->job->buffer,count,&written,NULL) && written==count;
}
int lx_ar_close(ArchiveStream *s,int complete)
{
    if(!complete){
        FILE_DISPOSITION_INFO drop={TRUE};
        SetFileInformationByHandle(s->file,FileDispositionInfo,&drop,sizeof drop);
    }else if(ar.entry_mtime_is_set(s->entry)){
        int64_t seconds=ar.entry_mtime(s->entry);
        if(seconds>=-11644473600LL && seconds<=253402300799LL){
            U stamp=(U)(seconds+11644473600LL)*10000000ULL;
            FILETIME last={(DWORD)stamp,(DWORD)(stamp>>32)};
            SetFileTime(s->file,NULL,NULL,&last);
        }
    }
    return CloseHandle(s->file);
}
int lx_ar_create(ArchiveStream *s,int attempt)
{
    LxArchiveJob *j=s->job;
    HRESULT hr=attempt==1?fmt(j->output,L"%.*s",s->prefix,j->source)
                        :fmt(j->output,L"%.*s (%d)",s->prefix,j->source,attempt);
    if(FAILED(hr))return -1;
    if(CreateDirectoryW(j->output,NULL))return 1;
    DWORD error=GetLastError();
    return error==ERROR_ALREADY_EXISTS || error==ERROR_FILE_EXISTS?0:-1;
}
static int arCheckZip(LxArchiveJob *j)
{
    ArchiveStream s={.job=j,.reader=arOpenKey(j->source,j->key)};
    if(!s.reader)return 0;
    int result=lx_archive_stream(&s,1,1,!!ar.read_add_passphrase,!!*j->key,0);
    ar.read_free(s.reader);
    SecureZeroMemory(j->buffer,sizeof j->buffer);
    if(result==-2)j->external=1;
    if(result==-3)j->askKey=1;
    if(result==-4)j->invalidKey=1;
    return result==1;
}
static int arUnpack(LxArchiveJob *j)
{
    int type=archiveType(j->source);
    if(type==AR_ZIP && !arCheckZip(j))return 0;
    WCHAR *dot=wcsrchr(j->source,'.');
    if(!dot)return 0;
    if(type>AR_TAR && dot-j->source>=4 && !_wcsnicmp(dot-4,L".tar",4))dot-=4;
    ArchiveStream s={.job=j,.reader=arOpenKey(j->source,j->key),.prefix=(int)(dot-j->source)};
    if(!s.reader){j->external=type==AR_7Z || type==AR_RAR;return 0;}
    if(!lx_archive_create(&s)){
        j->output[0]=0;
        ar.read_free(s.reader);
        return 0;
    }
    int result=lx_archive_stream(&s,0,type==AR_ZIP,!!ar.read_add_passphrase,!!*j->key,j->selection && *j->selection);
    if(result==-2 || (s.status<0 && (type==AR_7Z || type==AR_RAR) &&
        (!s.seen || (ar.read_has_encrypted_entries && ar.read_has_encrypted_entries(s.reader)>0)))) j->external=1;
    ar.read_free(s.reader);
    if(result!=1 && RemoveDirectoryW(j->output))j->output[0]=0;
    return result==1;
}
static intptr_t arSend(void *zip, void *context, const void *data, size_t size)
{
    DWORD written = 0;
    return size <= MAXDWORD && WriteFile((HANDLE)context, data, (DWORD)size, &written, NULL) && written == size
               ? (intptr_t)size
               : -1;
}
typedef struct { LxArchiveJob *job; void *zip; size_t start; } ArchivePack;
typedef struct { HANDLE h; WIN32_FIND_DATAW data; size_t n; int first; } PackCursor;
_Static_assert(sizeof(PackCursor)<=82*sizeof(U),"Blood pack cursor storage");
extern int lx_pack_items(ArchivePack *,int);
int lx_pack_select(ArchivePack *s,int i)
{
    LxArchiveJob *j=s->job;
    if(FAILED(join(j->work,j->source,j->names[i])))return 0;
    s->start=wcslen(j->work)-wcslen(j->names[i]);
    return 1;
}
int lx_pack_emit(ArchivePack *s)
{
    LxArchiveJob *j=s->job;
    void *zip=s->zip;
    size_t start=s->start;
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
    return dir?2:1;
}
int lx_pack_open(ArchivePack *s,PackCursor *c)
{
    WCHAR *path=s->job->work;
    c->n=wcslen(path);
    if(c->n>N-264)return -1;
    wcscpy(path+c->n,L"\\*");
    c->first=1;
    c->h=FindFirstFileExW(path,FindExInfoBasic,&c->data,FindExSearchNameMatch,NULL,0);
    if(c->h!=INVALID_HANDLE_VALUE)return 1;
    DWORD error=GetLastError();
    path[c->n]=0;
    return error==ERROR_FILE_NOT_FOUND?0:-1;
}
int lx_pack_next(ArchivePack *s,PackCursor *c)
{
    do{
        if(!c->first && !FindNextFileW(c->h,&c->data))return GetLastError()==ERROR_NO_MORE_FILES?0:-1;
        c->first=0;
    }while(dots(c->data.cFileName));
    wcscpy(s->job->work+c->n+1,c->data.cFileName);
    return 1;
}
void lx_pack_close(ArchivePack *s,PackCursor *c)
{
    FindClose(c->h);
    s->job->work[c->n]=0;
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
    ArchivePack stream={.job=j,.zip=zip};
    if(ok)ok=lx_pack_items(&stream,j->count);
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
