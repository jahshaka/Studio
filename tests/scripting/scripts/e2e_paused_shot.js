// scripting.e2e.paused_shot (PHOTON-7 stage 10-3, the lead's ruling) - A SHOT OF A PAUSED ANIMATED SCENE IS AT REST.
// editor.screenshot freezes the document clock while it waits, so an animated scene is still for its shot: its picture is a
// function of the pose alone. THE LAWS: a shot taken while play runs (a lamp's intensity keyed 1 -> 20 -> 1, looping)
// converges (never at its bound), and it is, within three published errors of the difference, the shot of the same scene
// stopped and posed at the same document time.
// RED-CAPABLE (an arm, measured 2026-10-26, spikes/photon-7/stage10/10-3/resize-row/arm-clock-runs.diff): with the
// settle letting the document clock RUN (the viewport's syncFrame before each settle frame) the shot during play is a
// picture of a later time - 10,753 px over three errors of 16,384, max 144.
// THE NEW PHOTON, from the first light built
if (engine.arm("photon.module", 1) !== 1) throw new Error("the arm photon.module was refused");
// THREE ERRORS OF A DIFFERENCE, relative: each picture is known to its published error e of the light, and to one code at least; 1 % of the pixels may be past it (the 99th percentile)
function threeErrors() {
    // (of the picture's indirect light, the gather's part and the rough lobe's: each error is relative to its own part, and the lobe of
    // these matte dielectrics reflects 0.06 at most beside an albedo of 0.58, so the sum's is ( 0.58 e + 0.06 l ) / 0.64 at most, the two
    // walks' errors taken as one. The whole of the lobe's let any two pictures pass; the gather's whole and a tenth of the lobe's
    // counted over the sum)
    var g = world.giStatus().gather, e = (0.58 * g.photonSe + 0.06 * Math.max(g.photonRoughSe, 0)) / 0.64;
    console.log("paused_shot: the errors published: the gather " + g.photonSe + ", the rough lobe " + g.photonRoughSe);
    if (!(g.photonSe >= 0 && e < 0.1)) throw new Error("no error that can judge is published: " + e);
    return 3 * Math.SQRT2 * e;
}
var g = project.create(project.nextFreeName("paused-shot"), { template: "empty" });
if (!g || g.length < 10) throw new Error("project.create refused");
var sun = scene.addLight("directional", { position: { x: 0, y: 12, z: 0 }, rotation: { x: -52, y: 28, z: 0 },
                                          intensity: 2.0 });
if (!sun) throw new Error("scene.addLight(directional) refused");
var floor = scene.addPrimitive("plane", { position: { x: 0, y: 0, z: 0 }, scale: { x: 6, y: 1, z: 6 } });
if (!material.set(floor, { baseColor: "#c8c8c8", roughness: 0.6 })) throw new Error("material.set(floor) refused");
var box = scene.addPrimitive("cube", { position: { x: 0, y: 1, z: 0 }, scale: { x: 1, y: 2, z: 1 } });
if (!box) throw new Error("scene.addPrimitive(cube) refused");
var lamp = scene.addLight("point", { position: { x: 2, y: 2, z: 2 }, intensity: 1.0 });
if (!lamp) throw new Error("scene.addLight(point) refused");
// THE ANIMATION: the lamp's intensity, 1 -> 20 -> 1 over two seconds, looping
anim.create(lamp, "pulse");
if (!anim.keyframe(lamp, "intensity", 0, 1.0) || !anim.keyframe(lamp, "intensity", 1, 20.0) ||
    !anim.keyframe(lamp, "intensity", 2, 1.0))
    throw new Error("anim.keyframe(intensity) refused");
anim.setLooping(lamp, true);
editor.setCamera({ position: { x: 0, y: 4, z: 9 }, lookAt: { x: 0, y: 1, z: 0 } });
editor.frame(60);

if (!editor.play()) throw new Error("editor.play refused");
editor.frame(37);
var t = anim.seek();
var playing = editor.screenshot("paused_shot_playing.png", 128, 128, [], "viewport");
if (!playing || !playing.width) throw new Error("the shot during play failed: " + app.lastError());
console.log("paused_shot: during play at t " + t + ": settled " + playing.settleFrames + " frames, atRest " +
            playing.atRest + " (" + playing.atRestReason + ")");
if (playing.atRest !== true) throw new Error("a shot during play ended at '" + playing.atRestReason + "', not converged");
if (!editor.stop()) throw new Error("editor.stop refused");
anim.seek(t);
editor.frame(10);
var stopped = editor.screenshot("paused_shot_stopped.png", 128, 128, [], "viewport");
if (!stopped || !stopped.width) throw new Error("the stopped shot failed: " + app.lastError());
console.log("paused_shot: stopped, posed at t " + anim.seek() + ": settled " + stopped.settleFrames + " frames, atRest " +
            stopped.atRest + " (" + stopped.atRestReason + ")");
if (stopped.atRest !== true) throw new Error("the stopped shot ended at '" + stopped.atRestReason + "', not converged");
var rel = threeErrors();
var c = app.compareImages("paused_shot_playing.png", "paused_shot_stopped.png", 3 * Math.SQRT2, rel);
console.log("paused_shot: the two shots: " + c.over + " pixels over three errors of " + (c.width * c.height) + ", max " +
            c.maxDelta);
if (c.overFraction > 0.01) throw new Error("a shot during play differs from the stopped shot at the same time: " + c.over + " px");
// THE LAW's NUMBERS ON THE ok: CHANNEL (TEST-STREAMLINE-1 block B; the clean-state law compares an arm's ok:/FAIL:/LAW lines)
console.log("ok: paused_shot: at t " + t + " the shot during play at rest in " + playing.settleFrames + " frames, the stopped one in " +
            stopped.settleFrames + "; " + c.over + " px over three errors of " + (c.width * c.height) + " (max " + c.maxDelta + ")");
engine.arm("photon.module", 0);   // (the pool's next arm finds the process as this one did)
"ok";
