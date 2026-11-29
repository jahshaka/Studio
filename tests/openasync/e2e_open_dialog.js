// project.open_dialog — THE SCENE OPENS BEHIND ONE BLOCKING DIALOG, EDITOR AND PLAYER ALIKE (SHADER-SYSTEM-1 stage 7.3).
// open_dialog.sh's SECOND launch, the owner's route: project.openAsync into the PLAYER with the background compile
// policy ON (app.setAsyncShaders(true): a scripted run starts synchronous). THE WORLD is the fixture's archive
// (e2e_open_dialog_fixture.js: the basic template's world with K = 12 material permutations no other row's cache
// holds), imported here. THIS PROCESS RUNS IN A HOME OF ITS OWN whose shader cache was seeded before the fixture ran,
// so the K are compiled by the open under test and nothing before it: its step has a Materials batch in flight (the
// first cut, one process, compiled them before the open: 0 polls in flight). NEVER PROMOTED (both homes).
// THE LAWS, read at every poll of the open (a running read of app.openStats() and player.state()):
//   (1) MODAL: from the dialog's first line to THE REVEAL an application-modal window is up at every poll
//       (app.openStats().modal), and at least one poll saw it;
//   (2) THE BAR never goes back (app.openStats().bar.percent), and whenever the dialog's own read of the Materials
//       batch had work in flight (bar.inFlight, the same published frame as bar.remaining) its remaining is at least
//       1 - NOT VACUOUS: at least one such poll;
//   (3) THE REVEAL came by the PREDICATE (app.openStats().end: the engine's published state, never the 5-s bound,
//       whose law is project.reveal_rule's), its frame drew no placeholder and skipped no draw
//       (editor.openStep().landed: terms 1|2 clear); the step's frames are printed;
//   (4) THE PLAYER begins at the step's start and plays at the reveal: no poll before the reveal saw it playing, the
//       Player page was up (active) at a poll before it, and the first poll after it sees it playing with the
//       dialog closed (modal false).
//   (5) THE VIEW THE OPEN REVEALS IS WARMED, flagged as the editor's is: from the open's call through the revealed
//       (Player) view's first frame after the reveal, no Hlms permutation's shader COMPILED in a frame
//       (app.asyncShaders().graphicsCompiledInFrame, a process total, unmoved) - NOT VACUOUS: the K were compiled,
//       on the service (its completed count moved by at least K over the same span).
// CONTROL: at rest after the open no modal window is up. RED with the dialog's modality removed: (1). RED with the
// Player's view left blocking (EnginePlayerView never sets its compile mode): (5), its permutations compiled in the
// step's frames.
var failures = 0;
function ok(cond, msg) {
    if (cond) console.log("ok:   " + msg);
    else { console.log("FAIL: " + msg); ++failures; }
}
var J = JSON.stringify;

var imported = project.importArchive("open_dialog.zip");
var guid = imported ? imported.guid : "";
ok(!!guid, "the fixture's archive was imported (" + (guid || app.lastError()) + ")");

app.setAsyncShaders(true);
var K = 12;   // the fixture's permutations (e2e_open_dialog_fixture.js)
var shaders0 = app.asyncShaders();
ok(project.openAsync(guid, { play: true }) === true, "project.openAsync started the threaded open into the Player");
var polls = 0, modalPolls = 0, modalBroken = 0, wasModal = false, back = 0, lastPercent = -1;
var inFlightPolls = 0, remainingZero = 0, playedEarly = 0, activeBefore = false, afterReveal = null;
while (project.openState() === "opening" && ++polls < 200000) {
    // ORDER MATTERS: a verb returns to the event loop, so a slice (the reveal itself) can run between two reads -
    // the Player is read FIRST, so a "playing" before an unrevealed answer is truly early.
    var ps = player.state(), s = app.openStats();
    if (s.end !== "") {
        if (!afterReveal) afterReveal = { modal: s.modal, playing: player.state().playing, end: s.end };
        continue;
    }
    if (s.modal) { wasModal = true; ++modalPolls; }
    else if (wasModal) ++modalBroken;
    if (s.bar.percent < lastPercent) ++back;
    lastPercent = s.bar.percent;
    if (s.bar.inFlight > 0) {
        ++inFlightPolls;
        if (s.bar.remaining < 1) ++remainingZero;
    }
    if (ps.playing && ++playedEarly === 1) console.log("info: playing before the reveal at poll " + polls + ": "
                                                       + J({ bar: s.bar, modal: s.modal, active: ps.active }));
    if (ps.active) activeBefore = true;
}
ok(project.openState() === "idle", "the open ran to the end (" + polls + " polls)");
var end = app.openStats(), step = editor.openStep(), pz = player.state();
editor.frame(1);   // the revealed view's first frame after the reveal (renderOneFrame draws every enabled view)
var shaders1 = app.asyncShaders();
if (!afterReveal) afterReveal = { modal: end.modal, playing: pz.playing, end: end.end };
console.log("info: step " + J(step) + "; the reveal " + J(afterReveal) + "; bar " + J(end.bar));
ok(modalPolls > 0 && modalBroken === 0, "(1) MODAL from the dialog's first line to the reveal (" + modalPolls
   + " polls modal, " + modalBroken + " not)");
ok(back === 0, "(2) the bar never went back (" + back + " polls went back; last " + lastPercent + ")");
ok(inFlightPolls > 0 && remainingZero === 0, "(2) remaining >= 1 at every poll with Materials work in flight ("
   + inFlightPolls + " such polls, " + remainingZero + " read 0)");
ok(end.end === "predicate" && step.landed === true, "(3) THE REVEAL by the predicate (" + end.end + "), its frame's "
   + "terms 1|2 clear (landed " + step.landed + ")");
ok(playedEarly === 0 && activeBefore, "(4) the Player was up before the reveal and not playing (" + playedEarly
   + " polls played early)");
ok(afterReveal.playing === true && afterReveal.modal === false, "(4) at the reveal the Player plays and the dialog is "
   + "closed (" + J(afterReveal) + ")");
var inFrame = shaders1.graphicsCompiledInFrame - shaders0.graphicsCompiledInFrame;
var onService = shaders1.completed - shaders0.completed;
ok(inFrame === 0 && onService >= K, "(5) the revealed view warmed: " + inFrame + " permutation(s) compiled in a frame "
   + "through its first frame after the reveal, " + onService + " built on the service (at least " + K + ")");
ok(app.openStats().modal === false, "CONTROL: at rest no modal window is up");

if (failures) throw new Error("project.open_dialog: FAILED (" + failures + ")");
console.log("project.open_dialog: PASSED");
