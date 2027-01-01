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
extern int lx_archive_preview(void *,WCHAR *,size_t,size_t *);
int lx_ar_preview_next(void *reader,WCHAR *label,WCHAR *name)
{
    void *e=NULL;
    int status=ar.read_next_header(reader,&e);
    if(status)return status;
    const WCHAR *raw=ar.entry_pathname_w(e);
    StringCchCopyW(name,720,raw ? raw : UI(577));
    if(ar.entry_is_encrypted(e))StringCchCopyW(label,48,UI(488));
    else if(ar.entry_filetype(e)==LX_AR_DIR)StringCchCopyW(label,48,UI(19));
    else if(ar.entry_size(e)<0)StringCchCopyW(label,48,L"—");
    else pretty((U)ar.entry_size(e),label);
    return 0;
}
static WCHAR *archiveListing(const WCHAR *path)
{
    WCHAR *out=calloc(LX_AR_PREVIEW,sizeof(WCHAR));
    if(!out)return NULL;
    void *a=arOpen(path);
    size_t at=0;
    int footer=a ? lx_archive_preview(a,out,LX_AR_PREVIEW,&at) : 576;
    if(a)ar.read_free(a);
    if(footer)StringCchCopyW(out+at,LX_AR_PREVIEW-at,UI(footer));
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
extern int lx_archive_folders(WCHAR *,size_t,size_t);
static int arPath(LxArchiveJob *j, const WCHAR *entry, int dir)
{
    size_t len=wcslen(j->output);
    if(len+1>=N) return 0;
    cp(j->work,j->output);
    j->work[len++]='\\';
    WCHAR *relative=j->work+len;
    size_t units=arNormalize(relative,N-len,entry,dir);
    return units && lx_archive_folders(j->work,len+units,len);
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
    int status;
    unsigned seen;
} ArchiveStream;
extern int lx_archive_unpack(ArchiveStream *,const WCHAR *,size_t,int,int,WCHAR *,size_t,WCHAR *,size_t,BYTE *,size_t);
_Static_assert(sizeof(FILE_DISPOSITION_INFO)==1 && FileDispositionInfo==4,"Blood disposition ABI");
int lx_ar_header(ArchiveStream *s,DWORD *flags,WCHAR *work)
{
    if(work!=s->job->work)return -1;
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
int lx_ar_path(ArchiveStream *s,int dir,WCHAR *work)
{
    return work==s->job->work && arPath(s->job,ar.entry_pathname_w(s->entry),dir);
}
int lx_ar_read(ArchiveStream *s,BYTE *data,DWORD capacity)
{
    return (int)ar.read_data(s->reader,data,capacity);
}
int lx_ar_modified(ArchiveStream *s,int64_t *seconds)
{
    if(!ar.entry_mtime_is_set(s->entry))return 0;
    *seconds=ar.entry_mtime(s->entry);
    return 1;
}
int lx_ar_begin(ArchiveStream *s)
{
    s->status=0;
    s->seen=0;
    s->entry=NULL;
    s->reader=arOpenKey(s->job->source,s->job->key);
    return s->reader ? 1+!!ar.read_add_passphrase : 0;
}
int lx_ar_end(ArchiveStream *s)
{
    int unsupported=s->status<0 && (!s->seen ||
        (ar.read_has_encrypted_entries && ar.read_has_encrypted_entries(s->reader)>0));
    ar.read_free(s->reader);
    s->reader=NULL;
    return unsupported;
}
void lx_ar_wipe(BYTE *buffer){SecureZeroMemory(buffer,LX_AR_BUFFER);}
static int arUnpack(LxArchiveJob *j)
{
    ArchiveStream s={.job=j};
    int result=lx_archive_unpack(&s,j->source,wcslen(j->source),!!*j->key,j->selection && *j->selection,
                                 j->output,N,j->work,N,j->buffer,sizeof j->buffer);
    j->external=result==-2;
    j->askKey=result==-3;
    j->invalidKey=result==-4;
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
_Static_assert(sizeof(WIN32_FILE_ATTRIBUTE_DATA)==36 &&
    offsetof(WIN32_FILE_ATTRIBUTE_DATA,ftLastWriteTime)==20 &&
    offsetof(WIN32_FILE_ATTRIBUTE_DATA,nFileSizeHigh)==28 &&
    sizeof(BY_HANDLE_FILE_INFORMATION)==52 &&
    offsetof(BY_HANDLE_FILE_INFORMATION,nFileSizeHigh)==32,"Blood archive metadata layout");
extern int lx_pack_job(ArchivePack *,int,const WCHAR *,size_t,const WCHAR *,size_t,WCHAR *,size_t,WCHAR *,size_t,BYTE *,size_t);
int lx_pack_begin(ArchivePack *s,HANDLE file)
{
    s->zip=ar.write_new();
    return s->zip && ar.write_set_format_zip(s->zip)==0 && ar.write_set_bytes_per_block(s->zip,0)==0 &&
           ar.write_set_format_option(s->zip,"zip","hdrcharset","UTF-8")==0 &&
           ar.write_open(s->zip,file,NULL,arSend,NULL)==0;
}
int lx_pack_end(ArchivePack *s)
{
    if(!s->zip)return 0;
    int success=ar.write_close(s->zip)==0;
    ar.write_free(s->zip);
    s->zip=NULL;
    return success;
}
int lx_pack_select(ArchivePack *s,int i,WCHAR *path)
{
    LxArchiveJob *j=s->job;
    if(FAILED(join(path,j->source,j->names[i])))return 0;
    s->start=wcslen(path)-wcslen(j->names[i]);
    return 1;
}
void lx_pack_skip(ArchivePack *s){s->job->skipped++;}
int lx_pack_header(ArchivePack *s,const WCHAR *path,int dir,U length,int64_t seconds)
{
    void *e=ar.entry_new();
    if(!e)return 0;
    ar.entry_copy_pathname_w(e,path+s->start);
    ar.entry_set_mode(e,dir ? LX_AR_DIR|0755 : LX_AR_FILE|0644);
    ar.entry_set_size(e,length);
    ar.entry_set_mtime(e,seconds,0);
    int status=ar.write_header(s->zip,e);
    ar.entry_free(e);
    return status==0;
}
int lx_pack_write(ArchivePack *s,const BYTE *data,DWORD length)
{
    return length<=LX_AR_BUFFER && ar.write_data(s->zip,data,length)==length;
}
int lx_pack_finish(ArchivePack *s){return ar.write_finish_entry(s->zip)==0;}
extern HANDLE lx_pack_output(const WCHAR *,size_t,const WCHAR *,size_t,WCHAR *,size_t);
extern int lx_pack_close(HANDLE,int);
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
    ArchivePack stream={.job=j};
    return lx_pack_job(&stream,j->count,j->source,wcslen(j->source),base,wcslen(base),
                       j->output,N,j->work,N,j->buffer,sizeof j->buffer);
}
#include "archivepassword.h"

// The x64 job crosses the UI/worker boundary as one stable allocation.
// Blood accesses only the pointers and six ints following the three paths.
_Static_assert(offsetof(LxArchiveJob,source)==0 && offsetof(LxArchiveJob,output)==65536 &&
    offsetof(LxArchiveJob,names)==196608 && offsetof(LxArchiveJob,count)==196624 &&
    offsetof(LxArchiveJob,external)==196644 && offsetof(LxArchiveJob,owner)==197672 &&
    offsetof(Row,name)==28 && LX_ARCHIVE_DONE==0x8049 && CMD==0x8001,"Blood archive job ABI");

int lx_ar_component(const WCHAR *name){return arComponent(name);}
int lx_ar_job_pack(LxArchiveJob *j){return arPack(j);}
int lx_ar_job_unpack(LxArchiveJob *j){return arUnpack(j);}
void lx_ar_job_erase(LxArchiveJob *j){SecureZeroMemory(j->key,sizeof j->key);}
void lx_ar_job_discard(LxArchiveJob *j){arDiscard(j);}
int lx_ar_job_password(LxArchiveJob *j){return arPassword(j);}
int lx_ar_job_external(const WCHAR *source){return arOfferExternal(source);}
void lx_ar_job_status(const WCHAR *leaf)
{
    WCHAR message[520];
    fmt(message,UI(594),leaf);
    SetWindowTextW(status,message);
}

extern DWORD WINAPI lx_archive_worker(void *);
extern void lx_archive_start(LxArchiveJob *,HWND,LPTHREAD_START_ROUTINE,int *);
extern void lx_archive_finish(LxArchiveJob *,HWND,HWND,const WCHAR *,LPTHREAD_START_ROUTINE,int *);
extern void lx_archive_request(const WCHAR *,size_t,HWND,Row **,size_t,size_t,HWND,LPTHREAD_START_ROUTINE,int *);
static void arStart(LxArchiveJob *j)
{
    lx_archive_start(j,win,lx_archive_worker,&arRunning);
}
static void finishArchive(void *data)
{
    lx_archive_finish(data,win,status,cwd,lx_archive_worker,&arRunning);
}
extern int lx_archive_available(const WCHAR *,size_t);
static void archiveExtract(const WCHAR *path)
{
    lx_archive_request(path,wcslen(path)+1,NULL,NULL,0,sizeof(LxArchiveJob),win,lx_archive_worker,&arRunning);
}
static void archiveCreate(void)
{
    lx_archive_request(cwd,wcslen(cwd)+1,list,view,visible,sizeof(LxArchiveJob),win,lx_archive_worker,&arRunning);
}
