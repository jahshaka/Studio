// engine.aa_profile_chain.passthrough (AA-PROFILES-1 stage 1, the spec's row (a): the chain's half; its document half is
// engine.aa_profile_chain.kind, the stereo x method half U.8's stage 2) - EACH METHOD BUILDS ITS CHAIN, AND THE
// PASSTHROUGH's SCENE IS THE PROFILE's, NEVER THE WINDOW's: on the lab's WINDOW (jahlab without --headless: its samples
// the mirror's fixed 2 while the lab's world drew, SceneMirror::windowPass), one lit cube, the view's post chain pushed
// per method. The chain's targets are read from the engine's texture list (engine.textureMemory: a workspace's local
// textures carry hashed names, so they are told apart by size and format - the window-sized render targets):
//   none: the passthrough shape - the published post chain's aa is none, its float scene target (jahPassScene, the
//         display encode's copy: the one window-sized RGBA16_FLOAT target) is made, and EVERY window-sized render
//         target holds 1 sample beside the window's 2 (OgreChain.cpp's kPassScene fsaa = ChainDesc::samples: the
//         profile None anti-aliases nothing; a window's own count reaches only what is drawn into it after the scene);
//         no window-sized RG8 target (SMAA's edges);
//   smaa: the chain - published aa smaa at the asked quality, SMAA's edge target made (the window-sized RG8).
// CONTROL: the window's own published sample count is 2 (else a 1 beside it would prove nothing).
const W = 320, H = 180;   // the lab's --size (aa_profile_chain.sh)
const view = lab.view();
const scene = engine.scene.create("aa-profile");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: [0.55, 0.6, 0.7, 1], lower: [0.12, 0.1, 0.08, 1]});
const cube = engine.node.create(scene);
engine.node.attachMesh(scene, cube, {
    mesh: engine.mesh.unitCube(scene),
    material: engine.material.createPbr(scene, {albedo: [0.9, 0.5, 0.2, 1], roughness: 0.6, emissive: [0.5, 0.18, 0.04, 1]})});
engine.node.setTransform(scene, cube, {position: [0, 0, 0], scale: [2, 2, 2]});
engine.view.lookAt(view, {eye: [4, 3, 5], target: [0, 0, 0]});

function windowTargets(format) {
    return engine.textureMemory().filter(function (t) {
        return t.renderTarget && t.width === W && t.height === H && (!format || t.format === format);
    });
}
function samplesOf(list) { return JSON.stringify(list.map(function (t) { return t.format + ":" + t.msaa; })); }

engine.view.setPostFx(view, {aa: "none"});
engine.frames(3);
let pub = engine.view.published(view);
host.check({ok: pub.sampleCount === 2, what: "CONTROL: the lab's window draws at its 2 samples (" + pub.sampleCount + ")"});
host.check({ok: pub.postFx.aa === "none", what: "none: the published chain's method is none (" + pub.postFx.aa + ")"});
const all = windowTargets();
host.check({ok: windowTargets("PFG_RGBA16_FLOAT").length === 1 && all.every(function (t) { return t.msaa === 1; }),
            what: "none: the passthrough's float scene target is made and every window-sized target holds 1 sample " +
                  "beside the window's 2 " + samplesOf(all)});
host.check({ok: windowTargets("PFG_RG8_UNORM").length === 0, what: "none: no SMAA edge target is made"});

engine.view.setPostFx(view, {aa: "smaa", aaQuality: 2});
engine.frames(3);
pub = engine.view.published(view);
host.check({ok: pub.postFx.aa === "smaa" && pub.postFx.aaQuality === 2,
            what: "smaa: the published chain's method is smaa at quality 2 (" + pub.postFx.aa + ", " + pub.postFx.aaQuality + ")"});
host.check({ok: windowTargets("PFG_RG8_UNORM").length === 1, what: "smaa: SMAA's edge target is made"});
