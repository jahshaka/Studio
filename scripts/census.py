#!/usr/bin/env python3
"""scripts/census.py - THE ESTIMATOR CENSUS (PHOTON-REBUILD's exit law E1: no quantity has more than one answer; S0 (d);
the lead repo's SPECS/PHOTON_REBUILD_SPEC.md § 2 and SPECS/team/architect/DESIGN-photon-S0.md § 4).

THE TAG, in a COMMENT (so it changes no generated code: glslang drops a comment, and no tag sits in a staged media file,
whose bytes the warm-up's key hashes - scripts/warm-app-cache.sh "THE KEY"):
    JAH_ESTIMATE( <quantity>, <name> ) [covers <media file>[, <media file>...]]
at every function or kernel whose value a product path can SHOW for a quantity; a file in the census's scope that
estimates nothing carries
    JAH_NOT_ESTIMATE( <reason> ) [covers ...]
`covers` names STAGED files whose kernel or piece the tagged host function runs - paths under irisgl/engine/media, a
GENERATED piece (irisgl/engine/CMakeLists.txt's -DPIECE rules: src files concatenated into staged media) by its staged
path, or `src/...` for one of such a piece's inputs: a staged byte is tagged at its host, never in itself (a tag there
is RED). THE QUANTITIES are the lines of the ceiling file
(tests/hygiene/estimator_census.txt: `<quantity> <count>`), the one list; a tag of another quantity is RED.

THE COUNT: per quantity, the DISTINCT names tagged for it (one estimator tagged at two sites counts once).
    LAW census.<quantity> <n> x
    LAW census.excess <sum of max(n - 1, 0)> x        (E1 holds at excess 0)
THE COMPLETENESS (so an untagged estimator cannot hide): every engine shader (irisgl/engine src/ .comp/.glsl, media/
.glsl/.any) that INCLUDES THE RAY SEAM (jah_rq.glsl, through any chain of #include: the only way to trace,
source.ray_seam) or NAMES A STORE (the pixel's pass textures - the registers of kExtraPassSlots, read from OgreFog.cpp's
table -, the cards' layers, the voxel cascades' volumes, the field's atlases: STORES below) carries a tag or an exemption
itself, or (staged media) is covered by one. A file in scope with neither: UNTAGGED, RED.
THE READING IS CHECKED (ray_seam.py's way): each scope reads at least its FLOOR of files (a wrong path reads nothing and
would pass); lowered in the same commit only when the files really went.

--check: each count EQUALS its ceiling (over: a new estimator of a quantity - RED; under: lower its line in the same
commit, so the numbers only FALL - RED until it is lowered), no UNTAGGED, no unknown quantity, no tag outside a comment, no
cover of a missing or non-staged file, every scope at its floor. Last line `source.estimator_census: PASSED|FAILED (<n>)`.
The self-test runs first under --check, always: a fake tree fed each violation must red, and its clean form pass.
usage: census.py <source-root> [--check]
"""
import os
import re
import shutil
import sys
import tempfile

ENGINE = 'irisgl/engine'
MEDIA = ENGINE + '/media'
CEILINGS = 'tests/hygiene/estimator_census.txt'
FOG = ENGINE + '/src/OgreFog.cpp'
SEAM = 'jah_rq.glsl'
SHADER_SRC = ('.comp', '.glsl')
SHADER_MEDIA = ('.glsl', '.any')
TAGGED = ('.comp', '.glsl', '.any', '.cpp', '.h')
# THE FLOORS: the files each scope read at irisgl 11cc29ac7 (PHOTON-S0B d): the seam's includers, the store's readers,
# the files the tags are read from, the generated pieces irisgl/engine/CMakeLists.txt stages.
FLOORS = {'seam': 24, 'store': 32, 'read': 430, 'generated': 20}
# THE STORES (beside kExtraPassSlots' registers): the names their readers declare them by (rq side and media side).
STORES = [
    ('cards', r'\bjahCard\w*Layer\b|\bcard(?:Radiance|Indirect|Gather|Flat|Emissive|SunVis|MoverVis|Albedo|Normal|'
              r'Specular|ShadowRough|Open|Depth)\b'),
    ('voxels', r'\bvoxel(?:Half|HalfDirect|X|Y|Z|CovP|CovN|PosP|PosN|DirX|DirY|DirZ)\b|\bvctProbe\w*\b|\bhalfStore\w*\b|'
               r'\blightVoxel\b'),
    ('field', r'\bfield(?:Irrad|Irradiance|Depth)\b|\bifd(?:Colour|Depth|Tex)\b|\birradianceField\w*\b'),
]
SLOT = re.compile(r'\{\s*"jah_\w+"\s*,\s*"(\w+)"\s*\}')
TAG = re.compile(r'JAH_ESTIMATE\(\s*([^,()\s]+)\s*,\s*([^,()\s]+)\s*\)([^\n]*)')
NOT = re.compile(r'JAH_NOT_ESTIMATE\(\s*([^()\n]+?)\s*\)([^\n]*)')
ENGINE_CMAKE = ENGINE + '/CMakeLists.txt'
GEN_BLOCK = re.compile(r'-DPIECE=\w+(.*?)-P\s', re.S)
GEN_OUT = re.compile(r'-DOUT=\$\{JAHSHAKA_MEDIA_DIR\}/(\S+)')
GEN_IN = re.compile(r'-DIN\d+=\$\{(\w+)\}/(\S+)')
GEN_VARS = {'JAH_VOXEL_READER_INCLUDE': ENGINE + '/src/rayquery/include', 'CMAKE_CURRENT_SOURCE_DIR': ENGINE}
COVERS = re.compile(r'^\s*covers\s+([\w./-]+(?:\s*,\s*[\w./-]+)*)')
INCLUDE = re.compile(r'#\s*include\s+"([^"]+)"')
QNAME = re.compile(r'^[a-z][a-z_]*(?:\.[a-z][a-z_]*)+$')
NAME = re.compile(r'^[A-Za-z0-9_]+$')

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tests', 'hygiene'))
from webgpu_census import strip  # noqa: E402  (the one comment stripper)


def walk(root, base, suffixes):
    out = []
    for d, dirs, files in os.walk(os.path.join(root, base)):
        dirs.sort()
        for f in sorted(files):
            if f.endswith(suffixes):
                out.append(os.path.relpath(os.path.join(d, f), root))
    return out


def read(root, rel):
    with open(os.path.join(root, rel), encoding='utf-8', errors='replace') as f:
        return f.read()


def census(root):
    """{counts, estimators, untagged, errors, scopes, quantities, ceilings}"""
    errors = []
    ceilings = {}
    for n, line in enumerate(read(root, CEILINGS).splitlines(), 1):
        line = line.split('#', 1)[0].strip()
        if not line:
            continue
        parts = line.split()
        if len(parts) != 2 or not QNAME.match(parts[0]) or not parts[1].isdigit():
            errors.append('%s:%d: not `<quantity> <count>`: %s' % (CEILINGS, n, line))
            continue
        ceilings[parts[0]] = int(parts[1])
    slots = SLOT.findall(read(root, FOG))
    if not slots:
        errors.append('%s: no kExtraPassSlots row read' % FOG)
    store = re.compile('|'.join([r'\b(?:%s)\b' % '|'.join(map(re.escape, slots))] + [rx for _, rx in STORES])
                       if slots else '|'.join(rx for _, rx in STORES))

    shaders = walk(root, ENGINE + '/src', SHADER_SRC) + walk(root, MEDIA, SHADER_MEDIA)
    text = {p: read(root, p) for p in shaders}
    code = {p: strip(t) for p, t in text.items()}
    by_base = {}
    for p in shaders:
        if p.startswith(ENGINE + '/src/'):
            by_base.setdefault(os.path.basename(p), []).append(p)
    includes = {p: [os.path.basename(x) for x in INCLUDE.findall(code[p])] for p in shaders}
    seam = set()
    grew = True
    while grew:   # the transitive includers of the seam
        grew = False
        for p, inc in includes.items():
            if p in seam or os.path.basename(p) == SEAM:
                continue
            if SEAM in inc or any(q in seam for b in inc for q in by_base.get(b, [])):
                seam.add(p)
                grew = True
    stored = {p for p in shaders if store.search(code[p])}

    # THE GENERATED PIECES: irisgl/engine/CMakeLists.txt concatenates src files into staged media (-DPIECE ... -DOUT=
    # ${JAHSHAKA_MEDIA_DIR}/<file> -DIN<k>=<var>/<file> ... -P): each is a staged file of its own (in scope by its inputs:
    # one of them the seam or a seam includer, or their text naming a store), and its INPUTS' bytes are staged too - so
    # an input carries no tag (the warm-up's key would move): it is covered from its host (`covers src/...`).
    generated, inputs = {}, set()
    for block in GEN_BLOCK.findall(read(root, ENGINE_CMAKE)):
        out = GEN_OUT.search(block)
        ins = []
        for var, rel in GEN_IN.findall(block):
            if var not in GEN_VARS:
                errors.append('%s: a generated piece input under ${%s}, which the census cannot resolve' % (ENGINE_CMAKE, var))
                continue
            ins.append(GEN_VARS[var] + '/' + rel)
        if not out:
            errors.append('%s: a generated piece with no -DOUT=${JAHSHAKA_MEDIA_DIR}/...' % ENGINE_CMAKE)
            continue
        g = MEDIA + '/' + out.group(1)
        generated[g] = ins
        inputs.update(i for i in ins if i.startswith(ENGINE + '/src/'))
        body = ''.join(code.get(i, '') for i in ins)
        if any(os.path.basename(i) == SEAM or i in seam for i in ins):
            seam.add(g)
        if store.search(body):
            stored.add(g)

    # THE TAGS: every tagged-kind file of irisgl/engine's src, include and media.
    tagged_files = []
    for base in ('src', 'include', 'media'):
        tagged_files += walk(root, ENGINE + '/' + base, TAGGED)
    estimators = {}       # (quantity, name) -> [site]
    marked = set()        # files carrying a tag or an exemption
    covered = {}          # media file -> [site]
    for p in tagged_files:
        t = text[p] if p in text else read(root, p)
        if 'JAH_ESTIMATE' not in t and 'JAH_NOT_ESTIMATE' not in t:
            continue
        c = code[p] if p in code else strip(t)
        lines, clines = t.split('\n'), c.split('\n')
        for i, line in enumerate(lines):
            hits = [(m, True) for m in TAG.finditer(line)] + [(m, False) for m in NOT.finditer(line)]
            if not hits:
                continue
            site = '%s:%d' % (p, i + 1)
            if 'JAH_ESTIMATE' in clines[i] or 'JAH_NOT_ESTIMATE' in clines[i]:
                errors.append('%s: a tag outside a comment (a tag is a comment: it must change no generated code)' % site)
                continue
            if p in inputs or p.startswith(MEDIA + '/'):
                errors.append('%s: a tag in staged bytes (a generated piece\'s input or a media file: the warm-up\'s key '
                              'would move) - tag it at its host with `covers`' % site)
                continue
            for m, is_tag in hits:
                rest = m.group(3) if is_tag else m.group(2)
                if is_tag:
                    q, name = m.group(1), m.group(2)
                    if q not in ceilings:
                        errors.append('%s: JAH_ESTIMATE of an unknown quantity `%s` (the list: %s)' % (site, q, CEILINGS))
                        continue
                    if not NAME.match(name):
                        errors.append('%s: an estimator name is one token: `%s`' % (site, name))
                        continue
                    estimators.setdefault((q, name), []).append(site)
                marked.add(p)
                cm = COVERS.match(rest)
                for f in ([x.strip() for x in cm.group(1).split(',')] if cm else []):
                    if f.startswith('src/'):   # a generated piece's input, staged inside it
                        target = ENGINE + '/' + f
                        if target not in inputs:
                            errors.append('%s: covers `%s`, which is no generated piece\'s input: tag it in its own '
                                          'bytes' % (site, f))
                            continue
                    else:
                        target = MEDIA + '/' + f
                        if target not in generated and not os.path.isfile(os.path.join(root, target)):
                            errors.append('%s: covers `%s`, no file %s and no generated piece' % (site, f, target))
                            continue
                    covered.setdefault(target, []).append(site)
    untagged = []
    for p in sorted(seam | stored):
        if p in marked or ((p.startswith(MEDIA + '/') or p in inputs) and p in covered):
            continue
        why = ' and '.join(w for w, s in (('includes the ray seam', seam), ('names a store', stored)) if p in s)
        untagged.append((p, why))
    counts = {q: len({n for (qq, n) in estimators if qq == q}) for q in ceilings}
    return {'counts': counts, 'estimators': estimators, 'untagged': untagged, 'errors': errors,
            'scopes': {'seam': len(seam), 'store': len(stored), 'read': len(tagged_files), 'generated': len(generated)},
            'ceilings': ceilings}


def report(r, check, floors):
    fails = list(r['errors'])
    for (q, n), sites in sorted(r['estimators'].items()):
        print('ESTIMATE %s %s %s' % (q, n, ', '.join(sites)))
    for p, why in r['untagged']:
        print('UNTAGGED %s: %s, and carries no JAH_ESTIMATE / JAH_NOT_ESTIMATE (nor a cover, for staged media)' % (p, why))
        fails.append('untagged ' + p)
    for e in r['errors']:
        print('RED ' + e)
    for k, v in sorted(r['scopes'].items()):
        print('SCOPE %s %d files (floor %d)' % (k, v, floors[k]))
        if v < floors[k]:
            fails.append('scope %s read %d files, under its floor %d' % (k, v, floors[k]))
            print('RED scope %s read %d files, under its floor %d: a wrong path reads nothing' % (k, v, floors[k]))
    excess = 0
    for q in r['ceilings']:
        n = r['counts'][q]
        excess += max(n - 1, 0)
        print('LAW census.%s %d x%s' % (q, n, (' <= %d' % r['ceilings'][q]) if check else ''))
        if check and n > r['ceilings'][q]:
            fails.append('census.%s %d over its ceiling %d: a new estimator of %s' % (q, n, r['ceilings'][q], q))
            print('RED census.%s %d > its ceiling %d: a NEW estimator of %s' % (q, n, r['ceilings'][q], q))
        elif check and n < r['ceilings'][q]:
            fails.append('census.%s %d under its ceiling %d: lower its line' % (q, n, r['ceilings'][q]))
            print('RED census.%s %d < its ceiling %d: an estimator went - lower its line in %s in the same commit'
                  % (q, n, r['ceilings'][q], CEILINGS))
    print('LAW census.excess %d x' % excess)
    sys.stdout.flush()
    return fails


# ---- the self-test ----------------------------------------------------------------------------------------------------
FAKE = {
    CEILINGS: '# quantity ceiling\npixel.diffuse 2\ncard.direct 1\n',
    FOG: 'constexpr ExtraPassSlot kExtraPassSlots[] = {\n    { "jah_probe_gather", "jahProbeIrradiance" },\n};\n',
    ENGINE + '/src/rayquery/include/jah_rq.glsl': '#define JAH_RQ 1\n',
    ENGINE + '/src/rayquery/include/jah_trace.glsl': '// JAH_NOT_ESTIMATE( a helper: the trace call )\n#include "jah_rq.glsl"\n',
    ENGINE + '/src/rayquery/rq_a.comp': '// JAH_ESTIMATE( pixel.diffuse, probes )\n#include "jah_trace.glsl"\n',
    ENGINE + '/src/rayquery/rq_b.comp': '/* JAH_ESTIMATE( pixel.diffuse, fallback ) */\n#include "jah_rq.glsl"\n',
    ENGINE + '/src/rayquery/rq_c.comp': 'uniform sampler2D jahProbeIrradiance; // JAH_NOT_ESTIMATE( reads it to show it )\n',
    MEDIA + '/Hlms/Card_cs.glsl': 'uniform texture2D cardRadiance;\n',
    ENGINE + '/src/OgreCard.cpp': '// JAH_ESTIMATE( card.direct, card_light ) covers Hlms/Card_cs.glsl\nvoid relight() {}\n',
    ENGINE_CMAKE: 'add_custom_command(\n    COMMAND ${CMAKE_COMMAND} -DPIECE=Lamp -DOUT=${JAHSHAKA_MEDIA_DIR}/Hlms/Lamp_piece_ps.any\n'
                  '            -DIN0=${JAH_VOXEL_READER_INCLUDE}/jah_rq.glsl\n'
                  '            -DIN1=${JAH_VOXEL_READER_INCLUDE}/jah_lamp.glsl\n            -P "${WRAP}")\n',
    ENGINE + '/src/rayquery/include/jah_lamp.glsl': '#include "jah_rq.glsl"\nvoid lamp() {}\n',
    ENGINE + '/src/OgreLamp.cpp': '// JAH_NOT_ESTIMATE( a lamp ) covers Hlms/Lamp_piece_ps.any, src/rayquery/include/jah_lamp.glsl\n',
}
FAKE_FLOORS = {'seam': 3, 'store': 2, 'read': 6, 'generated': 1}


def self_test():
    """each violation reds the fake tree; its clean form passes"""
    cases = [
        ('the clean fake', {}, 0),
        ('a tag removed (completeness)', {ENGINE + '/src/rayquery/rq_b.comp': '#include "jah_rq.glsl"\n'}, 1),
        ('a seam includer through a chain untagged', {ENGINE + '/src/rayquery/rq_a.comp': '#include "jah_trace.glsl"\n'}, 2),
        ('a store reader untagged', {ENGINE + '/src/rayquery/rq_c.comp': 'uniform sampler2D jahProbeIrradiance;\n'}, 1),
        ('a staged file uncovered', {ENGINE + '/src/OgreCard.cpp': '// JAH_ESTIMATE( card.direct, card_light )\n'}, 1),
        ('a cover of a missing file', {ENGINE + '/src/OgreCard.cpp':
                                       '// JAH_ESTIMATE( card.direct, card_light ) covers Hlms/Gone_cs.glsl\n'}, 2),
        ('an unknown quantity', {ENGINE + '/src/rayquery/rq_b.comp':
                                 '// JAH_ESTIMATE( pixel.glow, fallback )\n#include "jah_rq.glsl"\n'}, 3),
        ('a tag in code', {ENGINE + '/src/rayquery/rq_b.comp': 'JAH_ESTIMATE( pixel.diffuse, fallback )\n'
                                                                '#include "jah_rq.glsl"\n'}, 3),
        ('a third diffuse estimator (over the ceiling)', {ENGINE + '/src/rayquery/rq_d.comp':
                                                          '// JAH_ESTIMATE( pixel.diffuse, field )\n'}, 1),
        ('an estimator gone (under the ceiling)', {ENGINE + '/src/rayquery/rq_b.comp':
                                                   '// JAH_NOT_ESTIMATE( gone )\n#include "jah_rq.glsl"\n'}, 1),
        ('the fog table unread (a store path broken)', {FOG: '// moved\n'}, 3),
        ('a generated piece and its input uncovered', {ENGINE + '/src/OgreLamp.cpp': '// JAH_NOT_ESTIMATE( a lamp )\n'}, 2),
        ('a tag in a generated piece\'s input (staged bytes)', {
            ENGINE + '/src/rayquery/include/jah_lamp.glsl': '// JAH_NOT_ESTIMATE( lamp )\n#include "jah_rq.glsl"\n'}, 1),
        ('a src cover of a file no piece stages', {ENGINE + '/src/OgreLamp.cpp':
            '// JAH_NOT_ESTIMATE( a lamp ) covers Hlms/Lamp_piece_ps.any, src/rayquery/include/jah_lamp.glsl, '
            'src/rayquery/rq_a.comp\n'}, 1),
    ]
    bad = 0
    for what, change, want in cases:
        d = tempfile.mkdtemp(prefix='census-self-')
        try:
            for rel, body in {**FAKE, **change}.items():
                os.makedirs(os.path.dirname(os.path.join(d, rel)), exist_ok=True)
                with open(os.path.join(d, rel), 'w') as f:
                    f.write(body)
            r = census(d)
            import io
            import contextlib
            with contextlib.redirect_stdout(io.StringIO()):
                fails = report(r, True, FAKE_FLOORS)
            ok = (len(fails) == want) if want == 0 else (len(fails) >= 1)
            excess = sum(max(n - 1, 0) for n in r['counts'].values())
            print('  self-test %s: %s - %d red(s), excess %d' % ('ok  ' if ok else 'FAIL', what, len(fails), excess))
            if what == 'the clean fake' and (excess != 1 or r['counts'] != {'pixel.diffuse': 2, 'card.direct': 1}):
                print('  self-test FAIL: the clean fake counts %s, excess %d (want pixel.diffuse 2, card.direct 1, 1)'
                      % (r['counts'], excess))
                ok = False
            bad += 0 if ok else 1
        finally:
            shutil.rmtree(d)
    sys.stdout.flush()
    return bad


def main(argv):
    if len(argv) < 2 or argv[1].startswith('-'):
        print(__doc__)
        return 2
    root, check = os.path.abspath(argv[1]), '--check' in argv[2:]
    bad = self_test() if check else 0
    fails = report(census(root), check, FLOORS)
    if not check:
        return 0
    n = bad + len(fails)
    print('source.estimator_census: PASSED' if n == 0 else 'source.estimator_census: FAILED (%d)' % n)
    return 0 if n == 0 else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
