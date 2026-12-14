// upscale.target_sizes — THE INTERNAL RESOLUTION's SIZES (UPSCALER-U1, the brief's law (1); DESIGN-upscaler.md section 2,
// U1-b). Run by jahengine (the engine's own script host, no Studio, no Qt). Its stereo half is vr.upscale_target_sizes.
//
// THE LAW (exact arithmetic, no sampling): a view that runs the post chain at render scale s draws its 3D frame at the
// INTERNAL size and everything after the upscale at the DISPLAY's. Read from the engine's own published sizes
// (engine.view.published: renderWidth / renderHeight and every picture-sized target as Ogre made it):
//   (a) the 3D frame's size (renderWidth x renderHeight) and the scene target's own (jahRt0) are ceil(W s) x ceil(H s)
//       in Ogre's arithmetic - ceilf(float(W) x factor), the factor a float (OgreTextureDefinition.cpp:363), emulated
//       here by Math.fround;
//   (b) every DISPLAY target (this row's own list: the upscale's output, bloom's ladder, the LDR picture, SMAA's, the
//       looks' pair) is the display's size times its own factor (1, or the bloom ladder's powers of two);
//   (c) every OTHER picture target is the internal size times its own factor (1, or SSAO's half depth's 0.5).
// A scale change rebuilds the chain (the workspace generation moves: every per-view history restarts, the design's
// ruling for a fixed scale). Sizes ODD on purpose (333 x 187): ceil(166.5) = 167 tells ceil from floor and round.
// THE CONTROL (above zero): at each scale at least 5 internal and 3 display targets are read; at s = 1 every target
// reads the display's (the internal ones included), so the internal/display split is the scale's, not the names'.
// RED ONCE (spikes/upscaler-u1/red-once/upscale.target_sizes.txt): jahAoApplied taken out of kInternalTargets reads
// red at (c).

const W = 333, H = 187;
const DISPLAY = ["jahSceneDisplay", "jahUpscale", "jahBloom", "jahLdr", "jahSmaa", "jahLook"];
// a target's OWN factor of its size class (the internal size or the display's): SSAO's half depth; bloom's ladder, level
// k at 1 / 2^(k+1) of the DISPLAY, and its resolve at a half (OgreChain.cpp kBloomLevel) - powers of two, exact in float
const OWN_FACTOR = {jahDepthHalf: 0.5, jahBloom: 0.5, jahBloom0: 0.5, jahBloom1: 0.25, jahBloom2: 0.125, jahBloom3: 0.0625,
                    jahBloom4: 0.03125, jahBloom5: 0.015625};

const view = engine.view.createOffscreen({name: "upscale-sizes", width: W, height: H, background: [0.2, 0.3, 0.4, 1]});
const scene = engine.scene.create("upscale-sizes");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: [1, 1, 1, 1], lower: [0.5, 0.5, 0.5, 1]});
const cube = engine.mesh.unitCube(scene);
const box = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, box, {mesh: cube,
                    material: engine.material.createPbr(scene, {albedo: [0.8, 0.5, 0.3, 1], metalness: 0, roughness: 0.5})}),
            what: "a box to draw"});
engine.view.setCamera(view, {position: [0, 0, 4], orientation: [0, 0, 0, 1]});

function ceilf(extent, factor) { return Math.ceil(Math.fround(extent * Math.fround(factor))); }
function isDisplay(name) { return DISPLAY.some((p) => name.startsWith(p)); }

let lastGen = -1;
for (const s of [0.5, 0.8, 1.0]) {
    engine.view.setPostFx(view, {allowOffscreen: true, hdr: true, bloom: true, ssao: true, aa: "smaa", hzb: true,
                                 distortion: true, looks: [{kind: "desaturate"}], renderScale: s});
    engine.frames(3);
    const p = engine.view.published(view, {select: ["width", "height", "renderWidth", "renderHeight", "targets",
                                                   "workspaceGeneration"]});
    const iw = ceilf(W, s), ih = ceilf(H, s);
    host.check({ok: p.width === W && p.height === H, what: "s " + s + ": the display is " + p.width + " x " + p.height});
    host.check({ok: p.renderWidth === iw && p.renderHeight === ih,
                what: "s " + s + ": (a) the 3D frame is " + p.renderWidth + " x " + p.renderHeight + " (law " + iw + " x " + ih + ")"});
    host.check({ok: p.workspaceGeneration !== lastGen,
                what: "s " + s + ": the chain rebuilt (generation " + lastGen + " -> " + p.workspaceGeneration + ")"});
    lastGen = p.workspaceGeneration;
    let internal = 0, display = 0, rt0 = null;
    for (const t of p.targets) {
        if (t.name === "jahRt0") rt0 = t;
        let want;
        const f = OWN_FACTOR[t.name] || 1;
        if (isDisplay(t.name)) {
            ++display;
            want = [ceilf(W, f), ceilf(H, f)];
        } else {
            ++internal;
            want = [ceilf(W, f * Math.fround(s)), ceilf(H, f * Math.fround(s))];
        }
        host.check({ok: t.width === want[0] && t.height === want[1] && t.layers === 1,
                    what: "s " + s + ": " + (isDisplay(t.name) ? "(b) display " : "(c) internal ") + t.name + " is " +
                          t.width + " x " + t.height + " x " + t.layers + " (law " + want[0] + " x " + want[1] + " x 1)"});
    }
    host.check({ok: rt0 !== null && rt0.width === iw && rt0.height === ih,
                what: "s " + s + ": (a) the scene target jahRt0 is the 3D frame's size: " + JSON.stringify(rt0)});
    // THE UPSCALE's PASS IS IN THE GRAPH EXACTLY BELOW 1 (UPSCALER-U1 c): its two display pictures are its only writes, so
    // their presence is the pass's (at 1 the graph is the one it was before the upscale: the five's byte-same law)
    const names = p.targets.map((t) => t.name);
    const both = names.includes("jahSceneDisplay") && names.includes("jahUpscaleMid");
    const neither = !names.includes("jahSceneDisplay") && !names.includes("jahUpscaleMid");
    host.check({ok: s < 1 ? both : neither,
                what: "s " + s + ": the upscale's two display pictures " + (s < 1 ? "present" : "absent") + " (" +
                      names.filter((k) => k.startsWith("jahSceneDisplay") || k.startsWith("jahUpscale")).join(", ") + ")"});
    host.check({ok: internal >= 5 && display >= 3,
                what: "s " + s + ": the control - " + internal + " internal and " + display + " display targets read"});
}
