// app.build_progress (SHADER-SYSTEM-1 stage 7.4b-1) - THE VERB app.buildProgress(prev), LIVE: what every notice shows,
// read from the engine's published sets through the one rule (Shaders.h buildProgressRows), each answer handed the one
// before it. A --script run: no render tick between two verbs (app.scriptPolicy 'off'), so app.asyncShaders() and the
// verb read ONE published frame between two editor.frame calls. THE LAWS:
//   (1) CONTROL AT REST: a settled scene's answer holds no set;
//   (2) K = 12 new material permutations (four toggles: clear coat, anisotropy, emission, the Fresnel colour; every
//       combination its own permutation) applied before ONE frame open a Materials batch on the background compiler;
//   (3) THE NEVER-ZERO LAW: every answer whose Materials set reads inFlight > 0 shows a Materials row with remaining >= 1;
//   (4) NOT VACUOUS (CODING_RULES § 6, the lead's ruling): at least one answer read inFlight > 0, inside the BOUND;
//   (5) the batch's fraction landed / total never falls answer to answer;
//   (6) gone ONE answer after done: the answer after the one showing the batch done holds no Materials row.
// THE BOUND: kFrames = 300 frames for the batch to land and close - K jobs over the service's two threads at rest
// (core/threadbudget.h) are 6 jobs a thread; 300 frames leave each 50 frames, and the intake closes two quiet publishes
// after the last request (BuildSets.h kQuietFramesToClose).
var failures = 0;
function check(cond, msg) {
    if (cond) console.log("ok:   " + msg);
    else { console.log("FAIL: " + msg); ++failures; }
}
var K = 12, kFrames = 300;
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
for (var k = 1; k <= K; ++k)
    material.set(spheres[k - 1], { baseColor: "#8090a0", clearCoat: (k & 1) ? 0.6 : 0.0, anisotropy: (k & 2) ? 0.5 : 0.0,
                                   emissiveIntensity: (k & 4) ? 2.0 : 0.0, useFresnelColor: (k & 8) ? true : false });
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
        if (r.remaining === 0 && !r.intakeOpen) doneAt = frames;
    }
    if (inFlight > 0) {
        ++inFlightAnswers;
        if (!r || r.remaining < 1) neverZero = false;
    }
}
check(seen, "(2) a Materials batch appeared");
check(neverZero, "(3) every answer with Materials work in flight showed remaining >= 1");
check(inFlightAnswers >= 1, "(4) NOT VACUOUS: " + inFlightAnswers + " answer(s) read inFlight > 0 (>= 1)");
check(fractionHeld, "(5) the batch's fraction never fell (last " + lastFraction + ")");
check(doneAt >= 0 && goneAfterDone, "(6) shown done at frame " + doneAt + ", gone the answer after (bound " + kFrames + ")");
console.log(failures ? "app.build_progress: FAILED (" + failures + ")" : "app.build_progress: PASSED");
if (failures) throw new Error(failures + " assertion(s) failed");
