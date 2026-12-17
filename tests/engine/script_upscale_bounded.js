// upscale.bounded — THE UPSAMPLE MAKES NO NEW EXTREME (UPSCALER-U1 d, the design's L3; DESIGN-upscaler.md section 2).
// Run by jahengine (the engine's own script host, no Studio, no Qt).
//
// THE LAW (exact: a clamp). JahUpscale_cs.glsl's step 1 (the edge-adaptive upsample) clamps each output pixel, channel
// by channel, to the least and greatest of its FOUR NEAREST input texels (the 2 x 2 block around its centre's position
// (x + 0.5) x in / out - 0.5, in input texels) - its negative lobes may ring past them, the clamp takes that back. Its
// store rounds to nearest (jahRoundHalf), and a value between two half floats rounds to one of them, so the law is exact
// on the HDR readback: engine.radiance.outsideHull counts the display pixels outside their four texels' range: 0.
// BEFORE THE SHARPEN: the measuring arm upscale.sharpen at 0 makes step 2 the identity (its lobe is 0: out = the centre
// tap), so the display picture read is step 1's own.
// THE INPUT: the view's 3D frame at the internal size is not readable below scale 1 (the radiance readback reads the
// upscale's output there), so it is re-drawn by a SECOND view of exactly that size at scale 1, the same camera: the
// display is 100 x 60, so ceil(100 s) x ceil(60 s) keeps the aspect exactly at s = 0.5 (50 x 30) and 0.8 (80 x 48) and
// both views draw one projection on one grid.
// THE PICTURE: an emissive slab E on a background B (both HDR; two colours, so every edge is a step - the upsample's
// negative lobes ring hardest there) turned 30 degrees about the view axis.
// THE CONTROLS (above zero): the input view is the 3D frame's size (the view's published renderWidth / renderHeight);
// the display picture holds both B and E; and the verb counts: the output against a picture of B alone reads every
// pixel whose colour is not B outside (more than zero).
// RED ONCE (spikes/upscaler-u1e/red-once/upscale.bounded.txt): step 1's clamp removed - the lobes ring past the four.

const W = 100, H = 60;
const B = [4, 2, 6, 1];
const scene = engine.scene.create("upscale-bounded");
engine.scene.setAmbient(scene, {upper: [0, 0, 0, 1], lower: [0, 0, 0, 1]});
const cube = engine.mesh.unitCube(scene);
const slab = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, slab, {mesh: cube,
                    material: engine.material.createPbr(scene, {albedo: [0, 0, 0, 1], emissive: [145, 136, 151, 1],
                                                                metalness: 0, roughness: 1})}),
            what: "the slab exists"});
engine.node.setTransform(scene, slab, {position: [0, 0, 0], scale: [1.6, 1.2, 0.2],
                                       rotation: [0, 0, Math.sin(Math.PI / 12), Math.cos(Math.PI / 12)]});
const CAMERA = {position: [0, 0, 3], orientation: [0, 0, 0, 1]};
const view = engine.view.createOffscreen({name: "upscale-bounded", width: W, height: H, background: B});
engine.view.setScene(view, {scene});
engine.view.setCamera(view, CAMERA);
host.check({ok: engine.arm({name: "upscale.sharpen", value: 0}), what: "the sharpen's lobe 0 (upscale.sharpen)"});

for (const s of [0.5, 0.8]) {
    const iw = Math.ceil(W * s), ih = Math.ceil(H * s);
    const input = engine.view.createOffscreen({name: "upscale-bounded-input", width: iw, height: ih, background: B});
    engine.view.setScene(input, {scene});
    engine.view.setCamera(input, CAMERA);
    engine.view.setPostFx(input, {allowOffscreen: true, hdrReadback: true});
    engine.view.setPostFx(view, {allowOffscreen: true, hdrReadback: true, renderScale: s});
    engine.frames(3);
    const p = engine.view.published(view, {select: ["renderWidth", "renderHeight"]});
    host.check({ok: p.renderWidth === iw && p.renderHeight === ih,
                what: "s " + s + ": the input view is the 3D frame's size, " + iw + " x " + ih + " (the frame " +
                      p.renderWidth + " x " + p.renderHeight + ")"});
    const u = engine.view.readPixels({view, content: "radiance"});
    const i = engine.view.readPixels({view: input, content: "radiance"});
    host.check({ok: u !== null && i !== null && u.width === W && u.height === H && i.width === iw && i.height === ih,
                what: "s " + s + ": both pictures read back" + (u && i ? "" : ": " + host.lastError())});
    const g = engine.radiance.range(u.radiance, {x0: 0, y0: 0, x1: W, y1: H});
    host.check({ok: [0, 1, 2].every(k => g.min[k] <= B[k] && g.max[k] > B[k]),
                what: "s " + s + ": the control - the display picture holds both colours (min " + JSON.stringify(g.min) +
                      ", max " + JSON.stringify(g.max) + ")"});
    const flat = engine.radiance.create({width: iw, height: ih, rgba: flatBytes(iw, ih, B)});
    const c = engine.radiance.outsideHull(u.radiance, flat.radiance);
    host.check({ok: c.outside > 0,
                what: "s " + s + ": the control - against a picture of B alone the verb counts " + c.outside + " of " +
                      c.pixels + " pixels outside (above zero)"});
    const h = engine.radiance.outsideHull(u.radiance, i.radiance);
    host.check({ok: h.pixels === W * H && h.outside === 0,
                what: "s " + s + ": THE LAW - " + h.outside + " of " + h.pixels + " display pixels outside their four " +
                      "nearest input texels (worst above " + h.worstAbove + ", below " + h.worstBelow + ")"});
    [u, i, flat].forEach(r => engine.radiance.release(r.radiance));
    engine.view.destroy(input);
}
engine.arm({name: "upscale.sharpen", value: 1});

function flatBytes(w, h, c) {
    const f = new Float32Array(w * h * 4);
    for (let k = 0; k < w * h; ++k) f.set(c, k * 4);
    return f.buffer;
}
