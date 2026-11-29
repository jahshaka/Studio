// engine.ray_predicate — THE ONE RAY PREDICATE, as a pure function (NO-RAY-CUT-1 stage 2; irisgl/engine/src/RayPredicate.h).
// No device, no Ogre. There is no rays-off route (CODING_RULES § 1), so whether the engine traces is the DEVICE's answer
// alone - no switch, no project row, no process latch is an input:
//   a device with ray query            -> traces, no reason, not refused;
//   the headless NULL render system    -> does not trace, "headless", NOT refused (it renders nothing: the API dump and
//                                         the CPU rows run there);
//   a rendering device without it      -> does not trace, REFUSED with the one sentence the user is told at start-up.
#include <cstdio>
#include <cstring>
#include "RayPredicate.h"

using namespace jahshaka::engine::detail;
static int gFail = 0;
static void check(bool ok, const char *what) { std::printf("%s: %s\n", ok ? "ok" : "FAIL", what); if (!ok) ++gFail; }

int main()
{
    const RayQueryAnswer rays = rayQueryAnswer(false, true);
    const RayQueryAnswer headless = rayQueryAnswer(true, false);
    const RayQueryAnswer headlessAsked = rayQueryAnswer(true, true);
    const RayQueryAnswer none = rayQueryAnswer(false, false);
    std::printf("device yes: {%d, '%s', %d}; headless: {%d, '%s', %d}; device no: {%d, '%s', %d}\n", int(rays.available),
                rays.why, int(rays.refused), int(headless.available), headless.why, int(headless.refused),
                int(none.available), none.why, int(none.refused));
    check(rays.available && rays.why[0] == '\0' && !rays.refused, "a device with ray query traces: no reason, not refused");
    check(!headless.available && std::strcmp(headless.why, kRayQueryHeadless) == 0 && !headless.refused &&
              !headlessAsked.available && std::strcmp(headlessAsked.why, kRayQueryHeadless) == 0 && !headlessAsked.refused,
          "the headless NULL engine never traces and is never refused (its why: \"headless\", whatever a device said)");
    check(!none.available && none.refused && std::strcmp(none.why, kRayQueryRefusal) == 0,
          "a rendering device without ray query is REFUSED with the one start-up sentence");
    // THE CONTROL (above zero): the sentence the refusal carries is a real sentence, and it names what is missing
    check(std::strlen(kRayQueryRefusal) > 40 && std::strstr(kRayQueryRefusal, "ray query") != nullptr,
          "the refusal's sentence names Vulkan ray query (the user's one line)");
    if (gFail) std::printf("\nengine.ray_predicate: FAILED (%d)\n", gFail);
    else       std::printf("\nengine.ray_predicate: PASSED\n");
    return gFail ? 1 : 0;
}
