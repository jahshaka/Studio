// shadercache.compressed's boot (compressed.py runs it three times on one cache and says the laws; corrupt_layer.py,
// shadercache.corrupt_layer.*'s, once per boot of its chain: the same layers, each made to lie): a Pbs floor under a
// sun and the voxel GI's compute (so every compressed layer has entries: microcode, hlms, compute), in a SYNCHRONOUS
// offscreen view, drawn and waited on; then the cache's read is printed, and the teardown saves.
const kFrames = 4;   // each pass's frames: enough to ask for every program (the GI's first frames build its volumes)
const view = engine.view.createOffscreen({name: "compressed", width: 64, height: 64, background: [0, 0, 0, 1]});
const scene = engine.scene.create("compressed");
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
console.log("COMPRESSED compiled=" + s.compiledThisRun + " microcode=" + (s.microcodeLoaded ? 1 : 0) + " hlms=" +
            s.hlmsCachesLoaded + " compute=" + s.computeRecordsLoaded + " notLoaded=" +
            (s.layersNotLoaded.length ? s.layersNotLoaded.join(",") : "-"));
