// usage.verbs (USAGE-STATS-1 stage 1): the two verbs in a DRIVEN session (a --script run records nothing unless the
// session door opens). OFF is exactly {enabled: false, records: true, driven: true} (a Debug tree: the row is
// registered only where the build records); the door turns it on with today's UTC date and every count 0; closing the
// door returns the OFF shape.
function assert(cond, msg) {
    if (!cond) throw new Error("assert failed: " + msg);
    console.log("ok: " + msg);
}
function offShape(s) {
    return JSON.stringify(Object.keys(s).sort()) === '["driven","enabled","records"]'
        && s.enabled === false && s.records === true && s.driven === true;
}

var off = usage.summary();
assert(offShape(off), "a driven session starts OFF: exactly {enabled: false, records: true, driven: true} (" + JSON.stringify(off) + ")");

assert(usage.setEnabled(true) === true, "usage.setEnabled(true) opens the door: true");
var on = usage.summary();
assert(on.enabled === true && on.driven === true, "the summary is enabled");
assert(/^\d{4}-\d{2}-\d{2}$/.test(on.session.day), "session.day is a UTC date (" + on.session.day + ")");
var kinds = Object.keys(on.counts).sort();
assert(JSON.stringify(kinds) === '["action","edit","scriptEdit","spaceEnter","spaceMs","verb"]',
       "counts carries the six kinds (" + kinds.join(", ") + ")");
var counted = 0;
for (var i = 0; i < kinds.length; ++i) counted += Object.keys(on.counts[kinds[i]]).length;
assert(counted === 0 && on.opens.count === 0, "every count is 0 (" + counted + " keys, " + on.opens.count + " opens)");
assert(on.machine.pending === true || on.machine.cpuThreads > 0, "machine is pending or read (" + JSON.stringify(on.machine) + ")");

assert(usage.setEnabled(false) === false, "usage.setEnabled(false) closes the door: false");
assert(offShape(usage.summary()), "...and the summary is the OFF shape again");
console.log("usage.verbs: PASSED");
