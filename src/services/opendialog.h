#ifndef OPENDIALOG_H
#define OPENDIALOG_H

// THE OPEN's ONE BLOCKING DIALOG (SHADER-SYSTEM-1 stage 7.3): THE REVEAL and THE BAR, the two pure rules an
// interactive open (project.openAsync, a desktop tile, an import's open, a create; the Editor and the Player alike)
// runs its dialog on (ProjectRunner's step slice).
//
// THE REVEAL: the open's step ends when THE SET HAS LANDED (services/openset.h) OR at THE BOUND - kBoundMs on the
// dialog's own UI clock since the step's start (the owner's number) - whichever comes first. At it the black cover
// drops, the dialog closes and the Player plays; after a bound what still builds streams behind the notice
// (app.buildProgress).
//
// THE BAR: the open's slices fill 0 -> kSlicesTop; the step fills kSlicesTop -> 100 by the Materials set's newest
// batch as app.buildProgress() shows it (jahshaka::engine::buildProgressRows: its remaining never reads 0 while the
// set's work is in flight). While that batch's intake is open the bar is HELD ("Preparing shaders - N requested");
// it never goes back (a later batch, a slice's lower start) and never reads 100 while work remains.
//
// Header-only and pure: no Qt, no engine - the CPU rows (project.reveal_rule, project.open_bar_rule) feed it an
// injected clock and recorded sequences.

#include <algorithm>

namespace opendialog {

/// THE BOUND, ms on the dialog's UI clock (the owner's number, 2026-11-29; the lead's to tune at the first smoke).
constexpr long long kBoundMs = 5000;

/// Why an open revealed: not yet, its set landed, or the bound.
enum class End { None, Predicate, Bound };
inline const char *endName(End e) { return e == End::Predicate ? "predicate" : e == End::Bound ? "bound" : ""; }

/// The UI clock: a monotonic millisecond clock behind a function pointer (the app's reads the clock QElapsedTimer
/// reads; a row hands in its own).
using Clock = long long (*)();

/// THE OPEN's CLOCK and the reveal rule over it.
struct OpenClock {
    Clock clock = nullptr;
    long long startMs = 0;
    /// The bound in force (kBoundMs unless app.openBound, a development build's tuning, set another).
    long long boundMs = kBoundMs;
    /// The step's start: the bound counts from here.
    void start() { startMs = clock(); }
    /// Once a turn, over the frame the turn just read: the predicate first (a set that lands on the bound's own turn
    /// is the predicate's reveal), then the bound.
    End decide(bool landed) const
    {
        if (landed) return End::Predicate;
        return clock() - startMs >= boundMs ? End::Bound : End::None;
    }
};

/// The bar's top for the slices; the step owns the rest.
constexpr int kSlicesTop = 80;

/// The Materials set's newest batch as the step reads it (its buildProgressRows row; `shown` = the set has one).
struct Materials {
    bool shown = false;
    unsigned total = 0;
    unsigned remaining = 0;
    bool intakeOpen = false;
};

/// The batch is still taking requests, or there is none yet: the bar holds and the line says what was requested.
inline bool preparing(const Materials &m) { return !m.shown || m.intakeOpen || m.total == 0; }

/// A slice's percent: never back, never past kSlicesTop.
inline int slicePercent(int shown, int percent) { return std::max(shown, std::min(percent, kSlicesTop)); }

/// A step turn's percent: held at what is shown (at least kSlicesTop) while preparing; then kSlicesTop + the batch's
/// done share of the rest, under 100 while any of it remains; never back.
inline int stepPercent(int shown, const Materials &m)
{
    int p = kSlicesTop;
    if (!preparing(m)) {
        const unsigned done = m.total - std::min(m.remaining, m.total);
        p = kSlicesTop + int(static_cast<unsigned long long>(100 - kSlicesTop) * done / m.total);
        if (m.remaining > 0) p = std::min(p, 99);
    }
    return std::max(shown, p);
}

/// What an open's dialog last showed, as app.openStats() reports it: why it revealed (None while the open runs, and
/// for a blocking open, which has no step), the bar, and the Materials batch's remaining beside its work in flight as
/// the same published frame said it (0 outside the step).
struct State {
    End end = End::None;
    int percent = 0;
    unsigned remaining = 0;
    unsigned inFlight = 0;
};

}   // namespace opendialog

#endif   // OPENDIALOG_H
