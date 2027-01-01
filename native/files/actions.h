// Current-window state, SDK ABI checks and borrowed strings only.
extern int lx_cloud(DWORD,DWORD); // diagnostics
extern void lx_cloud_expose(void);
extern BOOL CALLBACK lx_cloud_resolve(PINIT_ONCE,PVOID,PVOID *);
extern int lx_cloud_status(DWORD,DWORD,PINIT_ONCE,PINIT_ONCE_FN,PVOID *);
static void exposeCloudMetadata(void){lx_cloud_expose();}
static int cloudState(const WIN32_FIND_DATAW *d)
{
    static INIT_ONCE once=INIT_ONCE_STATIC_INIT;
    static PVOID proc;
    return lx_cloud_status(d->dwFileAttributes,d->dwReserved0,&once,lx_cloud_resolve,&proc);
}
_Static_assert(sizeof(SHELLEXECUTEINFOW)==112 && offsetof(SHELLEXECUTEINFOW,lpDirectory)==40,"Shell launch ABI");
extern void lx_terminal(HWND,const WCHAR *,WCHAR *,size_t,UINT_PTR,const WCHAR *,const WCHAR *,const WCHAR *);
static void terminalHere(const WCHAR *path)
{
    WCHAR app[MAX_PATH]={0};
    lx_terminal(win,path,app,ARRAYSIZE(app),(UINT_PTR)app,L"open",L"-d .",L"-NoLogo -NoProfile");
}

extern void lx_folder_actions(HWND,int,int,int);
extern void lx_extra_actions(HWND,HWND,int,int,int,int);
void lx_action_tags(HMENU menu){tagsMenu(menu);}
void lx_action_settings(HMENU menu){languageMenu(menu);themeMenu(menu);thumbMenu(menu);}
int lx_action_session(void){return sessionEnabled();}
int lx_action_shell(void){return shellOptionEnabled();}
static void folderMenu(void){lx_folder_actions(win,flags,gallery,canUndo());}
static void extraMenu(void){lx_extra_actions(win,buttons[11],flags,dualPath()!=NULL,searchMode,selected());}
