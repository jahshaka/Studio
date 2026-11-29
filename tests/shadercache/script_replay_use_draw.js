// shadercache.replay_use's DRAWING boot (replay_use.py runs it first and last, says the laws): a Pbs floor under a sun
// and the voxel GI's compute, in a SYNCHRONOUS offscreen view (every frame complete: a cold and a warm boot do the same
// work), drawn and waited on; then the launch's used
// microcode (engine.shaderCacheStats().microcodeUsedThisRun) is printed, and the teardown saves the cache it stamps.
const kFrames = 4;   // each pass's frames: enough to ask for every program (the GI's first frames build its volumes)
const view = engine.view.createOffscreen({name: "replay-use", width: 64, height: 64, background: [0, 0, 0, 1]});
const scene = engine.scene.create("replay-use");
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
host.check({ok: engine.gi.set(scene, {mode: "vct", quality: "low"}), what: "the voxel GI (its compute)"});
engine.frames(kFrames);
engine.shaders.wait();
engine.frames(kFrames);
engine.shaders.wait();
const s = engine.shaderCacheStats();
console.log("REPLAY_USE used=" + s.microcodeUsedThisRun + " entries=" + s.microcodeEntries + " hlms=" +
            s.hlmsCachesLoaded + " compute=" + s.computeRecordsLoaded);
