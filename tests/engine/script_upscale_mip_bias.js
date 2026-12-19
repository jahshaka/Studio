// upscale.mip_bias — THE SPATIAL UPSCALER SHARPENS NO TEXTURE LOOKUP (UPSCALER-U1 e; DESIGN-upscaler.md section 2,
// U1-e; the lead's ruling of 2026-12-19). Run by jahengine (the engine's own script host, no Studio, no Qt).
//
// THE LAW. A scene drawn at an INTERNAL size s x the display's (PostFxDesc::renderScale) has 1/s times fewer pixels a
// side, so the hardware's level of detail for a material texture rises by log2(1/s). The spatial upscaler's mip bias
// is 0 (OgreChain.cpp kSpatialUpscaleMipBias, handed to every scene pass into an internal target as
// CompositorPassSceneDef::mTextureMipBias): a lookup at the internal size sees the mips the hardware picks for that
// size, exactly as a native frame does (at s = 1 the two are the same frame), and no lookup is sharpened below scale 1
// (a negative bias restores frequencies the internal grid cannot sample: a moire one frame's upscale cannot resolve;
// log2(s) is the temporal upscaler's, U3). So the level of detail sampled at s is s = 1's plus log2(1/s) at the same
// pose: |LOD(s) - LOD(1) - log2(1/s)| <= BAR, at s = 0.5 and 0.8, through BOTH material paths: the Atom decode (the
// default draw) and PBS (engine.atom.setDraw off).
// THE INSTRUMENT. tests/engine/fixtures/upscale_mip_levels.dds (made by make_mip_levels.py beside it): 64 x 64, seven
// mip levels each ONE flat grey, 30 x (the level + 1). A trilinear read at level of detail L returns 30 (L + 1) / 255,
// so the sampled value IS the level the hardware used. The texture is the emissive map of a plane facing the camera
// (albedo 0, no ambient, no light: the radiance is the emissive alone, E x the texel), an 8 m quad 3 m before the
// camera whose OWN uvs tile the texture K = 34 times a side (the material's uvScale is not used: in jahengine it
// leaves the emissive map untiled, the finding of spikes/upscaler-u1g), so its level of detail at s = 1 is
// log2(64 K / 8 x 2 x 3 tan(22.5 deg) / H) = 2.49 (the 45-degree camera), between two levels. A plane parallel to the
// image has the same uv derivatives at every pixel, so its level of detail is one number over the whole picture, and
// the upscale keeps a uniform field (upscale.constant).
// THE DISPLAY's SIZE is chosen so s x W and s x H are whole at both scales (160 x 120: 128 x 96 and 80 x 60): the 3D
// frame is then exactly s times the display a side (the row checks the published size) and log2(1/s) is the exact rise.
// THE BAR, DERIVED: the level of detail's fixed-point step, 2^-8 (mipmapPrecisionBits, 8 on this card: the trilinear
// weight is snapped to 1/256), once in each reading; and in radiance, each reading's half-float roundings - the
// shader's half-precision product and the stored target, half a step each - plus at s < 1 the upscale's own (one step,
// upscale.constant's law): three half-float steps of the value in all, in level-of-detail units 255 / (30 E) x it.
// THE CONTROLS (above zero): the item is drawn by the path the arm names (the Atom status's item counts); at s = 1 the
// plane's level of detail lies in [1.25, 4.75] with a fraction in [0.1, 0.9] (two levels blended: a reading off by a
// whole level could not hide in a clamp at either end; at s 0.5 it is then at most 5.75, under the last level, 6);
// the region is uniform within the bar; the 3D frame's published size is the display's times s; the rise the law
// expects is not zero (1 and 0.32 levels, far over the bar), so a chain that did not scale would read red.
// RED ONCE (spikes/upscaler-u1g/red-once/upscale.mip_bias.txt): the chain's bias set to log2(s) (the display's detail,
// U1-e as first built) - LOD(s) reads LOD(1), a whole level sharper at 0.5, on both paths.

const W = 160, H = 120, E = 100, K = 34;
const view = engine.view.createOffscreen({name: "upscale-mip-bias", width: W, height: H, background: [0, 0, 0, 1]});
const scene = engine.scene.create("upscale-mip-bias");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: [0, 0, 0, 1], lower: [0, 0, 0, 1]});
const tex = engine.texture.load(scene, {path: "upscale_mip_levels.dds", srgb: false});
host.check({ok: tex !== null, what: "the mip-level fixture loads (" + (tex === null ? host.lastError() : "a texture") + ")"});
const mat = engine.material.createPbr(scene, {albedo: [0, 0, 0, 1], emissive: [E, E, E, 1], metalness: 0, roughness: 1});
host.check({ok: engine.material.setTexture(scene, mat, {slot: "emissive", texture: tex}), what: "the emissive map binds"});
// the quad, counter-clockwise seen from +z (Ogre's front), its uvs [0, K] a side
const quad = engine.mesh.create(scene, {positions: [-4, -4, 0, 4, -4, 0, 4, 4, 0, -4, 4, 0],
                                        normals: [0, 0, 1, 0, 0, 1, 0, 0, 1, 0, 0, 1],
                                        uvs: [0, K, K, K, K, 0, 0, 0], indices: [0, 1, 2, 0, 2, 3]});
const plane = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, plane, {mesh: quad, material: mat}), what: "the plane exists"});
engine.view.setCamera(view, {position: [0, 0, 3], orientation: [0, 0, 0, 1]});

// the central half of the picture (well inside the plane), as one mean and its range
const X0 = W / 4, X1 = 3 * W / 4, Y0 = H / 4, Y1 = 3 * H / 4;
const toLod = r => r / E * 255 / 30 - 1;
const toLodStep = d => d / E * 255 / 30;   // a difference of radiance in level-of-detail units
const step = v => Math.pow(2, Math.floor(Math.log2(Math.max(v, 6.1e-5))) - 10);   // one half-float step at v
function reading(s) {
    engine.view.setPostFx(view, {allowOffscreen: true, hdrReadback: true, renderScale: s});
    // THE SETTLE (bounded): the file loads asynchronously; read until two reads agree, at most 40 frames
    let last = null, r = null, frames = 0;
    for (; frames < 40; frames += 2) {
        engine.frames(2);
        const px = engine.view.readPixels({view, content: "radiance"});
        if (px === null) continue;
        const g = engine.radiance.range(px.radiance, {x0: X0, y0: Y0, x1: X1, y1: Y1});
        const m = engine.radiance.mean(px.radiance, {x0: X0, y0: Y0, x1: X1, y1: Y1});
        engine.radiance.release(px.radiance);
        r = {mean: m[0], rgb: [m[0], m[1], m[2]], lo: g.min[0], hi: g.max[0], w: px.width, h: px.height};
        if (last !== null && last.mean === r.mean && r.mean > 0) break;
        last = r;
    }
    const p = engine.view.published(view, {select: ["renderWidth", "renderHeight"]});
    host.check({ok: r !== null && frames < 40 && r.w === W && r.h === H && p.renderWidth === Math.round(W * s) &&
                    p.renderHeight === Math.round(H * s),
                what: "s " + s + ": settled in " + frames + " frames (bound 40); the picture read is " +
                      (r ? r.w + " x " + r.h : "nothing") + ", the 3D frame " + p.renderWidth + " x " + p.renderHeight});
    return r;
}

function arm(atom) {
    const name = atom ? "Atom's decode" : "PBS";
    engine.atom.setDraw(scene, {on: atom});
    const one = reading(1);
    const st = engine.scene.atomDrawStatus(scene);
    // (the door's split: on, the plane is one of the items the id pass draws and the decode shades; off, PBS draws all)
    host.check({ok: atom ? st.on === true && st.atomItems > 0 : st.on === false,
                what: name + ": the control: the plane is drawn by it (split on " + st.on + ", atomItems " +
                      st.atomItems + ", pbsItems " + st.pbsItems + ")"});
    const lod1 = toLod(one.mean);
    host.check({ok: lod1 >= 1.25 && lod1 <= 4.75 && lod1 - Math.floor(lod1) >= 0.1 && lod1 - Math.floor(lod1) <= 0.9,
                what: name + ": the control: at s 1 the plane is sampled at level of detail " + lod1.toFixed(4) +
                      " (in [1.25, 4.75], between two levels; the region's mean rgb " + one.rgb.map(v => v.toFixed(3)) + ")"});
    const uniformBar = Math.pow(2, -8) + toLodStep(step(one.hi));
    host.check({ok: toLodStep(one.hi - one.lo) <= uniformBar,
                what: name + ": the control: the plane's level of detail is uniform at s 1 (" + toLod(one.lo).toFixed(4) +
                      " .. " + toLod(one.hi).toFixed(4) + ", bar " + uniformBar.toFixed(4) + ")"});
    for (const s of [0.5, 0.8]) {
        const r = reading(s);
        const lod = toLod(r.mean);
        const want = lod1 - Math.log2(s);
        const bar = 2 * Math.pow(2, -8) + toLodStep(3 * step(Math.max(r.mean, one.mean)));
        host.check({ok: Math.abs(lod - want) <= bar,
                    what: name + ": THE LAW at s " + s + ": the sampled level of detail " + lod.toFixed(4) +
                          " equals s 1's " + lod1.toFixed(4) + " + log2(1/s) = " + want.toFixed(4) + " within " +
                          bar.toFixed(4) + " (no lookup sharpened; the display's detail, bias log2(s), would read " +
                          lod1.toFixed(4) + ")"});
    }
}

arm(true);
arm(false);
