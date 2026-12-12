// The keyboard/mouse navigation helpers of the News port (src/pc/news/pc_nav.cpp)
// look at the News Channel's layouts. The Forecast Channel has its own screens,
// so for now the keys only reach the game through the ordinary remote mapping:
// this file satisfies the input layer without recording anything.
//
// The enhancements that call in here (PC_ENH_MOUSE_SCROLL, PC_ENH_KEYBOARD_NAV)
// keep working for the parts that do not need the game: the wheel is pulses of
// the +Control Pad, and the globe context is never reported (so Ctrl+wheel is
// what zooms there).

#include <pc/nav.h>

void PCNavSetLayout(Layout* /*layout*/) {}

void PCNavSetContext(PCNavContext /*context*/) {}

bool PCNavPress(const char* /*name*/, u32 /*button*/) {
    return false;
}

void PCNavFrame(u32 /*keys*/) {}

bool PCNavWantsA() {
    return false;
}

PCNavContext PCNavGetContext() {
    return PC_NAV_OTHER;
}

bool PCNavCanScroll(bool /*down*/) {
    return false;
}

void PCNavReset() {}
