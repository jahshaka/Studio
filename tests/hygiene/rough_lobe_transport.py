#!/usr/bin/env python3
# source.rough_lobe_transport (ROUGH-LOBE-HISTORY-1, V2 plan 1.8) - THE ROUGH LOBE's HISTORY IS CARRIED TO THE CURRENT VIEW,
# IN THE SHADER's OWN TEXT (irisgl engine/src/rayquery/rq_probe_integrate.comp). The estimator's law is proved on the
# update's pure function (irisgl engine/src/RoughLobeCarry.h) by engine.rough_lobe_transport; this row pins the shader's
# lines to that function and holds the laws only the shader's text can show.
#
# THE LAW, on the shader's code (comments stripped):
#   (1) ONE CALL SITE for each lobe evaluator (probeLobe, probeLobeBrute): NVIDIA stops inlining a large function called
#       twice (DOCS/traps/engine/hlms-and-shaders.md "ONE CALL SITE"); the two views are a LOOP OF TWO (a literal bound)
#       inside roughLobeNow, Vprev FIRST and V LAST (so gLobeFellBack is V's evaluation's).
#   (2) EACH EYE's OWN PREVIOUS CAMERA (multiview): Vprev and the carry's gate are built from jahEyeBefore( eye ) against
#       jahEyeNow( eye ), the pixel's own eye (the dispatch's z) - never a literal eye.
#   (3) THE UPDATE IS RoughLobeCarry.h's: the delta is roughLobeDelta's (carry ? now - atPrev : the literal 0), the history
#       is carried WHERE IT IS READ (roughHistoryPrev at roughAt, the pick's texel, + the delta: roughLobeCarried,
#       unclamped), and the blend takes the carried history (roughLobeMean's mix).
#   (4) AT REST NOTHING IS EVALUATED TWICE: the carry is gated on a history AND on the eye's view's BITS (eyeViewMoved,
#       floatBitsToUint) OR the history's surface (RLH1-S4: prevCount > 0u && ( eyeViewMoved( now, before ) || <the stored
#       word >> 8u, its normal and widened byte, differs from this word's> ): RoughLobeCarry.h roughLobeCarryGate) - never on
#       two evaluations agreeing; the bits are exactly those the
#       view vector reads (the position for a perspective eye, the forward for an orthographic one), so a PURE TURN keeps
#       the literal +0.0.
#   (5) THE SURFACE RIDES WITH THE HISTORY (2A): every rough-history store (imageStore( roughHistoryCur ) has a surface
#       store (imageStore( roughSurfCur ) in the SAME block - the hold copy, the zero, the refine's hold and target, the
#       main path.
#   (6) THE STORED WORD IS READ ONLY WITH A HISTORY, THE EYE's OWN (2A ruling 3; stage 3): roughSurfPrev is read as
#       `prevCount > 0u ? imageLoad( roughSurfPrev, ivec3( histAt, eye ) ).x : <this word>` (the texel the history was
#       validated at), or inside the pick's loop at `ivec3( <its footprint texel>, eye )` under `prevCount > 0u &&` - both on
#       the dispatch's eye's layer - or copied through at `at` by a hold (imageStore( roughSurfCur, at, imageLoad(
#       roughSurfPrev, at ) )); nowhere else. The gate compares the word >> 8u (the normal and the widened byte).
#   (7) THE HISTORY SIDE's ROUGHNESS IS roughLobeHistRough's SELECT (2A; RLH1-S4): `( <stored> >> 24u ) != <this widened
#       byte> ? <its decode> : roughness` - the widened alpha the history was blended at, this pixel's own where the widened
#       bytes are equal (a walk without a normal map is stage 1's evaluation),
#       passed to roughLobeNow beside roughness; inside, the evaluation's roughness is a SELECT on the loop's counter
#       (`k == 0 ? roughPrev : roughness`: never an array indexed by it, CODING_RULES § 2).
#   (8) THE PICK's LOOP (stage 3): one loop over the 2 x 2 footprint with the literal bound 4, its texel
#       `<corner> + ivec2( i & 1, i >> 1 )`, bounds-tested against the eye's size before any read, no `[` indexed by its
#       counter (CODING_RULES § 2), every imageLoad in it at `ivec3( <texel>, eye )` (the eye's own layer), and the
#       pick read only under a history (`prevCount > 0u &&`).
#   (9) THE FACING CODE IS ONE FUNCTION, MIRRORED (stage 3): jah_probe_history.glsl's jahFacingCode (jahOctEncode, each
#       axis `* 255.0 + 0.5`, y `<< 8u`) is called ONCE in the shader, the word `<own byte> | ( jahFacingCode( pixelNormal )
#       << 8u ) | ( <widened byte> << 24u )` is what every non-copy surface store writes; RoughLobeCarry.h's roughFacingCode
#       has the same quantisation and its
#       kRoughFacingCos is the shader's kFacingCos.
#   (10) THE DIFFUSE READS THE SAME PICK (stage 3, the lead's rulings 4 and 10): the pick runs BEFORE the diffuse's history
#       is used (above the young reach) and, where it moved off histAt, the diffuse's mean `prev` is re-read from the picked
#       texel's word (`any( notEqual( roughAt, histAt ) )`) - its count stays histAt's; where no texel is the own surface
#       the history RESTARTS (`all( equal( roughAt, histAt ) )` -> prevCount = 0u): prevCount is otherwise never
#       re-assigned.
#   (11) A STILL PIXEL NEVER RESTARTS AT REST (RLH1-S4, the lead's ruling 14 of spikes/rlh1-s3/RULINGS.md): the restart
#       lies INSIDE the block of `if( prevCount > 0u && !jahRoughOwnSurface( <the stored word>, <this word>, pixelNormal ) )`
#       - the stored word (6)'s read at histAt - so at rest, where histAt is the pixel itself and its word is unchanged
#       (the own byte and the facing are the surface's), the test holds and no restart is reached.
#   (12) THE WORD's BYTE IS THE SURFACE's OWN ROUGHNESS (RLH1-S4, the lead's ruling 4 of spikes/rlh1-s4/RULINGS.md): the
#       word's low byte is read from the prepass's own-roughness target (gBufOwnRough, a sampler2DArray: the eye's layer)
#       and never from the shadow / roughness target, whose alpha the geometric specular AA widened by the view; the host
#       piece (JahOwnRough_piece_ps.any) writes that target from pixelData.roughness in custom_ps_posSampleNormal, and the
#       fork's body inserts that hook AFTER SampleRoughnessMap and BEFORE the widening (its jahKernel).
#   (13) THE HISTORY SIDE's NORMAL (RLH1-S4, the lead's rulings 7 and 13: the lobe's history TRANSPORTED, never refused):
#       `( <stored surface> & 0xFFFFu ) != ( ( <this word> >> 8u ) & 0xFFFFu ) ? jahFacingOf( <it> ) : pixelNormal`, passed as
#       roughLobeNow's Nprev; inside, the evaluation's normal is a SELECT on the loop's counter (`k == 0 ? Nprev : N`) and
#       no evaluator is called with N directly - so a normal-mapped history is carried to this pixel's normal.
# THE NEW PHOTON's INTEGRATE (irisgl engine/media/Hlms/Jahshaka/JahPhotonIntegrate_cs.glsl, photon.module 1) is held to the laws that
# outlive that history (fresh_faults; it carries nothing to the view: a mean of ten frames, its lag measured in the lead repo's
# spikes/photon-rewrite/P4-REPORT-B.md):
#   (N1) ONE CALL SITE of the lobe's draw (lobeDraw, inside the template's @foreach over a literal count) and of the far cache's read.
#   (N2) EACH EYE's OWN PREVIOUS CAMERA: the history's point goes through photonLastEye( eye ), the dispatch's own, never a literal eye.
#   (N3) EACH EYE's OWN LAYER: every read and store of a screen texture or of the history names `eye`, never a literal.
#   (N4) LITERAL LOOP BOUNDS: every `for` and @foreach counts to a literal (or to a select of two literals), and no array is indexed by one.
# A NEGATIVE CONTROL runs first: the shader's bare form (the history blended as read, one evaluation) must fail every law.
import os, re, sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else '.'
SHADER = os.path.join(ROOT, 'irisgl', 'engine', 'src', 'rayquery', 'rq_probe_integrate.comp')
HISTORY = os.path.join(ROOT, 'irisgl', 'engine', 'src', 'rayquery', 'include', 'jah_probe_history.glsl')
CARRY = os.path.join(ROOT, 'irisgl', 'engine', 'src', 'RoughLobeCarry.h')
OWN_PIECE = os.path.join(ROOT, 'irisgl', 'engine', 'media', 'Hlms', 'Jahshaka', 'JahOwnRough_piece_ps.any')
PBS_BODY = os.path.join(ROOT, 'irisgl', 'thirdparty', 'ogre-next', 'Samples', 'Media', 'Hlms', 'Pbs', 'Any', 'Main',
                        '800.PixelShader_piece_ps.any')


def strip(text):
    """// and /* */ comments blanked, newlines kept"""
    out, i, n = [], 0, len(text)
    while i < n:
        if text.startswith('//', i):
            j = text.find('\n', i)
            i = n if j < 0 else j
        elif text.startswith('/*', i):
            j = text.find('*/', i + 2)
            j = n if j < 0 else j + 2
            out.append('\n' * text.count('\n', i, j))
            i = j
        else:
            out.append(text[i])
            i += 1
    return ''.join(out)


def body_of(text, name):
    """the text of function `name`'s body (its definition: a return type before the name), or None"""
    m = re.search(r'\b(?:vec3|vec4|float|bool|void|uint)\s+' + name + r'\s*\(', text)
    if not m:
        return None
    i = text.index('{', m.end())
    depth = 0
    for j in range(i, len(text)):
        if text[j] == '{':
            depth += 1
        elif text[j] == '}':
            depth -= 1
            if depth == 0:
                return text[i:j + 1]
    return None


def block_of(text, i):
    """the text of the innermost { } block around position i"""
    depth, a = 0, 0
    for j in range(i, -1, -1):
        if text[j] == '}':
            depth += 1
        elif text[j] == '{':
            if depth == 0:
                a = j
                break
            depth -= 1
    depth = 0
    for j in range(i, len(text)):
        if text[j] == '{':
            depth += 1
        elif text[j] == '}':
            if depth == 0:
                return text[a:j + 1]
            depth -= 1
    return text[a:]


def open_of(text, i):
    """the index of the { that opens the innermost block around position i, or -1"""
    depth = 0
    for j in range(i, -1, -1):
        if text[j] == '}':
            depth += 1
        elif text[j] == '{':
            if depth == 0:
                return j
            depth -= 1
    return -1


WORD = (r'\buint\s+(\w+)\s*=\s*(\w+)\s*\|\s*\(\s*jahFacingCode\s*\(\s*pixelNormal\s*\)\s*<<\s*8u\s*\)\s*\|\s*\(\s*(\w+)\s*<<\s*24u'
        r'\s*\)\s*;')   # the word: <own byte> | ( <the normal's code> << 8u ) | ( <the widened byte> << 24u )


def own_byte_faults(code, piece, body):
    """(12): the word's byte from gBufOwnRough; the host piece writes it before the fork's widening"""
    out = []
    wn = re.search(WORD, code)
    sd = re.search(r'\buint\s+' + wn.group(2) + r'\s*=([^;]*);', code) if wn else None
    if not re.search(r'\buniform\s+sampler2DArray\s+gBufOwnRough\s*;', code) or not sd or \
            not re.fullmatch(r'\s*uint\s*\(\s*clamp\s*\(\s*texture\s*\(\s*gBufOwnRough\s*,\s*uv\s*\)\s*\.x\s*,\s*0\.0\s*,\s*1\.0\s*\)'
                             r'\s*\*\s*255\.0\s*\+\s*0\.5\s*\)\s*', sd.group(1)):
        out.append("(12) the word's byte is not uint( clamp( texture( gBufOwnRough, uv ).x, 0.0, 1.0 ) * 255.0 + 0.5 ) "
                   "(the own-roughness target, a sampler2DArray)")
    p = strip(piece)
    hook = re.search(r'@piece\(\s*custom_ps_posSampleNormal\s*\)(.*?)@end', p, re.S)
    if not hook or not re.search(r'\boutPs_ownRough\s*=[^;]*\bpixelData\.roughness\b', hook.group(1)) or \
            not re.search(r'@property\(\s*hlms_prepass\b', p):
        out.append('(12) JahOwnRough_piece_ps.any does not write outPs_ownRough from pixelData.roughness in '
                   'custom_ps_posSampleNormal under hlms_prepass')
    a = body.find('@insertpiece( SampleRoughnessMap )')
    b = body.find('@insertpiece( custom_ps_posSampleNormal )')
    c = body.find('jahKernel')
    if not (0 <= a < b < c):
        out.append("(12) the fork's body does not insert custom_ps_posSampleNormal after SampleRoughnessMap and before the "
                   "widening (jahKernel): %d, %d, %d" % (a, b, c))
    return out


def faults(src, history='', carry='', piece='', pbs_body=''):
    code = strip(src)
    out = own_byte_faults(code, piece, pbs_body)
    for fn in ('probeLobe', 'probeLobeBrute'):
        defs = len(re.findall(r'\bvec3\s+' + fn + r'\s*\(', code))
        calls = len(re.findall(r'\b' + fn + r'\s*\(', code)) - defs
        if calls != 1:
            out.append('(1) %s has %d call sites (one: the loop of two inside roughLobeNow)' % (fn, calls))
    body = body_of(code, 'roughLobeNow') or ''
    if not re.search(r'\bfor\s*\(\s*int\s+(\w+)\s*=\s*0\s*;\s*\1\s*<\s*2\s*;', body):
        out.append('(1) roughLobeNow holds no loop of two with a literal bound')
    if not re.search(r'\b\w+\s*==\s*0\s*\?\s*Vprev\s*:\s*V\b', body):
        out.append('(1) roughLobeNow does not evaluate Vprev first and V last')
    if not re.search(r'\bfloat\s+\w+\s*=\s*\w+\s*==\s*0\s*\?\s*roughPrev\s*:\s*roughness\s*;', body):
        out.append("(7) roughLobeNow's evaluation roughness is not the select k == 0 ? roughPrev : roughness")
    if 'probeLobe' not in body:
        out.append('(1) the lobe evaluators are not called inside roughLobeNow')
    if re.search(r'\bjahEye(?:Before|Now)\s*\(\s*\d', code):
        out.append('(2) jahEyeBefore / jahEyeNow is called with a literal eye (one-eye-only)')
    mb = re.search(r'\bJahEye\s+(\w+)\s*=\s*jahEyeBefore\s*\(\s*eye\s*\)', code)
    mn = re.search(r'\bJahEye\s+(\w+)\s*=\s*jahEyeNow\s*\(\s*eye\s*\)', code)
    if not re.search(r'\bint\s+eye\s*=\s*int\s*\(\s*gl_GlobalInvocationID\.z\s*\)', code):
        out.append("(2) the pixel's eye is not the dispatch's z")
    if not mb or not mn:
        out.append("(2) no previous / current camera is taken as jahEyeBefore( eye ) / jahEyeNow( eye ) in main")
    else:
        before, now = mb.group(1), mn.group(1)
        call = re.search(r'\broughLobeNow\s*\(([^;]*)\)\s*;', code[mb.end():])
        args = call.group(1) if call else ''
        if not re.search(r'\btoEyeOf\s*\(\s*' + before + r'\s*,', args):
            out.append("(2) the carried roughLobeNow's Vprev is not toEyeOf( %s, ... )" % before)
        if not re.search(r'\beyeViewMoved\s*\(\s*' + now + r'\s*,\s*' + before + r'\s*\)', args):
            out.append("(2) the carry's gate is not eyeViewMoved( %s, %s )" % (now, before))
        gate = re.search(r'prevCount\s*>\s*0u\s*&&\s*\(\s*eyeViewMoved\s*\(\s*' + now + r'\s*,\s*' + before +
                         r'\s*\)\s*\|\|\s*(\w+)\s*\)', args)
        # (4) the gate's second term: the history's surface (its word >> 8u: the normal and the widened byte) against this
        # pixel's; (6) the stored word read with a history at histAt; (7) the history side's roughness the stored widened
        # byte's decode where it differs, else this roughness; (13) the history side's normal the stored code's decode
        # where it differs, else this normal - each from the stored word (6) and this pixel's word (WORD)
        wn = re.search(WORD, code)
        moved_ = re.search(r'\bbool\s+' + gate.group(1) + r'\s*=\s*(\w+)\s*!=\s*\(\s*(\w+)\s*>>\s*8u\s*\)\s*;', code) \
            if gate else None
        surf = re.search(r'\buint\s+' + moved_.group(1) + r'\s*=\s*(\w+)\s*>>\s*8u\s*;', code) if moved_ else None
        if not gate or not moved_ or not surf or not wn or moved_.group(2) != wn.group(1):
            out.append("(4) the carry is not gated on a history (prevCount > 0u) and ( the moved view || the history's "
                       "surface - its word >> 8u: the normal and the widened byte - differs from this word's )")
        else:
            stored, hist = surf.group(1), moved_.group(1)
            if not re.search(r'\buint\s+' + stored + r'\s*=\s*prevCount\s*>\s*0u\s*\?\s*imageLoad\s*\(\s*roughSurfPrev\s*,'
                             r'\s*ivec3\s*\(\s*histAt\s*,\s*eye\s*\)\s*\)\s*\.x\s*:\s*' + wn.group(1) + r'\s*;', code):
                out.append("(6) the stored word is not read as prevCount > 0u ? imageLoad( roughSurfPrev, ivec3( histAt, "
                           "eye ) ).x : <this word>, the gate's surface its word >> 8u")
            sel = re.search(r'\bfloat\s+(\w+)\s*=\s*\(\s*' + stored + r'\s*>>\s*24u\s*\)\s*!=\s*' + wn.group(3) +
                            r'\s*\?[^;:]*\b' + stored + r'\s*>>\s*24u[^;:]*:\s*roughness\s*;', code)
            if not sel or not re.search(r'\broughness\s*,\s*' + sel.group(1) + r'\s*,', args):
                out.append("(7) the history side's roughness is not the select <the stored widened byte differs> ? <its "
                           "decode> : roughness, passed beside roughness")
            nsel = re.search(r'\bvec3\s+(\w+)\s*=\s*\(\s*' + hist + r'\s*&\s*0xFFFFu\s*\)\s*!=\s*\(\s*\(\s*' + wn.group(1) +
                             r'\s*>>\s*8u\s*\)\s*&\s*0xFFFFu\s*\)\s*\?\s*jahFacingOf\s*\(\s*' + hist +
                             r'\s*&\s*0xFFFFu\s*\)\s*:\s*pixelNormal\s*;', code)
            if not nsel or not re.match(r'\s*pixelNormal\s*,\s*' + nsel.group(1) + r'\s*,', args):
                out.append("(13) the history side's normal is not the select <the stored code differs> ? jahFacingOf( "
                           "<it> ) : pixelNormal, passed as roughLobeNow's Nprev")
    if not re.search(r'\bvec3\s+roughLobeNow\s*\(\s*vec3\s+N\s*,\s*vec3\s+Nprev\s*,', code) or \
            not re.search(r'\bvec3\s+(\w+)\s*=\s*\w+\s*==\s*0\s*\?\s*Nprev\s*:\s*N\s*;', body) or \
            re.search(r'\bprobeLobe(?:Brute)?\s*\(\s*N\s*,', body):
        out.append("(13) roughLobeNow does not evaluate the history side at Nprev and now at N (the select k == 0 ? Nprev : "
                   "N, the evaluators called with it)")
    # (8) the pick's loop: the one literal-bound loop of four that reads roughSurfPrev
    pick = None
    for m in re.finditer(r'\bfor\s*\(\s*int\s+(\w+)\s*=\s*0\s*;\s*\1\s*<\s*(\w+)\s*;', code):
        b = block_of(code, code.index('{', m.end()) + 1)
        if 'roughSurfPrev' in b:
            pick = (m, b)
    if not pick:
        out.append('(8) no pick loop over the footprint reads roughSurfPrev')
    else:
        m, b = pick
        i = m.group(1)
        if m.group(2) != '4':
            out.append('(8) the pick loop has no literal bound 4 (%s)' % m.group(2))
        tex = re.search(r'\bivec2\s+(\w+)\s*=\s*\w+\s*\+\s*ivec2\s*\(\s*' + i + r'\s*&\s*1\s*,\s*' + i + r'\s*>>\s*1\s*\)\s*;', b)
        if not tex:
            out.append("(8) the pick's texel is not <corner> + ivec2( i & 1, i >> 1 )")
        else:
            c = tex.group(1)
            first = b.find('imageLoad')
            bounds = re.search(r'lessThan\s*\(\s*' + c + r'\s*,\s*ivec2\s*\(\s*0\s*\)\s*\)[^;]*greaterThanEqual\s*\(\s*' + c + r'\s*,', b)
            if not bounds or (first >= 0 and bounds.start() > first):
                out.append("(8) the pick's texel is not bounds-tested against the eye's size before its reads")
            reads = re.findall(r'imageLoad\s*\(\s*\w+\s*,([^;]*)', b)
            off = [r for r in reads if not re.match(r'\s*ivec3\s*\(\s*' + c + r'\s*,\s*eye\s*\)', r)]
            if not reads or off:
                out.append("(8) a read in the pick loop is not at ivec3( %s, eye ): %s" % (c, '; '.join(r.strip()[:40] for r in off)))
        if re.search(r'\[[^\]]*\b' + i + r'\b[^\]]*\]', b):
            out.append('(8) an array is indexed by the pick loop\'s counter')
        head = code[:m.start()]
        guard = head.rfind('if')
        if guard < 0 or not re.match(r'if\s*\(\s*prevCount\s*>\s*0u\s*&&', head[guard:]):
            out.append('(8) the pick is not read under a history (if( prevCount > 0u && ... ))')
    loads = [(mm.start(), mm.group(1)) for mm in re.finditer(r'imageLoad\s*\(\s*roughSurfPrev\s*,([^;]*);', code)]
    inloop = (lambda at: pick is not None and pick[1] in block_of(code, at) and
              code.find(pick[1]) <= at < code.find(pick[1]) + len(pick[1]))
    stray = [l for at, l in loads if not re.match(r'\s*ivec3\s*\(\s*histAt\s*,\s*eye\s*\)\s*\)\s*\.x\s*:', l)
             and not re.match(r'\s*at\s*\)\s*\)', l)
             and not (inloop(at) and re.match(r'\s*ivec3\s*\(\s*\w+\s*,\s*eye\s*\)\s*\)\s*\.x\s*$', l))]
    if not loads or stray:
        out.append('(6) roughSurfPrev is read %s' % ('nowhere' if not loads else 'elsewhere: ' + '; '.join(s.strip()[:60] for s in stray)))
    # (9) the facing code: one call in the shader, the word in every non-copy surface store, H and C quantise alike
    calls = re.findall(r'\bjahFacingCode\s*\(', code)
    if len(calls) != 1:
        out.append('(9) jahFacingCode is called %d times in the shader (one: the word)' % len(calls))
    wn = re.search(WORD, code)
    stores = re.findall(r'imageStore\s*\(\s*roughSurfCur\s*,\s*at\s*,([^;]*);', code)
    bad = [x for x in stores if 'roughSurfPrev' not in x and not re.match(r'\s*uvec4\s*\(\s*0u\s*\)', x)
           and not (wn and re.match(r'\s*uvec4\s*\(\s*' + wn.group(1) + r'\s*\)', x))]
    if not wn or not stores or bad:
        out.append('(9) a surface store does not write the word (own | normal << 8u | widened << 24u): %s' % '; '.join(x.strip()[:40] for x in bad))
    ys = re.search(r'\byoungFrames\b', code)
    re_read = re.search(r'if\s*\(\s*any\s*\(\s*notEqual\s*\(\s*roughAt\s*,\s*histAt\s*\)\s*\)[^)]*\)[^;]*\)\s*\)?\s*'
                        r'prev\s*=\s*clamp\s*\(', code)
    if not pick or not re_read or not ys or not (pick[0].start() < re_read.start() < ys.start()):
        out.append("(10) the diffuse's mean is not re-read at the pick's texel (if( any( notEqual( roughAt, histAt ) ) ... ) "
                   "prev = clamp( ... )) before the young reach uses the history")
    sets = [mm.start() for mm in re.finditer(r'(?<!uint )\bprevCount\s*=(?!=)', code)]
    restart = re.search(r'if\s*\(\s*all\s*\(\s*equal\s*\(\s*roughAt\s*,\s*histAt\s*\)\s*\)\s*\)\s*\{\s*prevCount\s*=\s*0u\s*;', code)
    if not restart or len(sets) != 2 or not any(restart.start() < x < restart.end() for x in sets):
        out.append('(10) prevCount is not histAt\'s count but for the restart (if( all( equal( roughAt, histAt ) ) ) '
                   '{ prevCount = 0u; ... }: one N, and no other surface\'s history)')
    # (11) the restart inside the guard: the if that opens the restart's enclosing block is the own-surface test on the
    # stored word at histAt (6) against this pixel's word
    stored = re.search(r'\buint\s+(\w+)\s*=\s*prevCount\s*>\s*0u\s*\?\s*imageLoad\s*\(\s*roughSurfPrev\s*,\s*ivec3\s*\(\s*histAt'
                       r'\s*,\s*eye\s*\)\s*\)\s*\.x\s*:\s*(\w+)\s*;', code)
    o = open_of(code, restart.start() - 1) if restart else -1
    head = code[:o].rstrip() if o > 0 else ''
    k = head.rfind('if')
    guard = re.fullmatch(r'if\s*\(\s*prevCount\s*>\s*0u\s*&&\s*!\s*jahRoughOwnSurface\s*\(\s*(\w+)\s*,\s*(\w+)\s*,\s*pixelNormal'
                         r'\s*\)\s*\)', head[k:]) if k >= 0 else None
    if not restart or not stored or not guard or guard.group(1) != stored.group(1) or guard.group(2) != stored.group(2):
        out.append('(11) the restart is not inside if( prevCount > 0u && !jahRoughOwnSurface( <the stored word at histAt>, '
                   '<this word>, pixelNormal ) ): a still pixel could restart at rest')
    h, c_ = strip(history), strip(carry)
    hb = body_of(h, 'jahFacingCode') if re.search(r'\buint\s+jahFacingCode\s*\(', h) else None
    if not hb or not re.search(r'jahOctEncode\s*\(\s*n\s*\)\s*\*\s*0\.5\s*\+\s*0\.5', hb) or \
            not re.search(r'\*\s*255\.0\s*\+\s*0\.5', hb) or not re.search(r'<<\s*8u', hb):
        out.append("(9) jah_probe_history.glsl's jahFacingCode is not the octahedral code, * 255.0 + 0.5 an axis, y << 8u")
    cb = re.search(r'roughFacingCode\s*\([^)]*\)\s*\{(.*?)\n\}', c_, re.S)
    if not cb or not re.search(r'\*\s*0\.5f\s*\+\s*0\.5f', cb.group(1)) or \
            not re.search(r'\*\s*255\.0f\s*\+\s*0\.5f', cb.group(1)) or not re.search(r'<<\s*8u', cb.group(1)):
        out.append("(9) RoughLobeCarry.h's roughFacingCode does not quantise as the shader (* 255 + 0.5 an axis, y << 8u)")
    kh = re.search(r'\bkFacingCos\s*=\s*([0-9.]+)', h)
    kc = re.search(r'\bkRoughFacingCos\s*=\s*([0-9.]+)f', c_)
    if not kh or not kc or float(kh.group(1)) != float(kc.group(1)):
        out.append('(9) the shader\'s kFacingCos and RoughLobeCarry.h\'s kRoughFacingCos differ (%s, %s)' %
                   (kh.group(1) if kh else None, kc.group(1) if kc else None))
    hs = [m.start() for m in re.finditer(r'imageStore\s*\(\s*roughHistoryCur\b', code)]
    unpaired = [code.count('\n', 0, i) + 1 for i in hs if 'roughSurfCur' not in block_of(code, i)]
    if not hs or unpaired:
        out.append('(5) a rough-history store has no surface store in its block (code lines %s)' % (unpaired or 'none found'))
    print('(5) the rough-history stores found: %d, each with its surface store: %d' % (len(hs), len(hs) - len(unpaired)))
    sig = re.search(r'\bvec3\s+roughLobeNow\s*\(([^)]*)\)', code)
    delta = re.search(r'\bout\s+vec3\s+(\w+)\s*$', sig.group(1).strip()) if sig else None
    if not delta:
        out.append('(3) roughLobeNow returns no delta (an out vec3)')
    elif not re.search(r'\b' + delta.group(1) + r'\s*=\s*carry\s*\?\s*now\s*-\s*\w+\s*:\s*vec3\s*\(\s*0\.0\s*\)\s*;', body):
        out.append("(3) the delta is not roughLobeDelta's: carry ? now - atPrev : vec3( 0.0 )")
    if not re.search(r'\bivec2\s+roughAt\s*=\s*histAt\s*;', code) or \
            not re.search(r'unpackRgbShared\s*\(\s*imageLoad\s*\(\s*roughHistoryPrev\s*,\s*ivec3\s*\(\s*roughAt\s*,\s*eye\s*\)\s*\)'
                          r'\s*\.x\s*\)\s*\+\s*lobeDelta\b', code):
        out.append('(3) the history read at roughAt (histAt unless the pick moves it) is not carried by the delta where it '
                   'is read (roughLobeCarried)')
    if not re.search(r'\bvec3\s+meanLobe\s*=\s*mix\s*\(\s*prevLobe\s*,\s*lobe\s*,\s*blend\s*\)', code):
        out.append("(3) the blend is not roughLobeMean's: mix( prevLobe (the carried history), lobe, blend )")
    moved = re.search(r'\bbool\s+eyeViewMoved\s*\([^)]*\)\s*\{([^}]*)\}', code)
    mb_ = moved.group(1) if moved else ''
    if 'floatBitsToUint' not in mb_:
        out.append("(4) eyeViewMoved does not compare the cameras' bits")
    # (4) A PURE TURN IS NO MOVE: the perspective branch compares the position alone, the orthographic the forward alone -
    # a perspective camera that only turned keeps the literal +0.0 (the same V at every point)
    if not re.search(r'\.perspective\s*<\s*0\.5\s*\?[^:]*\bfwd\b[^:]*:[^;]*\bcamPos\b[^;]*;', mb_) or \
            re.search(r':[^;]*\bfwd\b[^;]*;', mb_.split('?', 1)[-1] if '?' in mb_ else ''):
        out.append("(4) eyeViewMoved's perspective branch does not read the position alone (a pure turn would carry)")
    return out


BARE = '''
bool gLobeFellBack = false;
vec3 probeLobe( vec3 N, vec3 V ) { gLobeFellBack = false; return V; }
vec3 probeLobeBrute( vec3 N, vec3 V ) { gLobeFellBack = false; return V; }
vec3 roughLobeNow( vec3 N, vec3 V, float roughness, vec3 diffuse )
{
	gLobeFellBack = true;
	const vec3 lobe = roughness > 1.5 ? probeLobeBrute( N, V ) : probeLobe( N, V );
	return lobe;
}
void main()
{
	const vec3 lobe = roughLobeNow( N, V, roughness, d );
	const vec3 prevLobe = prevCount > 0u ? unpackRgbShared( imageLoad( roughHistoryPrev, ivec3( histAt, eye ) ).x ) : vec3( 0.0 );
	vec3 meanLobe = mix( prevLobe, lobe, blend );
	imageStore( roughHistoryCur, at, uvec4( packRgbShared( meanLobe, 0.5 ), 0u, 0u, 0u ) );
}
'''


FRESH = os.path.join(ROOT, 'irisgl', 'engine', 'media', 'Hlms', 'Jahshaka', 'JahPhotonIntegrate_cs.glsl')


def fresh_faults(src):
    """the laws (N1) to (N4) on the new integrate's text"""
    code, bad = strip(src), []
    calls = len(re.findall(r'(?<!LobeDraw )\blobeDraw\s*\(', code))
    if calls != 1 or len(re.findall(r'\bphotonFarRead\s*\(', code)) != 1:
        bad.append('(N1) lobeDraw or photonFarRead has not one call site')
    if not re.search(r'=\s*photonLastEye\(\s*eye\s*\)', code) or re.search(r'photon(Last)?Eye\(\s*\d', code):
        bad.append('(N2) the history is not read through the eye\'s own previous camera')
    body = code[code.index('void main()'):]
    fetches = re.findall(r'jahPhotonFetch\(\s*\w+,\s*\w+,\s*([^)]*?)\s*\)', body)
    stores = re.findall(r'imageStore\(\s*\w+,\s*([^,]*(?:,[^,]*)?)\),', body)
    if len(fetches) < 4 or any(e != 'eye' for e in fetches) or len(stores) < 5 or any(not re.fullmatch(r'jahPhotonAt\( px, eye ', x) for x in stores):
        bad.append('(N3) a screen read or store does not name the dispatch\'s eye: %s %s' % (fetches, stores))
    for bound in re.findall(r'\bfor\(\s*int \w+ = 0;\s*\w+ < ([^;&]+?)(?:\s*&&[^;]*)?;', body):
        if not re.fullmatch(r'\d+|\(.*\? \d+ : \d+ \)', bound.strip()):
            bad.append('(N4) a loop\'s bound is not literal: ' + bound)
    if re.search(r'@foreach\(\s*[^\d\s]', code) or re.search(r'\b(?:draw|light)\s*\[', code):
        bad.append('(N4) a @foreach counts to a name, or a draw is indexed')
    return bad


def main():
    fresh = open(FRESH, encoding='utf-8').read()
    bare = fresh.replace('photonLastEye( eye )', 'photonLastEye( 0 )').replace('jahPhotonFetch( lastRough, q, eye )', 'jahPhotonFetch( lastRough, q, 0 )')
    if len(fresh_faults(bare)) != 2:
        print('FAIL: negative control: the new integrate with one eye\'s camera and layer passed: %s' % fresh_faults(bare))
        return 1
    if fresh_faults(fresh):
        print('FAIL: the new integrate: ' + '; '.join(fresh_faults(fresh)))
        return 1
    inputs = (SHADER, HISTORY, CARRY, OWN_PIECE, PBS_BODY)
    if not all(os.path.exists(f) for f in inputs):
        print('FAIL: missing: %s' % ', '.join(f for f in inputs if not os.path.exists(f)))
        return 1
    history, carry = open(HISTORY, encoding='utf-8').read(), open(CARRY, encoding='utf-8').read()
    piece, body = open(OWN_PIECE, encoding='utf-8').read(), open(PBS_BODY, encoding='utf-8', newline='').read()
    neg = faults(BARE, history, carry, piece, body)
    missed = [law for law in ('(1)', '(2)', '(3)', '(4)', '(5)', '(6)', '(7)', '(8)', '(9)', '(10)', '(11)', '(12)', '(13)')
              if not any(f.startswith(law) for f in neg)]
    if missed:
        print('FAIL: negative control: the bare form passed law(s) %s: %s' % (' '.join(missed), neg))
        return 1
    print('ok: negative control - the bare form is refused (%d faults)' % len(neg))
    found = faults(open(SHADER, encoding='utf-8').read(), history, carry, piece, body)
    for f in found:
        print('FAIL: rq_probe_integrate.comp: ' + f)
    print('source.rough_lobe_transport: %s' % ('FAILED' if found else 'PASSED'))
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
