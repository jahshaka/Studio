// engine.build_progress_rule (SHADER-SYSTEM-1 stage 7.4b-1; CPU, no engine) - THE NOTICE's ROWS, the one rule every reader
// calls (jahshaka/engine/Shaders.h buildProgressRows: app.buildProgress, the open's dialog, the toast, jahlab's lines). The
// published sets fed as a recorded sequence, each answer handed the previous one as its `prev`; the laws:
//   (1) hidden at zero work: four named sets that never worked give no row;
//   (2) THE NEVER-ZERO LAW: a batch whose total is still 0 while its job is queued (inFlight 1, the ray set's case: its
//       pipelines are in flight before the build's join) reads remaining >= 1, and every answer of the sequence whose
//       batch has inFlight > 0 reads remaining >= 1 (RED with remaining = total - landed);
//   (3) a batch whole (landed == total) with its intake still open is shown, remaining 0, not done;
//   (4) THE OMIT RULE: the set with nothing open is shown DONE exactly ONE more answer, then omitted - and it stays
//       omitted (RED with the omit rule removed: the done row shown on every answer);
//   (5) the older batch (batch 1) is shown while it is not done, and never once it is;
//   (6) the CONTROL: the sequence met the never-zero case (an answer with total - landed 0 and inFlight > 0).
#include "jahshaka/engine/Shaders.h"

#include <cstdio>

static int gFailures = 0;
#define CHECK(cond, ...) do { if (cond) { std::printf("ok:   "); std::printf(__VA_ARGS__); std::printf("\n"); } \
    else { std::printf("FAIL: "); std::printf(__VA_ARGS__); std::printf("\n"); ++gFailures; } std::fflush(stdout); } while (0)

using jahshaka::engine::AsyncShaderStats;
using jahshaka::engine::BuildProgressRow;
using jahshaka::engine::buildProgressRows;

static AsyncShaderStats idle()
{
    AsyncShaderStats s;
    const char *names[4] = { "Materials", "Lighting", "Ray tracing", "Textures" };
    for (unsigned i = 0; i < 4; ++i) s.sets[i].name = names[i];
    return s;
}

static const BuildProgressRow *find(const std::vector<BuildProgressRow> &rows, const char *name, unsigned batch)
{
    for (const BuildProgressRow &r : rows)
        if (r.name == name && r.batch == batch) return &r;
    return nullptr;
}

int main()
{
    // (1)
    std::vector<BuildProgressRow> prev = buildProgressRows(idle(), {});
    CHECK(prev.empty(), "(1) four sets with no work: %zu rows (0)", prev.size());

    // THE RECORDED SEQUENCE, the Ray tracing set's batch 0: { landed, total, inFlight, intakeOpen } per publish
    struct Step { unsigned landed, total, inFlight; bool open; };
    const Step seq[] = { { 0, 0, 1, true }, { 0, 2, 2, true }, { 1, 2, 2, true }, { 2, 2, 1, true }, { 2, 2, 0, true },
                         { 2, 2, 0, false }, { 2, 2, 0, false }, { 2, 2, 0, false } };
    bool neverZero = true, caseMet = false, wholeOpenShown = false;
    int doneShown = 0, omittedAfter = 0, firstDone = -1;
    for (int i = 0; i < int(sizeof(seq) / sizeof(seq[0])); ++i) {
        AsyncShaderStats s = idle();
        s.sets[2].batches[0] = { seq[i].landed, seq[i].total, seq[i].inFlight, seq[i].open };
        const std::vector<BuildProgressRow> rows = buildProgressRows(s, prev);
        const BuildProgressRow *r = find(rows, "Ray tracing", 0);
        if (seq[i].inFlight > 0) {
            neverZero = neverZero && r && r->remaining >= 1;
            caseMet = caseMet || seq[i].total == seq[i].landed;
        }
        if (seq[i].open && seq[i].inFlight == 0)
            wholeOpenShown = r && r->remaining == 0 && !r->done();
        if (!seq[i].open) {
            if (firstDone < 0) firstDone = i;
            if (r && r->done()) ++doneShown;
            else if (!r && rows.empty()) ++omittedAfter;
        }
        if (i == 0) CHECK(r && r->remaining >= 1, "(2) total 0 while the job is queued: remaining %u (>= 1)", r ? r->remaining : 0u);
        prev = rows;
    }
    CHECK(neverZero, "(2) every answer with work in flight read remaining >= 1");
    CHECK(wholeOpenShown, "(3) the batch whole with its intake open: shown, remaining 0, not done");
    CHECK(doneShown == 1 && omittedAfter == 2, "(4) nothing open: shown done %d answer(s) (1), then omitted %d (2)", doneShown, omittedAfter);

    // (5) batch 1 working beside a new batch 0 (inFlight is the SET's, carried on both: BuildSets.h): both shown; the set
    // done: its one more answer is batch 0's alone
    AsyncShaderStats s = idle();
    s.sets[0].batches[1] = { 1, 3, 2, false };
    s.sets[0].batches[0] = { 0, 1, 2, true };
    std::vector<BuildProgressRow> rows = buildProgressRows(s, {});
    const bool bothShown = find(rows, "Materials", 0) && find(rows, "Materials", 1) && find(rows, "Materials", 1)->remaining == 2;
    s.sets[0].batches[1] = { 3, 3, 0, false };
    s.sets[0].batches[0] = { 1, 1, 0, false };
    rows = buildProgressRows(s, rows);
    CHECK(bothShown && rows.size() == 1 && find(rows, "Materials", 0) && find(rows, "Materials", 0)->done(),
          "(5) the older batch shown while not done (remaining 2); the set done: batch 0's done row alone (%zu rows)", rows.size());
    CHECK(caseMet, "(6) CONTROL: the never-zero case met (a batch whole with work in flight)");
    if (gFailures) std::printf("\nengine.build_progress_rule: FAILED (%d)\n", gFailures);
    else std::printf("\nengine.build_progress_rule: PASSED\n");
    return gFailures ? 1 : 0;
}
