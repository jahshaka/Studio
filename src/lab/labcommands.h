// jahlab — THE COMMAND SURFACE (LAB-1 stage 1; API-first: the script grammar IS the lab's API).
//
// ONE parser serves three sources: the keys (each key is a fixed command LINE, keyLine below, handed to the same
// parser), `--script <file>` (one line per command, run after the load) and stdin (the same lines, for an agent
// driving a live lab). Nothing else changes the lab's state: a key never calls a setter of its own. `--help` and F1
// print the table this file holds, so the help cannot drift from the grammar.
#pragma once

#include <functional>
#include <string>
#include <vector>

namespace lab {

/// One parsed command: the verb and its words, plus the line it came from.
struct Command
{
    std::string verb;
    std::vector<std::string> args;
    std::string line;
    std::string source;   ///< "key", "script", "stdin" or "flag" — said in the log, never consulted
};

/// One verb of the grammar: its name, its argument shape (words after the verb) and what it does.
struct VerbDoc
{
    const char *verb = nullptr;
    const char *usage = nullptr;   ///< the line's shape, e.g. "view triangles|levels|density|objects|buckets|off|next"
    int minArgs = 0, maxArgs = 0;
    const char *what = nullptr;
};
const std::vector<VerbDoc> &verbs();

/// The key table: a key (X keysym name) -> the command line it runs. Empty = not a command key.
std::string keyLine(const std::string &key);
/// Every command key and its line, in table order (F1's help and --help print it).
const std::vector<std::pair<std::string, std::string>> &keyTable();

/// THE BUTTON STRIP (LAB-SCRIPTS-1 stage 2): a strip of kStripHeight pixels above the window's picture whose buttons
/// are command LINES through the one parser, exactly as a key (Run = `js run`, Load = `js next`, Clear = `js clear`).
/// A button covers x in [x0, x1) and the strip's whole height, y in [0, kStripHeight).
constexpr int kStripHeight = 24;
struct StripButton { const char *label = nullptr; const char *line = nullptr; int x0 = 0, x1 = 0; };
const std::vector<StripButton> &stripButtons();
/// The line of the button at strip pixel (x, y): empty between the buttons and outside the strip.
std::string stripHit(int x, int y);
/// Where the strip's text (the script and its state) begins, past the last button.
constexpr int kStripTextX = 212;

/// Parses one line. Blank lines and `#` comments answer false with an EMPTY error (nothing to run); an unknown verb
/// or a wrong argument count answers false with the reason.
bool parse(const std::string &line, Command &out, std::string &error);

/// THE SKY VERB's VALUE (`sky brightness|rayleigh <v>`): a plain decimal in the document's range 0..10 (both dials',
/// Scene::clampSkyRealistic), refused outside it (never clamped) - the one rule the session applies, held by lab.sky_verb
/// (tests/lab/test_lab_sky_verb.cpp).
bool parseSkyDial(const std::string &word, float &out, std::string &error);

/// THE ROUTES VERB (`routes <words>`, the lab's route declaration - URGENT #146's for jahlab rows; PHOTON-7-9A): the
/// declared set, its text and its judgement against a frame's own record - the same law as enginetest::requireRoutes
/// (tests/support/enginetesthelpers.h): the chain's two routes and the pause EXACT, a declared product (field, cards,
/// store) live by the kRouteProductFrames-th frame after the declaration (a product still coming answers Wait). Held by
/// lab.routes_verb (tests/lab/test_lab_routes_verb.cpp).
struct RouteSet { bool gather = false, reflection = false, field = false, cards = false, store = false,
                  paused = false; };
enum class RouteVerdict { Match, Wait, Mismatch };
constexpr int kRouteProductFrames = 16;   ///< enginetest::kRouteProductFrames' (the store's first voxelisation, the field's pass)
bool parseRoutes(const std::vector<std::string> &words, RouteSet &out, std::string &error);
std::string routesText(const RouteSet &r);
RouteVerdict judgeRoutes(const RouteSet &declared, const RouteSet &actual, int frame);

/// THE UNTIL VERB (`until <status key> >=|== <number> <bound frames>`; LAB-UNTIL): a wait on ONE published field
/// where `rest`'s whole predicate is broader than a row's law. The field is read from the `status` verb's own JSON line
/// (a dotted key: `reflect.restFrames`, `gi.gather.restFrames`) - no second reader. Held by lab.until_verb
/// (tests/lab/test_lab_until_verb.cpp).
struct UntilWait { std::string key; bool equal = false; double value = 0.0; int bound = 1; };
enum class UntilVerdict { Met, Bound, NoNumber };
struct UntilResult { UntilVerdict verdict = UntilVerdict::Bound; int frames = 0; double last = 0.0; };
bool parseUntil(const std::vector<std::string> &words, UntilWait &out, std::string &error);
/// The number at a dotted key of a status JSON line: false where the path names no number.
bool statusNumber(const std::string &json, const std::string &key, double &out);
/// THE WAIT: `step` draws one frame (false: the lab is quitting), then the key is read from `status()`; it returns on
/// the first frame whose status satisfies the comparison, or after `bound` frames, or at a status with no number at the
/// key (NoNumber) - at least one frame, so a status published before a change never answers for the frame after it.
UntilResult runUntil(const UntilWait &w, const std::function<bool()> &step, const std::function<std::string()> &status);

/// THE REFEREE's VERB (`reference take|compare|region ...`; PHOTON-REBUILD S0 a5): its three modes' words, parsed once
/// here (labreference.cpp runs them). Defaults: se 0.5 codes, cap 1024 batches, eye left, term whole, the whole picture,
/// a live region's 32 batches (even: the two halves). Held by lab.reference_verb (tests/lab/test_lab_reference_verb.cpp).
enum class ReferenceMode { Take, Compare, Region };
struct ReferenceCommand {
    ReferenceMode mode = ReferenceMode::Take;
    std::string file;
    double se = 0.5;
    unsigned cap = 1024;
    unsigned paths = 64;   ///< a take's paths a pixel a batch (ReferenceQuestion::samplesPerBatch): the hit floor's lever
    std::string eye = "left";
    std::string term = "whole";
    bool hasRegion = false;
    unsigned region[4] = { 0, 0, 0, 0 };   ///< x0, y0, x1, y1: [x0, x1) x [y0, y1)
    bool self = false;
    unsigned batches = 32;
};
bool parseReference(const std::vector<std::string> &words, ReferenceCommand &out, std::string &error);
/// The terms by name, in ReferenceTerm's order (jahshaka/engine/Reference.h).
const std::vector<std::string> &referenceTermNames();

/// The whole help text: the keys, the verbs and the flags.
std::string helpText();

/// The Atom view names in the engine's AtomView order (Overlay.h: Off, Triangles, Levels, Buckets, Objects, Density).
const std::vector<std::string> &atomViewNames();
/// The tier names in worldmodes::Mode order (Low, Medium, High, Epic).
const std::vector<std::string> &tierNames();

}   // namespace lab
