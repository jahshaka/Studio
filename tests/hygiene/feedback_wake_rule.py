#!/usr/bin/env python3
# source.feedback_wake_rule (MATERIAL-SWAP-1 stage 1, FEEDBACK-ORDER-1 1a) - NEVER WAKE A BRICK THAT CANNOT MOVE.
#
# WHY: a region's box or a whole activation (PhotonBrickFeedback_cs.glsl's PRE) started every brick it met; a brick whose
# last pass found no voxel re-emitting (the state's word 5, the sensitivity, 0) writes its direct term alone - which its
# injection already wrote into the total - so its pass moves nothing and takes a share of the frame's budget from bricks
# that can move (an outer cascade's sweep, the waves of gi.feedback_closed_box.room_geom).
#
# THE LAW, in PRE (mode 1u) of irisgl/engine/media/Photon/Voxel/PhotonBrickFeedback_cs.glsl:
#   (1) the start reads word 5: a brick "cannot move" only when fbState[s + 5u] == 0u AND its bits 9-11 are clear
#       (FB_RAN: no listing since cleared word 5 unanswered - a waited pass writes none; FB_CLEARED: it has had a pass
#       since its store was written whole; FB_R_MEASURED: no real move was measured);
#   (1') A MATERIAL SWAP's BRICKS ARE FRESH (the B6 train's final read): word 5 measured the OLD material, so a brick a
#       Material box meets never "cannot move" - cannotMove = !fresh && ..., fresh read from the box's w word
#       (fbBoxLo[k].w), which the host uploads from PhotonFeedbackActivation::freshBoxes, set for a GiRegionKind::Material
#       source in PhotonComponent::runFeedback;
#   (2) a direct change still starts it: start = direct || ( met && !cannotMove ), direct the mask's word 0;
#   (3) the refused wakes are a door, args [16]: CLEAR clears the feedback's 17 argument words and the host's buffer and
#       read-back are kFbArgWords = 18 (PhotonVoxelLighting.h: [17] the bounce's band, MATERIAL-SWAP-1 stage 4, which CLEAR
#       leaves), the reading takes w[16].
# A NEGATIVE CONTROL runs first: the base's PRE (every met brick started) must be refused, a rule without FB_RAN or without
# the fresh word (the B6 train's tip) refused, the rule's must pass.
import os, re, sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else '.'
ENGINE = os.path.join(ROOT, 'irisgl', 'engine')
SHADER = 'media/Photon/Voxel/PhotonBrickFeedback_cs.glsl'
HEADER = 'src/photon/voxel/PhotonVoxelLighting.h'
HOST = 'src/photon/voxel/PhotonVoxelLighting.cpp'
GI = 'src/photon/PhotonGi.cpp'


def strip_comments(text):
    """the text with // comments blanked (line numbers kept)"""
    return '\n'.join(re.sub(r'//.*', '', line) for line in text.split('\n'))


def pre_block(body):
    """PRE's body: from `if( mode == 1u )` to the next `if( mode == ` (None when absent)"""
    m = re.search(r'if\(\s*mode\s*==\s*1u\s*\)', body)
    if not m:
        return None
    n = re.search(r'if\(\s*mode\s*==\s*2u\s*\)', body[m.end():])
    return body[m.end():m.end() + n.start()] if n else body[m.end():]


def check_pre(path, text):
    body = strip_comments(text)
    pre = pre_block(body)
    if pre is None:
        return ['%s: no PRE (mode 1u) block found - the rule reads stale names' % path]
    bad = []
    still = re.search(r'cannotMove\s*=\s*(!\s*fresh\s*&&\s*)?fbState\[\s*s\s*\+\s*5u\s*\]\s*==\s*0u\s*&&\s*\(\s*flags\s*&\s*'
                      r'\(([^)]*)\)\s*\)\s*==\s*0u', pre)
    if not still:
        bad.append('%s: PRE\'s start does not read word 5 (cannotMove = !fresh && fbState[s + 5u] == 0u && ( flags & ( ... ) ) '
                   '== 0u)' % path)
    else:
        bits = set(re.findall(r'\w+', still.group(2)))
        for need in ('FB_RAN', 'FB_CLEARED', 'FB_R_MEASURED'):
            if need not in bits:
                bad.append('%s: PRE\'s "cannot move" does not require %s clear (word 5 is then not a pass\'s)' % (path, need))
        if not still.group(1):
            bad.append('%s: PRE\'s "cannot move" holds for a brick a Material box met (no !fresh: its word 5 measured the old '
                       'material)' % path)
    if not re.search(r'fresh\s*=\s*fresh\s*\|\|\s*\(\s*inBox\s*&&\s*fbBoxLo\[\s*k\s*\]\.w\s*!=\s*0u\s*\)', pre):
        bad.append('%s: PRE does not read a met box\'s fresh word (fresh = fresh || ( inBox && fbBoxLo[k].w != 0u ))' % path)
    if not re.search(r'direct\s*=\s*fbMask\[\s*2u\s*\*\s*i\s*\]\s*!=\s*0u', pre):
        bad.append('%s: PRE does not read the mask\'s word 0 as the direct change' % path)
    if not re.search(r'start\s*=\s*direct\s*\|\|\s*\(\s*met\s*&&\s*!\s*cannotMove\s*\)', pre):
        bad.append('%s: PRE\'s start is not direct || ( met && !cannotMove ) (a direct change must still start a brick)'
                   % path)
    if not re.search(r'atomicAdd\(\s*fbArgs\[\s*16\s*\]', pre):
        bad.append('%s: PRE does not count the refused wakes in args [16]' % path)
    if not re.search(r'for\(\s*uint\s+k\s*=\s*0u;\s*k\s*<\s*17u;', body):
        bad.append('%s: CLEAR does not clear the 17 argument words' % path)
    return bad


def check_host(header, host, gi):
    bad = []
    hd = strip_comments(header)
    if not re.search(r'kFbArgWords\s*=\s*18u\s*;', hd):
        bad.append('%s: kFbArgWords is not 18 (the feedback\'s args [0] .. [16], the band\'s [17])' % HEADER)
    if not re.search(r'uint32\s+freshBoxes\s*=\s*0u\s*;', hd):
        bad.append('%s: PhotonFeedbackActivation has no freshBoxes (a Material box\'s bricks are fresh)' % HEADER)
    h = strip_comments(host)
    if not re.search(r'createUavBuffer\(\s*kFbArgWords\b', h) or not re.search(r'readRequest\(\s*0u\s*,\s*kFbArgWords\b', h):
        bad.append('%s: the arguments\' buffer or its read-back is not kFbArgWords words' % HOST)
    if not re.search(r'out\.refused\s*=\s*w\[\s*16\s*\]', h):
        bad.append('%s: the reading does not take the refused wakes (w[16])' % HOST)
    if not re.search(r'boxLo\[\s*4u\s*\*\s*b\s*\+\s*3u?\s*\]\s*=\s*\(\s*activation->freshBoxes\s*>>\s*b\s*\)\s*&\s*1u', h):
        bad.append('%s: the activation\'s fresh bits are not the boxes\' w words (boxLo[4u * b + 3u])' % HOST)
    if not re.search(r'GiRegionKind::Material\s*\)\s*act\.freshBoxes\s*\|=', strip_comments(gi)):
        bad.append('%s: runFeedback does not mark a Material source\'s box fresh (act.freshBoxes |=)' % GI)
    return bad


def self_test():
    base = ('if( mode == 1u )\n{\n\tbool start = fbFlags.x != 0u || fbMask[2u * i] != 0u;\n'
            '\tfor( uint k = 0u; k < min( fbFlags.y, 16u ) && !start; ++k )\n\t\tstart = true;\n}\n'
            'if( mode == 2u )\n{\n}\n')
    rule = ('for( uint k = 0u; k < 17u; ++k )\n\tfbArgs[k] = 0u;\n'
            'if( mode == 1u )\n{\n\tconst bool direct = fbMask[2u * i] != 0u;\n\tbool met = fbFlags.x != 0u;\n'
            '\tbool fresh = false;\n\tfresh = fresh || ( inBox && fbBoxLo[k].w != 0u );\n'
            '\tconst bool cannotMove = !fresh &&\n\t\tfbState[s + 5u] == 0u && ( flags & ( FB_RAN | FB_CLEARED | FB_R_MEASURED ) ) == 0u;\n'
            '\tconst bool start = direct || ( met && !cannotMove );\n\tif( met && !start )\n'
            '\t\tatomicAdd( fbArgs[16], 1u );\n}\nif( mode == 2u )\n{\n}\n')
    no_ran = rule.replace('FB_RAN | ', '')
    stale = rule.replace('!fresh &&', '')   # (the B6 train's tip: word 5 read whatever material measured it)
    return (len(check_pre('control', base)) >= 4 and not check_pre('control', rule) and len(check_pre('control', no_ran)) == 1
            and len(check_pre('control', stale)) == 1)


def main():
    if not self_test():
        print('FAIL: the negative control - the base\'s PRE (every met brick started) was not refused, or the rule\'s was')
        return 1
    print('ok   the negative control: the base\'s PRE is refused, a rule without FB_RAN or without the fresh word is refused, '
          'the rule passes')
    read = lambda rel: open(os.path.join(ENGINE, rel), encoding='utf-8', errors='replace').read()
    bad = check_pre(SHADER, read(SHADER)) + check_host(read(HEADER), read(HOST), read(GI))
    for b in bad:
        print('FAIL ' + b)
    print('%s: PRE\'s wake rule and its door over %s, %s, %s, %s; %d faults' %
          ('FAILED' if bad else 'PASSED', SHADER, HEADER, HOST, GI, len(bad)))
    sys.stdout.flush()
    return 1 if bad else 0


sys.exit(main())
