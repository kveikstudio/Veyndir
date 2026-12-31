#pragma once

// Called only by the gallery worker. A folder gets one shallow enumeration
// and at most two decode attempts, even if the candidates are corrupt.
extern void lx_folder_cover(DWORD *,size_t,int,int,const DWORD *,size_t,int,const DWORD *,size_t,int);
typedef struct {
    IWICImagingFactory *factory;
    DWORD *photos[2];
    int pw[2], ph[2], count;
} CoverSource;
extern int lx_cover_read(CoverSource *,const WCHAR *,size_t,int,int);
void lx_tile_photo(CoverSource *source,const WCHAR *path,int width,int height)
{
    int i=source->count;
    if(i>=2)return;
    source->photos[i]=(DWORD *)thumbImage(source->factory,path,width,height,&source->pw[i],&source->ph[i]);
    if(source->photos[i])source->count++;
}
static BYTE *thumbFolder(IWICImagingFactory *f, const WCHAR *path, int maxW, int maxH, int *w, int *h)
{
    if(!f || !path)return NULL;
    CoverSource source={.factory=f};
    int width=lx_cover_read(&source,path,wcslen(path)+1,maxW,maxH);
    int height=width*3/4;
    DWORD **photos=source.photos;
    int *pw=source.pw,*ph=source.ph,count=source.count;
    if (!count)
        return NULL;

    // Draw the tab, prints and folded front directly into one opaque DIB.
    DWORD *pixels = malloc(width * height * sizeof(DWORD));
    if (pixels)
    {
        int i=count-1;
        lx_folder_cover(pixels,width*height,width,height,photos[0],pw[0]*ph[0],pw[0],
                        photos[i],i?pw[i]*ph[i]:0,pw[i]);
        *w = width;
        *h = height;
    }
    for (int i = 0; i < count; ++i)
        free(photos[i]);
    return (BYTE *)pixels;
}
