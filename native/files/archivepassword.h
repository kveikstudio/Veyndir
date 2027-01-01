#pragma once
// Only the UI thread displays a prompt, after an explicit extraction request.
// ES_PASSWORD keeps the input masked. Never use environment variables, files,
// command-line switches or credential storage to transport the entered value.
typedef struct { HWND edit; LxArchiveJob *job; int accepted; } ArPrompt;
_Static_assert(sizeof(ArPrompt)==24 && offsetof(ArPrompt,accepted)==16,"ArchivePrompt");
extern LRESULT CALLBACK lx_win_ar_prompt(HWND,UINT,WPARAM,LPARAM);
extern int lx_ar_prompt(HWND,HWND,const WCHAR*,WNDPROC,ArPrompt*,const WCHAR*);
// Keep the only transient cleartext buffer here for guaranteed zeroisation.
int lx_ar_secret(ArPrompt *p)
{
    WCHAR secret[256]={0};
    int len=GetWindowTextW(p->edit,secret,ARRAYSIZE(secret));
    p->accepted=len>0 && WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,secret,-1,p->job->key,
        sizeof p->job->key,NULL,NULL)>0;
    SecureZeroMemory(secret,sizeof secret);
    return p->accepted;
}
static int arPassword(LxArchiveJob *j)
{
    ArPrompt p={.job=j};
    busy++;
    int accepted=lx_ar_prompt(win,list,L"VeyndirArchiveKey",lx_win_ar_prompt,&p,j->source);
    busy--;
    return accepted;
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
