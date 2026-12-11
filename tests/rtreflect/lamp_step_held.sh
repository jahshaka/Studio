#!/bin/bash
# rtreflect.lamp_step_held (PHOTON-2 stage 1's round 2, rev 6's (e); split out of rtreflect.still_after_stop in round 4 so
# each row runs its law in under a minute) — A SMALL LAMP STEP AT REST IS HELD AT THE NEW LIGHT'S PICTURE.
# jahlab on photon-glass (the glossy pane pair at roughness 0.1 / 0.3, the pillars, the mirror, the declared mover -
# parked) at still_after_stop's stop pose; two sessions, each through the stillness door with a 600-frame window (the
# rest re-founded, PHOTON-7 stage 6 commit 8: four rest rays a texel a frame, no frame cap - a view holds when every texel
# has stopped by its standard error, about 100 frames on the glass):
#   (e) a lamp step SMALLER than the one-ray sigma (8 -> 8.16) applied at rest, HELD (the door says it held before its
#       shot), equals a session converged at the new light (held likewise), BY TWO DERIVED LAWS (PHOTON-7-9A stage 0, the
#       lead's ruling; the old "mean <= 0.05 codes, <= 0.01 % over a code" were picked rev-6 numbers, deleted - the
#       mean is PRINTED with no bar: the GI's rest zone below is shared by every pixel that reads one cell, so the
#       pixels' differences are correlated, not independent, and no bound on their mean follows):
#       THE TERMS. (i) the GI: both holds draw their rest samples index for index (a texel's k-th rest sample is a
#       function of its seed pixel and k; the step's GI change at the hits restarts the rest, rise_law.settle_start), so
#       they differ by what the hits read - the voxel store's held state, two histories at equal inputs, within 2B
#       store codes per half by the store's rest law (A) (FeedbackRestLaw.h; the owner's word on ruling 1: the band law
#       stands), a RELATIVE 2 B x 0.01; a reflection F L moves by F dL <= 2 B x 0.01 (F L), at most zg = 2 B x 0.01 x g
#       codes for every F and L (g = max u c'(u) = 58.6, the film-and-sRGB curve's log slope, its maximum at code 176:
#       spikes/photon-7-9a/r5/slope.cpp, slope.txt - the plain "F c'(F L) <= c'(L)" FAILS in the shoulder, ratio 11.05),
#       B the largest band the engine PUBLISHES over its cascades in either session (the lab's status "band":
#       tests/support/store_band.py; ~8.3 codes at B 7.07). (ii) the stop: the sessions' counts may differ where
#       their hits differ, and two means of one sequence at counts v1 < v2 differ with SD <= SE sqrt(1 - v1 / v2) <= the
#       stop's SE, under one display code at the strictest reader: s = 1 code, a STANDARD ERROR - a statistical term,
#       never a hard bound. (iii) one 8-bit rounding: + 1.
#       LAW 1 (every pixel, family-wise over the row's N judged pixels): |step - ref| <= floor(zg + sqrt(2 ln N) s) + 1
#       - the expected maximum of N Gaussian deviations of SD s is under s sqrt(2 ln N); N computed and printed.
#       LAW 2 (the tail): the share of pixels over floor(zg + 3 s) + 1 codes is <= 0.27 %, the two-sided 3-sigma
#       tail. The measured max is PRINTED beside LAW 1's bound (how far inside the law it sits);
#       each session's hold inside its window, its CAPPED texels within the variance law of a bounded value (the
#       settle rebuild's law 5: a texel ends capped at 1,024 samples by design; their count and SE over their bar
#       printed, not judged - the derivation at the judgement below) and 0 codes after it, and
#       NO RISE over the rest's own settle (16 frames past the rest's last start - the GI relights first, and its rows
#       break the reflection's rest - to the hold: tests/support/rise_law.py, as rtreflect.still_after_stop's (a); each
#       frame also against the frame before, phase-free, URGENT #138).
#       The step's own arrival (<= 16 frames) is rtreflect.history_detectors'.
# Every judgement is a FAIL line, never a traceback (a window that never holds included).
# THE SIZING (HARNESS-3 (f)): the step's settle before the lamp is `rest 1200` (GiStatus::giAtRest, the engine's own
# predicate: "a step applied AT REST"; it was 300 frames), and the door's window is 1,200 frames (it was 600: sized to the
# old K_max 512 + the rest's start, and since 11-2 (8) the glass holds ~1,000 rest frames in - "eref held at frame 601 of
# 600"). No frame count holds a rest (K_max deleted, the rest stops each texel by its own standard error), so the window is
# the OBSERVATION SPAN the law asks the hold inside, sized under the row's 45-s law - never a physics bound.
# ONE SESSION, A VERDICT PER PROOF (TEST-COST-1 B2; tests/support/session.sh; the row rtreflect.lamp_step_held, its
# verdicts by its split rows' names, call 8): ref (the reference session and ITS OWN laws - held, the capped law, no rise)
# then step (the step session's same laws and (e) against the reference; NOT RUN behind ref). Two jahlab sessions, as the
# split's two rows: they share nothing but the work dir (the two settles differ by arm: never one).
# usage: lamp_step_held.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/../support/session.sh" rtreflect.lamp_step_held
rm -rf "$WD"; mkdir -p "$WD"
POSE=1.5,1.8,3.4,1.5,0.5,-3
WIN=1200
# the step and its reference, each through the door at the stop's pose (a teleport to the pose it stands at: no move;
# the reference's 20 frames give the gather the history the door's mask counts)
printf 'routes gather reflection store\ncamera %s\nrest 1200\nlamp lamp intensity 8.16\nstillness teleport:%s/hold:1 %s out=estep\nshot e-step\nstatus\nquit\n' \
    "$POSE" "$POSE" "$WIN" > "$WD/step.lab"
printf 'routes gather reflection store\ncamera %s\nlamp lamp intensity 8.16\nstillness teleport:%s/hold:20 %s out=eref\nshot e-ref\nstatus\nquit\n' \
    "$POSE" "$POSE" "$WIN" > "$WD/ref.lab"
part() {   # ref | step: its session, then its judgement
    local run=$1 rc
    sed -i '1i row aaDesktop 0' "$WD/$run.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
    "$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env photon-glass --script "$WD/$run.lab" \
        > "$WD/$run.log" 2>&1
    rc=$?
    grep -E '^LAB (REST|END)' "$WD/$run.log" | sed "s/^/  $run: /"
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($run) exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/$run.log" | head; tail -5 "$WD/$run.log"; return 1; }
# EACH VERDICT JUDGES ITS OWN SESSION (the final read, the lead's ruling: one verdict per proof): ref the reference session's
# laws (held inside its window, the capped law at the hold, no rise from the rest's settle); step the step session's
# same laws and (e) - LAW 1 / LAW 2 against the reference's held picture.
python3 -I - "$WD" "$WIN" "$HERE/../support" "$run" <<'PY'
import csv, json, os, sys
wd, win, part = sys.argv[1], int(sys.argv[2]), sys.argv[4]
sys.path.insert(0, sys.argv[3])
import rise_law
fails = list(rise_law.selfcheck())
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
for name in (("eref",) if part == "ref" else ("estep",)):
    r = window(name)
    if not r or len(r) != win + 1:
        fails.append("(e) the %s session's door window: %s" % (name, "no TSV" if not r else len(r)))
        continue
    if not int(r[1]["glossy_px"]) > 0:
        fails.append("(e) the %s session's door counted no glass" % name)
        continue
    h = holdOf(r)
    capped = int(r[h]["refl_rest_capped"]) if h < len(r) else -1
    print("(e) the %s session held at frame %d of %d before its shot (capped texels %d)" % (name, h, win, capped))
    if h >= len(r): fails.append("(e) the %s session never held before its shot" % name)
    else:
        # THE CAPPED TEXELS AT THE HOLD (law 5 of the settle rebuild, its addendum 1 point 4; rtreflect.mirror_room_holds'
        # (4) and (5)): a texel the stop's SE law did not settle within kReflectRestCap = 1,024 samples of its window's
        # open ENDS capped - by design, counted, never hidden. ITS LAW: a sample's denoiser-space luma lies in [0, R), so
        # its variance is at most mu ( R - mu ), and at v >= 1,024 samples (n_eff >= 3 v / 4) SE^2 <= mu ( R - mu ) x 4 /
        # ( 3 x 1,024 ): the engine publishes the largest ratio over this rest's capped texels (the lab's status
        # reflect.restCappedVar, held across the rest) - over 1 is a broken fold or moment, never noise. PRINTED, NOT
        # JUDGED: the capped count (the door's refl_rest_capped at the hold) and their largest SE over their bar
        # (reflect.restCappedSe) - the stream's residual, the reflection stream's own finding, not this row's.
        st = next((json.loads(l[len("LAB STATUS "):]) for l in open(os.path.join(wd, part + ".log"))
                   if l.startswith("LAB STATUS ")), {}).get("reflect")
        print("LAW e.%s.capped_texels %d (printed)" % (name, capped))
        if not st or not st.get("held"):
            fails.append("(e) the %s session's status after its shot: %s (the held rest's capped law needs it held)"
                         % (name, "none" if not st else "not held"))
        else:
            print("LAW e.%s.capped_se_over_bar %.3f (printed)" % (name, st["restCappedSe"]))
            print("LAW e.%s.capped_var %.4f <= 1" % (name, st["restCappedVar"]))
            if st["restCappedVar"] > 1.0:
                fails.append("(e) the %s session's capped texel SE^2 is %.4f x its variance bound (a broken fold or "
                             "moment)" % (name, st["restCappedVar"]))
    end = h if h < len(r) else len(r)
    # THE REST'S OWN SETTLE: 16 frames past the later of its last start and the last change of its inputs (a visible
    # card relight, a close handed at rest - rise_law.settle_start, PHOTON-7 8B B2's re-derivation) to the hold
    start = rise_law.settle_start(r, end)
    if end > start + 10:
        g = [float(x["glossy_mean"]) for x in r]
        j = rise_law.judge(g, start, end, max(1e-4, 1.0 / max(1, int(r[1]["glossy_px"]))))   # (by name: URGENT #149)
        sigma, rising, dips = j.sigma, j.rises, j.dips
        if dips: print("%s: a one-frame DIP (the change fell and came back; not a rise - a skipped or partial update? the lead's leftover, URGENT #138): %s" % ("(e) the %s session" % name, " ".join(d.text() for d in dips)))
        print("(e) the %s session's settle from frame %d: the rise law's noise %.5f, rises %d" % (name, start, sigma, len(rising)))
        if rising: fails.append("(e) the %s session rises before its hold: %s" % (name, " ".join(x.text() for x in rising[:6])))
try:
    from PIL import Image
except ImportError:
    Image = None
if part == "ref":
    pass   # (the comparison is the step part's)
elif not Image:
    fails.append("(e) PIL is missing: the lamp-step pictures cannot be compared")
elif all(os.path.exists(os.path.join(wd, "data", "shots", n + ".png")) for n in ("e-step", "e-ref")):
    a = Image.open(os.path.join(wd, "data", "shots", "e-step.png")).convert("RGB").tobytes()
    b = Image.open(os.path.join(wd, "data", "shots", "e-ref.png")).convert("RGB").tobytes()
    d = [max(abs(a[i] - b[i]), abs(a[i + 1] - b[i + 1]), abs(a[i + 2] - b[i + 2])) for i in range(0, len(a), 3)]
    import math
    n = len(d)
    # (i) the store's display term from its PUBLISHED band (the larger of the two sessions' - tests/support/store_band.py)
    import store_band
    bands = [store_band.published_band(open(os.path.join(wd, l + ".log")).read()) for l in ("ref", "step")
             if os.path.exists(os.path.join(wd, l + ".log"))]
    bands = [b for b in bands if b is not None]
    band = max(bands) if bands else None
    if band is None:
        fails.append("(e) the engine published no band (the lab's status \"band\"): the law cannot be judged")
    zg, s = (store_band.display_term(band) if band is not None else 0.0), 1.0   # and the stop's SD bound (1 code)
    if band is not None:
        print("(e) (i) the store's band B %.5f q (the largest over the cascades and the two sessions): the display term "
              "2 x B x 0.01 x %.1f = %.2f codes" % (band, store_band.G_MAX, zg))
    maxBound = int(math.floor(zg + math.sqrt(2.0 * math.log(n)) * s)) + 1   # LAW 1, family-wise over n pixels
    tailCode = int(math.floor(zg + 3.0 * s)) + 1                            # LAW 2's threshold
    tail = sum(1 for v in d if v > tailCode)
    mean, over = sum(d) / n, sum(1 for v in d if v > 1)
    print("(e) the held small lamp step vs the converged new light: mean %.4f (printed, no bar), %d px > 1 code, max %d"
          % (mean, over, max(d)))
    print("(e) LAW 1: N = %d judged pixels, the max <= floor(%.2f + sqrt(2 ln N) %.2f x s %.0f) + 1 = %d; LAW 2: %d px "
          "(%.4f %%) over %d codes, bar 0.27 %%" % (n, zg, math.sqrt(2.0 * math.log(n)), s, maxBound, tail,
                                                    100.0 * tail / n, tailCode))
    print("(e) the measured difference: max %d codes against LAW 1's %d (%d inside the law)" % (max(d), maxBound,
                                                                                            maxBound - max(d)))
    if max(d) > maxBound: fails.append("(e) LAW 1, every pixel within %d codes (N = %d): max %d" % (maxBound, n, max(d)))
    if tail > 0.0027 * n: fails.append("(e) LAW 2, <= 0.27 %% of the pixels over %d codes: %d (%.4f %%)"
                                       % (tailCode, tail, 100.0 * tail / n))
else:
    fails.append("(e) the step's or the reference's shot is missing")
for f in fails: print("FAIL:", f)
print("rtreflect.lamp_step_held.%s: %s" % (part, "FAIL" if fails else "PASS"))
sys.exit(1 if fails else 0)
PY
}
verdict_run ref part ref
verdict_needs step ref && verdict_run step part step
session_end
