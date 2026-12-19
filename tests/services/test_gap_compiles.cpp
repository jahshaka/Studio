// services.gap_compiles (WINDOW-FREEZE) - THE HEARTBEAT NAMES A GAP's COMPILES FROM WHAT A CHECK SAW, NEVER FROM arm().
//
// The heartbeat (services/mainthreadheartbeat.cpp) names a long UI-thread gap "shader compilation (N)" from
// livecompiles::seen() tick to tick. It used to read the last-read TOTAL, which arm() sets from 0 to the startup gate's
// whole count: every gap that spanned the gate's end was named "(117) - a UI-thread compile after the splash" with no
// compile in it (app.window_answers' red, 2026-12-17; spikes/window-freeze/). THE LAW: arm() moves seen() by 0; a check
// moves it by exactly what the total moved since the last read, in a window or out of one; the live count only by what
// moved outside a window after arm(). Header-only (services/livecompiles.h): no engine, no display.
#include "services/livecompiles.h"

#include <cstdio>

namespace {

int gFailed = 0;

void expect(bool ok, const char *what, unsigned got, unsigned want)
{
    std::printf("%s: %s (got %u, want %u)\n", ok ? "ok" : "FAIL", what, got, want);
    std::fflush(stdout);
    if (!ok) ++gFailed;
}

}   // namespace

int main()
{
    unsigned total = 117;   // the startup gate's foreground compiles, as the trunk's gate built them
    // Before arm() no total is set: the gate's checks read nothing.
    livecompiles::check("a gate frame");
    expect(livecompiles::seen() == 0, "before arm(), a check sees nothing", livecompiles::seen(), 0);

    livecompiles::arm([&total]() { return total; });
    expect(livecompiles::seen() == 0, "arm() moves seen() by 0 (the gate's 117 are its baseline, not compiles)",
           livecompiles::seen(), 0);
    livecompiles::check("a render-loop frame");
    expect(livecompiles::seen() == 0, "a frame that compiled nothing after arm() sees nothing", livecompiles::seen(), 0);
    expect(livecompiles::live() == 0, "...and counts no live compile", livecompiles::live(), 0);

    // THE CONTROL: a compile after arm() is seen, and outside a window it is live.
    total = 120;
    livecompiles::check("a render-loop frame");
    expect(livecompiles::seen() == 3, "three compiles after arm() are seen", livecompiles::seen(), 3);
    expect(livecompiles::live() == 3, "...and are live (outside a window)", livecompiles::live(), 3);

    // A window's compiles are seen (the namer says "shader compilation") and never live.
    livecompiles::enterWindow();
    total = 125;
    livecompiles::check("a scripted frame");
    total = 126;
    livecompiles::leaveWindow();   // the last one read at the window's close
    expect(livecompiles::seen() == 9, "a window's six compiles are seen, the one read at its close included",
           livecompiles::seen(), 9);
    expect(livecompiles::live() == 3, "...and none of them is live", livecompiles::live(), 3);

    if (gFailed > 0) {
        std::printf("services.gap_compiles: FAILED (%d)\n", gFailed);
        return 1;
    }
    std::printf("services.gap_compiles: PASSED\n");
    return 0;
}
