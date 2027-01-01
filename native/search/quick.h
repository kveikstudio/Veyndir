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
typedef struct {
    SRWLOCK lock;
    QHit *head;
    size_t bytes;
    int approx,total,pending,failed;
    QHit *slots[8192];
} QInbox;
static QInbox qInbox;
_Static_assert(offsetof(QInbox,head)==8 && offsetof(QInbox,slots)==40 &&
    offsetof(QHit,path)==20 && sizeof(QHit)==24,"Quick Path result ABI");
#define qTotal qInbox.total
#define qNew qInbox.head
static QHit **qItems;
static int qCount,qManual;
static WCHAR qTerm[512], qRecent[24][MAX_PATH];
static int qRecentCount;
QInbox *lx_q_inbox(void){return &qInbox;}
LONG lx_q_version(void){return qVersion;}
static void qRemember(const WCHAR *path)
{
    qRecentCount=lx_quick_remember(qRecent[0],sizeof qRecent/sizeof(WCHAR),qRecentCount,path,wcslen(path)+1);
}
static void qPlanPeek(void);
extern void lx_q_discard(QHit **);
static void qClear(void)
{
    InterlockedIncrement(&qVersion);
    lx_q_discard(qItems);
    qItems=NULL;
    qCount=qManual=0;
}
extern int lx_q_offer(LONG,const WCHAR *,size_t,const WCHAR *,size_t,int,int);
static int qAccept(void *ptr,const WCHAR *path)
{
    QQuery *j=ptr;
    if(j->id!=qVersion)return 0;
    if(!path || !*path)return 1;
    return lx_q_offer(j->id,path,wcslen(path)+1,j->term,j->termLen+1,j->source,j->abbreviate);
}
extern int lx_q_sort_compare(const void *,const void *);
void lx_quick_sort(int start){qsort(qItems+start,qCount-start,sizeof *qItems,lx_q_sort_compare);}
QHit *lx_quick_identity(int row){return qItems[row];}
void lx_quick_plan_peek(void){qPlanPeek();}
void lx_q_caption(WCHAR *line,int pending,int failed)
{
    if(!*qTerm)StringCchCopyW(line,200,UI(461));
    else StringCchPrintfW(line,200,UI(462),qCount,pending?UI(463):failed?UI(464):L"");
}
extern void lx_q_publish(HWND,HWND,QHit ***,int *,int,int);
static void qUpdate(void){lx_q_publish(qp,ql,&qItems,&qCount,qManual,dpi);}
_Static_assert(sizeof(WIN32_FIND_DATAW)==592 &&
    offsetof(WIN32_FIND_DATAW,dwFileAttributes)==0 &&
    offsetof(WIN32_FIND_DATAW,cFileName)==44,"Blood directory ABI");
extern void lx_quick_tree(QTask *,DWORD,const WCHAR *,size_t,const WCHAR *,size_t);
int lx_quick_active(QTask *j){return j->query.id==qVersion;}
int lx_quick_accept(QTask *j,const WCHAR *path){return qAccept(&j->query,path);}
void lx_q_index(QTask *j){indexFolders(j->query.term,&j->query,qAccept);}
extern void lx_q_execute(QTask *,LONG,int,const WCHAR *,size_t,const WCHAR *,size_t);
static DWORD WINAPI qWorker(void *data)
{
    QTask *j=data;
    lx_q_execute(j,j->query.id,j->query.source,j->base,wcslen(j->base)+1,j->home,wcslen(j->home)+1);
    return 0;
}
static void qInitQuery(QQuery *query,int source)
{
    query->id=qVersion;
    query->source=source;
    cp(query->term,qTerm);
    query->termLen=wcslen(query->term);
    query->abbreviate=lx_quick_abbreviate(query->term,query->termLen,source);
}
void lx_q_setup(QTask *job,int source)
{
    qInitQuery(&job->query,source);
    cp(job->base,cwd);
    cp(job->home,places[0]);
}
extern void lx_q_launch(HWND,int,size_t,LPTHREAD_START_ROUTINE);
static void qRun(int source){lx_q_launch(qp,source,sizeof(QTask),qWorker);}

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
_Static_assert(offsetof(QPeek,full)==4,"Quick Path preview ABI");
extern void lx_q_peek_send(HWND,QPeek *,LONG,WCHAR *,size_t,int *,size_t,WCHAR *,size_t);
static DWORD WINAPI qRead(void *data)
{
    QPeek *q=data;
    lx_q_peek_send(win,q,q->seq,q->full,N,q->counts,4,q->labels,5200);
    return 0;
}
static void qPlanPeek(void)
{
    InterlockedIncrement(&qSerial);
    free(qContent);
    qContent=NULL;
    lx_q_timer(qp,4,qCount);
    lx_q_refresh(qp,1,dpi);
}
extern void lx_q_peek_start(HWND,int,LONG,size_t,LPTHREAD_START_ROUTINE);
static void qPeekNow(void){lx_q_peek_start(ql,qCount,qSerial,sizeof(QPeek),qRead);}
extern LRESULT lx_q_receive(HWND,QPeek *,LONG,QPeek **,int);
static LRESULT qReceive(QPeek *data){return lx_q_receive(qp,data,data->seq,&qContent,dpi);}
extern void lx_q_choose_row(HWND,int,int,int *);
static void qChoose(int i){lx_q_choose_row(ql,qCount,i,&qManual);}
extern void lx_q_destroy(HWND,HWND,QPeek *);
static void qClose(void)
{
    if(!qp)return;
    HWND h=qp;
    qp=ql=qe=NULL;
    InterlockedIncrement(&qSerial);
    QPeek *content=qContent;
    qContent=NULL;
    qClear();
    lx_q_destroy(h,list,content);
}
extern int lx_q_open_row(HWND,int,WCHAR *,int);
static void qGo(int tab)
{
    int cmd=lx_q_open_row(ql,qCount,crumbTarget,tab);
    if(cmd){qClose();post(cmd);}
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
