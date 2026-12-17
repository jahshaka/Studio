#!/usr/bin/env python3
"""source.reference_independent - THE REFERENCE SHARES NO PART OF THE ESTIMATOR IT JUDGES (PHOTON-REBUILD S0 a3;
SPECS/team/architect/DESIGN-photon-S0.md § 1 "WHAT IT MUST NOT INCLUDE").

The reference (irisgl/engine/src/rayquery/rq_reference.comp) is the referee of Photon's estimates; a referee that shares
the fault it is there to catch passes it. It shares DEFINITIONS only - the ray seam, the engine's one bounded ray loop,
the raster's geometry rows, the fork's BRDF text and its table, the sky's own text - and no store, no hit shading, no
light selection, no alpha table.

THE LAWS (over the kernel's comment-stripped text, and the closure of what it includes under src/rayquery/include):
  (1) its #include lines are EXACTLY jah_rq.glsl, jah_rq_alpha.glsl, jah_fork_brdf.glsl, jah_spec_albedo.glsl (those
      two generated at build time from the fork's JahBrdf and JahSpecularAlbedo pieces: they include nothing), its
      own jah_ref_random.glsl (its random numbers, S0 a4: includes nothing) and jah_atmosphere.glsl (the sky's own
      text, the one copy the sky pass is made from, S0 a4 (4): includes nothing);
  (2) jah_rq_alpha.glsl - the one legal ray loop and ray init (source.ray_loops_bounded) - WITHOUT ITS TABLE: the kernel
      defines JAH_ALPHA_TABLE as the literal uvec2( 0u ) before it, walks NONE of its JAH_RQ_PROCEED forms (the opaque
      one included: a cut-out's candidates must reach the kernel) and asks no JAH_RQ_FLAGS_OPAQUE, never calls
      jahAlphaSolid, and confirms candidates through its OWN loop alone: a #define JAH_REF_PROCEED over JAH_RQ_LOOP_BEGIN_
      whose test is its own refSolid (S0 a4 (3): the real alpha texture at the candidate's uv);
  (3) nothing the closure of its includes reaches is Photon's: no jah_rq_hit*, jah_rq_card*, jah_card_*, jah_voxel_*,
      jah_field_*, jah_probe_*, jah_reflect_*, jah_ray_set, jah_gather_*, jah_rq_emitters.
A NEGATIVE CONTROL runs first on toy kernels: a forbidden include, a table defined, the alpha-testing loop, a reached
forbidden file (each red) and the lawful shape (green).

usage: reference_independent.py <source root>"""
import os
import re
import shutil
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from webgpu_census import strip  # noqa: E402  (the one comment stripper)

KERNEL = os.path.join("irisgl", "engine", "src", "rayquery", "rq_reference.comp")
INCLUDES = os.path.join("irisgl", "engine", "src", "rayquery", "include")
ALLOWED = {"jah_rq.glsl", "jah_rq_alpha.glsl", "jah_fork_brdf.glsl", "jah_spec_albedo.glsl", "jah_ref_random.glsl",
           "jah_atmosphere.glsl"}
FORBIDDEN = re.compile(r"^(jah_rq_hit|jah_rq_card|jah_card_|jah_voxel_|jah_field_|jah_probe_|jah_reflect_|jah_ray_set|"
                       r"jah_gather_|jah_rq_emitters)")
INCLUDE = re.compile(r'#\s*include\s+"([^"]+)"')
TABLE = re.compile(r"#\s*define\s+JAH_ALPHA_TABLE\s+uvec2\s*\(\s*0u?\s*\)")
LOOPS = re.compile(r"\bJAH_RQ_PROCEED(?:_TRANSMIT|_PANES|_PAST_PANES|_OPAQUE|_CROSSINGS|_FRONT)?\s*\(")
OWN = re.compile(r"#\s*define\s+JAH_REF_PROCEED\s*\(\s*q\s*,\s*cut\s*\)((?:[^\n]*\\\n)*[^\n]*)")


def read(path):
    with open(path, encoding="utf-8", errors="replace") as fh:
        return fh.read()


def check(root):
    bad = []
    path = os.path.join(root, KERNEL)
    if not os.path.isfile(path):
        return ["no kernel at %s" % KERNEL]
    text = strip(read(path))
    incs = INCLUDE.findall(text)
    if set(incs) != ALLOWED:
        bad.append("(1) the includes %s, wanted exactly %s" % (sorted(set(incs)), sorted(ALLOWED)))
    t = TABLE.search(text)
    a = text.find('"jah_rq_alpha.glsl"')
    if not t or a < 0 or t.start() > a:
        bad.append("(2) JAH_ALPHA_TABLE is not the literal uvec2( 0u ) defined before jah_rq_alpha.glsl")
    if len(re.findall(r"#\s*define\s+JAH_ALPHA_TABLE\b", text)) != 1:
        bad.append("(2) JAH_ALPHA_TABLE defined other than once")
    if LOOPS.search(text):
        bad.append("(2) an engine loop form (%s) - the reference walks its own JAH_REF_PROCEED alone" % LOOPS.search(text).group(0))
    if re.search(r"\bJAH_RQ_FLAGS_OPAQUE\b", text):
        bad.append("(2) JAH_RQ_FLAGS_OPAQUE asked - a cut-out's candidates would never reach the reference's test")
    own = OWN.search(text)
    if not own or not re.search(r"\bJAH_RQ_LOOP_BEGIN_\s*\(\s*q\s*,\s*cut\s*\)", own.group(1)) \
            or not re.search(r"\brefSolid\s*\(", own.group(1)) or "JAH_RQ_LOOP_END_" not in own.group(1):
        bad.append("(2) no #define JAH_REF_PROCEED( q, cut ) over JAH_RQ_LOOP_BEGIN_ / _END_ confirming by refSolid")
    if re.search(r"\bjahAlphaSolid\s*\(", text):
        bad.append("(2) jahAlphaSolid called - the alpha table is read")
    # (3) the closure, by name, through the include directory (a generated file reaches nothing)
    seen, todo = set(), list(incs)
    while todo:
        name = todo.pop()
        if name in seen:
            continue
        seen.add(name)
        if FORBIDDEN.match(os.path.basename(name)):
            bad.append("(3) the closure reaches %s - Photon's" % name)
        p = os.path.join(root, INCLUDES, name)
        if os.path.isfile(p):
            todo.extend(INCLUDE.findall(strip(read(p))))
    return bad


def self_test():
    ok = True
    lawful = ('#include "jah_rq.glsl"\n#define JAH_ALPHA_TABLE uvec2( 0u )\n#include "jah_rq_alpha.glsl"\n'
              '#include "jah_fork_brdf.glsl"\n#include "jah_spec_albedo.glsl"\n#include "jah_ref_random.glsl"\n'
              '#include "jah_atmosphere.glsl"\n'
              '#define JAH_REF_PROCEED( q, cut ) \\\n JAH_RQ_LOOP_BEGIN_( q, cut ) \\\n'
              '  if( refSolid( 0u ) ) jahRqConfirm( q ); \\\n JAH_RQ_LOOP_END_\n'
              'void f() { bool cut; JAH_REF_PROCEED( q, cut ) }\n')
    arms = [
        ("the lawful shape", lawful, {}, None),
        ("a forbidden include", lawful + '#include "jah_rq_hit_direct.glsl"\n', {}, "(1)"),
        ("a table defined", lawful.replace("uvec2( 0u )", "p.alpha.xy"), {}, "(2)"),
        ("the alpha-testing loop", lawful + "void g() { bool c; JAH_RQ_PROCEED( q, c ) }\n", {}, "(2)"),
        ("the opaque loop", lawful + "void g() { bool c; JAH_RQ_PROCEED_OPAQUE( q, c ) }\n", {}, "(2)"),
        ("the opaque flag", lawful + "uint g() { return JAH_RQ_FLAGS_OPAQUE; }\n", {}, "(2)"),
        ("the own loop confirming by the table", lawful.replace("refSolid( 0u )", "jahAlphaSolid( 0u )"), {}, "(2)"),
        ("a reached forbidden file", lawful, {"jah_rq_alpha.glsl": '#include "jah_voxel_ray.glsl"\n'}, "(3)"),
        ("a forbidden include inside a comment is no include", lawful + '// #include "jah_rq_card.glsl"\n', {}, None),
    ]
    for what, kernel, incs, want in arms:
        d = tempfile.mkdtemp(prefix="refind-")
        try:
            os.makedirs(os.path.join(d, INCLUDES))
            with open(os.path.join(d, KERNEL), "w") as fh:
                fh.write(kernel)
            for n, body in incs.items():
                with open(os.path.join(d, INCLUDES, n), "w") as fh:
                    fh.write(body)
            bad = check(d)
            good = (not bad) if want is None else any(b.startswith(want) for b in bad)
            print("  %s: the control %s - %s" % ("ok" if good else "FAIL", what, "; ".join(bad) or "green"))
            ok = ok and good
        finally:
            shutil.rmtree(d)
    return ok


def main():
    if len(sys.argv) != 2:
        print("usage: reference_independent.py <source root>")
        print("source.reference_independent: FAILED (1)")
        return 2
    fails = 0 if self_test() else 1
    bad = check(sys.argv[1])
    for b in bad:
        print("  FAIL: " + b)
    if not bad:
        print("  ok: rq_reference.comp includes exactly %s, the alpha file without its table, its one loop its own "
              "candidate test, and its closure reaches nothing of Photon's" % ", ".join(sorted(ALLOWED)))
    fails += len(bad)
    sys.stdout.flush()
    print("source.reference_independent: " + ("PASSED" if not fails else "FAILED (%d)" % fails))
    return 0 if not fails else 1


if __name__ == "__main__":
    sys.exit(main())
