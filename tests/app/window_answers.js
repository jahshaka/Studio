// app.window_answers (COLD-BOOT-1 stage 4, the lead's added acceptance (a)) - THE WINDOW ANSWERS THROUGHOUT THE STARTUP GATE.
// The boot before this script IS the subject: a virgin home's gate compiling the startup set cold (--clear-shader-cache).
// The UI thread's heartbeat (services/mainthreadheartbeat.h: a 250-ms timer on the UI thread, started by the watchdog
// BEFORE the gate) records the WORST gap between its own ticks - a UI thread inside a long call cannot tick, so the gap IS
// the freeze. THE SPAN IS THE GATE's (WINDOW-FREEZE, the lead's review 2026-12-19): the gap is read AS THE GATE RETURNS
// (app.asyncShaders().atGate.heartbeatMaxGapMs, main.cpp), the gap still running included. Read here at the script's
// first line it also held the script run's own editor boot after the gate (a File > New, the editor's entry and its
// lockstep first frames: 310-532 ms on the trunk, spikes/window-freeze/measures/), which is not the gate.
// THE LAW, IN THE HEARTBEAT's OWN TICKS: the gate never stood the UI thread still for two ticks (gap < 2 x intervalMs):
// the splash's events are pumped after every gate frame and no gate frame waits for a compile. RED on the gate that
// compiled in its frames: one freeze of 2,187 ms with the driver's cache warm (spikes/cold-boot-1/S1b arm (c)),
// 104,178 ms with it cold (arm (a)) - this row's driver cache is its own, primed by the warm-up's cold-on boot.
var hb = app.heartbeatStats();
var atGate = app.asyncShaders().atGate;
var gap = atGate ? atGate.heartbeatMaxGapMs : -1;
console.log("heartbeat: " + JSON.stringify(hb) + " - at the gate's return: maxGapMs " + gap);
var ok = hb.running === true && hb.ticks > 0 && gap >= 0 && gap < 2 * hb.intervalMs;
console.log((hb.running === true && gap >= 0 ? "ok: " : "FAIL: ") + "the UI thread's heartbeat ran through the gate (" +
            hb.ticks + " ticks of " + hb.intervalMs + " ms by now)");
console.log((gap >= 0 && gap < 2 * hb.intervalMs ? "ok: " : "FAIL: ") + "the gate's longest UI-thread stall " + Math.round(gap) +
            " ms (" + (gap / hb.intervalMs).toFixed(1) + " ticks), under 2 ticks (" + 2 * hb.intervalMs + " ms)");
if (!ok) throw new Error("app.window_answers: the window did not answer throughout the gate");
console.log("app.window_answers: PASS");
