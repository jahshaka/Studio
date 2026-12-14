// upscale.constant — THE UPSCALE KEEPS A CONSTANT FIELD (UPSCALER-U1 c, the design's L1; DESIGN-upscaler.md section 2).
// Run by jahengine (the engine's own script host, no Studio, no Qt).
//
// THE LAW (exact arithmetic, a partition of unity). Below render scale 1 the chain's last linear picture is taken to the
// display by JahUpscale_cs.glsl: the upsample's four weights sum to one (bilinear: (1 - fx)(1 - fy) + fx (1 - fy) +
// (1 - fx) fy + fx fy = 1), and the sharpen is (e + w (b + d + f + h)) / (1 + 4 w), which is e when the five are equal,
// whatever w; the compressed range c / (1 + max c) and its inverse c' / (1 - max c') are an exact pair. So a UNIFORM
// field N comes out as N, up to the 32-bit float arithmetic of those steps (a few float ulps, 2^-23 relative) and the
// two half-float stores (the intermediate and the display picture hold LINEAR radiance). N is itself a half float (the
// scene target is RGBA16F), and a value a few float ulps from a half float rounds back to it at either store - so the
// bar is ONE HALF-FLOAT STEP at N's exponent (the design's "within one half-float step"; the arithmetic says 0), read on
// EVERY pixel of the display picture (engine.radiance.range: the least and the greatest of each channel).
// THE FIELD: the view's background clear, no geometry - [3.5, 1.25, 0.0625], every channel a half float and one above 1,
// so the compressed range is not the identity.
// THE CONTROL (above zero): at s = 1 the field reads uniform (least = greatest) and above zero in every channel, and at
// each s < 1 the radiance picture read is the DISPLAY's size while the 3D frame is not (the upscale ran: the picture
// read is its output, jahSceneDisplay - OgreChain.cpp's radiance readback reads it below 1).
// RED ONCE (spikes/upscaler-u1c/red-once/upscale.constant.txt): the sharpen's normalisation dropped (out = e + w (b + d +
// f + h)) - a uniform field reads e (1 + 4 w).

const W = 97, H = 61;
const BG = [3.5, 1.25, 0.0625, 1];
const view = engine.view.createOffscreen({name: "upscale-constant", width: W, height: H, background: BG});
const scene = engine.scene.create("upscale-constant");
engine.view.setScene(view, {scene});
engine.view.setCamera(view, {position: [0, 0, 4], orientation: [0, 0, 0, 1]});
const ALL = {x0: 0, y0: 0, x1: W, y1: H};

function field(s) {
    engine.view.setPostFx(view, {allowOffscreen: true, hdrReadback: true, renderScale: s});
    engine.frames(3);
    const p = engine.view.published(view, {select: ["renderWidth", "renderHeight"]});
    const r = engine.view.readPixels({view, content: "radiance"});
    host.check({ok: r !== null, what: "s " + s + ": the radiance picture reads back" + (r ? "" : ": " + host.lastError())});
    const g = engine.radiance.range(r.radiance, ALL);
    engine.radiance.release(r.radiance);
    return {p, w: r.width, h: r.height, g};
}

const n = field(1.0);
const N = [0, 1, 2].map(c => n.g.min[c]);
host.check({ok: [0, 1, 2].every(c => n.g.min[c] === n.g.max[c] && n.g.min[c] > 0) && n.g.nonFinite === 0,
            what: "THE CONTROL: at s 1 the field is uniform and above zero: min " + JSON.stringify(n.g.min) + ", max " +
                  JSON.stringify(n.g.max) + ", non-finite " + n.g.nonFinite});
host.check({ok: Math.max(N[0], N[1], N[2]) > 1, what: "the field's brightest channel is above 1 (" + N + ")"});

function halfStep(x) { return Math.pow(2, Math.floor(Math.log2(x)) - 10); }
for (const s of [0.5, 0.8]) {
    const u = field(s);
    host.check({ok: u.w === W && u.h === H && u.p.renderWidth < W && u.p.renderHeight < H,
                what: "s " + s + ": the picture read is the display's " + u.w + " x " + u.h + ", the 3D frame " +
                      u.p.renderWidth + " x " + u.p.renderHeight});
    host.check({ok: u.g.nonFinite === 0, what: "s " + s + ": every value finite (" + u.g.nonFinite + " not)"});
    for (let c = 0; c < 3; ++c) {
        const step = halfStep(N[c]);
        const off = Math.max(Math.abs(u.g.min[c] - N[c]), Math.abs(u.g.max[c] - N[c]));
        host.check({ok: off <= step,
                    what: "s " + s + ": channel " + "rgb"[c] + " reads " + u.g.min[c] + " .. " + u.g.max[c] + " for N " +
                          N[c] + ": at most " + (off / step).toFixed(3) + " of one half step (" + step + ")"});
    }
}
