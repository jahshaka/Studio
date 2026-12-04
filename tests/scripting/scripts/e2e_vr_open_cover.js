// vr.open_cover — THE HEADSET: LOAD, THEN SWAP (SHADER-SYSTEM-1 stage 7.6; the WAVE 2 ruling: no session outlives an
// open, the session begins at the open's step start, covered until THE REVEAL; the lead's ruling 2026-11-29: an open
// that ends a live session begins it again for the same host). Through tests/vr/run_vr_app.sh: the app with --vr and
// Monado's SIMULATED headset on the NULL compositor in a private runtime dir - what the runtime DISPLAYS is not read
// (no compositor): the session's own counts are (vr.state(): frames = xrEndFrame calls, rendered = frames that drew
// the eyes, framesCovered = frames the runtime asked a picture of and the cover ended with no layer).
// THE WORLDS (tests/vr/open_cover.sh's second launch): A = the "empty" template (the session's control), B =
// project.open_dialog's fixture archive (the basic world with K = 8 material permutations), imported into a home whose
// cache never built them: the open's step lasts while they build on the service, past the session's start - NOT
// VACUOUS below. The background compile policy is ON (app.setAsyncShaders(true): a scripted run starts synchronous).
// THE LAWS:
//   CONTROL: a session on A with no open draws the eyes on every frame the runtime asks a picture of
//            (rendered moves, framesCovered stays 0 over the control's frames);
//   (1) THE SESSION ENDS WITH A AND BEGINS AT B's STEP START: before the reveal a poll sees a session active again,
//       its counts a new session's (frames below the control's), with at least one covered frame;
//   (2) UNDER THE COVER NO EYE IS DRAWN: at every poll before the reveal the new session's rendered is 0;
//   (3) THE CADENCE IS UNBROKEN: every frame the runtime asked a picture of before the reveal was a covered one and
//       every one after it drew - over the cover frames - framesCovered moves exactly with frames once the runtime
//       first asked (frames - framesCovered constant), and over the frames after the reveal rendered moves exactly
//       with frames; the cover never stops after the reveal (framesCovered unmoved from the first poll after it);
//   (4) NO FRAME COMPILES A SHADER (the eyes' set builds on the service): app.asyncShaders().graphicsCompiledInFrame
//       unmoved from before the open through the eyes' frames after the reveal - NOT VACUOUS: the service completed
//       builds over the same span (B's permutations).
// H3 (spec 7.6's first step, re-specified by the preflight): printed, never a bar - the headset frames and the
// runtime's seconds (displayTimeNs) from the session's begin at the step start to THE REVEAL, the open's end
// (predicate or bound), and the frames after the reveal until the service has nothing in flight.
// RED with the cover removed (vrSessionSetLoadCover a no-op): (2) and (3), the eyes drawn under the cover.
var failures = 0;
function ok(cond, msg) {
    if (cond) console.log("ok:   " + msg);
    else { console.log("FAIL: " + msg); ++failures; }
}
var J = JSON.stringify;
function frames(n) { for (var i = 0; i < n; ++i) editor.frame(1); }

var imported = project.importArchive("open_dialog.zip");
var gB = imported ? imported.guid : "";
ok(!!gB, "world B (the fixture's archive) was imported (" + (gB || app.lastError()) + ")");
var gA = project.create("vr open cover A " + Date.now(), { template: "empty" });
ok(!!gA, "world A (the empty template) is the open world (" + gA + ")");
if (app.columns().space !== "editor") app.space("editor");
app.setAsyncShaders(true);
frames(10);

// ---- CONTROL: a session on A, no open ---------------------------------------------------------------------------
ok(vr.begin({ mirror: "left" }) === true, "the preview began on A: " + app.lastError());
var c0 = vr.state(), waited = 0;
while (c0.rendered === 0 && ++waited < 200) { frames(1); c0 = vr.state(); }
frames(30);
var c1 = vr.state();
ok(c1.rendered - c0.rendered > 0 && c1.framesCovered === 0, "CONTROL: with no open the eyes drew on every frame ("
   + (c1.rendered - c0.rendered) + " drawn over " + (c1.frames - c0.frames) + " frames, " + c1.framesCovered + " covered)");
ok(c1.frames - c0.frames === c1.rendered - c0.rendered, "CONTROL: every frame of the running session drew ("
   + (c1.frames - c0.frames) + " frames, " + (c1.rendered - c0.rendered) + " drawn)");

// ---- THE OPEN OF B, IN PLACE, WITH THE WEARER IN THE HEADSET ----------------------------------------------------
var shaders0 = app.asyncShaders();
ok(project.openAsync(gB) === true, "project.openAsync started the open of B in place");
var polls = 0, gone = false, sawNew = null, drawnUnder = 0, last = null, steady = null, cadenceBroken = 0;
while (project.openState() === "opening" && ++polls < 200000) {
    // THE SESSION FIRST, THEN THE OPEN (REDS-C6): the script runs beside the UI thread, which may reveal and draw a frame
    // between two verbs. The host publishes the open's end BEFORE the cover drops (ProjectRunner::openStepTurn sets it,
    // then stageReveal -> endSceneLoad lifts the cover), so a session read BEFORE an end still "" was read under the
    // cover; read after it (the old order), a reveal and its first drawn frame between the two reads were judged under
    // the cover (1 poll in 3 runs; 2 in 3 with 30 ms between the reads, 0 in 3 in this order).
    var v = vr.state(), s = app.openStats();
    if (s.end !== "") break;   // revealed: the reads after the loop are the reveal's
    if (!v.active) { gone = true; continue; }   // A's session ended with A (the teardown)
    if (!gone) continue;                        // still A's
    if (!sawNew) sawNew = { poll: polls, frames: v.frames, covered: v.framesCovered };
    if (v.rendered !== 0) ++drawnUnder;
    // (3) once the runtime asked a picture (one covered frame), every frame after it is covered
    if (v.framesCovered > 0) {
        if (steady === null) steady = v.frames - v.framesCovered;
        else if (v.frames - v.framesCovered !== steady) ++cadenceBroken;
    }
    last = v;
}
var atReveal = vr.state(), end = app.openStats().end;
console.log("info: the reveal by " + J(end) + " at poll " + polls + "; the session at it " + J({ frames: atReveal.frames,
    rendered: atReveal.rendered, covered: atReveal.framesCovered, missed: atReveal.missedDisplayPeriods }));
ok(!!sawNew && !!last && last.framesCovered >= 1, "(1) the session began again at B's step start, covered ("
   + J(sawNew) + "; the last poll before the reveal " + J(last ? { frames: last.frames, covered: last.framesCovered } : null) + ")");
ok(!!last && drawnUnder === 0, "(2) under the cover no eye was drawn (" + drawnUnder + " polls saw the eyes drawn)");
ok(steady !== null && cadenceBroken === 0, "(3) every frame the runtime asked a picture of before the reveal was "
   + "covered (" + cadenceBroken + " polls broke it; frames - covered = " + steady + ")");

// ---- AFTER THE REVEAL: THE EYES ARE THE WORLD's ------------------------------------------------------------------
while (project.openState() === "opening" && ++polls < 200000) editor.viewportState();
var r0 = vr.state();
frames(30);
var r1 = vr.state();
ok(r1.active && r1.rendered - r0.rendered > 0 && r1.framesCovered === r0.framesCovered,
   "(3) after the reveal the eyes drew and the cover never came back (" + (r1.rendered - r0.rendered) + " drawn, covered "
   + r0.framesCovered + " -> " + r1.framesCovered + ")");
ok(r1.frames - r0.frames === r1.rendered - r0.rendered, "(3) after the reveal every frame drew ("
   + (r1.frames - r0.frames) + " frames, " + (r1.rendered - r0.rendered) + " drawn)");
var settle = 0, sh = app.asyncShaders();
while (sh.pending > 0 && ++settle < 600) { frames(1); sh = app.asyncShaders(); }
var shaders1 = app.asyncShaders(), r2 = vr.state();
var inFrame = shaders1.graphicsCompiledInFrame - shaders0.graphicsCompiledInFrame;
var onService = shaders1.completed - shaders0.completed;
ok(inFrame === 0 && onService > 0, "(4) no frame compiled a shader through the open and the eyes' frames after it ("
   + inFrame + " in a frame, " + onService + " built on the service)");
ok(settle < 600, "the service drained within its bound (" + settle + " frames after the reveal's 30)");

// ---- H3: the numbers, never a bar ---------------------------------------------------------------------------------
var hz = r2.refreshHz > 0 ? r2.refreshHz : 0;
var sec = hz > 0 ? atReveal.frames / hz : -1;   // at the runtime's own period (the missed periods printed beside it)
console.log("H3: the session's begin at the step start to THE REVEAL (" + end + "): " + atReveal.frames + " headset frames ("
   + atReveal.framesCovered + " covered), " + sec.toFixed(3) + " s at the runtime's " + hz.toFixed(1)
   + " Hz; after the reveal " + (30 + settle) + " frames until the service had nothing pending; missed display periods "
   + r2.missedDisplayPeriods);

ok(vr.end() === true, "the session ended");
if (failures) throw new Error("vr.open_cover: FAILED (" + failures + ")");
console.log("vr.open_cover: PASSED");
