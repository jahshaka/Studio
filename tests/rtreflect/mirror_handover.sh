#!/bin/bash
# rtreflect.still_after_stop.mirror_handover (MIRROR-HANDOVER, plan 1.13's red "a mirror's image pops on the first frame
# after the camera stops") - THE MIRROR DOES NOT POP AT THE STOP. jahlab on photon-glass, the walk of
# rtreflect.still_after_stop.hold (still_after_stop.sh: the same placements, the same 1.2 m walk inside one c0 lattice
# cell), its window cut to the frames this law reads: the two frames before the rest begins and the rest's first three.
# THE FAULT IT GUARDS (rq_reflect_temporal.comp, the rest's fold): a mirror texel - its draw the centre ray, the PRIMARY's
# chance p >= 1 - skipped the eased hand-over and showed its rest mean from the first rest sample, though its moving
# history holds the composed lobe's frames (FLAT-MIRROR-1 stage 4): measured at the base, the mirror's pixels changed by
# up to 68 codes on ~17,000 px at rest frame 1, 51 at rest frame 2, 16 at rest frame 3 - the moving frames before 2 / 3.
# THE LAW (physics: the eye and the world still, the converged picture C does not move; what changes is the estimate):
# the shown pixel is S_t = C + e_t. Through a stop the estimator only ADDS samples - the moving mean's F frames, then the
# rest's v samples on top of them (the hand-over composes the two, jah_reflect_rest.glsl) - so the estimate a texel shows
# holds n = F + v >= F samples and its standard error is never above the moving mean's at the stop:
#   SE( S_t ) <= s_m = sigma / sqrt( F )
# s_m the ENGINE's own, per trace texel, in display codes (the temporal pass's moving SE, sqrt( var / F ) carried to the
# display by its slope: the dump's `.rse` at the walk's last frame, the arm reflect.historyReadback - the lag law's
# SE_walk, still_after_stop.sh (a2)). The change of a pixel between two frames, S_t - S_{t-1} = e_t - e_{t-1}, then has
# a standard deviation <= sqrt( SE_{t-1}^2 + SE_t^2 ) <= sqrt( 2 ) s_m (two independent errors: the worst case; nested
# means correlate and change less). Over the mirror's N pixels at once (family-wise, the max of N standard normals,
# still_after_stop.sh (d) LAW 1's form): the largest is within sqrt( 2 ln N ) of them; one code more for two 8-bit
# roundings. THE BAR, per mirror pixel:
#   bar( px ) = sqrt( 2 ln N ) x sqrt( 2 ) x s_m( px ) + 1 codes
# and THE ROW: at rest frames 1, 2 and 3 every mirror pixel's change from the frame before is at most the larger of the
# two moving frames' mirror max (the door's mirror_max: what the moving picture itself did, still eye) and its bar. A
# texel that shows ONE rest sample at the stop (the fault) changes by sigma sqrt( 1 + 1 / F ) in SD, where the bar
# is 4.5 x 1.41 x sigma / sqrt( F ) = 1.84 sigma at N ~25,000 and F = 12: ~8 % of the mirror's pixels pass it, and
# any one is a red. THE CONTROL (CODING_RULES § 6): the same measure with the hand-over skipped again (the scratch
# arm, spikes/mirror-handover/red-once/) reads above the bar.
# usage: mirror_handover.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
POSE=1.5,1.8,3.4,1.5,0.5,-3
# THE WINDOW: the rest begins at window frame 3 here (the view's still count, OgreRayQuery.cpp); its first three frames
# and the two before them are frames 1-5 - WIN 8 leaves the rest three frames to start later, judged (never assumed) below.
WIN=8
cat > "$WD/run.lab" <<S
routes gather reflection store
stillness teleport:0.3,1.8,3.4,0.3,0.5,-3/hold:200/walk:$POSE:30 $WIN trail=1 dump=still dumpwin=0,1,2,3,4,5,6,7,8 out=still
quit
S
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env photon-glass --script "$WD/run.lab" \
    > "$WD/run.log" 2>&1
rc=$?
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/run.log" | head; tail -5 "$WD/run.log"; exit 1; }
python3 -I - "$WD" "$WIN" <<'PY'
import csv, math, os, sys
import numpy as np
wd, win = sys.argv[1], int(sys.argv[2])
fails = []
W, H = 960, 540
MIRROR = 4   # the lab's classes (src/lab/labclasses.cpp): plaster 1, rough 2, glossy 3, mirror 4
p = os.path.join(wd, "data", "stillness", "still.tsv")
rows = [r for r in csv.DictReader(open(p), delimiter="\t") if r["window"] == "walk"] if os.path.exists(p) else []
if len(rows) != win + 1:
    fails.append("the walk window's %d frames: %s" % (win + 1, len(rows) if rows else "no TSV"))
r1 = next((i for i in range(1, len(rows)) if rows[i]["refl_rest_frames"] == "1"), -1)
if rows and not (r1 >= 3 and r1 + 2 <= win):
    fails.append("the rest's frame 1 at window frame %d: the law needs two moving frames before it and three rest frames "
                 "inside the window (1 .. %d)" % (r1, win))
elif rows:
    moving = [int(rows[i]["mirror_max"]) for i in (r1 - 2, r1 - 1)]
    if any(rows[i]["refl_rest_frames"] != "0" for i in (r1 - 2, r1 - 1)):
        fails.append("the two frames before the rest are not moving frames (refl_rest_frames)")
    movingMax = max(moving)
    dd = os.path.join(wd, "data", "stillness", "dump-still")
    try:
        rw, rh = (int(x) for x in open(os.path.join(dd, "still-t000.rsize")).read().split())
        se = np.fromfile(os.path.join(dd, "still-t000.rse"), dtype=np.float32).reshape(rh, rw).astype(np.float64)
        se = se[(np.arange(H) * rh // H)][:, (np.arange(W) * rw // W)]
        se = np.where(np.isfinite(se) & (se > 0.0), se, 0.0)
        pic = lambda f: np.fromfile(os.path.join(dd, "still-w0-f%03d.rgb" % f), dtype=np.uint8).reshape(H, W, 3).astype(np.int32)
        cls = lambda f: np.fromfile(os.path.join(dd, "still-w0-f%03d.cls" % f), dtype=np.uint8).reshape(H, W)
        mirror = (cls(r1 - 1) == MIRROR) & (cls(r1 + 2) == MIRROR)
        n = int(mirror.sum())
        if n < 10000:
            fails.append("the mirror's pixels: %d (the fixture moved)" % n)
        else:
            z = math.sqrt(2.0 * math.log(n))
            bar = z * math.sqrt(2.0) * se + 1.0
            allowed = np.maximum(float(movingMax), bar)
            print("the moving frames (window %d, %d): mirror max %d / %d codes (the door's); the mirror's N %d px, "
                  "sqrt(2 ln N) %.3f; s_m over the mirror median %.3f p90 %.3f max %.3f codes; the bar's median %.2f"
                  % (r1 - 2, r1 - 1, moving[0], moving[1], n, z, np.median(se[mirror]), np.percentile(se[mirror], 90),
                     se[mirror].max(), np.median(bar[mirror])))
            for k in range(3):
                f = r1 + k
                change = np.abs(pic(f) - pic(f - 1)).max(axis=2)
                over = mirror & (change > allowed)
                worst = np.unravel_index(np.argmax(np.where(mirror, change - allowed, -1e9)), change.shape)
                print("LAW rest_frame_%d.mirror_max %d (the door's %s; px >= 1 code %s) - px over their bar %d; the "
                      "tightest: (%d,%d) change %d against %.2f"
                      % (k + 1, int(change[mirror].max()), rows[f]["mirror_max"], rows[f]["mirror_changed"],
                         int(over.sum()), worst[1], worst[0], int(change[worst]), allowed[worst]))
                if over.any():
                    fails.append("rest frame %d (window %d): %d mirror px changed past the larger of the moving max %d "
                                 "and their bar, the largest change %d codes"
                                 % (k + 1, f, int(over.sum()), movingMax, int(change[mirror].max())))
    except (OSError, ValueError) as ex:
        fails.append("the dump: %s" % ex)
for f in fails: print("FAIL:", f)
print("rtreflect.still_after_stop.mirror_handover: %s" % ("FAIL" if fails else "PASS"))
sys.exit(1 if fails else 0)
PY
rc=$?
rm -rf "$WD/data/stillness/dump-still"   # (the dumped pictures, once their numbers are printed)
exit $rc
