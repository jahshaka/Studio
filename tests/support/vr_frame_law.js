// THE HEADSET-SIZE FRAME-LAW HARNESS (UPSCALER-U1 f; DESIGN-photon-frame-law.md § 6's GAP: "the frame-law row needs a
// headset-size stereo arm as a row, not a script"). BUILT ONCE, for every stereo frame law (the upscaler's; stage S7's
// per part): a row's script is APPENDED to this file by tests/vr/CMakeLists.txt's jah_vr_frame_law_row, and calls
//   frameLaw.measure({label, renderScale?, settle, frames, hold?}) -> {label, renderScale, eye, pumps, gpu, head, missed}
// ONE ARM: a live session on Monado's simulated headset with the eyes RENDERED at the headset's size (EYE: the Quest
// Pro's 2160 x 2376 an eye, PHOTON_REBUILD_SPEC § 8; the runtime's swapchains keep theirs, vr.begin's measurement
// override), both eyes in one pass; THE HEAD HELD STILL (vr.begin({holdHead}): the simulator wobbles and has no still
// mode, so the engine draws the first located views for the whole session - every counted frame is ONE view);
// `settle` eye frames, then `frames` eye frames COUNTED (vr.state().rendered: frames the runtime accepted, never a
// clock) inside one perf.capture, whose RESULT (perf.stop().gpu) is the engine's own GPU timestamps: the frame's span
// (its waits for the CPU inside), the BUSY span (less those waits: the GPU's work, what a frame law budgets) and each
// pass's ms a frame, {frames, n, median, p95, max, mean}. `renderScale` absent = the session follows the
// project (the eye pair's tier VR column: GiQualityFacts::renderScale via the mirror); a number is the session's arm.
// What it RETURNS, for the row to judge:
//   gpu   perf.stop().gpu as it came back;
//   head  {frames, distinct, first}: the head poses read after each counted frame and how many differ from the first
//         (THE HELD HEAD's law reads distinct === 0; the harness asserts nothing it was not asked);
//   eye   vr.state().postFx.eye's scale and 3D frame: what the eye chain drew at;
//   missed the runtime's missed display periods over the counted window.
// Bounds (a settle carries a BOUND): at most 4 pumps an eye frame; a session that never draws fails by name.
var frameLaw = (function () {
    var EYE = [2160, 2376];
    var pumpsTotal = 0;
    function must(c, m) { if (!c) throw new Error("frame law: " + m + " (" + app.lastError() + ")"); }
    function log(m) { console.log("FRAMELAW " + m); }
    // pump until the runtime ACCEPTED n more eye frames, at most 4n pumps; perFrame(k) after each accepted frame
    function eyeFrames(n, perFrame) {
        var got = 0, pumps = 0;
        while (got < n && pumps < 4 * n) {
            var r0 = vr.state().rendered;
            editor.frame(1);
            ++pumps;
            if (vr.state().rendered !== r0) { if (perFrame) perFrame(got); ++got; }
        }
        pumpsTotal += pumps;
        must(got === n, "the runtime accepted " + got + " of " + n + " eye frames in " + pumps + " pumps");
        return pumps;
    }
    function poseKey(h) { return JSON.stringify([h.x, h.y, h.z, h.rotation]); }   // (vr.state().head: {valid, x, y, z, rotation})
    function measure(o) {
        var opts = { mirror: "left", eyeWidth: EYE[0], eyeHeight: EYE[1], holdHead: o.hold !== false };
        if (o.renderScale !== undefined) opts.renderScale = o.renderScale;
        must(vr.begin(opts) === true, o.label + ": vr.begin " + JSON.stringify(opts));
        var settlePumps = eyeFrames(o.settle, null);
        var st = vr.state();
        must(st.eyeSize[0] === EYE[0] && st.eyeSize[1] === EYE[1], o.label + ": the eyes at " + st.eyeSize);
        must(st.headHeld === (o.hold !== false), o.label + ": the head held " + st.headHeld);
        var eye = st.postFx && st.postFx.eye;
        must(eye && eye.renderSize, o.label + ": the eye chain published its sizes");
        must(perf.capture({ seconds: 3600, label: "framelaw-" + o.label, trace: false }).started === true,
             o.label + ": perf.capture started");
        var missed0 = st.missedDisplayPeriods, first = null, distinct = 0, seen = 0;
        var pumps = eyeFrames(o.frames, function () {
            var k = poseKey(vr.state().head);
            if (first === null) first = k; else if (k !== first) ++distinct;
            ++seen;
        });
        var stop = perf.stop();
        must(stop.stopped === true, o.label + ": perf.stop");
        var st2 = vr.state();
        must(vr.end() === true, o.label + ": vr.end");
        // (12 frames: past the published live-view window, so the next session reads its own view: e2e_vr_upscale_sizes)
        for (var i = 0; i < 12; ++i) editor.frame(1);
        pumpsTotal += 12;
        var out = { label: o.label, renderScale: eye.renderScale, renderSize: eye.renderSize, settlePumps: settlePumps,
                    pumps: pumps, gpu: stop.gpu, head: { frames: seen, distinct: distinct, first: first },
                    missed: st2.missedDisplayPeriods - missed0 };
        log(o.label + " " + JSON.stringify({ renderScale: out.renderScale, renderSize: out.renderSize,
                                             busy: stop.gpu && stop.gpu.busy, frame: stop.gpu && stop.gpu.frame, head: out.head, missed: out.missed,
                                             pumps: pumps, settlePumps: settlePumps }));
        return out;
    }
    // THE HARNESS ROOM (S0's photon-room, irisgl/lab/envs/photon_room.cpp roomShell + buildRoom, from primitives: matte
    // rho 0.5 at roughness 1, an 8 m room with a 1 x 1 m opening, one lamp) and its camera, inside, looking across it.
    function photonRoom(tier) {
        var g = project.create("frame law photon-room " + Date.now(), { template: "basic" });
        must(g && g.length > 10, "project.create");
        scene.nodes({ depth: 1 }).forEach(function (n) { if (n.name === "Floor") must(node.remove(n.id), "the floor removed"); });
        var c = scene.addPrimitive("cube", { position: [0, -50, 0] });
        var u = node.size(c);
        node.remove(c);
        function box(name, mn, mx) {
            var id = scene.addPrimitive("cube", {
                position: [(mn[0] + mx[0]) / 2, (mn[1] + mx[1]) / 2, (mn[2] + mx[2]) / 2],
                scale: [(mx[0] - mn[0]) / u.x, (mx[1] - mn[1]) / u.y, (mx[2] - mn[2]) / u.z] });
            node.rename(id, name);
            must(material.set(id, { baseColor: "#808080", roughness: 1.0, metallic: 0 }), "material.set " + name);
        }
        var t = 0.3, h = 4.0, top = 8.0;
        box("floor", [-h - t, -t, -h - t], [h + t, 0, h + t]);
        box("ceiling", [-h - t, top, -h - t], [h + t, top + t, h + t]);
        box("wall-x0", [-h - t, 0, -h - t], [-h, top, h + t]);
        box("wall-x1", [h, 0, -h - t], [h + t, top, h + t]);
        box("wall-z0", [-h, 0, -h - t], [h, top, -h]);
        box("wall-z1-left", [-h, 0, h], [-0.5, top, h + t]);
        box("wall-z1-right", [0.5, 0, h], [h, top, h + t]);
        box("wall-z1-below", [-0.5, 0, h], [0.5, 3.5, h + t]);
        box("wall-z1-above", [-0.5, 4.5, h], [0.5, top, h + t]);
        var lamp = scene.addLight("point", { position: { x: 0, y: 6, z: 0 } });
        must(node.setProperty(lamp, "intensity", 8.0) && node.setProperty(lamp, "distance", 20.0), "the lamp");
        log("world.mode " + tier + " -> " + JSON.stringify(world.mode({ mode: tier })));
        editor.setCamera({ position: { x: 2.5, y: 1.7, z: 2.5 }, lookAt: { x: -2, y: 1.5, z: -2 } });
        for (var i = 0; i < 10; ++i) editor.frame(1);
        pumpsTotal += 10;
    }
    return { EYE: EYE, must: must, log: log, measure: measure, photonRoom: photonRoom,
             pumps: function () { return pumpsTotal; } };
})();

