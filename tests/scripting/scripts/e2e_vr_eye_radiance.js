// vr.eye_radiance_stereo — THE REFEREE SEES BOTH EYES (PHOTON-S0E; SPECS/PHOTON_REBUILD_SPEC.md S0 (e)): vr.eyeRadiance
// reads the stereo chain's own float scene result, both layers of ONE frame (vr.begin({radiance: true})), against
// Monado's simulated headset. Two laws, exact arithmetic (nothing here is sampled):
//   (A) A UNIFORM EMISSIVE BACKDROP, NO GEOMETRY: the Empty template under a colour sky of sRGB code C = 180 and no Sky
//       Light (gain 1, scenemirror.cpp: "NO SKY LIGHT = GAIN 1"). Every view ray meets the same emitter, whose radiance
//       is the sky texel as the sampler decodes it (an RGBA8_UNORM_SRGB strip, OgreMaterials.cpp; x the gain 1, the
//       equirect sky's shader), stored in the RGBA16F scene target: ONE float per channel, the same in every pixel of
//       every view of that sky. So EXACT CODES: each channel's min and max over each WHOLE eye equal the radiance the
//       engine's own MONO chain stores for the same backdrop (editor.screenshot's plain {radiance} probe, before the
//       session); the two eyes are the same floats (equal hashes). Not the IEC formula's float: this box's sampler
//       decodes code 180 to 0.45703125 where ((C/255 + 0.055) / 1.055)^2.4 = 0.456411 (2.5 half-float steps;
//       spikes/photon-s0e/srgb-decode-measured.txt: 12 codes, up to 0.55 % at code 8) - printed, never the bar.
//   (B) PARALLAX: a thin black panel W wide, D ahead of the head and left of centre, fronto-parallel to the head's
//       heading. A pinhole eye of focal f pixels sees a fronto-parallel segment at depth Z as f W / Z pixels wide, and
//       two eyes IPD apart along the head's x see one point at columns f IPD / Z apart - the LEFT eye's column the
//       larger (the left eye sits at -IPD/2, the point lies further to its right). So, per the SAME frame and whatever
//       f and Z are: disparity / width = IPD / W, with the left eye's panel to the right. It holds for EQUAL projections
//       only (one f, one principal point in both eyes): the row asserts vr.state().asymmetricFov === false first. And
//       for a panel FRONTO-PARALLEL AT THE READ only: Monado's simulated head turns by the clock, and a turn a of an
//       off-centre panel is a FIRST-order error (~ a LEFT / D of the disparity), so a stall between the placement and
//       the read broke it. THE HEAD IS HELD (vr.begin({holdHead: true}): every eye frame draws the session's first
//       located views), so the pose the panel is placed against IS the pose of the read; the row asserts the two equal.
//       THE BAR, DERIVED: (i) the eyes draw with no anti-aliasing (the VR policy drops SMAA, MSAA 1), so a panel edge is
//       the first or last pixel CENTRE it covers - each edge within half a pixel, so each eye's centre (first+last)/2
//       within 0.5 px and the disparity within 1 px; (ii) each width within 1 px, which reaches the prediction times
//       IPD / W (0.21 px here); (iii) the panel is a box T = 1 mm thick and the eyes see its inner side: the inner edge
//       is the BACK corner's, T further, which widens the panel by f (LEFT - W/2) T / D^2 and takes f IPD T / (2 D^2)
//       off the disparity - together T LEFT / (W D) of the prediction, 0.13 %; (iv) the panel is upright and faces the
//       held head's level heading, so the head's own pitch p and roll r stay: the eyes' line is cos r level and the
//       panel stands turned by sin r sin p, together under 2 (1 - cos tilt) = 4 (qx^2 + qz^2) of the prediction, from
//       the held pose's quaternion. |disparity - width IPD / W| <= 1 + IPD / W + ((iii) + (iv)) x the prediction. The
//       columns are read on ONE pixel row (a rolled edge crosses several rows at several columns). The eyes are
//       800 x 600, so (i) is ~3 % of a ~35 px disparity.
// THE CONTROLS (above zero): (B)'s panel is found in both eyes (its width > 10 px), and its disparity is at least 2 px,
// which is what proves the two reads are two eyes and not one eye twice (the red-once arm reads layer 0 twice: (A)
// stays green, (B) reads disparity 0 and the eyes' hashes equal). Without holdHead (B) is red on a cold driver cache.
function assert(cond, msg) {
    if (!cond) throw new Error("assert failed: " + msg);
    console.log("ok: " + msg);
}
// the measured lines, printed again at the end: a green run's record keeps the row's last 40 lines (gate_runlog.py)
var measured = [];
function measure(line) { measured.push(line); console.log(line); }
function poseText(h) {
    return JSON.stringify({ x: h.x, y: h.y, z: h.z, yaw: h.yaw, rotation: h.rotation });
}
var EW = 800, EH = 600;
var C = 180;
var IEC = Math.pow((C / 255 + 0.055) / 1.055, 2.4);

project.create("vr eye radiance " + Date.now(), { template: "empty" });
assert(world.sky("color", { color: "#b4b4b4" }) === true, "the backdrop: a colour sky of code " + C);
editor.gameView(true);   // the wearer of an editor preview sees the grid and the outline: none here
editor.frame(10);
var pumps = 10;
// THE MONO CHAIN's RADIANCE OF THE SAME BACKDROP (the reference of law (A)), written in the row's own home
var mono = editor.screenshot("vr-eye-radiance-home/backdrop.png", 64, 64, [{ x: 32, y: 32 }], "plain", { radiance: true });
pumps += mono.settleFrames;
var Lm = mono.probes[0].radiance, L = [Lm.r, Lm.g, Lm.b];
console.log("(A) the mono chain stores " + JSON.stringify(L) + " (" + mono.settleFrames + " settle frames); the IEC " +
            "formula's float " + IEC + " (" + (100 * (L[0] - IEC) / IEC).toFixed(3) + " %)");
assert(L[0] > 0.1 && L[0] < 1 && L[0] === L[1] && L[1] === L[2], "(A) the control: the backdrop is grey and lit");
assert(vr.available().available === true, "the runtime is there");
assert(vr.begin({ mirror: "left", eyeWidth: EW, eyeHeight: EH, radiance: true, hiddenAreaMask: false,
                 holdHead: true }) === true,
       "the session began: " + app.lastError());
vr.proxies(false);   // the controllers' wands are drawn in the eyes: none here
var st = null, n = 0;
while (n < 200) {
    editor.frame(1); ++n;
    st = vr.state();
    if (st.rendered > 3 && st.head && st.head.valid && st.ipd > 0) break;
}
pumps += n;
assert(st.rendered > 3 && st.head.valid, "the eyes drew (" + n + " pumps, " + st.rendered + " rendered)");
assert(st.asymmetricFov === false, "the eyes share one projection (law (B)'s premise): asymmetricFov " + st.asymmetricFov);

// (A) the uniform backdrop
var a = vr.eyeRadiance();
assert(a.width === EW && a.height === EH && a.eyes.length === 2, "one eye is " + a.width + " x " + a.height);
a.eyes.forEach(function (e) {
    var r = e.rects[0];
    measure("(A) MEASURED: " + e.eye + ": the mono chain's " + L[0] + ", min " + JSON.stringify(r.min) + " max " +
            JSON.stringify(r.max) + " mean " + JSON.stringify(r.mean) + " hash " + e.hash);
    for (var c = 0; c < 3; ++c)
        assert(r.min[c] === L[c] && r.max[c] === L[c] && r.mean[c] === L[c],
               "(A) " + e.eye + " channel " + c + ": every pixel " + r.min[c] + " .. " + r.max[c] + " (mean " +
               r.mean[c] + ") is the mono chain's " + L[c]);
});
assert(a.eyes[0].hash === a.eyes[1].hash, "(A) the two eyes hold the same floats (" + a.eyes[0].hash + ")");

// (B) the panel, left of centre, D ahead along the head's heading
var W = 0.3, D = 0.8, LEFT = 0.3, T = 0.001;
var placed = st.head;
var yaw = st.head.yaw * Math.PI / 180;
var fx = -Math.sin(yaw), fz = -Math.cos(yaw), rx = Math.cos(yaw), rz = -Math.sin(yaw);
var panel = scene.addPrimitive("cube", {
    position: [st.head.x + D * fx - LEFT * rx, st.head.y, st.head.z + D * fz - LEFT * rz],
    rotation: [0, st.head.yaw, 0], scale: [W / 2, 0.2, T / 2] });   // (the cube primitive is a 2 m cube: W x 0.4 x T m)
material.set(panel, { baseColor: "#000000", roughness: 1, metallic: 0 });
var at = st.rendered;
n = 0;
while (n < 100) {
    editor.frame(1); ++n;
    st = vr.state();
    if (st.rendered >= at + 3) break;
}
pumps += n;
var rects = [];
for (var x = 0; x < EW; ++x) rects.push({ x0: x, y0: EH / 2, x1: x + 1, y1: EH / 2 + 1 });
var b = vr.eyeRadiance({ rects: rects });
var span = b.eyes.map(function (e) {
    var first = -1, last = -1;
    e.rects.forEach(function (r, i) {
        if (r.mean[0] < 0.5 * L[0]) { if (first < 0) first = i; last = i; }
    });
    return { first: first, last: last, width: last - first + 1, centre: 0.5 * (first + last) };
});
span.forEach(function (s, i) {
    assert(s.first >= 0 && s.width > 10 && s.centre < EW / 2,
           "(B) the control: the panel is in the " + b.eyes[i].eye + " eye, left of centre: columns " + s.first + ".." +
           s.last);
});
var disparity = span[0].centre - span[1].centre;
var predicted = 0.5 * (span[0].width + span[1].width) * st.ipd / W;
var q = placed.rotation;
var bar = 1 + st.ipd / W + (T * LEFT / (W * D) + 4 * (q.x * q.x + q.z * q.z)) * predicted;
measure("(B) MEASURED: the head at the placement " + poseText(placed));
measure("(B) MEASURED: the head at the read      " + poseText(st.head));
measure("(B) MEASURED: ipd " + st.ipd + " m, widths " + span[0].width + " / " + span[1].width + " px, disparity " +
            disparity + " px, predicted " + predicted.toFixed(2) + " px, off " + (disparity - predicted).toFixed(2) +
            " px, bar " + bar.toFixed(2) + " px");
assert(disparity >= 2, "(B) the left eye sees the panel further right, by " + disparity + " px (two eyes, not one twice)");
assert(Math.abs(disparity - predicted) <= bar,
       "(B) the disparity " + disparity + " px is the projection's width x IPD / W = " + predicted.toFixed(2) + " px (bar " +
       bar.toFixed(2) + " px)");
assert(st.headHeld === true && poseText(st.head) === poseText(placed),
       "(B) the premise: the head is held, its pose at the read is its pose at the placement");
assert(b.eyes[0].hash !== b.eyes[1].hash, "(B) the eyes' pictures differ");
assert(vr.end() === true, "the session ended");
for (var k = 0; k < 5; ++k) editor.frame(1);
pumps += 5;
console.log("the editor frames pumped: " + pumps + " (the row's FRAMES)");
measured.forEach(function (line) { console.log(line); });
