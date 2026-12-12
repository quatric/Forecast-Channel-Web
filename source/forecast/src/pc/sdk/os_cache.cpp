// Cache control. A PC has no cache the program must manage: the data cache
// functions do nothing. The Wii's "locked cache" is 16 KiB of scratch memory
// at 0xE0000000 that is filled and emptied with DMA transfers; here it is an
// ordinary 16 KiB buffer and the transfers are copies that finish at once.
//
// nw4r::ut::LC::GetBase() returns this buffer (see ut_LockedCache.h). A 32-bit
// Windows process cannot map memory at the Wii's 0xE0000000, so the buffer is
// owned here rather than placed at a fixed address.

#include <cstdint>
#include <cstdio>
#include <cstring>

#include "os_internal.h"

namespace {

const u32 kLockedCacheSize = 16 * 1024;

// MtxCacheMap (nw4r/g3d/g3d_calcview.h) is exactly 16 KiB and is copied in
// 32-byte DMA blocks, so keep the buffer aligned for both.
alignas(128) u8 sLockedCache[kLockedCacheSize];

} // namespace

extern "C" {

void* PCGetLockedCacheBase(void) {
    return sLockedCache;
}

void DCInvalidateRange(void*, u32) {
}

void DCFlushRange(void*, u32) {
}

void DCStoreRange(void*, u32) {
}

void DCFlushRangeNoSync(void*, u32) {
}

void DCStoreRangeNoSync(void*, u32) {
}

void DCZeroRange(void* addr, u32 nBytes) {
    // dcbz clears whole 32-byte cache blocks
    u32 start = reinterpret_cast<u32>(addr) & ~31u;
    u32 end = (reinterpret_cast<u32>(addr) + nBytes + 31) & ~31u;
    if (nBytes != 0) {
        std::memset(reinterpret_cast<void*>(start), 0, end - start);
    }
}

void ICInvalidateRange(void*, u32) {
}

void LCEnable(void) {
    // The scratch buffer is a regular object; there is nothing to map.
}

void LCDisable(void) {
}

// A block is 32 bytes; a count of 0 means the maximum, 128 blocks.
void LCLoadBlocks(void* dst, const void* src, u32 blocks) {
    std::memcpy(dst, src, (blocks == 0 ? LC_MAX_DMA_BLOCKS : blocks) * 32);
}

void LCStoreBlocks(void* dst, void* src, u32 blocks) {
    std::memcpy(dst, src, (blocks == 0 ? LC_MAX_DMA_BLOCKS : blocks) * 32);
}

// As in src/revolution/OS/OSCache.c: returns the number of DMA transfers.
u32 LCStoreData(void* dst, void* src, u32 nBytes) {
    u32 blocks = (nBytes + 31) / 32;
    std::memcpy(dst, src, blocks * 32);
    return (blocks + LC_MAX_DMA_BLOCKS - 1) / LC_MAX_DMA_BLOCKS;
}

// Transfers are synchronous, so the DMA queue is always empty.
u32 LCQueueLength(void) {
    return 0;
}

void LCQueueWait(u32) {
}

} // extern "C"
