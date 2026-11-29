// engine.service_priority — THE SERVICE TAKES IN PRIORITY ORDER; THE REPLAY UNDER A COUNTED BUDGET (SHADER-SYSTEM-1 7.5). Run
// by jahengine with --test-doors, the row's SECOND boot (service_priority.py): on the row's home cache, where its first boot
// (script_service_priority_seed.js) filed this scene's compute records - its compute records are replayed at the scene's first
// creation (ShaderCache::prewarmCompute) as the REPLAY class, which a service thread takes only after every other class,
// at most kReplayRunning = 1 at once. The test door shaders.replayHold (a REPLAY job taken at most once every K publishes:
// a count, never a sleep) is armed BEFORE the scene exists, so the replay is still queued while the frames run.
// THE FRAME's JOB: an asynchronous view on an atmosphere sky, whose LUT and IBL dispatches are compute programs the warm
// cache RECORDED - so each request finds its record's code job still queued in the replay. (A new material requests
// nothing on a warm cache: the cache serves its permutation, script_shader_classes.js:2-3.)
// THE LAWS, read every frame for kFrames frames:
//   (1) THE BOOST: a record a dispatch needs moves to the front of the frame's own queue (`boosted` >= 1) - the
//       asynchronous request never parses past it (SPECS/SHADER_SYSTEM_1_SPEC.md WAVE 2: the async request moves the
//       queued replay job, never parses again);
//   (2) THE ORDER: on the first frame whose frame classes are all resolved after a boost, replay jobs are still unrun
//       (replayRequests - boosted - replayResolved > 0): what the frame needed landed before its replay turn;
//   (3) THE BUDGET: replayRunningMax <= 1 on every frame (the most REPLAY jobs ever running at once, counted at the take);
//   CONTROL: replayRequests >= 10 (the replay is real: the warm cache's records were replayed).
// RED ONCE (spikes/shader-system-1/w2/red-once/engine.service_priority.txt): the prewarm submitted to the frame queue.
// THE BOUND: kFrames = 120 - K = 8 publishes a replay job leave >= 100 of the records queued for 800 frames, and a boosted
// job is the frame queue's first: it lands within the frames its own compile takes.

const K = 8, kFrames = 120;
host.check({ok: engine.arm({name: "shaders.replayHold", value: K}), what: "the replay-hold door (a REPLAY job every " + K + " publishes)"});
const view = engine.view.createOffscreen({name: "priority", width: 64, height: 64, background: [0, 0, 0, 1]});
const scene = engine.scene.create("priority");
engine.view.setScene(view, {scene});
engine.view.setAsyncShaders(view, true);
engine.scene.setAmbient(scene, {upper: [0.2, 0.2, 0.2, 1], lower: [0.2, 0.2, 0.2, 1]});
const sun = engine.node.create(scene);
engine.node.setTransform(scene, sun, {rotation: [0, 0, Math.sin(Math.PI / 8), Math.cos(Math.PI / 8)]});
engine.light.set(scene, sun, {type: "directional", colour: [1, 1, 1, 1], intensity: 2});
engine.view.lookAt(view, {eye: [5, 3, 5], target: [0, 0, 0]});
host.check({ok: engine.scene.setSky(scene, {mode: "atmosphere"}), what: "an atmosphere sky (its compute dispatches: recorded programs)"});

function shaders() { return engine.published({select: ["shaders"]}).shaders; }
let s = shaders(), maxRunning = s.replayRunningMax, orderFrame = -1, unrunAtOrder = -1, replayAsked = s.replayRequests;
for (let f = 0; f < kFrames; ++f) {
    engine.frames(1);
    s = shaders();
    if (s.replayRunningMax > maxRunning) maxRunning = s.replayRunningMax;
    if (s.replayRequests > replayAsked) replayAsked = s.replayRequests;
    const frameDone = s.frameGraphicsResolved === s.frameGraphicsRequests && s.frameComputeResolved === s.frameComputeRequests;
    if (orderFrame < 0 && s.boosted >= 1 && frameDone) {
        orderFrame = f;
        unrunAtOrder = s.replayRequests - s.boosted - s.replayResolved;
        break;
    }
}
const line = "replay " + s.replayResolved + "/" + s.replayRequests + " resolved/requests, boosted " + s.boosted +
             ", frame compute " + s.frameComputeResolved + "/" + s.frameComputeRequests + ", running max " + maxRunning;
host.check({ok: replayAsked >= 10, what: "CONTROL: the warm cache's records replayed - replayRequests >= 10 (" + line + ")"});
host.check({ok: s.boosted >= 1, what: "(1) THE BOOST: a record the sky's dispatch needs moved to the front (boosted >= 1; " + line + ")"});
host.check({ok: orderFrame >= 0 && unrunAtOrder > 0,
            what: "(2) THE ORDER: the frame's jobs all landed at frame " + orderFrame + " with " + unrunAtOrder +
                  " replay job(s) still unrun (> 0; bound " + kFrames + " frames)"});
host.check({ok: maxRunning <= 1, what: "(3) THE BUDGET: at most one REPLAY job ever ran at once (" + maxRunning + ")"});
engine.shaders.wait();
