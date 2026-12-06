// rtreflect.nee_pane_pair (REFLECT-ESTIMATOR-1 ruling 11, the final read's F1) — THE REFLECTION's NEE AND ITS BRDF DRAW
// ESTIMATE ONE LIGHT BEHIND A PANE: a pane of throughput T < 1 attenuates a light the same way on both strategies (the
// BRDF ray folds the panes it crosses, through x the light; the NEE ray carries its panes' T), and no sample is clamped.
// Run by jahengine (--test-doors: the arms reflect.screenOff, reflect.restReference and reflect.nee).
// THE FIXTURE: a glossy metal floor (roughness 0.3: its reflection traced, its lobe wide enough for the NEE to pair), a
// SMALL BRIGHT EMITTER (a 0.2 m cube, emissive 20) standing 2 m ahead, and a FADE PANE (alphaMode Blend, alpha 0.5: T 0.5)
// between it and the camera, floor to ceiling; the emitter seen in the floor through the pane. The rest reference
// (raw samples averaged unfiltered), the rays alone. THREE views one after another, each its own scene and its own
// reference (a view's done reference never restarts): NEE ON (shipped), NEE OFF (reflect.nee 0: the BRDF draw alone -
// the pair's reference), and NEE ON WITHOUT THE PANE (the control).
// THE LAW, in radiance over the floor's band that holds the emitter's reflection (4 x 4 blocks): NEE on = NEE off within
// 4 x the SE of their paired block difference (the scene's own variation cancels in a pair).
// CONTROL above zero: the pane attenuates what reaches the band - the same view without the pane reads brighter by more
// than 4 SE of that pair (else the law would hold with no light behind glass).
// RED ONCE (spikes/reflect-estimator-1/red-once/rtreflect.nee_pane_pair.txt): the NEE ray's throughput and the BRDF
// share's left out (stage 3's text: the light behind the pane read whole by the NEE, the sample clamped at 0).
const W = 320, H = 180, FRAMES = 1200;
host.check({ok: engine.arm({name: "reflect.screenOff", value: 1}), what: "the rays alone (reflect.screenOff)"});
host.check({ok: engine.arm({name: "reflect.restReference", value: 1}), what: "the rest reference"});
function run(name, nee, pane) {
    host.check({ok: engine.arm({name: "reflect.nee", value: nee}), what: name + ": reflect.nee " + nee});
    const view = engine.view.createOffscreen({name, width: W, height: H, background: [0.01, 0.01, 0.012, 1]});
    const scene = engine.scene.create(name);
    engine.view.setScene(view, {scene});
    engine.scene.setAmbient(scene, {upper: [0.01, 0.01, 0.012, 1], lower: [0.005, 0.005, 0.005, 1]});
    const cube = engine.mesh.unitCube(scene);
    const floor = engine.node.create(scene), lamp = engine.node.create(scene);
    host.check({
        ok: engine.node.attachMesh(scene, floor, {mesh: cube,
                material: engine.material.createPbr(scene, {albedo: [0.9, 0.9, 0.9, 1], metalness: 1.0, roughness: 0.3})}) &&
            engine.node.attachMesh(scene, lamp, {mesh: cube,
                material: engine.material.createPbr(scene, {albedo: [0, 0, 0, 1], emissive: [20, 20, 20, 1], roughness: 1.0})}),
        what: name + ": the floor and the emitter exist"});
    engine.node.setTransform(scene, floor, {position: [0, -0.1, 0], scale: [12, 0.2, 14]});
    engine.node.setTransform(scene, lamp, {position: [0, 0.6, -2.0], scale: [0.2, 0.2, 0.2]});
    if (pane) {
        const glass = engine.node.create(scene);
        host.check({ok: engine.node.attachMesh(scene, glass, {mesh: cube,
                        material: engine.material.createPbr(scene, {albedo: [0.5, 0.5, 0.5, 1], roughness: 0.5,
                                                                    alphaMode: "blend", alpha: 0.5})}),
                    what: name + ": the pane exists"});
        engine.node.setTransform(scene, glass, {position: [0, 1.5, -1.5], scale: [8, 3, 0.02]});
    }
    host.check({ok: engine.gi.set(scene, {mode: "vct", quality: "epic", bounces: true,
                                          cascades: [{halfSize: 16, resolution: 64, stepCells: 0}]}),
                what: name + ": GI builds"});
    engine.view.setPostFx(view, {allowOffscreen: true, ssr: 2, hdrReadback: true});
    engine.view.lookAt(view, {eye: [0, 1.0, 4.0], target: [0, 0.2, -1]});
    engine.view.declareRoutes(view, {gather: true, reflection: true, store: true});
    engine.frames(FRAMES);
    const shot = engine.view.readPixels({view, content: "radiance"});
    host.check({ok: shot.width === W && shot.height === H, what: name + ": the radiance reads back"});
    const out = [];
    for (let by = 26; by < 45; ++by)        // the floor's band below the horizon, the emitter's reflection in its middle
        for (let bx = 28; bx < 52; ++bx) {
            const m = engine.radiance.mean(shot.radiance, {x0: 4 * bx, y0: 4 * by, x1: 4 * bx + 4, y1: 4 * by + 4});
            out.push((m[0] + m[1] + m[2]) / 3);
        }
    engine.radiance.release(shot.radiance);
    engine.view.setEnabled(view, false);
    return out;
}
function pair(a, b) {
    const d = a.map((x, i) => x - b[i]);
    const n = d.length, mean = d.reduce((s, x) => s + x, 0) / n;
    const sd = Math.sqrt(d.reduce((s, x) => s + (x - mean) * (x - mean), 0) / (n - 1));
    return {mean, se: sd / Math.sqrt(n), a: a.reduce((s, x) => s + x, 0) / n, b: b.reduce((s, x) => s + x, 0) / n, n};
}
const on = run("nee_pane_on", 1, true), off = run("nee_pane_off", 0, true), open = run("nee_pane_open", 1, false);
const p = pair(on, off), c = pair(open, on);
host.check({ok: p.se > 0 && Math.abs(p.mean) <= 4 * p.se,
            what: "behind the pane: NEE on " + p.a.toPrecision(6) + " against NEE off " + p.b.toPrecision(6) + ", " +
                  (p.se > 0 ? (p.mean / p.se).toFixed(2) : "?") + " x the paired SE " + p.se.toPrecision(3) + " (" + p.n +
                  " blocks) within 4"});
host.check({ok: c.mean > 4 * c.se,
            what: "CONTROL: the pane attenuates the band - without it " + c.a.toPrecision(6) + " against " + c.b.toPrecision(6) +
                  ", " + (c.se > 0 ? (c.mean / c.se).toFixed(2) : "?") + " x the paired SE " + c.se.toPrecision(3)});
