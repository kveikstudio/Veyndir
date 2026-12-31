// UI-owned, bounded session cache. Directory timestamps alone miss nested writes.
// Store the last complete figure separately from Row so an estimate never
// participates in filters, selection sums, sort keys or the storage chart.
typedef struct { WCHAR *name; U bytes,epoch; } SizeEntry;
typedef struct {
    WCHAR *path;
    HANDLE watch;
    U born,used,changed;
    SizeEntry slot[128];
} SizeGroup;
static SizeGroup groups[6], *currentGroup;
static void forgetSizes(SizeGroup *g)
{
    if(g->watch) FindCloseChangeNotification(g->watch);
    free(g->path);
    for(int i=0;i<128;i++) free(g->slot[i].name);
    ZeroMemory(g,sizeof *g);
}
static SizeEntry *sizeSlot(SizeGroup *g,const WCHAR *s)
{
    unsigned h=0;
    while (*s) h=h*31+*s++;
    return &g->slot[h%128];
}
static int sizeEstimate(const Row *r,U *value)
{
    if(!currentGroup || r->state!=1) return 0;
    SizeEntry *e=sizeSlot(currentGroup,r->name);
    if(!e->name || wcscmp(e->name,r->name) || GetTickCount64()>=e->epoch+600000) return 0;
    *value=e->bytes;
    return 1;
}
// Advance even for two invalidations within a single system clock tick.
// Interrupted refreshes must never promote untouched old slots to exact.
static void expireSizes(SizeGroup *g,U now)
{
    g->born=max(now,g->born+1);
    g->changed=0;
}
static void reuseSizes(int force)
{
    currentGroup=NULL;
    if(!pending) return;
    U now=GetTickCount64();
    SizeGroup *old=groups;
    for(int i=0;i<6;i++) {
        SizeGroup *g=&groups[i];
        if(g->path && now>=g->used+600000) forgetSizes(g);
        if(g->used<old->used) old=g;
        if(!g->path || wcscmp(g->path,cwd)) continue;
        DWORD status=WaitForSingleObject(g->watch,0);
        if(status!=WAIT_TIMEOUT && (status!=WAIT_OBJECT_0 || !FindNextChangeNotification(g->watch))) {
            forgetSizes(g);
            old=g;
            break;
        }
        if(force || status!=WAIT_TIMEOUT || g->changed || now>=g->born+120000)
            expireSizes(g,now);
        currentGroup=g;
        g->used=now;
        for(int k=0;k<count;k++) {
            Row *r=rows[k];
            if(r->state!=1) continue;
            SizeEntry *e=sizeSlot(g,r->name);
            if(e->epoch==g->born && e->name && !wcscmp(e->name,r->name)) {
                r->bytes=e->bytes;
                r->state=0;
                pending--;
            }
        }
        return;
    }
    HANDLE watch=FindFirstChangeNotificationW(cwd,TRUE,FILE_NOTIFY_CHANGE_FILE_NAME|
        FILE_NOTIFY_CHANGE_DIR_NAME|FILE_NOTIFY_CHANGE_SIZE|FILE_NOTIFY_CHANGE_LAST_WRITE|FILE_NOTIFY_CHANGE_ATTRIBUTES);
    if(watch==INVALID_HANDLE_VALUE) return;
    forgetSizes(old);
    old->watch=watch;
    old->path=_wcsdup(cwd);
    if(!old->path) { forgetSizes(old); return; }
    old->used=old->born=now;
    currentGroup=old;
}
static void rememberSize(Row *r)
{
    if(!currentGroup || r->state) return;
    SizeEntry *e=sizeSlot(currentGroup,r->name);
    if(!e->name || wcscmp(e->name,r->name)) {
        free(e->name);
        e->name=_wcsdup(r->name);
    }
    e->bytes=r->bytes;
    e->epoch=currentGroup->born;
}

// Each worker owns a single request. Cancel queued work on navigation.
static CONDITION_VARIABLE workReady=CONDITION_VARIABLE_INIT;
static Job *queue[2];
static int waiting,workers,active;
static DWORD WINAPI worker(void *arg)
{
    exposeCloudMetadata();
    SetThreadPriority(GetCurrentThread(),THREAD_MODE_BACKGROUND_BEGIN);
    for(;;) {
        AcquireSRWLockExclusive(&lock);
        while(!waiting)
            if(!SleepConditionVariableSRW(&workReady,&lock,5000,0) && !waiting) {
                workers--;
                ReleaseSRWLockExclusive(&lock);
                return 0;
            }
        Job *j=queue[0];
        queue[0]=queue[1];
        waiting--;
        ReleaseSRWLockExclusive(&lock);
        if(j->generation==generation) j->total=lx_measure(j);
        if(j->generation!=generation || !PostMessageW(win,DONE,0,(LPARAM)j)) discard(j);
    }
}
static LONG resetJobs(void)
{
    currentGroup=NULL;
    LONG gen=InterlockedIncrement(&generation);
    AcquireSRWLockExclusive(&lock);
    while(waiting) discard(queue[--waiting]);
    active=0;
    ReleaseSRWLockExclusive(&lock);
    return gen;
}
static int submitJob(Job *j)
{
    AcquireSRWLockExclusive(&lock);
    if(workers<active+1 && workers<2) {
        HANDLE t=CreateThread(NULL,0,worker,NULL,0,NULL);
        if(t) { CloseHandle(t); workers++; }
    }
    int ok=workers && waiting<2;
    if(ok) {
        queue[waiting++]=j;
        active++;
        WakeConditionVariable(&workReady);
    }
    ReleaseSRWLockExclusive(&lock);
    return ok;
}
static Row *nextSize(void)
{
    int first=ListView_GetTopIndex(list);
    int page=ListView_GetCountPerPage(list)+1;
    if(gallery) {
        RECT area;
        POINT origin={0};
        GetClientRect(list,&area);
        ListView_GetOrigin(list,&origin);
        DWORD spacing=ListView_GetItemSpacing(list,FALSE);
        int cols=max(1,area.right/max(1,LOWORD(spacing)));
        int height=max(1,HIWORD(spacing));
        first=max(0,origin.y/height)*cols;
        page=(area.bottom/height+2)*cols;
    }
    int end=min(visible,first+page);
    for(int i=first;i<end;i++)
        if(view[i]->state==1 && view[i]->rowId>=0) return view[i];
    while(nextRow<count) {
        Row *r=rows[nextRow++];
        if(r->state==1 && r->rowId>=0) return r;
    }
    return NULL;
}
static void schedule(void)
{
    while(active<2 && pending>active) {
        Row *r=nextSize();
        if(!r) break;
        Job *j=calloc(1,sizeof *j);
        if(j && SUCCEEDED(join(j->path,cwd,r->name))) {
            j->generation=generation;
            j->id=r->rowId;
            if(submitJob(j)) { r->rowId=-1; continue; }
        }
        free(j);
        r->state=3;
        dirty=1;
        pending--;
    }
}

// Called from the existing 250 ms UI timer when idle. Coalesce bursts of
// subtree changes, then reuse the existing background queue and visible-row
// priority. No polling of individual folders or additional watcher threads.
static void refreshChangedSizes(void)
{
    SizeGroup *g=currentGroup;
    if(!g || pending || active || !(flags&2)) return;
    DWORD status=WaitForSingleObject(g->watch,0);
    if(status==WAIT_OBJECT_0 && FindNextChangeNotification(g->watch)) {
        g->changed=GetTickCount64();
        return;
    }
    if(status!=WAIT_TIMEOUT) {
        currentGroup=NULL;
        forgetSizes(g);
        return;
    }
    if(!g->changed) return;
    U now=GetTickCount64();
    if(now<g->changed+750 || now<g->born+2000) return;
    expireSizes(g,now);
    g->used=now;
    largest=0;
    nextRow=0;
    for(int i=0;i<count;i++) {
        Row *r=rows[i];
        if(!(r->attr&DIR) || r->state==3) continue;
        r->rowId=i;
        r->state=1;
        r->bytes=0;
        pending++;
    }
    dirty=1;
    schedule();
}
