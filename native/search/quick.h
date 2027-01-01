#pragma once
#include "index.h"
extern int lx_quick_abbreviate(const WCHAR *,size_t,int);
extern int lx_q_match(const WCHAR *,size_t,const WCHAR *,size_t,int,int,unsigned *);
extern int lx_quick_room(int,size_t,size_t);
extern void lx_q_timer(HWND,int,int);
extern void lx_q_read_term(HWND,HWND,WCHAR *,size_t);
extern void lx_q_refresh(HWND,int,int);
extern void lx_q_open(HWND,const WCHAR *,WNDPROC);
extern int lx_q_event(MSG *);
extern LRESULT CALLBACK lx_q_proc(HWND,UINT,WPARAM,LPARAM);
extern int lx_quick_remember(WCHAR *,size_t,int,const WCHAR *,size_t);
extern void lx_quick_update(HWND,HWND,int,int,int,int);
typedef struct QHit
{
    struct QHit *next, *added;
    int rank;
    WCHAR path[1];
} QHit;
typedef struct
{
    LONG id;
    int source, abbreviate;
    size_t termLen;
    WCHAR term[512];
} QQuery;
typedef struct
{
    QQuery query;
    WCHAR base[N], home[MAX_PATH];
} QTask;
static HWND qp, qe, ql;
static LONG volatile qVersion;
static SRWLOCK qLock = SRWLOCK_INIT;
static QHit *qNew, *qTable[8192], **qItems;
static int qTotal, qCount, qPending, qManual, qFailed;
static size_t qAbbrevBytes;
static int qAbbrevCount;
static WCHAR qTerm[512], qRecent[24][MAX_PATH];
static int qRecentCount;
static void qRemember(const WCHAR *path)
{
    qRecentCount=lx_quick_remember(qRecent[0],sizeof qRecent/sizeof(WCHAR),qRecentCount,path,wcslen(path)+1);
}
static void qPlanPeek(void);
static void qClear(void)
{
    InterlockedIncrement(&qVersion);
    AcquireSRWLockExclusive(&qLock);
    for (int i = 0; i < 8192; i++)
    {
        QHit *a = qTable[i];
        while (a)
        {
            QHit *next = a->next;
            free(a);
            a = next;
        }
        qTable[i] = NULL;
    }
    qNew = NULL;
    qAbbrevBytes = qAbbrevCount = 0;
    qTotal = qCount = qPending = qFailed = 0;
    ReleaseSRWLockExclusive(&qLock);
    free(qItems);
    qItems = NULL;
    qManual = 0;

}
static int qAccept(void *ptr, const WCHAR *path)
{
    QQuery *job = ptr;
    if (job->id != qVersion)
        return 0;
    if (!path || !*path)
        return 1;
    size_t n = wcslen(path);
    if (n >= N) return 1;
    unsigned hash=0;
    int rank=lx_q_match(path,n+1,job->term,job->termLen+1,job->source,job->abbreviate,&hash);
    if (rank<0) return 1;
    int fuzzy=job->termLen && rank>=10;
    AcquireSRWLockExclusive(&qLock);
    if (job->id != qVersion)
    {
        ReleaseSRWLockExclusive(&qLock);
        return 0;
    }
    for (QHit *it = qTable[hash]; it; it = it->next)
        if (!lstrcmpiW(it->path, path))
        {
            ReleaseSRWLockExclusive(&qLock);
            return 1;
        }
    // Abbreviations can expand far beyond the literal result set. Bound the
    // extra storage only, so literal paths remain discoverable even afterwards.
    size_t bytesNeeded = sizeof(QHit) + n * sizeof(WCHAR);
    if (fuzzy && !lx_quick_room(qAbbrevCount,qAbbrevBytes,bytesNeeded)) {
        ReleaseSRWLockExclusive(&qLock);
        return 1;
    }
    QHit *newItem = calloc(1, bytesNeeded);
    if (newItem)
    {
        newItem->rank = rank;
        wcscpy(newItem->path, path);
        newItem->next = qTable[hash];
        qTable[hash] = newItem;
        newItem->added = qNew;
        qNew = newItem;
        if (fuzzy) {
            qAbbrevCount++;
            qAbbrevBytes += bytesNeeded;
        }
        qTotal++;
    }
    else
        qFailed = 1;
    ReleaseSRWLockExclusive(&qLock);
    return newItem != NULL;
}
static int qSort(const void *x, const void *y)
{
    const QHit *a = *(QHit **)x, *b = *(QHit **)y;
    if (a->rank != b->rank)
        return a->rank - b->rank;
    return lstrcmpiW(a->path, b->path);
}
void lx_quick_sort(int start){qsort(qItems+start,qCount-start,sizeof *qItems,qSort);}
QHit *lx_quick_identity(int row){return qItems[row];}
void lx_quick_plan_peek(void){qPlanPeek();}
static void qUpdate(void)
{
    int pending, failed, old = qCount;
    AcquireSRWLockExclusive(&qLock);
    pending = qPending;
    failed = qFailed;
    if (qCount < qTotal)
    {
        QHit **arr = realloc(qItems, qTotal * sizeof(*arr));
        if (arr)
        {
            qItems = arr;
            for (QHit *it = qNew; it; it = it->added)
                qItems[qCount++] = it;
            qNew = NULL;
        }
    }
    ReleaseSRWLockExclusive(&qLock);
    lx_quick_update(qp,ql,old,qCount,qManual,pending);
    WCHAR line[200];
    if (!*qTerm)
        cp(line, UI(461));
    else
        fmt(line, UI(462), qCount,
            pending  ? UI(463)
            : failed ? UI(464)
                     : L"");
    WCHAR previous[200];
    GetWindowTextW(qp,previous,ARRAYSIZE(previous));
    if (wcscmp(line,previous)) {
        SetWindowTextW(qp,line);
        lx_q_refresh(qp,0,dpi);
    }
}
_Static_assert(sizeof(WIN32_FIND_DATAW)==592 &&
    offsetof(WIN32_FIND_DATAW,dwFileAttributes)==0 &&
    offsetof(WIN32_FIND_DATAW,cFileName)==44,"Blood directory ABI");
extern void lx_quick_tree(QTask *,DWORD,const WCHAR *,size_t,const WCHAR *,size_t);
int lx_quick_active(QTask *j){return j->query.id==qVersion;}
int lx_quick_accept(QTask *j,const WCHAR *path){return qAccept(&j->query,path);}
static DWORD WINAPI qWorker(void *data)
{
    QTask *j = data;
    exposeCloudMetadata();
    if (j->query.source == 1)
    {
        HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
        if (SUCCEEDED(hr))
        {
            if (j->query.id == qVersion)
                indexFolders(j->query.term, &j->query, qAccept);
            CoUninitialize();
        }
    }
    else
    {
        SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
        lx_quick_tree(j,GetLogicalDrives(),j->base,wcslen(j->base)+1,j->home,wcslen(j->home)+1);
    }
    AcquireSRWLockExclusive(&qLock);
    if (j->query.id == qVersion)
        qPending--;
    ReleaseSRWLockExclusive(&qLock);
    free(j);
    return 0;
}
static void qInitQuery(QQuery *query,int source)
{
    query->id = qVersion;
    query->source = source;
    cp(query->term,qTerm);
    query->termLen = wcslen(query->term);
    query->abbreviate = lx_quick_abbreviate(query->term,query->termLen,source);
}
static void qRun(int source)
{
    QTask *job = calloc(1, sizeof *job);
    if (!job)
        return;
    qInitQuery(&job->query,source);
    cp(job->base, cwd);
    cp(job->home, places[0]);
    AcquireSRWLockExclusive(&qLock);
    qPending++;
    ReleaseSRWLockExclusive(&qLock);
    HANDLE thread = CreateThread(NULL, 0, qWorker, job, 0, NULL);
    if (thread)
        CloseHandle(thread);
    else
    {
        free(job);
        AcquireSRWLockExclusive(&qLock);
        qPending--;
        qFailed = 1;
        ReleaseSRWLockExclusive(&qLock);
    }
    lx_q_timer(qp,2,1);
}
typedef struct { QQuery query; WCHAR path[N]; } QuickSeed;
extern void lx_quick_seeds(QuickSeed *,int,int,int,int,int,int);
void lx_quick_seed(QuickSeed *s,int source,int i)
{
    s->query.source=source==34?33:source;
    if(source==34){
        if((rows[i]->attr&DIR) && SUCCEEDED(join(s->path,cwd,rows[i]->name)))
            qAccept(&s->query,s->path);
    }else qAccept(&s->query,source<32?qRecent[i]:places[i]);
}
static void qQuery(void)
{
    qClear();
    qPlanPeek();
    lx_q_read_term(qp,qe,qTerm,ARRAYSIZE(qTerm));
    QuickSeed seed;
    qInitQuery(&seed.query,0);
    lx_quick_seeds(&seed,qRecentCount,basePlaces,placeCount,count,!!*qTerm,searchMode);
    if (*qTerm)
    {
        lx_q_timer(qp,1,1);
        lx_q_timer(qp,3,1);
    }
    qUpdate();
}

typedef struct
{
    LONG seq;
    WCHAR full[N];
    union { int counts[4]; struct { int folders,files,more,denied; }; };
    union { WCHAR labels[5200]; struct { WCHAR dirs[10][260],names[10][260]; }; };
} QPeek;
static QPeek *qContent;
static volatile LONG qSerial;

int lx_peek_current(LONG seq){return seq==qSerial;}
extern void lx_quick_peek(LONG,WCHAR *,size_t,int *,size_t,WCHAR *,size_t);
static DWORD WINAPI qRead(void *data)
{
    QPeek *q = data;
    exposeCloudMetadata();
    lx_quick_peek(q->seq,q->full,N,q->counts,4,q->labels,5200);
    if (q->seq != qSerial || !PostMessageW(win, WM_APP + 86, 0, (LPARAM)q))
        free(q);
    return 0;
}
static void qRefreshPreview(void){lx_q_refresh(qp,1,dpi);}
static void qPlanPeek(void)
{
    InterlockedIncrement(&qSerial);
    free(qContent);
    qContent = NULL;
    lx_q_timer(qp,4,qCount);
    qRefreshPreview();
}
static void qPeekNow(void)
{
    int i = (int)SendMessageW(ql, LB_GETCURSEL, 0, 0);
    if (i < 0 || i >= qCount)
        return;
    QPeek *q = calloc(1, sizeof *q);
    if (!q)
        return;
    q->seq = qSerial;
    cp(q->full, qItems[i]->path);
    HANDLE t = CreateThread(NULL, 0, qRead, q, 0, NULL);
    if (t)
        CloseHandle(t);
    else
        free(q);
}
static LRESULT qReceive(QPeek *data)
{
    if (qp && data->seq == qSerial)
    {
        free(qContent);
        qContent = data;
        qRefreshPreview();
    }
    else
        free(data);
    return 0;
}
static void qChoose(int i)
{
    if (!qCount)
        return;
    i = max(0, min(i, qCount - 1));
    qManual = 1;
    SendMessageW(ql, LB_SETCURSEL, i, 0);
    qPlanPeek();
}
static void qClose(void)
{
    if (!qp)
        return;
    HWND h = qp;
    qp = NULL;
    InterlockedIncrement(&qSerial);
    free(qContent);
    qContent = NULL;
    ql = qe = NULL;
    qClear();
    DestroyWindow(h);
    SetFocus(list);
}
static void qGo(int tab)
{
    int i = (int)SendMessageW(ql, LB_GETCURSEL, 0, 0);
    if (i < 0 || i >= qCount)
        return;
    cp(crumbTarget, qItems[i]->path);
    qClose();
    post(tab ? 28 : 8);
}

// The callbacks above retain the shared worker state. Blood owns the
// window procedure, control creation, message routing and painting.
HWND lx_q_window(void){return qp;}
HWND lx_q_edit(void){return qe;}
HWND lx_q_list(void){return ql;}
int lx_q_count(void){return qCount;}
void lx_q_targets(HWND window,HWND edit,HWND table){qp=window;qe=edit;ql=table;}
void lx_q_choose(int row){qChoose(row);}
void lx_q_go(int tab){qGo(tab);}
void lx_q_close(void){qClose();}
void lx_q_update(void){qUpdate();}
void lx_q_run(int source){qRun(source);}
void lx_q_peek(void){qPeekNow();}
void lx_q_query(void){qQuery();}
HFONT lx_q_mini(void){return mini;}
COLORREF lx_q_edge(void){return edge;}
COLORREF lx_q_highlight(void){return highlight;}

int lx_q_pending(int *files,int *folders,WCHAR *summary)
{
    QPeek *p=qContent;
    if (!p) return 470;
    if (p->denied) return 31;
    *files=p->files;
    *folders=p->folders;
    StringCchPrintfW(summary,160,UI(471),p->folders,p->files,p->more?UI(472):L"");
    return 0;
}
const WCHAR *lx_q_line(int index)
{
    QPeek *p=qContent;
    if (!p || index<0 || index>=10 || index>=p->folders+p->files) return L"";
    return index<p->folders ? p->dirs[index] : p->names[index-p->folders];
}
HDC lx_q_item(const DRAWITEMSTRUCT *d,RECT *r,int *on,const WCHAR **label,const WCHAR **full)
{
    if (!d || d->itemID>=(UINT)qCount) return NULL;
    const WCHAR *p=qItems[d->itemID]->path,*name=wcsrchr(p,L'\\');
    *label=name && name[1]?name+1:p;
    *full=p;
    *on=d->itemState & ODS_SELECTED;
    *r=d->rcItem;
    return d->hDC;
}
static void qOpen(void){lx_q_open(win,L"VeyndirQuickPath",lx_q_proc);}
static int qKey(MSG *m){return lx_q_event(m);}
