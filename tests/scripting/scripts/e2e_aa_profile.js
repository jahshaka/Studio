// scripting.e2e.aa_profile (AA-PROFILES-1 stage 1, the final read's B1) - THE ANTI-ALIASING PROFILE's VERBS, BY NAME, on
// the real binary, headless (document verbs only, the NULL render system):
//   1. world.antiAliasing() answers the method of each output by name: {desktop, headset}.
//   2. world.setAntiAliasing({desktop?, headset?}) sets by name and answers the profile; the set PINS the output's row
//      (world.settings().aaDesktop.source "override").
//   3. An unknown OUTPUT and an unknown METHOD are each REFUSED by name (under --script a verb's refusal is thrown: its
//      text names what was refused) and NOTHING moves - all or nothing: the valid half of a refused call is not written.
//   4. camera.postFx(id, {aa: "none"}) takes the method by name (the document holds its ordinal) and refuses "smaa" by
//      name (a per-camera method would rebuild the chain on every cut), the camera's override unmoved.
function assert(cond, msg) {
    if (!cond) throw new Error("assert failed: " + msg);
    console.log("ok: " + msg);
}
function J(v) { return JSON.stringify(v); }
/// the refusal's text of a call that must refuse ("" when it did not)
function refusal(call) { try { call(); } catch (e) { return String(e); } return ""; }

assert(project.create("aa profile " + Date.now()).length > 10, "a fresh project");

// 1. the answer's shape
var p = world.antiAliasing();
assert(p.desktop === "smaaSmoothed" && p.headset === "smaa", "the fresh profile is smaaSmoothed on the desktop, smaa on the headset " + J(p));

// 2. a set by name, its answer and its pin
p = world.setAntiAliasing({ desktop: "none" });
assert(p.desktop === "none" && p.headset === "smaa", "desktop set to none by name, headset untouched " + J(p));
assert(J(world.antiAliasing()) === J(p), "the read answers what the set answered");
var st = world.settings();
assert(st.aaDesktop.source === "override" && st.aaDesktop.valueId === "none",
       "the set pins the desktop's row (" + st.aaDesktop.source + ", " + st.aaDesktop.valueId + ")");
assert(st.aaHeadset.source !== "override", "and leaves the headset's row unpinned (" + st.aaHeadset.source + ")");

// 3. refusals by name, nothing moved (all or nothing)
var before = J(world.antiAliasing());
var why = refusal(function () { world.setAntiAliasing({ desktop: "smaa", wall: "none" }); });
assert(why.indexOf("'wall'") >= 0 && why.indexOf("not an output") >= 0,
       "an unknown output is refused by name: " + why);
assert(J(world.antiAliasing()) === before, "and nothing moved - not even the valid desktop half " + J(world.antiAliasing()));
why = refusal(function () { world.setAntiAliasing({ headset: "msaa8" }); });
assert(why.indexOf("'msaa8'") >= 0 && why.indexOf("not a method") >= 0,
       "an unknown method is refused by name: " + why);
assert(J(world.antiAliasing()) === before, "and nothing moved " + J(world.antiAliasing()));

// 4. the camera's override by name
var cam = scene.addCamera({ position: { x: 0, y: 2, z: 6 } });
assert(cam && cam.length > 0, "a camera " + cam);
var c = camera.postFx(cam, { aa: "none" });
assert(c && c.overrides && c.overrides.aa === 0, "camera.postFx takes aa \"none\" by name (stored " + J(c.overrides) + ")");
why = refusal(function () { camera.postFx(cam, { aa: "smaa" }); });
assert(why.indexOf("'smaa'") >= 0 && why.indexOf("not pick a method") >= 0,
       "camera.postFx refuses aa \"smaa\" by name: " + why);
c = camera.postFx(cam);
assert(c.overrides.aa === 0, "and the camera's override is unmoved (" + J(c.overrides) + ")");

console.log("scripting.e2e.aa_profile: PASSED");
