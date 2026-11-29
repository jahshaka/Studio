// shadercache.replay_use's IDLE boot (replay_use.py says the laws): a view and an EMPTY scene - nothing of the cache's
// recipes or records is ever asked for. The first view loads the cache and replays it (the hlms recipes on the boot's
// compile threads, the compute records as the service's REPLAY class); frames of the empty scene run (the view's own
// passes only: the empty-cache boot runs the same) until the published replay has resolved every request, bounded;
// then the launch's used microcode is printed.
const kBound = 120;   // frames: the replay of a few dozen records lands within a few frames (measured 0 left by frame 2)
const view = engine.view.createOffscreen({name: "replay-idle", width: 64, height: 64, background: [0, 0, 0, 1]});
const scene = engine.scene.create("replay-idle");
host.check({ok: !!view && !!scene, what: "the idle boot's view and its empty scene"});
engine.view.setScene(view, {scene});
engine.view.setAsyncShaders(view, true);
let p = null, frames = 0;
do {
    engine.frames(1);
    engine.shaders.wait();
    ++frames;
    p = engine.published({select: ["shaders"]}).shaders;
} while (p.replayResolved + p.boosted < p.replayRequests && frames < kBound);
host.check({ok: p.replayResolved + p.boosted >= p.replayRequests,
            what: "the replay resolved every request (" + p.replayResolved + " + " + p.boosted + " boosted of " +
                  p.replayRequests + ") within " + frames + " frame(s) (bound " + kBound + ")"});
const s = engine.shaderCacheStats();
console.log("REPLAY_USE used=" + s.microcodeUsedThisRun + " entries=" + s.microcodeEntries + " hlms=" +
            s.hlmsCachesLoaded + " compute=" + s.computeRecordsLoaded + " replay=" + p.replayResolved + "/" +
            p.replayRequests);
