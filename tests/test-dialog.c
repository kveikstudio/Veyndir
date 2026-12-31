#define COBJMACROS
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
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
static int selected(void){return list?ListView_GetNextItem(list,-1,LVNI_SELECTED):-1;}
static HRESULT join(WCHAR *out, WCHAR *a,WCHAR *b){return StringCchPrintfW(out,N,L"%s\\%s",a,b);}
static void issue(const WCHAR *s){wprintf(L"issue %ls\n",s);}
// Test processes cannot reliably claim desktop focus. Scope the helper's
// foreground check to the test dialog without changing real desktop focus.
static HWND fixture;
#define GetForegroundWindow() fixture
#include "../native/windows/integration.h"
#undef GetForegroundWindow
static BOOL CALLBACK dump(HWND h,LPARAM p){
    WCHAR c[120];GetClassNameW(h,c,120);
    if(IsWindowVisible(h))wprintf(L"%ls id=%x parent=%x\n",c,GetDlgCtrlID(h),GetDlgCtrlID(GetParent(h)));
    return TRUE;
}
static DWORD testPid;
static int ok,step,tries,scenario,badges,checkedMultiple;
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
        if(!wcscmp(title,UI(66))){
            PostMessageW(h,WM_COMMAND,IDYES,(LPARAM)GetDlgItem(h,IDYES));
            step=3;
        }
    }
    return TRUE;
}
static BOOL CALLBACK confirmOwn(HWND h,LPARAM p){
    WCHAR title[180];
    if(vClass(h,L"#32770") && GetWindowTextW(h,title,180) && !wcscmp(title,UI(66)) &&
       GetDlgItem(h,IDYES) && GetWindow(h,GW_OWNER)==win)
        PostMessageW(h,WM_COMMAND,IDYES,(LPARAM)GetDlgItem(h,IDYES));
    return TRUE;
}
static void CALLBACK yesTimer(HWND h,UINT m,UINT_PTR id,DWORD now){
    EnumThreadWindows(GetCurrentThreadId(),confirmOwn,0);
}
static void transferPair(HWND dialog,HWND edit) {
    // All handles and both sample files belong to this isolated test.
    struct Test a={0,L"a one.txt"}, b={0,L"b two.txt"};
    visible=2;view[0]=&a;view[1]=&b;
    GetFullPathNameW(L"Beispiele",N,cwd,NULL);
    win=CreateWindowW(L"STATIC",L"Test",WS_POPUP,0,0,1,1,NULL,NULL,NULL,NULL);
    list=CreateWindowW(WC_LISTVIEWW,L"",WS_CHILD|LVS_REPORT|LVS_OWNERDATA,0,0,200,100,win,NULL,NULL,NULL);
    ListView_SetItemCount(list,2);
    ListView_SetItemState(list,-1,LVIS_SELECTED,LVIS_SELECTED);
    vDialog=dialog;vInput=edit;vPid=testPid;
    if(!win || !list || ListView_GetSelectedCount(list)!=2) ExitProcess(30);
    UINT_PTR timer=SetTimer(NULL,0,100,yesTimer);
    vTransfer();
    KillTimer(NULL,timer);
    DestroyWindow(win);win=list=NULL;
    WCHAR expected[N],actual[N]={0};
    fmt(expected,L"\"%sa one.txt\" \"%sb two.txt\"",sample,sample);
    GetWindowTextW(edit,actual,N);
    if(!wcscmp(expected,actual)){
        // Submit only our own read-only Open test to verify real shell parsing.
        checkedMultiple=1;
        PostMessageW(dialog,WM_COMMAND,IDOK,(LPARAM)GetDlgItem(dialog,IDOK));
    }else PostMessageW(dialog,WM_CLOSE,0,0);
}
static BOOL CALLBACK inspect(HWND h,LPARAM p){
    DWORD pid;
    GetWindowThreadProcessId(h,&pid);
    if(pid!=testPid || !vClass(h,L"#32770") || !IsWindowVisible(h))return TRUE;
    HWND edit=vFileEdit(h);
    if(!edit){EnumChildWindows(h,dump,0);}
    else {
        if(!step){
            if(scenario==0) {
                fixture=h;
                HWND oldForeground=GetForegroundWindow();
                vOptions=2;
                vAgent=CreateWindowW(L"STATIC",L"",WS_POPUP,0,0,1,1,NULL,NULL,NULL,NULL);
                if(!vAgent)ExitProcess(32);
                vWatchDialog(h);vCheckDialog();
                if(vBadge && IsWindowVisible(vBadge) && GetForegroundWindow()==oldForeground)badges++;
                vDialogWatch(0);DestroyWindow(vAgent);vAgent=NULL;vOptions=0;fixture=NULL;
            }
            if(scenario==3){step=4;transferPair(h,edit);return FALSE;}
            WCHAR cmd[240];
            fmt(cmd,L"Veyndir.exe --pick %llu %llu %lu",(U)(UINT_PTR)h,(U)(UINT_PTR)edit,pid);
            STARTUPINFOW si={.cb=sizeof si};
            if(!CreateProcessW(L".\\Veyndir.exe",cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))ExitProcess(19);
            step=1;
            return FALSE;
        }
        if(step==4){PostMessageW(h,WM_CLOSE,0,0);return FALSE;}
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
    if(step==4 && !checkedMultiple)return;
    EnumThreadWindows(GetCurrentThreadId(),inspect,0);
}
int main(void){
    languageInit();
    InitCommonControls();
    GetFullPathNameW(L"Beispiele",N,sample,NULL);
    if(GetFileAttributesW(L"Beispiele\\a one.txt")==INVALID_FILE_ATTRIBUTES ||
       GetFileAttributesW(L"Beispiele\\b two.txt")==INVALID_FILE_ATTRIBUTES){
        puts("Run in a test folder with Beispiele/a one.txt and Beispiele/b two.txt");return 12;
    }
    SetEnvironmentVariableW(L"USERPROFILE",sample);
    StringCchCatW(sample,N,L"\\");
    testPid=GetCurrentProcessId();
    CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    for(int i=0;i<4;i++){
        scenario=i;
        IFileDialog *d=NULL;
        if(FAILED(CoCreateInstance(i==1?&CLSID_FileSaveDialog:&CLSID_FileOpenDialog,NULL,CLSCTX_INPROC_SERVER,i==3?&IID_IFileOpenDialog:&IID_IFileDialog,(void**)&d)))return 2;
        IFileDialog_SetTitle(d,i==1?L"Veyndir Test Save":L"Veyndir Test Open");
        FILEOPENDIALOGOPTIONS opts;
        IFileDialog_GetOptions(d,&opts);
        IFileDialog_SetOptions(d,opts|FOS_DONTADDTORECENT|FOS_NOCHANGEDIR|(i==2?FOS_PICKFOLDERS:i==3?FOS_ALLOWMULTISELECT:0));
        UINT_PTR t=SetTimer(NULL,0,500,timer);
        HRESULT result=IFileDialog_Show(d,NULL);
        if(i==3 && checkedMultiple && SUCCEEDED(result)){
            IShellItemArray *items=NULL;
            if(SUCCEEDED(IFileOpenDialog_GetResults((IFileOpenDialog*)d,&items))){
                DWORD n=0;IShellItemArray_GetCount(items,&n);
                if(n==2)ok++;
                IShellItemArray_Release(items);
            }
        }
        KillTimer(NULL,t);
        IFileDialog_Release(d);
    }
    wprintf(L"verified=%d/4 simulated foreground, real non-activating buttons shown=%d\n",ok,badges);
    CoUninitialize();return ok==4?0:1;
}
