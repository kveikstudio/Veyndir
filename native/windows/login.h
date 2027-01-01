#pragma once
#include "../language.h"
#ifdef VEYNDIR_BLOOD
// Typed ShellLink COM methods only. Blood validates paths and masks,
// decides whether to persist a change and owns the temporary file.
extern int lx_login_mask(int,int);
static int vLogin(int set,int clear){return lx_login_mask(set,clear);}
int lx_link_create(IShellLinkW **link,IPersistFile **file){
    return SUCCEEDED(CoCreateInstance(&CLSID_ShellLink,NULL,CLSCTX_INPROC_SERVER,&IID_IShellLinkW,(void**)link)) &&
           SUCCEEDED(IShellLinkW_QueryInterface(*link,&IID_IPersistFile,(void**)file));
}
int lx_link_read(IShellLinkW *link,IPersistFile *file,const WCHAR *path,WCHAR *dest,WCHAR *args){
    return SUCCEEDED(IPersistFile_Load(file,path,STGM_READ)) &&
           SUCCEEDED(IShellLinkW_GetPath(link,dest,MAX_PATH,NULL,SLGP_RAWPATH)) &&
           SUCCEEDED(IShellLinkW_GetArguments(link,args,96));
}
int lx_link_write(IShellLinkW *link,IPersistFile *file,const WCHAR *path,const WCHAR *exe,const WCHAR *args){
    return SUCCEEDED(IShellLinkW_SetPath(link,exe)) && SUCCEEDED(IShellLinkW_SetArguments(link,args)) &&
           SUCCEEDED(IShellLinkW_SetDescription(link,UI(135))) && SUCCEEDED(IShellLinkW_SetIconLocation(link,exe,0)) &&
           SUCCEEDED(IPersistFile_Save(file,path,TRUE));
}
void lx_link_close(IShellLinkW *link,IPersistFile *file){
    if(file)IPersistFile_Release(file);
    if(link)IShellLinkW_Release(link);
}
#else
#include "../../tests/login_probe.h"
#endif
