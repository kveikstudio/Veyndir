#include "../language.h"
#pragma once
// The shortcut is both the per-user preference and the Windows login entry.
// Change only a verified link for this exact executable. Never rewrite a foreign link.
static int vLogin(int setBits,int clearBits)
{
    WCHAR path[MAX_PATH],exe[MAX_PATH],dest[MAX_PATH],args[96],temp[MAX_PATH];
    DWORD n=GetModuleFileNameW(NULL,exe,MAX_PATH);
    if(!n || n>=MAX_PATH)return -1;
#ifdef VEYNDIR_TEST_START
    if(!GetCurrentDirectoryW(MAX_PATH,path))return -1;
#else
    if(FAILED(SHGetFolderPathW(NULL,CSIDL_STARTUP,NULL,0,path)))return -1;
#endif
    if(!PathAppendW(path,L"Veyndir - Windows.lnk"))return -1;
    DWORD attr=GetFileAttributesW(path);
    int exists=attr!=INVALID_FILE_ATTRIBUTES;
    if(!exists && GetLastError()!=ERROR_FILE_NOT_FOUND)return -1;
    if(!exists && !setBits)return 0;
    if(exists && (attr&(FILE_ATTRIBUTE_REPARSE_POINT|FILE_ATTRIBUTE_DIRECTORY)))return -1;
    HRESULT com=CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);
    if(FAILED(com) && com!=RPC_E_CHANGED_MODE)return -1;
    IShellLinkW *link=NULL;
    IPersistFile *file=NULL;
    int mask=0,result=-1;
    if(FAILED(CoCreateInstance(&CLSID_ShellLink,NULL,CLSCTX_INPROC_SERVER,&IID_IShellLinkW,(void**)&link)) ||
       FAILED(IShellLinkW_QueryInterface(link,&IID_IPersistFile,(void**)&file)))goto finish;
    if(exists){
        if(FAILED(IPersistFile_Load(file,path,STGM_READ)) ||
           FAILED(IShellLinkW_GetPath(link,dest,MAX_PATH,NULL,SLGP_RAWPATH)) ||
           lstrcmpiW(dest,exe) || FAILED(IShellLinkW_GetArguments(link,args,96)) ||
           wcsncmp(args,L"--restore-",10) || args[10]<'1' || args[10]>'7' || args[11])goto finish;
        mask=args[10]-'0';
    }
    int next=(mask|setBits)&~clearBits;
    if(next==mask){result=mask;goto finish;}
    if(!next){
        if(DeleteFileW(path))result=0;
        goto finish;
    }
    fmt(args,L"--restore-%d",next);
    if(FAILED(fmt(temp,L"%s.%lu.tmp",path,GetCurrentProcessId())) ||
       GetFileAttributesW(temp)!=INVALID_FILE_ATTRIBUTES ||
       FAILED(IShellLinkW_SetPath(link,exe)) || FAILED(IShellLinkW_SetArguments(link,args)) ||
       FAILED(IShellLinkW_SetDescription(link,UI(135))) ||
       FAILED(IShellLinkW_SetIconLocation(link,exe,0)) ||
       FAILED(IPersistFile_Save(file,temp,TRUE)))goto finish;
    if(MoveFileExW(temp,path,exists?MOVEFILE_REPLACE_EXISTING:0))result=next;
    else DeleteFileW(temp);
finish:
    if(file)IPersistFile_Release(file);
    if(link)IShellLinkW_Release(link);
    if(SUCCEEDED(com))CoUninitialize();
    return result;
}
static int vRemember(int bit,int enabled)
{
    if(vLogin(enabled?bit:0,enabled?0:bit)>=0)return 1;
    issue(UI(136));
    return 0;
}
