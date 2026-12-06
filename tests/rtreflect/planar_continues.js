// rtreflect.planar_continues (REFLECT-ESTIMATOR-1 stage 3b; the lead's ruling 8 (b) on stage 1's B2) — A PLANAR MIRROR
// REFLECTS FOR EVERY READER: a ray that meets an ARMED planar mirror (engine.planar.setReflector: Ogre's planar
// reflector - no ray reads it since 3b deleted its instance flag) is answered as at the same mirror DISARMED - the store at the hit and one mirror ray (jahHitRadianceStore's
// near-mirror continuation) - whoever shot it: the reflection's C2 draw, the gather's probe rays, the continuation.
// Run by jahengine (--test-doors: the arms reflect.screenOff and reflect.restReference).
// THE FIXTURE (stage 1's B2, spikes/reflect-estimator-1/s1/b2.js): a glossy metal floor (roughness 0.15: the camera's
// surface, its reflection traced), a ROUGH METAL PLATE (0.5) standing at the floor's far end facing the camera, a MIRROR
// CEILING (metal, roughness 0, a thin plate) over the floor and a point lamp under it; the rest's reference
// (reflect.restReference: raw samples averaged unfiltered; 1,200 frames - the fewest the law needs: its red reads -26 SE), the rays alone (reflect.screenOff). THREE scenes, one view
// each, rendered together (each view's reference is its own): the mirror ARMED, the mirror DISARMED, NO MIRROR.
// THE LAW, in radiance (the views' float readback), over TWO REGIONS - the plate SEEN IN THE FLOOR (the reflection's C2
// runs at the plate: its lobe goes up to the mirror) and the plate SEEN DIRECTLY (above the reflection's cutoff 0.4: the
// probes' lobe, whose rays meet the mirror) - the armed and the disarmed references agree within 4 x the SE of their
// PAIRED difference: d = armed - disarmed per 4 x 4 block (the scene's own variation cancels in a pair; each block is 16
// pixels of independent raw means), SE = sd( d ) / sqrt( blocks ), at 4 SE a true pair misreads 6e-5 of the time.
// CONTROL above zero: the mirror's light IS in both regions - the disarmed reference against the scene with no mirror
// differs by more than 4 SE of that pair (else the law would hold vacuously).
// RED ONCE (spikes/reflect-estimator-1/red-once/rtreflect.planar_continues.txt): the planar branches put back (C2's draw
// and the continuation answering none at a planar hit; the gather's planar hit decoded) - stage 1 measured the armed
// mirror 26.9 % dark in the floor's plate (-85 SE) and 11.5 % at the plate seen directly.
const W = 320, H = 180, FRAMES = 1200;
host.check({ok: engine.arm({name: "reflect.screenOff", value: 1}), what: "the rays alone (reflect.screenOff)"});
host.check({ok: engine.arm({name: "reflect.restReference", value: 1}), what: "the rest reference"});
function build(name, mirrorOn, armed) {
    const view = engine.view.createOffscreen({name, width: W, height: H, background: [0.02, 0.02, 0.025, 1]});
    const scene = engine.scene.create(name);
    engine.view.setScene(view, {scene});
    engine.scene.setAmbient(scene, {upper: [0.02, 0.02, 0.025, 1], lower: [0.01, 0.01, 0.01, 1]});
    host.check({ok: engine.planar.set(scene, {budget: 1, resolution: 256}), what: name + ": planar reflections at budget 1"});
    const cube = engine.mesh.unitCube(scene);
    const floor = engine.node.create(scene), plate = engine.node.create(scene), lamp = engine.node.create(scene);
    host.check({
        ok: engine.node.attachMesh(scene, floor, {mesh: cube,
                material: engine.material.createPbr(scene, {albedo: [0.9, 0.9, 0.9, 1], metalness: 1.0, roughness: 0.15})}) &&
            engine.node.attachMesh(scene, plate, {mesh: cube,
                material: engine.material.createPbr(scene, {albedo: [0.9, 0.9, 0.9, 1], metalness: 1.0, roughness: 0.5})}),
        what: name + ": the floor and the plate exist"});
    engine.node.setTransform(scene, floor, {position: [0, -0.1, 0], scale: [12, 0.2, 14]});
    engine.node.setTransform(scene, plate, {position: [0, 1.0, -3.0], scale: [3, 2, 0.05]});
    if (mirrorOn) {
        const mirror = engine.node.create(scene);
        host.check({ok: engine.node.attachMesh(scene, mirror, {mesh: cube,
                        material: engine.material.createPbr(scene, {albedo: [0.95, 0.95, 0.95, 1], metalness: 1.0,
                                                                    roughness: 0.0})}),
                    what: name + ": the mirror exists"});
        engine.node.setTransform(scene, mirror, {position: [0, 3.0, 0.5], scale: [4, 0.05, 5]});
        host.check({ok: engine.planar.setReflector(scene, mirror, {on: armed}),
                    what: name + ": the mirror " + (armed ? "ARMED" : "DISARMED")});
    }
    engine.node.setTransform(scene, lamp, {position: [0, 2.2, 0.0]});
    host.check({ok: engine.light.set(scene, lamp, {type: "point", colour: [1, 1, 1, 1], intensity: 8, range: 20,
                                                   sourceRadius: 0.05, castShadows: true}),
                what: name + ": the lamp"});
    host.check({ok: engine.gi.set(scene, {mode: "vct", quality: "epic", bounces: true,
                                          cascades: [{halfSize: 16, resolution: 64, stepCells: 0}]}),
                what: name + ": GI builds"});
    engine.view.setPostFx(view, {allowOffscreen: true, ssr: 2, hdrReadback: true});
    engine.view.lookAt(view, {eye: [0, 1.3, 5], target: [0, 0.2, -1]});
    engine.view.declareRoutes(view, {gather: true, reflection: true, store: true});
    return view;
}
const views = [build("planar_armed", true, true), build("planar_disarmed", true, false), build("planar_none", false, false)];
engine.frames(FRAMES);
// each view's 4 x 4 block means (the channels' mean) over a region of blocks [bx0, bx1) x [by0, by1)
const shots = views.map(v => engine.view.readPixels({view: v, content: "radiance"}));
for (const s of shots)
    host.check({ok: s.width === W && s.height === H, what: "a view's radiance reads back " + s.width + " x " + s.height});
function blocks(s, bx0, bx1, by0, by1) {
    const out = [];
    for (let by = by0; by < by1; ++by)
        for (let bx = bx0; bx < bx1; ++bx) {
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
for (const [tag, r] of [["the plate seen in the floor (C2 at the plate)", [32, 48, 24, 34]],
                        ["the plate seen directly (the probes' rays)", [32, 48, 8, 14]]]) {
    const [armed, disarmed, none] = shots.map(s => blocks(s, r[0], r[1], r[2], r[3]));
    const p = pair(armed, disarmed), c = pair(disarmed, none);
    host.check({ok: Math.abs(p.mean) <= 4 * p.se,
                what: tag + ": armed " + p.a.toPrecision(6) + " against disarmed " + p.b.toPrecision(6) + ", " +
                      (p.se > 0 ? (p.mean / p.se).toFixed(2) + " x the paired SE " + p.se.toPrecision(3)
                                : "a difference of " + p.mean.toPrecision(3) + " (the two pictures identical)") +
                      " (" + p.n + " blocks) within 4"});
    host.check({ok: Math.abs(c.mean) > 4 * c.se,
                what: "CONTROL " + tag + ": the mirror's light is there - disarmed " + c.a.toPrecision(6) + " against no mirror " +
                      c.b.toPrecision(6) + ", " + (c.mean / c.se).toFixed(2) + " x the paired SE " + c.se.toPrecision(3)});
}
for (const s of shots)
    engine.radiance.release(s.radiance);
