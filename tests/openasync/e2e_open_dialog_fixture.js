// project.open_dialog, THE FIXTURE (open_dialog.sh's first launch; e2e_open_dialog.js's head says why it is a process
// and a HOME of its own): the basic template's world with K = 12 spheres wearing app.build_progress's 12 permutations
// (BRDF x receive shadows x workflow: e2e_build_progress.js says why no other row's cache holds them), saved and
// exported as an archive into the run directory. This process draws (and caches) them; the open under test runs in a
// home whose cache was seeded before this ran, so it never holds them.
var K = 12;
var failures = 0;
function ok(cond, msg) {
    if (cond) console.log("ok:   " + msg);
    else { console.log("FAIL: " + msg); ++failures; }
}
// THE BACKGROUND POLICY ON (a scripted run starts synchronous): the fixture's compiles go to the service, never into
// a frame (a frame's own compile makes the run half-cold: no price).
app.setAsyncShaders(true);
ok(!!project.create("Open Dialog", { template: "basic" }), "the world was created");
var spheres = scene.addPrimitive("sphere", { position: [0, 1, -2], count: K });
var workflows = ["Metallic", "Specular", "Specular (Fresnel)"];
var brdfs = ["Cook-Torrance (Diffuse Fresnel)", "Blinn-Phong (Diffuse Fresnel)"];
var refused = [];
for (var k = 0; k < K; ++k)
    if (!material.set(spheres[k], { baseColor: "#8090a0", brdf: brdfs[k & 1], receiveShadows: (k & 2) ? false : true,
                                    workflow: workflows[k >> 2] }))
        refused.push(k + ": " + app.lastError());
ok(refused.length === 0, "every permutation's material.set was taken (" + refused.join("; ") + ")");
editor.frame(2);
app.waitForAsyncShaders();
ok(project.save() === true, "the world saved");
var out = project.exportArchive("open_dialog.zip");
ok(!!out && !!out.path, "the archive was written (" + (out ? out.path : app.lastError()) + ")");
if (failures) throw new Error("project.open_dialog (fixture): FAILED (" + failures + ")");
console.log("project.open_dialog (fixture): PASSED");
