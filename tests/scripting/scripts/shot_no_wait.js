// editor.shot_no_wait (P5 commit 5) - THE SHOT IS DELIVERED LATER AND THE EDITOR GOES ON. One script, two runs: --script-live
// (the render loop ticks between and inside the verbs: the product's shot) and plain (the run owns the loop: the shot draws
// its frames inside the call). Each takes the same pose of the same small room on the new Photon; shot_no_wait.py judges.
// THE COUNTS, of the live run, exact: between the ask and the delivery every frame the engine began is a driver tick's (none
// was rendered inside the call) and every one of them was presented by the editor's own view.
// Prints one line `SHOT {...}`.
function must(c, what) { if (!c) throw new Error(what + " (" + app.lastError() + ")"); }
must(project.create(project.nextFreeName("shot-no-wait"), { template: "empty" }).length >= 10, "project.create");
must(world.mode({ mode: "epic" }) === "epic", "world.mode");
must(scene.addLight("directional", { position: { x: 0, y: 12, z: 0 }, rotation: { x: 50, y: 30, z: 0 }, intensity: 3.0 }), "the sun");
must(world.sky("realistic", {}), "the sky");
function cube(p, s, c) {
    var id = scene.addPrimitive("cube", { position: p, scale: s });
    must(id && material.set(id, { baseColor: c, roughness: 1.0, metallic: 0.0 }), "a cube");
}
cube({ x: 0, y: -0.1, z: 0 }, { x: 8, y: 0.2, z: 8 }, "#b4b4b4");
cube({ x: 0, y: 1.5, z: -2 }, { x: 4, y: 3, z: 0.2 }, "#b4b4b4");
cube({ x: 0.6, y: 0.5, z: -0.6 }, { x: 1, y: 1, z: 1 }, "#b4b4b4");
editor.select(null);   // (the gizmo is sized for the window in the one form, for the shot in the other)
editor.setCamera({ position: { x: -2.4, y: 1.8, z: 3.2 }, lookAt: { x: 0, y: 0.8, z: -1.0 } });
editor.frame(2);
// the new Photon is taken where the light is built: arm it, a frame, then the GI off and on
must(engine.arm("photon.module", 1) === 1, "the arm photon.module");
editor.frame(1);
must(world.gi({ mode: "off" }), "the GI off");
editor.frame(2);
must(world.gi({ mode: "vct" }), "the GI on");
var live = app.scriptPolicy().runPolicy === "live";
// THE EDITOR's OWN PICTURE FIRST, as a user's shot finds it: the cards and the far light it starts from. (The other run's
// shot waits for them itself.)
var waited = 0, st;
do { editor.frame(1); ++waited; st = world.giStatus(); } while (live && !st.converged && waited < Math.max(st.convergedBound, 600));
console.log("the editor converged in " + waited + " frames (its bound " + st.convergedBound + ")");
must(st.converged || !live, "the editor did not converge by its bound, " + st.convergedBound);

// the loop's count and the view's presents, read at one tick (a live run ticks between two verbs)
function at() {
    for (;;) {
        var a = app.frameStats(), p = editor.viewportState().framesPresented, b = app.frameStats();
        if (a.ticks === b.ticks) return { rendered: a.rendered, begun: a.submit.handOvers, presented: p };
    }
}
var before = at();
var shot = editor.screenshot(live ? "later.png" : "now.png", 256, 256, [], "plain");
var after = at();
must(shot && shot.width === 256, "editor.screenshot");
var g = world.giStatus().gather;
console.log("SHOT " + JSON.stringify({ live: live, frames: shot.settleFrames, converged: shot.atRest, why: shot.atRestReason,
    begun: after.begun - before.begun, rendered: after.rendered - before.rendered, presented: after.presented - before.presented,
    se: [g.photonSe, g.photonReflectSe, g.photonRoughSe] }));
app.quit({ discard: true });
