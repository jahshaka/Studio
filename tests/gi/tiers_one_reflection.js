// gi.tiers_one_reflection — ONE REFLECTION AT EVERY TIER (OLDWAYS-O4: SPECS/team/architect/DECISION-old-ways-out.md
// design point 5; the owner's YES, PHOTON_AUDIT_PLAN Q1). Run by jahengine (the engine's own script host: no C++ fixture,
// no Qt). It RE-STATES gi.probe_court (PHOTON-5 stage 1), whose subject - which probes of Ogre's cubemap grid a placement
// keeps - no tier has any more.
//
// THE LAW. The traced reflection is the reflection at EVERY tier: at each tier's technique (VCT, the one voxel technique)
// with the SSR row on, the view's chain runs the ray reflection from frame 1 (the route, declared and judged on the first
// frame: CODING_RULES 6). WHAT IT WAS: until OLDWAYS-O5 it also read the reflection-probe grid's own counters at ZERO
// (no placement started, no cube face captured, no probe kept) with the technique pinned to the hybrid, the grid's
// switch-on until O4; O5 deleted the grid's bodies, its counters and the hybrid with them, so the row keeps the route.
// THE FIXTURE: gi.probe_court's sealed room (a 20 m floor, four 3 m walls and a roof), at each of the four tiers in
// turn, one scene at a time on one view. GI paused (updateBudget 0: deterministic), a 10-frame run per tier.
// ITS RED-ONCE: a tier whose reflection route is forced off (the SSR row 0 at one tier) fails the declared route.

const f = Math.fround;
const HALF = 10, WALL_H = 3, THICK = f(0.2);   // the room 20 m across, its walls 3 m high

function addBox(scene, albedo, position, scale) {
    const n = engine.node.create(scene);
    host.check({ok: engine.node.attachMesh(scene, n, {mesh: engine.mesh.unitCube(scene),
                    material: engine.material.createPbr(scene, {albedo, metalness: 0, roughness: 0.9})}),
                what: "a box exists"});
    engine.node.setTransform(scene, n, {position, scale});
}
const OUTER = f(f(2 * HALF) + f(2 * THICK));

const view = engine.view.createOffscreen({name: "tiers", width: 128, height: 128, background: [0, 0, 0, 1]});
engine.view.setPostFx(view, {allowOffscreen: true, ssr: 1});

function sealedRoom(quality) {
    const s = engine.scene.create("sealed-" + quality);
    engine.view.setScene(view, {scene: s});
    engine.scene.setAmbient(s, {upper: [0, 0, 0, 1], lower: [0, 0, 0, 1]});
    const white = [0.85, 0.85, 0.85, 1], y = f(WALL_H * 0.5);
    addBox(s, [0.45, 0.45, 0.45, 1], [0, -0.1, 0], [OUTER, 0.2, OUTER]);
    addBox(s, white, [-HALF, y, 0], [THICK, WALL_H, OUTER]);
    addBox(s, white, [+HALF, y, 0], [THICK, WALL_H, OUTER]);
    addBox(s, white, [0, y, -HALF], [OUTER, WALL_H, THICK]);
    addBox(s, white, [0, y, +HALF], [OUTER, WALL_H, THICK]);
    addBox(s, white, [0, f(WALL_H + f(0.1)), 0], [OUTER, 0.2, OUTER]);
    engine.view.lookAt(view, {eye: [0, 1.7, 6], target: [0, 1.2, 0]});
    host.check({ok: engine.gi.set(s, {mode: "vct", quality, bounces: true, updateBudget: 0}),
                what: quality + ": GI builds"});
    engine.view.declareRoutes(view, {gather: true, reflection: true, store: true, paused: true});
    engine.frames(10);
    console.log("-- " + quality + ": the declared routes (gather, reflection, store) judged from frame 1");
    engine.scene.destroy(s);
}

for (const quality of ["low", "medium", "high", "epic"]) sealedRoom(quality);
