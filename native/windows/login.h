#pragma once
#include "../language.h"
#ifdef VEYNDIR_BLOOD
// ShellLink methods in integration_native.blood use the Windows x64 SDK ABI.
_Static_assert(offsetof(IShellLinkWVtbl,GetPath)==3*8 && offsetof(IShellLinkWVtbl,GetArguments)==10*8 &&
    offsetof(IShellLinkWVtbl,SetDescription)==7*8 && offsetof(IShellLinkWVtbl,SetArguments)==11*8 &&
    offsetof(IShellLinkWVtbl,SetIconLocation)==17*8 && offsetof(IShellLinkWVtbl,SetPath)==20*8 &&
    offsetof(IPersistFileVtbl,Load)==5*8 && offsetof(IPersistFileVtbl,Save)==6*8,"ShellLink ABI");
const GUID *lx_link_class(void){return &CLSID_ShellLink;}
const GUID *lx_link_iid(void){return &IID_IShellLinkW;}
const GUID *lx_link_persist(void){return &IID_IPersistFile;}
extern int lx_login_mask(int,int);
static int vLogin(int set,int clear){return lx_login_mask(set,clear);}
#else
#include "../../tests/login_probe.h"
#endif
