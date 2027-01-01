#pragma once
#include <xmllite.h>

// Only the COM vtables, libarchive function pointers and localized resources
// stay on the C side. All document state and traversal belong to Blood.
extern int lx_office_type(const WCHAR *,size_t);
extern WCHAR *lx_office_preview(const WCHAR *,size_t);
static int officeType(const WCHAR *path){return lx_office_type(path,wcslen(path));}
static WCHAR *officePreview(const WCHAR *path){return lx_office_preview(path,wcslen(path)+1);}

void lx_of_release(IUnknown *p){IUnknown_Release(p);}
void lx_of_ui(int id,WCHAR *out,size_t cap){StringCchCopyW(out,cap,UI(id));}

IPropertyStorage *lx_of_props(IPropertySetStorage *s){
    IPropertyStorage *p=NULL;
    IPropertySetStorage_Open(s,&FMTID_SummaryInformation,STGM_READ|STGM_SHARE_EXCLUSIVE,&p);
    return p;
}
void lx_of_property(IPropertyStorage *p,unsigned id,WCHAR *out,size_t cap){
    PROPSPEC s={0};s.ulKind=PRSPEC_PROPID;s.propid=id;
    PROPVARIANT v={0};*out=0;
    if(IPropertyStorage_ReadMultiple(p,1,&s,&v)==S_OK){
        if(v.vt==VT_LPWSTR&&v.pwszVal)StringCchCopyW(out,cap,v.pwszVal);
        else if(v.vt==VT_LPSTR&&v.pszVal)MultiByteToWideChar(CP_ACP,0,v.pszVal,-1,out,(int)cap-1);
    }
    PropVariantClear(&v);
}
void *lx_of_zip(const WCHAR *path){
    if(!InitOnceExecuteOnce(&arOnce,lxArchiveLoad,NULL,NULL))return NULL;
    void *z=ar.read_new();
    if(z){
        ar.read_support_format_zip(z);
        if(ar.read_open_filename_w(z,path,LX_AR_BUFFER)!=0){ ar.read_free(z); return NULL; }
    }
    return z;
}
int lx_of_next(void *z,WCHAR *out,size_t cap,int64_t *length){
    void *e=NULL;
    int status=ar.read_next_header(z,&e);
    if(status)return status==1?0:-1;
    const WCHAR *name=ar.entry_pathname_w(e);
    *length=ar.entry_size(e);
    *out=0;
    if(name&&!ar.entry_is_encrypted(e)&&ar.entry_filetype(e)==LX_AR_FILE&&FAILED(StringCchCopyW(out,cap,name)))*out=0;
    return 1;
}
int64_t lx_of_data(void *z,void *buf,size_t n){return ar.read_data(z,buf,n);}
void lx_of_close(void *z){ar.read_free(z);}

typedef HRESULT (WINAPI *OfCreate)(REFIID,void**,IMalloc*);
IXmlReader *lx_of_reader(OfCreate create){
    const IID iid={0x7279fc81,0x709d,0x4095,{0xb6,0x3d,0x69,0xfe,0x4b,0x0d,0x90,0x30}};
    IXmlReader *r=NULL;
    return SUCCEEDED(create(&iid,(void**)&r,NULL))?r:NULL;
}
int lx_of_set(IXmlReader *r,unsigned key,int value){return IXmlReader_SetProperty(r,key,value);}
int lx_of_input(IXmlReader *r,IStream *stream){return IXmlReader_SetInput(r,(IUnknown*)stream);}
int lx_of_read(IXmlReader *r){
    XmlNodeType node;
    HRESULT hr=IXmlReader_Read(r,&node);
    return hr==S_OK?(int)node:FAILED(hr)?-1:0;
}
int lx_of_empty(IXmlReader *r){return IXmlReader_IsEmptyElement(r);}
int lx_of_attr(IXmlReader *r,int which){
    if(which==2)return IXmlReader_MoveToElement(r);
    return which==0?IXmlReader_MoveToFirstAttribute(r):IXmlReader_MoveToNextAttribute(r);
}
// XmlLite's borrowed string becomes invalid on the next reader call.
unsigned lx_of_get(IXmlReader *r,int what,WCHAR *buf,size_t cap){
    UINT n=0;const WCHAR *s=NULL;
    HRESULT hr=what==0?IXmlReader_GetLocalName(r,&s,&n):
               what==1?IXmlReader_GetNamespaceUri(r,&s,&n):IXmlReader_GetValue(r,&s,&n);
    if(hr!=S_OK||!s)return 0;
    if(n&&cap)memcpy(buf,s,min(cap,n)*sizeof(WCHAR));
    return n;
}
