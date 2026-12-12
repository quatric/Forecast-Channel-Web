#ifndef PC_SYS_MMAN_H
#define PC_SYS_MMAN_H
/* MinGW has no mmap; the backend gets it from include/pc/win32_compat.h. */
#include <pc/win32_compat.h>

#define PROT_NONE 0x0
#define PROT_READ 0x1
#define PROT_WRITE 0x2
#define PROT_EXEC 0x4
#define MAP_SHARED 0x01
#define MAP_PRIVATE 0x02
#define MAP_FIXED 0x10
#define MAP_ANONYMOUS 0x20
#define MAP_ANON MAP_ANONYMOUS
#define MAP_NORESERVE 0x4000
#define MAP_FIXED_NOREPLACE 0x100000

namespace pcwin {
inline void* mmap_impl(void* addr, size_t length, int prot, int flags, int fd, off_t offset) {
    (void)fd;
    (void)offset;
    (void)prot;
    DWORD allocation = MEM_RESERVE | MEM_COMMIT;
    DWORD protect = PAGE_READWRITE;
    if (flags & MAP_FIXED) {
        return VirtualAlloc(addr, length, allocation, protect);
    }
    if (addr != nullptr && (flags & MAP_FIXED_NOREPLACE)) {
        void* block = VirtualAlloc(addr, length, allocation, protect);
        if (block != nullptr) {
            return block;
        }
    }
    return VirtualAlloc(nullptr, length, allocation, protect);
}
inline int munmap_impl(void* addr, size_t length) {
    (void)length;
    return VirtualFree(addr, 0, MEM_RELEASE) ? 0 : -1;
}
inline int mprotect_impl(void* addr, size_t length, int prot) {
    DWORD page = PAGE_READWRITE;
    if ((prot & PROT_EXEC) && (prot & PROT_WRITE)) {
        page = PAGE_EXECUTE_READWRITE;
    } else if (prot & PROT_EXEC) {
        page = PAGE_EXECUTE_READ;
    } else if (prot & PROT_READ) {
        page = PAGE_READONLY;
    } else {
        page = PAGE_NOACCESS;
    }
    DWORD old = 0;
    return VirtualProtect(addr, length, page, &old) ? 0 : -1;
}
inline int msync_impl(void*, size_t, int) { return 0; }
} // namespace pcwin

#ifndef mmap
#define mmap pcwin::mmap_impl
#endif
#ifndef munmap
#define munmap pcwin::munmap_impl
#endif
#ifndef mprotect
#define mprotect pcwin::mprotect_impl
#endif
#ifndef msync
#define msync pcwin::msync_impl
#endif

#endif
