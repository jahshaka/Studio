#!/bin/bash
# rtreflect.still_after_stop (PHOTON-2 stage 1, its fix round and its round 2: SPECS/PHOTON_2_SPEC.md rev 6's bars, R1;
# split in round 4: (e) is rtreflect.lamp_step_held's, lamp_step_held.sh) — THE GLASS IS STILL AFTER A STOP. jahlab on photon-glass (the glossy pane pair at roughness 0.1 / 0.3, the pillars, the
# mirror, the declared mover - parked), a 1.2 m walk INSIDE one c0 lattice cell - EVERY GI ROW AFTER THE STOP OWED BY
# THE MOTION, within its bound (the room's law, gi.hold_after_stop's, PHOTON-7 stage 5, 5-5: the demand's read-back
# lags, so a card arrival and a field plane's refinement come after the stop; tests/support/owed_rows.py judges both
# rows), so the reflection's law is judged on a still world - the stop, then the path's teleport back to the stop at EQUAL GI placements (the door's
# placement pin). One 500-frame window, PHOTON-7-9A's observation span for the engine's own bound - THE WINDOW below (the rest re-founded, PHOTON-7 stage 6 commit 8: four rest rays a texel a frame,
# no frame cap - PREFLIGHT_R section 3's estimate, (2N + the measured samples) / 4 + 8, about 100 frames).
# THE LAW (physics: under still lights and geometry a reflection is a function of the world and the eye): once the eye
# stops, each texel hands its moving history over to its own rest mean (eased out over 2N = 38 samples,
# jah_reflect_rest.glsl), converges PER TEXEL until its rest mean's standard error has stayed under a code for 8
# frames, then STOPS tracing; the view HOLDS - bit-still - when no texel is left (no frame count holds it):
#   (a) NO RISE over the settle: from 16 frames past the rest's own start (its hand-over's transient: 2N / 4 frames; here
#       the stop's first frame, so frame 17) to the hold, the
#       glossy per-frame mean change decays and never rises - THE RISE LAW, tests/support/rise_law.py (photon-7 stage
#       0's read R2: one robust noise figure for the whole series, every window judged against it, its mean and each of
#       its frames - a burst of any length is a rise - and each frame against the frame before, phase-free, a one-frame
#       dip printed and judged past: URGENT #138). (Its "<= 0.05 codes from frame 17" is DELETED, the lead's ruling:
#       a moving estimate holds <= 12 samples, so the rest's refinement must move the mean by up to its SE, ~sigma /
#       sqrt 12 - no honest estimator reaches 0.05 at frame 17; it read 0.30 on the base.)
#   (a2) THE LAG LAW AT A STOP (PHOTON-7 10-3 R12, the lead's ruling: the rise law says the change shrinks, this one
#       that the picture is the world's within its noise): the eye still, the converged picture does not move, so per
#       glossy pixel at frames 17 / 24 / 32 / 48 / 64 / 96 after the stop |frame(k) - hold| <= 3 sqrt( SE^2 + 1 ) + 1
#       (SE the moving mean's standard error at the stop - the trail's last frame's .rse; the rest mean's at k is no
#       larger - the hold's own error under a code, the +1 two 8-bit pictures' rounding), the breaking share <= 1 %
#       (the dump's window frames, dumpwin=; measured 2026-10-27: 0.001-0.08 %, |frame - hold| p99 1-3 codes);
#   (b') the HOLD - no texel left converging (the door's refl_held: the rest's active count 0, never the picture's
#       stationarity) - reached inside the window, from it on the glossy panes and the mirror change 0 codes, and at the
#       hold NO CAPPED TEXEL (the door's refl_rest_capped 0: every texel stopped by its own standard error within its
#       share of the one-code display budget, sqrt( n_eff ) codes at its pixel - so the displayed SE is under one code
#       where the neighbours' n_eff match, the stop's own guarantee; a capped one stopped at its count's ceiling);
#       and THE STOP LAW IN SAMPLES (the final read's M1, the lead's ruling A; the architect's DECISION-release ADDENDUM 2):
#       a texel still converging needs v_need = v ( e / share )^2 samples to come within its share (its SE e over v
#       samples: sigma^2 = e^2 v, and sigma^2 / v_need = share^2), taken at rest frame 2N and at every checkpoint the view
#       decides at (jah_reflect_check.glsl), the pass's largest kept (restNeedMax; zeroed with restStopVMax at a release);
#       at the checkpoint before its window opens a texel is out of its share, so its need there is over that v; the
#       window opens one checkpoint (64 samples) on and it stops at the first checkpoint kReflectStopSamples = 300 past
#       that (320 at the checkpoints) - so THE LAW: the largest v at a stop in the pass (restStopVMax) <= ceil64(
#       restNeedMax ) + 384. It is a WEAK FORM: it compares two population maxima (the largest stop v against the LARGEST
#       need), so it reds only a texel that stops past the WORST texel's need + 384, never a light texel that ran long - a
#       per-texel form needs each texel's own need, which the engine does not publish. The FRAMES the hold takes are not a
#       stop law (the converging texels share the tail's ray budget, held to its ramp, and a batch ends at a record): see
#       WIN below;
#   (c) THE MIRROR CONVERGES (PHOTON-7-9A stage 2, the lead's ruling C2; the old "<= 1 code mean change" bar, a picked
#       number, deleted): the mirror is a fixed estimator (the centre ray, M = 1) - at rest it takes its mean from its
#       first rest sample and folds k a frame, so a frame's change of a texel's mean has variance sigma^2 k / (v_{t-1} v_t)
#       (jah_reflect_rest.glsl): its mean change falls as 1/v from the stop and never rises - judged by THE RISE LAW on the
#       mirror pixels' series, as (a) on the glossy (tests/support/rise_law.py), from the rest's own settle to the hold;
#       the held end state is the stop's own guarantee (every displayed SE under one code).
#   (d) walk vs teleport at EQUAL placements, BOTH HELD (the final read's HEAD 4, the lead's ruling: ONE law, the one
#       rtreflect.lamp_step_held derives - lamp_step_held.sh's header has the derivation in full): the door compares the
#       two windows' last pictures (window frame WINP); each window's hold (the view held: every reader, the reflection
#       included - StillnessWindow::holdFrame) must come BEFORE it, so two HELD pictures are judged. THE TERMS: (i) THE
#       STORE (HISTORY-1 stage 4, the owner's word on ruling 1: the band law stands, no canonical rest): the voxel store's
#       held state at rest is within B store codes of its inputs' fixed point (FeedbackRestLaw.h, a code 1 % of the
#       value), so the two paths' stores differ by at most 2B per half; the pixel's radiance moves by at most that
#       relative share, 2 B x 0.01, and through the display curve by at most zg = 2 B x 0.01 x g codes, g = 58.6 the
#       film-and-sRGB curve's largest log slope (spikes/photon-7-9a/r5/slope.txt) - B the largest band the engine
#       PUBLISHES over its cascades (the lab's status "band", read after the windows: tests/support/store_band.py says
#       the derivation once; ~8.3 codes at B 7.07); (ii) THE STOP: the two holds' per-texel counts may differ (the stop and the
#       tail's rate are decided by the samples), and two means of one sequence at counts v1 < v2 differ with SD <= SE
#       sqrt(1 - v1 / v2) <= the stop's SE, under one display code: s = 1 code, a STANDARD ERROR; (iii) one 8-bit
#       rounding, + 1. LAW 1 (every glossy pixel, family-wise over the N compared): the max <= floor(zg + sqrt(2 ln N)
#       s) + 1. LAW 2 (the tail): the glossy pixels over floor(zg + 3 s) + 1 codes <= 0.27 % of N (the two-sided
#       3-sigma tail). The measured path difference is PRINTED beside LAW 1's bound. The (663,415) pixel (18-20 codes) is the reflection's SCREEN
#       half, not the store (spikes/history-1/ATTRIBUTION.md: byte-identical with the store re-solved equal on both
#       paths): OPEN_REDS' screen-share finding, homed at 1.9.
#       (The MIRROR's half is stage 5's, R2: printed, not judged.)
#   (e) the held small lamp step is rtreflect.lamp_step_held's (lamp_step_held.sh).
#   (g) THE REST's COST (re-derived, HARNESS-3 (c)): a rest frame never outweighs a tile frame - read as THE TRACE's
#       WORK through its GPU time, so judged where that time is the work's: in every 10-frame window of the compact
#       path's tail (rise_law's windows) the MEDIAN trace ms <= the MEDIAN over the tile frames (each a full k-4 frame
#       over every batching texel). Why a median: a frame's GPU time is its work over the throughput it had, and the
#       throughput drops on the frames where another GI pass runs beside the trace (the cards' relight, the field's
#       refinement) - an event of SOME frames, never the trace's own; a window's median holds while fewer than half its
#       frames carry one, and the tiles' median is the typical full frame on the same footing. THE FRAGILE FORM IT
#       REPLACED (one frame's GPU ms against the tiles' max) read red 4.63, red 4.85 and green 2.30 ms in three runs of
#       one tree on 2026-10-29 (the trace's own median 0.49 -> 1.32 ms over the rest against the tiles' 3.31 - 4.05): the
#       over-bar frames sat where another GI pass ran beside the trace. That max is still printed, never judged.
#   (f) the held picture against a 4,096-sample reference is a MEASUREMENT (the arm reflect.restReference: 4,300
#       frames, over a row's minute), never this row's: spikes/photon-2/round2/r1.
# Every judgement is a FAIL line, never a traceback (a window that never holds included).
# THE BASE (main 8423ec631, 2026-10-22, 1080p, spikes/photon-2/stage0): glossy mean 0.22 at frame 17 and 0.16 for ever
# (69k pixels every frame); the mirror 1.24 codes every frame; never 0; walk vs teleport 130 codes on the glass.
# SPLIT BY PROOF (PHOTON-7 8B B2, the lead's ruling): the hold now lands at 828 (the stop counts samples), so the
# 1,000-frame walk window and the path's two windows no longer fit one row under the minute - `hold` runs the walk alone
# and judges (a), (a2), (b'), (c), (g); `path` runs the walk and the teleport at equal placements and judges (d) alone,
# on the two windows' last pictures (WIN frames each: WINP below), BOTH HELD before it (the final read's HEAD 4; the
# row checks it, never assumes it).
# usage: still_after_stop.sh <jahlab> <work dir> hold|path
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; PART=${3:?hold or path}
case "$PART" in hold|path) ;; *) echo "FAIL: the part is hold or path, not '$PART'"; exit 2 ;; esac
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WD"; mkdir -p "$WD"
POSE=1.5,1.8,3.4,1.5,0.5,-3
# THE WINDOW WIN - A STATED BEHAVIOUR, NOT A DERIVED LAW (the lead's design call, 2026-11-21: "a glossy floor goes still
# after a stop" is a product behaviour the owner asked for by name, and a row with no time law would pass a hold that took
# ten times longer): the hold must be reached inside WIN = 500 window frames - 8.3 s at 60 fps - from the stop. MEASURED
# (PHOTON-7-9A, 960x540, RTX 5060 Ti, 2026-11-21): the rest began at window frame 56 and held at rest frame 190, window frame
# 246 - the margin about 2x. A hold outside WIN is a red to investigate; WIN is NEVER widened to pass (the lead sets it).
WIN=500
LAGK=17,24,32,48,64,96   # (a2)'s frames after the stop: from the rest's hand-over (2N / 4 frames) + its 16
# THE PATH's WINDOWS ARE WIN: the SAME stated behaviour (the hold inside WIN), never a second number - a slower stop reds
# that product bar and is never met by moving WINP alone (DECISION-stage6-landable round 2 (c)). MEASURED (REFLECT-ESTIMATOR-1
# stage 6, 2026-12-09, 3 of 3): the teleport holds at window frame 463 - 37 frames (7.4 %) inside WIN - the walk at 411.
WINP=$WIN
if [ "$PART" = path ]; then
cat > "$WD/run.lab" <<S
routes gather reflection store
stillness teleport:0.3,1.8,3.4,0.3,0.5,-3/hold:200/walk:$POSE:30 $WINP path trail=1 out=still
status
quit
S
else
cat > "$WD/run.lab" <<S
routes gather reflection store
stillness teleport:0.3,1.8,3.4,0.3,0.5,-3/hold:200/walk:$POSE:30 $WIN trail=1 dump=still dumpwin=$LAGK,$WIN out=still
status
quit
S
fi
for run in run; do
    [ "$PART" = path ] && sed -i '1i row aaDesktop 0' "$WD/$run.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
    "$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env photon-glass --script "$WD/$run.lab" \
        > "$WD/$run.log" 2>&1
    rc=$?
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($run) exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/$run.log" | head; tail -5 "$WD/$run.log"; exit 1; }
done
grep '^LAB STILLNESS' "$WD/run.log" | cut -c1-400
HERE=$(cd "$(dirname "$0")" && pwd)
if [ "$PART" = path ]; then
python3 -I - "$WD" "$WINP" "$HERE/../support" <<'PY'
import math, os, re, sys
sys.path.insert(0, sys.argv[3])
import store_band
log = open(os.path.join(sys.argv[1], "run.log")).read()
fails = []
m = re.search(r"path walk-vs-teleport \(at equal placements\) \| picture mean/p99/max codes, pixels >= 1: (.*?) \|", log)
t = re.search(r"\| pixels N and over 1\.\.(\d+) codes: (.*?) \|", log)
holds = dict(re.findall(r"STILLNESS (walk|teleport) stop=\S+ frames=\d+ visible=\S+ lastGiRow=-?\d+ lastHoldKey=-?\d+ hold=(-?\d+)", log))
win = int(sys.argv[2])
cls = {}
if not m or not t:
    fails.append("(d) the path line (or its tail) is missing")
else:
    cls = {k: (float(a), int(b), int(c)) for k, a, b, c in re.findall(r"(\w+)=([\d.]+)/(\d+)/(\d+),\d+", m.group(1))}
    tail = {k: (int(n), [int(x) for x in o.split(",")]) for k, n, o in re.findall(r"(\w+)=(\d+):([\d,]+)", t.group(2))}
    # AT THE HOLD: both windows held before the compared frame (the window's last, WINP)
    hw, ht = int(holds.get("walk", -1)), int(holds.get("teleport", -1))
    print("(d) the holds: walk at window frame %d, teleport at %d; the pictures compared at %d" % (hw, ht, win))
    if ht >= 0 and hw >= 0:
        print("(d) THE STATED BEHAVIOUR's MARGIN (WIN %d): the teleport held %d frames inside it (%.1f %%), the walk %d"
              % (win, win - ht, 100.0 * (win - ht) / win, win - hw))
    if not (0 <= hw < win and 0 <= ht < win):
        fails.append("(d) both windows must hold before the compared frame %d (walk %d, teleport %d): two held pictures "
                     "are the law's subject" % (win, hw, ht))
    # THE TWO LAWS (the header's derivation; lamp_step_held.sh's): (i) the store's term from its PUBLISHED band
    band = store_band.published_band(log)
    zg, s = (store_band.display_term(band) if band is not None else 0.0), 1.0
    if band is None:
        fails.append("(d) the engine published no band (the lab's status \"band\"): the law cannot be judged")
    else:
        print("(d) (i) the store's band B %.5f q (the largest over the cascades): two histories within 2B, the display "
              "term 2 x B x 0.01 x %.1f = %.2f codes" % (band, store_band.G_MAX, zg))
    g, gt = cls.get("glossy"), tail.get("glossy")
    if g is None or gt is None or gt[0] <= 1:
        fails.append("(d) the door's line has no glossy class (or no pixels)")
    else:
        n = gt[0]
        maxBound = int(math.floor(zg + math.sqrt(2.0 * math.log(n)) * s)) + 1
        tailCode = int(math.floor(zg + 3.0 * s)) + 1
        over = gt[1][tailCode - 1] if tailCode - 1 < len(gt[1]) else -1
        print("(d) walk vs teleport, held: glossy mean %.3f p99 %d max %d (mean, p99 printed); LAW 1: N = %d, the max <= "
              "floor(%.2f + sqrt(2 ln N) %.2f x s %.0f) + 1 = %d; LAW 2: %d px (%.4f %%) over %d codes, bar 0.27 %%"
              % (g[0], g[1], g[2], n, zg, math.sqrt(2.0 * math.log(n)), s, maxBound, over, 100.0 * over / n, tailCode))
        print("(d) the measured path difference: max %d codes against LAW 1's %d (%d inside the law)"
              % (g[2], maxBound, maxBound - g[2]))
        if g[2] > maxBound:
            fails.append("(d) LAW 1, every glossy pixel within %d codes (N = %d): max %d" % (maxBound, n, g[2]))
        if over < 0 or over > 0.0027 * n:
            fails.append("(d) LAW 2, <= 0.27 %% of the glossy pixels over %d codes: %d (%.4f %%)" % (tailCode, over, 100.0 * over / n))
    print("(d) the mirror's half is stage 5's (R2), not judged here: %s" % (cls.get("mirror"),))
for f in fails: print("FAIL:", f)
print("rtreflect.still_after_stop.path: %s" % ("FAIL" if fails else "PASS"))
sys.exit(1 if fails else 0)
PY
exit $?
fi
LAGK=$LAGK python3 -I - "$WD" "$WIN" "$HERE/../support" <<'PY'
import csv, math, os, re, sys
wd, win = sys.argv[1], int(sys.argv[2])
sys.path.insert(0, sys.argv[3])
import owed_rows, rise_law
fails = list(rise_law.selfcheck())   # the law's instrument first: the read's synthetic bursts are rises, a flat tail none
def window(name, which="walk"):
    p = os.path.join(wd, "data", "stillness", name + ".tsv")
    if not os.path.exists(p): return None
    return [r for r in csv.DictReader(open(p), delimiter="\t") if r["window"] == which]
moving = lambda r: int(r["glossy_max"]) > 0 or int(r["mirror_max"]) > 0
def holdOf(rows):
    # THE HOLD IS THE REST'S, NOT THE PICTURE'S (the lead's ruling, PHOTON-7 stage 6): the first frame from which the
    # view holds to the window's end - no texel left converging (the host's read-back active count 0: the door's
    # refl_held 1; the trace no longer dispatched). A picture that stops moving a code while texels still trace is
    # not held.
    late = [i for i in range(1, len(rows)) if rows[i]["refl_held"] != "1"]
    return (late[-1] + 1) if late else 1
rows = window("still")
log = open(os.path.join(wd, "run.log")).read()
if rows is None or len(rows) != win + 1:
    fails.append("the walk window's %d frames: %s" % (win + 1, "no TSV" if rows is None else len(rows)))
    rows = None
if rows:
    oj = owed_rows.judge(rows)   # (an OwedJudgement, read by name: URGENT #149)
    owed, stray = oj.owed, oj.stray
    print("the post-stop GI rows owed by the motion: %s; stray: %s" % (owed or "none", stray or "none"))
    if stray: fails.append("every post-stop GI row owed by the motion within its bound (the room's law): %s" % stray[:4])
    giAt = lambda a, b: [(int(r["frame"]), r["gi_rows"]) for r in rows[a:b] if r["gi_rows"] != "-"]
if rows and not (int(rows[1]["mirror_px"]) > 0 and int(rows[1]["glossy_px"]) > 0):
    fails.append("the panes and the mirror are counted")
if rows:
    hold = holdOf(rows)
    held = hold < len(rows)
    still = held and not any(moving(rows[i]) for i in range(hold, len(rows)))
    traced = [i for i in range(hold, len(rows)) if "rq.reflect.trace:" in rows[i].get("gpu_rows", "")] if held else []
    print("(b') the hold (no texel active): frame %d; from it on the glass changes 0 codes: %s; frames from it on with "
          "the trace's GPU row: %d%s" % (hold, "yes" if still else "NO", len(traced),
                                         (" (first %d)" % traced[0]) if traced else ""))
    rest = int(rows[hold]["refl_rest_frames"]) if held else -1
    capped = int(rows[hold]["refl_rest_capped"]) if held else -1
    print("(b') at the hold: %d rest frames; capped texels %d (the door's refl_rest_capped)" % (rest, capped))
    # (b') THE STOP LAW IN SAMPLES (the header's): the largest v at a stop <= ceil64( the largest need ) + 384, both the
    # last pass's, published by the lab's `status` after the window (the rest that held)
    mn = re.findall(r'"restNeedMax":(-?\d+)', log)
    ms = re.findall(r'"restStopVMax":(-?\d+)', log)
    need = int(mn[-1]) if mn else -1
    stopv = int(ms[-1]) if ms else -1
    stop_bound = (-(-need // 64)) * 64 + 384
    print("(b') the stop law in samples: the largest v at a stop %d, the largest need %d, the bound %d "
          "(ceil64(need) + 384)" % (stopv, need, stop_bound))
    if need <= 0 or stopv <= 0:
        fails.append("(b') the engine published no stop-law words (status restNeedMax %s, restStopVMax %s): the law "
                     "cannot be judged" % (mn[-1] if mn else "absent", ms[-1] if ms else "absent"))
    elif stopv > stop_bound:
        fails.append("(b') a texel stopped at v %d, past its stop law's ceil64(need %d) + 384 = %d" % (stopv, need, stop_bound))
    # (b') THE STATED BEHAVIOUR (the header's WIN note): the hold inside WIN - the window frame it lands at, beside WIN
    rest0 = hold - rest if held else -1   # the window frame of the rest's frame 0
    print("(b') the stated behaviour: the hold at window frame %s (the rest began at %d, held at rest frame %d) inside "
          "WIN %d (%.1f s at 60 fps)" % (hold if held else "none", rest0, rest, win, win / 60.0))
    if not held: fails.append("(b') THE STATED BEHAVIOUR: the glass never held (no texel active) inside WIN, %d frames "
                              "(%.1f s at 60 fps) - a red to investigate, never a wider WIN" % (len(rows) - 1, (len(rows) - 1) / 60.0))
    elif capped != 0: fails.append("(b') capped texels at the hold: %d (the rest's defect reading must be 0)" % capped)
    elif not still: fails.append("(b') the glass moved after the hold")
    end = hold if held else len(rows)
    glossy = [float(r["glossy_mean"]) for r in rows]
    # FROM THE REST'S OWN SETTLE: 16 frames past the later of its last start and the last change of its inputs (a visible
    # card relight, a close handed at rest - rise_law.settle_start, PHOTON-7 8B B2's re-derivation)
    restStart = max([i for i in range(1, end) if int(rows[i]["refl_rest_frames"]) <= 1] or [1])
    start = rise_law.settle_start(rows, end)
    spans = rise_law.windows(start, end)
    win10 = [sum(glossy[a:b]) / (b - a) for a, b in spans]
    print("(a) glossy mean change, 10-frame windows from %d to the hold: %s" % (start, " ".join("%.4f" % w for w in win10)))
    # (the record prints a mean to 4 decimals: the quantum is the larger of that and one pixel-code over the pixels)
    j = rise_law.judge(glossy, start, end, max(1e-4, 1.0 / max(1, int(rows[1]["glossy_px"]))))   # (by name: URGENT #149)
    sigma, rising, dips = j.sigma, j.rises, j.dips
    print("(a) the rise law's noise (sqrt of the mean change, the live frames' second differences): %.5f; rises %d" % (sigma, len(rising)))
    if dips: print("%s: a one-frame DIP (the change fell and came back; not a rise - a skipped or partial update? the lead's leftover, URGENT #138): %s" % ("(a)", " ".join(d.text() for d in dips)))
    if rising: fails.append("(a) no rise to the hold (the rise law): rises (kind, frame, from, to, bound) %s"
                            % " ".join(r.text() for r in rising[:10]))
    if rising: print("(a) the GI rows at the rises' frames (+-10): %s" % (sorted(set(sum([giAt(max(0, r.frame - 10), r.frame + 11) for r in rising], []))) or "none"))
    active = {i: rows[i]["refl_rest_active"] for i in (80, 300, 600) if i < len(rows)}
    print("(b') the rest's active texels at frames 80 / 300 / 600: %s" % " / ".join(str(active.get(i, "-")) for i in (80, 300, 600)))
    mirror = [float(r["mirror_mean"]) for r in rows]
    mwin = [sum(mirror[a:b]) / (b - a) for a, b in spans]
    print("(c) mirror mean change, 10-frame windows from %d to the hold: %s" % (start, " ".join("%.4f" % w for w in mwin)))
    mj = rise_law.judge(mirror, start, end, max(1e-4, 1.0 / max(1, int(rows[1]["mirror_px"]))))   # (by name: URGENT #149)
    msigma, mrising, mdips = mj.sigma, mj.rises, mj.dips
    print("(c) the mirror's rise-law noise %.5f; rises %d (the first frame's change %.3f, printed)" % (msigma, len(mrising), mirror[1] if len(mirror) > 1 else -1))
    if mdips: print("(c): a one-frame DIP (the change fell and came back; not a rise - the lead's leftover, URGENT #138): %s" % " ".join(d.text() for d in mdips))
    if mrising: fails.append("(c) the mirror converges with no rise to the hold (the rise law): rises (kind, frame, from, to, bound) %s"
                             % " ".join(r.text() for r in mrising[:10]))
    # (g) THE REST'S COST (the lead's bar, PHOTON-7 stage 6): no rest frame's trace costs more than one full TILE frame -
    # THE MAX OVER THE TILE FRAMES (k 4 over every batching texel, the hand-over included; frame 5 alone was a proxy
    # 2.5 % low: the residual's store begins at v = 2N, frames 14-15) - the compact path's tail included (its frames:
    # from the first whose read-back active count is within the list's 16,384).
    # IN THE TRACE's SHARE OF THE FRAME's GPU TIME (PHOTON-7 8B B2, the lead's ruling on the measured clocks): the card's
    # clocks are unlocked and fall to its idle state (345-420 MHz against 2,775, the driver's GPU-idle reason, nvidia-smi
    # at 20 Hz beside .hold) on the light frames of a long rest tail - every pass of a frame stretches alike (the temporal
    # pass 0.20 -> 0.37 ms on the same work), so the trace's absolute ms read the card's clock, not its cost; its share of
    # the frame's GPU time is clock-free (the unlocked clocks the measurement's known limit: nobody locks clocks).
    def traceMs(r):
        frame = float(r.get("frame_gpu_ms", "0") or 0)
        for tok in r.get("gpu_rows", "").split(","):
            if tok.startswith("rq.reflect.trace:"):
                return float(tok.split(":")[1]) / frame if frame > 0.0 else -1.0
        return -1.0
    # (THE RELEASE SPLITS IT - the lead's ruling 18: a release re-rests every texel from v = 0 (ruling 1), so the frames
    # after it are the re-rest's TILE frames again, never the first rest's compact tail; the rest judged ends there)
    relAt = next((i for i in range(restStart + 1, end)
                  if int(rows[i].get("refl_releases", "0") or 0) > int(rows[i - 1].get("refl_releases", "0") or 0)), end)
    rest = [(int(r["refl_rest_frames"]), traceMs(r), int(r["refl_rest_active"]) if r["refl_rest_active"] not in ("-", "") else -1)
            for r in rows[restStart:relAt] if r["refl_rest_frames"] not in ("-", "")]
    rest = [x for x in rest if x[0] >= 2 and x[1] > 0.0]
    take = next((i for i, x in enumerate(rest) if 0 <= x[2] <= 16384), len(rest))
    tile, tail = rest[:take], rest[take:]
    if tile:
        med = lambda xs: sorted(xs)[len(xs) // 2] if len(xs) % 2 else 0.5 * sum(sorted(xs)[len(xs) // 2 - 1:len(xs) // 2 + 1])
        peak = max(x[1] for x in tile)
        tileMed = med([x[1] for x in tile])
        worst = max(tail, key=lambda x: x[1]) if tail else None
        print("(g) the trace's share of the frame's GPU time: the tile frames (%d) median %.3f, max %.3f; the compact path from rest frame %s, its "
              "single-frame max %s (the fragile form's reading, printed only)"
              % (len(tile), tileMed, peak, tail[0][0] if tail else "-",
                 ("%.3f at rest frame %d" % (worst[1], worst[0])) if worst else "-"))
        wins = [(tail[a][0], tail[b - 1][0], med([x[1] for x in tail[a:b]])) for a, b in rise_law.windows(0, len(tail))]
        print("(g) the compact path's 10-frame window medians (rest frames: share): %s"
              % (" ".join("%d-%d:%.3f" % w for w in wins) or "none"))
        top = max(wins, key=lambda w: w[2]) if wins else None
        print("LAW g.tile_median %.4f (share)" % tileMed)
        print("LAW g.tile_max %.4f (share)" % peak)
        if worst: print("LAW g.tail_single_frame_max %.4f (share)" % worst[1])
        if top: print("LAW g.tail_window_median_max %.4f (share) <= %.4f" % (top[2], tileMed))
        if top and top[2] > tileMed:
            fails.append("(g) the compact path's window median share above the tile frames' median: %.3f over rest frames "
                         "%d-%d > %.3f" % (top[2], top[0], top[1], tileMed))
    else:
        fails.append("(g) no tile frame timed (the trace's GPU row)")
# ((d), walk vs teleport, is the `path` part's)
# (a2) THE LAG LAW AT A STOP (PHOTON-7 10-3 R12, the lead's ruling: the picture is the world's within its noise): the
# eye still, the converged picture does not move (conv(k+1) - conv(k) = 0), so per glossy pixel at each listed frame k
# after the hand-over |frame(k) - hold| <= 3 sqrt( SE^2 + 1 ) + 1 - SE the moving mean's standard error at the stop (the
# stop frame's .rse: the rest mean's at k, which has taken 4 rays a frame since, is no larger), the hold's own error under
# a code (the stop law's), the +1 the two 8-bit pictures' rounding; the breaking share <= 1 % of the glossy pixels.
try:
    import numpy as np
    dd = os.path.join(wd, "data", "stillness", "dump-still")
    W, H = 960, 540
    base = os.path.join(dd, "still-t000")
    rsz = open(base + ".rsize").read().split()
    rw, rh = int(rsz[0]), int(rsz[1])
    se = np.fromfile(base + ".rse", dtype=np.float32).reshape(rh, rw)
    if (rw, rh) != (W, H):
        se = se[(np.arange(H) * rh // H)][:, (np.arange(W) * rw // W)]
    last = win   # the window's last frame (0 the stop, 1 .. win after it): the hold
    hold = np.fromfile(os.path.join(dd, "still-w0-f%03d.rgb" % last), dtype=np.uint8).reshape(H, W, 3).astype(np.int32)
    cls = np.fromfile(os.path.join(dd, "still-w0-f%03d.cls" % last), dtype=np.uint8).reshape(H, W)
    glossy = cls == 3
    bound = 3.0 * np.sqrt(se.astype(np.float64) ** 2 + 1.0) + 1.0
    for k in [int(x) for x in os.environ.get("LAGK", "").split(",") if x]:
        f = np.fromfile(os.path.join(dd, "still-w0-f%03d.rgb" % k), dtype=np.uint8).reshape(H, W, 3).astype(np.int32)
        lhs = np.abs(f - hold).max(axis=2)
        breaks = glossy & (lhs > bound)
        share = breaks.sum() / max(1, glossy.sum())
        print("(a2) frame %d after the stop: glossy %d px, SE at the stop median %.2f (p90 %.2f) codes, |frame - hold| "
              "mean %.3f p99 %.1f; breaking %.3f %% (bar 1 %%)" % (k, glossy.sum(), np.median(se[glossy]),
              np.percentile(se[glossy], 90), lhs[glossy].mean(), np.percentile(lhs[glossy], 99), 100.0 * share))
        if glossy.sum() < 10000: fails.append("(a2) frame %d: %d glossy pixels - the fixture moved" % (k, glossy.sum()))
        elif share > 0.01: fails.append("(a2) frame %d: %.2f %% of the glossy pixels off their held picture past their noise" % (k, 100.0 * share))
except Exception as ex:
    fails.append("(a2) the lag law's dump: %s" % ex)
print("(f) the held picture against the 4,096-sample reference: a measurement (the arm reflect.restReference), not this row")
for f in fails: print("FAIL:", f)
print("rtreflect.still_after_stop.hold: %s" % ("FAIL" if fails else "PASS"))
sys.exit(1 if fails else 0)
PY
rc=$?
rm -rf "$WD/data/stillness/dump-"*   # (the dumped pictures, once their numbers are printed)
exit $rc
