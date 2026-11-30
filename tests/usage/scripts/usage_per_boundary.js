// usage.per_boundary (USAGE-STATS-1 stages 3 and 4, R8's dynamic half): usage counts at BOUNDARIES only, never per
// frame. In a driven session with the door open:
//   OPENS: N opens (a create is an open: LoadTimeline::end) give opens.count = N (CONTROL above zero: N > 0, ms > 0).
//   FRAMES: editor.frame(100) adds NO open and, of the counts, exactly 1 to verb["editor.frame"] and 1 to
//     verb["usage.summary"] (the summary that took `before` counts once it returned: a verb counts after it ran); every
//     other count stays. spaceMs is left out of this law: it is the space on screen's TIME (a snapshot adds its time
//     so far), not a count.
//   EDITS: E renames in this run give scriptEdit E (the undo spine, a run's edits) and leave `edit` as it was.
//   SPACES: one switch gives spaceEnter 1 (to the space entered) and spaceMs of the space left > 0.
function assert(cond, msg) {
    if (!cond) throw new Error("assert failed: " + msg);
    console.log("ok: " + msg);
}
/// kind:key -> count, spaceMs left out (a time).
function flat(s) {
    var out = {};
    var kinds = Object.keys(s.counts).sort();
    for (var i = 0; i < kinds.length; ++i) {
        if (kinds[i] === "spaceMs") continue;
        var keys = Object.keys(s.counts[kinds[i]]).sort();
        for (var j = 0; j < keys.length; ++j) out[kinds[i] + ":" + keys[j]] = s.counts[kinds[i]][keys[j]];
    }
    return out;
}
/// The keys whose count moved from a to b, with the move: {"kind:key": +n}.
function moved(a, b) {
    var fa = flat(a), fb = flat(b), out = {};
    var keys = Object.keys(fa).concat(Object.keys(fb)).sort();
    for (var i = 0; i < keys.length; ++i) {
        var d = (fb[keys[i]] || 0) - (fa[keys[i]] || 0);
        if (d !== 0) out[keys[i]] = d;
    }
    return out;
}
function sum(map) {
    var n = 0;
    var keys = Object.keys(map || {});
    for (var i = 0; i < keys.length; ++i) n += map[keys[i]];
    return n;
}

assert(usage.setEnabled(true) === true, "the session door opens");
var N = 3;
for (var i = 0; i < N; ++i)
    assert(project.create(project.nextFreeName("usage per boundary"), { template: "empty", discard: true }) !== "",
           "open " + (i + 1) + " of " + N + " (a create)");
var before = usage.summary();
assert(before.opens.count === N && before.opens.msTotal > 0,
       "CONTROL: N = " + N + " opens counted (" + before.opens.count + ", " + before.opens.msTotal + " ms)");

editor.frame(100);
var after = usage.summary();
assert(after.opens.count === before.opens.count && after.opens.msTotal === before.opens.msTotal,
       "editor.frame(100) adds no open (" + after.opens.count + ")");
assert(JSON.stringify(moved(before, after)) === '{"verb:editor.frame":1,"verb:usage.summary":1}',
       "editor.frame(100) adds exactly verb editor.frame 1 (and the before summary's own 1) (" + JSON.stringify(moved(before, after)) + ")");
console.log("usage.per_boundary frames " + JSON.stringify(app.frameStats({})));

var id = scene.addPrimitive("cube");
var e0 = usage.summary();
var E = 4;
for (var k = 0; k < E; ++k) node.rename(id, "usage edit " + k);
var e1 = usage.summary();
assert(sum(e1.counts.scriptEdit) - sum(e0.counts.scriptEdit) === E,
       E + " renames in the run: scriptEdit +" + (sum(e1.counts.scriptEdit) - sum(e0.counts.scriptEdit)));
assert(sum(e1.counts.edit) === sum(e0.counts.edit), "...and edit unchanged (" + sum(e1.counts.edit) + ")");

var s0 = usage.summary();
app.space("assets");
var s1 = usage.summary();
assert(sum(s1.counts.spaceEnter) - sum(s0.counts.spaceEnter) === 1
           && (s1.counts.spaceEnter.assets || 0) - (s0.counts.spaceEnter.assets || 0) === 1,
       "one switch: spaceEnter assets +1 (" + JSON.stringify(s1.counts.spaceEnter) + ")");
assert(s1.counts.spaceMs.editor > 0, "the space left has its time (" + JSON.stringify(s1.counts.spaceMs) + ")");
console.log("usage.per_boundary: PASSED");
