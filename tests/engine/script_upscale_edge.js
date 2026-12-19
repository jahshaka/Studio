// upscale.edge — THE UPSAMPLE KEEPS AN EDGE SHARP (UPSCALER-U1 d, the design's L4; DESIGN-upscaler.md section 2). Run by
// jahengine (the engine's own script host, no Studio, no Qt).
//
// THE LAW, TWO HALVES. A straight edge at 30 degrees from the vertical, upsampled from render scale 0.5 by
// JahUpscale_cs.glsl's step 1 (the edge-adaptive upsample, the sharpen off: the measuring arm upscale.sharpen at 0):
//  (a) NO BLUR: its 10-90 % width ACROSS THE EDGE is under 1.5 output pixels. 1.5 is the design's INFERRED bar
//      (DESIGN-upscaler.md, U1-d's L4, marked [I]), not derived; bilinear reads about 2.3. Alone it rejects blur but not
//      jaggies: the point-sampled staircase itself (nearest-neighbour) reads 1.28-1.46 by this measure.
//  (b) NO JAGGIES: the RMS distance of the rows' 0.5 crossings about the fitted line is at most R_FOLLOW, DERIVED below
//      (0.336 output px at this slope and scale: the two-row along-edge segment's AVERAGE over placings); the staircase
//      reads 0.559 (closed form).
// THE WIDTH ACROSS THE EDGE (the slanted-edge method): the 32 display rows about the middle; on each, the green channel
// normalised from the background B (0) to the slab E (1) and its first crossing of 0.5 from the background's side
// (linear between pixels); a line fitted to those 32 points (least squares, x on y); every pixel of the rows within 6
// px of the line binned by its centre's signed distance to it (1/4 px bins); the bins' means are the edge's profile
// across it, and the width is the distance between its 0.1 and 0.9 crossings (linear between bins). WHY NOT A ROW's
// OWN CROSSINGS: the 3D frame is point-sampled, so the edge it holds is a staircase of 2-px steps; a row crosses a
// stair's tread, not the edge, and a kernel that follows the edge's direction is read wider there than across it (a
// CPU model of this kernel on this edge: 1.70 along the rows x cos 30, 1.31-1.36 across over eight sub-pixel placings
// of the edge; the card reads the model's own number). Under this measure the staircase itself (the 3D frame's texels
// repeated, nearest-neighbour) reads 1.28-1.46 over four placings and step 1 1.31-1.36, BELOW it at two of the four:
// a staircase passes the width, which is why (b) exists; bilinear 2.30-2.31, a
// non-adaptive Catmull-Rom 2.02-2.06 (the model, spikes/upscaler-u1e/sim_edge.py, sim_fit.py, reader_disc.py).
// THE JAGGY BAR, DERIVED (p = 1 / S = 2 output px a texel, theta = 30 degrees). The 3D frame is point-sampled: a
// texel row holds the edge as one riser, at the texel boundary nearest to where the line crosses that row's centre, so
// the riser's x error e is uniform on [-p/2, p/2) and the next row's is the same wrapped after the line moves tan theta
// of a texel. At s 0.5 the display rows' centres sit 1/4 and 3/4 of the way between two texel rows' centres.
//  - THE STAIRCASE (an upsample that does not follow the edge leaves each display row on its nearer riser): the error
//    is e plus the line's run of p/4 tan theta between that texel row's centre and the display row, so across the
//    edge R_STAIR = cos theta sqrt(p^2 / 12 + (p tan theta / 4)^2) = 0.559 (nearest-neighbour reads 0.54-0.57).
//  - THE REFERENCE, THE SIMPLEST UPSAMPLE THAT FOLLOWS THE EDGE: each display row's crossing on the straight segment
//    joining the risers of the two central texel rows above and below it (the two-row along-edge segment). R_FOLLOW is
//    that segment's EXPECTED crossing RMS over every placing of the edge: cos theta x the RMS of (1 - u) e1 + u e2 over
//    e1 and u in {1/4, 3/4}, integrated below: 0.336. It is an AVERAGE, not a limit every edge-following kernel meets:
//    under this row's 32-row measure the segment itself reads 0.304-0.344 over 4000 placings (over the bar at 24 % of
//    them), and a 4-row along-edge cubic, edge-following too, reads 0.375-0.420 (its negative lobe amplifies the risers'
//    quantisation) (spikes/upscaler-u1e/FINAL-READ-8844df12f.md, (b)). So the bar is a line between "follows the edge at
//    least as well as the two-row segment does on average" and "does not". An isotropic kernel only blurs the stair
//    (bilinear 0.37-0.40, Catmull-Rom 0.42-0.45: both above even the segment's worst); step 1 reads 0.24-0.27.
// THE PICTURE: an emissive slab E (albedo 0, no ambient, no light) on a background B, its left edge through the
// frame's centre at 30 degrees, the slab to its right; every other edge outside the frame.
// THE CONTROLS (above zero): every measured row crosses 0.5 (the edge is in each row); the fitted line's slope is
// tan 30 degrees within its derived bound SLOPE_BAR below (the measured edge is the scripted one); the profile
// reaches below 0.1 and above 0.9; the
// display is the display's size while the 3D frame is half of it; and the shipped kernel (the sharpen on) is read too,
// its width printed beside (a number, no bar: the sharpen's law is upscale.sharpen_hull's).
// RED ONCE (spikes/upscaler-u1e/red-once/): upscale.edge.txt, step 1 back to the bilinear of U1-c - (a) red;
// upscale.edge.jaggies.txt, step 1 made nearest-neighbour - (b) red.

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
// THE JAGGY BARS (the head's derivation): e1 on [-1/2, 1/2) texel by the midpoint rule, e2 = e1 + tan 30 wrapped.
const P = 1 / S, T30 = Math.tan(Math.PI / 6);
const R_STAIR = Math.cos(Math.PI / 6) * Math.sqrt(P * P / 12 + (P * T30 / 4) ** 2);
const R_FOLLOW = (() => {
    const N = 4096;
    let s = 0;
    for (let k = 0; k < N; ++k) {
        const e1 = -0.5 + (k + 0.5) / N, e2 = e1 + T30 - Math.floor(e1 + T30 + 0.5);
        for (const u of [0.25, 0.75]) s += ((1 - u) * e1 + u * e2) ** 2;
    }
    return Math.cos(Math.PI / 6) * P * Math.sqrt(s / (2 * N));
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
    // (b)'s measure: the crossings' RMS distance about the fitted line, across it
    const rms = Math.sqrt(pts.reduce((s, q) => s + ((q[0] - (a + b * q[1])) / norm) ** 2, 0) / n);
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
    return {width: w10 !== null && w90 !== null ? w90 - w10 : Infinity, rms};
}

const up = width(0);
host.check({ok: up.width < 1.5, what: "THE LAW (a), no blur: the upsample's 10-90 % width across a 30-degree edge at s " +
                                      S + " is " + up.width.toFixed(3) + " output px (bar 1.5, the design's inferred bar)"});
host.check({ok: up.rms <= R_FOLLOW, what: "THE LAW (b), no jaggies: the upsample's crossings lie " + up.rms.toFixed(3) +
                                          " output px RMS about the fitted edge (bar " + R_FOLLOW.toFixed(3) +
                                          ", derived; the staircase's own " + R_STAIR.toFixed(3) + ")"});
const shipped = width(1);
host.check({ok: Number.isFinite(shipped.width), what: "the shipped kernel (the sharpen on) reads " +
                                                      shipped.width.toFixed(3) + " output px wide, its crossings " +
                                                      shipped.rms.toFixed(3) + " px RMS"});
engine.arm({name: "upscale.sharpen", value: 1});
