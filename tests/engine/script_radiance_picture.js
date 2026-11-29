// script.radiance_picture — THE RADIANCE PICTURE READS THE SCENE's LINEAR RADIANCE (SCRIPT-IN-ENGINE-1 stage 2 B1; the
// lead's RULED 6 and 10). Run by jahengine (the engine's own script host, no Studio, no Qt).
//
// THE LAW (a closed form, DERIVED FROM THE SHADER's OWN PIECES; irisgl at the row's commit): a rough dielectric patch
// (metalness 0, roughness 1, the Default BRDF) seen face-on under a FLAT ambient A (upper == lower), no light, no GI
// (GiParams' default mode Off), nothing else in the scene:
//   (1) upper == lower is the FLAT branch: the SH's band 0 is (upper + lower) / 2 / pi = A / pi, the higher bands 0
//       (irisgl engine/src/OgreScene.cpp:139-148), so the pixel's diffuse environment is envColourD = A / pi
//       (AmbientLighting_piece_ps.any:77, irradianceSH :17-26 - band 0 is sh0 alone);
//   (2) the material's diffuse is albedo x kD, kD = 1 / pi (OgreHlmsPbsDatablock.cpp:494-497, setDiffuse), and the
//       environment's diffuse term multiplies by pi (200.BRDFs_piece_ps.any:352-353): the two cancel;
//   (3) fresnelD = 1: the Default BRDF carries no diffuse-Fresnel flag (every datablock is PbsBrdf::Default:
//       OgreMaterials.cpp applyPbr sets it, source.one_lighting_model; FresnelHasDiffuse only from FLAG_HAS_DIFFUSE_FRESNEL, OgreHlmsPbs.cpp:853-858;
//       the @else at 200.BRDFs_piece_ps.any:341);
//   (4) the lobe is the COUPLED diffuse (JahBrdf jahCoupledDiffuse, the owner's Form B; MATERIAL-ENERGY-1 stage 3b),
//       whose environment albedo is 1 - Es(v, r) (200.BRDFs_piece_ps.any BRDF_EnvMap's Rd), Es = kS (F0 A + B) the
//       specular lobe's directional albedo: kS 1 (PbrParams' default specularColour, Materials.h:372; OgreMaterials.cpp
//       :135 setSpecular), F0 0.04 (the metallic workflow at metalness 0: 800.PixelShader SampleSpecularMap's
//       lerp( 0.04, ., m )), at the lobe's roughness 1 (no normal map: jahLobePerceptualRoughness is the material's).
//       At alpha 1 GGX's D is 1 / pi and, at v = 1, the height-correlated Smith visibility is 1 / (2 (mu + 1)) and
//       V.H = sqrt((1 + mu) / 2), so (the azimuth giving 2 pi)
//         Es(1, 1) = int_0^1 mu / (1 + mu) [F0 + (1 - F0) (1 - sqrt((1 + mu) / 2))^5] dmu    (kS 1; F0 1 gives 1 - ln 2)
//       - the table's node (31, 31) is this integral (PhotonSpecularAlbedo.h: its nodes are the converged integral);
//   (5) no specular: envColourS gets nothing from the SH (AmbientLighting_piece_ps.any:77 writes envColourD only) and
//       the scene has no probe, no sky, no planar.
// SO L = albedo x A x (1 - Es(v, r)) / pi per channel. Es is computed HERE, by this script's own quadrature of (4) -
// never copied from the media. v: the measured rectangle is the frame's central 8 x 8 of 64 x 64 at a 45-degree vertical
// field, so every pixel's view is within 4.2 degrees of the normal (its corner: atan(0.125 x tan 22.5 deg x sqrt 2)):
// v >= 0.99733, where the table's read (its last cell, nodes (30, 31) and (31, 31)) moves 1 - Es by at most 2.4e-5 - the
// law takes v = 1, 20 times under its bound (2^-11, half a half-float step).
// THE BOUND, CARD-AGNOSTIC (the lead, 2026-11-23): the view keeps its scene radiance in RGBA16F (PostFxDesc::hdrReadback),
// and HOW a card rounds a half-precision store is the device's, not a law's - so each channel read back must be ONE OF THE
// TWO HALF FLOATS THAT BRACKET L: on the half lattice at L's exponent (2^-10 steps in [1, 2)), the one at or below L or the
// one at or above it. The script computes L in double, the GPU in float: when L lies within 1e-6 (relative) of a lattice
// point, the neighbour beyond that point is admitted too (the one rule for the arithmetic's difference; at this row's
// values, fractions .85 / .42 / .20 of a step, it touches no channel). The row prints which neighbour each channel took.
// MEASURED, NOT A LAW (this box's card): every channel takes the half BELOW - the render-target write truncates (its first
// run, 2026-11-23, Studio ac69cff84; on the coupled lobe, MATERIAL-ENERGY-1 3b: r 1030/512 for 1030.20, g 1931/1024 for
// 1931.63, b 1046/512 for 1046.30).
// A IS CHOSEN SO EVERY CHANNEL's L IS ABOVE 1: a display byte clips at 1.0 (255), so the red-once arm (the display
// bytes answered for "radiance") cannot pass by luck.
// THE CONTROL: the patch's radiance is above zero in every channel. THE SETTLE: frames 16 and 60 read the same.
// RED ONCE (the train's card check; spikes/script-in-engine-1/red-once/script.radiance_picture.txt): readPixels'
// content "radiance" answering the DISPLAY bytes (a scratch arm) - the law fails.
// UNVERIFIED UNTIL ITS FIRST CARD RUN (the lead's word): that the frame adds nothing else (the route line below says
// what the scene's view ran).

const W = 64, H = 64;
const ALBEDO = [0.8, 0.5, 0.25, 1], AMBIENT = [8, 12, 26, 1], ROUGHNESS = 1;

// THE SPECULAR LOBE's DIRECTIONAL ALBEDO AT v = 1, r = 1 by Simpson's rule on (4)'s integral in n steps (n even)
const F0 = 0.04;
function specAlbedoNormal(n) {
    const f = mu => mu / (1 + mu) * (F0 + (1 - F0) * Math.pow(1 - Math.sqrt((1 + mu) / 2), 5));
    let sum = f(0) + f(1);
    for (let i = 1; i < n; ++i) sum += (i % 2 ? 4 : 2) * f(i / n);
    return sum / (3 * n);
}
const ES = specAlbedoNormal(512);
const coarse = specAlbedoNormal(256);
// the quadrature's own error, bounded by halving its step: far under the law's 2^-11
host.check({ok: Math.abs(ES - coarse) <= (1 - ES) * Math.pow(2, -16),
            what: "the specular lobe's albedo Es(1, " + ROUGHNESS + ") = " + ES.toFixed(6) + " (n 512; n 256 reads " +
                  coarse.toFixed(6) + ": the quadrature holds 2^-16 of 1 - Es)"});
const WANT = [0, 1, 2].map(c => ALBEDO[c] * AMBIENT[c] * (1 - ES) / Math.PI);
host.check({ok: WANT.every(x => x > 1),
            what: "every channel's expected radiance is above 1 (a display byte cannot read it): [" +
                  WANT.map(x => x.toFixed(4)).join(", ") + "]"});

const view = engine.view.createOffscreen({name: "radiance", width: W, height: H, background: [0, 0, 0, 1]});
const scene = engine.scene.create("radiance");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: AMBIENT, lower: AMBIENT});
engine.view.setPostFx(view, {hdrReadback: true});
const cube = engine.mesh.unitCube(scene);
const patch = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, patch, {mesh: cube,
                    material: engine.material.createPbr(scene, {albedo: ALBEDO, metalness: 0, roughness: ROUGHNESS})}),
            what: "the patch exists"});
// a 4 x 4 slab facing the camera (its +Z face at z = 0.1): the camera 2.9 m in front sees only the face
engine.node.setTransform(scene, patch, {position: [0, 0, 0], scale: [4, 4, 0.2]});
engine.view.setCamera(view, {position: [0, 0, 3], orientation: [0, 0, 0, 1]});

const centre = {x0: W / 2 - 4, y0: H / 2 - 4, x1: W / 2 + 4, y1: H / 2 + 4};
function read() {
    const r = engine.view.readPixels({view, content: "radiance"});
    host.check({ok: r !== null && r.width === W && r.height === H,
                what: "the radiance picture reads back " + (r ? r.width + " x " + r.height : "nothing: " + host.lastError())});
    const m = engine.radiance.mean(r.radiance, centre);
    engine.radiance.release(r.radiance);
    return m;
}
engine.frames(15);
const at16 = read();
engine.frames(43);
const at60 = read();
console.log("routes at frame 60: " + JSON.stringify(engine.view.routes(view)));

host.check({ok: at60[0] > 0 && at60[1] > 0 && at60[2] > 0,
            what: "THE CONTROL: the patch's radiance is above zero [" + at60.map(v => v.toFixed(6)).join(", ") + "]"});
host.check({ok: at16[0] === at60[0] && at16[1] === at60[1] && at16[2] === at60[2],
            what: "THE SETTLE: frame 16 reads frame 60's radiance [" + at16.map(v => v.toFixed(6)).join(", ") + "]"});
// THE TWO HALF FLOATS BRACKETING x (x > 0, a normal half): its lattice step at x's exponent, the point at or below, the
// point at or above (equal when x is on the lattice); and the admitted set with the 1e-6 rule
function bracket(x) {
    const step = Math.pow(2, Math.floor(Math.log2(x)) - 10);
    const lo = Math.floor(x / step) * step, hi = Math.ceil(x / step) * step;
    const admitted = [lo, hi];
    if (x - lo <= 1e-6 * x) admitted.push(lo - step);
    if (hi - x <= 1e-6 * x) admitted.push(hi + step);
    return {step, lo, hi, admitted, widened: admitted.length > 2};
}
let widened = 0;
for (let c = 0; c < 3; ++c) {
    const want = WANT[c], got = at60[c], b = bracket(want);
    widened += b.widened ? 1 : 0;
    const took = got === b.lo && got === b.hi ? "on the lattice" : got === b.lo ? "below" : got === b.hi ? "above"
               : b.admitted.includes(got) ? "the neighbour beyond (the 1e-6 rule)" : "neither";
    host.check({ok: b.admitted.includes(got),
                what: "channel " + "rgb"[c] + ": albedo x A x (1 - Es) / pi = " + want.toFixed(6) + " (" + (want / b.step).toFixed(2) +
                      " steps of 2^" + Math.log2(b.step) + "), read " + got.toFixed(6) + " = the half " + took +
                      " (bracket " + b.lo.toFixed(6) + " / " + b.hi.toFixed(6) + ")"});
}
console.log("the 1e-6 rule widened " + widened + " of 3 channels' brackets");
