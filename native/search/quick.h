#pragma once
#include "index.h"
extern void lx_q_open(HWND,const WCHAR *,WNDPROC);
extern int lx_q_event(MSG *);
extern LRESULT CALLBACK lx_q_proc(HWND,UINT,WPARAM,LPARAM);
extern int lx_quick_remember(WCHAR *,size_t,int,const WCHAR *,size_t);
extern void lx_quick_update(HWND,HWND,int,int,int,int);
typedef struct QHit { struct QHit *next,*added; int rank; WCHAR path[1]; } QHit;
typedef struct { LONG id; int source,abbreviate; size_t termLen; WCHAR term[512]; } QQuery;
typedef struct { QQuery query; WCHAR base[N],home[MAX_PATH]; } QTask;
typedef struct {
    SRWLOCK lock;
    QHit *head;
    size_t bytes;
    int approx,total,pending,failed;
    QHit *slots[8192];
} QInbox;
typedef struct {
    LONG seq;
    WCHAR full[N];
    union { int counts[4]; struct { int folders,files,more,denied; }; };
    union { WCHAR labels[5200]; struct { WCHAR dirs[10][260],names[10][260]; }; };
} QPeek;
_Static_assert(offsetof(QInbox,head)==8 && offsetof(QInbox,slots)==40 &&
    offsetof(QHit,path)==20 && sizeof(QHit)==24,"Quick Path result ABI");
_Static_assert(offsetof(QTask,base)==1048 && offsetof(QTask,home)==66584 && sizeof(QTask)==67104 &&
    offsetof(QQuery,termLen)==16 && offsetof(QQuery,term)==24,"Quick Path worker ABI");
_Static_assert(offsetof(QPeek,full)==4 && offsetof(QPeek,counts)==65540 &&
    offsetof(QPeek,labels)==65556,"Quick Path preview ABI");
_Static_assert(offsetof(DRAWITEMSTRUCT,itemID)==8 && offsetof(DRAWITEMSTRUCT,itemState)==16 &&
    offsetof(DRAWITEMSTRUCT,hDC)==32 && offsetof(DRAWITEMSTRUCT,rcItem)==40,"Quick Path drawing ABI");
_Static_assert(sizeof(WIN32_FIND_DATAW)==592 && offsetof(WIN32_FIND_DATAW,dwFileAttributes)==0 &&
    offsetof(WIN32_FIND_DATAW,cFileName)==44,"Blood directory ABI");

// Shared state and addresses passed to Windows callbacks.
static HWND qp,qe,ql;
static LONG volatile qVersion,qSerial;
static QInbox qInbox;
#define qTotal qInbox.total
#define qNew qInbox.head
static QHit **qItems;
static int qCount,qManual;
static WCHAR qTerm[512],qRecent[24][MAX_PATH];
static int qRecentCount;
static QPeek *qContent;
QInbox *lx_q_inbox(void){return &qInbox;}
LONG lx_q_version(void){return qVersion;}
static void qRemember(const WCHAR *path){
    qRecentCount=lx_quick_remember(qRecent[0],sizeof qRecent/sizeof(WCHAR),qRecentCount,path,wcslen(path)+1);
}
extern void lx_q_discard(QHit **);
void lx_q_clear(void){
    InterlockedIncrement(&qVersion);
    lx_q_discard(qItems);
    qItems=NULL;
    qCount=qManual=0;
}
#define qClear lx_q_clear
extern int lx_q_offer(LONG,const WCHAR *,size_t,const WCHAR *,size_t,int,int);
int lx_quick_accept(void *ptr,const WCHAR *path){
    QQuery *j=ptr;
    if(j->id!=qVersion)return 0;
    if(!path || !*path)return 1;
    return lx_q_offer(j->id,path,wcslen(path)+1,j->term,j->termLen+1,j->source,j->abbreviate);
}
extern int lx_q_sort_compare(const void *,const void *);
void lx_quick_sort(int start){qsort(qItems+start,qCount-start,sizeof *qItems,lx_q_sort_compare);}
QHit *lx_quick_identity(int row){return qItems[row];}
void lx_q_caption(WCHAR *line,int pending,int failed){
    if(!*qTerm)StringCchCopyW(line,200,UI(461));
    else StringCchPrintfW(line,200,UI(462),qCount,pending?UI(463):failed?UI(464):L"");
}
extern void lx_q_publish(HWND,HWND,QHit ***,int *,int,int);
void lx_q_update(void){lx_q_publish(qp,ql,&qItems,&qCount,qManual,dpi);}
extern void lx_quick_tree(QTask *,DWORD,const WCHAR *,size_t,const WCHAR *,size_t);
int lx_quick_active(QTask *j){return j->query.id==qVersion;}
void lx_q_index(QTask *j){indexFolders(j->query.term,&j->query,lx_quick_accept);}
extern void lx_q_execute(QTask *,LONG,int,const WCHAR *,size_t,const WCHAR *,size_t);
static DWORD WINAPI qWorker(void *data){
    QTask *j=data;
    lx_q_execute(j,j->query.id,j->query.source,j->base,wcslen(j->base)+1,j->home,wcslen(j->home)+1);
    return 0;
}
extern void lx_q_launch(HWND,int,size_t,LPTHREAD_START_ROUTINE,const WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t);
void lx_q_run(int source){
    lx_q_launch(qp,source,sizeof(QTask),qWorker,qTerm,wcslen(qTerm)+1,cwd,wcslen(cwd)+1,places[0],wcslen(places[0])+1);
}
extern void lx_q_seed_view(HWND,HWND,WCHAR *,size_t,const WCHAR *,size_t,const WCHAR *,size_t,int,Row **,int,const WCHAR *,size_t,int);
void lx_q_query(void){
    lx_q_seed_view(qp,qe,qTerm,ARRAYSIZE(qTerm),qRecent[0],qRecentCount*MAX_PATH,places[0],placeCount*MAX_PATH,
                   basePlaces,rows,count,cwd,wcslen(cwd),searchMode);
}
int lx_peek_current(LONG seq){return seq==qSerial;}
extern void lx_quick_peek(LONG,WCHAR *,size_t,int *,size_t,WCHAR *,size_t);
extern void lx_q_peek_send(HWND,QPeek *,LONG,WCHAR *,size_t,int *,size_t,WCHAR *,size_t);
static DWORD WINAPI qRead(void *data){
    QPeek *q=data;
    lx_q_peek_send(win,q,q->seq,q->full,N,q->counts,4,q->labels,5200);
    return 0;
}
QPeek *lx_q_detach(void){
    InterlockedIncrement(&qSerial);
    QPeek *old=qContent;
    qContent=NULL;
    return old;
}
extern void lx_q_reset_preview(HWND,QPeek *,int,int);
void lx_quick_plan_peek(void){lx_q_reset_preview(qp,lx_q_detach(),qCount,dpi);}
extern void lx_q_peek_start(HWND,int,LONG,size_t,LPTHREAD_START_ROUTINE);
void lx_q_peek(void){lx_q_peek_start(ql,qCount,qSerial,sizeof(QPeek),qRead);}
extern LRESULT lx_q_receive(HWND,QPeek *,LONG,QPeek **,int);
static LRESULT qReceive(QPeek *data){return lx_q_receive(qp,data,data->seq,&qContent,dpi);}
extern void lx_q_choose_row(HWND,int,int,int *);
void lx_q_choose(int i){lx_q_choose_row(ql,qCount,i,&qManual);}
#define qChoose lx_q_choose
extern void lx_q_close_view(HWND);
static void qClose(void){lx_q_close_view(list);}
extern int lx_q_open_row(HWND,int,WCHAR *,int);
void lx_q_go(int tab){
    int cmd=lx_q_open_row(ql,qCount,crumbTarget,tab);
    if(cmd){qClose();post(cmd);}
}
HWND lx_q_window(void){return qp;}
HWND lx_q_edit(void){return qe;}
HWND lx_q_list(void){return ql;}
int lx_q_count(void){return qCount;}
void lx_q_targets(HWND window,HWND edit,HWND table){qp=window;qe=edit;ql=table;}
void lx_q_close(void){qClose();}
HFONT lx_q_mini(void){return mini;}
COLORREF lx_q_edge(void){return edge;}
COLORREF lx_q_highlight(void){return highlight;}
QPeek *lx_q_content(void){return qContent;}
void lx_q_summary(WCHAR *summary,int folders,int files,int more){
    StringCchPrintfW(summary,160,UI(471),folders,files,more?UI(472):L"");
}
static void qOpen(void){lx_q_open(win,L"VeyndirQuickPath",lx_q_proc);}
static int qKey(MSG *m){return lx_q_event(m);}
