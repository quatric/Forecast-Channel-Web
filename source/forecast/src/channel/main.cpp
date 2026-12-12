#include <channel/System.h>

// Entry point of the original channel. On PC the host driver (src/pc) calls
// this instead of the C runtime, so it must not be named main().
void ForecastMain(void) {
    SystemInit();

    while (true) {
        SystemCalc();
        SystemDraw();
    }
}
