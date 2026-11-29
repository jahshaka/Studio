// ui.build_toast — WHAT BUILDS IN THE BACKGROUND, TOP LEFT, ONE BAR PER SET (SHADER-SYSTEM-1 stage 7.4b-2).
// open_dialog.sh's SECOND launch (project.open_dialog's fixture: the basic template's world with K = 8 material
// permutations this process's cache never held), opened through project.openAsync into the editor with the background
// compile policy on, the open's BOUND tuned to 0 (app.openBound, a development build's: the lead's ruling) - so the
// step reveals by "bound" on its first turn with the K in flight and the toast takes over. The row's laws never read
// the value it sets: they read the end reason, the dialog, the toast and the verb. THE LAWS, read at every poll:
//   (0) THE DEFAULT: with no call the bound reads 5000 ms (the owner's number);
//   (1) CONTROL AT REST: before the open no toast is up;
//   (2) THE BOUND's REVEAL WITH WORK IN FLIGHT: the open ended by "bound", and the first poll after it saw a set with
//       work remaining (app.buildProgress);
//   (3) THE HAND-OVER: from the open's call until the toast first hides, NO POLL (an event-loop turn: a verb returns
//       to it) where work remains and neither the modal dialog nor the toast is up - counted; the toast is never up
//       while the dialog is (both read in ONE answer, app.buildToast's modal); NOT VACUOUS: the toast was up at a poll;
//   (4) THE TOAST FOLLOWS THE VERB: at every poll it is up, its bars are its rows (the verb's answer of its last tick)
//       one a set - value the batches' landed, maximum their total, the text the set's remaining or "done";
//   (5) ITS BARS FALL TO DONE AND IT HIDES: a poll saw every bar done, and the toast hidden after it, within kFrames;
//   (6) IT NEVER TAKES FOCUS: at every poll it is up, the focus widget is not in it, it is not the active window, AND
//       its native window tells a window manager so (the platform window's WindowDoesNotAcceptFocus flag and its
//       show-without-activating property: X11's WM_HINTS input False and a zero user time);
//   (7) IT SITS JUST BELOW THE TOOLBAR (the owner, 2026-11-29): at every poll it is up, its rectangle meets no visible top
//       band (the header with the logo, the toolbar: read from the bands' own geometry) and its top is within kJustBelow
//       pixels of the lowest band's bottom; NOT VACUOUS: a band was visible (bandsBottom > 0).
// RED with the toast's focus guards removed (WA_ShowWithoutActivating and WindowDoesNotAcceptFocus, a scratch arm): (6),
// by its declarations - the rig's Xvfb has NO window manager, so a shown window is never activated there and the
// behaviour alone stayed green with both guards removed (spikes/shader-system-1/w2/toast/arm-...-stayed-green.txt).
var failures = 0;
function ok(cond, msg) {
    if (cond) console.log("ok:   " + msg);
    else { console.log("FAIL: " + msg); ++failures; }
}
var J = JSON.stringify;
var kFrames = 600;   // the bound on the toast's life after the reveal: K jobs on the service land in a few dozen frames
var kJustBelow = 24;  // "just below": the toast's top no further under the lowest band than the toast's own window margin

ok(app.openBound() === 5000, "(0) THE DEFAULT: an untuned open's bound reads 5000 ms (" + app.openBound() + ")");
var imported = project.importArchive("open_dialog.zip");
var guid = imported ? imported.guid : "";
ok(!!guid, "the fixture's archive was imported (" + (guid || app.lastError()) + ")");
app.setAsyncShaders(true);
editor.frame(30);
app.waitForAsyncShaders();
var rest = app.buildToast(), restFrames = 0;
while (rest.visible && restFrames < kFrames) { editor.frame(1); ++restFrames; rest = app.buildToast(); }
ok(rest.visible === false, "(1) CONTROL at rest: no toast before the open (" + restFrames + " frames to settle)");
ok(app.openBound(0) === 0, "the open's bound tuned to 0 ms (" + app.lastError() + ")");

function workRemains(p) {
    for (var i = 0; i < p.sets.length; ++i) if (p.sets[i].remaining > 0 || p.sets[i].intakeOpen) return true;
    return false;
}
// one bar a set from the toast's rows (BuildToast::bars): the never-zero rule over the set's batches together
function expectedBars(rows) {
    var out = [], at = {};
    for (var i = 0; i < rows.length; ++i) {
        var r = rows[i];
        if (!(r.name in at)) { at[r.name] = out.length; out.push({ name: r.name, landed: 0, total: 0, remaining: 0, done: true }); }
        var b = out[at[r.name]];
        b.landed += r.landed;
        b.total += r.total;
        b.remaining = Math.max(b.remaining, r.remaining, b.total - Math.min(b.landed, b.total));
        b.done = b.done && !r.intakeOpen && r.remaining === 0;
    }
    return out;
}
function barsFollow(t) {
    var want = expectedBars(t.rows);
    if (want.length !== t.bars.length) return false;
    for (var i = 0; i < want.length; ++i) {
        var w = want[i], b = t.bars[i];
        var text = w.done ? w.name + " — done" : w.name + " — " + w.remaining + " left";
        if (b.name !== w.name || b.value !== w.landed || b.maximum !== w.total || b.text !== text) return false;
    }
    return true;
}
function allDone(t) {
    if (t.bars.length === 0) return false;
    for (var i = 0; i < t.bars.length; ++i) if (!/ — done$/.test(t.bars[i].text)) return false;
    return true;
}

var polls = 0, gaps = 0, bothUp = 0, toastPolls = 0, notFollowed = 0, focusTaken = 0, firstAfter = null;
var sawAllDone = false, hiddenAfterDone = false, firstShown = null, firstGap = null, misplaced = 0, bandSeen = false;
function watch(p, s, t) {
    ++polls;
    var remains = workRemains(p);
    // the dialog and the toast from ONE answer (app.buildToast's modal): one UI-thread moment, never two verbs apart
    if (remains && !t.modal && !t.visible) { ++gaps; if (!firstGap) firstGap = { poll: polls, sets: p.sets, end: s.end }; }
    if (t.modal && t.visible) ++bothUp;
    if (t.visible) {
        ++toastPolls;
        if (!firstShown) firstShown = t;
        if (!barsFollow(t)) { if (++notFollowed === 1) console.log("info: the first unfollowed toast " + J(t)); }
        if (t.focusInToast || t.activeIsToast || !t.declaresNoFocus || !t.showsWithoutActivating) {
            if (++focusTaken === 1) console.log("info: focus taken or not declared away " + J(t));
        }
        if (t.bandsBottom > 0) bandSeen = true;
        if (t.coversBand || t.y < t.bandsBottom || t.y - t.bandsBottom > kJustBelow) {
            if (++misplaced === 1) console.log("info: the first misplaced toast " + J(t));
        }
        if (allDone(t)) sawAllDone = true;
    } else if (sawAllDone) hiddenAfterDone = true;
}
ok(project.openAsync(guid) === true, "project.openAsync started the threaded open into the editor");
while (project.openState() === "opening" && polls < 200000) {
    // THE VERB FIRST, THEN THE TOAST: the UI thread runs between two verbs, so the dialog's state is the toast's answer's
    // own (t.modal) - read from a second verb, a dialog that closed between the two reads counted once as "both up"
    // (batch 4's card check: 1 poll of 216). openStats here only names the end of a gap.
    var p = app.buildProgress(), s = app.openStats(), t = app.buildToast();
    watch(p, s, t);
}
var end = app.openStats();
var frames = 0;
for (; frames < kFrames && !hiddenAfterDone; ++frames) {
    var p2 = app.buildProgress(), s2 = app.openStats(), t2 = app.buildToast();
    if (!firstAfter) firstAfter = { sets: p2.sets, toast: t2.visible, modal: t2.modal };
    watch(p2, s2, t2);
    editor.frame(1);
}
console.log("info: the open ended " + J(end.end) + "; the first poll after it " + J(firstAfter) + "; the toast first up "
            + J(firstShown));
ok(end.end === "bound" && firstAfter && workRemains({ sets: firstAfter.sets }),
   "(2) the open revealed by the bound (" + end.end + ") with work remaining at the first poll after it");
ok(gaps === 0 && bothUp === 0 && toastPolls > 0, "(3) THE HAND-OVER: " + gaps + " poll(s) of " + polls + " with work "
   + "remaining and neither the dialog nor the toast up" + (firstGap ? " (the first " + J(firstGap) + ")" : "") + ", "
   + bothUp + " with both up; the toast up at " + toastPolls + " poll(s)");
ok(notFollowed === 0, "(4) the toast's bars were its rows at every one of its " + toastPolls + " polls (" + notFollowed
   + " not)");
ok(sawAllDone && hiddenAfterDone, "(5) its bars fell to done and it hid, " + frames + " frames after the reveal (bound "
   + kFrames + ")");
ok(focusTaken === 0, "(6) it never took focus and its window declared it takes none (" + focusTaken + " of "
   + toastPolls + " polls in it, active, or not declaring WindowDoesNotAcceptFocus and show-without-activating)");
ok(misplaced === 0 && bandSeen, "(7) it sat just below the toolbar: " + misplaced + " of " + toastPolls + " polls "
   + "covering a top band or more than " + kJustBelow + " px under the lowest (a band seen: " + bandSeen + ")");
app.openBound(5000);

if (failures) throw new Error("ui.build_toast: FAILED (" + failures + ")");
console.log("ui.build_toast: PASSED");
