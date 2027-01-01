#pragma once
static void thumbChanged(int resetZoom);
static unsigned thumbFlags;
static const WCHAR thumbPref[]=L"ThumbnailOptions";

extern unsigned lx_thumb_defaults(DWORD);
extern void lx_thumb_menu(HMENU,unsigned);
extern int lx_thumb_setting(int,unsigned *,HWND);
int lx_thumb_save(unsigned value) { return saveNumber(thumbPref,value); }
static void thumbSettingsInit(void) { thumbFlags=lx_thumb_defaults(prefNumber(thumbPref)); }
static void thumbMenu(HMENU settings) { lx_thumb_menu(settings,thumbFlags); }
static void thumbSetting(int id)
{
    int reset=lx_thumb_setting(id,&thumbFlags,win);
    if(reset>=0) thumbChanged(reset);
}
