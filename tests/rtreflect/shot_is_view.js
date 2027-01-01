// rtreflect.shot_is_view (MIRROR-M1; SPECS/team/architect/DECISION-flat-mirror-decode.md ADDENDUM 4 point 2) - THE SHOT IS
// THE VIEW: at one pose of a still mirror scene, the settled editor.screenshot at the SCENE grade (the user's Screenshot
// button) shows the mirror the settled viewport presents. This script builds the scene, settles the viewport, reads its
// presented frame (helpers off) and takes the shot at the SAME size; shot_is_view.py judges the two pictures (the laws
// are written there). The harness scene: an empty project, the sun, a matte floor, a polished mirror panel (metallic 1,
// roughness 0) under the realistic sky and two matte objects beside it whose reflected silhouettes are the edges the
// sharpness law reads.
// Prints one line `SHOTVIEW {...}`: the sizes, the frames each waited, the reflection's published error and the mirror's
// pixels on a 4 px grid (the viewport's own pick, editor.dropTargetAt).
function must(c, what) { if (!c) throw new Error(what + " (" + app.lastError() + ")"); }
var g = project.create(project.nextFreeName("shot-is-view"), { template: "empty" });
must(g && g.length >= 10, "project.create");
must(world.mode({ mode: "epic" }) === "epic", "world.mode epic");
// the sun first: the realistic sky takes its sun from the scene's first directional light (the reflected sky is the
// bright ground the reflected silhouettes stand against)
must(scene.addLight("directional", { position: { x: 0, y: 12, z: 0 }, rotation: { x: -50, y: 30, z: 0 }, intensity: 2.0 }),
     "scene.addLight");
must(world.sky("realistic", {}), "world.sky realistic");
var floor = scene.addPrimitive("plane", { position: { x: 0, y: 0, z: 0 }, scale: { x: 20, y: 1, z: 20 } });
must(floor && material.set(floor, { baseColor: "#b4b4b4", roughness: 0.7, metallic: 0.0 }), "the floor");
var mirror = scene.addPrimitive("cube", { position: { x: 0, y: 1.3, z: -2 }, scale: { x: 4, y: 2.6, z: 0.05 } });
must(mirror && material.set(mirror, { baseColor: "#f2f2f2", roughness: 0.0, metallic: 1.0 }), "the mirror");
// (the camera looks at the mirror obliquely from the left; the two objects stand to the right, out of its direct line to
// the mirror, so the mirror shows them whole against the reflected sky and floor)
var red = scene.addPrimitive("cube", { position: { x: 2.2, y: 0.5, z: 0.3 }, scale: { x: 0.8, y: 1.0, z: 0.8 } });
must(red && material.set(red, { baseColor: "#c01818", roughness: 0.8, metallic: 0.0 }), "the red block");
var green = scene.addPrimitive("sphere", { position: { x: 1.2, y: 0.6, z: 1.6 }, scale: { x: 1.2, y: 1.2, z: 1.2 } });
must(green && material.set(green, { baseColor: "#18a028", roughness: 0.8, metallic: 0.0 }), "the green ball");
editor.setCamera({ position: { x: -3.0, y: 1.6, z: 3.0 }, lookAt: { x: 0.3, y: 1.2, z: -2.0 } });
// THE NEW PHOTON is taken where the light is built: arm it, a frame, then the GI off and on.
must(engine.arm("photon.module", 1) === 1, "the arm photon.module");
// (the two pictures read one store of light, so the row needs it still, not at its limit: at 150 of the room's 305 visits
// 255 ^ -(150 / 305) = 6.6 % of the bounced light is owed and a visit moves 1.8 % of that, 0.12 % in the shot's frames)
must(engine.arm("converged.visits", 150) === 150, "the arm converged.visits");
editor.frame(1);
must(world.gi({ mode: "off" }), "the GI off");
editor.frame(2);
must(world.gi({ mode: "vct" }), "the GI on");
// THE VIEWPORT CONVERGED, by its published bound (600 frames while none is published yet)
var vf = 0, held;
do { editor.frame(1); ++vf; held = world.giStatus(); } while (!held.converged && vf < Math.max(held.convergedBound, 600));
must(held.converged, "the viewport did not converge by its bound, " + held.convergedBound + " frames: it owes " + JSON.stringify(held.convergedOwes) + "; the cards " + JSON.stringify(held.cards).substr(0, 900));
var pf = editor.presentedFrame("view.png", { helpers: false });
must(pf && pf.width > 0, "editor.presentedFrame");
var shot = editor.screenshot("shot.png", pf.width, pf.height, [], "scene");
must(shot && shot.width === pf.width && shot.height === pf.height, "editor.screenshot at the view's size");
var pts = [];
for (var y = 2; y < pf.height; y += 4)
    for (var x = 2; x < pf.width; x += 4) {
        var p = editor.dropTargetAt(x, y);
        if (p && p.id === mirror) pts.push([x, y]);
    }
console.log("SHOTVIEW " + JSON.stringify({ w: pf.width, h: pf.height, viewSettle: vf, shotSettle: shot.settleFrames,
                                           shotConverged: shot.atRest, se: held.gather.photonReflectSe, mirror: pts }));
app.quit({ discard: true });
