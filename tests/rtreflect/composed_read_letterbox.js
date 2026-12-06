// rtreflect.composed_read_letterbox (REFLECT-ESTIMATOR-1 stage 0d) — A LETTERBOXED VIEW's REFLECTION NEVER READS THE
// COMPOSED PICTURE; THE SAME VIEW WITHOUT BARS DOES. Run by jahengine (the engine's own script host: no Studio, no Qt).
//
// THE LAW (the M3 rule, irisgl ReflectChainRules.h reflectComposedRead, and its ONE call in RayQueryTier::recordReflect):
// a letterboxed chain's prologue writes the scene target before the reflection's filter, so the composite there is the
// background - the stop's share would read it and be LOOSER; recordReflect declines it. What recordReflect DID is
// published per view (RayQueryStatus::HitListView::composedRead: the composed picture bound to the trace this frame), so
// the row reds if the call is dropped or reads always - the code row engine.chain_reflect_sources tests the rule's
// function, never its call.
// THE FIXTURE: odd_size.js's glossy metal floor under an emissive wall, High (ssr 1), the screen half on (the composed
// picture is the stop's and the screen's input); the camera looking down -Z from 1.6 m. (1) CONTROL: the view unboxed -
// composedRead true (the call reads it: never a vacuous false); (2) the same view LETTERBOXED (constrainAspect, aspect 3
// on a 16:9 target: bars above and below) - composedRead false. 8 frames each (a resize of the chain's shape is declined
// for one frame: the published value is read after it).
// RED ONCE (spikes/reflect-estimator-1/red-once/rtreflect.composed_read_letterbox.txt): recordReflect reading the
// composite on every chain - (2) reads true.

const W = 320, H = 180;
const view = engine.view.createOffscreen({name: "composedread", width: W, height: H, background: [0.05, 0.05, 0.06, 1]});
const scene = engine.scene.create("composedread");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: [0.05, 0.05, 0.06, 1], lower: [0.03, 0.03, 0.03, 1]});
const cube = engine.mesh.unitCube(scene);
const floor = engine.node.create(scene), wall = engine.node.create(scene);
host.check({
    ok: engine.node.attachMesh(scene, floor, {mesh: cube,
            material: engine.material.createPbr(scene, {albedo: [0.9, 0.9, 0.9, 1], metalness: 1.0, roughness: 0.2})}) &&
        engine.node.attachMesh(scene, wall, {mesh: cube,
            material: engine.material.createPbr(scene, {albedo: [0, 0, 0, 1], emissive: [0.9, 0.6, 0.2, 1], roughness: 1.0})}),
    what: "the floor and the wall exist"});
engine.node.setTransform(scene, floor, {position: [0, -0.1, 0], scale: [40, 0.2, 40]});
engine.node.setTransform(scene, wall, {position: [0, 3, -8], scale: [40, 6, 0.5]});
host.check({ok: engine.gi.set(scene, {mode: "vct", quality: "high", bounces: true,
                                      cascades: [{halfSize: 32, resolution: 64, stepCells: 0}]}),
            what: "GI builds"});
engine.view.setPostFx(view, {allowOffscreen: true, ssr: 1});
engine.view.declareRoutes(view, {gather: true, reflection: true, store: true});

// the view's one hit-list entry (a mono view: one entry) - its composedRead as recordReflect last did it
const composedRead = () => {
    const vs = engine.scene.published(scene, {select: ["rayQuery"]}).rayQuery.hitViews || [];
    return vs.length === 1 ? vs[0].composedRead : null;
};
const camera = (boxed) => ({position: [0, 1.6, 6], orientation: [0, 0, 0, 1], fovDegrees: 45,
                            constrainAspect: boxed, aspect: 3.0});

// (1) THE CONTROL: unboxed, the composed picture read
engine.view.setCamera(view, camera(false));
engine.frames(8);
const plain = composedRead();
host.check({ok: plain === true, what: "CONTROL: the view without bars reads the composed picture (composedRead " + plain + ")"});
// (2) THE LAW: letterboxed, declined
engine.view.setCamera(view, camera(true));
engine.frames(8);
const boxed = composedRead();
host.check({ok: boxed === false, what: "the LETTERBOXED view's reflection declines the composed picture (composedRead " +
                                      boxed + ")"});
