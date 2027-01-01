#!/usr/bin/env python3
# source.reflect_one_emission — THE REFLECTION's NEE AND ITS BRDF DRAW SPLIT ONE EMISSION, AND NO SAMPLE IS CLAMPED
# (REFLECT-ESTIMATOR-1 rulings 11' and 11''; the final read's F1 at 10755b552).
#
# WHY A SOURCE ROW: the pair's card route and its pane route have their card row (rtreflect.nee_pane_pair); the DECODE
# route - a record's hit, shaded by HlmsAtom's visibility-buffer decode - has no fixture that reaches a decode-answered
# emitter (a rigged emitter; the lead's YELLOW finding at 1.9), so its law is guarded here by the code's identity: the
# emission the pair splits is jahHitMaterial's on both strategies, and nothing clamps the sum.
# THE LAW, comments stripped (webgpu_census.strip, the one stripper), over irisgl/engine:
#   (1) rq_reflect.comp's combination adds the NEE part and the BRDF share unclamped (`traced = traced + corrB +
#       neePart;`), never `max( traced + corrB + neePart`;
#   (2) rq_hit_composite.comp's record write-back stores `gain * fogged + delta` (and the run's `was.xyz + weight * gain *
#       fogged + delta`) unclamped - no `max(` around either;
#   (3) a card-answered hit's emitted part is swapped for the material's (`jahNeeEmission( ... ) - jahHitStoreCardFlat`);
#   (4) a RECORD's emission: rq_reflect.comp sets recEmission only from jahHitMaterial's emissive and writes
#       s.recEmission into both record writes; jah_rq_hit_record.glsl's kJahHitMaterialEmissionBit is 1u << 30u and
#       jahHitWrite ORs it from `materialEmission`; HlmsAtom (Atom's 800.Atom_piece_ps.any) reads 0x40000000u into
#       atomHitMaterialEmission and defines custom_ps_emissive taking the decode's own emissive back out under it.
#   (5) every term of a record's delta carries its throughput (the composite adds the delta as it is): each `recDelta +=`
#       names neeThroughB, corrB is formed with it, the NEE part with its own ray's neeThrough.
#   (6) THE NEW PHOTON's reflection (rq_photon_reflect.comp, jah_photon_hit.glsl): the two weights are the balance heuristic's over one
#       pair of densities, q / ( q + beside ) on the lobe's ray and / ( there + pdf ) on the light sampling's; the hit's emission is its
#       material's x that share, written once, first, and no other term of the hit reads it into light; the sampling's ray returns with it
#       alone; no part is clamped from above. (At the switch-over this clause is the row: (1) to (5) go with their files.)
# A NEGATIVE CONTROL runs first: the shipped texts with the write-back's clamp restored, with the record bit dropped and
# with a delta term's throughput dropped - each red. RED ONCE (spikes/reflect-estimator-1/red-once/source.reflect_one_emission.txt): the clamp restored in the tree.
# usage: reflect_one_emission.py <source root>
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from webgpu_census import strip  # noqa: E402

ENG = os.path.join("irisgl", "engine")
FILES = {
    "reflect": "src/rayquery/rq_reflect.comp",
    "composite": "src/rayquery/rq_hit_composite.comp",
    "record": "src/rayquery/include/jah_rq_hit_record.glsl",
    "atom": "media/Hlms/Atom/Any/800.Atom_piece_ps.any",
    "photon": "src/rayquery/photon/rq_photon_reflect.comp",
    "photon_hit": "src/rayquery/photon/include/jah_photon_hit.glsl",
}


def flat(t):
    return re.sub(r"\s+", " ", t)


def judge(texts):
    """faults over {key: stripped, whitespace-flattened text}"""
    bad = []
    r, c, h, a = texts["reflect"], texts["composite"], texts["record"], texts["atom"]
    if "traced = traced + corrB + neePart;" not in r:
        bad.append("(1) rq_reflect.comp: the combination 'traced = traced + corrB + neePart;' is gone")
    if re.search(r"max\( ?traced \+ corrB \+ neePart", r):
        bad.append("(1) rq_reflect.comp: the combination is clamped (max( traced + corrB + neePart ...))")
    if re.search(r"max\( ?(was\.xyz \+ weight \* )?gain \* fogged \+ delta", c):
        bad.append("(2) rq_hit_composite.comp: the record write-back's sum is clamped (max( ... gain * fogged + delta ...))")
    if "gain * fogged + delta" not in c or "was.xyz + weight * gain * fogged + delta" not in c:
        bad.append("(2) rq_hit_composite.comp: the record write-back's unclamped sums are not found")
    if not re.search(r"jahNeeEmission\( reflectFootprint\( lobeAlpha, t \) \) - jahHitStoreCardFlat", r):
        bad.append("(3) rq_reflect.comp: the card hit's emitted part is not swapped for the material's")
    m = re.search(r"if\( jahHitMaterial\( reflectFootprint\( lobeAlpha, t \), eAlbedo, eEmissive, eRough, eMetal \)[^{]*\{"
                  r"[^}]*recEmissionE = clamp\( eEmissive[^}]*recEmission = true;", r)
    if not m:
        bad.append("(4) rq_reflect.comp: recEmission is not set from jahHitMaterial's emissive alone")
    if len(re.findall(r"s\.recTraced, s\.recEmission, s\.areaVis", r)) != 2:
        bad.append("(4) rq_reflect.comp: s.recEmission is not written into both record writes")
    if "const uint kJahHitMaterialEmissionBit = 1u << 30u;" not in h or \
            "( materialEmission ? kJahHitMaterialEmissionBit : 0u )" not in h:
        bad.append("(4) jah_rq_hit_record.glsl: the record's bit 30 is not kJahHitMaterialEmissionBit from materialEmission")
    # (5) EVERY TERM OF A RECORD's DELTA CARRIES ITS THROUGHPUT (the re-read of a2ed369aa: the composite adds the delta as it
    #     is - rq_hit_composite.comp - so each part brings its own): every `recDelta +=` names neeThroughB, corrB is
    #     formed with neeThroughB, neePart with the NEE's own neeThrough
    adds = re.findall(r"recDelta \+= [^;]*;", r)
    if not adds or any("neeThroughB" not in x for x in adds):
        bad.append("(5) rq_reflect.comp: a term added to recDelta carries no throughput: %s" %
                   [x for x in adds if "neeThroughB" not in x])
    if len(re.findall(r"corrB = -gainB \* \( 1\.0 - vb \) \* neeThroughB", r)) != 2:
        bad.append("(5) rq_reflect.comp: corrB is not formed with neeThroughB (its two forms)")
    if not re.search(r"neePart = \( 1\.0 - neeVouch \) \* neeThrough \*", r):
        bad.append("(5) rq_reflect.comp: the NEE part does not carry its own ray's throughput")
    if "atomHitMaterialEmission = ( atomIds.x & 0x40000000u ) != 0u;" not in a:
        bad.append("(4) 800.Atom_piece_ps.any: the decode does not read the record's bit 30")
    if not re.search(r"@piece\( custom_ps_emissive \).*?if\( atomHitMaterialEmission \).*?finalColour -= emissiveCol\.xyz;"
                     r".*?finalColour -= midf3_c\( material\.emissive\.xyz \);", a):
        bad.append("(4) 800.Atom_piece_ps.any: custom_ps_emissive does not take the decode's emissive out under the bit")
    p, q = texts["photon"], texts["photon_hit"]
    for what, text in (("the lobe's weight", "photonEmitShare = twice ? 1.0 : q / max( q + pick.beside, 1e-9 );"),
                       ("the sampling's weight", "toward / ( ( twice ? 0.0 : there ) + pick.pdf )"),
                       ("the sampling's own share", "photonEmitAlone = k == 1; photonEmitShare = k == 1 ? 1.0 : photonEmitShare;"),
                       ("the sum", "mean += outerProduct( finite3( light ) ? max( light, vec3( 0.0 ) ) : vec3( 0.0 ), weight );")):
        if p.count(text) != 1:
            bad.append("(6) rq_photon_reflect.comp: %s is not '%s', once" % (what, text))
    body = q[q.find("bool photonReflectedRadiance("):]
    if len(re.findall(r"light \+?= [^;]*emissive[^;]*;", body)) != 1 or "light = hit.m.emissive * photonEmitShare; if( photonEmitAlone ||" not in body:
        bad.append("(6) jah_photon_hit.glsl: a reflection's hit does not give its material's emission x photonEmitShare once, and alone to the sampling")
    return bad


def load(root):
    out = {}
    for k, rel in FILES.items():
        with open(os.path.join(root, ENG, rel), encoding="utf-8", errors="replace") as fh:
            out[k] = flat(strip(fh.read()))
    return out


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else "."
    fails = 0
    texts = load(root)
    # THE NEGATIVE CONTROL: the shipped texts with the clamp restored, and with the record bit dropped - each red
    restored = dict(texts, composite=texts["composite"].replace("vec4( gain * fogged + delta,",
                                                                    "vec4( max( gain * fogged + delta, vec3( 0.0 ) ),"))
    dropped = dict(texts, record=texts["record"].replace("( materialEmission ? kJahHitMaterialEmissionBit : 0u )", "0u"))
    lost = dict(texts, reflect=texts["reflect"].replace("( blend ? 1.0 - blendVouch : 1.0 ) * neeThroughB * recLobe",
                                                        "( blend ? 1.0 - blendVouch : 1.0 ) * recLobe"))
    whole = dict(texts, photon_hit=texts["photon_hit"].replace("light = hit.m.emissive * photonEmitShare;", "light = hit.m.emissive;"))
    one = dict(texts, photon=texts["photon"].replace("( ( twice ? 0.0 : there ) + pick.pdf )", "( pick.pdf )"))
    for what, t in (("a hit of the new Photon's emits whole", whole), ("the new Photon's light sampling unweighted", one), ("the write-back's clamp restored", restored), ("the record bit dropped", dropped),
                    ("a delta term's throughput dropped", lost)):
        ok = bool(judge(t))
        print(("  ok: " if ok else "  FAIL: ") + "the negative control - %s is red" % what, flush=True)
        fails += 0 if ok else 1
    bad = judge(texts)
    for b in bad:
        print("  FAIL: " + b, flush=True)
    if not bad:
        print("  ok: one emission on both strategies, no clamp (rq_reflect.comp, rq_hit_composite.comp, the record's bit "
              "30, the decode's custom_ps_emissive; rq_photon_reflect.comp, jah_photon_hit.glsl)", flush=True)
    fails += len(bad)
    print("source.reflect_one_emission: %s" % ("PASSED" if fails == 0 else "FAILED (%d)" % fails), flush=True)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
