// upscale.constant — THE UPSCALE KEEPS A CONSTANT FIELD (UPSCALER-U1 c, the design's L1; DESIGN-upscaler.md section 2
// and its ADDENDUM of 2026-12-17). Run by jahengine (the engine's own script host, no Studio, no Qt).
//
// THE LAW (exact arithmetic, a partition of unity, then the sharpen's hull). Below render scale 1 the chain's last
// linear picture is taken to the display by JahUpscale_cs.glsl. Step 1 blends four equal half floats x with weights that
// sum to one: the float32 result is x within a few float ulps (2^-23 relative), and the store rounds to nearest first
// (jahRoundHalf: the store itself truncates on this driver), so the intermediate holds x exactly - a few float ulps are
// far under half a half-float step (2^-11 relative). Step 2 clamps its result to its five taps' least and greatest in
// linear radiance (the ADDENDUM's law): on a uniform field that hull is [x, x], so the display picture holds x EXACTLY,
// whatever the compressed range's float32 path did (unclamped it drifts more than a half step above ~11750 and can round
// to +Inf from ~65184 on: the final read of U1-c, spikes/upscaler-u1c/FINAL-READ-ac59e127f.md F2 / F3). So the bar is
// ZERO, read on EVERY pixel of the display picture (engine.radiance.range: the least and the greatest of each channel).
// THE FIELDS: the view's background clear, no geometry - [3.5, 1.25, 0.0625] (every channel a half float and one above
// 1, so the compressed range is not the identity), [60000, 3.5, 0.0625] (above 11750) and [65504, 1.25, 0.0625] (the
// half float's largest value).
// THE CONTROL (above zero): at s = 1 each field reads uniform (least = greatest), above zero in every channel and equal
// to the clear asked for (the field reaches the top of the range), and at each s < 1 the radiance picture read is the
// DISPLAY's size while the 3D frame is not (the upscale ran: the picture read is its output, jahSceneDisplay -
// OgreChain.cpp's radiance readback reads it below 1).
// RED ONCE (spikes/upscaler-u1c/red-once/upscale.constant.txt): the sharpen's normalisation dropped (out = e + w (b + d +
// f + h)) - a uniform field reads e (1 + 4 w); (spikes/upscaler-u1d/red-once/upscale.constant.txt): the hull clamp
// removed - the two high fields leave their value.

const W = 97, H = 61;
const ALL = {x0: 0, y0: 0, x1: W, y1: H};
const FIELDS = [[3.5, 1.25, 0.0625, 1], [60000, 3.5, 0.0625, 1], [65504, 1.25, 0.0625, 1]];

function field(view, s) {
    engine.view.setPostFx(view, {allowOffscreen: true, hdrReadback: true, renderScale: s});
    engine.frames(3);
    const p = engine.view.published(view, {select: ["renderWidth", "renderHeight"]});
    const r = engine.view.readPixels({view, content: "radiance"});
    host.check({ok: r !== null, what: "s " + s + ": the radiance picture reads back" + (r ? "" : ": " + host.lastError())});
    const g = engine.radiance.range(r.radiance, ALL);
    engine.radiance.release(r.radiance);
    return {p, w: r.width, h: r.height, g};
}

FIELDS.forEach((BG, k) => {
    const name = "upscale-constant-" + k;
    const view = engine.view.createOffscreen({name, width: W, height: H, background: BG});
    const scene = engine.scene.create(name);
    engine.view.setScene(view, {scene});
    engine.view.setCamera(view, {position: [0, 0, 4], orientation: [0, 0, 0, 1]});
    const at = "field " + JSON.stringify(BG.slice(0, 3)) + ", ";

    const n = field(view, 1.0);
    const N = [0, 1, 2].map(c => n.g.min[c]);
    host.check({ok: [0, 1, 2].every(c => n.g.min[c] === n.g.max[c] && n.g.min[c] > 0 && n.g.min[c] === BG[c]) &&
                    n.g.nonFinite === 0,
                what: at + "THE CONTROL: at s 1 the field is uniform, above zero and the clear asked for: min " +
                      JSON.stringify(n.g.min) + ", max " + JSON.stringify(n.g.max) + ", non-finite " + n.g.nonFinite});

    for (const s of [0.5, 0.8]) {
        const u = field(view, s);
        host.check({ok: u.w === W && u.h === H && u.p.renderWidth < W && u.p.renderHeight < H,
                    what: at + "s " + s + ": the picture read is the display's " + u.w + " x " + u.h + ", the 3D frame " +
                          u.p.renderWidth + " x " + u.p.renderHeight});
        host.check({ok: u.g.nonFinite === 0, what: at + "s " + s + ": every value finite (" + u.g.nonFinite + " not)"});
        for (let c = 0; c < 3; ++c)
            host.check({ok: u.g.min[c] === N[c] && u.g.max[c] === N[c],
                        what: at + "s " + s + ": channel " + "rgb"[c] + " reads " + u.g.min[c] + " .. " + u.g.max[c] +
                              " for N " + N[c] + " (the law: exactly N)"});
    }
    engine.view.destroy(view);
    engine.scene.destroy(scene);
});
