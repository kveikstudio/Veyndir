#pragma once
#include <oledb.h>
#include <msdasc.h>

// Keep COM interface layouts and the caller's native callback in the ABI layer.
// Blood owns the query text, resources, batch loop and URL decoding.
typedef struct {
    void *context;
    int (*accept)(void *, const WCHAR *);
} LxIndexTarget;
extern int lx_folder_index(const WCHAR *,size_t,LxIndexTarget *);
static int indexFolders(const WCHAR *query,void *ctx,int (*accept)(void *,const WCHAR *))
{
    if (!query || !*query || !accept) return 0;
    LxIndexTarget target={ctx,accept};
    return lx_folder_index(query,wcslen(query),&target);
}
int lx_index_accept(LxIndexTarget *target,const WCHAR *path)
{
    return target->accept(target->context,path);
}
int lx_quick_equal(WCHAR a,WCHAR b)
{
    return CompareStringOrdinal(&a,1,&b,1,TRUE)==CSTR_EQUAL;
}

#define LX_OLE_IID(n) {(n), 0x2a1c, 0x11ce, {0xad, 0xe5, 0, 0xaa, 0, 0x44, 0x77, 0x3d}}
HRESULT lx_index_source(IDataInitialize *factory,const WCHAR *config,IDBInitialize **out)
{
    static const IID db=LX_OLE_IID(0x0c733a8b);
    return IDataInitialize_GetDataSource(factory,NULL,CLSCTX_INPROC_SERVER,config,&db,(IUnknown **)out);
}
HRESULT lx_index_init(IDBInitialize *source){return IDBInitialize_Initialize(source);}
void lx_index_uninit(IDBInitialize *source){IDBInitialize_Uninitialize(source);}
void lx_index_release(IUnknown *object){IUnknown_Release(object);}
HRESULT lx_index_session(IDBInitialize *source,IDBCreateSession **out)
{
    static const IID session=LX_OLE_IID(0x0c733a5d);
    return IDBInitialize_QueryInterface(source,&session,(void **)out);
}
HRESULT lx_index_builder(IDBCreateSession *creator,IDBCreateCommand **out)
{
    static const IID command=LX_OLE_IID(0x0c733a1d);
    return IDBCreateSession_CreateSession(creator,NULL,&command,(IUnknown **)out);
}
HRESULT lx_index_statement(IDBCreateCommand *builder,ICommandText **out)
{
    static const IID text=LX_OLE_IID(0x0c733a27);
    return IDBCreateCommand_CreateCommand(builder,NULL,&text,(IUnknown **)out);
}
HRESULT lx_index_text(ICommandText *stmt,const WCHAR *sql)
{
    static const GUID dialect={0xc8b521fb,0x5cf3,0x11ce,{0xad,0xe5,0,0xaa,0,0x44,0x77,0x3d}};
    return ICommandText_SetCommandText(stmt,&dialect,sql);
}
HRESULT lx_index_execute(ICommandText *stmt,IRowset **out)
{
    static const IID set=LX_OLE_IID(0x0c733a7c);
    return ICommandText_Execute(stmt,NULL,&set,NULL,NULL,(IUnknown **)out);
}
HRESULT lx_index_accessor(IRowset *rs,IAccessor **out)
{
    static const IID accessor=LX_OLE_IID(0x0c733a8c);
    return IRowset_QueryInterface(rs,&accessor,(void **)out);
}
#undef LX_OLE_IID

// The first two UTF-16 slots hold the 32-bit OLE DB status. The remaining
// slots are the null-terminated URL. No buffer is retained by the provider.
_Static_assert(sizeof(DBSTATUS)==2*sizeof(WCHAR),"OLE DB row status layout");
HRESULT lx_index_bind(IAccessor *acc,DBLENGTH chars,HACCESSOR *handle)
{
    DBBINDING bind={.iOrdinal=1,.obStatus=0,.obValue=sizeof(DBSTATUS),.dwPart=DBPART_VALUE|DBPART_STATUS,
        .dwMemOwner=DBMEMOWNER_CLIENTOWNED,.eParamIO=DBPARAMIO_NOTPARAM,
        .cbMaxLen=(chars-2)*sizeof(WCHAR),.wType=DBTYPE_WSTR};
    DBBINDSTATUS status;
    HRESULT hr=IAccessor_CreateAccessor(acc,DBACCESSOR_ROWDATA,1,&bind,chars*sizeof(WCHAR),handle,&status);
    if (SUCCEEDED(hr) && status!=DBBINDSTATUS_OK) return E_FAIL;
    return hr;
}
void lx_index_unbind(IAccessor *acc,HACCESSOR handle){IAccessor_ReleaseAccessor(acc,handle,NULL);}
HRESULT lx_index_next(IRowset *rs,DBROWCOUNT limit,DBCOUNTITEM *countRows,HROW **batch)
{
    return IRowset_GetNextRows(rs,DB_NULL_HCHAPTER,0,limit,countRows,batch);
}
HRESULT lx_index_read(IRowset *rs,HROW *batch,size_t i,HACCESSOR handle,WCHAR *buffer)
{
    return IRowset_GetData(rs,batch[i],handle,buffer);
}
void lx_index_release_rows(IRowset *rs,DBCOUNTITEM n,HROW *batch)
{
    IRowset_ReleaseRows(rs,n,batch,NULL,NULL,NULL);
}
