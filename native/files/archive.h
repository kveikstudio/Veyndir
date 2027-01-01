// Optional Windows libarchive. Resolve at first use to keep the normal startup
// path and private working set independent of the archive codecs.
#pragma once
#define LX_ARCHIVE_DONE (WM_APP + 73)
#define LX_AR_BUFFER 65536
#define LX_AR_FILE 0100000
#define LX_AR_DIR 0040000
#define LX_AR_PREVIEW 65536
// x64 slots shared with the Office and archive browser adapters. All
// remaining entries are resolved and invoked in archive_codec.blood.
typedef struct {
    void *(*read_new)(void);
    int (*read_support_format_zip)(void *);
    uintptr_t rar[2];
    int (*read_open_filename_w)(void *,const WCHAR *,size_t);
    int (*read_next_header)(void *,void **);
    intptr_t (*read_data)(void *,void *,size_t);
    int (*read_free)(void *);
    const WCHAR *(*entry_pathname_w)(void *);
    int64_t (*entry_size)(void *);
    unsigned (*entry_filetype)(void *);
    const WCHAR *(*entry_hardlink_w)(void *);
    const WCHAR *(*entry_symlink_w)(void *);
    int (*entry_is_encrypted)(void *);
    int (*entry_mtime_is_set)(void *);
    int64_t (*entry_mtime)(void *);
    uintptr_t writer_and_filters[22];
    int (*read_add_passphrase)(void *,const char *);
    int (*read_has_encrypted_entries)(void *);
} LxArchive;
_Static_assert(sizeof(LxArchive)==40*8 && offsetof(LxArchive,read_add_passphrase)==38*8,"Blood archive table");
static LxArchive ar;
static INIT_ONCE arOnce = INIT_ONCE_STATIC_INIT;
extern int lx_codec_resolve(LxArchive *,size_t);
static BOOL CALLBACK lxArchiveLoad(PINIT_ONCE once,void *param,void **result)
{
    LxArchive api={0};
    if(!lx_codec_resolve(&api,40))return FALSE;
    ar=api;
    return TRUE;
}
LxArchive *lx_codec_table(void){return InitOnceExecuteOnce(&arOnce,lxArchiveLoad,NULL,NULL) ? &ar : NULL;}
enum {AR_ZIP=1, AR_RAR, AR_7Z, AR_TAR, AR_GZIP, AR_BZIP, AR_XZ, AR_ZSTD};
extern int lx_archive_type(const WCHAR *,size_t);
extern int lx_codec_component(const WCHAR *,size_t);
extern size_t lx_codec_normalize(const WCHAR *,size_t,WCHAR *,size_t,int);
extern int lx_codec_selected(const WCHAR *,size_t,int,const WCHAR *,size_t,WCHAR *,size_t);
extern int lx_codec_destination(const WCHAR *,size_t,const WCHAR *,size_t,int,WCHAR *,size_t);
extern void *lx_codec_reader(const WCHAR *,size_t,const char *);
static int archiveType(const WCHAR *path)
{
    return lx_archive_type(path,wcslen(path));
}
static void *arOpenKey(const WCHAR *path,const char *key)
{
    return lx_codec_reader(path,wcslen(path)+1,key && *key ? key : NULL);
}
static void *arOpen(const WCHAR *path) { return arOpenKey(path,NULL); }
extern void lx_codec_preview(const WCHAR *,size_t,WCHAR *,size_t);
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
    if(out)lx_codec_preview(path,wcslen(path)+1,out,LX_AR_PREVIEW);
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
extern void lx_codec_discard(LxArchiveJob *);
static size_t arNormalize(WCHAR *out,size_t cap,const WCHAR *raw,int dir)
{
    return raw ? lx_codec_normalize(raw,wcslen(raw),out,cap,dir) : 0;
}
static int arPath(LxArchiveJob *j,const WCHAR *entry,int dir)
{
    return entry && lx_codec_destination(j->output,wcslen(j->output),entry,wcslen(entry),dir,j->work,N);
}
int lx_codec_chosen(LxArchiveJob *j,const WCHAR *raw,int dir,WCHAR *work)
{
    if(work!=j->work)return 0;
    if(!j->selection)return 1;
    return raw && lx_codec_selected(raw,wcslen(raw),dir,j->selection,wcslen(j->selection),work,N);
}
int lx_codec_path(LxArchiveJob *j,const WCHAR *raw,int dir,WCHAR *work){return work==j->work && arPath(j,raw,dir);}
void *lx_codec_source(LxArchiveJob *j){return arOpenKey(j->source,j->key);}
// The first pass examines ZIP metadata without creating files. For encrypted ZIP
// entries check the password and authentication data first, even for mixed ZIPs.
// The check is bounded by the same limits as extraction and streams one buffer.
typedef struct {
    LxArchiveJob *job;
    void *reader,*entry;
    int status;
    unsigned seen;
} ArchiveStream;
extern int lx_codec_unpack(ArchiveStream *,LxArchiveJob *,const WCHAR *,size_t,int,int,WCHAR *,size_t,WCHAR *,size_t,BYTE *,size_t);
_Static_assert(sizeof(FILE_DISPOSITION_INFO)==1 && FileDispositionInfo==4,"Blood disposition ABI");
_Static_assert(sizeof(ArchiveStream)==32 && offsetof(ArchiveStream,status)==24,"Blood archive stream");
void lx_ar_skip(ArchiveStream *s){s->job->skipped++;}
void lx_ar_wipe(BYTE *buffer){SecureZeroMemory(buffer,LX_AR_BUFFER);}
static int arUnpack(LxArchiveJob *j)
{
    ArchiveStream s={.job=j};
    return lx_codec_unpack(&s,j,j->source,wcslen(j->source),!!*j->key,j->selection && *j->selection,
                           j->output,N,j->work,N,j->buffer,sizeof j->buffer);
}
extern intptr_t lx_codec_send(void *,void *,const void *,size_t);
typedef struct { LxArchiveJob *job; void *zip; size_t start; } ArchivePack;
_Static_assert(sizeof(WIN32_FILE_ATTRIBUTE_DATA)==36 &&
    offsetof(WIN32_FILE_ATTRIBUTE_DATA,ftLastWriteTime)==20 &&
    offsetof(WIN32_FILE_ATTRIBUTE_DATA,nFileSizeHigh)==28 &&
    sizeof(BY_HANDLE_FILE_INFORMATION)==52 &&
    offsetof(BY_HANDLE_FILE_INFORMATION,nFileSizeHigh)==32,"Blood archive metadata layout");
extern int lx_codec_pack(ArchivePack *,int,const WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t,
                         WCHAR *,size_t,WCHAR *,size_t,BYTE *,size_t);
_Static_assert(offsetof(ArchivePack,zip)==8 && offsetof(ArchivePack,start)==16,"Blood archive writer");
void *lx_codec_send_address(void){return (void *)lx_codec_send;}
int lx_pack_select(ArchivePack *s,int i,WCHAR *path)
{
    LxArchiveJob *j=s->job;
    if(FAILED(join(path,j->source,j->names[i])))return 0;
    s->start=wcslen(path)-wcslen(j->names[i]);
    return 1;
}
void lx_pack_skip(ArchivePack *s){s->job->skipped++;}
extern HANDLE lx_pack_output(const WCHAR *,size_t,const WCHAR *,size_t,WCHAR *,size_t);
extern int lx_pack_close(HANDLE,int);
static int arPack(LxArchiveJob *j)
{
    if (!InitOnceExecuteOnce(&arOnce, lxArchiveLoad, NULL, NULL))
        return 0;
    const WCHAR *name=j->count==1 ? j->names[0] : L"", *fallback=UI(588);
    ArchivePack stream={.job=j};
    return lx_codec_pack(&stream,j->count,j->source,wcslen(j->source),name,wcslen(name),fallback,wcslen(fallback),
                         j->output,N,j->work,N,j->buffer,sizeof j->buffer);
}
#include "archivepassword.h"

// The x64 job crosses the UI/worker boundary as one stable allocation.
// Blood accesses only the pointers and six ints following the three paths.
_Static_assert(offsetof(LxArchiveJob,source)==0 && offsetof(LxArchiveJob,output)==65536 &&
    offsetof(LxArchiveJob,names)==196608 && offsetof(LxArchiveJob,count)==196624 &&
    offsetof(LxArchiveJob,external)==196644 && offsetof(LxArchiveJob,owner)==197672 &&
    offsetof(Row,name)==28 && LX_ARCHIVE_DONE==0x8049 && CMD==0x8001,"Blood archive job ABI");

int lx_ar_component(const WCHAR *name){return lx_codec_component(name,wcslen(name));}
int lx_ar_job_pack(LxArchiveJob *j){return arPack(j);}
int lx_ar_job_unpack(LxArchiveJob *j){return arUnpack(j);}
void lx_ar_job_erase(LxArchiveJob *j){SecureZeroMemory(j->key,sizeof j->key);}
void lx_ar_job_discard(LxArchiveJob *j){lx_codec_discard(j);}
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
