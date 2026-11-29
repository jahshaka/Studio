// engine.service_priority's SEED BOOT (service_priority.py runs it first, then script_service_priority.js): THE ROW PREPARES
// ITS OWN REPLAY (CODING_RULES § 6: a row never relies on what ran before it - batch 4's feature end met a shared engine
// cache another row had emptied, "replay 0/0"). This process draws, each in its own view, (a) the measured boot's own
// atmosphere sky in a view of the same shape and mode - the records the measured frame BOOSTS - and (b) a voxel-GI scene
// the measured boot never draws - records it replays and never asks for, the queue its frame's jobs must overtake (the
// order law; the control's >= 10); its teardown files every record into the row's home cache, which the measured boot loads
// and replays as the REPLAY class. (The sky alone files 3 records: the measured boot then read "replay 1/3", the control and
// the order red - spikes/shader-system-1/w2/b4-fixes/repro-engine.service_priority/.)
const kFrames = 4;   // each pass's frames: enough to ask for every program (the GI's first frames build its volumes)
function offscreen(name) {
    const view = engine.view.createOffscreen({name, width: 64, height: 64, background: [0, 0, 0, 1]});
    const scene = engine.scene.create(name);
    engine.view.setScene(view, {scene});
    engine.view.setAsyncShaders(view, true);
    engine.scene.setAmbient(scene, {upper: [0.2, 0.2, 0.2, 1], lower: [0.2, 0.2, 0.2, 1]});
    const sun = engine.node.create(scene);
    engine.node.setTransform(scene, sun, {rotation: [0, 0, Math.sin(Math.PI / 8), Math.cos(Math.PI / 8)]});
    engine.light.set(scene, sun, {type: "directional", colour: [1, 1, 1, 1], intensity: 2});
    engine.view.lookAt(view, {eye: [5, 3, 5], target: [0, 0, 0]});
    return scene;
}
const sky = offscreen("priority");
host.check({ok: engine.scene.setSky(sky, {mode: "atmosphere"}), what: "the seed's atmosphere sky"});
const gi = offscreen("seed-gi");
const floor = engine.node.create(gi);
host.check({ok: engine.node.attachMesh(gi, floor, {mesh: engine.mesh.unitCube(gi),
                                                   material: engine.material.createPbr(gi, {roughness: 0.9})}),
            what: "the GI scene's floor"});
engine.node.setTransform(gi, floor, {position: [0, -0.1, 0], scale: [20, 0.2, 20]});
host.check({ok: engine.gi.set(gi, {mode: "vct", quality: "low"}), what: "the seed's voxel GI"});
// the frames ask for the programs; the service compiles them (each compile files its record); a frame after the wait
// dispatches what the first ones deferred, and the second wait lands what those asked for
engine.frames(kFrames);
engine.shaders.wait();
engine.frames(kFrames);
engine.shaders.wait();
const s = engine.published({select: ["shaders"]}).shaders;
console.log("info: the seed's frames asked " + s.frameComputeRequests + " compute job(s), " + s.frameComputeResolved +
            " landed");
