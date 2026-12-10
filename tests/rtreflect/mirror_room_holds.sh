#!/bin/bash
# rtreflect.mirror_room_holds (MIRROR-REST piece 1; SPECS/team/architect/DECISION-mirror-room-hold.md, the lead's rulings
# 2026-12-10) - A STILL MIRROR ROOM OPENED COLD HOLDS AFTER ONE TAIL: on jahlab's `mirror-hold` (a sealed grey box, a mirror
# panel, a mirror sphere, a rough gold torus, one point lamp: src/lab/envs/mirror_hold.cpp) the eye still from frame 1, so
# the reflection's first rest sees the cards' readers OWED (the scene is opened cold). Such a rest releases at its first
# hold and re-rests every texel (REDS-C8 ruling 1); piece 1 makes that first hold SHORT: its texels stop at 2N + 300
# samples whatever their SE (rq_reflect_temporal.comp owedStop), so the release comes right after the inputs settle and
# ONE tail runs. Measured (spikes/mirror-rest/step1, step2: 960x540, Epic): without it the release came at rest frame
# 1,939 (the whole first tail, capped texels included, thrown away) and the hold at 3,824; with it at 136 and 2,020.
# ONE SESSION, 960x540 (the defect's measured size), Epic: 600 frames each with its status (the owed inputs and the
# release, frame by frame), then `rest <BOUND> held` (the GI at rest AND every reader held), a picture, 256 frames, a
# picture; then the lobe draw's seed 7919 (reflect.seedOffset: a new rest on a disjoint sample sequence), `rest <BOUND>
# held` and a picture. THE LAWS (mirror_room_holds.py says each in full):
#   (1) ONE RELEASE AT MOST over the session (the seed's rest owes nothing).
#   (2) THE RELEASE WITHIN ITS COUNTED BOUND (the decision file's): at most 2N + 300 + 8 + kFramesInFlight rest frames
#       after the first rest frame with no input owed - a texel takes at least one sample a frame, so 2N + 300 samples
#       come within 2N + 300 frames, the stop window's 8 frames close after them and the release reads the stop count
#       kFramesInFlight (3) frames late. 2N = 38: the hand-over length N is reflectRestLength (OgreRayQuery.cpp:306-307:
#       the gather's settle length, 19 frames). The owed inputs read are the cards' readers' (gi.cards.readersHoldOwed).
#   (3) THE HOLD WITHIN ITS COUNTED BOUND: the single tail ends when its last texel stops, at the latest at the count's
#       ceiling kReflectRestVCap = 65,535 samples, and an active texel takes at least the tier's k = 4 rays a frame
#       (GiQualityFacts::reflectRestRays at Epic, GiParams.h; OgreRayQuery.cpp kReflectRestRaysCap's note: the tail's rays
#       a texel never fall under k) - so the hold comes within ceil(65,535 / 4) + 8 + 3 = 16,395 rest frames of the
#       release; `rest` refuses past BOUND (the session's frames from its start), the release bound plus that.
#   (4) THE HOLD IS STILL: 0 codes move in the 256 frames after it (the GI's own picture, before the AA: `row aaDesktop 0`).
#       ITS CONTROL: the same exact-code comparison sees the two holds on disjoint sequences differ (px > 0).
#   THE RED-ONCE: piece 1 removed (owedStop) - the release comes after the whole first tail, past (2)'s bound.
#   PRINTED EVERY RUN, NOT JUDGED (the lead's ruling, 2026-12-10): the capped texels at the hold and the largest displayed
#   SE (restShownSeMax) - the tail's own law (capped 0, the displayed SE under one code) is the open red's, piece 2's - and
#   the two holds on disjoint sequences against each other.
# usage: mirror_room_holds.sh <jahlab> <work dir>
set -u
LAB=${1:?jahlab}; WD=${2:?work dir}
[ -n "${DISPLAY:-}" ] || { echo "FAIL: no DISPLAY (the rig's)"; exit 1; }
HERE=$(cd "$(dirname "$0")" && pwd)
rm -rf "$WD"; mkdir -p "$WD"
EARLY=600
TWO_N=38
RELEASE_SLACK=$((TWO_N + 300 + 8 + 3))
TAIL=$(((65535 + 3) / 4 + 8 + 3))
BOUND=$((EARLY + RELEASE_SLACK + TAIL))
{
    echo "routes gather reflection store"
    echo "row aaDesktop 0"
    python3 -I -c "import sys; n=int(sys.argv[1]); print('\n'.join(['frames 1', 'status early.jsonl'] * n))" "$EARLY"
    echo "rest $BOUND held"
    echo "status s.jsonl"
    echo "shot a1"
    echo "frames 256"
    echo "status s.jsonl"
    echo "shot a2"
    echo "arm reflect.seedOffset 7919"
    echo "rest $BOUND held"
    echo "status s.jsonl"
    echo "shot b1"
    echo "quit"
} > "$WD/run.lab"
"$LAB" --headless --no-stdin --size 960x540 --data-root "$WD/data" --env mirror-hold --script "$WD/run.lab" > "$WD/run.log" 2>&1
rc=$?
grep -E '^LAB REST' "$WD/run.log"
[ $rc -eq 0 ] || { echo "FAIL: jahlab exited $rc"; grep -E 'LAB (REFUSED|FAILED)|ERROR' "$WD/run.log" | head -5; tail -3 "$WD/run.log"; echo "rtreflect.mirror_room_holds: FAILED (1)"; exit 1; }
python3 -I "$HERE/mirror_room_holds.py" "$WD" "$RELEASE_SLACK" "$TAIL"
rc=$?
echo "rtreflect.mirror_room_holds: $([ $rc -eq 0 ] && echo PASSED || echo "FAILED (1)")"
exit $rc
