// gi.tiers_one_reflection — ONE REFLECTION AT EVERY TIER (OLDWAYS-O4: SPECS/team/architect/DECISION-old-ways-out.md
// design point 5; the owner's YES, PHOTON_AUDIT_PLAN Q1). Run by jahengine (the engine's own script host: no C++ fixture,
// no Qt). It RE-STATES gi.probe_court (PHOTON-5 stage 1), whose subject - which probes of Ogre's cubemap grid a placement
// keeps - no tier has any more.
//
// THE LAW. The traced reflection is the reflection at EVERY tier and no tier builds Ogre's reflection-probe grid: with
// the technique pinned to the hybrid (vctPccHybrid: until O4 the one switch-on of the grid, at Low and Medium) and the
// SSR row on, the view's chain runs the ray reflection from frame 1 (the route, declared and judged on the first frame:
// CODING_RULES 6), and over the settle the grid's own counters read ZERO - no placement started (probePlacements), no
// cube face captured (probeCapturesTotal), no probe kept (probeCount).
// THE FIXTURE: gi.probe_court's sealed room (a 20 m floor, four 3 m walls and a roof: the case whose grid kept 18 of 18
// probes at Medium before O4 - the counters' CONTROL reads above zero with the switch-on restored, the red-once arm), at
// each of the four tiers in turn, one scene at a time on one view. GI paused (updateBudget 0: deterministic), the fixed
// 10-frame settle (gi.probe_court's: the placement ran inside it).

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
    host.check({ok: engine.gi.set(s, {mode: "vctPccHybrid", quality, bounces: true, updateBudget: 0}),
                what: quality + ": GI builds"});
    engine.view.declareRoutes(view, {gather: true, reflection: true, store: true, paused: true});
    engine.frames(10);
    const gi = engine.scene.published(s, {select: ["gi"]}).gi;
    const v = {probes: gi.probeCount, placements: gi.probePlacements, captures: gi.probeCapturesTotal};
    engine.scene.destroy(s);
    return v;
}

for (const quality of ["low", "medium", "high", "epic"]) {
    const v = sealedRoom(quality);
    console.log("-- " + quality + ": probes=" + v.probes + " placements=" + v.placements + " captures=" + v.captures);
    host.check({ok: v.probes === 0 && v.placements === 0 && v.captures === 0,
                what: quality + ": no reflection-probe grid (probes " + v.probes + ", placements " + v.placements +
                      ", captures " + v.captures + "; all must read 0) - the traced reflection is the reflection"});
}
