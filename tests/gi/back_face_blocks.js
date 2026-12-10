// gi.back_face_blocks (GATHER-TRUTH-1 stage 9b; the architect's back-face law, 2026-12-08) — THE BACK OF A ONE-SIDED
// SURFACE IS THE INSIDE OF A SOLID: a ray that meets it is BLOCKED and the hit answers NO LIGHT (no direct, no emission,
// no bounce) in every reader - one test in the shared hit read (jah_rq_hit_radiance.glsl jahHitIsBack). Run by jahengine
// (--test-doors: the arm reflect.screenOff, the reflection's rays alone).
// THE FIXTURE: a closed room (unit-cube slabs: x -2..2, y 0..3, z -6..0) whose +z wall is ONE ONE-SIDED QUAD, its wound
// normal +z: OUTWARD - so every ray from inside meets its BACK. The quad is EMISSIVE (3, 3, 3) and the world holds no
// other light (no lamp, no sky, no ambient): its front lights nothing (nothing lies past it), so the room's only path to
// light is a reader answering the quad's back. The floor's left half matte (the screen-probe gather answers it), its
// right half a mirror (metal, roughness 0: the reflection's ray answers it). The eye inside looks at the quad over the
// floor (the raster culls the back: the quad is not drawn).
// THE LAW, three cases, every view's own picture after FRAMES frames:
//   (1) THE BACK BLOCKS: the room with its emissive one-sided quad reads the SAME DISPLAY CODES at every pixel as the same
//       room with the quad's emission 0 (the back answers 0 light: exact codes, not a bar);
//   (2) THE CONTROL - a TWO-SIDED TWIN answers its light: the same room, the quad two-sided (engine.node.setFaceCull
//       "twoSided": its back is its surface), lights the matte floor (the gather) and the mirror floor (the reflection)
//       above zero (each region's mean, in codes);
//   (3) A FAR HIT IS NEVER A BACK (no wound normal: the far copy names no near row): a mirror 3 m in front of the eye and,
//       93 m along the reflected rays (past the near length - one 16 m cascade: 55 m), a 40 x 30 m emissive one-sided
//       quad showing the mirror its BACK reads the same codes as its two-sided twin there, above zero.
// RED ONCE (spikes/gt1-9b/red-once/gi.back_face_blocks.txt): the shared test removed (jahHitSurfIsBack false) - the
// one-sided room's matte floor and mirror read the quad's emission (the store read's emissive at the back).
// 160 x 96 a view, five views drawn together; FRAMES frames.
const W = 160, H = 96, FRAMES = 40, EMIT = 3;
host.check({ok: engine.arm({name: "reflect.screenOff", value: 1}), what: "the reflection's rays alone (reflect.screenOff)"});

// ONE QUAD (two triangles, counter-clockwise seen from +z: its wound normal +z - Ogre's front)
function quadMesh(scene) {
    return engine.mesh.create(scene, {positions: [-1, -1, 0, 1, -1, 0, 1, 1, 0, -1, 1, 0],
                                      normals: [0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1],
                                      uvs: [0, 1, 1, 1, 1, 0, 0, 0], indices: [0, 1, 2, 0, 2, 3]});
}
function slab(scene, cube, material, position, scale) {
    const n = engine.node.create(scene);
    host.check({ok: engine.node.attachMesh(scene, n, {mesh: cube, material}), what: "a slab exists"});
    engine.node.setTransform(scene, n, {position, scale});
}
function newView(name) {
    const view = engine.view.createOffscreen({name, width: W, height: H, background: [0, 0, 0, 1]});
    const scene = engine.scene.create(name);
    engine.view.setScene(view, {scene});
    engine.scene.setAmbient(scene, {upper: [0, 0, 0, 1], lower: [0, 0, 0, 1]});
    host.check({ok: engine.scene.setSky(scene, {mode: "noSky"}), what: name + ": no sky"});
    return {view, scene};
}
function quad(scene, emissive, twoSided, position, scale) {
    const q = engine.node.create(scene);
    host.check({ok: engine.node.attachMesh(scene, q, {mesh: quadMesh(scene),
                    material: engine.material.createPbr(scene, {albedo: [0.5, 0.5, 0.5, 1], roughness: 0.9, metalness: 0,
                                                                emissive: [emissive, emissive, emissive, 1]})}),
                what: "the quad exists"});
    engine.node.setTransform(scene, q, {position, scale});
    if (twoSided) {
        engine.takeLastError();
        engine.node.setFaceCull(scene, q, "twoSided");
        const why = engine.takeLastError();
        host.check({ok: !why, what: "the quad two-sided (its material's cull twin)" + (why ? ": " + why : "")});
    }
}
function gi(name, scene, view) {
    host.check({ok: engine.gi.set(scene, {mode: "vct", quality: "epic", bounces: true,
                                          cascades: [{halfSize: 16, resolution: 64, stepCells: 0}]}),
                what: name + ": GI builds"});
    engine.view.setPostFx(view, {allowOffscreen: true, ssr: 2});
    engine.view.declareRoutes(view, {gather: true, reflection: true, store: true});
}
// THE ROOM: inside x -2..2, y 0..3, z -6..0; the quad the +z wall, a little wider than the opening (into the walls)
function room(name, emissive, twoSided) {
    const {view, scene} = newView(name);
    const cube = engine.mesh.unitCube(scene);
    const plaster = engine.material.createPbr(scene, {albedo: [0.6, 0.6, 0.6, 1], roughness: 0.9, metalness: 0});
    const mirror = engine.material.createPbr(scene, {albedo: [0.9, 0.9, 0.9, 1], roughness: 0.0, metalness: 1});
    slab(scene, cube, plaster, [-1.1, -0.1, -3.1], [2.2, 0.2, 6.2]);   // the floor's matte half (x < 0)
    slab(scene, cube, mirror, [1.1, -0.1, -3.1], [2.2, 0.2, 6.2]);     // ...its mirror half (x > 0)
    slab(scene, cube, plaster, [0, 3.1, -3.1], [4.4, 0.2, 6.2]);       // the roof
    slab(scene, cube, plaster, [-2.1, 1.5, -3.0], [0.2, 3.0, 6.0]);    // -x
    slab(scene, cube, plaster, [2.1, 1.5, -3.0], [0.2, 3.0, 6.0]);     // +x
    slab(scene, cube, plaster, [0, 1.5, -6.1], [4.4, 3.4, 0.2]);       // -z
    quad(scene, emissive, twoSided, [0, 1.5, 0], [2.2, 1.7, 1]);       // +z: THE QUAD, its front outward
    engine.view.lookAt(view, {eye: [0, 1.6, -5.4], target: [0, 0.5, -0.5]});
    gi(name, scene, view);
    return view;
}
// THE FAR CASE: the eye at the origin facing a mirror 3 m away; the quad 93 m along the reflected rays, its back to them
function farCase(name, twoSided) {
    const {view, scene} = newView(name);
    const cube = engine.mesh.unitCube(scene);
    slab(scene, cube, engine.material.createPbr(scene, {albedo: [0.9, 0.9, 0.9, 1], roughness: 0.0, metalness: 1}),
         [0, 1.6, -3.0], [12, 8, 0.05]);
    quad(scene, EMIT, twoSided, [0, 1.6, 90], [20, 15, 1]);
    engine.view.lookAt(view, {eye: [0, 1.6, 0], target: [0, 1.6, -3]});
    gi(name, scene, view);
    return view;
}
const views = {one: room("back_one", EMIT, false), off: room("back_off", 0, false), two: room("back_two", EMIT, true),
               farOne: farCase("back_far_one", false), farTwo: farCase("back_far_two", true)};
engine.frames(FRAMES);
const shots = {};
for (const k of Object.keys(views)) {
    shots[k] = engine.view.readPixels({view: views[k]});
    host.check({ok: shots[k].width === W && shots[k].height === H, what: k + " reads back " + shots[k].width + " x " + shots[k].height});
}
// THE EXACT CODES of two pictures over a rectangle: the pixels whose R, G or B differ, and the largest difference
function differ(a, b, x0, y0, x1, y1) {
    const pa = engine.picture.bytes(a.picture), pb = engine.picture.bytes(b.picture);
    let n = 0, worst = 0;
    for (let y = y0; y < y1; ++y)
        for (let x = x0; x < x1; ++x) {
            const i = 4 * (y * W + x);
            let d = 0;
            for (let c = 0; c < 3; ++c) d = Math.max(d, Math.abs(pa[i + c] - pb[i + c]));
            if (d > 0) ++n;
            worst = Math.max(worst, d);
        }
    return {n, worst};
}
function meanCodes(s, x0, y0, x1, y1) {
    const m = engine.picture.mean(s.picture, {x0, y0, x1, y1});
    return (m[0] + m[1] + m[2]) / 3;
}
// the floor's two halves in the room's picture (the lower half; the floor's seam at the middle column left out)
const MATTE = [8, 52, 72, 94], MIRROR = [88, 52, 152, 94];
const one = meanCodes(shots.one, ...MATTE), oneM = meanCodes(shots.one, ...MIRROR);
const law = differ(shots.one, shots.off, 0, 0, W, H);
host.check({ok: law.n === 0,
            what: "(1) THE BACK BLOCKS: the one-sided quad's room reads the codes of the same room with its emission 0 at every " +
                  "pixel (" + law.n + " pixels differ, by " + law.worst + " codes at most; the matte floor's mean " +
                  one.toFixed(3) + ", the mirror's " + oneM.toFixed(3) + ")"});
const twoMatte = meanCodes(shots.two, ...MATTE), twoMirror = meanCodes(shots.two, ...MIRROR);
host.check({ok: twoMatte > 1, what: "(2) CONTROL, the gather: the two-sided twin lights the matte floor (mean " +
                                    twoMatte.toFixed(3) + " codes) above a code"});
host.check({ok: twoMirror > 1, what: "(2) CONTROL, the reflection: the two-sided twin shows in the mirror floor (mean " +
                                     twoMirror.toFixed(3) + " codes) above a code"});
// THE FAR CASE: the mirror's middle (the far quad's image)
const FAR = [40, 24, 120, 72];
const farLaw = differ(shots.farOne, shots.farTwo, ...FAR), farMean = meanCodes(shots.farOne, ...FAR);
host.check({ok: farLaw.n === 0 && farMean > 1,
            what: "(3) A FAR HIT IS NEVER A BACK: the far one-sided quad's back in the mirror reads its two-sided twin's codes (" +
                  farLaw.n + " pixels differ, by " + farLaw.worst + " at most) and its light (mean " + farMean.toFixed(3) +
                  " codes) above a code"});
for (const k of Object.keys(shots))
    engine.picture.release(shots[k].picture);
