// gi.converged_bound (PHOTON-S2 (b), SPECS/PHOTON_S2_DESIGN.md; GiStatus::converged, OgreScene::stepConverged) — "CONVERGED"
// IS EVERY PART AT ITS CAP, COUNTED IN FRAMES. Run by jahengine (the engine's own script host: headless, no Qt).
// THE FIXTURE (the harness room's shape, tests/support/vr_frame_law.js photonRoom, from unit cubes): a closed 8 m room,
// matte walls and ceiling (rho 0.5, roughness 1), a GLOSSY floor (metal 0.3: the reflection traces it), a point lamp
// and an AREA lamp on the ceiling (area visibility runs) - every part of "converged" live but the smoothed SMAA (an
// offscreen view draws none: its part reads not live, its bound 0). GI epic, the gather and the reflection declared.
// THE LAWS (the design's (b)), each read on the published frame after every engine.frames(1):
//  (1) BOUND: from the scene's start, converged reads true no later than T_s + C + S, T_s the last frame the stores owed
//      or the frame was incomplete (measured), C the largest cap among the live parts (each part's own `cap`: the gather's
//      history floor, the reflection's window, area visibility's n^2), S the SMAA's 139 when its part is live (else 0):
//      every part's count is 0 at the latest at T_s (a change's own frame counts 0: its first drawn frame) and reaches
//      its cap C frames later; the screen counts its S after.
//  (2) INSIDE A CAP AFTER AN INPUT CHANGE it reads false: (a) the lamp's intensity changed (the light write restarts the
//      gather and moves the reflection's reads) - false on frames 1..C_gather after it; (b) the CAMERA moved (the
//      reflection's eye; area visibility's camera) - false on frames 1..max(C_reflect, n^2) after it; and each time it
//      reads true again within the bound (1) measured anew from the change.
//  (3) CONTROL (the check can fail, a ZERO with its arm above zero): the lamp toggled every 8 frames (under every cap)
//      for 240 frames reads converged 0 times, and false on all 240 (> 0).
// THE BOUND ON EVERY WAIT (a settle carries a BOUND): 2,000 frames for the first convergence, 600 after a change.
// RED ONCE (spikes/photon-s2b/red-once/gi.converged_bound.txt): area visibility's cap check removed (OgreScene::
// stepConverged taking its part as at its cap) - (2)(b) reads true inside its n^2 after the camera move, once the
// reflection's window has passed.
const W = 160, H = 96;
const view = engine.view.createOffscreen({name: "converged", width: W, height: H, background: [0, 0, 0, 1]});
const scene = engine.scene.create("converged-room");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: [0, 0, 0, 1], lower: [0, 0, 0, 1]});
const cube = engine.mesh.unitCube(scene);
function box(albedo, metal, rough, lo, hi) {
    const n = engine.node.create(scene);
    host.check({ok: engine.node.attachMesh(scene, n, {mesh: cube,
                    material: engine.material.createPbr(scene, {albedo, metalness: metal, roughness: rough})}),
                what: "a box exists"});
    engine.node.setTransform(scene, n, {position: [(lo[0] + hi[0]) / 2, (lo[1] + hi[1]) / 2, (lo[2] + hi[2]) / 2],
                                        scale: [hi[0] - lo[0], hi[1] - lo[1], hi[2] - lo[2]]});
}
const grey = [0.5, 0.5, 0.5, 1], t = 0.3, h = 4.0, top = 8.0;
box([0.8, 0.8, 0.8, 1], 1.0, 0.3, [-h - t, -t, -h - t], [h + t, 0, h + t]);   // the glossy floor
box(grey, 0, 1, [-h - t, top, -h - t], [h + t, top + t, h + t]);
box(grey, 0, 1, [-h - t, 0, -h - t], [-h, top, h + t]);
box(grey, 0, 1, [h, 0, -h - t], [h + t, top, h + t]);
box(grey, 0, 1, [-h, 0, -h - t], [h, top, -h]);
box(grey, 0, 1, [-h, 0, h], [h, top, h + t]);
const lamp = engine.node.create(scene), panel = engine.node.create(scene);
engine.node.setTransform(scene, lamp, {position: [0, 6, 0]});
engine.node.setTransform(scene, panel, {position: [1.5, top - 0.05, -1.0]});
const lampAt = (intensity) => engine.light.set(scene, lamp, {type: "point", colour: [1, 1, 1, 1], intensity, range: 20,
                                                              sourceRadius: 0.05, castShadows: true});
host.check({ok: lampAt(8), what: "the point lamp"});
host.check({ok: engine.light.set(scene, panel, {type: "area", colour: [1, 1, 1, 1], intensity: 4, rectWidth: 1.0,
                                                rectHeight: 1.0, range: 20}),
            what: "the area lamp"});
host.check({ok: engine.gi.set(scene, {mode: "vct", quality: "epic", bounces: true}), what: "GI builds"});
engine.view.setPostFx(view, {allowOffscreen: true, ssr: 2});
const EYE_A = {eye: [2.5, 1.7, 2.5], target: [-2, 0.6, -2]}, EYE_B = {eye: [2.0, 1.7, 2.8], target: [-2, 0.6, -2]};
engine.view.lookAt(view, EYE_A);
engine.view.declareRoutes(view, {gather: true, reflection: true, store: true});

const PARTS = ["convergedStores", "convergedGather", "convergedReflect", "convergedAreaVis", "convergedScreen"];
let frame = 0;
function step() {
    engine.frames(1);
    ++frame;
    return engine.scene.published(scene, {select: ["gi"]}).gi;
}
const live = (g, p) => g[p].live;
function caps(g) {
    let C = 0;
    for (const p of PARTS.slice(0, 4)) if (live(g, p)) C = Math.max(C, g[p].cap);
    return {C, S: live(g, "convergedScreen") ? g.convergedScreen.cap : 0};
}
function line(g) {
    return PARTS.map(p => p.replace("converged", "") + " " + (g[p].live ? g[p].frames + "/" + g[p].cap : "-") +
                          (g[p].seWorst >= 0 ? " se " + g[p].seWorst.toFixed(4) + " p99 " + g[p].seP99.toFixed(4) : "")).join(", ");
}
// wait from `start` (the last frame read before a change) for converged, at most `bound` frames; T_s the latest frame at
// which a part's count may be 0: the change's OWN frame start + 1 (the first frame drawn with it: a part counts 0 there
// and k at k frames after it), or later the last frame the stores owed or the frame was incomplete; returns {at, Ts, C, S, g}
function converge(start, bound, label) {
    let Ts = start + 1, g = null, C = 0, S = 0;
    while (frame - start < bound) {
        g = step();
        if (!(g.convergedStores.frames >= 1 && g.frameComplete)) Ts = frame;
        const c = caps(g);
        C = Math.max(C, c.C);
        S = Math.max(S, c.S);
        if (g.converged) break;
    }
    const ok = g && g.converged;
    host.check({ok, what: label + ": converged within " + bound + " frames (read at frame " + frame + "; " + line(g) + ")"});
    if (!ok) return null;
    host.check({ok: frame <= Ts + C + S,
                what: label + ": (1) THE BOUND - converged at frame " + frame + " <= T_s " + Ts + " + C " + C + " + S " + S +
                      " = " + (Ts + C + S)});
    return {at: frame, Ts, C, S, g};
}
// (1) from the start (frame 1 is the scene's first: start 0)
const first = converge(0, 2000, "the still room");
host.check({ok: first && first.g.convergedGather.live && first.g.convergedReflect.live && first.g.convergedAreaVis.live,
            what: "the gather, the reflection and area visibility are live parts (" + (first ? line(first.g) : "-") + ")"});
// (2)(a) the lamp's intensity changed: false on frames 1..C_gather after it
if (first) {
    const Cg = first.g.convergedGather.cap;
    host.check({ok: lampAt(6), what: "the lamp changed"});
    const start = frame;
    let trueInside = 0;
    for (let k = 1; k <= Cg; ++k) if (step().converged) ++trueInside;
    host.check({ok: trueInside === 0, what: "(2)(a) after the lamp's change converged read true on " + trueInside + " of the " +
                                            Cg + " frames inside the gather's cap"});
    converge(start, 600, "after the lamp's change");
}
// (2)(b) the camera moved: false on frames 1..C after it, C the larger cap of the two parts a camera reaches (the
// reflection's window, area visibility's n^2)
if (first) {
    engine.view.lookAt(view, EYE_B);
    const start = frame;
    const Cb = Math.max(first.g.convergedReflect.cap, first.g.convergedAreaVis.cap);
    let trueInside = 0;
    for (let k = 1; k <= Cb; ++k) if (step().converged) ++trueInside;
    host.check({ok: trueInside === 0, what: "(2)(b) after the camera's move converged read true on " + trueInside + " of the " +
                                            Cb + " frames inside the reflection's window (" + first.g.convergedReflect.cap +
                                            ") and area visibility's n^2 (" + first.g.convergedAreaVis.cap + ")"});
    converge(start, 600, "after the camera's move");
}
// (3) CONTROL: the lamp toggled every 8 frames for 240 frames
{
    let trues = 0, falses = 0;
    for (let k = 0; k < 240; ++k) {
        if (k % 8 === 0) lampAt(k % 16 === 0 ? 8 : 6);
        if (step().converged) ++trues; else ++falses;
    }
    host.check({ok: trues === 0 && falses > 0,
                what: "(3) CONTROL: the lamp toggled every 8 frames - converged read true " + trues + " times, false " + falses +
                      " of 240"});
}
console.log("gi.converged_bound: " + frame + " frames");
