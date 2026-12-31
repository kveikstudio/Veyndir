#pragma once
// One bounded, anonymous mapping per uncached PDF or video. Only the
// mapping handle crosses the process boundary. Heavy codec heaps disappear
// with the decoder even if a Windows component retains its DLLs indefinitely.
typedef struct {
    int movie, w, h;
    U seconds;
    WCHAR path[N];
    BYTE pixels[168*118*4];
} ThumbFrame;

static void thumbChild(void)
{
    const WCHAR *cmd = GetCommandLineW();
    if (wcsncmp(cmd,L"Veyndir.Thumbnail ",18)) return;
    HANDLE map = (HANDLE)(UINT_PTR)wcstoull(cmd+18,NULL,10);
    ThumbFrame *frame = MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(ThumbFrame));
    if (!frame) ExitProcess(1);
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX);
    SetHandleInformation(map,HANDLE_FLAG_INHERIT,0);
    WCHAR path[N];
    memcpy(path,frame->path,sizeof(path));
    path[N-1]=0;
    int w=0,h=0;
    U seconds=0;
    if (FAILED(CoInitializeEx(NULL,COINIT_MULTITHREADED))) ExitProcess(1);
    BYTE *data = frame->movie ? thumbVideo(path,168,118,&w,&h,&seconds) : thumbPdf(path,168,118,&w,&h);
    if (!data || w<1 || w>168 || h<1 || h>118) ExitProcess(1);
    memcpy(frame->pixels,data,w*h*4);
    frame->w=w;
    frame->h=h;
    frame->seconds=seconds;
    free(data);
    UnmapViewOfFile(frame);
    CloseHandle(map);
    CoUninitialize();
    ExitProcess(0);
}

static BYTE *thumbIsolated(const WCHAR *path,int movie,int *w,int *h,U *seconds)
{
    WCHAR exe[N],cmd[80];
    DWORD length=GetModuleFileNameW(NULL,exe,N);
    if (!length || length>=N) return NULL;
    SECURITY_ATTRIBUTES sa={sizeof(sa),NULL,TRUE};
    HANDLE map=CreateFileMappingW(INVALID_HANDLE_VALUE,&sa,PAGE_READWRITE,0,sizeof(ThumbFrame),NULL);
    if (!map) return NULL;
    ThumbFrame *frame=MapViewOfFile(map,FILE_MAP_WRITE,0,0,sizeof(ThumbFrame));
    BYTE *data=NULL;
    STARTUPINFOEXW si={0};
    si.StartupInfo.cb=sizeof(si);
    PROCESS_INFORMATION pi={0};
    SIZE_T size=0;
    InitializeProcThreadAttributeList(NULL,1,0,&size);
    si.lpAttributeList=malloc(size);
    if (!frame || !si.lpAttributeList || !InitializeProcThreadAttributeList(si.lpAttributeList,1,0,&size))
        goto done;
    frame->movie=movie;
    cp(frame->path,path);
    fmt(cmd,L"Veyndir.Thumbnail %llu",(U)(UINT_PTR)map);
    if (UpdateProcThreadAttribute(si.lpAttributeList,0,PROC_THREAD_ATTRIBUTE_HANDLE_LIST,&map,sizeof(map),NULL,NULL)
        && CreateProcessW(exe,cmd,NULL,NULL,TRUE,EXTENDED_STARTUPINFO_PRESENT|CREATE_NO_WINDOW|BELOW_NORMAL_PRIORITY_CLASS,
                          NULL,NULL,&si.StartupInfo,&pi))
    {
        CloseHandle(pi.hThread);
        DWORD status=1;
        if (WaitForSingleObject(pi.hProcess,5000)!=WAIT_OBJECT_0)
            TerminateProcess(pi.hProcess,1);
        else if (GetExitCodeProcess(pi.hProcess,&status) && !status && frame->w>0 && frame->w<=168 &&
                 frame->h>0 && frame->h<=118)
        {
            *w=frame->w;
            *h=frame->h;
            *seconds=frame->seconds;
            data=malloc(*w * *h * 4);
            if (data) memcpy(data,frame->pixels,*w * *h * 4);
        }
        CloseHandle(pi.hProcess);
    }
    DeleteProcThreadAttributeList(si.lpAttributeList);
done:
    free(si.lpAttributeList);
    if (frame) UnmapViewOfFile(frame);
    CloseHandle(map);
    return data;
}
