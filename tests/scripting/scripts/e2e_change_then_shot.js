// scripting.e2e.change_then_shot (PHOTON-7 stage 10-3; L1, liveness) - A SCREENSHOT TAKEN AT ONCE AFTER A CAMERA MOVE
// CONVERGES, NEVER AT ITS BOUND. The default scene at the self-test's second pose, at rest; the camera 5 cm along x
// (a demand change for the surface cache) and the shot at once, so the shot's own view is the cards' only reader.
// THE DEFECT: the cache's demand window stayed open while a reader's clock (its newest stamp) had not passed its first
// stamp by S frames - and the shot's gather over this near-empty view grazed the cards once, 5 frames after the change,
// and never again. Its clock froze, the window never closed, the rest decision never came, the cards owed their hold and
// the view never came to rest: the shot ran to its 2,002-frame cap. The window now closes in the cache's frames as well (its
// stamps have all landed by the read-back's period and lag past first + S).
// ITS SCENE, EXPLICIT (TEST-STREAMLINE-1 3a, the lead's ruling): the boot's own default world - SceneTemplate::Basic,
// what the scripted boot's newScene() makes (MainWindow::enterEditorOnNewScene) - made HERE by the verb, so the row reads
// the same scene in any order of a pool and never depends on being first. The law below is unchanged.
// THE NEW PHOTON, from the first light built
if (engine.arm("photon.module", 1) !== 1) throw new Error("the arm photon.module was refused");
var g = project.create(project.nextFreeName("change-then-shot"), { template: "basic" });
if (!g || g.length < 10) throw new Error("project.create refused");
editor.setCamera({ position: { x: 5, y: 5, z: 14 }, lookAt: { x: -2, y: 0.5, z: -3 } });
// (by the view's own published bound; 600 frames while none is published yet)
var i = 0, st;
do { editor.frame(1); ++i; st = world.giStatus(); } while (!st.converged && i < Math.max(st.convergedBound, 600));
if (!st.converged) throw new Error("the editor's view did not converge by its bound before the move (" + i + " of " + st.convergedBound +
                                   " frames): " + JSON.stringify(st.convergedOwes));
var c = world.giStatus().cards;
if (!c.built) throw new Error("no surface cache: the row measures nothing (the default scene's world is Photon with rays)");
console.log("change_then_shot: converged after " + i + " frames; " + c.cards + " cards resident");
editor.setCamera({ position: { x: 5.05, y: 5, z: 14 }, lookAt: { x: -2, y: 0.5, z: -3 } });
var s = editor.screenshot("change_then_shot.png", 256, 256);
console.log("change_then_shot: the shot settled " + s.settleFrames + " frames, converged " + s.atRest +
            (s.atRestReason ? " (" + s.atRestReason + ")" : ""));
if (s.atRest !== true)
    throw new Error("THE SHOT RAN TO ITS BOUND (" + s.settleFrames + " frames, " + s.atRestReason + ")");
// THE LAW's NUMBERS ON THE ok: CHANNEL (TEST-STREAMLINE-1 block B): the clean-state law (tests/support/clean_state.py) compares an
// arm's ok:/FAIL:/LAW lines across a pool's orders - the frames are the fixed clock's, equal in any order
console.log("ok: change_then_shot: converged after " + i + " frames (" + c.cards + " cards); the shot in " + s.settleFrames + " frames");
engine.arm("photon.module", 0);   // (the pool's next arm finds the process as this one did)
"ok";
