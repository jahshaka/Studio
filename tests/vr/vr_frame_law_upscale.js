// vr.frame_law_upscale — THE UPSCALER's FRAME LAW IN THE HEADSET (UPSCALER-U1 f; PHOTON_REBUILD_SPEC § 9: "the frame-law
// rows run native AND at the upscaled setting, per tier, in stereo"). Appended to tests/support/vr_frame_law.js (the
// harness: one held-head session at 2160 x 2376 an eye, the engine's GPU timestamps, frames counted). The harness room at
// MEDIUM; the tier's VR scale READ from the tier table (world.tierTable(): GiQualityFacts::renderScale's VR column), never
// a literal. Arms: NATIVE (the session's arm at 1), THE TIER (no arm: the eye pair draws the column; the native arm when
// the column reads 1), and THE CONTROL at 0.5 (RenderScaleLaw's floor: the upscale present, so no law passes on zero).
// THE THREE LAWS:
//   L1 HELD: in every arm the head pose after each counted frame is BIT-EQUAL to the first (the frames are one view;
//      red once: holdHead off, the simulator's wobble).
//   L2 PRESENCE: the upscale's two passes ("Jahshaka upscale", "Jahshaka upscale sharpen") are in EVERY recorded frame
//      of an arm whose scale is below 1 and in NONE at scale 1 (U1-c: absent at 1) - exact counts; the eye chain drew at
//      the arm's scale (vr.state().postFx.eye.renderScale).
//   L3 PAYS: an upscale must cost less than the pixels it saves. cost(s) = the two passes' median ms; saved(s) = the
//      native frame's BUSY median (the GPU's work: its span less its waits for the CPU) less the scaled frame's without
//      its upscale: cost < saved, at the tier's scale
//      and at the control (at scale 1 both are 0: nothing upscaled, nothing saved).
// PRINTED, NEVER GATED (the lead's ruling; CODING_RULES § 2: a cost is reported with its number): the frame's GPU busy
// and span ms (median / p95 / max) of each arm and the upscale's ns an output pixel of both eyes. The stereo frame budget (11.11 ms)
// is stage S7's law, not this row's.
// THE CONTROLS (above zero): every arm's GPU busy time came back for at least half its counted frames; the control
// arm's upscale passes were timed.
var SETTLE = 24, FRAMES = 48, TIER = "medium";
function ok(c, m) { frameLaw.must(c, m); console.log("ok: " + m); }

ok(vr.available().available === true, "the runtime is there");
frameLaw.photonRoom(TIER);
var tierScale = null;
world.tierTable().photon.forEach(function (r) { if (r.tier === TIER) tierScale = r.vrRenderScale; });
ok(typeof tierScale === "number" && tierScale >= 0.5 && tierScale <= 1, "the tier table's VR scale at " + TIER + " is " +
   tierScale);

var UP = ["Jahshaka upscale", "Jahshaka upscale sharpen"];
function upscale(a) {
    var p = (a.gpu && a.gpu.passes) || {}, frames = 0, n = 0, ms = 0;
    UP.forEach(function (id) {
        var s = p[id];
        if (!s) return;
        frames += s.frames; n += s.n; ms += s.median || 0;
    });
    return { frames: frames, n: n, ms: ms };
}
var arms = [frameLaw.measure({ label: "native", renderScale: 1, settle: SETTLE, frames: FRAMES })];
if (Math.fround(tierScale) !== 1) arms.push(frameLaw.measure({ label: "tier", settle: SETTLE, frames: FRAMES }));
arms.push(frameLaw.measure({ label: "control", renderScale: 0.5, settle: SETTLE, frames: FRAMES }));
var native = arms[0];
var px = 2 * frameLaw.EYE[0] * frameLaw.EYE[1];
var wantScale = { native: 1, tier: tierScale, control: 0.5 };

arms.forEach(function (a) {
    var s = Math.fround(wantScale[a.label]), f = a.gpu.busy, u = upscale(a);
    ok(a.renderScale === s, a.label + ": the eye chain drew at " + a.renderScale + " (want " + s + ")");
    ok(f.n >= FRAMES / 2, a.label + ": the control - the GPU busy time came back for " + f.n + " of " + f.frames +
       " recorded frames");
    // L1 HELD
    ok(a.head.frames === FRAMES && a.head.distinct === 0,
       a.label + ": L1 HELD - " + a.head.frames + " counted frames, " + a.head.distinct + " poses off the first");
    // L2 PRESENCE
    if (s < 1) {
        ok(u.frames === 2 * f.frames, a.label + ": L2 PRESENCE - the upscale's two passes in all " + f.frames +
           " recorded frames (" + u.frames + " pass-frames)");
        ok(u.n > 0, a.label + ": the control - the upscale's passes were timed (" + u.n + ")");
    } else {
        ok(u.frames === 0, a.label + ": L2 PRESENCE - no upscale pass in any of " + f.frames + " recorded frames (" +
           u.frames + ")");
    }
    // L3 PAYS
    var cost = u.ms, saved = native.gpu.busy.median - (f.median - cost);
    if (s < 1)
        ok(cost < saved, a.label + ": L3 PAYS - the upscale costs " + cost.toFixed(3) + " ms < the " + saved.toFixed(3) +
           " ms its scale saves");
    console.log("FRAMELAW numbers " + a.label + " " + JSON.stringify({
        scale: a.renderScale, renderSize: a.renderSize, busyMs: { median: f.median, p95: f.p95, max: f.max },
        spanMs: { median: a.gpu.frame.median, p95: a.gpu.frame.p95, max: a.gpu.frame.max },
        upscaleMs: cost, upscaleNsPerOutputPx: s < 1 ? cost * 1e6 / px : 0, savedMs: s < 1 ? saved : 0,
        missed: a.missed }));
});
console.log("the editor frames pumped: " + frameLaw.pumps() + " (the row's FRAMES)");
