#pragma once
static void thumbChanged(int resetZoom);
// Keep Details lightweight by default. Videos, PDFs, folder covers,
// Windows cache and Ctrl+wheel are enabled for the gallery.
static unsigned thumbFlags;
static const WCHAR thumbPref[]=L"ThumbnailOptions";
static void thumbSettingsInit(void)
{
    // Bit 6 distinguishes an explicit all-off choice from a missing preference.
    DWORD stored=prefNumber(thumbPref);
    thumbFlags=(stored & ~63u)==64u ? stored & 63u : 62u;
}
static void thumbOption(HMENU menu,unsigned bitIndex)
{
    AppendMenuW(menu,MF_STRING|((thumbFlags & (1u<<bitIndex))?MF_CHECKED:0),
                250+bitIndex,UI(791+bitIndex));
}
static void thumbMenu(HMENU settings)
{
    HMENU menu=CreatePopupMenu();
    if(!menu) return;
    thumbOption(menu,0);
    thumbOption(menu,4);
    AppendMenuW(menu,MF_SEPARATOR,0,NULL);
    AppendMenuW(menu,MF_STRING|MF_GRAYED,0,UI(798));
    for(unsigned i=1;i<=3;i++) thumbOption(menu,i);
    thumbOption(menu,5);
    AppendMenuW(menu,MF_STRING,256,UI(797));
    if(!AppendMenuW(settings,MF_POPUP,(UINT_PTR)menu,UI(790))) DestroyMenu(menu);
}
static void thumbSetting(int id)
{
    if(id==256) { thumbChanged(1); return; }
    if(id<250 || id>255) return;
    unsigned next=thumbFlags ^ (1u<<(id-250));
    if(!saveNumber(thumbPref,64u|next))
    {
        MessageBoxW(win,UI(799),L"Veyndir",MB_ICONERROR);
        return;
    }
    thumbFlags=next;
    thumbChanged(0);
}
