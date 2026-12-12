#ifndef NW4R_UT_LOCKED_CACHE_H
#define NW4R_UT_LOCKED_CACHE_H

// From ogws include/nw4r/ut/ut_LockedCache.h (added for g3d, Task 10)
#include <types.h>
#include <revolution/os.h>

#ifdef TARGET_PC
// The Wii maps the locked cache at the fixed address 0xE0000000. A 32-bit
// Windows process cannot map that high, so the PC backend owns a 16 KiB
// scratch buffer instead (src/pc/sdk/os_cache.cpp).
extern "C" void* PCGetLockedCacheBase(void);
#endif

namespace nw4r {
namespace ut {
namespace LC {

void Enable();
void Disable();

bool Lock();
void Unlock();

void LoadBlocks(void* pDst, void* pSrc, u32 blocks);
void StoreBlocks(void* pDst, void* pSrc, u32 blocks);
void StoreData(void* pDst, void* pSrc, u32 size);

inline void* GetBase() {
#ifdef TARGET_PC
    return PCGetLockedCacheBase();
#else
    return reinterpret_cast<void*>(0xE0000000);
#endif
}

inline void QueueWait(u32 len) {
    LCQueueWait(len);
}

inline void QueueWaitEx(u32 len) {
    while (LCQueueLength() != len) {
        OSYieldThread();
    }
}

} // namespace LC
} // namespace ut
} // namespace nw4r

#endif
