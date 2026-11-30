#!/usr/bin/env python3
# source.feedback_pending_carry (MATERIAL-SWAP-1 stages 2-3, FEEDBACK-ORDER-1 1b-1c) - EVERY BRICK KEEPS ITS PENDING MOVE AND
# ITS AGE.
#
# WHY: a brick's would-move ([3], its fraction [6]) was zeroed at every (re)start, stop and resume, and ACCUM returned for an
# ACTIVE brick, so no brick held the move its sources made since its last pass (PhotonBrickFeedback_cs.glsl); stage 3's
# selection (the pool spent by residual) reads that pending move and each brick's AGE (the light frames it was active since
# its last listing). Stage 3 answers the two questions of the lead's ruling (b) on stage 2: the STOP KEEPS [3] / [6] (the
# stop frame's own sources' moves count toward its resume), and ACCUM skips a PASSED brick's OWN move (the stop's tail bound
# covers its own series: kept, it would stop the brick just under its resume threshold).
#
# THE LAW, in irisgl/engine/media/Photon/Voxel/PhotonBrickFeedback_cs.glsl:
#   (1) THE AGE: FB_AGE is word 0's bits 13-20; every write of word 0 carries, zeroes or counts it (its expression names
#       FB_AGE) - but SHIFT's slab brick, a fresh brick (1u | FB_CLEARED: age 0); the LISTINGS (the writes that set FB_RAN:
#       SELECT, REGION) zero it; CLEAR adds one (saturating) to an ACTIVE brick alone;
#   (2) THE PENDING MOVE: [3] and [6] are zeroed in SELECT's and REGION's listing (REGION's for an ACTIVE brick: a stopped
#       one keeps its would-move since its stop, which its resume reads) and nowhere else - never in PRE, never in POST;
#       ACCUM has no return for an ACTIVE brick and skips the own entry of its own passed section.
# A NEGATIVE CONTROL runs first: the base's writers (|= FB_RAN, PRE's, the stop's and the resume's zeroing, ACCUM's active
# return) must be refused, the rule's must pass.
import os, re, sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else '.'
SHADER = 'media/Photon/Voxel/PhotonBrickFeedback_cs.glsl'
WORD0 = re.compile(r'fbState\[\s*(s|sw|FB_W \* idx|FB_W \* i)\s*\]\s*(\|?=)\s*([^;]*);')
ZERO36 = re.compile(r'fbState\[\s*(s|sw|FB_W \* idx|FB_W \* i)\s*\+\s*([36])u\s*\]\s*=\s*0u\s*;')


def strip_comments(text):
    return '\n'.join(re.sub(r'//.*', '', line) for line in text.split('\n'))


def blocks(body):
    """{mode: its text} for the top-level mode tests `if( mode == Nu )` / `if( mode == Nu || mode == Mu )` (one tab or
    none: a test nested in a block is that block's), each to the next one; a shared block is each of its modes'"""
    marks = [(m.start(), [int(x) for x in re.findall(r'mode\s*==\s*(\d)u', m.group(1))])
             for m in re.finditer(r'^\t?if\(([^\n]*\bmode\s*==[^\n]*)\)[ \t]*$', body, re.M)]
    out = {}
    for k, (pos, modes) in enumerate(marks):
        end = marks[k + 1][0] if k + 1 < len(marks) else len(body)
        for mode in modes:
            out[mode] = body[pos:end]
    return out


def post_parts(post):
    """POST's (stop branch, resume branch) texts: `if( stop )` .. `else`, and the `accum >= 1.0 - r` branch"""
    st = re.search(r'if\(\s*stop\s*\)(.*?)\belse\b', post, re.S)
    rs = re.search(r'if\(\s*accum\s*>=\s*1\.0\s*-\s*r\s*\)(.*?)\}', post, re.S)
    return (st.group(1) if st else None), (rs.group(1) if rs else None)


def check(path, text):
    body = strip_comments(text)
    bad = []
    if not re.search(r'#define\s+FB_AGE\s+0x1FE000u', text):
        bad.append('%s: FB_AGE is not defined as word 0\'s bits 13-20 (0x1FE000u)' % path)
    b = blocks(body)
    missing = ['%s: no %s block (mode %du) found - the rule reads stale names' % (path, name, need)
               for need, name in ((0, 'CLEAR'), (1, 'PRE'), (2, 'POST'), (3, 'ACCUM'), (4, 'SHIFT'), (5, 'SELECT'),
                                  (6, 'REGION')) if need not in b]
    if missing:
        return bad + missing
    writes = 0
    for mode, txt in b.items():
        for m in WORD0.finditer(txt):
            writes += 1
            op, rhs = m.group(2), m.group(3).strip()
            if mode == 4 and rhs == '1u | FB_CLEARED':
                continue   # (SHIFT's slab brick: fresh, age 0)
            if op == '|=':
                bad.append('%s: mode %d writes word 0 by |= (%s): a listing zeroes the age, a carry names FB_AGE' %
                           (path, mode, rhs))
                continue
            if rhs.startswith('flags') and 'FB_AGE' not in rhs:
                # (the block's working copy of word 0: every assignment of it carries the age)
                sets = [x.group(1).strip() for x in re.finditer(r'\bflags\s*=\s*([^;]*);', txt)]
                lost = [x for x in sets if 'FB_AGE' not in x]
                if lost or not sets:
                    bad.append('%s: mode %d writes word 0 from flags, and flags is set without its age (%s)' %
                               (path, mode, '; '.join(lost) or 'no assignment'))
            elif 'FB_AGE' not in rhs:
                bad.append('%s: mode %d writes word 0 without its age (%s)' % (path, mode, rhs))
            if 'FB_RAN' in rhs and '~FB_AGE' not in rhs and mode in (5, 6):
                bad.append('%s: mode %d\'s listing does not zero the age (%s)' % (path, mode, rhs))
    if writes < 7:
        bad.append('%s: only %d writes of word 0 found (CLEAR, SELECT, REGION, PRE, POST, SHIFT: 7 at least)' % (path, writes))
    if not re.search(r'FB_AGE_ONE', b[0]):
        bad.append('%s: CLEAR does not count the age (FB_AGE_ONE)' % path)
    for mode, name in ((5, 'SELECT'), (6, 'REGION')):
        z = set(x.group(2) for x in ZERO36.finditer(b[mode]))
        if z != {'3', '6'}:
            bad.append('%s: %s\'s listing does not zero [3] and [6] (zeroes %s)' % (path, name, sorted(z)))
    if ZERO36.search(b[1]):
        bad.append('%s: PRE zeroes [3] / [6] (the pending move is the listing\'s)' % path)
    if not re.search(r'\(\s*w0\s*&\s*1u\s*\)\s*!=\s*0u\s*&&[^\n]*FB_AGE', b[0]):
        bad.append('%s: CLEAR counts the age of a STOPPED brick too (a resume would be aged by its rest)' % path)
    stop, resume = post_parts(b[2])
    if stop is None or resume is None:
        bad.append('%s: POST\'s stop or resume branch not found' % path)
    if ZERO36.search(b[2]):
        bad.append('%s: POST zeroes [3] / [6] (%d: the stop keeps the would-move, MATERIAL-SWAP-1 stage 3)' %
                   (path, len(ZERO36.findall(b[2]))))
    if re.search(r'\(\s*flags\s*&\s*1u\s*\)\s*!=\s*0u\s*\)\s*return\s*;', b[3]):
        bad.append('%s: ACCUM returns for an ACTIVE brick (its pending move is then never held)' % path)
    if not re.search(r'if\(\s*own\s*&&\s*passed\s*&&\s*oi\s*==\s*i\s*\)\s*continue\s*;', b[3]):
        bad.append('%s: ACCUM does not skip a passed brick\'s own move (if( own && passed && oi == i ) continue;)' % path)
    return bad


def main():
    text = open(os.path.join(ROOT, 'irisgl', 'engine', SHADER), encoding='utf-8', errors='replace').read()
    ctl_base = ('#define FB_AGE 0x1FE000u\nif( mode == 0u )\n{\n}\nif( mode == 5u )\n{\n\tfbState[FB_W * idx] |= FB_RAN;\n}\n'
                'if( mode == 6u )\n{\n\tfbState[sw] |= FB_RAN;\n}\nif( mode == 1u )\n{\n\tfbState[s + 3u] = 0u;\n'
                '\tfbState[s] = flags & ~FB_RAN;\n}\nif( mode == 2u )\n{\n\tif( stop )\n\t{\n\t\tfbState[s + 3u] = 0u;\n'
                '\t}\n\telse\n\t{\n\t}\n\tif( accum >= 1.0 - r )\n\t{\n\t\tfbState[s + 3u] = 0u;\n\t}\n'
                '\tfbState[s] = flags;\n}\nif( mode == 3u )\n{\n\tif( ( flags & 1u ) != 0u )\n\t\treturn;\n}\n'
                'if( mode == 4u )\n{\n\tfbState[s] = 1u | FB_CLEARED;\n\tfbState[s] = anyActive;\n}\n')
    if len(check('control', ctl_base)) < 10:
        print('FAIL: the negative control - the base\'s writers were not refused (%d faults)' % len(check('control', ctl_base)))
        return 1
    print('ok   the negative control: the base\'s writers are refused (%d faults)' % len(check('control', ctl_base)))
    bad = check(SHADER, text)
    for x in bad:
        print('FAIL ' + x)
    print('%s: the brick state\'s age and pending move over %s; %d faults' % ('FAILED' if bad else 'PASSED', SHADER, len(bad)))
    sys.stdout.flush()
    return 1 if bad else 0


sys.exit(main())
