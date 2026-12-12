// The HOME Menu's manual viewer on the Wii is Opera's browser loaded from the
// channel's contents ("vcmv"). The PC port has no WWW library, so the manual
// is not available; these functions let the home menu start and run without it
// and make opening the manual fail cleanly.
//
// HomeButton.cpp declares them itself, so the signatures must match it.

#include <revolution/gx.h>
#include <revolution/mem.h>
#include <types.h>

void ManualInit(MEMAllocator* /*param1*/, MEMAllocator* /*param2*/) {}

s32 ManualOpen(void) {
    return -1;
}

void ManualClose(void) {}

void ManualSetRenderMode(GXRenderModeObj* /*param1*/, GXRenderModeObj* /*param2*/, u32 /*param3*/) {}

s32 ManualCreateScreen(s32 /*param1*/, s32 /*param2*/) {
    return 0;
}

void ManualSetMargin(u16 /*param1*/) {}

void ManualDestroyScreen(void) {}

bool ManualAllocHeap(u32 /*param1*/) {
    return false;
}

void ManualFreeHeap(void) {}

void ManualSetArchive(void* /*param1*/) {}

char* ManualRun(void (* /*param1*/)(u8, GXRenderModeObj*), char* param2, u8 /*param3*/) {
    return param2;
}

void ManualSetStartPage(const char* /*param1*/) {}

void ManualRequestExit(s32 /*param1*/) {}

void ManualSetHBMInfo(void** /*param1*/) {}
