#pragma once

// WIC factory and its two decoded buffers are borrowed for one shallow scan.
typedef struct {
    IWICImagingFactory *factory;
    DWORD *photos[2];
    int pw[2], ph[2], count;
} CoverSource;
void lx_tile_photo(CoverSource *source,const WCHAR *path,int width,int height)
{
    int i=source->count;
    if(i>=2)return;
    source->photos[i]=(DWORD *)thumbImage(source->factory,path,width,height,&source->pw[i],&source->ph[i]);
    if(source->photos[i])source->count++;
}

// Convert native buffers into borrowed Blood slices without copying pixels.
extern void lx_folder_cover(DWORD *,size_t,int,int,const DWORD *,size_t,int,const DWORD *,size_t,int);
void lx_thumb_slices(DWORD *dst,int w,int h,DWORD *a,int aw,int ah,DWORD *b,int bw,int bh)
{
    lx_folder_cover(dst,w*h,w,h,a,aw*ah,aw,b,bw*bh,bw);
}

extern BYTE *lx_thumb_folder(CoverSource *,const WCHAR *,size_t,int,int,int *,int *);
static BYTE *thumbFolder(IWICImagingFactory *f,const WCHAR *path,int maxW,int maxH,int *w,int *h)
{
    if(!f || !path)return NULL;
    CoverSource source={.factory=f};
    return lx_thumb_folder(&source,path,wcslen(path)+1,maxW,maxH,w,h);
}
