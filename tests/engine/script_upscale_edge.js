// upscale.edge — THE UPSAMPLE KEEPS AN EDGE SHARP (UPSCALER-U1 d, the design's L4; DESIGN-upscaler.md section 2). Run by
// jahengine (the engine's own script host, no Studio, no Qt).
//
// THE LAW. A straight edge at 30 degrees from the vertical, upsampled from render scale 0.5 by JahUpscale_cs.glsl's
// step 1 (the edge-adaptive upsample, the sharpen off: the measuring arm upscale.sharpen at 0), keeps its 10-90 % width
// ACROSS THE EDGE under 1.5 output pixels (the design's bar; bilinear reads about 2.3).
// THE WIDTH ACROSS THE EDGE (the slanted-edge method): the 32 display rows about the middle; on each, the green channel
// normalised from the background B (0) to the slab E (1) and its first crossing of 0.5 from the background's side
// (linear between pixels); a line fitted to those 32 points (least squares, x on y); every pixel of the rows within 6
// px of the line binned by its centre's signed distance to it (1/4 px bins); the bins' means are the edge's profile
// across it, and the width is the distance between its 0.1 and 0.9 crossings (linear between bins). WHY NOT A ROW's
// OWN CROSSINGS: the 3D frame is point-sampled, so the edge it holds is a staircase of 2-px steps; a row crosses a
// stair's tread, not the edge, and a kernel that follows the edge's direction is read wider there than across it (a
// CPU model of this kernel on this edge: 1.70 along the rows x cos 30, 1.31-1.36 across over eight sub-pixel placings
// of the edge; the card reads the model's own number). THE FLOOR: the staircase itself (the 3D frame's texels
// repeated, nearest-neighbour) reads 1.25-1.30 across - no upsample of a point-sampled edge reads below it; bilinear
// 2.28-2.31 (the model, spikes/upscaler-u1e/sim_edge.py, sim_fit.py).
// THE PICTURE: an emissive slab E (albedo 0, no ambient, no light) on a background B, its left edge through the
// frame's centre at 30 degrees, the slab to its right; every other edge outside the frame.
// THE CONTROLS (above zero): every measured row crosses 0.5 (the edge is in each row); the fitted line's slope is
// tan 30 degrees within its derived bound SLOPE_BAR below (the measured edge is the scripted one); the profile
// reaches below 0.1 and above 0.9; the
// display is the display's size while the 3D frame is half of it; and the shipped kernel (the sharpen on) is read too,
// its width printed beside (a number, no bar: the sharpen's law is upscale.sharpen_hull's).
// RED ONCE (spikes/upscaler-u1e/red-once/upscale.edge.txt): step 1 back to the bilinear of U1-c - its width printed.

const W = 100, H = 60, S = 0.5;
const B = [4, 2, 6, 1];
const view = engine.view.createOffscreen({name: "upscale-edge", width: W, height: H, background: B});
const scene = engine.scene.create("upscale-edge");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: [0, 0, 0, 1], lower: [0, 0, 0, 1]});
const cube = engine.mesh.unitCube(scene);
const slab = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, slab, {mesh: cube,
                    material: engine.material.createPbr(scene, {albedo: [0, 0, 0, 1], emissive: [145, 136, 151, 1],
                                                                metalness: 0, roughness: 1})}),
            what: "the slab exists"});
// a 4 x 4 slab turned 30 degrees about the view axis, its left edge's middle (local (-2, 0) -> (-2 cos 30, -2 sin 30))
// at the origin: the edge runs along (-sin 30, cos 30), 30 degrees from the vertical
const C30 = Math.cos(Math.PI / 6), S30 = Math.sin(Math.PI / 6);
engine.node.setTransform(scene, slab, {position: [2 * C30, 2 * S30, 0], scale: [4, 4, 0.2],
                                       rotation: [0, 0, Math.sin(Math.PI / 12), Math.cos(Math.PI / 12)]});
engine.view.setCamera(view, {position: [0, 0, 3], orientation: [0, 0, 0, 1]});
engine.view.setPostFx(view, {allowOffscreen: true, hdrReadback: true, renderScale: S});

const Y0 = (H >> 1) - 16, Y1 = (H >> 1) + 16;
// THE SLOPE CONTROL's BAR (derived, never fitted): a row's 0.5 crossing lies within DEV output px of the true edge -
// the 3D frame's staircase puts the step within half an input texel (p / 2, p = 1 / S output px) of the line at its
// texel row's centre, and the line runs p / 2 x tan 30 more between that centre and a display row. A least-squares
// slope over rows y with errors bounded by DEV is off by at most DEV x sum|y - mean y| / sum (y - mean y)^2.
const DEV = 0.5 / S * (1 + Math.tan(Math.PI / 6));
const SLOPE_BAR = (() => {
    const m = (Y0 + Y1 - 1) / 2;
    let a = 0, q = 0;
    for (let y = Y0; y < Y1; ++y) { a += Math.abs(y - m); q += (y - m) * (y - m); }
    return DEV * a / q;
})();

function width(sharpen) {
    engine.arm({name: "upscale.sharpen", value: sharpen});
    engine.frames(3);
    const p = engine.view.published(view, {select: ["renderWidth", "renderHeight"]});
    const r = engine.view.readPixels({view, content: "radiance"});
    host.check({ok: r !== null && r.width === W && r.height === H && p.renderWidth === Math.ceil(W * S),
                what: "sharpen " + sharpen + ": the picture read is the display's " + (r ? r.width + " x " + r.height :
                      "nothing: " + host.lastError()) + ", the 3D frame " + p.renderWidth + " x " + p.renderHeight});
    const g = engine.radiance.range(r.radiance, {x0: 0, y0: 0, x1: W, y1: H});
    const lo = B[1], hi = g.max[1];
    const t = [];
    for (let y = Y0; y < Y1; ++y) {
        const row = [];
        for (let x = 0; x < W; ++x)
            row.push((engine.radiance.mean(r.radiance, {x0: x, y0: y, x1: x + 1, y1: y + 1})[1] - lo) / (hi - lo));
        t.push(row);
    }
    engine.radiance.release(r.radiance);
    // the edge's 0.5 crossing on each row (pixel centres at x + 0.5), and the line through them: x = a + b y
    const pts = [];
    t.forEach((row, k) => {
        for (let x = 1; x < W; ++x)
            if (row[x] >= 0.5 && row[x - 1] < 0.5) {
                pts.push([x - 0.5 + (0.5 - row[x - 1]) / (row[x] - row[x - 1]), Y0 + k + 0.5]);
                return;
            }
    });
    host.check({ok: pts.length === Y1 - Y0, what: "sharpen " + sharpen + ": the control - " + pts.length + " of " +
                                                  (Y1 - Y0) + " rows cross the edge (B " + lo + " .. E " + hi + ")"});
    const n = pts.length, my = pts.reduce((s, q) => s + q[1], 0) / n, mx = pts.reduce((s, q) => s + q[0], 0) / n;
    const b = pts.reduce((s, q) => s + (q[1] - my) * (q[0] - mx), 0) / pts.reduce((s, q) => s + (q[1] - my) ** 2, 0);
    const a = mx - b * my, norm = Math.sqrt(1 + b * b);
    host.check({ok: Math.abs(Math.abs(b) - Math.tan(Math.PI / 6)) <= SLOPE_BAR,
                what: "sharpen " + sharpen + ": the control - the fitted edge's slope " + Math.abs(b).toFixed(4) +
                      " is tan 30 (" + Math.tan(Math.PI / 6).toFixed(4) + ") within " + SLOPE_BAR.toFixed(4)});
    // the profile across the edge: every pixel within 6 px, by its signed distance (positive on the slab's side)
    const bins = new Map();
    t.forEach((row, k) => row.forEach((v, x) => {
        const d = (x + 0.5 - (a + b * (Y0 + k + 0.5))) / norm;
        if (Math.abs(d) > 6) return;
        const key = Math.round(d * 4);
        const e = bins.get(key) || [0, 0];
        bins.set(key, [e[0] + v, e[1] + 1]);
    }));
    const prof = [...bins.keys()].sort((u, v) => u - v).map(key => [key / 4, bins.get(key)[0] / bins.get(key)[1]]);
    const at = level => {
        for (let i = 1; i < prof.length; ++i)
            if (prof[i][1] >= level && prof[i - 1][1] < level)
                return prof[i - 1][0] + (level - prof[i - 1][1]) / (prof[i][1] - prof[i - 1][1]) *
                                        (prof[i][0] - prof[i - 1][0]);
        return null;
    };
    const w10 = at(0.1), w90 = at(0.9);
    host.check({ok: w10 !== null && w90 !== null,
                what: "sharpen " + sharpen + ": the control - the profile across the edge reaches below 0.1 and above " +
                      "0.9 (" + prof[0][1].toFixed(3) + " .. " + prof[prof.length - 1][1].toFixed(3) + ")"});
    return w10 !== null && w90 !== null ? w90 - w10 : Infinity;
}

const up = width(0);
host.check({ok: up < 1.5, what: "THE LAW: the upsample's 10-90 % width across a 30-degree edge at s " + S + " is " +
                                up.toFixed(3) + " output px (bar 1.5; the point-sampled staircase's own floor 1.25-1.30)"});
const shipped = width(1);
host.check({ok: Number.isFinite(shipped), what: "the shipped kernel (the sharpen on) reads " + shipped.toFixed(3) + " output px"});
engine.arm({name: "upscale.sharpen", value: 1});
