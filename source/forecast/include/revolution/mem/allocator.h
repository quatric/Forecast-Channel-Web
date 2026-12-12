#ifndef ALLOCATOR_H
#define ALLOCATOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include <types.h>
#include <macros.h>
#include <revolution/mem/heapCommon.h>

typedef struct MEMAllocator MEMAllocator;
typedef void* (*MEMFuncAllocatorAlloc)( MEMAllocator* pAllocator, u32 size );
typedef void  (*MEMFuncAllocatorFree) ( MEMAllocator* pAllocator, void* memBlock );
typedef struct MEMAllocatorFunc MEMAllocatorFunc;
typedef MEMAllocatorFunc MEMAllocatorFuncs; // Forecast SDK name

struct MEMAllocatorFunc {
    MEMFuncAllocatorAlloc pfAlloc;
    MEMFuncAllocatorFree pfFree;
};

struct MEMAllocator {
    union {
        const MEMAllocatorFunc* pFunc;
        const MEMAllocatorFuncs* funcs; // Forecast SDK name
    };
    union {
        void* pHeap;
        MEMiHeapHead* heap; // Forecast SDK name
    };
    u32 heapParam1;
    u32 heapParam2;
};

void* MEMAllocFromAllocator(MEMAllocator *, u32);
void MEMFreeToAllocator(MEMAllocator *, void *);
void MEMInitAllocatorForExpHeap(MEMAllocator *, MEMHeapHandle, int);
void MEMInitAllocatorForFrmHeap(MEMAllocator *, MEMHeapHandle, int);


#ifdef __cplusplus
}
#endif

#endif // ALLOCATOR_H