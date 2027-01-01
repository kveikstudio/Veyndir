// Static storage stays on the UI thread. Blood owns the names and watches.
typedef struct { WCHAR *path; HANDLE watch; U born,used,changed; } SizeGroup;
typedef struct { WCHAR *name; U bytes,epoch; } SizeEntry;
static SizeGroup groups[6];
static SizeEntry sizeEntries[768];
static int currentGroup;
#define SIZE_CACHE groups,ARRAYSIZE(groups),sizeEntries,ARRAYSIZE(sizeEntries)
#define SIZE_SLOTS (sizeEntries+128*(currentGroup-1)),128,groups[currentGroup-1].born
extern int lx_size_visit(SizeGroup *,size_t,SizeEntry *,size_t,const WCHAR *,size_t,int);
extern int lx_size_idle(SizeGroup *,size_t,SizeEntry *,size_t,int);
extern int lx_size_lookup(const SizeEntry *,size_t,U,const WCHAR *,size_t,int,U *);
extern int lx_size_restore(const SizeEntry *,size_t,U,Row **,size_t);
extern void lx_size_store(SizeEntry *,size_t,U,const WCHAR *,size_t,U);
_Static_assert(offsetof(Row,attr)==16 && offsetof(Row,cloud)==20 && offsetof(Row,name)==28,"Blood row ABI");
static int sizeEstimate(const Row *r,U *value)
{
    return currentGroup && r->state==1 &&
        lx_size_lookup(SIZE_SLOTS,r->name,wcslen(r->name)+1,0,value);
}
static void reuseSizes(int force)
{
    currentGroup=pending?lx_size_visit(SIZE_CACHE,cwd,wcslen(cwd)+1,force):0;
    if(currentGroup) pending-=lx_size_restore(SIZE_SLOTS,rows,count);
}
static void rememberSize(Row *r)
{
    if(currentGroup && !r->state)
        lx_size_store(SIZE_SLOTS,r->name,wcslen(r->name)+1,r->bytes);
}
typedef struct {
    SRWLOCK lock;
    CONDITION_VARIABLE ready;
    Job *first,*second;
    int workers,waiting;
} WorkerPool;
_Static_assert(offsetof(WorkerPool,ready)==8 && offsetof(WorkerPool,first)==16 &&
               offsetof(WorkerPool,workers)==32 && sizeof(WorkerPool)==40,"Blood worker pool ABI");
static WorkerPool pool;
static int active;
extern DWORD WINAPI lx_job_worker(void *);
extern void lx_job_reset(WorkerPool *);
extern int lx_job_submit(WorkerPool *,LPTHREAD_START_ROUTINE,Job *,int);
void lx_job_metadata(void){exposeCloudMetadata();}
void lx_job_discard(Job *j){discard(j);}
int lx_job_run(Job *j)
{
    if(j->generation!=generation) return 0;
    j->total=measureJob(j);
    return j->generation==generation && PostMessageW(win,DONE,0,(LPARAM)j);
}
static LONG resetJobs(void)
{
    currentGroup=0;
    LONG gen=InterlockedIncrement(&generation);
    lx_job_reset(&pool);
    active=0;
    return gen;
}
static int submitJob(Job *j)
{
    int ok=lx_job_submit(&pool,lx_job_worker,j,active);
    active+=ok;
    return ok;
}
extern void lx_size_schedule(Row **,size_t,Row **,size_t,int *,int,int,HWND,int);
extern int lx_size_refresh(Row **,size_t);

int lx_size_submit(Row *r)
{
    Job *j=calloc(1,sizeof *j);
    if(j && SUCCEEDED(join(j->path,cwd,r->name))){
        j->generation=generation;
        j->id=r->rowId;
        if(submitJob(j)){r->rowId=-1;return 1;}
    }
    free(j);
    r->state=3;
    dirty=1;
    pending--;
    return 0;
}
static void schedule(void)
{
    if(pending) lx_size_schedule(rows,count,view,visible,&nextRow,active,pending,list,gallery);
}
// Called from the existing 250 ms UI timer when idle. Coalesce bursts of
// subtree changes, then reuse the existing background queue and visible-row
// priority. No polling of individual folders or additional watcher threads.
static void refreshChangedSizes(void)
{
    if(!currentGroup || pending || active || !(flags&2)) return;
    int action=lx_size_idle(SIZE_CACHE,currentGroup);
    if(action<0) currentGroup=0;
    if(action<=0) return;
    largest=0;
    nextRow=0;
    pending=lx_size_refresh(rows,count);
    dirty=1;
    schedule();
}
