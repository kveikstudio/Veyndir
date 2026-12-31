#define COBJMACROS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <strsafe.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#define DIR FILE_ATTRIBUTE_DIRECTORY
#define N 32768
#define fmt(a, ...) StringCchPrintfW(a, ARRAYSIZE(a), __VA_ARGS__)
#define cp(a,b) StringCchCopyW(a,ARRAYSIZE(a),b)
typedef unsigned long long U;
static HWND win,list;
static struct Test {DWORD attr;WCHAR *name;} *view[2];
static int visible;
static WCHAR cwd[N];
static int selected(void){return -1;}
static HRESULT join(WCHAR *out, WCHAR *a,WCHAR *b){return StringCchPrintfW(out,N,L"%s\\%s",a,b);}
static void issue(const WCHAR *s){wprintf(L"issue %ls\n",s);}
#include "integration.h"
static BOOL CALLBACK dump(HWND h,LPARAM p){
    WCHAR c[120];GetClassNameW(h,c,120);
    if(IsWindowVisible(h))wprintf(L"%ls id=%x parent=%x\n",c,GetDlgCtrlID(h),GetDlgCtrlID(GetParent(h)));
    return TRUE;
}
static DWORD testPid;
static int ok,step,tries;
static PROCESS_INFORMATION pi;
static WCHAR sample[N];
static BOOL CALLBACK activate(HWND h,LPARAM p){
    DWORD pid;
    GetWindowThreadProcessId(h,&pid);
    if(pid!=pi.dwProcessId||!IsWindowVisible(h))return TRUE;
    if(step==1 && vClass(h,L"VeyndirFiles") && GetDlgItem(h,231)){
        PostMessageW(h,WM_COMMAND,231,(LPARAM)GetDlgItem(h,231));
        step=2;
    }else if(step==2 && vClass(h,L"#32770")){
        WCHAR title[150];GetWindowTextW(h,title,150);
        if(wcsstr(title,L"Pfad übergeben")){
            PostMessageW(h,WM_COMMAND,IDYES,(LPARAM)GetDlgItem(h,IDYES));
            step=3;
        }
    }
    return TRUE;
}
static BOOL CALLBACK inspect(HWND h,LPARAM p){
    DWORD pid;
    GetWindowThreadProcessId(h,&pid);
    if(pid!=testPid || !vClass(h,L"#32770") || !IsWindowVisible(h))return TRUE;
    HWND edit=vFileEdit(h);
    if(!edit){EnumChildWindows(h,dump,0);}
    else {
        if(!step){
            WCHAR cmd[240];
            fmt(cmd,L"Veyndir.exe --pick %llu %llu %lu",(U)(UINT_PTR)h,(U)(UINT_PTR)edit,pid);
            STARTUPINFOW si={.cb=sizeof si};
            if(!CreateProcessW(L".\\Veyndir.exe",cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))ExitProcess(19);
            step=1;
            return FALSE;
        }
        EnumThreadWindows(pi.dwThreadId,activate,0);
        if(++tries<14 && WaitForSingleObject(pi.hProcess,0)!=WAIT_OBJECT_0)return FALSE;
        if(WaitForSingleObject(pi.hProcess,0)!=WAIT_OBJECT_0)TerminateProcess(pi.hProcess,23);
        WCHAR s[N]={0};
        GetWindowTextW(edit,s,N);
        if(!wcscmp(s,sample) && step==3)ok++;
        wprintf(L"step=%d ok=%d\n",step,ok);
        CloseHandle(pi.hThread);CloseHandle(pi.hProcess);
        step=tries=0;
    }
    PostMessageW(h,WM_CLOSE,0,0);
    return FALSE;
}
static void CALLBACK timer(HWND hwnd,UINT m,UINT_PTR id,DWORD now){
    EnumThreadWindows(GetCurrentThreadId(),inspect,0);
}
int main(void){
    GetFullPathNameW(L"Beispiele",N,sample,NULL);
    SetEnvironmentVariableW(L"USERPROFILE",sample);
    StringCchCatW(sample,N,L"\\");
    testPid=GetCurrentProcessId();
    CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    for(int i=0;i<2;i++){
        IFileDialog *d=NULL;
        if(FAILED(CoCreateInstance(i?&CLSID_FileSaveDialog:&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,&IID_IFileDialog,(void**)&d)))return 2;
        IFileDialog_SetTitle(d,i?L"Veyndir Test Save":L"Veyndir Test Open");
        FILEOPENDIALOGOPTIONS opts;
        IFileDialog_GetOptions(d,&opts);
        IFileDialog_SetOptions(d,opts|FOS_DONTADDTORECENT);
        UINT_PTR t=SetTimer(NULL,0,500,timer);
        IFileDialog_Show(d,NULL);
        KillTimer(NULL,t);
        IFileDialog_Release(d);
    }
    CoUninitialize();return ok==2?0:1;
}
