// scripting.e2e (pool.host_epic arm ground_plane; NO-RAY-CUT-1 stage 1, the lead's ruling 2026-11-29) — THE GROUND PLANE
// WIDGET IS ONE SWITCH AND NEVER REACHES THE LIGHT.
//
// The widget (editor.overlays / editor.setOverlays `groundPlane`; its one state EditorData::showGroundPlane; its one door
// SceneMirror::setGroundPlane) is a BACKDROP node of the engine's (Scene::setNodeBackdrop): ON it is drawn in every view,
// a screenshot view included - part of the picture, as today; it RECEIVES light (shadows, the gather: a surface the
// readers' demand may make a card resident for) and is in no world channel. THE LAW, ON against OFF at the same scene and
// the same frame count:
//   (1) the switch reads back what was set;
//   (2) ON draws exactly ONE more node outside the world channels (world.atomStatus().notWorld + 1): the control that
//       reads non-zero, and OFF draws no ground node;
//   (3) it never reaches the light - no ray query: the traced instances and triangles are EQUAL on and off; no shadow
//       fit: the sun maps' casters by route are EQUAL; no card: the cards' resident instances never exceed the traced
//       ones (the ground is no traced instance). (No voxel is the same backdrop channel's - GI geometry is a world
//       channel - and is not read here: cascade 0's window at this camera holds neither the cube nor the ground.)
//   (4) no pick: the document holds no ground, so a ray cast straight down onto it hits nothing, either way.
// Headless host (--headless --render-offscreen; pool.host_epic: Photon at a ray tier, the cards on): the readings are the
// renderer's own counters. Counted in frames.
function assert(c, m) { if (!c) throw new Error("assert failed: " + m); console.log("ok: " + m); }
function J(v) { return JSON.stringify(v); }

var g = project.create(project.nextFreeName("ground-plane"), { template: "empty" });
assert(g && g.length > 10, "project.create (an empty world: no floor of its own)");
var sun = scene.addLight("directional", { position: { x: 0, y: 10, z: 0 }, rotation: { x: -50, y: 30, z: 0 } });
assert(sun, "a sun");
var cube = scene.addPrimitive("cube", { position: { x: 0, y: 1, z: 0 } });
assert(cube, "one cube standing above the ground");
var ph = world.photon({ enabled: true, tier: "high" });
assert(ph && ph.enabled === true, "Photon on at High: the voxels, the cards and the rays all run");
editor.setCamera({ position: { x: 0, y: 4, z: 9 }, lookAt: { x: 0, y: 0, z: 0 } });

function casters() {
    var n = 0;
    world.shadowCasterRoutes().forEach(function (m) {
        for (var k in m.routes) n += typeof m.routes[k] === "number" ? m.routes[k] : (m.routes[k].items || 0);
    });
    return n;
}
// THE SETTLE IS A BOUND: 60 frames for each state on the fixed clock (the voxel chain spends a cascade a frame; every
// reading below is taken after the same count in both states).
function read(on) {
    assert(editor.setOverlays({ groundPlane: on }) === true, "editor.setOverlays({groundPlane: " + on + "}) accepted");
    editor.frame(60);
    var a = world.atomStatus(), gi = world.giStatus();
    var r = {
        set: editor.overlays().groundPlane, drawn: a.notWorld, casters: casters(),
        rays: gi.rayQuery.instances, tris: gi.rayQuery.triangles, cards: gi.cards.instances,
        hits: scene.raycast({ x: 6, y: 20, z: 6 }, { x: 0, y: -1, z: 0 }, { includeUnpickable: true }).length
    };
    console.log((on ? "ON:  " : "OFF: ") + J(r));
    return r;
}
var off = read(false), on = read(true), offAgain = read(false);
assert(off.set === false && on.set === true && offAgain.set === false, "(1) the one switch reads back what was set");
assert(on.drawn === off.drawn + 1 && offAgain.drawn === off.drawn,
       "(2) ON draws exactly one node outside the world channels, OFF none (notWorld " + off.drawn + " / " + on.drawn + ")");
assert(off.rays > 0 && off.casters > 0,
       "control: the cube reaches every reader compared below (rays " + off.rays + ", casters " + off.casters + ")");
assert(on.rays === off.rays && on.tris === off.tris, "(3) no ray query: the traced instances and triangles are the same");
assert(on.casters === off.casters, "(3) no shadow fit: the sun maps' casters are the same on and off (" + on.casters + ")");
assert(on.cards <= on.rays, "(3) no card: the resident cards' instances (" + on.cards + ") are traced ones (" + on.rays + ")");
assert(off.hits === 0 && on.hits === 0, "(4) no pick: a ray cast down onto the ground hits nothing, on or off");
console.log("PASS");
