#!/bin/bash
# gi.hold_after_stop (PHOTON-2 stage 2 and its round, SPECS/PHOTON_2_SPEC.md rev 8's H4 as rev 9 restated it: J1-J5) —
# THE GATHER SETTLES, THEN HOLDS.
# jahlab's stillness door at 960x540, five sessions; the gather's four states (H1): MOVING, SETTLING (the camera still,
# an input written or owed: the EMA, no hold), RESTING (the rest mean), HELD; the field's rest budget (H2):
#   ROOM, a 1.2 m walk inside one lattice cell (the no-regression check; PHOTON-7 stage 5, 5-5, the lead's ruling - the
#     demand's read-back lags, so a face the walk's last frames first hit arrives after the stop, and admitting it is
#     right): (1) EVERY GI ROW AFTER THE STOP IS OWED BY THE MOTION, within its bound - a card row is a DEMAND ARRIVAL
#     whose stamps all predate the stop, admitted within the demand's period + its read-back lag of it
#     (CardCacheStatus::demandReadEvery + demandReadLag) and captured the frame after, or a ROUND whose every root is
#     owed (PHOTON-7 stage 10, R3 (c): an owed arrival's card-to-card rounds, the rest's one decision - owed_rows.py);
#     a field row is the REFINEMENT
#     of a plane the window entered before the stop (no window move after it), within the restart's depth + the
#     marks' lag (GiStatus::ifdRestartDepth + ifdMarkLag) - every post-stop row printed with its cause and its stamp,
#     KNOWN RED (PHOTON-7 8B, 2026-10-29; the bug lane's on photon-7, its owner named at 8B's hand-off): "the plaster
#     <= 1 code a frame" fails on ONE PIXEL of the image's last row, (873, 539), a one-frame 6-code dip (59 -> 53 -> 59) at
#     frames carrying visible card_to_card relights (58-60 after the stop; the same class exposed by timing at 14/19 and
#     24/28 on 8B's earlier tips) - measured NOT the gather (its diffuse, rough specular and sky visibility steady there),
#     NOT the reflection (its view steady), NOT the area visibility's rest; the pass is the instrument's to name.
#     any other cause or a row past its bound RED; (2) the gather held <= the last such row + C + 17 (C since PHOTON-7
#     stage 8B, B1: the cells' measured convergence after it - converge_after); the plaster's
#     per-frame change <= 1 code from frame 1;
#   ROOM, a lamp step 8 -> 12 at rest (f, J2; its rise law RE-STATED by RELIGHT-B as (f1)-(f3), the judge below): THE FIELD'S LAW (PHOTON-7 stage 5, 5-4: the 36 frames were the deleted
#     rest budget's arithmetic) - its last write <= max(the voxel store's rest frame, the frame the integrations owed
#     then run out at that frame's grant) + the restart's depth (4) + the marks' readback lag (4) + 1, and every frame
#     while restarts are owed spends its whole grant (field_law, below) - the per-frame change non-increasing over
#     10-frame windows to the hold -
#     THE RISE LAW, tests/support/rise_law.py (PHOTON-7 stage 0's read R2: one robust noise figure for the whole
#     series, never a window's own, and every window judged against it, its mean and each of its frames - a burst of
#     any length is a rise - and each frame against the frame before, phase-free, a one-frame dip printed and judged past
#     (URGENT #138); the tolerance THIS row's own, rule R3; J5's 0.01 is the court's (a) only), then the hold,
#     and 0 codes after it;
#   COURT, the 15 m crossing (cascade commits inside the walk), after the stop: (a) (RE-STATED by RELIGHT-B as (a1) NO POP,
#     (a2) HOLD, the judge below; formerly) the per-frame change
#     non-increasing over 10-frame windows until the hold (0.01-code tolerance, J5); (b) 0 codes after the hold - no
#     burst; (c) THE GATHER's hold <= the last frame it waited on + 17 (the door's hold_key: since PHOTON-7 stage 8B (B1)
#     an input reached a cell of the gather - its rest is per cell - and its hold is the LAST hold run's start: a hold
#     an input ended after it does not count; its OWN hold,
#     gather_held - PHOTON-7 stage 10, the contract: the view holds when EVERY reader holds, so the view's hold is at
#     or after the gather's and the reflection's own, and (b) reads the view's); (g) NO READER
#     WEIGHT BELOW 1 (PHOTON-7 stage 5, 5-5: the window's guard band keeps up with the eye) - the field's read region
#     holds no empty probe (GiStatus::ifdReadUnheld) on any frame of the move's trail and after it; the field's
#     law (the room's, above; the 40 frames deleted with the rest budget); the rest frames' GPU against the moving
#     median and the walk's marks per outer commit printed;
#     (d, J1) a step frame's extra GPU (the ifd.follow row: the entered planes invalidated, then integrated fresh at
#     the budget in the guard band, 5-5) <= 3 ms, and on the move's last 60 frames the step frames (ifd.follow) step no
#     more pixels beyond their 3x3 neighbourhood's motion change of the frame before (the door's step_px) than the same
#     frames of the same crossing with the planes integrated in the step frame (the arm gi.fieldEnterInline) - by at
#     most 2 % of that run's or 50 pixels;
#     the rest budget's share of a settling frame's busy GPU printed (J4's bar, <= 0.5 ms, is Bistro's, measured in
#     the lab);
#   COURT, THE FOLIAGE CLASS (K5: foliage = the alpha-tested canopy, its leaf mask): the gather wrote its class on the
#     canopy (>= 1000 foliage pixels in its own history at the stop - 0 when the class has no writer: the base), and
#     the same crossing again under the class-off arm (gather.classOff: every pixel the 1 % rule, no class split) -
#     the pixels whose history only the foliage rule accepted (a depth delta between the 1 % and the 3 % bounds: the
#     door's foliage_rule) > 0 with the class and 0 under the arm (red on an inverted or missing class test, L8); the
#     canopy's share of pixels restarting their history during the move's last 60 frames and its per-frame change
#     after the stop, class vs no class, printed.
# TWO ROWS, ONE PER SCENE (URGENT #147, 2026-11-02: the five sessions in one row were 38-40 s quiet, 55.94 s solo under the
# shared box's load and a 60.06-s TIMEOUT in a master at load 7.6-8.8, with the frame lines identical between the runs -
# only the GPU's ms moved; split by proof, every session, frame and assertion kept): `room` = gi.hold_after_stop (the
# sub-cell walk's (1), (2) and the plaster; the lamp step's (f) - THE FIELD'S LAW and THE RISE LAW, unchanged), 817 frames;
# `court` = gi.hold_after_stop.court (the crossing's (a), (b), (c), (g), (d) and the foliage class K5 / L8: court-x,
# court-off, court-inline - the one crossing every court law reads), 1449 frames.
# usage: hold_after_stop.sh <jahlab> <work dir> room|court
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; PART=${3:?room or court}
case "$PART" in
    room)  RUNS="room-sub:photon-room room-lamp:photon-room"; ROW=gi.hold_after_stop ;;
    court) RUNS="court-x:photon-court court-off:photon-court court-inline:photon-court"; ROW=gi.hold_after_stop.court ;;
    *) echo "usage: hold_after_stop.sh <jahlab> <work dir> room|court" >&2; exit 64 ;;
esac
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WD"; mkdir -p "$WD"
ROOM=1.5,2,3,1.5,1.5,-4
# (120 frames: R3 - the stop's whole consequence, its arrivals' card-to-card rounds and the rest's one decision, lies
# before the hold, and (2)'s bound is the last owed row + 17: measured 74, past the old 60-frame window)
printf 'stillness teleport:0.3,2,3,0.3,1.5,-4/hold:300/walk:%s:30 120 out=room-sub\nquit\n' "$ROOM" > "$WD/room-sub.lab"
# (the lamp step (f): the room to its rest UNPACED - the test door gi.cardsUnpaced, the lead's ruling (A)(ii): the
# pace changes when, not what - then the pace back on and the lamp's step PACED, the product's; the window holds the
# paced follow (measured: the hold at 197, RELIGHT-B's trial 20261214T065631.022194Z-2847923) with every frame dumped
# for (f1); a hold not reached inside it is a FAIL, never a wait)
printf 'camera %s\narm gi.cardsUnpaced 1\nrest 1200 held\narm gi.cardsUnpaced 0\nframes 2\nlamp lamp intensity 12\nstillness teleport:%s/hold:1 300 dumprgb=room-lamp dumpwin=%s out=room-lamp\nquit\n' \
    "$ROOM" "$ROOM" "$(seq -s, 0 299)" > "$WD/room-lamp.lab"
printf 'stillness teleport:0,3,18,0,3,-6/hold:300/walk:0,3,3,0,3,-21:60 120 trail=60 restarts out=court-x\nquit\n' > "$WD/court-x.lab"
printf 'arm gather.classOff 1\nstillness teleport:0,3,18,0,3,-6/hold:300/walk:0,3,3,0,3,-21:60 120 trail=60 restarts out=court-off\nquit\n' > "$WD/court-off.lab"
printf 'arm gi.fieldEnterInline 1\nstillness teleport:0,3,18,0,3,-6/hold:300/walk:0,3,3,0,3,-21:60 120 trail=60 out=court-inline\nquit\n' > "$WD/court-inline.lab"
for run in $RUNS; do
    name=${run%%:*}; env=${run#*:}
    sed -i '1i row aaDesktop 0' "$WD/$name.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
    "$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env "$env" --script "$WD/$name.lab" \
        > "$WD/$name.log" 2>&1
    rc=$?
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($name) exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/$name.log" | head; tail -5 "$WD/$name.log"; exit 1; }
    grep '^LAB STILLNESS walk' "$WD/$name.log" | cut -c1-300
done
python3 -I - "$WD" "$HERE/../support" "$PART" "$ROW" <<'PY'
import csv, glob, math, os, re, sys
import numpy
wd, part, row = sys.argv[1], sys.argv[3], sys.argv[4]
sys.path.insert(0, sys.argv[2])
import owed_rows, rise_law
# THE CONVERGENCE AFTER A WRITE (PHOTON-7 stage 8B, B1, the lead's ruling: a cell's rest starts when no input reaches it
# AND its history has caught up with its samples): C, the frames after frame f before the gather's rest begins again
# (rest_frames 1 after 0, or a restart) - measured, so a hold's bound after a write is C + N + 1, never a fixed N + 1
def converge_after(w, f):
    for i in range(1, len(w)):
        fr = int(w[i]["frame"])
        if fr <= f: continue
        now, before = int(w[i]["rest_frames"] or 0), int(w[i - 1]["rest_frames"] or 0)
        if now >= 1 and (before == 0 or now < before): return fr - f - 1
    return 0
def handover_after(w, f, h):
    # B3 (PHOTON-7 stage 8B): THE HAND-OVER's frames - a refinement on a held cell re-rests it in the background and then
    # walks its picture to the new rest at a code a frame, M = ceil(delta / one code) frames (the engine's handover_m,
    # the longest begun on a frame); the rest's completion includes the walk, so a hold lands M frames later
    m = 0
    for r in w:
        fr = int(r["frame"])
        if fr > f and (h is None or fr <= h): m = max(m, int(r.get("handover_m") or 0))
    return m
def window(name, part="walk"):
    return [r for r in csv.DictReader(open(os.path.join(wd, "data", "stillness", name + ".tsv")), delimiter="\t") if r["window"] == part]
rows_of = owed_rows.rows_of
def held_from(w, col="held"):
    return next((int(r["frame"]) for r in w if r[col] == "1"), None)
# THE GATHER's HOLD IS ITS LAST HOLD RUN's START (PHOTON-7 stage 8B, B1, the lead's ruling: the gather rests per cell, so
# an input reaching a cell after a hold ends that hold - the hold that counts lasts to the window's end; None: it ends
# unheld) - the door's gatherHoldFrame, read the same way
def last_held_from(w, col):
    start = None
    for r in w:
        if r[col] == "1":
            if start is None: start = int(r["frame"])
        else:
            start = None
    return start
def windows_to(w, h):
    chg = [float(r["all_mean"]) for r in w]
    end = h if h is not None else len(w)
    return [sum(chg[a:min(a + 10, end)]) / max(1, min(10, end - a)) for a in range(1, end, 10)]
def field_law(w):
    # PHOTON-7 stage 5 (5-4), THE LEAD'S LAW for the field's last write (36 / 40 were B8's arithmetic, deleted with it):
    # <= max(the voxel store's rest frame R - the first frame from which the chain owes nothing - and the frame the owed
    # integrations run out at R's grant) + the restart's depth + the marks' readback lag + 1 (GiStatus::ifdRestartDepth,
    # ifdMarkLag: the engine's constants, never a literal); and every frame while restarts are owed spends its whole grant
    # (within one restart's depth).
    fr = [int(r["frame"]) for r in w]
    owed = [int(r["store_owed"]) for r in w]
    R = next((fr[i] for i in range(len(w)) if not any(owed[i:])), None)
    last = max([f for r, f in zip(w, fr) if any(n.startswith("ifd.") for n in rows_of(r))] or [-1])
    short = [(fr[k], int(w[k]["ifd_spent"]), int(w[k]["ifd_grant"])) for k in range(1, len(w))
             if int(w[k - 1]["ifd_owed_restarts"]) > 0 and int(w[k]["ifd_spent"]) + int(w[k]["ifd_restart_depth"]) <= int(w[k]["ifd_grant"])]
    spend = " ".join("%d:%s/%s" % (fr[k], w[k]["ifd_spent"], w[k]["ifd_grant"]) for k in range(len(w)) if int(w[k]["ifd_grant"]))
    if R is None:
        return None, None, None, None, last, short, spend
    i = fr.index(R)
    W = int(w[i]["ifd_owed_integrations"])
    grants = [int(r["ifd_grant"]) for r in w[i:] if int(r["ifd_grant"])]
    G = grants[0] if grants else 0
    exhaust = R + (-(-W // G) if W and G else 0)
    return R, W, G, max(R, exhaust) + int(w[i]["ifd_restart_depth"]) + int(w[i]["ifd_mark_lag"]) + 1, last, short, spend
def reversal(dump, w, end, bar):
    # (f1) NO REVERSAL (the room's header below): per pixel-channel over the dumped frames 0..end (the step to the view's
    # hold), its REVERSAL - the smaller of its largest retreat from its running maximum and from its running minimum
    # (0 for a sequence that moves one way). Read in strips (memory). Returns (the largest reversal, the count over
    # `bar`, the count over one bare code, the pixel-channels judged, the worst (reversal, x, y, channel), the rows
    # holding a reversal over one code).
    files = {}
    for p in glob.glob(os.path.join(dump, "*.rgb")):
        m = re.search(r"-f(\d+)\.rgb$", p)
        if m and int(m.group(1)) <= end: files[int(m.group(1))] = p
    idx = sorted(files)
    if len(idx) < 3: return 0, 0, 0, 0, None, []
    H, W = 540, 960
    maps = [numpy.memmap(files[i], dtype=numpy.uint8, mode="r").reshape(H, W, 3) for i in idx]
    rmax, over, bare, worst, rows = 0, 0, 0, None, set()
    for y0 in range(0, H, 30):
        s = numpy.stack([m[y0:y0 + 30] for m in maps]).astype(numpy.int16)
        rev = numpy.minimum((numpy.maximum.accumulate(s, axis=0) - s).max(axis=0), (s - numpy.minimum.accumulate(s, axis=0)).max(axis=0))
        over += int((rev > bar).sum())
        bare += int((rev > 1).sum())
        rows.update(int(y0 + y) for y in numpy.nonzero((rev > 1).any(axis=(1, 2)))[0])
        if worst is None or int(rev.max()) > worst[0]:
            yy, xx, cc = numpy.unravel_index(numpy.argmax(rev), rev.shape)
            worst = (int(rev[yy, xx, cc]), int(xx), int(y0 + yy), int(cc))
        rmax = max(rmax, int(rev.max()))
    return rmax, over, bare, H * W * 3, worst, sorted(rows)
class Rounds:   # (f2)'s judgement, read by name: rounds [(round, frames, summed change, rate)], sigma, rises
    def __init__(self, rounds, sigma, rises):
        self.rounds, self.sigma, self.rises = rounds, sigma, rises
def rounds_of(w, end):
    # (f2) THE ROUNDS CONTRACT (the room's header below): the frames 1..end grouped by the engine's round (cards_round);
    # each round's mean in the rise law's stabilised space (sqrt of the per-frame change: a count's noise level-free), its
    # ONE robust sigma over the judged frames, and a RISE when round r + 1's mean passes round r's by K sigma
    # sqrt(1 / n_r + 1 / n_r+1), floored at one print quantum (rise_law.quantum_step) - the rise law's mean test, a round
    # for a window
    fr = [r for r in w if 1 <= int(r["frame"]) <= end]
    m = [float(r["all_mean"]) for r in w]
    q = max(1e-4, 1.0 / max(1, int(w[1]["all_px"])))
    v, qfloor = rise_law.stabilised(m[:end + 1], q)
    sigma = rise_law.robust_sigma(v, [max(x, 0.0) for x in m[:end + 1]], 1, end + 1, q, qfloor)
    groups = {}
    for r in fr: groups.setdefault(int(r["cards_round"] or 0), []).append(int(r["frame"]))
    keys = sorted(groups)
    rounds = [(k, len(groups[k]), sum(m[f] for f in groups[k]), sum(m[f] for f in groups[k]) / len(groups[k])) for k in keys]
    means = [sum(v[f] for f in groups[k]) / len(groups[k]) for k in keys]
    rises = []
    for i in range(len(keys) - 1):
        bound = max(rise_law.K * sigma * math.sqrt(1.0 / len(groups[keys[i]]) + 1.0 / len(groups[keys[i + 1]])),
                    rise_law.quantum_step(means[i], q))
        if means[i + 1] - means[i] > bound:
            rises.append((keys[i + 1], round(means[i], 5), round(means[i + 1], 5), round(bound, 5)))
    return Rounds(rounds, sigma, rises)
def rises_of(wins):   # J5: a rise beyond 0.01 code (the court's (a) only - the lead's ruling for that law)
    return [(i, round(wins[i], 3), round(wins[i + 1], 3)) for i in range(len(wins) - 1) if wins[i + 1] > wins[i] + 0.01]
fails = list(rise_law.selfcheck())   # the law's instrument first: the read's synthetic bursts are rises, a flat tail none
if part == "room":   # gi.hold_after_stop (URGENT #147: the room's two sessions)
    # ROOM, the sub-cell walk: every post-stop GI row owed by the motion, within its bound (the lead's ruling, 5-5)
    w = window("room-sub")
    h = held_from(w)
    over = [(int(r["frame"]), int(r["plaster_max"])) for r in w[1:] if int(r["plaster_max"]) > 1]
    oj = owed_rows.judge(w)   # tests/support/owed_rows.py: the law, one implementation for both rows (read by name)
    owed, stray, last = oj.owed, oj.stray, oj.last
    # (2) IS THE GATHER's LAW, read on the GATHER's OWN hold - its last hold run's start, as (c) reads it (PHOTON-7 stage
    # 10's contract: the view holds when EVERY reader holds, so the view's hold - `held`, printed - is at or after it; the
    # reflection's own costs, its release's one re-rest per relit still pose (REDS-C8 ruling 1), are not the gather's)
    hg = last_held_from(w, "gather_held")
    C = converge_after(w, last)
    M = handover_after(w, last, hg)
    print("room sub-cell: post-stop rows owed by the motion %s; stray %s; the gather held from frame %s (the last owed row %d + C %d + 17 + the hand-over M %d = %d), the view from %s; plaster frames over a code: %s"
          % (owed or "none", stray or "none", hg, last, C, M, last + C + 17 + M, h, over[:6]))
    if stray: fails.append("(1) room sub-cell: every post-stop GI row owed by the motion within its bound: %s" % stray[:4])
    if hg is None or hg > last + C + 17 + M: fails.append("(2) room sub-cell: the gather held by the last owed row + C + 17 + M: %s > %d" % (hg, last + C + 17 + M))
    if over: fails.append("room sub-cell: the plaster <= 1 code a frame from frame 1: %s" % over[:6])
    # ROOM, the lamp step (f)
    w = window("room-lamp")
    conv = [int(r["frame"]) for r in w if "ifd.converge" in rows_of(r)]
    done = max(conv) + 1 if conv else 0
    lR, lW, lG, lbound, llast, lshort, lspend = field_law(w)
    h = held_from(w)
    after = [int(r["frame"]) for r in w if h is not None and int(r["frame"]) > h and int(r["all_max"]) > 0]
    # (the record prints a mean to 4 decimals: the quantum is the larger of that and one pixel-code over the pixels)
    lj = rise_law.judge([float(r["all_mean"]) for r in w], 1, h if h is not None else len(w),
                        max(1e-4, 1.0 / max(1, int(w[1]["all_px"]))))   # (a Judgement, read by name: URGENT #149)
    lwins, lsigma, lrises, ldips = lj.means, lj.sigma, lj.rises, lj.dips
    if ldips: print("%s: a one-frame DIP (the change fell and came back; not a rise - a skipped or partial update? the lead's leftover, URGENT #138): %s" % ("(f) room lamp step", " ".join(d.text() for d in ldips)))
    print("room lamp step: the field's change on frames %s, done %d frames after the step; THE LAW: the store at rest from frame %s, %s integrations owed then at a grant of %s, so the last write <= %s - the field's last write %d; frames spending under the grant while restarts were owed: %s; 10-frame windows (sqrt of the mean change; its noise %.5f, the second differences') %s; held from %s; frames changing after the hold: %d"
          % ("%d-%d" % (min(conv), max(conv)) if conv else "none", done, lR, lW, lG, lbound, llast, lshort[:6] or "none", lsigma,
             " ".join("%.4f" % x for x in lwins), h, len(after)))
    print("room lamp step: the grant spent per frame (frame:spent/grant): %s" % lspend)
    if not conv: fails.append("room lamp step: the field never integrated the change")
    elif lbound is None or llast > lbound: fails.append("(f) room lamp step: the field's last write within the law: %d > %s" % (llast, lbound))
    if lshort: fails.append("(f) room lamp step: every frame while restarts are owed spends its grant: %s" % lshort[:6])
    # (f) RE-STATED (RELIGHT-B; the relight budget's design, addendum 1 - the lead's ruling (B); DECISION ruled): "the
    # per-frame change never rises" was a property of rounds short enough that a frame held a whole round; under the
    # budget T a frame's change is the sum of the steps of the cards relit IN it, ordered by age, not by step, so it may
    # rise. What the model promises after ONE lamp's step (this session steps one lamp - no sun, no mover, a still
    # camera: one side of a fixed point), derived:
    #   (f1) NO REVERSAL - light transport is a monotone operator, so iterating from one side of its fixed point every
    #        texel moves ONE way: each pixel's sequence from the step to the hold retreats from its running extreme (the
    #        smaller of its two directions' largest retreat, reversal() above) by at most 3 CODES = ONE CODE (the law)
    #        + 2 CODES, the 8-bit QUANTISER's peak-to-peak dither: the cards move one way, but the picture is the screen
    #        gather's sampled average over them, quantised to 8 bits, and a value converging between two codes jitters
    #        +-1 code about its mean - the two adjacent codes on each side of it - so it can step back by at most 2
    #        codes peak to peak with no reversal of the light (the lead's ruling, exact, not estimated). The rise law's
    #        robust_sigma is NOT used here: the median |second difference| of a quantised flat series is 0 (a pixel
    #        sits on one code most frames), which would leave no noise term at all. PRINTED unjudged: the count over
    #        one bare code, the worst, the rows (RELIGHT-B's trial: 69 of 1,555,200 over one code, at most 3, on 28
    #        pixels in three clusters - rows 403-409 at x 666-669 and x 0-5, rows 535-539 at x 869-877: the tuning list);
    #   (f2) THE ROUNDS CONTRACT - the bounce's rounds halve by the albedo: the picture's change over the engine's round
    #        r + 1 (cards_round, CardCacheStatus::workRound) is no more than over round r. Judged on the round's RATE (its
    #        summed change over its frames: rounds differ in length by the pace, ceil(W / T) of the cards listed, and
    #        every frame carries the gather's one-code dither floor, so a longer round of floor alone sums more) by the
    #        rise law's own mean test (tests/support/rise_law.py: the stabilised series, its ONE robust sigma, K sigma
    #        sqrt(1 / n_r + 1 / n_r+1)), a round instead of a 10-frame window;
    #   (f3) HOLD - zero change from the view's hold on (settle_stage 4: every reader held).
    # The old rise law is PRINTED as a LAW line, not judged.
    REV_BAR = 3   # one code (the law) + 2 codes (the quantiser's peak-to-peak dither): (f1) above
    dump = os.path.join(wd, "data", "stillness", "dump-room-lamp")
    rev_max, rev_over, rev_bare, rev_n, rev_worst, rev_rows = reversal(dump, w, h if h is not None else len(w) - 1, REV_BAR)
    rr = rounds_of(w, h if h is not None else len(w) - 1)
    rsig = rr.sigma
    print("LAW room.f.rise_count %d frames" % len(lrises), flush=True)
    print("LAW room.f1.reversals_over_one_code %d px" % rev_bare, flush=True)
    print("LAW room.f1.reversal_max %d codes <= %d" % (rev_max, REV_BAR), flush=True)
    print("LAW room.f2.round_rises %d rounds <= 0" % len(rr.rises), flush=True)
    print("LAW room.f3.moved_after_hold %d frames <= 0" % len(after), flush=True)
    print("room lamp step: (f1) %d pixel-channels from the step to the hold: the largest reversal %d codes (bar %d), the worst (reversal, x, y, channel) %s; %d over one bare code, on rows %s"
          % (rev_n, rev_max, REV_BAR, rev_worst, rev_bare, rev_rows))
    print("room lamp step: (f2) the rounds (round: frames, summed change, rate; sigma %.5f in the stabilised space): %s"
          % (rsig, " ".join("%d:%d/%.4f/%.5f" % r for r in rr.rounds)))
    if rev_n <= 0: fails.append("(f1) room lamp step: no dumped frame to judge (the control)")
    if rev_over: fails.append("(f1) room lamp step: NO REVERSAL - %d pixel-channels move back more than %d codes (the worst (reversal, x, y, channel) %s)"
                              % (rev_over, REV_BAR, rev_worst))
    if len(rr.rounds) < 2: fails.append("(f2) room lamp step: fewer than two rounds to judge (the control): %s" % rr.rounds)
    if rr.rises: fails.append("(f2) room lamp step: THE ROUNDS CONTRACT - a round's rate rose past K sigma: %s" % rr.rises)
    if h is None: fails.append("(f) room lamp step: the picture never held")
    elif after: fails.append("(f3) room lamp step: HOLD - no change after the hold: %d frames from %d" % (len(after), after[0]))
    import shutil
    shutil.rmtree(dump, ignore_errors=True)   # the window's dumps (~1.5 MB a frame) once judged
if part == "court":   # gi.hold_after_stop.court (URGENT #147: the crossing's three sessions)
    # COURT, the crossing
    w = window("court-x")
    h = held_from(w)
    lastw = max([int(r["frame"]) for r in w[1:] if r["hold_key"] == "1"] or [0])
    lastrow = max([int(r["frame"]) for r in w if rows_of(r)] or [-1])
    lastf = max([int(r["frame"]) for r in w if any(n.startswith("ifd.") for n in rows_of(r))] or [-1])
    cR, cW, cG, cbound, clast, cshort, cspend = field_law(w)
    mv = sorted(float(r["frame_gpu_ms"]) for r in window("court-x", "walk-move") if float(r["frame_gpu_ms"]) >= 0)
    mmed = mv[len(mv) // 2] if mv else -1.0
    restg = [(int(r["frame"]), float(r["frame_gpu_ms"])) for r in w[1:] if float(r["frame_gpu_ms"]) >= 0]
    # THE WALK'S MARKS PER OUTER COMMIT (PHOTON-7 stage 5, 5-4's baseline for the cone-shell commit's premise): the probes the
    # accumulation marked over the move's trail and the window, against the outer cascades' commits (vct.scrollN /
    # vct.cascadeN, N >= 1) in the same frames
    both = window("court-x", "walk-move") + w
    commits = sum(sum(1 for n in rows_of(r) if n[:10] in ("vct.scroll", "vct.cascad") and n[-1:].isdigit() and n[-1:] != "0") for r in both)
    marked = int(both[-1]["ifd_marked"]) - int(both[0]["ifd_marked"]) if both else 0
    wins = windows_to(w, h)
    rises = rises_of(wins)
    after = [int(r["frame"]) for r in w if h is not None and int(r["frame"]) > h and int(r["all_max"]) > 0]
    print("court crossing: held from %s; the last frame the hold waited on %d (hold - that = %s; the last GI row %d); the field's last write %d; 10-frame windows %s; frames changing after the hold %d"
          % (h, lastw, None if h is None else h - lastw, lastrow, lastf, " ".join("%.3f" % x for x in wins), len(after)))
    # (a) RE-STATED (RELIGHT-B, the lead's ruling on the row's review; DECISION ruled): "the change non-increasing over
    # 10-frame windows within 0.01" was a CHOSEN tolerance on a property the paced cards no longer have - after a camera
    # STOP the late demand arrivals are the design (admitted, captured, their rounds), and under the relight budget T a
    # card's round lands whole in the frame its turn comes (the relight budget's design, addendum 1), so the change after
    # the stop need not fall monotonically. What the engine promises after a stop: (a1) NO POP - settling is never more
    # visible than the motion the user was just watching: no frame after the stop changes more (all_mean, the record's
    # per-frame change, the statistic the windows average) than the walk's largest moving frame did (the stop's law the
    # mirror row reads: "differs by no more than a moving frame does"); (a2) HOLD - zero change from the first frame the
    # stores read settled (settle_stage >= 1: the arbiter's stage, OgreScene::stepSettle). (b) below stays. The old rise
    # is PRINTED as a LAW line, not judged.
    walk_max = max([float(r["all_mean"]) for r in window("court-x", "walk-move")[1:]] or [-1.0])
    pops = [(int(r["frame"]), float(r["all_mean"])) for r in w[1:] if float(r["all_mean"]) > walk_max]
    s1 = next((int(r["frame"]) for r in w[1:] if int(r["settle_stage"] or 0) >= 1), None)
    moved = [(int(r["frame"]), int(r["all_max"])) for r in w if s1 is not None and int(r["frame"]) > s1 and int(r["all_max"]) > 0]
    print("LAW court.a1.stop_change_max %.4f codes <= %.4f" % (max([float(r["all_mean"]) for r in w[1:]] or [0.0]), walk_max), flush=True)
    print("LAW court.a2.moved_after_settled %d frames <= 0" % len(moved), flush=True)
    print("LAW court.a.window_rise %.4f codes" % max([b - a for _, a, b in rises] or [0.0]), flush=True)
    print("court crossing: the walk's largest per-frame change %.4f; the stores settled (settle_stage >= 1) from %s" % (walk_max, s1))
    if walk_max <= 0: fails.append("(a1) court: the walk moved no pixel (the bar's control)")
    if pops: fails.append("(a1) court: NO POP - a frame after the stop changed more than the walk's largest (%.4f): %s" % (walk_max, pops[:6]))
    if s1 is None: fails.append("(a2) court: the stores never read settled")
    elif moved: fails.append("(a2) court: HOLD - no change after the stores read settled (frame %d): %s" % (s1, moved[:6]))
    if h is None: fails.append("(b) court: the picture never held")
    elif after: fails.append("(b) court: no change after the hold: %d frames from %d" % (len(after), after[0]))
    # (c) THE GATHER's OWN HOLD against what it waited on; THE VIEW's (every reader's) at or after each reader's own
    hg = last_held_from(w, "gather_held")
    hr = held_from(w, "refl_held")
    print("court crossing: the gather held from %s, the reflection from %s, the view from %s" % (hg, hr, h))
    if hg is None: fails.append("(c) court: the gather never held")
    Cw = converge_after(w, lastw)
    Mw = handover_after(w, lastw, hg)
    if hg is not None and hg > lastw + Cw + 17 + Mw: fails.append("(c) court: the gather's hold <= the last frame it waited on + C + 17 + M: %d > %d (M %d)" % (hg, lastw + Cw + 17 + Mw, Mw))
    if hg is not None and hg <= lastw: fails.append("(c) court: the gather's hold after the last frame it waited on: %d <= %d" % (hg, lastw))
    if h is not None and ((hg is not None and h < hg) or (hr is not None and h < hr)):
        fails.append("(c) court: THE VIEW HOLDS WHEN EVERY READER HOLDS: the view's hold %d before a reader's (the gather %s, "
                     "the reflection %s)" % (h, hg, hr))
    print("court crossing: THE LAW: the store at rest from frame %s, %s integrations owed then at a grant of %s, so the field's last write <= %s - its last write %d; frames spending under the grant while restarts were owed: %s; the rest frames' GPU (information: stage 0's whole-frame law is the hitch guard) largest %.2f ms against the moving frames' median %.2f (twice it %.2f)"
          % (cR, cW, cG, cbound, clast, cshort[:6] or "none", max([g for _, g in restg] or [-1.0]), mmed, 2.0 * mmed))
    print("court crossing: the walk's marks (the cone-shell commit's baseline): %d probes marked by the moves over %d outer commits (%.0f a commit)"
          % (marked, commits, marked / max(1, commits)))
    print("court crossing: the grant spent per frame (frame:spent/grant): %s" % cspend)
    if cbound is None or clast > cbound: fails.append("(c) court: the field's last write within the law: %d > %s" % (clast, cbound))
    if cshort: fails.append("(c) court: every frame while restarts are owed spends its grant: %s" % cshort[:6])
    # (g) NO READER WEIGHT BELOW 1 (5-5): the field's read region holds no empty probe over the move's trail and after it
    unheld = [(r["window"], int(r["frame"]), int(r["ifd_read_unheld"])) for r in window("court-x", "walk-move") + w
              if int(r["ifd_read_unheld"]) > 0]
    steps = int(w[-1]["ifd_follows"]) - int(window("court-x", "walk-move")[0]["ifd_follows"])
    print("court crossing: (g) the field's window moved %d times over the trail and after; read-region frames with an empty probe: %s"
          % (steps, unheld[:6] or "none"))
    if steps <= 0: fails.append("(g) court: the field's window steps with the walk")
    if unheld: fails.append("(g) court: no reader weight below 1 (no empty probe in the read region): %s" % unheld[:6])
    log = open(os.path.join(wd, "court-x.log")).read()
    m = re.search(r"ifd\.follow=([\d.]+)\((\d+)\)", log)
    if m:
        extra = float(m.group(1))
        print("court crossing: the step frames' ifd.follow %.3f ms GPU (%s frames; bar <= 3)" % (extra, m.group(2)))
        if extra > 3.0: fails.append("(d) court: a follow frame's extra GPU <= 3 ms: %.2f" % extra)
    else:
        fails.append("(d) court: no follow frame measured (no GPU timing)")
    inl = {r["frame"]: int(r["step_px"]) for r in window("court-inline", "walk-move")}
    fill = [(r["frame"], int(r["step_px"]), inl.get(r["frame"], -1)) for r in window("court-x", "walk-move")
            if int(r["step_px"]) >= 0 and "ifd.follow" in rows_of(r)]
    over = [f for f in fill if f[2] < 0 or f[1] > f[2] + max(50, f[2] // 50)]
    print("court crossing: steps beyond the neighbourhood's motion (step_px) on the %d fill frames: %d more than the inline arm's at most (max %s vs %s)"
          % (len(fill), max([f[1] - f[2] for f in fill] or [0]), max([f[1] for f in fill] or [None]), max([f[2] for f in fill] or [None])))
    if not fill: fails.append("(d) court: the move's trail carries no fill frame")
    elif over: fails.append("(d) court: a fill frame steps more pixels than the same frame with the planes inline: %s" % over[:4])
    sett = [r for r in w[1:] if r["held"] != "1" and float(r["frame_gpu_ms"]) >= 0]
    withf = [float(r["frame_gpu_ms"]) for r in sett if any(n.startswith("ifd.") for n in rows_of(r))]
    without = [float(r["frame_gpu_ms"]) for r in sett if not any(n.startswith("ifd.") for n in rows_of(r))]
    if withf and without:
        print("court crossing: a settling frame's busy GPU with the field's rest budget %.2f ms (%d), without %.2f (%d): it adds %.2f ms"
              % (sum(withf) / len(withf), len(withf), sum(without) / len(without), len(without), sum(withf) / len(withf) - sum(without) / len(without)))
    # COURT, THE FOLIAGE CLASS (K5)
    def restarts(name):
        tr = [r for r in window(name, "walk-move") if int(r["class_px"]) >= 0]
        px = sum(int(r["class_px"]) for r in tr)
        return len(tr), (sum(int(r["class_restart"]) for r in tr) / px if px else -1.0)
    def canopy_after(w):
        return max(int(r["foliage_max"]) for r in w[1:]), round(sum(float(r["foliage_mean"]) for r in w[1:]) / max(1, len(w) - 1), 4)
    stop_px = int(w[0]["class_px"])
    n_on, share_on = restarts("court-x")
    woff = window("court-off")
    n_off, share_off = restarts("court-off")
    print("court foliage class: %d foliage pixels in the gather's history at the stop (bar >= 1000); the canopy restarting during the move's last 60 frames: class %.4f (%d frames read), no class %.4f (%d); after the stop, max/mean codes: class %s, no class %s; held from %s / %s"
          % (stop_px, share_on, n_on, share_off, n_off, canopy_after(w), canopy_after(woff), held_from(w), held_from(woff)))
    if stop_px < 1000: fails.append("K5 court: the gather's foliage class on the canopy (>= 1000 pixels at the stop): %d" % stop_px)
    rule_on = sum(int(r["foliage_rule"]) for r in window("court-x", "walk-move") + window("court-x"))
    rule_off = sum(int(r["foliage_rule"]) for r in window("court-off", "walk-move") + window("court-off"))
    print("court foliage rule: the histories only the 3 %% bound accepted, over the move's trail and the window: class %d, class off %d (bars > 0 / 0)" % (rule_on, rule_off))
    if rule_on <= 0: fails.append("L8 court: the foliage rule accepts some history with the class: %d" % rule_on)
    if rule_off != 0: fails.append("L8 court: the foliage rule accepts none under gather.classOff: %d" % rule_off)
for f in fails: print("FAIL:", f)
print("%s: %s" % (row, "FAIL" if fails else "PASS"))
sys.exit(1 if fails else 0)
PY
