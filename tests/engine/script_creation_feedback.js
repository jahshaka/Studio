// engine.creation_feedback's boot (creation_feedback.py runs it twice, says the laws): a Pbs floor under a sun, NO GI
// (the voxel GI's ray gather cost a cold boot 16.9 s of the driver's ray compiles, 22.7 s in all, against 2.1 s
// without it: spikes/shader-system-1/w2b/cf-probe-1.txt, cf-probe-nogi.txt; the Atom's cut still gives the compute
// kind its misses), in a SYNCHRONOUS offscreen view, drawn and waited on; then the compile report and
// the fork's own create bracket (engine.published().shaders: graphicsPsoMs + computePsoMs, RenderSystem's
// JahCompileCosts) are summed and printed as one line; the teardown saves the cache the second boot reads.
const kFrames = 4;
const view = engine.view.createOffscreen({name: "creation-feedback", width: 64, height: 64, background: [0, 0, 0, 1]});
const scene = engine.scene.create("creation-feedback");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: [0.2, 0.2, 0.2, 1], lower: [0.2, 0.2, 0.2, 1]});
const sun = engine.node.create(scene);
engine.node.setTransform(scene, sun, {rotation: [0, 0, Math.sin(Math.PI / 8), Math.cos(Math.PI / 8)]});
engine.light.set(scene, sun, {type: "directional", colour: [1, 1, 1, 1], intensity: 2});
engine.view.lookAt(view, {eye: [5, 3, 5], target: [0, 0, 0]});
const floor = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, floor, {mesh: engine.mesh.unitCube(scene),
                                                      material: engine.material.createPbr(scene, {roughness: 0.9})}),
            what: "the Pbs floor"});
engine.node.setTransform(scene, floor, {position: [0, -0.1, 0], scale: [20, 0.2, 20]});
engine.frames(kFrames);
engine.shaders.wait();
engine.frames(kFrames);
engine.shaders.wait();
const r = engine.shaders.compileReport();
const sh = engine.published().shaders;
const pipes = r.entries.filter(e => e.kind === "graphics" || e.kind === "compute");
const misses = pipes.filter(e => e.outcome === "miss");
const out = {
    feedback: r.feedback, dropped: r.dropped, entries: r.entries.length,
    rays: r.entries.filter(e => e.kind === "ray").length,
    pipes: pipes.length,
    misses: misses.length,
    hits: pipes.filter(e => e.outcome === "hit").length,
    unknown: pipes.filter(e => e.outcome === "unknown").length,
    missMs: misses.reduce((a, e) => a + e.ms, 0),
    costsMs: sh.graphicsPsoMs + sh.computePsoMs,
    layers: r.layers.map(l => ({layer: l.layer, bytes: l.bytes, readMs: l.readMs, loaded: l.loaded})),
};
console.log("CREATION_FEEDBACK " + JSON.stringify(out));
