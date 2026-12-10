#!/bin/bash
# rtreflect.stop_no_step (the settle rebuild, sub-step A: SPECS/team/architect/DECISION-settle-rebuild.md sections 1 and
# 3) — THE FRAME THE CAMERA STOPS SHOWS NO STEP BEYOND THE ESTIMATOR's OWN PUBLISHED ERROR.
# THE MECHANISM (jah_reflect_rest.glsl jahRestRead / jahRestFold, rq_reflect_temporal.comp): the rest's accumulator is
# SEEDED from the moving history (mean H, moment var_H + L_H^2, count N_mov) and divided by the window
# W(v) = max( N_mov, 1 + v/2 ): at v = 0 it IS the moving estimator (blend 1 / N_mov), so moving, the stop and the rest are
# one recurrence and the shown answer (the accumulator) cannot step when the rest begins.
# THE LAW (a law of the maths, never a cross-run equality): the eye still, the converged picture does not move, so a
# shown pixel's change from frame k - 1 to frame k is the estimate's own movement - one more sample folded into a mean
# whose standard error is SE: per reflection-answered pixel (the door's glossy and mirror classes) at every frame k from
# 1 after the stop to 40 frames after the rest's first frame
#     |frame(k) - frame(k - 1)| <= 3 SE + 1
# SE the moving mean's standard error in display codes at the stop (the door's .rse of the trail's last frame:
# RayQueryStatus::reflectHistorySe - the rest's own SE is no larger, its window W >= N_mov), the +1 the two 8-bit
# pictures' rounding (|round(a) - round(b)| <= |a - b| + 1), the largest channel. A fold of one more sample moves a mean
# of n samples by (x - mean) / n, whose deviation is sigma / n <= SE; 3 SE is the 3-sigma bound. THE BAR: the breaking
# share <= 1 % of the reflection-answered pixels at each k (at 3 sigma an honest estimate breaks ~0.3 % by chance).
# CONTROLS (CODING_RULES § 6): the rest began inside the window (the door's refl_rest_frames reaches 1, so the judged
# frames cross the stop AND the rest's first frame), the reflection's pixels are counted, and the picture moves in the
# judged frames (the largest step > 0 codes: a frozen picture would pass a zero bar by default).
# PRINTED, NOT JUDGED: THE HIT LIST at a rest frame (the lab's `status` after the window: the records the last read-back
# frame appended against the list's capacity, the records dropped, the overflowed frames and the draw of the last one) -
# the rest's record runs (mirror texels included since sub-step A) must fit the list (PHOTON_AUDIT_PLAN step 4's list).
# RED ONCE (spikes/settle-a/red-once/rtreflect.stop_no_step.txt): the seed removed (jahRestRead's v = 0 branch returning
# an empty accumulator - the rest restarts from its first sample).
# jahlab on photon-glass (the glossy panes, the mirror), the walk of rtreflect.still_after_stop inside one lattice cell,
# 960x540, the AA's input judged (`row aaDesktop 0`: SMAA's edge amplification is U.6's).
# usage: stop_no_step.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
POSE=1.5,1.8,3.4,1.5,0.5,-3
WIN=60   # the window's frames from the stop: the rest's first frame + 40 must fit (the control says so; measured: the
         # rest's first frame at window frame 3, settle-a's first run)
LIST=$(seq -s, 0 "$WIN")
printf 'row aaDesktop 0\nroutes gather reflection store\nstillness teleport:0.3,1.8,3.4,0.3,0.5,-3/hold:200/walk:%s:30 %d trail=1 dump=stop dumpwin=%s out=stop\nstatus\nquit\n' \
    "$POSE" "$WIN" "$LIST" > "$WD/run.lab"
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env photon-glass --script "$WD/run.lab" > "$WD/run.log" 2>&1
RC=$?
grep -E '^LAB (ROUTES|END|FAILED|REFUSED)' "$WD/run.log"
[ $RC -eq 0 ] || { echo "FAIL: jahlab exited $RC"; tail -5 "$WD/run.log"; }
python3 -I - "$WD" "$WIN" "$RC" <<'PY'
import csv, os, re, sys
import numpy as np
wd, win, rc = sys.argv[1], int(sys.argv[2]), sys.argv[3]
fails = ["jahlab exited %s" % rc] if rc != "0" else []
AFTER = 40   # the frames judged after the rest's first frame (the design's 1..40)
W, H = 960, 540
dd = os.path.join(wd, "data", "stillness", "dump-stop")
rows = None
try:
    rows = [r for r in csv.DictReader(open(os.path.join(wd, "data", "stillness", "stop.tsv")), delimiter="\t")
            if r["window"] == "walk"]
except OSError as e:
    fails.append("the stillness door wrote no table (%s)" % e)
r0 = None
if rows is not None:
    r0 = next((k for k in range(1, len(rows)) if rows[k]["refl_rest_frames"] not in ("-", "") and
               int(float(rows[k]["refl_rest_frames"])) >= 1), None)
    print("the rest's first frame: window frame %s (the stop is 0); rest frames at 1..%d: %s" % (
        r0, min(len(rows) - 1, 8), [rows[k]["refl_rest_frames"] for k in range(1, min(len(rows), 9))]), flush=True)
    if r0 is None or r0 + AFTER > win:
        fails.append("(control) the rest's first frame %s + %d is not inside the window's %d frames" % (r0, AFTER, win))
        r0 = None
if r0 is not None:
    base = os.path.join(dd, "stop-t000")
    try:
        rw, rh = [int(x) for x in open(base + ".rsize").read().split()[:2]]
        se = np.fromfile(base + ".rse", dtype=np.float32).reshape(rh, rw)
        if (rw, rh) != (W, H):
            se = se[(np.arange(H) * rh // H)][:, (np.arange(W) * rw // W)]
        bound = 3.0 * se.astype(np.float64) + 1.0
        pic = lambda k: np.fromfile(os.path.join(dd, "stop-w0-f%03d.rgb" % k), dtype=np.uint8).reshape(H, W, 3).astype(np.int32)
        cls = np.fromfile(os.path.join(dd, "stop-w0-f%03d.cls" % (r0 + AFTER)), dtype=np.uint8).reshape(H, W)
        refl = (cls == 3) | (cls == 4)   # the door's glossy and mirror classes (labclasses.cpp: the reflection answers both)
        n = int(refl.sum())
        print("the reflection-answered pixels: %d (glossy %d, mirror %d); SE at the stop over them: median %.2f, p99 %.2f codes"
              % (n, int((cls == 3).sum()), int((cls == 4).sum()),
                 float(np.median(se[refl])) if n else -1.0, float(np.percentile(se[refl], 99)) if n else -1.0), flush=True)
        if n == 0:
            fails.append("(control) no reflection-answered pixel in the view")
        else:
            prev = pic(0)
            worst, moved, shares = (0.0, 0), 0, []
            for k in range(1, r0 + AFTER + 1):
                cur = pic(k)
                step = np.abs(cur - prev).max(axis=2)
                brk = (step > bound) & refl
                share = 100.0 * float(brk.sum()) / n
                shares.append(share)
                moved = max(moved, int(step[refl].max()))
                if share > worst[0]: worst = (share, k)
                prev = cur
            print("the breaking share by frame (%%), 1..%d: %s" % (r0 + AFTER, " ".join("%.2f" % s for s in shares)), flush=True)
            print("LAW stop_no_step.worst_share %.3f (%%) at frame %d <= 1.000; the largest step %d codes" % (worst[0], worst[1], moved), flush=True)
            if moved == 0:
                fails.append("(control) the picture never moved in the judged frames: a zero bar proves nothing")
            bad = [(k + 1, s) for k, s in enumerate(shares) if s > 1.0]
            if bad:
                fails.append("a step beyond the estimator's own error at the stop: breaking share over 1 %% at frames %s"
                             % " ".join("%d:%.2f" % b for b in bad[:10]))
    except (OSError, ValueError) as e:
        fails.append("the dump could not be read (%s)" % e)
log = open(os.path.join(wd, "run.log")).read()
hits = re.findall(r'"hits":\{"records":(\d+),"dropped":(\d+),"overflowFrames":(\d+),"lastOverflowFrame":(\d+),"capacity":(\d+)\}', log)
if hits:
    rec, drop, ofr, last, cap = hits[-1]
    print("the hit list at a rest frame (printed): records %s of capacity %s, dropped %s; overflowed frames %s, the last at draw %s"
          % (rec, cap, drop, ofr, last), flush=True)
else:
    print("the hit list: no status words in the log (printed only)", flush=True)
for f in fails:
    print("FAIL:", f, flush=True)
print("rtreflect.stop_no_step: %s" % ("FAILED (%d)" % len(fails) if fails else "PASSED"), flush=True)
sys.exit(1 if fails else 0)
PY
