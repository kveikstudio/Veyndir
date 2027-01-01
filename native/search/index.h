#pragma once
#include <oledb.h>
#include <msdasc.h>

_Static_assert(sizeof(DBSTATUS)==4 && sizeof(DBBINDING)==88 &&
    offsetof(DBBINDING,obValue)==8 && offsetof(DBBINDING,obStatus)==24 &&
    offsetof(DBBINDING,dwPart)==56 && offsetof(DBBINDING,cbMaxLen)==72 &&
    offsetof(DBBINDING,wType)==84,"Blood OLE DB row layout");
_Static_assert(offsetof(IDataInitializeVtbl,GetDataSource)==3*8 &&
    offsetof(IDBInitializeVtbl,Initialize)==3*8 && offsetof(IDBInitializeVtbl,Uninitialize)==4*8 &&
    offsetof(IDBCreateSessionVtbl,CreateSession)==3*8 && offsetof(IDBCreateCommandVtbl,CreateCommand)==3*8 &&
    offsetof(ICommandTextVtbl,Execute)==4*8 && offsetof(ICommandTextVtbl,SetCommandText)==7*8 &&
    offsetof(IAccessorVtbl,CreateAccessor)==4*8 && offsetof(IAccessorVtbl,ReleaseAccessor)==6*8 &&
    offsetof(IRowsetVtbl,GetData)==4*8 && offsetof(IRowsetVtbl,GetNextRows)==5*8 &&
    offsetof(IRowsetVtbl,ReleaseRows)==6*8,"Blood OLE DB vtables");

typedef int (*LxIndexAccept)(void *,const WCHAR *);
extern int lx_folder_index(const WCHAR *,size_t,void *,LxIndexAccept);
static int indexFolders(const WCHAR *query,void *ctx,LxIndexAccept accept)
{
    return query ? lx_folder_index(query,wcslen(query),ctx,accept) : 0;
}
int lx_quick_equal(WCHAR a,WCHAR b)
{
    return CompareStringOrdinal(&a,1,&b,1,TRUE)==CSTR_EQUAL;
}
