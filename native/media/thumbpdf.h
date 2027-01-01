#pragma once
extern BYTE *lx_pdf_thumb(const WCHAR *,size_t,int,int,int *,int *);
static BYTE *thumbPdf(const WCHAR *path,int maxW,int maxH,int *w,int *h)
{
    if(!path){*w=*h=0;return NULL;}
    return lx_pdf_thumb(path,wcslen(path)+1,maxW,maxH,w,h);
}
