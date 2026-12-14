// The keyboard/mouse navigation helpers of the News port (src/pc/news/pc_nav.cpp)
// look at the News Channel's layouts. The Forecast Channel has its own screens,
// so for now the keys only reach the game through the ordinary remote mapping:
// this file satisfies the input layer without recording anything but the kind
// of screen that is up.
//
// The globe view reports itself (WeatherAround::CalcActive), so a mouse wheel
// zooms there (PLUS/MINUS) instead of tilting the globe (UP/DOWN). A trackpad's
// two-finger scroll still tilts (PCInputWheel, pc_input.cpp).
//
// The context counts as current for the frame it was reported in and the one
// after, as in pc_nav.cpp: a view that stops reporting it is not the globe any more.

#include <pc/nav.h>

namespace {

u32 sFrame;        // input frames so far (PCNavFrame)
u32 sContextFrame; // the frame the context was last reported in
PCNavContext sContext = PC_NAV_OTHER;

bool Recent(u32 frame) {
    return sFrame - frame <= 1;
}

} // namespace

void PCNavSetLayout(Layout* /*layout*/) {}

void PCNavSetContext(PCNavContext context) {
    sContext = context;
    sContextFrame = sFrame;
}

bool PCNavPress(const char* /*name*/, u32 /*button*/) {
    return false;
}

void PCNavFrame(u32 /*keys*/) {
    sFrame++;
}

bool PCNavWantsA() {
    return false;
}

PCNavContext PCNavGetContext() {
    return Recent(sContextFrame) ? sContext : PC_NAV_OTHER;
}

bool PCNavCanScroll(bool /*down*/) {
    return false;
}

void PCNavReset() {
    sFrame = 0;
    sContextFrame = 0;
    sContext = PC_NAV_OTHER;
}
