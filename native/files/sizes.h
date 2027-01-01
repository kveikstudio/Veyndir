// Static storage stays on the UI thread. Blood owns the names and watches.
typedef struct { WCHAR *path; HANDLE watch; U born,used,changed; } SizeGroup;
typedef struct { WCHAR *name; U bytes,epoch; } SizeEntry;
static SizeGroup groups[6];
static SizeEntry sizeEntries[768];
static int currentGroup;
#define SIZE_CACHE groups,ARRAYSIZE(groups),sizeEntries,ARRAYSIZE(sizeEntries)
#ifdef VEYNDIR_CONFLICT_TEST
#define SIZE_SLOTS (sizeEntries+128*(currentGroup-1)),128,groups[currentGroup-1].born
extern int lx_size_visit(SizeGroup *,size_t,SizeEntry *,size_t,const WCHAR *,size_t,int);
extern int lx_size_idle(SizeGroup *,size_t,SizeEntry *,size_t,int);
extern int lx_size_lookup(const SizeEntry *,size_t,U,const WCHAR *,size_t,int,U *);
extern int lx_size_restore(const SizeEntry *,size_t,U,Row **,size_t);
extern void lx_size_store(SizeEntry *,size_t,U,const WCHAR *,size_t,U);
#endif
_Static_assert(offsetof(Row,attr)==16 && offsetof(Row,cloud)==20 && offsetof(Row,name)==28,"Blood row ABI");
extern int lx_sizes_estimate(const SizeGroup *,size_t,const SizeEntry *,size_t,int,int,const WCHAR *,size_t,U *);
extern int lx_sizes_visit(SizeGroup *,size_t,SizeEntry *,size_t,const WCHAR *,size_t,int,Row **,size_t,int *);
extern void lx_sizes_save(const SizeGroup *,size_t,SizeEntry *,size_t,int,int,const WCHAR *,size_t,U);
extern int lx_sizes_poll(SizeGroup *,size_t,SizeEntry *,size_t,int *,Row **,size_t,int *,int,int,U *,int *,int *);
static int sizeEstimate(const Row *r,U *value)
{
    return lx_sizes_estimate(SIZE_CACHE,currentGroup,r->state,r->name,wcslen(r->name)+1,value);
}
static void reuseSizes(int force)
{
    currentGroup=lx_sizes_visit(SIZE_CACHE,cwd,wcslen(cwd)+1,force,rows,count,&pending);
}
static void rememberSize(Row *r)
{
    lx_sizes_save(SIZE_CACHE,currentGroup,r->state,r->name,wcslen(r->name)+1,r->bytes);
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
extern void lx_job_reset(WorkerPool *,int *,int *);
extern int lx_job_submit(WorkerPool *,LPTHREAD_START_ROUTINE,Job *,int *);
void lx_job_metadata(void){exposeCloudMetadata();}
void lx_job_discard(Job *j){discard(j);}
_Static_assert(sizeof(Job)==66632 && offsetof(Job,generation)==0 && offsetof(Job,id)==4 &&
    offsetof(Job,total)==16,"Blood job ABI");
LONG lx_size_generation(void){return generation;}
HWND lx_size_owner(void){return win;}
U lx_size_measure(Job *j){return measureJob(j);}
static LONG resetJobs(void)
{
    LONG gen=InterlockedIncrement(&generation);
    lx_job_reset(&pool,&currentGroup,&active);
    return gen;
}
static int submitJob(Job *j)
{
    return lx_job_submit(&pool,lx_job_worker,j,&active);
}
extern void lx_size_schedule(Row **,size_t,Row **,size_t,int *,int,int,HWND,int);
extern int lx_size_refresh(Row **,size_t);

int lx_size_prepare(Job *j,Row *r){return SUCCEEDED(join(j->path,cwd,r->name));}
int lx_size_enqueue(Job *j){return submitJob(j);}
void lx_size_failed(void){dirty=1;pending--;}
static void schedule(void)
{
    if(pending) lx_size_schedule(rows,count,view,visible,&nextRow,active,pending,list,gallery);
}
static void refreshChangedSizes(void)
{
    if(lx_sizes_poll(SIZE_CACHE,&currentGroup,rows,count,&pending,active,flags,&largest,&nextRow,&dirty))schedule();
}
