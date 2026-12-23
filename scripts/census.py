#!/usr/bin/env python3
"""scripts/census.py - THE ESTIMATOR CENSUS (PHOTON-REBUILD's exit law E1: no quantity has more than one answer; S0 (d);
the lead repo's SPECS/PHOTON_REWRITE_SPEC.md § 0 and SPECS/team/architect/DESIGN-photon-S0.md § 4).

THE TAG, in a COMMENT (so it changes no generated code: glslang drops a comment, and no tag sits in a staged media file,
whose bytes the warm-up's key hashes - scripts/warm-app-cache.sh "THE KEY"):
    JAH_ESTIMATE( <quantity>, <name> ) [covers <staged file>[, <staged file>...]]
at every function or kernel whose value a product path can SHOW for a quantity; a file in the census's scope that
estimates nothing carries
    JAH_NOT_ESTIMATE( <reason> ) [covers ...]
`covers` names STAGED files whose kernel or piece the tagged host function runs, by their STAGED PATH (the path under the
app's media dir: `Hlms/Pbs/Any/...`, `2.0/scripts/materials/Tutorial_SSAO/GLSL/...`, `Compute/Tools/...`), a GENERATED
piece (a `-DOUT=${JAHSHAKA_MEDIA_DIR}/...` rule: src files concatenated into staged media) by its staged path, or
`src/...` for one of such a piece's inputs: a staged byte is tagged at its host, never in itself (a tag there is RED).
THE QUANTITIES are the lines of the ceiling file (tests/hygiene/estimator_census.txt: `<quantity> <count>`), the one
list; a tag of another quantity is RED.

THE COUNT: per quantity, the DISTINCT names tagged for it (one estimator tagged at two sites counts once).
    LAW census.<quantity> <n> x
    LAW census.excess <sum of max(n - 1, 0)> x        (E1 holds at excess 0)
THE COMPLETENESS (so an untagged estimator cannot hide; the lead's rulings 2026-12-14): EVERY SHADER FILE (by extension:
SHADERS below) under a directory of THE DERIVED SET carries a tag or a one-line stated exemption itself, or (a staged
file) is covered by one at its host. THE SET IS DERIVED, NEVER LISTED: it is read MECHANICALLY from the tree's CMake
(every CMakeLists.txt and *.cmake outside thirdparty, .git and build trees), its variables resolved from their own set()
and get_filename_component( DIRECTORY ) lines:
    STAGED      every `-E copy_directory | copy | copy_if_different <src>... ${JAHSHAKA_MEDIA_DIR}/<dest>`, every
                `file( COPY <src>... DESTINATION ${JAHSHAKA_MEDIA_DIR}/... )` and `configure_file( <src>
                ${JAHSHAKA_MEDIA_DIR}/... )`: each source walked whole, its files staged at <dest>/...; a
                DESTINATION is resolved BY VALUE as a source is, so an alias of the variable and its value spelled out
                (${CMAKE_BINARY_DIR}/bin/media/...) are the media too
    GENERATED   every `-DOUT=${JAHSHAKA_MEDIA_DIR}/<file> -DIN<k>=<file>... -P` rule (a staged file of its own; its inputs'
                bytes are staged inside it)
    INSTALLED   every `install( DIRECTORY | FILES <src>... )` whose source is in the tree
    COMPILED    in the engine's CMake (irisgl/engine/CMakeLists.txt): the directory of every shader file it names (the
                glslang jobs' sources, their DEPENDS, the -DIN inputs of a build-dir rule) and every `-I<dir>`
    SOURCE      the engine's own source tree, irisgl/engine/src, whole
A folder a new rule adds is in the set the day the rule lands, with no edit here. A rule the census cannot read is RED:
a copy whose source does not resolve to a directory or file of the tree, a write into ${JAHSHAKA_MEDIA_DIR} by any other
verb (an archive extracted into the media names its members, none a shader), a shader the engine's CMake names in a
directory that does not resolve. The derived set is PRINTED (`SET <dir> <n> files (<why>)`).
A file of the set with neither a mark nor a cover: UNTAGGED, RED - whatever it does: a new piece reading a new cache, a
store under another name, a call into a seam-built library are each a new file, and each reds until its author marks it.
Each UNTAGGED line says what the census sees the file do: it TRACES (includes the ray seam jah_rq.glsl through any chain
of #include - the only way to trace, source.ray_seam - or is a generated piece built from such a file) and / or it BINDS
(it declares a sampled image, a storage image or a buffer - by the declaration's syntax, never by the variable's name -
or names one of the pass textures the host binds, the registers of OgreFog.cpp's kExtraPassSlots table).
THE KNOWN LIMIT: the census counts estimators by file, store binding and trace; a second estimator added as plain code
inside a file already marked (a new function in a tagged kernel, an exempted kernel that starts shading) is caught by the
final read and by the reference's law (E2: its answer would disagree), not by this count (the final read's evasions (d)
and (e), the lead repo's spikes/photon-s0b/final-read-7c31f161c/evade.txt).
THE READING IS CHECKED (ray_seam.py's way): each scope reads at least its FLOOR of files (a wrong path reads nothing and
would pass); lowered in the same commit only when the files really went.

--check: each count EQUALS its ceiling (over: a new estimator of a quantity - RED; under: lower its line in the same
commit, so the numbers only FALL - RED until it is lowered), no UNTAGGED, no unknown quantity, no tag outside a comment, no
cover of a missing or non-staged file, no unread CMake rule, every scope at its floor. Last line
`source.estimator_census: PASSED|FAILED (<n>)`. The self-test runs first under --check, always: a fake tree fed each
violation must red, and its clean form pass.
--write: the ceilings rewritten from the measured counts (tests/hygiene/engine_headers.py's mechanism, URGENT #256: A
CEILING RISES ONLY WITH ITS REASON): a FALL is written freely; a RISE only when `--rise "<quantity>: <why>"` names it, and
the line it prints, `CEILING-RISE: tests/hygiene/estimator_census.txt <quantity> <old> -> <new>: <why>`, goes in the
commit's message (the land gate's to read); an unnamed rise: exit 2, nothing written, the --rise to add printed.
usage: census.py <source-root> [--check | --write [--rise "<quantity>: <why>"]...]
"""
import os
import posixpath
import re
import shutil
import sys
import tempfile

ENGINE = 'irisgl/engine'
MEDIA = ENGINE + '/media'
CEILINGS = 'tests/hygiene/estimator_census.txt'
FOG = ENGINE + '/src/OgreFog.cpp'
SEAM = 'jah_rq.glsl'
# THE SHADER EXTENSIONS: every file under the derived set with one of these is in the census.
SHADERS = ('.comp', '.glsl', '.glsles', '.vert', '.frag', '.geom', '.tesc', '.tese', '.mesh', '.task', '.rgen', '.rchit',
           '.rmiss', '.rahit', '.rint', '.rcall', '.any', '.hlsl', '.hlsli', '.metal', '.wgsl', '.cg', '.slang')
TAGGED = ('.comp', '.glsl', '.vert', '.frag', '.any', '.cpp', '.h')
# THE FLOORS: the files each scope read (PHOTON-S0B d; the fourth read's rework DERIVED the set from the CMake, which
# added the fork's six staged material / compute folders, 151 files): the set's roots, the set, the seam's includers,
# the files that bind data, the files the tags are read from, the generated pieces the engine's CMake stages (the fifth
# round: + the reference's kernel rq_reference.comp, landing 173: set, seam and binds +1, read +2 with its host; the sixth:
# + its random streams jah_ref_random.glsl, landing 175: set and read +1; the seventh: + the upscale's kernel
# JahUpscale_cs.glsl, UPSCALER-U1 c: set and binds +1, read +2 - the lane's two new engine files, the kernel and RenderScaleLaw.h;
# the eighth: + the bindless law's test-only kernel rq_bindless_law.comp and the one bindless read jah_bindless.glsl,
# PHOTON-S1 a: set, binds and read +2).
FLOORS = {'roots': 16, 'set': 469, 'seam': 25, 'binds': 239, 'read': 687, 'generated': 23}
ENGINE_CMAKE = ENGINE + '/CMakeLists.txt'
MEDIA_VAR = '${JAHSHAKA_MEDIA_DIR}'
# THE CMAKE READER: the tree's root and the build tree stand for themselves (a path in the build is no source).
ROOT, BUILD = '\x00root', '\x00build'
BASE_VARS = {'CMAKE_SOURCE_DIR': ROOT, 'PROJECT_SOURCE_DIR': ROOT, 'CMAKE_BINARY_DIR': BUILD,
             'CMAKE_CURRENT_BINARY_DIR': BUILD, 'PROJECT_BINARY_DIR': BUILD, 'JAH_IRISGL_DIR': ROOT + '/irisgl'}
CMAKE_PRUNE = ('.git', 'thirdparty', '.claude', 'node_modules')
CMAKE_TOKEN = re.compile(r'"((?:[^"\\]|\\.)*)"|([^\s()"]+)|([()])')
VARREF = re.compile(r'\$\{(\w+)\}')
ARG_STOP = {'COMMAND', 'DEPENDS', 'COMMENT', 'OUTPUT', 'VERBATIM', 'WORKING_DIRECTORY', 'BYPRODUCTS', 'DEPFILE',
            'MAIN_DEPENDENCY', 'USES_TERMINAL', 'IMPLICIT_DEPENDS', 'JOB_POOL', 'APPEND', 'COMMAND_EXPAND_LISTS',
            '(', ')', '-E', '-P'}
COPY_VERBS = ('copy_directory', 'copy_directory_if_different', 'copy', 'copy_if_different')
HARMLESS_VERBS = ('rm', 'remove', 'remove_directory', 'make_directory', 'touch', 'touch_nocreate', 'echo',
                  'echo_append', 'true', 'false', 'sleep')
BINDING = re.compile(r'\buniform\s+(?:\w+\s+)*?[iu]?(?:sampler|texture|image)\w*\s+\w+|\bbuffer\s+\w+\s*\{|'
                     r'\b(?:Texture|RWTexture|Buffer|RWBuffer|StructuredBuffer|RWStructuredBuffer)\w*\s*<|'
                     r'\btexture\w*\s*<[^>]*>\s*\w+\s*\[\[|\bdevice\s+\w+\s*\*')
SLOT = re.compile(r'\{\s*"jah_\w+"\s*,\s*"(\w+)"\s*\}')
TAG = re.compile(r'JAH_ESTIMATE\(\s*([^,()\s]+)\s*,\s*([^,()\s]+)\s*\)([^\n]*)')
NOT = re.compile(r'JAH_NOT_ESTIMATE\(\s*([^()\n]+?)\s*\)([^\n]*)')
COVERS = re.compile(r'^\s*covers\s+([\w./-]+(?:\s*,\s*[\w./-]+)*)')
INCLUDE = re.compile(r'#\s*include\s+"([^"]+)"')
QNAME = re.compile(r'^[a-z][a-z_]*(?:\.[a-z][a-z_]*)+$')
NAME = re.compile(r'^[A-Za-z0-9_]+$')

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', 'tests', 'hygiene'))
from webgpu_census import strip  # noqa: E402  (the one comment stripper)


def walk(root, base, suffixes):
    out = []
    top = os.path.join(root, base)
    if os.path.isfile(top):
        return [base] if base.endswith(suffixes) else []
    for d, dirs, files in os.walk(top):
        dirs.sort()
        for f in sorted(files):
            if f.endswith(suffixes):
                out.append(os.path.relpath(os.path.join(d, f), root))
    return out


def read(root, rel):
    with open(os.path.join(root, rel), encoding='utf-8', errors='replace') as f:
        return f.read()


# ---- THE CMAKE READER (the derived set) ---------------------------------------------------------------------------------
def cmake_files(root):
    """every CMakeLists.txt and *.cmake of the tree, outside thirdparty, .git and build trees (a CMakeCache.txt)"""
    out = []
    for d, dirs, files in os.walk(root):
        dirs[:] = sorted(x for x in dirs if x not in CMAKE_PRUNE
                         and not os.path.isfile(os.path.join(d, x, 'CMakeCache.txt')))
        for f in sorted(files):
            if f == 'CMakeLists.txt' or f.endswith('.cmake'):
                out.append(os.path.relpath(os.path.join(d, f), root).replace(os.sep, '/'))
    return out


def cmake_tokens(rel, text):
    """the file's tokens, comments dropped (a `#` outside a quoted argument), quotes removed, its own folders resolved
    (${CMAKE_CURRENT_SOURCE_DIR}, ${CMAKE_CURRENT_LIST_DIR})"""
    lst = (ROOT + '/' + posixpath.dirname(rel)) if posixpath.dirname(rel) else ROOT
    lines = []
    for line in text.split('\n'):
        q, cut = False, len(line)
        for i, ch in enumerate(line):
            if ch == '"' and (i == 0 or line[i - 1] != '\\'):
                q = not q
            elif ch == '#' and not q:
                cut = i
                break
        lines.append(line[:cut])
    return [(m.group(1) if m.group(1) is not None else (m.group(2) or m.group(3)))
            .replace('${CMAKE_CURRENT_SOURCE_DIR}', source_dir(rel)).replace('${CMAKE_CURRENT_LIST_DIR}', lst)
            for m in CMAKE_TOKEN.finditer('\n'.join(lines))]


def source_dir(rel):
    """${CMAKE_CURRENT_SOURCE_DIR} of a CMake file: a CMakeLists.txt's own folder; a *.cmake module's includer's (the
    folder above its cmake/ folder)"""
    d = posixpath.dirname(rel)
    if not rel.endswith('CMakeLists.txt') and posixpath.basename(d) == 'cmake':
        d = posixpath.dirname(d)
    return (ROOT + '/' + d) if d else ROOT


def cmake_vars(texts):
    """{name: [value | ('dir', value)]} from every set( <name> <value> ...) and get_filename_component( <name> <value>
    DIRECTORY ) line"""
    out = {}
    for rel, toks in texts.items():
        for i in range(len(toks) - 3):
            if toks[i + 1] != '(' or toks[i + 3] == ')':
                continue
            v = toks[i + 3]
            if toks[i].lower() == 'set':
                out.setdefault(toks[i + 2], []).append(v)
            elif toks[i].lower() == 'get_filename_component' and i + 4 < len(toks) and toks[i + 4] in ('DIRECTORY',
                                                                                                         'PATH'):
                out.setdefault(toks[i + 2], []).append(('dir', v))
    return out


def expand(s, cvars, busy=()):
    """every value s can take (a variable set twice gives each); [] when one part cannot resolve. A name already being
    expanded (busy) is not expanded inside its own value: `set(X "${X}" PARENT_SCOPE)` and a cycle through several names
    add no value, and each level of them would double the work"""
    if '$ENV{' in s or '$<' in s:
        return []
    m = VARREF.search(s)
    if not m:
        return [s]
    name = m.group(1)
    vals = [] if name in busy else [BASE_VARS[name]] if name in BASE_VARS else cvars.get(name, [])
    out = []
    for v in vals:
        subs = ([posixpath.dirname(x) for x in expand(v[1], cvars, busy + (name,))] if isinstance(v, tuple)
                else expand(v, cvars, busy + (name,)))
        for sub in subs:
            out += expand(s[:m.start()] + sub + s[m.end():], cvars, busy)
            if len(out) > 64:
                return out
    return sorted(set(out))


def resolve(s, cvars, root, here=None):
    """(the existing tree paths s names, whether it names the build tree)"""
    paths, build = [], False
    for c in expand(s, cvars):
        if c.startswith(BUILD):
            build = True
            continue
        if c.startswith(ROOT):
            rel = c[len(ROOT):].lstrip('/')
        elif here is not None and not c.startswith('/'):
            rel = posixpath.join(here[len(ROOT):].lstrip('/'), c)
        else:
            continue
        rel = posixpath.normpath(rel) if rel else '.'
        if rel.startswith('..') or not os.path.exists(os.path.join(root, rel)):
            continue
        paths.append(rel)
    return sorted(set(paths)), build


def derive(root):
    """THE DERIVED SET: {roots: [(dir, why)], dests: [(dest, src)], staged: set of staged roots / files, generated:
    {key: [inputs]}, gen_dests: {dest: key}, errors}"""
    errors = []
    texts = {}
    for rel in cmake_files(root):
        texts[rel] = cmake_tokens(rel, read(root, rel))
    cvars = cmake_vars(texts)
    roots, dests, generated, gen_dests, gen_inputs = [], [], {}, {}, []
    media_vals = sorted(set(expand(MEDIA_VAR, cvars)), key=len, reverse=True)

    def to_media(a):
        """the media-relative path a CMake argument names, its DESTINATION resolved BY VALUE as a source is (the fifth
        read's F2 / F4: an alias of the media variable, or its value spelled out, is the media too); None outside it"""
        if a.startswith(MEDIA_VAR):
            return a[len(MEDIA_VAR):].strip('/')
        for v in expand(a, cvars):
            for m in media_vals:
                if v == m or v.startswith(m + '/'):
                    return v[len(m):].strip('/')
        return None

    def stage(srcs, dest, rel, verb):
        for s in srcs:
            paths, build = resolve(s, cvars, root)
            if build:
                continue
            if not paths:
                errors.append('%s: `%s %s` into the media: its source does not resolve to the tree - the census cannot '
                              'read the staged folder' % (rel, verb, s))
            for p in paths:
                d = dest
                if os.path.isfile(os.path.join(root, p)) and verb != 'configure_file' \
                        and posixpath.basename(dest) != posixpath.basename(p):
                    d = posixpath.join(dest, posixpath.basename(p))
                roots.append((p, 'staged as media/%s, %s' % (d, rel)))
                dests.append((d, p))

    for rel, toks in sorted(texts.items()):
        n, i, cwd = len(toks), 0, None
        while i < n:
            t = toks[i]
            if t == '-E' and i + 1 < n:
                verb, j, args = toks[i + 1], i + 2, []
                if verb == 'chdir' and j < n:
                    cwd, i = toks[j], j + 1
                    continue
                while j < n and toks[j] not in ARG_STOP and not toks[j].startswith('-D'):
                    args.append(toks[j])
                    j += 1
                media = [a for a in args if to_media(a) is not None]
                in_media = cwd is not None and to_media(cwd) is not None
                if verb in COPY_VERBS and len(args) >= 2 and to_media(args[-1]) is not None:
                    stage(args[:-1], to_media(args[-1]), rel, verb)
                elif verb in HARMLESS_VERBS:
                    pass
                elif verb == 'tar' and in_media:
                    members = args[args.index('--') + 1:] if '--' in args else None
                    if members is None:
                        errors.append('%s: an archive extracted whole into the media: the census cannot see its shaders '
                                      '(name its members after `--`)' % rel)
                    else:
                        for m in members:
                            if m.endswith(SHADERS):
                                errors.append('%s: a shader extracted from an archive into the media (%s): stage it as a '
                                              'file the census can read' % (rel, m))
                elif media or in_media:
                    errors.append('%s: `-E %s` writes into the media, a rule the census cannot read' % (rel, verb))
                cwd = None
                i = j
                continue
            if t.startswith('-D') and '=' in t:
                j, defs = i, {}
                while j < n and toks[j].startswith('-D') and '=' in toks[j]:
                    k, _, v = toks[j][2:].partition('=')
                    defs[k] = v
                    j += 1
                if j < n and toks[j] == '-P' and ('OUT' in defs or any(re.match(r'IN\d+$', k) for k in defs)):
                    ins = []
                    for k in sorted((k for k in defs if re.match(r'IN\d+$', k)), key=lambda k: int(k[2:])):
                        paths, build = resolve(defs[k], cvars, root)
                        if not paths and not build:
                            errors.append('%s: a generated piece\'s input `%s` does not resolve to the tree' % (rel, defs[k]))
                        ins += paths
                    out = to_media(defs.get('OUT', ''))
                    if out is not None:
                        gen_dests[out] = ins
                    else:
                        gen_inputs += ins   # a build-dir output: its inputs are compiled into the engine
                i = j
                continue
            if t == '(' and i > 0 and toks[i - 1].lower() in ('file', 'configure_file', 'install'):
                j, args = i + 1, []
                while j < n and toks[j] != ')':
                    args.append(toks[j])
                    j += 1
                cmd = toks[i - 1].lower()
                if cmd == 'file' and args and args[0] in ('COPY', 'INSTALL') and 'DESTINATION' in args:
                    k = args.index('DESTINATION')
                    if k + 1 < len(args) and to_media(args[k + 1]) is not None:
                        stage(args[1:k], to_media(args[k + 1]), rel, 'file(COPY)')
                elif cmd == 'file' and any(to_media(a) is not None for a in args) and args \
                        and args[0] not in ('MAKE_DIRECTORY', 'REMOVE', 'REMOVE_RECURSE', 'GLOB', 'GLOB_RECURSE'):
                    errors.append('%s: `file( %s )` writes into the media, a rule the census cannot read' % (rel, args[0]))
                elif cmd == 'configure_file' and len(args) >= 2 and to_media(args[1]) is not None:
                    stage(args[:1], to_media(args[1]), rel, 'configure_file')
                elif cmd == 'install' and args and args[0] in ('DIRECTORY', 'FILES'):
                    k = args.index('DESTINATION') if 'DESTINATION' in args else len(args)
                    for s in args[1:k]:
                        for p in resolve(s, cvars, root, source_dir(rel))[0]:
                            if args[0] == 'DIRECTORY' or p.endswith(SHADERS):
                                roots.append((p, 'installed, %s' % rel))
                i = j
                continue
            i += 1

    # COMPILED: what the engine's CMake names (glslang's sources, their DEPENDS, -I folders, a build-dir rule's inputs)
    etoks = texts.get(ENGINE_CMAKE, [])
    glslang_args = set()
    for i, t in enumerate(etoks):
        if t == 'COMMAND' and i + 1 < len(etoks) and 'glslang' in etoks[i + 1].lower():
            j = i + 2
            while j < len(etoks) and etoks[j] not in ARG_STOP:
                glslang_args.add(j)
                j += 1
    for i, t in enumerate(etoks):
        if t.startswith('-I'):
            for p in resolve(t[2:], cvars, root)[0]:
                roots.append((p, 'compiled (-I), ' + ENGINE_CMAKE))
            continue
        t = re.sub(r'^-D\w+=', '', t)
        if '/' not in t:
            continue
        head, base = t.rsplit('/', 1)
        # a shader by its extension, by a variable extension (`atom_id.${_stage}`), or any path glslang is handed
        if not (base.endswith(SHADERS) or re.match(r'^[\w-]+\.\$\{\w+\}$', base) or i in glslang_args):
            continue
        paths, build = resolve(head, cvars, root)
        if build:
            continue
        if not paths and base.endswith(SHADERS):
            errors.append('%s: a shader `%s` in a folder the census cannot resolve' % (ENGINE_CMAKE, t))
        for p in paths:
            if os.path.isdir(os.path.join(root, p)):
                roots.append((p, 'compiled, ' + ENGINE_CMAKE))
    for p in gen_inputs:
        roots.append((posixpath.dirname(p), 'compiled (a build-dir rule\'s input), ' + ENGINE_CMAKE))
    roots.append((ENGINE + '/src', 'the engine\'s own source'))

    # one root per folder: a root inside another is the outer one's (its reasons kept)
    why = {}
    for p, w in roots:
        why.setdefault(p, [])
        if w not in why[p]:
            why[p].append(w)
    tops = []
    for p in sorted(why):
        outer = next((q for q in tops if p == q or p.startswith(q + '/')), None)
        if outer is None:
            tops.append(p)
    merged = [(p, '; '.join(why[p])) for p in tops]
    dests.sort(key=lambda x: -len(x[0]))
    staged = sorted(set(src for _, src in dests))
    for d, ins in gen_dests.items():
        key = media_path(d, dests) or (MEDIA + '/' + d)
        generated[key] = ins
    return {'roots': merged, 'dests': dests, 'staged': staged, 'generated': generated,
            'gen_dests': {d: (media_path(d, dests) or (MEDIA + '/' + d)) for d in gen_dests}, 'errors': errors}


def media_path(f, dests):
    """the tree path a staged path names (the longest staged destination that holds it), or None"""
    for d, src in dests:
        if f == d:
            return src
        if f.startswith(d + '/'):
            return src + f[len(d):]
    return None


def census(root):
    """{counts, estimators, untagged, errors, scopes, quantities, ceilings, roots}"""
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

    der = derive(root)
    errors += der['errors']
    if not any(w.startswith('staged') for _, w in der['roots']):
        errors.append('the CMake stages no folder into the media (no `copy_directory ... %s/...` read)' % MEDIA_VAR)
    counted = {}
    for p, _ in der['roots']:
        counted[p] = walk(root, p, SHADERS)
    shaders = sorted(set(f for fs in counted.values() for f in fs))
    staged_roots = der['staged']
    staged = lambda p: any(p == s or p.startswith(s + '/') for s in staged_roots)   # noqa: E731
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

    # THE GENERATED PIECES: each is a staged file of its own (in scope by its inputs: one of them the seam or a seam
    # includer, or their text naming a store), and its INPUTS' bytes are staged too - so an input carries no tag (the
    # warm-up's key would move): it is covered from its host (`covers src/...`).
    generated, inputs = der['generated'], set()
    for g, ins in generated.items():
        inputs.update(ins)
        body = ''.join(code.get(i, '') or strip(read(root, i)) for i in ins)
        if any(os.path.basename(i) == SEAM or i in seam for i in ins):
            seam.add(g)
        if BINDING.search(body) or (passTex and passTex.search(body)):
            binds.add(g)

    # THE TAGS: every tagged-kind file of irisgl/engine's src, include and media, and every file of the set.
    tagged_files = []
    for base in ('src', 'include', 'media'):
        tagged_files += walk(root, ENGINE + '/' + base, TAGGED)
    tagged_files = sorted(set(tagged_files) | set(shaders))
    estimators = {}       # (quantity, name) -> [site]
    marked = set()        # files carrying a tag or an exemption
    covered = {}          # staged file -> [site]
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
                    elif f in der['gen_dests']:
                        target = der['gen_dests'][f]
                    else:
                        target = media_path(f, der['dests'])
                        if target is None or not os.path.isfile(os.path.join(root, target)):
                            errors.append('%s: covers `%s`, no staged file or generated piece of that path' % (site, f))
                            continue
                    covered.setdefault(target, []).append(site)
    untagged = []
    for p in sorted(set(shaders) | (set(generated) & (seam | binds))):
        if p in marked or ((staged(p) or p in inputs or p in generated) and p in covered):
            continue
        does = [w for w, s in (('TRACES', seam), ('BINDS', binds)) if p in s]
        untagged.append((p, 'a shader of the derived set' + (' that ' + ' and '.join(does) if does else '')))
    counts = {q: len({n for (qq, n) in estimators if qq == q}) for q in ceilings}
    return {'counts': counts, 'estimators': estimators, 'untagged': untagged, 'errors': errors,
            'scopes': {'roots': len(der['roots']), 'set': len(shaders), 'seam': len(seam), 'binds': len(binds),
                       'read': len(tagged_files), 'generated': len(generated)},
            'ceilings': ceilings, 'roots': [(p, w, len(counted[p])) for p, w in der['roots']]}


def report(r, check, floors):
    fails = list(r['errors'])
    for p, why, n in r['roots']:
        print('SET %s %d files (%s)' % (p, n, why))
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
FORK = 'irisgl/thirdparty/ogre-next'
FORK_HLMS = FORK + '/Samples/Media/Hlms'
FORK_SSAO = FORK + '/Samples/Media/2.0/scripts/materials/Tutorial_SSAO'
FAKE_STAGE = ('    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/media/Hlms/Jahshaka" '
              '"${JAHSHAKA_MEDIA_DIR}/Hlms/Jahshaka"\n')
FAKE_FORK_PBS = ('    COMMAND ${CMAKE_COMMAND} -E copy_directory "${OGRE_NEXT_HLMS_SOURCE_DIR}/Pbs" '
                 '"${JAHSHAKA_MEDIA_DIR}/Hlms/Pbs"\n')
FAKE_FORK_SSAO = ('    COMMAND ${CMAKE_COMMAND} -E copy_directory "${OGRE_NEXT_SSAO_MATERIALS_DIR}" '
                  '"${JAHSHAKA_MEDIA_DIR}/2.0/scripts/materials/Tutorial_SSAO"\n')
FAKE_CMAKE = ('get_filename_component(_ogre_media_root "${OGRE_NEXT_HLMS_SOURCE_DIR}" DIRECTORY)\n'
              'set(OGRE_NEXT_SSAO_MATERIALS_DIR "${_ogre_media_root}/2.0/scripts/materials/Tutorial_SSAO")\n'
              'add_custom_command(OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/rq_a_spv.h"\n'
              '    COMMAND glslang -V "-I${CMAKE_CURRENT_SOURCE_DIR}/src/rayquery/include" '
              '"${CMAKE_CURRENT_SOURCE_DIR}/src/rayquery/rq_a.comp"   # the ray job\n'
              '    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/rayquery/rq_a.comp")\n'
              'add_custom_command(OUTPUT stamp\n'
              + FAKE_FORK_PBS + FAKE_STAGE + FAKE_FORK_SSAO
              + '    COMMAND ${CMAKE_COMMAND} -DPIECE=Lamp -DOUT=${JAHSHAKA_MEDIA_DIR}/Hlms/Jahshaka/Lamp_piece_ps.any\n'
              '            -DIN0=${CMAKE_CURRENT_SOURCE_DIR}/src/rayquery/include/jah_rq.glsl\n'
              '            -DIN1=${CMAKE_CURRENT_SOURCE_DIR}/src/rayquery/include/jah_lamp.glsl\n            -P "${WRAP}"\n'
              '    COMMAND ${CMAKE_COMMAND} -E rm -rf "${JAHSHAKA_MEDIA_DIR}/packs"\n'
              '    COMMAND ${CMAKE_COMMAND} -E chdir "${JAHSHAKA_MEDIA_DIR}/packs" ${CMAKE_COMMAND} -E tar xf "${Z}" -- '
              'Pack/Font.ttf\n'
              '    COMMENT "Staging")\n')
FAKE = {
    CEILINGS: '# quantity ceiling\npixel.diffuse 2\ncard.direct 1\npixel.ambient_visibility 1\n',
    FOG: 'constexpr ExtraPassSlot kExtraPassSlots[] = {\n    { "jah_probe_gather", "jahProbeIrradiance" },\n};\n',
    'irisgl/cmake/IncludeOgre.cmake': (
        'if(EXISTS "${JAH_IRISGL_DIR}/thirdparty/ogre-next/CMakeLists.txt")\n'
        '    set(_ogre_src_default "${JAH_IRISGL_DIR}/thirdparty/ogre-next")\nelse()\n'
        '    set(_ogre_src_default "$ENV{HOME}/Developer/engines/ogre-next")\nendif()\n'
        'set(OGRE_NEXT_SOURCE "${_ogre_src_default}" CACHE PATH "the fork (for its media)")\n'
        'set(OGRE_NEXT_HLMS_SOURCE_DIR "${OGRE_NEXT_SOURCE}/Samples/Media/Hlms")\n'
        'set(JAHSHAKA_MEDIA_DIR "${CMAKE_BINARY_DIR}/bin/media")   # the staged media\n'),
    FORK + '/CMakeLists.txt': '# the fork (pruned: thirdparty)\nset(OGRE_NEXT_SOURCE "/elsewhere")\n',
    ENGINE + '/src/rayquery/include/jah_rq.glsl': '#define JAH_RQ 1\n',
    ENGINE + '/src/rayquery/include/jah_trace.glsl': '// JAH_NOT_ESTIMATE( a helper: the trace call )\n#include "jah_rq.glsl"\n',
    ENGINE + '/src/rayquery/rq_a.comp': '// JAH_ESTIMATE( pixel.diffuse, probes )\n#include "jah_trace.glsl"\n',
    ENGINE + '/src/rayquery/rq_b.comp': '/* JAH_ESTIMATE( pixel.diffuse, fallback ) */\n#include "jah_rq.glsl"\n',
    ENGINE + '/src/rayquery/rq_c.comp': 'uniform sampler2D jahProbeIrradiance; // JAH_NOT_ESTIMATE( reads it to show it )\n',
    MEDIA + '/Hlms/Jahshaka/Card_cs.glsl': 'uniform texture2D cardRadiance;\n',
    ENGINE + '/src/OgreCard.cpp': '// JAH_ESTIMATE( card.direct, card_light ) covers Hlms/Jahshaka/Card_cs.glsl\n'
                                  'void relight() {}\n',
    ENGINE_CMAKE: FAKE_CMAKE,
    ENGINE + '/src/rayquery/include/jah_lamp.glsl': '#include "jah_rq.glsl"\nvoid lamp() {}\n',
    ENGINE + '/src/OgreLamp.cpp': '// JAH_NOT_ESTIMATE( a lamp ) covers Hlms/Jahshaka/Lamp_piece_ps.any, '
                                  'src/rayquery/include/jah_lamp.glsl\n'
                                  '// JAH_NOT_ESTIMATE( the seam ) covers src/rayquery/include/jah_rq.glsl\n',
    FORK_HLMS + '/Pbs/Any/Env_piece_ps.any': 'vulkan_layout( ogre_t3 ) uniform textureCube texEnvProbeMap;\n',
    ENGINE + '/src/OgrePbs.cpp': '// JAH_NOT_ESTIMATE( a fork piece ) covers Hlms/Pbs/Any/Env_piece_ps.any\n',
    FORK_SSAO + '/GLSL/SSAO_HS_ps.glsl': 'uniform texture2D depthTexture;\n',
    ENGINE + '/src/OgreChain.cpp': '// JAH_ESTIMATE( pixel.ambient_visibility, ssao ) covers '
                                   '2.0/scripts/materials/Tutorial_SSAO/GLSL/SSAO_HS_ps.glsl\n',
}
FAKE_FLOORS = {'roots': 4, 'set': 9, 'seam': 3, 'binds': 4, 'read': 10, 'generated': 1}


def expand_test():
    """a variable set to itself, and a cycle through two names, resolve to their real value in a counted number of calls
    (never a time): a name's values, each expanded once, and each result's own rest"""
    real, calls, bad = expand, [0], 0

    def counted(*a):
        calls[0] += 1
        if calls[0] > 100:
            raise OverflowError
        return real(*a)
    globals()['expand'] = counted
    try:
        for what, cvars in (
                ('two values of a variable set to itself', {'X': ['/real', '${X}', '${X}']}),
                ('a cycle through two names', {'X': ['${Y}', '${Y}'], 'Y': ['/real', '${X}', '${X}']})):
            calls[0] = 0
            try:
                got = expand('${X}/a', cvars)
            except OverflowError:
                got = 'stopped: over 100 calls'
            ok = got == ['/real/a']
            print('  self-test %s: %s - %s, %d calls' % ('ok  ' if ok else 'FAIL', what, got, calls[0]))
            bad += 0 if ok else 1
    finally:
        globals()['expand'] = real
    return bad


def self_test():
    """each violation reds the fake tree; its clean form passes"""
    cases = [
        ('the clean fake', {}, 0),
        ('a tag removed (completeness)', {ENGINE + '/src/rayquery/rq_b.comp': '#include "jah_rq.glsl"\n'}, 1),
        ('a seam includer through a chain untagged', {ENGINE + '/src/rayquery/rq_a.comp': '#include "jah_trace.glsl"\n'}, 2),
        ('a store reader untagged', {ENGINE + '/src/rayquery/rq_c.comp': 'uniform sampler2D jahProbeIrradiance;\n'}, 1),
        ('a staged file uncovered', {ENGINE + '/src/OgreCard.cpp': '// JAH_ESTIMATE( card.direct, card_light )\n'}, 1),
        ('a cover of a missing file', {ENGINE + '/src/OgreCard.cpp':
                                       '// JAH_ESTIMATE( card.direct, card_light ) covers Hlms/Jahshaka/Gone_cs.glsl\n'}, 2),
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
            '// JAH_NOT_ESTIMATE( a lamp ) covers Hlms/Jahshaka/Lamp_piece_ps.any, src/rayquery/include/jah_lamp.glsl, '
            'src/rayquery/rq_a.comp\n// JAH_NOT_ESTIMATE( the seam ) covers src/rayquery/include/jah_rq.glsl\n'}, 1),
        ('a shader that neither traces nor binds, unmarked (the set: every file)',
         {ENGINE + '/src/rayquery/include/jah_plain.glsl': 'vec3 jahPlain() { return vec3( 0.0 ); }\n'}, 1),
        ('a store bound under a new name, unmarked (binds: by the declaration)',
         {MEDIA + '/Hlms/Jahshaka/Alias_piece_ps.any': 'vulkan_layout( ogre_t5 ) uniform texture2DArray cardsAll;\n'}, 1),
        ('a staged seam uncovered (the seam is a generated piece\'s input)', {ENGINE + '/src/OgreLamp.cpp':
            '// JAH_NOT_ESTIMATE( a lamp ) covers Hlms/Jahshaka/Lamp_piece_ps.any, src/rayquery/include/jah_lamp.glsl\n'}, 1),
        ('a fork Hlms piece the engine stages, uncovered', {ENGINE + '/src/OgrePbs.cpp': '// moved\n'}, 1),
        ('a tag in the fork\'s staged bytes', {FORK_HLMS + '/Pbs/Any/Env_piece_ps.any':
            '// JAH_NOT_ESTIMATE( a fork piece )\nvulkan_layout( ogre_t3 ) uniform textureCube texEnvProbeMap;\n'}, 1),
        ('the fork\'s Hlms folder unstaged (no copy_directory): its cover names no staged file',
         {ENGINE_CMAKE: FAKE_CMAKE.replace(FAKE_FORK_PBS, '')}, 1),
        ('a new shader in a staged fork MATERIALS folder (a variable through get_filename_component), unmarked',
         {FORK_SSAO + '/GLSL/NewGi_ps.glsl': 'void main() {}\n'}, 1),
        ('a new shader in a new SUBFOLDER of a staged folder, unmarked',
         {FORK_SSAO + '/Vulkan/Deep/NewGi_ps.glsl': 'void main() {}\n'}, 1),
        ('a folder staged TOMORROW by a new copy_directory (no edit of the census), its shader unmarked',
         {ENGINE_CMAKE: FAKE_CMAKE.replace(FAKE_STAGE, FAKE_STAGE + '    COMMAND ${CMAKE_COMMAND} -E copy_directory '
                                           '"${_ogre_media_root}/Compute/NewGi" "${JAHSHAKA_MEDIA_DIR}/Compute/NewGi"\n'),
          FORK + '/Samples/Media/Compute/NewGi/NewGi_cs.glsl': 'void main() {}\n'}, 1),
        ('a folder staged through an ALIAS of the media variable, its shader unmarked (the fifth read\'s F2)',
         {ENGINE_CMAKE: 'set(_alias "${JAHSHAKA_MEDIA_DIR}")\n' + FAKE_CMAKE.replace(
             FAKE_STAGE, FAKE_STAGE + '    COMMAND ${CMAKE_COMMAND} -E copy_directory '
             '"${_ogre_media_root}/Compute/NewGi" "${_alias}/Compute/NewGi"\n'),
          FORK + '/Samples/Media/Compute/NewGi/NewGi_cs.glsl': 'void main() {}\n'}, 1),
        ('a folder staged to the media path SPELLED OUT, its shader unmarked (the fifth read\'s F4)',
         {ENGINE_CMAKE: FAKE_CMAKE.replace(FAKE_STAGE, FAKE_STAGE + '    COMMAND ${CMAKE_COMMAND} -E copy_directory '
                                           '"${_ogre_media_root}/Compute/NewGi" "${CMAKE_BINARY_DIR}/bin/media/NewGi"\n'),
          FORK + '/Samples/Media/Compute/NewGi/NewGi_cs.glsl': 'void main() {}\n'}, 1),
        ('a file( COPY ) to the media path spelled out, its shader unmarked (F4 by file())',
         {ENGINE_CMAKE: FAKE_CMAKE + 'file(COPY "${_ogre_media_root}/Compute/NewGi" DESTINATION '
                                     '"${CMAKE_BINARY_DIR}/bin/media/Compute")\n',
          FORK + '/Samples/Media/Compute/NewGi/NewGi_cs.glsl': 'void main() {}\n'}, 1),
        ('a staged folder whose source does not resolve (an unknown variable)',
         {ENGINE_CMAKE: FAKE_CMAKE.replace(FAKE_STAGE, FAKE_STAGE + '    COMMAND ${CMAKE_COMMAND} -E copy_directory '
                                           '"${NO_SUCH_DIR}/NewGi" "${JAHSHAKA_MEDIA_DIR}/NewGi"\n')}, 1),
        ('a media write the census cannot read (another verb)',
         {ENGINE_CMAKE: FAKE_CMAKE.replace(FAKE_STAGE, FAKE_STAGE + '    COMMAND ${CMAKE_COMMAND} -E create_symlink '
                                           '"${CMAKE_CURRENT_SOURCE_DIR}/media/Hlms/Jahshaka" "${JAHSHAKA_MEDIA_DIR}/X"\n')},
         1),
        ('a shader extracted from an archive into the media',
         {ENGINE_CMAKE: FAKE_CMAKE.replace('Pack/Font.ttf', 'Pack/Font.ttf Pack/NewGi_ps.glsl')}, 1),
        ('a shader the engine compiles from a new folder (named by its glslang rule), unmarked',
         {ENGINE_CMAKE: FAKE_CMAKE.replace('add_custom_command(OUTPUT stamp', 'add_custom_command(OUTPUT x\n    COMMAND '
                                           'glslang -V "${CMAKE_SOURCE_DIR}/shaders/new/gi.comp")\n'
                                           'add_custom_command(OUTPUT stamp'),
          'shaders/new/gi.comp': 'void main() {}\n'}, 1),
        ('the SSAO estimator uncovered (a fork materials file)', {ENGINE + '/src/OgreChain.cpp': '// moved\n'}, 2),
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
            if not ok and want == 0:
                for x in fails:
                    print('    ' + x)
            if what == 'the clean fake' and (excess != 1 or r['counts'] != {'pixel.diffuse': 2, 'card.direct': 1,
                                                                            'pixel.ambient_visibility': 1}):
                print('  self-test FAIL: the clean fake counts %s, excess %d (want pixel.diffuse 2, card.direct 1, '
                      'pixel.ambient_visibility 1, 1)' % (r['counts'], excess))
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
    bad = (expand_test() + self_test() + write_test()) if check else 0
    fails = report(census(root), check, FLOORS)
    if not check:
        return 0
    n = bad + len(fails)
    print('source.estimator_census: PASSED' if n == 0 else 'source.estimator_census: FAILED (%d)' % n)
    return 0 if n == 0 else 1


if __name__ == '__main__':
    sys.exit(main(sys.argv))
