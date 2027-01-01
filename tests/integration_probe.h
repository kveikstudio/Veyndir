// Standalone C probes, production code lives in src/integration_native.blood.
static int vLaunch(const WCHAR *argument)
{
    WCHAR exe[2048];
    DWORD n=GetModuleFileNameW(NULL,exe,ARRAYSIZE(exe));
    if(!n || n>=ARRAYSIZE(exe)) return 0;
    WCHAR cmd[2400];
    if(FAILED(fmt(cmd,L"\"%s\" %s",exe,argument?argument:L"")))return 0;
    STARTUPINFOW si={.cb=sizeof si};
    PROCESS_INFORMATION pi;
    if(!CreateProcessW(exe,cmd,NULL,NULL,FALSE,0,NULL,NULL,&si,&pi))return 0;
    AllowSetForegroundWindow(pi.dwProcessId);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 1;
}
static int vClass(HWND h,const WCHAR *type)
{
    WCHAR s[80];
    return h && GetClassNameW(h,s,ARRAYSIZE(s)) && !lstrcmpiW(s,type);
}
static BOOL CALLBACK vFindEdit(HWND h,LPARAM p)
{
    if(!vClass(h,L"Edit") || !IsWindowVisible(h) || !IsWindowEnabled(h) ||
       (GetWindowLongW(h,GWL_STYLE)&(ES_PASSWORD|ES_READONLY|ES_MULTILINE))) return TRUE;
    HWND parent=GetParent(h);
    if(GetDlgCtrlID(h)==0x3e9 && vClass(parent,L"ComboBox") &&
       vClass(GetParent(parent),L"FloatNotifySink")){
        *(HWND*)p=h;
        return FALSE;
    }
    HWND a=h;
    for(int i=0;i<4 && a;i++,a=GetParent(a)){
        int id=GetDlgCtrlID(a);
        if((a==h && id==0x480) || (id==0x47c && (vClass(a,L"ComboBoxEx32")||vClass(a,L"ComboBox")))){
            *(HWND*)p=h;
            return FALSE;
        }
    }
    return TRUE;
}
static BOOL CALLBACK vDialogParts(HWND h,LPARAM p)
{
    unsigned *parts=(unsigned*)p;
    if(!IsWindowVisible(h))return TRUE;
    if(vClass(h,L"SHELLDLL_DefView")) *parts |= 1;
    if(vClass(h,L"Button") && GetDlgCtrlID(h)==IDOK) *parts |= 2;
    if(vClass(h,L"Button") && GetDlgCtrlID(h)==IDCANCEL) *parts |= 4;
    return *parts!=7;
}
static HWND vFileEdit(HWND dlg)
{
    if(!vClass(dlg,L"#32770") || !IsWindowVisible(dlg) || !IsWindowEnabled(dlg))return NULL;
    unsigned parts=0;
    EnumChildWindows(dlg,vDialogParts,(LPARAM)&parts);
    if(parts!=7)return NULL;
    HWND edit=NULL;
    EnumChildWindows(dlg,vFindEdit,(LPARAM)&edit);
    return edit;
}
static int vValid(void)
{
    DWORD pid=0,editPid=0;
    if(!vDialog || !vInput || !GetWindowThreadProcessId(vDialog,&pid) ||
       !GetWindowThreadProcessId(vInput,&editPid)) return 0;
    return pid==vPid && editPid==vPid && vFileEdit(vDialog)==vInput;
}
static void vChoose(void)
{
    HWND dlg=GetForegroundWindow(),edit=vFileEdit(dlg);
    if(!edit){
        MessageBoxW(NULL,UI(762),L"Veyndir",MB_ICONINFORMATION);
        return;
    }
    WCHAR args[160]; DWORD pid=0;
    GetWindowThreadProcessId(dlg,&pid);
    fmt(args,L"--pick %llu %llu %lu",(U)(UINT_PTR)dlg,(U)(UINT_PTR)edit,pid);
    if(!vLaunch(args)) MessageBoxW(NULL,UI(61),L"Veyndir",MB_ICONERROR);
}
#include "dialogbutton_probe.h"
static void vTransfer(void)
{
    if(!vValid()){issue(UI(62));return;}
    WCHAR path[N];
    int i=selected();
    if(i>=visible)return;
    UINT n=ListView_GetSelectedCount(list);
    if(n>1){
        // The common Open dialog accepts a sequence of quoted absolute names.
        // Applications decide whether they allow multiple files.
        if(GetDlgCtrlID(vInput)!=0x47c){issue(UI(63));return;}
        if(n>8){issue(UI(766));return;}
        path[0]=0;
        UINT used=0;
        for(;i>=0 && i<visible;i=ListView_GetNextItem(list,i,LVNI_SELECTED)){
            if(view[i]->attr&DIR){issue(UI(63));return;}
            WCHAR one[N];
            if(FAILED(join(one,cwd,view[i]->name)) || wcschr(one,'\"') ||
               FAILED(StringCchCatW(path,1025,used?L" \"":L"\"")) ||
               FAILED(StringCchCatW(path,1025,one)) || FAILED(StringCchCatW(path,1025,L"\""))){
                issue(UI(766));return;
            }
            used++;
        }
        if(used!=n){issue(UI(63));return;}
    }else{
        if(i>=0){
            if(GetDlgCtrlID(vInput)==0x480 && FindWindowExW(vDialog,NULL,L"DUIViewWndClassName",NULL)
               && !(view[i]->attr&DIR)){issue(UI(764));return;}
            if(FAILED(join(path,cwd,view[i]->name))) return;
        }else cp(path,cwd);
        if((i<0 || (view[i]->attr&DIR)) && path[wcslen(path)-1]!='\\' &&
           FAILED(StringCchCatW(path,N,L"\\"))) return;
    }
    WCHAR question[1600];
    fmt(question,n>1?UI(765):UI(763),path);
    if(MessageBoxW(win,question,UI(66),MB_ICONQUESTION|MB_YESNO|MB_DEFBUTTON2)!=IDYES) return;
    DWORD_PTR ok=0;
    if(!vValid() || !SendMessageTimeoutW(vInput,WM_SETTEXT,0,(LPARAM)path,SMTO_ABORTIFHUNG|SMTO_BLOCK,800,&ok) || !ok){
        issue(UI(67));return;
    }
    DWORD_PTR length=0;
    if(!vValid() || !SendMessageTimeoutW(vInput,WM_GETTEXTLENGTH,0,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,800,&length)
       || length!=wcslen(path)){issue(UI(67));return;}
    SetForegroundWindow(vDialog);
    PostMessageW(win,WM_CLOSE,0,0);
}
// Only the exact Win+E chord is consumed. The callback never logs or stores input.
static LRESULT CALLBACK vRemap(int code,WPARAM w,LPARAM l)
{
    if(code==HC_ACTION) {
        const KBDLLHOOKSTRUCT *e=(const KBDLLHOOKSTRUCT*)l;
        if(e->vkCode=='E'){
            if(e->flags&LLKHF_UP) {
                if(vDown){vDown=0;return 1;}
            } else if(vDown) return 1;
            else if(((GetAsyncKeyState(VK_LWIN)|GetAsyncKeyState(VK_RWIN))&0x8000) &&
                    !((GetAsyncKeyState(VK_SHIFT)|GetAsyncKeyState(VK_CONTROL)|GetAsyncKeyState(VK_MENU))&0x8000)){
                if(PostMessageW(vAgent,V_OPEN,0,0)){
                    vDown=1;
                    // A consumed E leaves Windows seeing a standalone Win key.
                    // Mark the chord using an unassigned, non-text virtual key.
                    INPUT mask[2]={0};
                    mask[0].type=mask[1].type=INPUT_KEYBOARD;
                    mask[0].ki.wVk=mask[1].ki.wVk=0xe8;
                    mask[1].ki.dwFlags=KEYEVENTF_KEYUP;
                    SendInput(2,mask,sizeof(INPUT));
                    return 1;
                }
            }
        }
    }
    return CallNextHookEx(NULL,code,w,l);
}
