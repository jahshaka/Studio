// vr.upscale_target_sizes — THE INTERNAL RESOLUTION's SIZES IN A STEREO VIEW (UPSCALER-U1, the brief's law (1), its
// stereo half; the mono half and the whole law: irisgl/tests/engine/script_upscale_target_sizes.js). A live session against
// Monado with the eyes at 333 x 187 (odd: ceil tells itself from floor and round) and the session's render scale at
// 0.5, then 0.8 (vr.begin({renderScale}), VrConfig::renderScale): read from the engine's own published sizes
// (vr.state().postFx.eye: renderSize, targets):
//   (a) the 3D frame is the eye PAIR at ceil(333 s) a eye x ceil(187 s), and the scene target jahRt0 is that, 2 layers;
//   (b) every display target is 333 x 187 x 2 layers; (c) every other picture target ceil(333 s f) x ceil(187 s f) x 2
//   (f its own factor: 1 here - the headset's policy drops SSAO and the HZB);
//   (d) the stereo view's hit list sizes its eyes at the internal size;
//   (e) the upscale's two display pictures (jahSceneDisplay, jahUpscaleMid) are in the eye chain, two layers: both eyes,
//       one dispatch.
// THE CONTROLS (above zero): at least 1 internal and 2 display targets read in each session, and the internal size is
// not the eye's (s < 1 moved something); the stereo view's hit list read back in each session (so (d) has a reading).
function assert(cond, msg) {
    if (!cond) throw new Error("assert failed: " + msg);
    console.log("ok: " + msg);
}
var EW = 333, EH = 187;
var DISPLAY = ["jahSceneDisplay", "jahUpscale", "jahBloom", "jahLdr", "jahSmaa", "jahLook"];
function isDisplay(name) {
    for (var i = 0; i < DISPLAY.length; ++i) if (name.indexOf(DISPLAY[i]) === 0) return true;
    return false;
}
function ceilf(extent, factor) { return Math.ceil(Math.fround(extent * Math.fround(factor))); }

project.create("vr upscale sizes " + Date.now());
world.mode({ mode: "epic" });
scene.addPrimitive("Cube", { position: [0, -0.1, -2], scale: [6, 0.2, 6] });
editor.frame(10);
assert(vr.available().available === true, "the runtime is there");

var pumps = 10;
[0.5, 0.8].forEach(function (s) {
    assert(vr.begin({ mirror: "left", eyeWidth: EW, eyeHeight: EH, renderScale: s }) === true,
           "s " + s + ": the session began: " + app.lastError());
    var eye = null, n = 0;
    var sf = Math.fround(s);   // the engine's scale is a float (PostFxDesc::renderScale): 0.8 reads 0.800000011920929
    while (n < 200) {
        editor.frame(1); ++n;
        var st = vr.state();
        eye = st.postFx && st.postFx.eye;
        if (st.rendered > 2 && eye && eye.renderScale === sf && eye.targets && eye.targets.length > 0) break;
    }
    pumps += n;
    assert(eye && eye.renderScale === sf, "s " + s + ": the eye chain drew at the session's scale (" + n + " pumps, " +
           (eye ? eye.renderScale : "no eye") + ")");
    var iw = ceilf(EW, s), ih = ceilf(EH, s);
    assert(eye.renderSize[0] === 2 * iw && eye.renderSize[1] === ih,
           "s " + s + ": (a) the 3D frame is " + eye.renderSize + " (law " + 2 * iw + "," + ih + ")");
    var internal = 0, display = 0, rt0 = false;
    eye.targets.forEach(function (t) {
        var want = isDisplay(t.name) ? [EW, EH] : [iw, ih];
        if (isDisplay(t.name)) ++display; else ++internal;
        if (t.name === "jahRt0") rt0 = t.width === iw && t.height === ih && t.layers === 2;
        assert(t.width === want[0] && t.height === want[1] && t.layers === 2,
               "s " + s + ": " + (isDisplay(t.name) ? "(b) display " : "(c) internal ") + t.name + " " + t.width + "x" +
               t.height + "x" + t.layers + " (law " + want[0] + "x" + want[1] + "x2)");
    });
    assert(rt0, "s " + s + ": (a) jahRt0 is the internal eye, two layers");
    // (e) (the headset's policy drops AA, bloom and the looks: the stereo chain's display-size targets are the upscale's
    // two, both eyes in their two layers - the one dispatch writes both; (b) above held their sizes)
    var names = eye.targets.map(function (t) { return t.name; });
    assert(names.indexOf("jahSceneDisplay") >= 0 && names.indexOf("jahUpscaleMid") >= 0,
           "s " + s + ": (e) the upscale's two display pictures are in the eye chain (" + names.join(", ") + ")");
    assert(internal >= 1 && display >= 2 && iw !== EW && ih !== EH,
           "s " + s + ": the control - " + internal + " internal targets read, at " + iw + "x" + ih + " (not the eye's), " +
           display + " display");
    // (d) THE STEREO HIT LIST's EYE (U1-a's reads: OgreRayQuery's eye size from OgreView::renderWidth / renderHeight). Its
    // list is published only once read back, a few frames late (giStatus().rayQuery.hitViews: live views only), so the
    // arm gather.decodeHits (every gather ray a record: e2e_vr_hit_list.js) runs until the stereo view's first reading -
    // THE CONTROL: that reading exists (bounded: 60 pumps), so (d) is never passed by an empty list.
    assert(engine.arm("gather.decodeHits", 1) === 1, "s " + s + ": the arm gather.decodeHits is registered");
    var hv = null, w = 0;
    while (hv === null && w < 60) {
        editor.frame(1); ++w;
        (world.giStatus().rayQuery.hitViews || []).forEach(function (v) { if (v.eyes === 2) hv = v; });
    }
    engine.arm("gather.decodeHits", 0);
    pumps += w;
    assert(hv !== null, "s " + s + ": (d) the control - the stereo view's hit list read back (" + w + " pumps)");
    assert(hv.eyeWidth === iw && hv.eyeHeight === ih,
           "s " + s + ": (d) the stereo hit list's eye is " + hv.eyeWidth + "x" + hv.eyeHeight + " (law " + iw + "x" + ih + ")");
    assert(vr.end() === true, "s " + s + ": the session ended");
    // (12 frames: past the status's live-view window, 2 x frames in flight + 2 draws, so the next session's (d) reads its
    // own view and never this one's last reading)
    for (var k = 0; k < 12; ++k) editor.frame(1);
    pumps += 12;
});
console.log("the editor frames pumped: " + pumps + " (the row's FRAMES)");
