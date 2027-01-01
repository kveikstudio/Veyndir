#pragma once
// The worker can release its cache while its successor starts.
static _Thread_local void *thumbStore;
extern void lx_thumb_store_close(void **);
extern BYTE *lx_thumb_store(void **,const WCHAR *,int,int,int *,int *);
static void thumbCacheClose(void){lx_thumb_store_close(&thumbStore);}
static BYTE *thumbCached(const WCHAR *path,int mx,int my,int *w,int *h)
{
    return lx_thumb_store(&thumbStore,path,mx,my,w,h);
}
