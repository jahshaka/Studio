#!/usr/bin/env python3
"""source.camera_one_writer - A VIEW's CAMERA HAS ONE WRITER (ONE-CAMERA-1).

OgreView::buildCameraRecord (irisgl/engine/src/OgreCameraRecord.cpp) derives each view's camera record and writes the
Ogre camera from it, once a frame. Before it, 29 call sites in 5 files shaped a view's camera and six of them wrote its
aspect, each papering over the others. THE LAW, on irisgl/engine/src with comments blanked: a call of a camera's shape setter
stands only in the builder's file, but for the engine's OTHER cameras, each held at its own count (a rise reds with every
site, a fall reds "lower the ceiling"): the picture-in-picture inset's (one writer: OgreView::applyPip), the sky's
image-based light, the surface cards'. And no camera takes Ogre's automatic aspect: setAutoAspectRatio(true) is 0 everywhere,
the builder's file too - a pass over a target of another shape would re-aspect the camera behind a reader.
AND THE DELETED PAIR STAYS DELETED: `StereoEyeBasis` and `setStereoEyes` are 0 in the engine, the lab, the mirror, Studio and
the tests (the record's eyes replaced them; a second per-eye basis is a second camera).
The self-test runs first: one violation of each setter must red. Run: camera_one_writer.py <source-root>
"""
import os
import re
import sys

BUILDER = 'OgreCameraRecord.cpp'
SETTERS = ('setAspectRatio', 'setAutoAspectRatio', 'setOrthoWindow', 'setFOVy', 'setFrustumOffset', 'setFrustumExtents',
           'setCustomProjectionMatrix', 'setVrData', 'setNearClipDistance', 'setFarClipDistance', 'setProjectionType')
CALL = re.compile(r'(?:->|\.)\s*(%s)\s*\(\s*(true\b)?' % '|'.join(SETTERS))
GONE = re.compile(r'\b(StereoEyeBasis|setStereoEyes)\b')
GONE_ROOTS = (('irisgl', 'engine'), ('irisgl', 'lab'), ('irisgl', 'mirror'), ('irisgl', 'tests'), ('src',), ('tests',))
# file -> (the receiver every one of its calls is on, the ceiling, which camera)
CEILINGS = {
    'OgreView.cpp': ('mPipCamera', 11, "the picture-in-picture inset's"),
    'OgreSky.cpp': ('mIblCamera', 2, "the sky's image-based light"),
    'OgreSurfaceCache.cpp': ('', 5, "the surface cards'"),
}


def blank_comments(text):
    text = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def judge(files):
    """the red lines over {file name: text}"""
    red, held = [], {f: [] for f in CEILINGS}
    for name, text in sorted(files.items()):
        code = blank_comments(text)
        lines = code.split('\n')
        for m in CALL.finditer(code):
            ln = code.count('\n', 0, m.start())
            site = '%s:%d  %s' % (name, ln + 1, lines[ln].strip())
            if m.group(1) == 'setAutoAspectRatio' and m.group(2):
                red.append('RED  an automatic aspect: ' + site)
            base = os.path.basename(name)
            if base == BUILDER:
                continue
            receiver = CEILINGS.get(base, (None,))[0]
            if receiver is None or not code[:m.start()].endswith(receiver):
                red.append('RED  a camera shaped outside the builder: ' + site)
            else:
                held[base].append(site)
    for base, (_, ceiling, whose) in CEILINGS.items():
        n = len(held[base])
        if n > ceiling:
            red.append('RED  %s (%s): ceiling %d, found %d - every site:' % (base, whose, ceiling, n))
            red.extend('       ' + s for s in held[base])
        elif n < ceiling:
            red.append('RED  %s (%s): ceiling %d, found %d - lower the ceiling to %d in the same commit' %
                       (base, whose, ceiling, n, n))
    return red


def judge_gone(files):
    red = []
    for name, text in sorted(files.items()):
        code = blank_comments(text)
        red += ['RED  %s is back: %s:%d' % (m.group(1), name, code.count('\n', 0, m.start()) + 1) for m in GONE.finditer(code)]
    return red


def read_tree(root, sub):
    files = {}
    top = os.path.join(root, *sub)
    for d, _, names in os.walk(top):
        for f in names:
            if f.endswith(('.cpp', '.h')):
                with open(os.path.join(d, f), encoding='utf-8', errors='replace') as fh:
                    files[os.path.relpath(os.path.join(d, f), root)] = fh.read()
    return files


def self_test():
    good = {base: ''.join('%s->setFOVy( a );\n' % (r or 'cam') for _ in range(n)) for base, (r, n, _) in CEILINGS.items()}
    good[BUILDER] = ''.join('mCamera->%s( a );\n' % s for s in SETTERS)
    good['X.cpp'] = '// cam->setFOVy( a );\n/* cam->setAspectRatio( b ); */\nr = cam->getAspectRatio();\n'
    bad = []
    if judge(good):
        bad.append('the law at its ceilings is not green: %r' % judge(good)[:2])
    arms = [('OgreChain.cpp', 'camera->%s( x );\n' % s) for s in SETTERS]
    arms += [('OgreView.cpp', 'mCamera->setFOVy( x );\n'), ('OgreView.cpp', 'mPipCamera->setFOVy( x );\n'),
             (BUILDER, 'mCamera->setAutoAspectRatio( true );\n'), ('OgreSky.cpp', 'mIblCamera->setAutoAspectRatio(true);\n')]
    for name, line in arms:
        if not judge(dict(good, **{name: good.get(name, '') + line})):
            bad.append('the violation %r in %s did not red' % (line.strip(), name))
    if not judge(dict(good, **{'OgreSky.cpp': ''})):
        bad.append('a fall under a ceiling did not red')
    if judge_gone({'a.h': '// StereoEyeBasis\n'}) or len(judge_gone({'a.h': 'StereoEyeBasis b;\nv->setStereoEyes(b);\n'})) != 2:
        bad.append('the deleted pair is not counted')
    return bad


def main():
    bad = self_test()
    for b in bad:
        print('FAIL  self-test: ' + b)
    src = os.path.join('irisgl', 'engine', 'src')
    files = {os.path.relpath(f, src): text for f, text in read_tree(sys.argv[1], (src,)).items()}
    gone = {}
    for sub in GONE_ROOTS:
        gone.update(read_tree(sys.argv[1], sub))
    red = judge(files) + judge_gone(gone)
    for r in red:
        print(r)
    if BUILDER not in files:
        print('RED  the builder %s is not there' % BUILDER)
    ok = not bad and not red and BUILDER in files
    print('source.camera_one_writer: %s (%d files)' % ('PASSED' if ok else 'FAILED', len(files)))
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
