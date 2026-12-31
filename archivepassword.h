#pragma once
// Only the UI thread displays a prompt, after an explicit extraction request.
// ES_PASSWORD keeps the input masked. Never use environment variables, files,
// command-line switches or credential storage to transport the entered value.
typedef struct { HWND edit; LxArchiveJob *job; int accepted; } ArPrompt;
static LRESULT CALLBACK arPromptProc(HWND h,UINT msg,WPARAM wp,LPARAM lp)
{
    ArPrompt *p=(ArPrompt*)GetWindowLongPtrW(h,GWLP_USERDATA);
    if(msg==WM_CTLCOLORSTATIC || msg==WM_CTLCOLOREDIT){
        SetTextColor((HDC)wp,ink); SetBkColor((HDC)wp,surface);
        return (LRESULT)white;
    }
    if(msg==WM_ERASEBKGND){
        RECT r;GetClientRect(h,&r);FillRect((HDC)wp,&r,white);return 1;
    }
    if(!p)return DefWindowProcW(h,msg,wp,lp);
    if(msg==WM_COMMAND && LOWORD(wp)==IDOK){
        WCHAR secret[256]={0};
        int len=GetWindowTextW(p->edit,secret,ARRAYSIZE(secret));
        p->accepted=len>0 && WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,secret,-1,p->job->key,
            sizeof p->job->key,NULL,NULL)>0;
        SecureZeroMemory(secret,sizeof secret);
        if(!p->accepted){MessageBeep(MB_ICONWARNING); SetFocus(p->edit);return 0;}
        msg=WM_CLOSE;
    }
    if(msg==WM_CLOSE || (msg==WM_COMMAND && LOWORD(wp)==IDCANCEL)){
        SetWindowTextW(p->edit,L"");
        SendMessageW(p->edit,EM_EMPTYUNDOBUFFER,0,0);
        ShowWindow(h,SW_HIDE);
        return 0;
    }
    return DefWindowProcW(h,msg,wp,lp);
}
static int arPassword(LxArchiveJob *j)
{
    ArPrompt p={.job=j};
    WNDCLASSW cls={.lpfnWndProc=arPromptProc,.hInstance=GetModuleHandleW(NULL),
        .hCursor=LoadCursorW(NULL,IDC_ARROW),.lpszClassName=L"VeyndirArchiveKey"};
    RegisterClassW(&cls);
    RECT owner,rect={0,0,px(448),px(160)};
    GetWindowRect(win,&owner);
    DWORD style=WS_POPUP|WS_CAPTION|WS_SYSMENU;
    AdjustWindowRect(&rect,style,FALSE);
    int w=rect.right-rect.left,h=rect.bottom-rect.top;
    HWND dlg=CreateWindowExW(WS_EX_DLGMODALFRAME,cls.lpszClassName,UI(690),style,
        (owner.left+owner.right-w)/2,(owner.top+owner.bottom-h)/2,w,h,win,NULL,cls.hInstance,NULL);
    if(!dlg)return 0;
    HWND label=CreateWindowW(L"STATIC",PathFindFileNameW(j->source),WS_CHILD|WS_VISIBLE|SS_PATHELLIPSIS|SS_NOPREFIX,
        px(18),px(16),px(408),px(26),dlg,NULL,cls.hInstance,NULL);
    p.edit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|WS_VISIBLE|WS_TABSTOP|ES_PASSWORD|ES_AUTOHSCROLL,
        px(18),px(49),px(408),px(32),dlg,(HMENU)10,cls.hInstance,NULL);
    HWND cancel=CreateWindowW(L"BUTTON",UI(396),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_PUSHBUTTON,
        px(142),px(104),px(134),px(34),dlg,(HMENU)IDCANCEL,cls.hInstance,NULL);
    HWND ok=CreateWindowW(L"BUTTON",UI(691),WS_CHILD|WS_VISIBLE|WS_TABSTOP|BS_DEFPUSHBUTTON,
        px(286),px(104),px(140),px(34),dlg,(HMENU)IDOK,cls.hInstance,NULL);
    if(!p.edit || !label || !ok || !cancel){DestroyWindow(dlg);return 0;}
    SetWindowLongPtrW(dlg,GWLP_USERDATA,(LONG_PTR)&p);
    HWND controls[]={p.edit,label,cancel,ok};
    for(size_t i=0;i<ARRAYSIZE(controls);++i)SendMessageW(controls[i],WM_SETFONT,(WPARAM)font,FALSE);
    SendMessageW(p.edit,EM_SETLIMITTEXT,255,0);
    themeWindow(dlg);
    busy++;
    EnableWindow(win,FALSE);
    ShowWindow(dlg,SW_SHOW);
    SetFocus(p.edit);
    MSG msg;
    while(IsWindowVisible(dlg)){
        int rc=GetMessageW(&msg,NULL,0,0);
        if(rc<=0){if(!rc)PostQuitMessage((int)msg.wParam);break;}
        if(msg.message==WM_KEYDOWN && (msg.hwnd==dlg || IsChild(dlg,msg.hwnd))){
            if(msg.wParam==VK_ESCAPE)break;
            if(msg.wParam==VK_RETURN){
                SendMessageW(dlg,WM_COMMAND,msg.hwnd==cancel?IDCANCEL:IDOK,0);
                continue;
            }
        }
        if(!IsDialogMessageW(dlg,&msg)){TranslateMessage(&msg);DispatchMessageW(&msg);}
    }
    if(IsWindow(dlg)){SetWindowTextW(p.edit,L"");SendMessageW(p.edit,EM_EMPTYUNDOBUFFER,0,0);}
    EnableWindow(win,TRUE);
    DestroyWindow(dlg);
    SetActiveWindow(win);
    SetFocus(list);
    busy--;
    return p.accepted;
}
// Windows libarchive cannot decode all encrypted RAR/7z files. Offer to open the
// archive in the explicitly installed GUI, never an executable beside the input.
static int arOfferExternal(const WCHAR *source)
{
    WCHAR exe[MAX_PATH],dir[MAX_PATH];
    if(FAILED(SHGetFolderPathW(NULL,CSIDL_PROGRAM_FILES,NULL,SHGFP_TYPE_CURRENT,dir)) ||
       FAILED(StringCchCatW(dir,ARRAYSIZE(dir),L"\\7-Zip")) ||
       FAILED(fmt(exe,L"%s\\7zFM.exe",dir)) || GetFileAttributesW(exe)==INVALID_FILE_ATTRIBUTES){
        MessageBoxW(GetLastActivePopup(win),UI(694),UI(482),MB_ICONINFORMATION);return 0;
    }
    if(MessageBoxW(GetLastActivePopup(win),UI(693),UI(482),MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)return 0;
    if(wcschr(source,L'"') || PathIsRelativeW(source))return 0;
    WCHAR command[N];
    if(FAILED(fmt(command,L"\"%s\" \"%s\"",exe,source))){issue(UI(415));return 0;}
    STARTUPINFOW si={.cb=sizeof si};
    PROCESS_INFORMATION process={0};
    if(!CreateProcessW(exe,command,NULL,NULL,FALSE,0,NULL,dir,&si,&process)){issue(UI(492));return 0;}
    CloseHandle(process.hThread);CloseHandle(process.hProcess);
    return 1;
}
