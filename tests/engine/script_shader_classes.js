// engine.shader_classes — THE COUNTS BY CLASS, LIVE (SHADER-SYSTEM-1 7.E). Run by jahengine (the engine's own script host)
// with --test-doors (the slow-service door), COLD: the row's subject is the compiler's REQUESTS, which a warm cache hides
// (a permutation the cache holds is never requested), so it boots on no shared engine cache.
//
// THE LAW, AT REST: the background compiler counts a REQUEST as an entry into a class (frame graphics, frame compute,
// ahead, replay) and a resolve by the class the job is in when it is published (the fork's
// HlmsAsyncCompiler::getJahRequests / getJahResolved, published as engine.published().shaders' eight totals). This scene
// asks nothing AHEAD (no ray route owed, no ahead pass), replays nothing (the row is COLD: no compute record; 7.5) and
// moves nothing, so AT REST (THE SETTLE, below) per class resolved == requests.
// THE SETTLE (BATCH 3, 7.1's rule: an asynchronous-only frame never joins a compute request - irisgl OgreEngine.cpp's
// frame head, _jahSetFrameOwesPicture): a deferred job lands on the service and its DEPENDENT is first requested on the
// frame its site next runs - the atmosphere's chain stops at its first deferred table (OgreAtmosphere.cpp, update()), so
// Transmittance, MultiScatter, SkyView and Aerial are asked one after another; the sky's capture is then convolved (its
// set of mips asked together, OgreSky.cpp convolvePendingIbl) and a material's permutation follows the landed
// environment. So the read waits on the PUBLISHED state: rounds of engine.shaders.wait (the service drained: an event)
// and one frame, until a round's frame asks nothing new and nothing is pending. THE BOUND, kRounds: the chain's depth
// after the first frames - MultiScatter, SkyView, Aerial, the convolution's set, the material that samples it (5,
// measured frames only: spikes/shader-system-1/w2/batch3/measureA.txt, at rest at frame 825) - plus the quiet round: 6.
// A settle not at rest by then FAILS the row. RED ONCE of the settle: one round (the batch 3 split run's own output,
// kept: spikes/shader-system-1/w2/red-once/engine.shader_classes.settle.txt - frame compute 11/12, pending 1).
// THE CONTROL: the asynchronous view's two materials (a PBR floor, an unlit box) are graphics requests and the scene's
// atmosphere sky asks compute permutations (its tables, the IBL convolution; no ray tier): frameGraphicsRequests >= 2, frameComputeRequests >= 1 - above zero, so the
// law is not an empty pass. The slow-service door (shaders.serviceSlow, 20 ms a job) keeps jobs pending across frames.
// RED ONCE (kept: spikes/shader-system-1/w1/red-once/engine.shader_classes.txt): finish() counting every resolve as AHEAD.
// 3 frames, then the settle's rounds (a wait and 1 frame each: the counters as the frame after the wait publishes them).

const view = engine.view.createOffscreen({name: "classes", width: 64, height: 64, background: [0, 0, 0, 1]});
const scene = engine.scene.create("classes");
engine.view.setScene(view, {scene});
engine.view.setAsyncShaders(view, true);
host.check({ok: engine.arm({name: "shaders.serviceSlow", value: 20}), what: "the slow-service door (20 ms a job)"});
engine.scene.setAmbient(scene, {upper: [0.2, 0.2, 0.2, 1], lower: [0.2, 0.2, 0.2, 1]});
const floor = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, floor, {mesh: engine.mesh.unitCube(scene),
                                                      material: engine.material.createPbr(scene, {roughness: 0.9})}),
            what: "a PBR floor"});
engine.node.setTransform(scene, floor, {position: [0, -0.1, 0], scale: [20, 0.2, 20]});
const box = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, box, {mesh: engine.mesh.unitCube(scene),
                                                    material: engine.material.createUnlit(scene, {colour: [1, 0.5, 0.2, 1]})}),
            what: "an unlit box"});
engine.node.setTransform(scene, box, {position: [0, 0.5, 0]});
const sun = engine.node.create(scene);
engine.node.setTransform(scene, sun, {rotation: [0, 0, Math.sin(Math.PI / 8), Math.cos(Math.PI / 8)]});
engine.light.set(scene, sun, {type: "directional", colour: [1, 1, 1, 1], intensity: 2});
engine.view.lookAt(view, {eye: [5, 3, 5], target: [0, 0, 0]});
host.check({ok: engine.scene.setSky(scene, {mode: "atmosphere"}), what: "an atmosphere sky (its tables and the IBL convolution: compute permutations)"});
engine.frames(3);
const kRounds = 6;
const asked = (t) => t.frameGraphicsRequests + t.frameComputeRequests + t.aheadRequests + t.replayRequests;
let s = engine.published({select: ["shaders"]}).shaders;
let rounds = 0, atRest = false;
while (!atRest && rounds < kRounds) {
    const before = asked(s);
    engine.shaders.wait();
    engine.frames(1);
    ++rounds;
    s = engine.published({select: ["shaders"]}).shaders;
    atRest = asked(s) === before && s.pending === 0;
}
host.check({ok: atRest, what: "THE BOUND: at rest within " + kRounds + " rounds (" + rounds + " round(s); a round's frame " +
                              "asked nothing new and nothing is pending)"});
const line = "frame graphics " + s.frameGraphicsResolved + "/" + s.frameGraphicsRequests + ", frame compute " +
             s.frameComputeResolved + "/" + s.frameComputeRequests + ", ahead " + s.aheadResolved + "/" + s.aheadRequests +
             ", replay " + s.replayResolved + "/" + s.replayRequests + " (resolved/requests), pending " + s.pending;
host.check({ok: s.frameGraphicsRequests >= 2 && s.frameComputeRequests >= 1,
            what: "THE CONTROL: the materials and the sky asked the service - frame graphics >= 2, frame compute >= 1 (" + line + ")"});
host.check({ok: s.frameGraphicsResolved === s.frameGraphicsRequests && s.frameComputeResolved === s.frameComputeRequests &&
                s.aheadResolved === s.aheadRequests && s.replayResolved === s.replayRequests && s.pending === 0,
            what: "THE LAW at rest: per class, resolved == requests, nothing pending (" + line + ")"});
