// app.build_progress (SHADER-SYSTEM-1 stage 7.4b-1) - THE VERB app.buildProgress(prev), LIVE: what every notice shows,
// read from the engine's published sets through the one rule (Shaders.h buildProgressRows), each answer handed the one
// before it. A --script run: no render tick between two verbs (app.scriptPolicy 'off'), so app.asyncShaders() and the
// verb read ONE published frame between two editor.frame calls. THE LAWS:
//   (1) CONTROL AT REST: a settled scene's answer holds no set;
//   (0) THE PRECONDITION, CHECKED FIRST (the lead's ruling R1): none of the K permutations was in the cache this run
//       booted on. A cached permutation is never requested, so the batch's total of new requests is K exactly when none
//       was; fewer is a named FAIL ("the row's permutations are already cached: <how many>"), never a pass or a vacuous
//       red. The row is NEVER PROMOTED (NO_PROMOTE in its registration): a green run's cache stays in its home;
//   (2) K = 8 new material permutations applied before ONE frame open a Materials batch on the background compiler.
//       Every permutation is its own PROPERTY SET (the permutation key is properties + pieces, never a per-run value):
//       the workflow {Specular, Specular (Fresnel)} x the separate (per-channel) Fresnel {off, on} x receive shadows
//       {on, off} = 8, each a Pbs property (specular / fresnel_workflow; fresnel_scalar, set by a separate Fresnel or
//       the metallic workflow alone; receive_shadows: fork Components/Hlms/Pbs/src/OgreHlmsPbs.cpp:808-820).
//       THE PROPERTY THAT MAKES THEM THIS ROW's: a non-metallic workflow - no other app row sets one (a grep of tests/
//       for `workflow:`: this row and its open_dialog twin only), so no other row's promoted cache holds one. (Not
//       the BRDF family: one lighting model, every datablock PbsBrdf::Default - source.one_lighting_model; a separate
//       Fresnel only in a non-metallic workflow: engine/src/OgreMaterials.cpp:109-130.) Each material.set is checked:
//       a refused key would merge two permutations;
//   (3) THE NEVER-ZERO LAW: every answer whose Materials set reads inFlight > 0 shows a Materials row with remaining >= 1;
//   (4) NOT VACUOUS (CODING_RULES § 6, the lead's ruling): at least one answer read inFlight > 0, inside the BOUND;
//   (5) the batch's fraction landed / total never falls answer to answer;
//   (6) gone ONE answer after done: the answer after the one showing the batch done holds no Materials row.
// THE BOUND: kFrames = 300 frames for the batch to land and close - K jobs over the service's two threads at rest
// (core/threadbudget.h) are 4 jobs a thread; 300 frames leave each 75 frames, and the intake closes two quiet publishes
// after the last request (BuildSets.h kQuietFramesToClose).
var failures = 0;
function check(cond, msg) {
    if (cond) console.log("ok:   " + msg);
    else { console.log("FAIL: " + msg); ++failures; }
}
var K = 8, kFrames = 300;
function materialsRow(p, batch) {
    for (var i = 0; i < p.sets.length; ++i)
        if (p.sets[i].name === "Materials" && p.sets[i].batch === batch) return p.sets[i];
    return null;
}
function materialsInFlight() {
    var sets = app.asyncShaders().sets || [];
    for (var i = 0; i < sets.length; ++i)
        if (sets[i].name === "Materials") return sets[i].batches[0].inFlight;
    return 0;
}

app.setAsyncShaders(true);   // a scripted run starts synchronous: no batch opens on the service
project.create("build progress", { template: "basic" });
editor.frame(60);
app.waitForAsyncShaders();
// (1) the control: settled (a set that just finished shows done once, then goes): bounded
var p = app.buildProgress(), restFrames = 0;
while (p.sets.length > 0 && restFrames < kFrames) { editor.frame(1); ++restFrames; p = app.buildProgress(p); }
check(p.sets.length === 0, "(1) CONTROL at rest: no set (" + p.sets.length + " rows after " + restFrames + " frames)");

// (2) K new permutations before one frame
var spheres = scene.addPrimitive("sphere", { position: [0, 1, 0], count: K });
var workflows = ["Specular", "Specular (Fresnel)"], setRefused = [];
for (var k = 0; k < K; ++k)
    if (!material.set(spheres[k], { baseColor: "#8090a0", separateFresnel: (k & 1) ? true : false,
                                    receiveShadows: (k & 2) ? false : true, workflow: workflows[k >> 2] }))
        setRefused.push(k + ": " + app.lastError());
check(setRefused.length === 0, "(2) every permutation's material.set was taken (" + setRefused.join("; ") + ")");
var batchTotal = 0;
var seen = false, inFlightAnswers = 0, neverZero = true, fractionHeld = true, lastFraction = -1;
var doneAt = -1, goneAfterDone = false, frames = 0;
for (; frames < kFrames; ++frames) {
    editor.frame(1);
    var inFlight = materialsInFlight();
    p = app.buildProgress(p);
    var r = materialsRow(p, 0);
    if (doneAt >= 0) { goneAfterDone = (r === null); break; }
    if (r) {
        seen = true;
        var f = r.total > 0 ? r.landed / r.total : 0;
        if (f < lastFraction) fractionHeld = false;
        lastFraction = f;
        batchTotal = r.total;
        if (r.remaining === 0 && !r.intakeOpen) doneAt = frames;
    }
    if (inFlight > 0) {
        ++inFlightAnswers;
        if (!r || r.remaining < 1) neverZero = false;
    }
}
if (batchTotal < K) {
    console.log("FAIL: (0) the row's permutations are already cached: " + (K - batchTotal) + " of " + K + " (the batch " +
                "requested " + batchTotal + ") - the cache this run booted on holds them; nothing else is judged");
    console.log("app.build_progress: FAILED (" + (failures + 1) + ")");
    throw new Error("the row's permutations are already cached");
}
check(batchTotal === K, "(0) none of the K permutations was cached: the batch requested " + batchTotal + " (K = " + K + ")");
check(seen, "(2) a Materials batch appeared");
check(neverZero, "(3) every answer with Materials work in flight showed remaining >= 1");
check(inFlightAnswers >= 1, "(4) NOT VACUOUS: " + inFlightAnswers + " answer(s) read inFlight > 0 (>= 1)");
check(fractionHeld, "(5) the batch's fraction never fell (last " + lastFraction + ")");
check(doneAt >= 0 && goneAfterDone, "(6) shown done at frame " + doneAt + ", gone the answer after (bound " + kFrames + ")");
console.log(failures ? "app.build_progress: FAILED (" + failures + ")" : "app.build_progress: PASSED");
if (failures) throw new Error(failures + " assertion(s) failed");
