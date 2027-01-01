#pragma once
extern int lx_office_type(const WCHAR *,size_t);
extern WCHAR *lx_office_preview(const WCHAR *,size_t);
static int officeType(const WCHAR *path){return lx_office_type(path,wcslen(path));}
static WCHAR *officePreview(const WCHAR *path){return lx_office_preview(path,wcslen(path)+1);}

void lx_of_ui(int id,WCHAR *out,size_t cap){StringCchCopyW(out,cap,UI(id));}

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
