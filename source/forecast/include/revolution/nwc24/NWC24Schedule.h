#ifndef RVL_SDK_NWC24_SCHEDULE_H
#define RVL_SDK_NWC24_SCHEDULE_H
#include <types.h>
#include <macros.h>
#include <stddef.h>

#include <revolution/nwc24/NWC24Types.h>

#ifdef __cplusplus
extern "C" {
#endif

s32 NWC24SuspendScheduler(void);
s32 NWC24ResumeScheduler(void);

// Implemented with the downloader in src/pc/sdk/nwc24.cpp.
NWC24Err NWC24ExecDownloadTask(u32 arg0, u32 arg1, u32 arg2);

#ifdef __cplusplus
}
#endif
#endif
