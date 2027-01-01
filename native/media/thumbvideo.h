#pragma once
#include <propsys.h>
#include <propkey.h>

const void *lx_mf_guid(unsigned index)
{
    static const void *const keys[]={
        &MF_SOURCE_READER_ENABLE_VIDEO_PROCESSING,&MF_MT_MAJOR_TYPE,&MFMediaType_Video,
        &MF_MT_SUBTYPE,&MFVideoFormat_RGB32,&MF_MT_FRAME_SIZE,&MF_MT_DEFAULT_STRIDE,
        &MF_MT_MINIMUM_DISPLAY_APERTURE,&MF_MT_GEOMETRIC_APERTURE,&MF_PD_DURATION,
        &IID_IPropertyStore,&PKEY_Media_Duration
    };
    return index<ARRAYSIZE(keys)?keys[index]:NULL;
}
