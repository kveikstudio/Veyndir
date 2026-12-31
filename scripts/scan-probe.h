#include <psapi.h>
#include <stdio.h>
static void diagnostics(void) {
    static U peak,ws,done;
    static int phase;
    PROCESS_MEMORY_COUNTERS_EX pm = {.cb=sizeof pm};
    K32GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&pm,sizeof pm);
    if(pm.PrivateUsage>peak)peak=pm.PrivateUsage;
    if(pm.WorkingSetSize>ws)ws=pm.WorkingSetSize;
    if(loading || pending || count!=20)return;
    FILETIME born,end,k,u,t;
    GetSystemTimePreciseAsFileTime(&t);
    GetProcessTimes(GetCurrentProcess(),&born,&end,&k,&u);
#define ticks(q) (((U)q.dwHighDateTime<<32)+q.dwLowDateTime)
    U wall=(ticks(t)-ticks(born))/10000;
    if(!phase)done=wall;
    if(phase==1 && wall<done+5600)return;
    if(phase==2 && wall<done+7600)return;
    U sum=0;
    for(int i=0;i<count;i++)sum+=rows[i]->bytes;
    FILE *f=fopen("scan.csv","a");
    if(!f){PostQuitMessage(1);return;}
    fprintf(f,"%d,%d,%llu,%llu,%llu,%llu,%llu,%llu,%llu\n",!!(flags&2),phase,wall,(ticks(k)+ticks(u))/10000,peak,ws,pm.PrivateUsage,pm.WorkingSetSize,sum);
    fclose(f);
    if(++phase==3) PostQuitMessage(0);
}
