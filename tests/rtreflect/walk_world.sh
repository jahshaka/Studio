#!/bin/bash
# rtreflect.walk_world / rtreflect.walk_world_hybrid (PHOTON-7 stage 6 commit 7; the lead's rulings: the walk bar has two
# arms, the measures of round 5, ledger §2849; PHOTON-7-9A: the hybrid, screen first then rays, the one shape) — THE REFLECTION'S WALKING
# BARS: gi.walk_glass's walk (photon-glass, -1.2,1.8,3.4 -> 1.2,1.8,1.0 looking at 0,0.5,-3, 60 frames from a converged
# hold) with THE WORLD HELD - the arm gi.freeze = 2 from the walk's first frame (the stillness door's freeze=world): no
# GI cache works and the gather keeps its histories, so no hit radiance can change, while the reflections run live -
# twice, with the lobe draw's seed 0 and 7919, against the fully frozen walk (walk_noise.py, walk_m1.py's residual):
#   THE LAW, GLOSSY AND MIRROR ALIKE (TESTS-TRUE, re-stated from the audit spikes/photon-audit/5-tests.md section 6 under
#     CODING_RULES § 5 "AN UNREALISTIC TEST IS CHANGED"): THE SEED TWINS at each walk frame stand at one pose in one held
#     world, two independent estimates of one radiance, each with the moving SE the engine publishes (the door's .rse,
#     as rtreflect.lag_law's SE_walk) - per pixel |A - B| <= 3 sqrt(SE_A^2 + SE_B^2) + 1 (the +1 the two pictures'
#     8-bit rounding), the breaking share <= 1 % of the class's pixels at every walk frame (an honest pair breaks ~0.27 %
#     by chance) - the moving frames 1-59; the trail's frame 0 is the held start, whose noise is the stop's (printed). The mirror is no exception: its hit's own traced lobe (C2) is a draw, so its memory and its SE follow
#     the composed chance (jah_reflect_draw.glsl:12-16). The old bars - the noise map's and the mirror's whole M1's
#     "p99 <= 2 and share over one code <= 1 %" - asked a ~12-sample moving estimate to carry no noise: they are PRINTED
#     (walk_noise.py), no bar. This row also holds the deleted rtreflect.flat_mirror.moving's law (a moving flat
#     mirror's seed twins: photon-glass's far-wall mirror is a flat roughness-0 metal panel).
# ONE ARM A ROW (the reflection has no mode since PHOTON-7-9A: both arms run the hybrid, the one shape):
#   raysflat (rtreflect.walk_world): THE RAYS' HITS FLATTENED (reflect.flatHits) - the reflection's own bar, the RAY estimator
#     and its denoiser alone, the caches out: under the arm the screen gives no answer too (its read of the previous
#     picture is a cache - PHOTON-7-9A, the lead's ruling (A)), so this arm measures the STEREO chain's route (no screen
#     sources in stereo). The desktop hybrid's motion is the hybrid arm's below; its lag is rtreflect.history_detectors'.
#     OWNER: PHOTON-7 stage 6.
#   hybrid (rtreflect.walk_world_hybrid): THE PRODUCT'S OWN REFLECTION WALKING on REAL HITS - the screen first (the
#     previous picture where it vouches), the rays for the rest (the cards, the voxels and the decode at their hits).
#     (PHOTON-7-9A: the rays alone read 2.49 % here - the lobe's own variance - and never rested after the walk; the
#     owner ruled the hybrid the one shape. As the Both arm it read 1.16 % from a held start at photon-7 188268ffc.)
# MEASURED under the OLD bars at stage 6's tip: raysflat glossy noise 0.71 / 0.39 %, mirror 0.00 / 0.00 % (whole glossy M1 2.90 / 2.83 %);
# from a held start at photon-7 188268ffc 0.84 %, mirror 0.00.
# (The split by arm, not by measure: the noise map needs the frozen walk the mirror's M1 reads, so each arm's three
# walks serve both measures. The unfrozen walk - the world's half - is gi.walk_glass's.) The spatial filter's GPU time over the
# world-held walk printed. jahlab at Epic, 960x540; four sessions: a prime and the frozen and two world-held walks
# (6 + 3 x 570 frames).
# THE SETTLE (HARNESS-3 (f)): each walk starts from `rest 1200 held` - the GI at rest AND every reader HELD (the door's
# freeze precondition), the engine's own predicate; it was 500 frames (the holds at S measured 357 rest frames with
# the hits flattened under the old K_max): since 11-2 (8) the glass holds ~1,000 rest frames in and the 500
# read "not converged at the walk's start".
# ONE SESSION AN ARM, A VERDICT PER WALK (TEST-COST-1 B2; tests/support/session.sh; the row rtreflect.walk_world or
# rtreflect.walk_world_hybrid, its verdicts by its split rows' names, call 8): frozen (the prime and the frozen walk), worldA
# (seed 0; NOT RUN behind frozen), worldB (seed 7919, then the noise map and the mirror's M1 on the three walks; NOT RUN behind
# frozen or worldA) - one work dir, one shader-cache home (the split's cache snapshot went with the split).
# usage: walk_world.sh <jahlab> <work dir> <raysflat|hybrid>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}; ARM=${3:?arm}
case "$ARM" in raysflat) ARMS='arm reflect.flatHits 1\n'; ROW=rtreflect.walk_world ;;
               hybrid) ARMS=''; ROW=rtreflect.walk_world_hybrid ;;
               *) echo "FAIL: the arm '$ARM' (raysflat|hybrid)"; exit 1 ;; esac
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
. "$HERE/../support/session.sh" "$ROW"
rm -rf "$WD"; mkdir -p "$WD"
SRC="--data-root $WD/data --env photon-glass"
session() {   # name (the script is $WD/<name>.lab)
    sed -i '1i row aaDesktop 0' "$WD/$1.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
    "$LAB" --headless --no-stdin --size 960x540 $SRC --script "$WD/$1.lab" > "$WD/$1.log" 2>&1
    local rc=$?
    grep -E '^LAB REST' "$WD/$1.log" | sed "s/^/  $1: /"
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($1) exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR|stillness:' "$WD/$1.log" | head -5; return 1; }
}
S=-1.2,1.8,3.4; T=0,0.5,-3; E=1.2,1.8,1.0
# THE ROUTE (URGENT #177): every session declares it, judged on its first frame; the 6-frame prime the chain only (a
# declared product - the store - has until the 16th frame: a shorter session would end with it pending), the walks the store
printf 'routes gather reflection\n'"$ARMS"'camera %s,%s\nframes 3\ncamera %s,%s\nframes 3\nquit\n' "$S" "$T" "$E" "$T" > "$WD/prime.lab"
# EACH ARM WALKS FROM ITS OWN HOLD (`rest 1200 held`): measured once with the world arms replaying the frozen walk's count
# instead (rest + 4, as gi.walk_glass's chain does - its L2 needs byte-equal starts, these measures do not): the glossy
# noise map read the same 1.16 % and the mirror's M1 went from p99 0.01 to 10.55 codes (18.5 % over one) - a world arm
# frozen where its own readers had not chosen to stop. The holds differ by seed (in Both, deleted: seed 0 828, seed 7919 798 frames).
walk() {   # frozen | worldA | worldB
    local f=" freeze=world" seed=0
    [ $1 = frozen ] && f=" freeze"
    [ $1 = worldB ] && seed=7919
    printf 'routes gather reflection store\n'"$ARMS"'arm reflect.seedOffset %d\ncamera %s,%s\nrest 1200 held\nstillness teleport:%s,%s/hold:1/walk:%s,%s:60 8 trail=60 dump=glass-%s%s out=glass-%s\nquit\n' \
        "$seed" "$S" "$T" "$S" "$T" "$E" "$T" "$1" "$f" "$1" > "$WD/glass-$1.lab"
    session glass-$1
}
ROOT="$WD/data/stillness"
verdict_run frozen eval 'session prime && walk frozen'
verdict_needs worldA frozen && verdict_run worldA walk worldA
measures() {   # the worldB walk, then the measures on the three walks
    local fails=0
    walk worldB || return 1
    python3 -I "$HERE/walk_noise.py" "$ROOT" glass-worldA glass-worldB glass-frozen > "$WD/measures.json" || { cat "$WD/measures.json"; fails=1; }
    python3 -I - "$ROOT" "$WD/measures.json" "$ARM" <<'PY'
import csv, json, os, sys
root, path, arm = sys.argv[1:4]
label = {'raysflat': "THE REFLECTION'S OWN BAR (the hits flattened; stage 6's)",
         'hybrid': "THE PRODUCT'S WALKING REFLECTION (the hybrid on real hits; PHOTON-7-9A)"}[arm]
fails = 0
try:
    m = json.load(open(path))
except ValueError:
    print('FAIL: %s: no measures' % label); sys.exit(1)
g, mi = m.get('glossy'), m.get('mirror')
if g is None or mi is None:
    print('FAIL: %s: the walks counted no %s pixel' % (label, 'glossy' if g is None else 'mirror')); sys.exit(1)
if 'twins_fail' in m:
    print('FAIL: %s: the seed twins cannot be judged - %s' % (label, m['twins_fail'])); sys.exit(1)
# THE SEED-TWINS LAW (walk_noise.py twin_frame says the derivation): per pixel |A - B| <= 3 sqrt(SE_A^2 + SE_B^2) + 1,
# the breaking share <= 1 % of the class's pixels at EVERY walk frame (by chance ~0.27 %)
# (the trail's frame 0 is the HELD START, not a walk frame: its pixels show each session's rest mean, whose noise is the
# stop's, not the moving SE the law reads - two holds of two seeds, the held rows' law; printed, no bar)
for what, c in (('glossy', g), ('mirror', mi)):
    t0 = [x for x in (c.get('twins') or []) if x[0] == 0]
    if t0:
        print('  (information, no bar: %s at the held start, frame 0, %.3f %% past the moving-SE bound, max |A - B| %.0f)' % (
              what, 100.0 * t0[0][2] / float(t0[0][1]), t0[0][5]))
    t = [x for x in (c.get('twins') or []) if x[0] >= 1]
    if len(t) < 2:
        print('FAIL: %s %s: the seed twins were judged on %d walk frame(s)' % (label, what, len(t))); fails += 1; continue
    share = [(b / float(px), f) for f, px, b, _, _, _ in t]
    worst, wf = max(share)
    bad = [f for s, f in share if s > 0.01]
    print('%s: %s %s SEED TWINS |A - B| <= 3 sqrt(SE_A^2 + SE_B^2) + 1: breaking share mean %.3f %%, worst %.3f %% at walk '
          'frame %d (bar 1 %% at each of %d frames); SE median %.2f codes (p90 %.2f); max |A - B| %.0f' % (
          'FAIL' if bad else 'ok', label, what, 100.0 * sum(s for s, _ in share) / len(share), 100.0 * worst, wf, len(t),
          sorted(x[3] for x in t)[len(t) // 2], sorted(x[4] for x in t)[len(t) // 2], max(x[5] for x in t)))
    if bad:
        print('FAIL: %s %s: the seed twins differ past their published noise on more than 1 %% of the pixels at %d walk '
              'frame(s) (first %d)' % (label, what, len(bad), bad[0]))
        fails += 1
print('  (information, no bar - the old measures: glossy NOISE MAP (rA - rB) / sqrt 2 p99 %.2f, over one code %.2f %%; '
      'whole M1 glossy p99 %.2f / %.2f %%, mirror p99 %.2f / %.2f %% - %d pairs)' % (
      g['noise_p99'], 100.0 * g['noise_over1'], g['m1_p99'], 100.0 * g['m1_over1'], mi['m1_p99'],
      100.0 * mi['m1_over1'], m['pairs']))
ms = {}
for x in csv.DictReader(open(os.path.join(root, 'glass-worldA.tsv')), delimiter='\t'):
    if x.get('window') != 'walk-move' or x.get('gpu_rows', '-') == '-': continue
    for tok in x['gpu_rows'].split(','):
        if ':' not in tok: continue
        n, val = tok.rsplit(':', 1)
        if n.startswith('rq.reflect.'): ms.setdefault(n, []).append(float(val))
print('  the reflection\'s GPU passes over the world-held walk (mean ms): ' +
      ', '.join('%s %.3f (%d frames)' % (n, sum(v) / len(v), len(v)) for n, v in sorted(ms.items())))
sys.exit(1 if fails else 0)
PY
    [ $? -eq 0 ] || fails=1
    return $fails
}
verdict_needs worldB frozen worldA && verdict_run worldB measures
rm -rf "$ROOT/dump-"*
session_end
