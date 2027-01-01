// shader.async_after_open (ASYNC-SHADERS-1): after a project is open, a new material and a
// tier change compile in the BACKGROUND — no shader compiles on the UI thread, the objects
// waiting for theirs draw the grey placeholder, the pending count (app.asyncShaders) rises and
// falls back to 0, and the settled picture is the warm run's. Driven twice by
// test_async_after_open.cpp: a cold launch, then a warm one (the reference picture).
// OUTDIR is prepended by the driver.
function st() { return app.asyncShaders(); }
function live() { return app.shaderCache().liveCompiles; }
// THE TWO FRAME SETS' NEWEST BATCHES (sets[0] Materials, sets[1] Lighting) summed: a phase's change asks either
function frameSets(s) {
    var o = { landed: 0, total: 0, inFlight: 0, intakeOpen: false };
    for (var i = 0; i < 2; ++i) {
        var b = s.sets[i].batches[0];
        o.landed += b.landed; o.total += b.total; o.inFlight += b.inFlight;
        o.intakeOpen = o.intakeOpen || b.intakeOpen;
    }
    return o;
}
var r = { phases: [], frames: [] };
r.startup = app.shaderCache();   // what the startup build compiled (0 when the seed served it: the driver reads it)
app.setAsyncShaders(true);
engine.arm("photon.module", 1);   // THE NEW PHOTON, from the first light built
// ONE NAME PER LAUNCH: the warm launch shares the cold one's home (that is its shader cache) and so its
// library, and a library refuses a second project of the same name — the fixed name made the warm
// launch die at this line, "both launches reported" red 3/3 (A2-defect-shader.async_after_open).
project.create("async after open " + (OUTDIR.indexOf("/warm") >= 0 ? "warm" : "cold"), { template: "basic" });
// COUNTED (TESTING-SPEED-B3): the open's own compiles are waited out by app.waitForAsyncShaders() and the
// 60 frames after it — the two fixed 120-frame waits before them are 10 frames each now (the sphere's
// add needs a frame to reach the engine; the waiter does the rest). Both launches run the same frames.
editor.frame(10);
var sphere = scene.addPrimitive("Sphere", { position: [0, 1, 0] });
editor.frame(10);
app.waitForAsyncShaders();
editor.frame(60);
r.ready = st();
r.liveAtStart = live();

function phase(label, change) {
    var before = st();
    var liveBefore = live();
    change();
    var p = { phase: label, pendingPeak: 0, placeholderDraws: 0, pendingSkips: 0, frames: 0,
              worstFrameMs: 0, pictureDuring: "", burstPeakTotal: 0 };
    // FRAMES, never time: step until nothing is pending (bounded), then settle.
    for (var i = 0; i < 3000; ++i) {   // a bound in frames
        var t0 = Date.now();
        editor.frame(1);
        var ms = Date.now() - t0;
        var s = st();
        if (ms > p.worstFrameMs) p.worstFrameMs = ms;
        if (s.pending > p.pendingPeak) p.pendingPeak = s.pending;
        // THE NOTICE's FACT (SHADER-SYSTEM-1 stage 7.4a): the Materials and Lighting sets' newest batches as the engine
        // publishes them
        var mt = frameSets(s);
        if (s.pending > 0 && mt.total > p.burstPeakTotal) p.burstPeakTotal = mt.total;
        // The first frame that drew a placeholder is photographed as presented.
        if (!p.pictureDuring && s.placeholderDraws > before.placeholderDraws) {
            p.pictureDuring = OUTDIR + "/" + label + "_during.png";
            editor.presentedFrame(p.pictureDuring, { helpers: true });
        }
        p.frames = i + 1;
        if (s.pending === 0 && i >= 2) break;
    }
    editor.frame(120);
    var after = st();
    p.pendingEnd = after.pending;
    p.burstEnd = frameSets(after);
    p.placeholderDraws = after.placeholderDraws - before.placeholderDraws;
    p.pendingSkips = after.pendingSkips - before.pendingSkips;
    p.failed = after.failed - before.failed;
    p.live = live() - liveBefore;
    p.pictureAfter = OUTDIR + "/" + label + "_after.png";
    editor.presentedFrame(p.pictureAfter, { helpers: true });
    r.phases.push(p);
}
// A material no world has used yet: a clear coat is a permutation of its own (the presets
// and the default worlds are all in the startup set, so applying one compiles nothing).
phase("material", function () {
    material.set(sphere, { baseColor: "#d03020", metallic: 0.0, roughness: 0.4,
                           clearCoat: 0.6, clearCoatRoughness: 0.1 });
});
phase("tier", function () { world.gi({ tier: "low" }); });
r.live = live();
r.final = st();
// THE MISFIT COUNTER'S NEGATIVE CONTROL (stage 5's read W5): the arm shader.forceParamsMisfit refuses the next compute
// dispatch as a parameters misfit, each time it comes on - the count reads exactly one more under the door, and no
// further one once it is off (a counter a row asserts 0 must be seen non-zero, or the row proves the copy)
engine.arm("shader.forceParamsMisfit", 1);
for (var k = 0; k < 30 && st().paramsMisfits === r.final.paramsMisfits; ++k) editor.frame(1);   // a bound in frames
r.misfitDoor = st().paramsMisfits;
engine.arm("shader.forceParamsMisfit", 0);
editor.frame(10);
r.misfitAfter = st().paramsMisfits;
console.log("ASYNCAFTEROPEN " + JSON.stringify(r));
app.quit();
