#!/usr/bin/env python3
"""scripts/census.py - THE ESTIMATOR CENSUS (PHOTON-REBUILD's exit law E1: no quantity has more than one answer; S0 (d);
the lead repo's SPECS/PHOTON_REBUILD_SPEC.md § 2 and SPECS/team/architect/DESIGN-photon-S0.md § 4).

THE TAG, in a COMMENT (so it changes no generated code: glslang drops a comment, and no tag sits in a staged media file,
whose bytes the warm-up's key hashes - scripts/warm-app-cache.sh "THE KEY"):
    JAH_ESTIMATE( <quantity>, <name> ) [covers <media file>[, <media file>...]]
at every function or kernel whose value a product path can SHOW for a quantity; a file in the census's scope that
estimates nothing carries
    JAH_NOT_ESTIMATE( <reason> ) [covers ...]
`covers` names STAGED files whose kernel or piece the tagged host function runs - paths under irisgl/engine/media (or
the fork's staged Hlms folders, by their staged path `Hlms/<Common|Pbs|Unlit>/...`), a
GENERATED piece (irisgl/engine/CMakeLists.txt's -DPIECE rules: src files concatenated into staged media) by its staged
path, or `src/...` for one of such a piece's inputs: a staged byte is tagged at its host, never in itself (a tag there
is RED). THE QUANTITIES are the lines of the ceiling file
(tests/hygiene/estimator_census.txt: `<quantity> <count>`), the one list; a tag of another quantity is RED.

THE COUNT: per quantity, the DISTINCT names tagged for it (one estimator tagged at two sites counts once).
    LAW census.<quantity> <n> x
    LAW census.excess <sum of max(n - 1, 0)> x        (E1 holds at excess 0)
THE COMPLETENESS (so an untagged estimator cannot hide; the lead's ruling 2026-12-14): EVERY ENGINE SHADER SOURCE OF
OURS carries a tag or a one-line stated exemption itself, or (a staged file) is covered by one at its host. THE SET, by
directory and extension:
    irisgl/engine/src/**    .comp .glsl .vert .frag    (the ray jobs and their includes, the Atom draws, the parity halves)
    irisgl/engine/media/**  .glsl .any .hlsl .metal    (our Hlms media and pieces, Photon's compute and visualizers)
    irisgl/thirdparty/ogre-next/Samples/Media/Hlms/<each folder the engine stages>/**  .glsl .any .hlsl .metal
                            (THE FORK's Hlms media - Common, Pbs, Unlit: the folders irisgl/engine/CMakeLists.txt copies
                            with `copy_directory "${OGRE_NEXT_HLMS_SOURCE_DIR}/<folder>"` - which every PBS pixel runs:
                            staged bytes, covered at their host as `covers Hlms/<folder>/...`, their staged path)
A file of the set with neither: UNTAGGED, RED - whatever it does: a new piece reading a new cache, a store under another
name, a call into a seam-built library are each a new file, and each reds until its author marks it. Each UNTAGGED line
says what the census sees the file do: it TRACES (includes the ray seam jah_rq.glsl through any chain of #include - the
only way to trace, source.ray_seam - or is a generated piece built from such a file) and / or it BINDS (it declares a
sampled image, a storage image or a buffer - by the declaration's syntax, never by the variable's name - or names one of
the pass textures the host binds, the registers of OgreFog.cpp's kExtraPassSlots table).
THE KNOWN LIMIT: the census counts estimators by file, store binding and trace; a second estimator added as plain code
inside a file already marked (a new function in a tagged kernel, an exempted kernel that starts shading) is caught by the
final read and by the reference's law (E2: its answer would disagree), not by this count (the final read's evasions (d)
and (e), the lead repo's spikes/photon-s0b/final-read-7c31f161c/evade.txt).
THE READING IS CHECKED (ray_seam.py's way): each scope reads at least its FLOOR of files (a wrong path reads nothing and
would pass); lowered in the same commit only when the files really went.

--check: each count EQUALS its ceiling (over: a new estimator of a quantity - RED; under: lower its line in the same
commit, so the numbers only FALL - RED until it is lowered), no UNTAGGED, no unknown quantity, no tag outside a comment, no
cover of a missing or non-staged file, every scope at its floor. Last line `source.estimator_census: PASSED|FAILED (<n>)`.
The self-test runs first under --check, always: a fake tree fed each violation must red, and its clean form pass.
--write: the ceilings rewritten from the measured counts (tests/hygiene/engine_headers.py's mechanism, URGENT #256: A
CEILING RISES ONLY WITH ITS REASON): a FALL is written freely; a RISE only when `--rise "<quantity>: <why>"` names it, and
the line it prints, `CEILING-RISE: tests/hygiene/estimator_census.txt <quantity> <old> -> <new>: <why>`, goes in the
commit's message (the land gate's to read); an unnamed rise: exit 2, nothing written, the --rise to add printed.
usage: census.py <source-root> [--check | --write [--rise "<quantity>: <why>"]...]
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
SHADER_SRC = ('.comp', '.glsl', '.vert', '.frag')
SHADER_MEDIA = ('.glsl', '.any', '.hlsl', '.metal')
TAGGED = ('.comp', '.glsl', '.vert', '.frag', '.any', '.cpp', '.h')
# THE FLOORS: the files each scope read (PHOTON-S0B d; the third read's rework added the fork's 83 staged Hlms files to
# the set, the binds and the read): the set, the seam's includers,
# the files that bind data, the files the tags are read from, the generated pieces irisgl/engine/CMakeLists.txt stages.
FLOORS = {'set': 313, 'seam': 24, 'binds': 145, 'read': 521, 'generated': 23}
# THE FORK's Hlms media: the folders the engine stages (copied whole into the media dir's Hlms/<folder>).
FORK_HLMS = 'irisgl/thirdparty/ogre-next/Samples/Media/Hlms'
FORK_STAGE = re.compile(r'copy_directory\s+"\$\{OGRE_NEXT_HLMS_SOURCE_DIR\}/(\w+)"')
# A BINDING, by its declaration's syntax: a GLSL sampler / texture / image uniform (Hlms's vulkan_layout( ogre_t... )
# included), a buffer block, an HLSL / Metal texture or buffer parameter.
BINDING = re.compile(r'\buniform\s+(?:\w+\s+)*?[iu]?(?:sampler|texture|image)\w*\s+\w+|\bbuffer\s+\w+\s*\{|'
                     r'\b(?:Texture|RWTexture|Buffer|RWBuffer|StructuredBuffer|RWStructuredBuffer)\w*\s*<|'
                     r'\btexture\w*\s*<[^>]*>\s*\w+\s*\[\[|\bdevice\s+\w+\s*\*')
SLOT = re.compile(r'\{\s*"jah_\w+"\s*,\s*"(\w+)"\s*\}')
TAG = re.compile(r'JAH_ESTIMATE\(\s*([^,()\s]+)\s*,\s*([^,()\s]+)\s*\)([^\n]*)')
NOT = re.compile(r'JAH_NOT_ESTIMATE\(\s*([^()\n]+?)\s*\)([^\n]*)')
ENGINE_CMAKE = ENGINE + '/CMakeLists.txt'
GEN_BLOCK = re.compile(r'-D(?:PIECE=\w+|RAW=1)(.*?)-P\s', re.S)   # a wrapped piece, or a RAW concatenation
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
    passTex = re.compile(r'\b(?:%s)\b' % '|'.join(map(re.escape, slots))) if slots else None

    fork_dirs = FORK_STAGE.findall(read(root, ENGINE_CMAKE))
    if not fork_dirs:
        errors.append('%s: no fork Hlms folder staged (copy_directory "${OGRE_NEXT_HLMS_SOURCE_DIR}/<folder>")' % ENGINE_CMAKE)
    fork = []
    for d in fork_dirs:
        fork += walk(root, FORK_HLMS + '/' + d, SHADER_MEDIA)
    staged = lambda p: p.startswith(MEDIA + '/') or p.startswith(FORK_HLMS + '/')   # noqa: E731
    shaders = walk(root, ENGINE + '/src', SHADER_SRC) + walk(root, MEDIA, SHADER_MEDIA) + fork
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
    binds = {p for p in shaders if BINDING.search(code[p]) or (passTex and passTex.search(code[p]))}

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
        if BINDING.search(body) or (passTex and passTex.search(body)):
            binds.add(g)

    # THE TAGS: every tagged-kind file of irisgl/engine's src, include and media.
    tagged_files = []
    for base in ('src', 'include', 'media'):
        tagged_files += walk(root, ENGINE + '/' + base, TAGGED)
    tagged_files += fork   # read so that a tag in the fork's staged bytes reds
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
            if p in inputs or staged(p):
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
                        head = f.split('/')
                        target = (FORK_HLMS + '/' + '/'.join(head[1:]) if len(head) > 2 and head[0] == 'Hlms'
                                  and head[1] in fork_dirs else MEDIA + '/' + f)   # the fork's staged path, or ours
                        if target not in generated and not os.path.isfile(os.path.join(root, target)):
                            errors.append('%s: covers `%s`, no file %s and no generated piece' % (site, f, target))
                            continue
                    covered.setdefault(target, []).append(site)
    untagged = []
    for p in sorted(set(shaders) | (set(generated) & (seam | binds))):
        if p in marked or ((staged(p) or p in inputs) and p in covered):
            continue
        does = [w for w, s in (('TRACES', seam), ('BINDS', binds)) if p in s]
        untagged.append((p, 'an engine shader source' + (' that ' + ' and '.join(does) if does else '')))
    counts = {q: len({n for (qq, n) in estimators if qq == q}) for q in ceilings}
    return {'counts': counts, 'estimators': estimators, 'untagged': untagged, 'errors': errors,
            'scopes': {'set': len(shaders), 'seam': len(seam), 'binds': len(binds), 'read': len(tagged_files),
                       'generated': len(generated)},
            'ceilings': ceilings}


def report(r, check, floors):
    fails = list(r['errors'])
    for (q, n), sites in sorted(r['estimators'].items()):
        print('ESTIMATE %s %s %s' % (q, n, ', '.join(sites)))
    for p, why in r['untagged']:
        print('UNTAGGED %s: %s, and carries no JAH_ESTIMATE / JAH_NOT_ESTIMATE (nor a cover, for a staged file)' % (p, why))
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
    ENGINE_CMAKE: 'COMMAND ${CMAKE_COMMAND} -E copy_directory "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs" "${JAHSHAKA_MEDIA_DIR}/Hlms/Pbs"\n'
                  'add_custom_command(\n    COMMAND ${CMAKE_COMMAND} -DPIECE=Lamp -DOUT=${JAHSHAKA_MEDIA_DIR}/Hlms/Lamp_piece_ps.any\n'
                  '            -DIN0=${JAH_VOXEL_READER_INCLUDE}/jah_rq.glsl\n'
                  '            -DIN1=${JAH_VOXEL_READER_INCLUDE}/jah_lamp.glsl\n            -P "${WRAP}")\n',
    ENGINE + '/src/rayquery/include/jah_lamp.glsl': '#include "jah_rq.glsl"\nvoid lamp() {}\n',
    ENGINE + '/src/OgreLamp.cpp': '// JAH_NOT_ESTIMATE( a lamp ) covers Hlms/Lamp_piece_ps.any, src/rayquery/include/jah_lamp.glsl\n'
                                  '// JAH_NOT_ESTIMATE( the seam ) covers src/rayquery/include/jah_rq.glsl\n',
    FORK_HLMS + '/Pbs/Any/Env_piece_ps.any': 'vulkan_layout( ogre_t3 ) uniform textureCube texEnvProbeMap;\n',
    ENGINE + '/src/OgrePbs.cpp': '// JAH_NOT_ESTIMATE( a fork piece ) covers Hlms/Pbs/Any/Env_piece_ps.any\n',
}
FAKE_FLOORS = {'set': 8, 'seam': 3, 'binds': 3, 'read': 6, 'generated': 1}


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
            'src/rayquery/rq_a.comp\n// JAH_NOT_ESTIMATE( the seam ) covers src/rayquery/include/jah_rq.glsl\n'}, 1),
        ('a shader that neither traces nor binds, unmarked (the set: every file)',
         {ENGINE + '/src/rayquery/include/jah_plain.glsl': 'vec3 jahPlain() { return vec3( 0.0 ); }\n'}, 1),
        ('a store bound under a new name, unmarked (binds: by the declaration)',
         {MEDIA + '/Hlms/Alias_piece_ps.any': 'vulkan_layout( ogre_t5 ) uniform texture2DArray cardsAll;\n'}, 1),
        ('a staged seam uncovered (the seam is a generated piece\'s input)', {ENGINE + '/src/OgreLamp.cpp':
            '// JAH_NOT_ESTIMATE( a lamp ) covers Hlms/Lamp_piece_ps.any, src/rayquery/include/jah_lamp.glsl\n'}, 1),
        ('a fork Hlms piece the engine stages, uncovered', {ENGINE + '/src/OgrePbs.cpp': '// moved\n'}, 1),
        ('a tag in the fork\'s staged bytes', {FORK_HLMS + '/Pbs/Any/Env_piece_ps.any':
            '// JAH_NOT_ESTIMATE( a fork piece )\nvulkan_layout( ogre_t3 ) uniform textureCube texEnvProbeMap;\n'}, 1),
        ('the fork\'s staged folders unread (no copy_directory)', {ENGINE_CMAKE: FAKE[ENGINE_CMAKE].split('\n', 1)[1]}, 2),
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


def write(root, argv):
    """--write (the header): exit 0 written, 2 refused"""
    why = {}
    for i, a in enumerate(argv):
        if a == '--rise' and i + 1 < len(argv) and ':' in argv[i + 1]:
            q, _, w = argv[i + 1].partition(':')
            why[q.strip()] = w.strip()
    r = census(root)
    old, new = r['ceilings'], r['counts']
    rises = [(q, old[q], new[q]) for q in old if new[q] > old[q]]
    owed = [x for x in rises if x[0] not in why]
    if owed:
        print('census.py REFUSED (exit 2, nothing written): %d ceiling(s) RISE with no reason given - a new estimator of a '
              'quantity is named in its own commit:' % len(owed))
        for q, a, b in owed:
            print('  --rise "%s: <the estimator added and why a second answer is right>"   (%d -> %d)' % (q, a, b))
        return 2
    lines = read(root, CEILINGS).splitlines()
    out = [(('%s %d' % (s.split()[0], new[s.split()[0]])) if s.split('#', 1)[0].strip() else s) for s in lines]
    with open(os.path.join(root, CEILINGS), 'w') as f:
        f.write('\n'.join(out) + '\n')
    for q, a, b in rises:
        print('CEILING-RISE: %s %s %d -> %d: %s' % (CEILINGS, q, a, b, why[q]))
    print('census.py: %s written' % CEILINGS)
    return 0


def write_test():
    """the --write door on the fake tree: an unnamed rise refused and nothing written; named, written with its line; a fall
    written freely"""
    d = tempfile.mkdtemp(prefix='census-write-')
    try:
        for rel, body in {**FAKE, ENGINE + '/src/rayquery/rq_d.comp': '// JAH_ESTIMATE( pixel.diffuse, field )\n'}.items():
            os.makedirs(os.path.dirname(os.path.join(d, rel)), exist_ok=True)
            with open(os.path.join(d, rel), 'w') as f:
                f.write(body)
        import io
        import contextlib
        o = [io.StringIO() for _ in range(3)]
        with contextlib.redirect_stdout(o[0]):
            r0 = write(d, ['--write'])
        a0 = read(d, CEILINGS)
        with contextlib.redirect_stdout(o[1]):
            r1 = write(d, ['--write', '--rise', 'pixel.diffuse: a toy third answer'])
        a1 = read(d, CEILINGS)
        os.remove(os.path.join(d, ENGINE + '/src/rayquery/rq_d.comp'))
        os.remove(os.path.join(d, ENGINE + '/src/rayquery/rq_b.comp'))
        with contextlib.redirect_stdout(o[2]):
            r2 = write(d, ['--write'])
        a2 = read(d, CEILINGS)
        ok = (r0 == 2 and a0 == FAKE[CEILINGS] and '--rise "pixel.diffuse:' in o[0].getvalue() and r1 == 0
              and 'pixel.diffuse 3' in a1 and a1.startswith('# quantity ceiling')
              and 'CEILING-RISE: %s pixel.diffuse 2 -> 3: a toy third answer' % CEILINGS in o[1].getvalue()
              and r2 == 0 and 'pixel.diffuse 1' in a2 and 'CEILING-RISE' not in o[2].getvalue())
    finally:
        shutil.rmtree(d)
    print('  self-test %s: a ceiling rises only with its reason (unnamed refused, exit %d; named, written with its '
          'CEILING-RISE line, exit %d; a fall written freely, exit %d)' % ('ok  ' if ok else 'FAIL', r0, r1, r2))
    return 0 if ok else 1


def main(argv):
    if len(argv) < 2 or argv[1].startswith('-'):
        print(__doc__)
        return 2
    root, check = os.path.abspath(argv[1]), '--check' in argv[2:]
    if '--write' in argv[2:]:
        return write(root, argv[2:])
    bad = (self_test() + write_test()) if check else 0
    fails = report(census(root), check, FLOORS)
    if not check:
        return 0
    n = bad + len(fails)
    print('source.estimator_census: PASSED' if n == 0 else 'source.estimator_census: FAILED (%d)' % n)
    return 0 if n == 0 else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
