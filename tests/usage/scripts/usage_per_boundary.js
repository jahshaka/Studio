// usage.per_boundary (USAGE-STATS-1 stage 3, R8's dynamic half): usage counts at BOUNDARIES only, never per frame. In a
// driven headless session with the door open: N opens (a create is an open: LoadTimeline::end) give opens.count = N;
// then editor.frame(100) adds NOTHING - every count and the opens stay as they were (stage 4
// restates it with verbs counted: editor.frame then adds exactly 1 to verb["editor.frame"]). CONTROL above zero: N > 0
// opens counted, and the opens' total ms > 0.
function assert(cond, msg) {
    if (!cond) throw new Error("assert failed: " + msg);
    console.log("ok: " + msg);
}
function flat(s) {
    var out = {};
    var kinds = Object.keys(s.counts).sort();
    for (var i = 0; i < kinds.length; ++i) {
        var keys = Object.keys(s.counts[kinds[i]]).sort();
        for (var j = 0; j < keys.length; ++j) out[kinds[i] + ":" + keys[j]] = s.counts[kinds[i]][keys[j]];
    }
    return JSON.stringify(out);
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
assert(flat(after) === flat(before), "editor.frame(100) adds 0 to every count (" + flat(after) + ")");
console.log("usage.per_boundary frames " + JSON.stringify(app.frameStats({})));
console.log("usage.per_boundary: PASSED");
