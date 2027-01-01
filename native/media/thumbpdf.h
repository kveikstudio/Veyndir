#pragma once
extern BYTE *lx_pdf_thumb(PdfContext *,const WCHAR *,size_t,int,int,int *,int *);
static BYTE *thumbPdf(const WCHAR *path,int maxW,int maxH,int *w,int *h)
{
    PdfContext ctx={0};
    if(!path){*w=*h=0;return NULL;}
    return lx_pdf_thumb(&ctx,path,wcslen(path)+1,maxW,maxH,w,h);
}
