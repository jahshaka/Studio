// upscale.range — THE UPSCALE's OUTPUT IS FINITE AND NEVER NEGATIVE (UPSCALER-U1 c, the design's L2; DESIGN-upscaler.md
// section 2). Run by jahengine (the engine's own script host, no Studio, no Qt).
//
// THE LAW. JahUpscale_cs.glsl reads every tap through its input hygiene (NaN by its bits reads 0, a negative channel 0,
// anything above the half float's largest 65504); its upsample blends four such taps with non-negative weights (inside
// their hull); its sharpen works in the compressed range c / (1 + max c), which lies in [0, 1), and takes the most
// negative lobe that keeps the result inside [0, 1) on the worst arrangement of the cross (then a clamp to the same
// interval for a rounding step); the expansion c' / (1 - max c') of a value in [0, 65504/65505] is finite and
// non-negative. So on ANY input the display picture holds no negative and no non-finite value. Read on the
// HARDEST case a picture offers the sharpen: a step from black to a bright HDR surface (hundreds in linear radiance,
// compressed near 1), where an unlimited lobe drives the dark side below zero.
// THE PICTURE: a rough slab under a flat ambient (the radiance picture's scene, script_radiance_picture.js) filling the
// middle of the frame at a slant, black around it, at render scale 0.5 (every edge pixel is an upsampled one).
// THE CONTROL (above zero): the picture holds both sides of the step - its least value is 0 (the black) and its greatest
// above 100 in every channel - and it is the display's size while the 3D frame is half of it.
// RED ONCE (spikes/upscaler-u1c/red-once/upscale.range.txt): the sharpen's lobe at its floor whatever the cross and the
// final clamp removed - the dark side of the step reads below zero.

const W = 97, H = 61;
// (the face's radiance is albedo x ambient x (1 - Es) / pi, script_radiance_picture.js: about 145 / 136 / 151 here)
const AMBIENT = [600, 900, 2000, 1];
const view = engine.view.createOffscreen({name: "upscale-range", width: W, height: H, background: [0, 0, 0, 1]});
const scene = engine.scene.create("upscale-range");
engine.view.setScene(view, {scene});
engine.scene.setAmbient(scene, {upper: AMBIENT, lower: AMBIENT});
const cube = engine.mesh.unitCube(scene);
const slab = engine.node.create(scene);
host.check({ok: engine.node.attachMesh(scene, slab, {mesh: cube,
                    material: engine.material.createPbr(scene, {albedo: [0.8, 0.5, 0.25, 1], metalness: 0, roughness: 1})}),
            what: "the slab exists"});
// a 1.6 x 1.2 slab turned 30 degrees about the view axis (its edges cross the pixel grid at a slant), 3 m in front
engine.node.setTransform(scene, slab, {position: [0, 0, 0], scale: [1.6, 1.2, 0.2],
                                       rotation: [0, 0, Math.sin(Math.PI / 12), Math.cos(Math.PI / 12)]});
engine.view.setCamera(view, {position: [0, 0, 3], orientation: [0, 0, 0, 1]});
engine.view.setPostFx(view, {allowOffscreen: true, hdrReadback: true, renderScale: 0.5});
engine.frames(3);

const p = engine.view.published(view, {select: ["renderWidth", "renderHeight"]});
const r = engine.view.readPixels({view, content: "radiance"});
host.check({ok: r !== null && r.width === W && r.height === H && p.renderWidth === Math.ceil(W / 2),
            what: "the picture read is the display's " + (r ? r.width + " x " + r.height : "nothing: " + host.lastError()) +
                  ", the 3D frame " + p.renderWidth + " x " + p.renderHeight});
const g = engine.radiance.range(r.radiance, {x0: 0, y0: 0, x1: W, y1: H});
engine.radiance.release(r.radiance);
host.check({ok: [0, 1, 2].every(c => g.min[c] === 0 && g.max[c] > 100),
            what: "THE CONTROL: the step is in the picture - min " + JSON.stringify(g.min) + ", max " + JSON.stringify(g.max)});
host.check({ok: g.nonFinite === 0, what: "every value finite (" + g.nonFinite + " not)"});
host.check({ok: [0, 1, 2, 3].every(c => g.min[c] !== null && g.min[c] >= 0),
            what: "no value below zero: the least of each channel " + JSON.stringify(g.min)});
