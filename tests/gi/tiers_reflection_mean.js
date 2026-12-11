// gi.tiers_reflection_mean — THE REFLECTION's MEAN DOES NOT DEPEND ON THE TIER (OLDWAYS-O4: SPECS/team/architect/
// DECISION-old-ways-out.md section 3's O4 test, its second half; the lead's ruling 2026-12-11). Run by jahengine
// (--test-doors: the arms reflect.screenOff and reflect.restReference).
//
// THE LAW. The traced reflection is ONE unbiased estimator at every tier; a tier changes only its sample counts (the
// trace's resolution: one ray per 2x2 block at Low and Medium, every pixel at Epic - GiQualityFacts::reflectTrace, fed
// as the view's ssr 1 / 2 the way SceneMirror feeds it; the rest's rays a frame, reflectRestRays 1 / 4; the stores'
// resolutions). An unbiased estimator's MEAN does not depend on its sample count, so a MIRROR BALL's reflected radiance,
// averaged over the ball, reads at Low and at Medium what it reads at Epic.
// THE MEASURE, in radiance (the views' float readback): the rays alone (reflect.screenOff: the screen march would answer
// the on-screen hits for every tier alike and hide the trace) and the rest's reference (reflect.restReference: each
// texel's raw samples averaged UNFILTERED - a denoiser's compression cannot bias it), over FRAMES frames; the ball's
// interior seen as 4 x 4 pixel blocks (each block holds whole 2x2 trace groups, so the half-resolution upsample correlates
// no two blocks); per block d = tier - Epic (the scene's own variation over the ball cancels in a pair), the mean of d and
// its SE = sd(d) / sqrt(blocks): the two tiers' sample noises COMBINED (Var d = Var tier + Var Epic, independent draws).
// THE BAR: |mean d| <= max(4 x SE, 1 % of Epic's mean). 4 SE: a true pair misreads 6e-5 of the time (two-sided normal),
// so the bar never reds on noise. 1 % of the mean: the floor under which a difference is not one the eye can see (a
// luminance step under 1 % is below the ~2 % Weber threshold) - it covers the half-resolution upsample's second-order
// term (one ray per 2x2 block reconstructs the pixel; its mean over a region is preserved to first order only, the
// radiance's curvature over a two-pixel footprint is not zero on a curved mirror), which is no estimator bias.
// CONTROL above zero: the reflection IS in the region - Epic with the wall BEHIND THE CAMERA white instead of blue (a wall
// no pixel sees but through the ball: only the traced rays reach it) differs from Epic by more than 4 SE of that pair
// (else the law would hold vacuously on the analytic highlight alone). (The SSR row OFF was the first control: 0.654 against
// 0.612, -4.94 SE - the fallback's mean is too near the trace's to be a control with margin.)
// THE FIXTURE: a closed room (5 x 4 x 9 m: a grey floor, a red and a green side wall, white back wall and ceiling, a blue
// wall behind the camera) lit by one point lamp, a metal mirror ball (radius 0.8, roughness 0) on the floor, the camera
// 3.5 m in front of it at its height. Four scenes, one view each, rendered together: Low, Medium, Epic (the SSR row on)
// and Epic with the white wall. 320 x 180, 45 degrees vertical: the ball's disc is ~51 px in radius about the centre (f = 90 /
// tan 22.5 = 217 px; 217 x tan(asin(0.8 / 3.5))); its interior square +-28 px = blocks [33, 47) x [16, 29).
// RED ONCE (spikes/oldways-o4/red-once/gi.tiers_reflection_mean.txt): the Low view fed without its trace (ssr 0) reds
// the Low pair.
const W = 320, H = 180, FRAMES = 600;
const BLOCKS = [33, 47, 16, 29];
host.check({ok: engine.arm({name: "reflect.screenOff", value: 1}), what: "the rays alone (reflect.screenOff)"});
host.check({ok: engine.arm({name: "reflect.restReference", value: 1}), what: "the rest reference"});

// A UV sphere of radius 1 about the origin (its normals its positions), counter-clockwise seen from outside.
function sphereMesh(scene) {
    const RINGS = 32, SEGS = 64, positions = [], normals = [], uvs = [], indices = [];
    for (let r = 0; r <= RINGS; ++r) {
        const th = Math.PI * r / RINGS, y = Math.cos(th), s = Math.sin(th);
        for (let g = 0; g <= SEGS; ++g) {
            const ph = 2 * Math.PI * g / SEGS, x = s * Math.cos(ph), z = -s * Math.sin(ph);
            positions.push(x, y, z);
            normals.push(x, y, z);
            uvs.push(g / SEGS, r / RINGS);
        }
    }
    for (let r = 0; r < RINGS; ++r)
        for (let g = 0; g < SEGS; ++g) {
            const a = r * (SEGS + 1) + g, b = a + SEGS + 1;
            indices.push(a, b, a + 1, a + 1, b, b + 1);
        }
    return engine.mesh.create(scene, {positions, normals, uvs, indices});
}
function box(scene, cube, albedo, position, scale) {
    const n = engine.node.create(scene);
    host.check({ok: engine.node.attachMesh(scene, n, {mesh: cube,
                    material: engine.material.createPbr(scene, {albedo, metalness: 0, roughness: 0.9})}),
                what: "a wall exists"});
    engine.node.setTransform(scene, n, {position, scale});
}
function build(name, quality, ssr, behind) {
    const view = engine.view.createOffscreen({name, width: W, height: H, background: [0, 0, 0, 1]});
    const scene = engine.scene.create(name);
    engine.view.setScene(view, {scene});
    engine.scene.setAmbient(scene, {upper: [0.02, 0.02, 0.025, 1], lower: [0.01, 0.01, 0.01, 1]});
    host.check({ok: engine.gi.set(scene, {mode: "vct", quality, bounces: true}), what: name + ": GI builds"});
    const cube = engine.mesh.unitCube(scene);
    box(scene, cube, [0.5, 0.5, 0.5, 1], [0, -0.1, 0], [5.4, 0.2, 9.4]);          // the floor
    box(scene, cube, [0.8, 0.8, 0.8, 1], [0, 4.1, 0], [5.4, 0.2, 9.4]);           // the ceiling
    box(scene, cube, [0.8, 0.15, 0.1, 1], [-2.6, 2, 0], [0.2, 4, 9.4]);           // red, left
    box(scene, cube, [0.15, 0.7, 0.15, 1], [2.6, 2, 0], [0.2, 4, 9.4]);           // green, right
    box(scene, cube, [0.8, 0.8, 0.8, 1], [0, 2, -4.6], [5.4, 4, 0.2]);            // white, the back
    box(scene, cube, behind, [0, 2, 4.6], [5.4, 4, 0.2]);                         // behind the camera (blue)
    const ball = engine.node.create(scene), lamp = engine.node.create(scene);
    host.check({ok: engine.node.attachMesh(scene, ball, {mesh: sphereMesh(scene),
                    material: engine.material.createPbr(scene, {albedo: [0.95, 0.95, 0.95, 1], metalness: 1.0,
                                                                roughness: 0.0})}),
                what: name + ": the mirror ball exists"});
    engine.node.setTransform(scene, ball, {position: [0, 0.8, 0], scale: [0.8, 0.8, 0.8]});
    engine.node.setTransform(scene, lamp, {position: [0, 3.2, 1.5]});
    host.check({ok: engine.light.set(scene, lamp, {type: "point", colour: [1, 1, 1, 1], intensity: 8, range: 20,
                                                   sourceRadius: 0.05, castShadows: true}),
                what: name + ": the lamp"});
    engine.view.setPostFx(view, {allowOffscreen: true, ssr, hdrReadback: true});
    engine.view.lookAt(view, {eye: [0, 0.8, 3.5], target: [0, 0.8, 0]});
    engine.view.declareRoutes(view, {gather: true, reflection: true, store: true});
    return view;
}
const BLUE = [0.1, 0.2, 0.8, 1], WHITE = [0.9, 0.9, 0.9, 1];
const views = [build("mean_low", "low", 1, BLUE), build("mean_medium", "medium", 1, BLUE), build("mean_epic", "epic", 2, BLUE),
               build("mean_epic_white", "epic", 2, WHITE)];
engine.frames(FRAMES);
const shots = views.map(v => engine.view.readPixels({view: v, content: "radiance"}));
for (const s of shots)
    host.check({ok: s.width === W && s.height === H, what: "a view's radiance reads back " + s.width + " x " + s.height});
function blocks(s) {
    const out = [];
    for (let by = BLOCKS[2]; by < BLOCKS[3]; ++by)
        for (let bx = BLOCKS[0]; bx < BLOCKS[1]; ++bx) {
            const m = engine.radiance.mean(s.radiance, {x0: 4 * bx, y0: 4 * by, x1: 4 * bx + 4, y1: 4 * by + 4});
            out.push((m[0] + m[1] + m[2]) / 3);
        }
    return out;
}
// the paired difference's mean and SE
function pair(a, b) {
    const d = a.map((x, i) => x - b[i]);
    const n = d.length, mean = d.reduce((s, x) => s + x, 0) / n;
    const sd = Math.sqrt(d.reduce((s, x) => s + (x - mean) * (x - mean), 0) / (n - 1));
    return {mean, se: sd / Math.sqrt(n), a: a.reduce((s, x) => s + x, 0) / n, b: b.reduce((s, x) => s + x, 0) / n, n};
}
const [low, medium, epic, epicWhite] = shots.map(blocks);
for (const [tag, t] of [["low", low], ["medium", medium]]) {
    const p = pair(t, epic), bar = Math.max(4 * p.se, 0.01 * Math.abs(p.b));
    console.log("-- " + tag + ": mean " + p.a.toPrecision(6) + " epic " + p.b.toPrecision(6) + " d " + p.mean.toPrecision(4) +
                " SE " + p.se.toPrecision(3) + " bar " + bar.toPrecision(4) + " (" + p.n + " blocks)");
    host.check({ok: Math.abs(p.mean) <= bar,
                what: tag + ": the ball's reflected mean " + p.a.toPrecision(6) + " against Epic's " + p.b.toPrecision(6) +
                      ", a difference of " + p.mean.toPrecision(4) + " (" + (p.se > 0 ? (p.mean / p.se).toFixed(2) : "-") +
                      " x the paired SE " + p.se.toPrecision(3) + ", " + p.n + " blocks) within max(4 SE, 1 % of the mean) = " +
                      bar.toPrecision(4)});
}
const c = pair(epicWhite, epic);
console.log("-- control: white " + c.a.toPrecision(6) + " blue " + c.b.toPrecision(6) + " d " + c.mean.toPrecision(4) +
            " SE " + c.se.toPrecision(3));
host.check({ok: Math.abs(c.mean) > 4 * c.se,
            what: "CONTROL: the traced reflection is in the ball - Epic with the wall behind the camera white " +
                  c.a.toPrecision(6) + " against blue " +
                  c.b.toPrecision(6) + ", " + (c.se > 0 ? (c.mean / c.se).toFixed(2) : "-") + " x the paired SE " +
                  c.se.toPrecision(3)});
for (const s of shots)
    engine.radiance.release(s.radiance);
