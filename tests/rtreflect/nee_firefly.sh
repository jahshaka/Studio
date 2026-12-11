#!/bin/bash
# rtreflect.nee_firefly (PHOTON-7 stage 11, 11-1b) — THE REFLECTION FINDS ITS EMITTERS BY NEXT-EVENT ESTIMATION.
# jahlab on photon-firefly (photon-room's shell and lamp, a rough metal plate at perceptual 0.30 under one small bright
# emitter - a 0.3 m cube of radiance 30, 1.2 m up), in the rays (Both before PHOTON-7-9A), at the env's stop; two sessions through the stillness door,
# the arm reflect.nee 1 (shipped: each VNDF draw paired with ONE ray in the emitter's bounding-sphere cone, the balance
# heuristic) and 0 (the BRDF-only estimator, the NEGATIVE CONTROL). THE LAWS:
#   (a) THE TABLE AND THE RAYS: one emitter; NEE rays traced with it on, none with it off (the counter's negative
#       control); the cone's HIT RATE printed (the lead's condition: under 25 % the cone is owed the oriented box).
#   (b) THE VARIANCE: at rest frame 300 the texels still converging with NEE are at most a QUARTER of the BRDF-only
#       estimator's (the stop is the displayed standard error under its share of a code, so the count still converging
#       after R frames is the count whose sigma^2 exceeds R k share^2: a lower variance, fewer). Measured at 960x540:
#       3,221 against 82,273 at rest 300 (1 : 25); the 4,096-sample references put sigma a sample at 27.3 codes against
#       285 (the bias -0.05 codes, 1.5 of the references' SE: spikes/photon-7/stage11/11-1b/reference.txt).
#   (c) THE HOLD: with NEE the reflection HOLDS inside the window (640 frames: its first stop - no rest re-runs since the
#       settle rebuild deleted the release), its capped texels within the variance law of a bounded value (law 5: a
#       texel ends capped at 1,024 samples by design; their count and SE over their bar printed, not judged - the
#       derivation at the judgement); THE CONTROL: the BRDF-only estimator caps at least 4 x NEE's capped texels (the
#       quarter of (b); the old "the control does not hold inside the window" superseded by law 5's cap).
# 480x270; two sessions, each 230 frames of the GI's settle (its rest from ~frame 217) and a 640-frame window -
# about 1,750 frames.
# Every judgement is a FAIL line, never a traceback.
# usage: nee_firefly.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
rm -rf "$WD"; mkdir -p "$WD"
POSE=0,1.6,2.4,0,0,-0.5
WIN=640
for run in on off; do
    v=1; [ "$run" = off ] && v=0
    printf 'routes gather reflection\narm reflect.nee %s\ncamera %s\nframes 230\nstillness teleport:%s/hold:1 %s out=nee-%s\nstatus\nquit\n' \
        "$v" "$POSE" "$POSE" "$WIN" "$run" > "$WD/$run.lab"
    sed -i '1i row aaDesktop 0' "$WD/$run.lab"   # the GI's own picture, before the AA (RLH1-S4 ruling 1; U.6's smoothed SMAA at rest is the AA's law, not this row's)
    "$LAB" --headless --no-stdin --size 480x270 --data-root "$WD/data" --env photon-firefly --script "$WD/$run.lab" \
        > "$WD/$run.log" 2>&1
    rc=$?
    [ $rc -eq 0 ] || { echo "FAIL: jahlab ($run) exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/$run.log" | head; tail -5 "$WD/$run.log"; exit 1; }
done
python3 -I - "$WD" <<'PY'
import csv, json, re, sys
wd = sys.argv[1]
fails = []
def status(run):
    for line in open("%s/%s.log" % (wd, run)):
        if line.startswith("LAB STATUS "):
            return json.loads(line[len("LAB STATUS "):]).get("reflect", {})
    return {}
def rows(run):
    return [r for r in csv.DictReader(open("%s/data/stillness/nee-%s.tsv" % (wd, run)), delimiter="\t") if r["window"] == "walk"]
st = { r: status(r) for r in ("on", "off") }
rs = { r: rows(r) for r in ("on", "off") }
# (a)
on, off = st["on"], st["off"]
rate = on.get("neeHits", 0) / on["neeRays"] if on.get("neeRays") else 0.0
print("(a) the table: %s emitter(s); NEE rays on %s (hits %s: the cone's hit rate %.1f %%), off %s" %
      (on.get("emitters"), on.get("neeRays"), on.get("neeHits"), 100.0 * rate, off.get("neeRays")))
if on.get("emitters") != 1: fails.append("(a) one emitter in the table (%s)" % on.get("emitters"))
if not on.get("neeRays", 0) > 0: fails.append("(a) NEE rays traced with the arm on")
if off.get("neeRays", -1) != 0: fails.append("(a) THE NEGATIVE CONTROL: no NEE ray with the arm off (%s)" % off.get("neeRays"))
# (b)
def active_at(run, k):
    for r in rs[run]:
        if int(r["refl_rest_frames"]) == k and int(r["refl_rest_active"]) >= 0:
            return int(r["refl_rest_active"])
    # A VIEW HELD BEFORE REST FRAME k AND TO THE WINDOW's END has 0 texels converging at k (the settle rebuild, sub-step
    # A: the seeded rest holds sooner, NEE at rest frame ~201 here): the door's refl_held 1 IS the read-back active count
    # 0 with the trace no longer dispatched, a held texel takes no sample, and the rest's frame count stops at the hold.
    h = next((i for i, r in enumerate(rs[run]) if r["refl_held"] == "1"), None)
    if h is not None and int(rs[run][h]["refl_rest_frames"]) < k and all(r["refl_held"] == "1" for r in rs[run][h:]):
        return 0
    return None
a_on, a_off = active_at("on", 300), active_at("off", 300)
print("(b) texels still converging at rest frame 300: NEE %s, BRDF-only %s" % (a_on, a_off))
if a_on is None or a_off is None: fails.append("(b) both sessions reached rest frame 300 (the window)")
elif not (4 * a_on <= a_off): fails.append("(b) NEE's still-converging texels at most a quarter of the BRDF-only's (%d vs %d)" % (a_on, a_off))
# (c)
def hold(run):
    for r in rs[run]:
        if r["refl_held"] == "1":
            return int(r["frame"]), int(r["refl_rest_frames"]), int(r["refl_rest_capped"])
    return None
h_on, h_off = hold("on"), hold("off")
# THE BOUND (the header): the window's last frame
bound = int(rs["on"][-1]["frame"])
print("(c) the hold: NEE %s, BRDF-only %s (window frame, rest frames, capped); the bound %d (the window %d)"
      % (h_on, h_off, bound, len(rs["on"])))
if h_on is None: fails.append("(c) with NEE the reflection holds by its derived bound %d (it did not hold)" % bound)
elif h_on[0] > bound: fails.append("(c) with NEE the reflection holds by its derived bound %d (held at %d)" % (bound, h_on[0]))
else:
    # THE CAPPED TEXELS AT THE HOLD (law 5 of the settle rebuild, its addendum 1 point 4; rtreflect.mirror_room_holds'
    # (4) and (5)): a texel the stop's SE law did not settle within kReflectRestCap = 1,024 samples of its window's open
    # ENDS capped - by design, counted, never hidden. ITS LAW: a sample's denoiser-space luma lies in [0, R), so its
    # variance is at most mu ( R - mu ), and at v >= 1,024 samples (n_eff >= 3 v / 4) SE^2 <= mu ( R - mu ) x 4 / ( 3 x
    # 1,024 ): the engine publishes the largest ratio over this rest's capped texels (the status's reflect.restCappedVar,
    # held across the rest; the status after the window, the view still held) - over 1 is a broken fold or moment,
    # never noise. PRINTED, NOT JUDGED: the capped count (the door's refl_rest_capped at the hold) and their largest SE
    # over their bar (reflect.restCappedSe) - the stream's residual, the reflection stream's own finding, not this row's.
    print("LAW c.capped_texels %d (printed)" % h_on[2])
    if not on.get("held"):
        fails.append("(c) the NEE session's status after its window is not held (the held rest's capped law needs it)")
    else:
        print("LAW c.capped_se_over_bar %.3f (printed)" % on["restCappedSe"])
        print("LAW c.capped_var %.4f <= 1" % on["restCappedVar"])
        if on["restCappedVar"] > 1.0:
            fails.append("(c) a capped texel's SE^2 is %.4f x its variance bound (a broken fold or moment)" % on["restCappedVar"])
# (c) THE CONTROL: the BRDF-only estimator CAPS FAR MORE TEXELS than NEE - capped_off >= 4 x capped_on, the same quarter
# as (b): the stop settles a texel by its SE within its bar, so the texels whose sample variance is too high to settle in
# kReflectRestCap = 1,024 samples are the ones that cap, and an estimator whose variance is lower (NEE: sigma a sample
# 27.3 codes against 285 here) leaves at most a quarter as many. The old control ("the BRDF-only control does not hold
# inside the window") is SUPERSEDED by the settle rebuild's law 5: every texel now ends by the cap within 1,024 samples of
# its window's open, the control included (measured: held at window frame 242 with 24,282 capped texels against NEE's 60).
c_off = None
if h_off is not None:
    c_off = int(h_off[2])
else:
    c_off = next((int(r["refl_rest_capped"]) for r in reversed(rs["off"]) if int(r["refl_rest_capped"]) >= 0), None)
print("LAW c.control_capped %s >= 4 x %s" % (c_off, h_on[2] if h_on else None))
# (a control that reads above zero: with none capped the comparison says nothing)
if h_on is not None and (c_off is None or not c_off > 0 or not c_off >= 4 * h_on[2]):
    fails.append("(c) THE CONTROL: the BRDF-only estimator caps at least 4 x NEE's capped texels, above 0 (%s vs %d)"
                 % (c_off, h_on[2]))
for f in fails: print("FAIL:", f)
print("rtreflect.nee_firefly: %s" % ("FAIL" if fails else "PASS"))
sys.exit(1 if fails else 0)
PY
