// upscale.sharpen_hull — THE UPSCALE ADDS NO LIGHT AT AN EDGE (UPSCALER-U1 d, DESIGN-upscaler.md's ADDENDUM of
// 2026-12-17: the sharpen's law). Run by jahengine (the engine's own script host, no Studio, no Qt).
//
// THE LAW. Each output channel of JahUpscale_cs.glsl's sharpen lies within the least and the greatest of its five taps
// IN LINEAR RADIANCE; its taps are the upsample's outputs, each within the least and the greatest of the input texels it
// blends (bilinear: non-negative weights summing to one; the edge-adaptive step: clamped to its four nearest texels). So
// on a picture whose every texel is one of two colours, B and E, every display pixel lies, channel by channel, in
// [min(B, E), max(B, E)] - EXACTLY (a clamp, then a store rounded to nearest of a value between two half floats). The
// published contrast-adaptive limit keeps the result inside [0, 1) of its compressed range only, which bounds nothing in
// linear radiance: a ~145 plateau's bright edge rose to ~201 (U1-c's upscale.range; the final read's F1).
// THE PICTURE: an emissive slab (albedo 0, no ambient, no light: its every face reads E) turned 30 degrees about the view
// axis, filling the middle of the frame, on a background clear B below E in every channel - both sides of the edge are
// HDR and above zero, so the sharpen's lobe is not held at 0 by a black side (its limit is -mn / (4 mx) there).
// THE CONTROL (above zero): at s = 1 the picture holds exactly the two colours' extremes - its least is B (the clear), its
// greatest the slab's centre, which is uniform (least = greatest over a 9 x 9 block) and above B in every channel; at
// each s < 1 the picture read is the display's size while the 3D frame is not, and it still holds both B and E (the
// edge is in the picture: the law is not passed by a picture of one colour).
// RED ONCE (spikes/upscaler-u1d/red-once/upscale.sharpen_hull.txt): the hull clamp removed - the bright side of the edge
// reads above E.

const W = 97, H = 61;
const B = [4, 2, 6, 1];
const view = engine.view.createOffscreen({name: "upscale-sharpen-hull", width: W, height: H, background: B});
const scene = engine.scene.create("upscale-sharpen-hull");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: [0, 0, 0, 1], lower: [0, 0, 0, 1]});
const cube = engine.mesh.unitCube(scene);
const slab = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, slab, {mesh: cube,
                    material: engine.material.createPbr(scene, {albedo: [0, 0, 0, 1], emissive: [145, 136, 151, 1],
                                                                metalness: 0, roughness: 1})}),
            what: "the slab exists"});
engine.node.setTransform(scene, slab, {position: [0, 0, 0], scale: [1.6, 1.2, 0.2],
                                       rotation: [0, 0, Math.sin(Math.PI / 12), Math.cos(Math.PI / 12)]});
engine.view.setCamera(view, {position: [0, 0, 3], orientation: [0, 0, 0, 1]});
const ALL = {x0: 0, y0: 0, x1: W, y1: H};
const CENTRE = {x0: (W >> 1) - 4, y0: (H >> 1) - 4, x1: (W >> 1) + 5, y1: (H >> 1) + 5};

function picture(s) {
    engine.view.setPostFx(view, {allowOffscreen: true, hdrReadback: true, renderScale: s});
    engine.frames(3);
    const p = engine.view.published(view, {select: ["renderWidth", "renderHeight"]});
    const r = engine.view.readPixels({view, content: "radiance"});
    host.check({ok: r !== null, what: "s " + s + ": the radiance picture reads back" + (r ? "" : ": " + host.lastError())});
    const g = engine.radiance.range(r.radiance, ALL);
    const c = engine.radiance.range(r.radiance, CENTRE);
    engine.radiance.release(r.radiance);
    return {p, w: r.width, h: r.height, g, c};
}

const n = picture(1.0);
const E = [0, 1, 2].map(k => n.c.max[k]);
host.check({ok: [0, 1, 2].every(k => n.c.min[k] === n.c.max[k] && E[k] > B[k] && n.g.min[k] === B[k] && n.g.max[k] === E[k]) &&
                n.g.nonFinite === 0,
            what: "THE CONTROL: at s 1 the slab's centre is uniform at E " + JSON.stringify(E) + " (centre min " +
                  JSON.stringify(n.c.min) + "), the picture holds exactly B .. E: min " + JSON.stringify(n.g.min) +
                  ", max " + JSON.stringify(n.g.max)});

for (const s of [0.5, 0.8]) {
    const u = picture(s);
    host.check({ok: u.w === W && u.h === H && u.p.renderWidth < W && u.p.renderHeight < H,
                what: "s " + s + ": the picture read is the display's " + u.w + " x " + u.h + ", the 3D frame " +
                      u.p.renderWidth + " x " + u.p.renderHeight});
    host.check({ok: [0, 1, 2].every(k => u.g.min[k] <= B[k] && u.g.max[k] >= E[k]),
                what: "s " + s + ": the control - the edge's both sides are in the picture (min " + JSON.stringify(u.g.min) +
                      ", max " + JSON.stringify(u.g.max) + ")"});
    host.check({ok: u.g.nonFinite === 0, what: "s " + s + ": every value finite (" + u.g.nonFinite + " not)"});
    for (let k = 0; k < 3; ++k)
        host.check({ok: u.g.min[k] >= B[k] && u.g.max[k] <= E[k],
                    what: "s " + s + ": channel " + "rgb"[k] + " reads " + u.g.min[k] + " .. " + u.g.max[k] +
                          " (the law: inside the picture's two colours, " + B[k] + " .. " + E[k] + ")"});
}
