#!/usr/bin/env python3
"""source.one_lighting_model - ONE LIGHTING MODEL: THE PER-MATERIAL `brdf` SETTING IS GONE (MATERIAL-ENERGY-1 stage 2; the
owner, 2026-11-21; SPECS/LEGACY_FLAGS.md's `brdf` row).

The law, by construction: every PBS datablock the mirror drives is PbsBrdf::Default, because the engine sets it
EXPLICITLY in applyPbr - `db->setBrdf(Ogre::PbsBrdf::Default)`, once, the only setBrdf of irisgl's engine (Ogre's
constructor default can be DefaultHasDiffuseFresnel: OgreHlmsPbsDatablock.cpp:100) - and nothing of ours can ask for
another: no file of the Studio (src/, tests/, scenes/) or of irisgl's document, mirror, engine (src, include), lab and referee names
the setting - the word `brdf` (the document's field and row, the engine's PbrParams member, the scene-file and
scripting key, a sample's `brdf:`), its setter and getter (`setBrdf` / `getBrdf`, the engine's one call excepted), the
document's tables (`brdfNames`, `brdfEngineName`, `brdfSupportsClearCoat`, `BrdfName`), the engine's
(`brdfFromName`, `warnUnknownBrdfOnce`) or the picker's label `Shading BRDF`. Code, comments and strings alike: a
stale text pointing at a setting that is gone is the same defect. Forward-only: a scene or project that carries the
old key loads with it ignored (the document's setValue refuses the unknown name; document.property_rows holds it).
BESIDE IT, THE ONE UV SET (PHOTON-REBUILD P3): a ray's hit reads the mesh's uv set 0, so no material may ask for another. The
one call of setTextureUvSource is the test verb's (OgreMaterialTable.cpp materialSetterSchedules). The day an importer writes a
second set and a material names it, this reddens: the hit's reader and the case of gi.hit_reads_table are owed with that work.
Exempt: this file; a line marked `one_lighting_model: the guard` (a row that proves the key REFUSED must name it:
document.property_rows, script.commands); the ray-hit debug dump's column `brdf.r` (irisgl/lab/labsession.cpp: the BRDF
value of a hit, not the setting).

The control: fed one hit of each token, the lint reds on each, and on the engine's explicit call missing or doubled;
it passes the call itself and the words BRDF / JahBrdf (the lobe's own names).

Run: one_lighting_model.py <source-dir>
"""
import os
import re
import sys

TOKENS = [r"\bbrdf\b(?!\.r\b)", r"\b[sg]etBrdf\b", r"\bbrdfNames\b", r"\bbrdfEngineName\b", r"\bbrdfSupportsClearCoat\b",
          r"\bBrdfName\b", r"\bbrdfFromName\b", r"\bwarnUnknownBrdfOnce\b", r"Shading BRDF"]
PATTERN = re.compile("|".join(TOKENS))
THE_CALL = "db->setBrdf(Ogre::PbsBrdf::Default);"
CALL_FILE = "irisgl/engine/src/OgreMaterials.cpp"
STUDIO_DIRS = ["src", "tests", "scenes"]
MOVED_DIRS = ["irisgl/lab", "irisgl/referee"]   # jahlab and the referee's laws, read under src/ until WORKSPACE-CLEANUP 4B.4
IRISGL_DIRS = ["irisgl/tests", "irisgl/document", "irisgl/mirror", "irisgl/engine/src", "irisgl/engine/include"] + MOVED_DIRS
SKIP_DIRS = {"src/export/viewer/vendor"}
EXTS = (".cpp", ".h", ".hpp", ".js", ".py", ".txt", ".cmake", ".json", ".glsl")
EXEMPT = {"tests/hygiene/one_lighting_model.py"}
GUARD_MARK = "one_lighting_model: the guard"
UV_CALL = re.compile(r"\bsetTextureUvSource\s*\(")
UV_FILE = "irisgl/engine/src/OgreMaterialTable.cpp"
FAIL = []


def check(ok, what):
    print(("  ok: " if ok else "  FAIL: ") + what, flush=True)
    if not ok:
        FAIL.append(what)


def hits(files):
    """([(path, line, token)] of the setting's names, the count of the engine's explicit call) over `files` ({path: text})."""
    out, calls = [], 0
    for path in sorted(files):
        if path in EXEMPT:
            continue
        for n, line in enumerate(files[path].splitlines(), 1):
            if GUARD_MARK in line:
                continue
            if THE_CALL in line:
                if path == CALL_FILE:
                    calls += 1
                    line = line.replace(THE_CALL, "")
                else:
                    out.append((path, n, THE_CALL))
            for m in PATTERN.finditer(line):
                out.append((path, n, m.group(0)))
    return out, calls


def uv_calls(files):
    """[(path, line)] of every call that gives a map a uv set."""
    return [(p, n) for p in sorted(files) if p not in EXEMPT
            for n, line in enumerate(files[p].splitlines(), 1) if UV_CALL.search(line)]


def read_tree(src):
    files = {}
    for top in STUDIO_DIRS + IRISGL_DIRS:
        for d, subs, names in os.walk(os.path.join(src, top)):
            rel = os.path.relpath(d, src)
            subs[:] = [s for s in subs if os.path.join(rel, s) not in SKIP_DIRS]
            for nm in names:
                if nm.endswith(EXTS) and not nm.endswith((".min.js", ".iife.js")):
                    p = os.path.join(rel, nm)
                    with open(os.path.join(src, p), errors="replace") as f:
                        files[p] = f.read()
    return files


def control():
    ok_text = {CALL_FILE: "    " + THE_CALL + "\n// the fork's JahBrdf lobe; a BRDF\n",
               "irisgl/lab/labsession.cpp": 'fprintf(f, "c2hit(slot t brdf.r portal.r)");\n',
               "tests/x.cpp": 'refused("brdf");   // ' + GUARD_MARK + "\n"}
    h, calls = hits(ok_text)
    check(not h and calls == 1, "control: the engine's one call, the lobe's names, the debug column and a marked guard "
          "line pass (%s, %d call)"
          % (h, calls))
    for tok in ["pbr->brdf", "p.brdf = \"x\";", "m->setBrdf(1);", "db->getBrdf()", "PbrMaterial::brdfNames()",
                "brdfEngineName(i)", "brdfSupportsClearCoat(i)", "struct BrdfName {", "brdfFromName(n)",
                "warnUnknownBrdfOnce(n)", "\"Shading BRDF\"", "extra: { brdf: \"Default\" }"]:
        h, _ = hits({"src/x.cpp": tok + "\n"})
        check(len(h) >= 1, "control: a planted `%s` is caught (%d hit(s))" % (tok, len(h)))
    h, calls = hits({CALL_FILE: "x\n"})
    check(calls == 0, "control: the call missing reads 0 calls")
    h, calls = hits({CALL_FILE: THE_CALL + "\n" + THE_CALL + "\n"})
    check(calls == 2, "control: the call doubled reads 2 calls")
    h, _ = hits({"irisgl/engine/src/Other.cpp": THE_CALL + "\n"})
    check(len(h) >= 1, "control: the call in another file is a hit (%d)" % len(h))
    check(uv_calls({"irisgl/mirror/x.cpp": "db->setTextureUvSource(Ogre::PBSM_DIFFUSE, 1u);\n"}) == [("irisgl/mirror/x.cpp", 1)],
          "control: a planted setTextureUvSource is caught")


def main(src):
    control()
    files = read_tree(src)
    check(len(files) > 1000, "the walk read the tree (%d files)" % len(files))
    for top in MOVED_DIRS:   # THE WALK's CONTROL for the moved folders (the lead's ruling, 4B.4): each read at least one file
        n = sum(1 for p in files if p.startswith(top + "/"))
        check(n > 0, "the walk read %s (%d files)" % (top, n))
    h, calls = hits(files)
    check(not h, "no file names the deleted `brdf` setting (%d hit(s))%s"
          % (len(h), "".join("\n         %s:%d %s" % x for x in h[:40])))
    check(calls == 1, "the engine sets PbsBrdf::Default explicitly, once, in %s (%d call(s))" % (CALL_FILE, calls))
    uv = uv_calls(files)
    check(len(uv) == 1 and uv[0][0] == UV_FILE, "the test verb alone gives a map a uv set: a hit reads set 0 (%s)" % uv)
    print("source.one_lighting_model: %s" % ("PASSED" if not FAIL else "FAILED (%d)" % len(FAIL)), flush=True)
    return 1 if FAIL else 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(2)
    sys.exit(main(os.path.realpath(sys.argv[1])))
