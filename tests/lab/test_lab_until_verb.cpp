// lab.until_verb — THE UNTIL VERB (MIRROR-HANDOVER; src/lab/labcommands.h parseUntil / statusNumber / runUntil).
// CPU: the verb's grammar, its read of ONE field of the `status` verb's JSON line, and its wait, driven by a fake frame
// step whose status line carries the field the test scripts frame by frame.
// LAW: (1) `until <key> >=|== <number> <bound>` parses; another operator, a value that is not a number, a bound under 1
// or not whole, or a missing word is refused with its reason. (2) A dotted key reads the number at that path of the
// status line - nested (gi.gather.restFrames), past strings holding braces, quotes and commas, past arrays - and a key
// naming no member, a prefix of a member's name, a bool or an object reads none. (3) The wait steps one frame at least
// and returns ON THE FRAME THE FIELD FIRST SATISFIES the comparison (>= on a rising field; == on a field that passes the
// value and comes back), never earlier or later; past the bound it answers Bound after exactly `bound` frames; a key
// with no number answers NoNumber on its first frame; a quitting lab stops it unmet.
// CONTROL: the waits that answered Met are above zero (a wait that never meets would pass the refusals alone).
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "labcommands.h"

static int gFail = 0;
static void check(bool ok, const std::string &what) { std::printf("%s: %s\n", ok ? "ok" : "FAIL", what.c_str()); if (!ok) ++gFail; }

// a status line of the `status` verb's shape (labsession.cpp statusJson): the field under test at reflect.restFrames,
// a decoy of the same name in gi.gather, and the shapes a reader must step past
static std::string statusLine(double restFrames)
{
    return "{\"lab\":{\"frame\":7,\"file\":\"a \\\"quoted\\\" {name}, [x]\",\"camera\":{\"position\":[1,2,3]}},"
           "\"gi\":{\"atRest\":false,\"gather\":{\"running\":true,\"restFrames\":0},\"cascades\":[{\"res\":64},{\"res\":32}]},"
           "\"probe\":null,\"reflect\":{\"restFrames\":" + std::to_string((long long)restFrames) +
           ",\"held\":false,\"restFramesMax\":999,\"portalTable\":[[0,1,2,3]]}}";
}

int main()
{
    // (1) the grammar
    lab::Command c;
    std::string err;
    check(lab::parse("until reflect.restFrames >= 39 120", c, err) && c.verb == "until" && c.args.size() == 4,
          "`until reflect.restFrames >= 39 120` parses");
    lab::UntilWait w;
    check(lab::parseUntil(c.args, w, err) && w.key == "reflect.restFrames" && !w.equal && w.value == 39.0 && w.bound == 120,
          "its wait: the key, >=, 39, bound 120");
    check(lab::parse("until gi.gather.restFrames == 0 5", c, err) && lab::parseUntil(c.args, w, err) && w.equal,
          "`==` parses");
    for (const char *bad : { "until reflect.restFrames > 39 120", "until reflect.restFrames >= x 120",
                             "until reflect.restFrames >= 39 0", "until reflect.restFrames >= 39 1.5",
                             "until reflect.restFrames >= 39", "until .restFrames >= 39 120" }) {
        const bool refused = !lab::parse(bad, c, err) && !err.empty();
        check(refused, std::string("`") + bad + "` is refused (" + err + ")");
    }
    bool helped = false;
    for (const lab::VerbDoc &v : lab::verbs()) helped = helped || (std::string(v.verb) == "until" && v.minArgs == 4 && v.maxArgs == 4);
    check(helped, "the help lists `until` with its four words");

    // (2) the read
    const std::string s = statusLine(17);
    double v = -1;
    const bool read17 = lab::statusNumber(s, "reflect.restFrames", v);
    check(read17 && v == 17.0, "reflect.restFrames reads 17 (" + std::to_string(v) + ")");
    check(lab::statusNumber(s, "gi.gather.restFrames", v) && v == 0.0, "gi.gather.restFrames reads its own 0");
    check(lab::statusNumber(s, "lab.frame", v) && v == 7.0, "lab.frame reads 7");
    check(!lab::statusNumber(s, "reflect.restFrame", v), "a prefix of a member's name reads none");
    check(!lab::statusNumber(s, "reflect.nothing", v), "a missing member reads none");
    check(!lab::statusNumber(s, "reflect.held", v), "a bool reads none");
    check(!lab::statusNumber(s, "gi.gather", v), "an object reads none");
    check(!lab::statusNumber(s, "probe.frame", v), "a member of null reads none");

    // (3) the wait: the field the fake status carries on each frame stepped
    int met = 0;
    const auto wait = [&](const std::vector<double> &field, const std::string &line, bool quitAt3 = false) {
        lab::Command cc;
        std::string e;
        lab::UntilWait uw;
        lab::parse(line, cc, e);
        lab::parseUntil(cc.args, uw, e);
        int frame = 0;
        const lab::UntilResult r = lab::runUntil(
            uw, [&] { if (quitAt3 && frame == 3) return false; ++frame; return true; },
            [&] { return statusLine(field[size_t(std::min<int>(frame, int(field.size())) - 1)]); });
        if (r.verdict == lab::UntilVerdict::Met) ++met;
        return r;
    };
    lab::UntilResult r = wait({ 0, 5, 20, 38, 39, 40, 41 }, "until reflect.restFrames >= 39 120");
    check(r.verdict == lab::UntilVerdict::Met && r.frames == 5 && r.last == 39.0,
          ">= returns on the frame the field first reaches 39: frame 5 (" + std::to_string(r.frames) + ")");
    r = wait({ 1, 2, 4, 3, 3 }, "until reflect.restFrames == 3 120");
    check(r.verdict == lab::UntilVerdict::Met && r.frames == 4,
          "== passes 4 by and returns on the frame the field is 3: frame 4 (" + std::to_string(r.frames) + ")");
    r = wait({ 50 }, "until reflect.restFrames >= 39 120");
    check(r.verdict == lab::UntilVerdict::Met && r.frames == 1, "a field already past the value still steps one frame");
    r = wait({ 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, "until reflect.restFrames >= 39 10");
    check(r.verdict == lab::UntilVerdict::Bound && r.frames == 10 && r.last == 9.0,
          "never met: Bound after exactly the bound's 10 frames (" + std::to_string(r.frames) + ", last " +
              std::to_string(r.last) + ")");
    r = wait({ 0, 40 }, "until reflect.restFrames >= 39 1");
    check(r.verdict == lab::UntilVerdict::Bound && r.frames == 1, "bound 1: one frame, unmet");
    r = wait({ 0 }, "until reflect.nothing >= 1 50");
    check(r.verdict == lab::UntilVerdict::NoNumber && r.frames == 1, "a key with no number: NoNumber on its first frame");
    r = wait({ 0, 0, 0, 0, 40 }, "until reflect.restFrames >= 39 50", true);
    check(r.verdict == lab::UntilVerdict::Bound && r.frames == 3, "a quitting lab stops the wait unmet at frame 3");
    check(met > 0, "control: the waits that met are above zero (" + std::to_string(met) + ")");
    std::printf("%s\n", gFail ? ("lab.until_verb: FAILED (" + std::to_string(gFail) + ")").c_str() : "lab.until_verb: PASSED");
    return gFail ? 1 : 0;
}
