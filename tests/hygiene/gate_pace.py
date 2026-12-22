#!/usr/bin/env python3
# source.gate_pace (COLD-BOOT-1 stage 4) - THE STREAMING PACE IS THE GATE's, THE VIEWPORT's AND THE LAB WINDOW's, NOWHERE ELSE.
#
# WHY: a frame on the Complete pace owes the whole picture - every consumer joins what it needs, so no view a user sees
# shows a frame with a permutation missing (the reveal law). The startup gate's frames are shown to nobody but the splash,
# so the gate renders on the Streaming pace (src/app/shaderbuildgate.cpp, gateFrame: a compile lands frames later, the gate
# waits for it on the published state); the editor's viewport sets its own pace (src/viewport/enginesceneviewport.cpp,
# the streaming of a world it is showing); jahlab's watched window paces its own frames the same way (irisgl/lab/labsession.cpp,
# frame: Streaming while work is owed, Complete given back after each frame - SHADER-SYSTEM-1 lab 0.3). Any other setter
# would let some view draw frames with work put off.
#
# ...AND THE GATE GIVES BACK WHAT IT SET (the leak of stage 4's gate): the pace is IN FORCE UNTIL SET AGAIN (Engine::
# setFramePace; the engine never lowers it), so a gate that set Streaming and left it made every later frame of the
# session Streaming - the editor's, a script's, the selftest's six (its B2 moved: the lighting arm built one stage a frame
# instead of whole); and its kept warm view stayed asynchronous.
#
# THE LAW, over src/ with comments stripped:
#   (1) `FramePace::Streaming` and `setFramePace(` appear only in those three files;
#   (2) in the gate's file, renderOneFrame( exactly once (gateFrame's body, which sets the pace it is given): every frame
#       of the gate is a gateFrame;
#   (3) in the gate's file, a DESTRUCTOR's body (the gate's scope guard: every way out) sets the pace back -
#       setFramePace(FramePace::Complete) - and the warm view's compiles back - setAsyncShaders(false) - and the gate's
#       file calls setFramePace( nowhere else but gateFrame;
#   (4) A CORE STEP ENDS ON ITS PREDICATE OR ITS LOUD BOUND, NO COMPLETE TAIL (SHADER-SYSTEM-1 7.2): the gate's file reads
#       the open's predicate (`openset::landed(`) against its bound (`kPhaseFrames`), names FramePace::Complete only in
#       its scope guard (no gate frame on the Complete pace: what the editor's Complete frames ask for streams after the
#       splash) and runs no gatesettle::Tail.
# A NEGATIVE CONTROL runs first: a synthetic tree with a third setter (red), a bare renderOneFrame in the gate (red), a
# gate that never gives the pace back (red), one that gives it back outside a destructor (red), a gate with a Complete
# tail (red), a gate whose steps never read the predicate (red), the lawful shape (green).
# usage: gate_pace.py <source dir>
import os, re, sys, tempfile

GATE = os.path.join('src', 'app', 'shaderbuildgate.cpp')
VIEWPORT = os.path.join('src', 'viewport', 'enginesceneviewport.cpp')
LAB = os.path.join('irisgl', 'lab', 'labsession.cpp')
ALLOWED = {GATE, VIEWPORT, LAB}
WALKED = ('src', os.path.join('irisgl', 'lab'), os.path.join('irisgl', 'referee'))   # Studio's src/, jahlab's home and the referee's laws (WORKSPACE-CLEANUP 4B.4, 4B.5)


def strip_comments(text):
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    return re.sub(r'//[^\n]*', ' ', text)


def check(root, read=None):
    bad = []
    for top, d, f in ((top, d, f) for top in WALKED for d, _, files in os.walk(os.path.join(root, top)) for f in files):
        if not f.endswith(('.cpp', '.h')):
            continue
        if read is not None:
            read[top] = read.get(top, 0) + 1
        path = os.path.join(d, f)
        rel = os.path.relpath(path, root)
        code = strip_comments(open(path, errors='replace').read())
        if rel not in ALLOWED and ('FramePace::Streaming' in code or 'setFramePace(' in code):
            bad.append('(1) %s sets the frame pace (only the gate and the viewport may)' % rel)
        if rel == GATE:
            bad.extend(gate_law(rel, code))
    return bad


def destructor_bodies(code):
    """The bodies of every `~Name() { ... }` in `code` (braces matched)."""
    bodies = []
    for m in re.finditer(r'~\w+\s*\(\s*\)\s*\{', code):
        depth, i = 1, m.end()
        while i < len(code) and depth:
            depth += {'{': 1, '}': -1}.get(code[i], 0)
            i += 1
        bodies.append(code[m.end():i - 1])
    return bodies


def gate_law(rel, code):
    bad = []
    nospace = re.sub(r'\s+', '', code)
    sets = nospace.count('setFramePace(')
    complete = nospace.count('setFramePace(FramePace::Complete)')
    frames = nospace.count('renderOneFrame(')
    if frames != 1:
        bad.append('(2) %s: renderOneFrame( %d time(s) - every gate frame must be gateFrame (one, in its body)' %
                   (rel, frames))
    guards = [re.sub(r'\s+', '', b) for b in destructor_bodies(code)]
    if not any('setFramePace(FramePace::Complete)' in g and 'setAsyncShaders(false)' in g for g in guards):
        bad.append('(3) %s: no destructor gives the pace back (setFramePace(FramePace::Complete)) and the warm view\'s '
                   'compiles back (setAsyncShaders(false)) - the gate must leave the engine as it found it on every way '
                   'out' % rel)
    if sets != 2 or complete != 1:
        bad.append('(3) %s: setFramePace( %d time(s) - only gateFrame\'s and the scope guard\'s Complete' % (rel, sets))
    if 'gatesettle::Tail' in nospace or nospace.count('FramePace::Complete') != 1:
        bad.append('(4) %s: a Complete tail (a gatesettle::Tail, or FramePace::Complete beyond the scope guard: %d) - a '
                   'core step ends on its predicate or its bound' % (rel, nospace.count('FramePace::Complete')))
    if 'openset::landed(' not in nospace or 'kPhaseFrames' not in nospace:
        bad.append('(4) %s: no core step ends on the open\'s predicate (openset::landed() against its bound '
                   '(kPhaseFrames)' % rel)
    return bad


def control():
    frame = ('void gateFrame(E &e, FramePace pace = FramePace::Streaming) { e.setFramePace(pace); e.renderOneFrame(); }\n'
             '// renderOneFrame( in a comment\n')
    guard = 'struct S { E &e; V *v; ~S() { e.setFramePace( FramePace::Complete ); if (v) { v->setAsyncShaders(false); } } };\n'
    tail = 'void w(E &e, F f) { for (int n = 0; !openset::landed(f) && n < kPhaseFrames; ++n) gateFrame(e); }\n'
    gate_ok = frame + guard + tail
    cases = [
        ('a third setter', {GATE: gate_ok, 'src/ui/x.cpp': 'void f(E &e) { e.setFramePace(FramePace::Streaming); }'}, True),
        ('a setter in the referee\'s laws', {GATE: gate_ok, 'irisgl/referee/x.h': 'void f(E &e) { e.setFramePace(FramePace::Streaming); }'}, True),
        ('a bare frame in the gate', {GATE: gate_ok + 'void g(E &e) { e.renderOneFrame(); }'}, True),
        ('a gate that never gives the pace back', {GATE: frame + tail}, True),
        ('a gate with a Complete tail',
         {GATE: gate_ok + 'void t(E &e) { FramePace pace = FramePace::Complete; gateFrame(e, pace); }'}, True),
        ('a gate whose steps never read the predicate', {GATE: frame + guard}, True),
        ('the pace given back outside a destructor',
         {GATE: frame + tail + 'void end(E &e, V *v) { e.setFramePace(FramePace::Complete); v->setAsyncShaders(false); }'}, True),
        ('the warm view left asynchronous',
         {GATE: frame + tail + 'struct S { E &e; ~S() { e.setFramePace(FramePace::Complete); } };'}, True),
        ('the lawful shape', {GATE: gate_ok, VIEWPORT: 'P p() { return FramePace::Streaming; } void s(E *e) { e->setFramePace(p()); }',
                              LAB: 'void f(E *e) { e->setFramePace(FramePace::Streaming); e->setFramePace(FramePace::Complete); }'}, False),
    ]
    ok = True
    for name, files, red in cases:
        with tempfile.TemporaryDirectory() as t:
            for rel, text in files.items():
                os.makedirs(os.path.dirname(os.path.join(t, rel)), exist_ok=True)
                open(os.path.join(t, rel), 'w').write(text)
            got = bool(check(t))
        print('%s: control "%s": %s (expected %s)' % ('ok  ' if got == red else 'FAIL', name, 'red' if got else 'green',
                                                      'red' if red else 'green'), flush=True)
        ok = ok and got == red
    return ok


def main():
    root = sys.argv[1]
    if not control():
        print('source.gate_pace: FAIL (the negative control)', flush=True)
        return 1
    if not os.path.exists(os.path.join(root, GATE)):
        print('source.gate_pace: FAIL - %s not found (a law read over a file it never opened proves nothing)' % GATE)
        return 1
    read = {}
    bad = check(root, read)
    # THE WALK's CONTROL (WORKSPACE-CLEANUP 4B.4, the lead's ruling): each walked folder read at least one file - a law over
    # a moved or emptied folder passes on nothing
    print('files read: %s' % ', '.join('%s %d' % (top, read.get(top, 0)) for top in WALKED), flush=True)
    bad += ['the walk of %s read 0 files' % top for top in WALKED if not read.get(top)]
    for b in bad:
        print('FAIL: ' + b, flush=True)
    print('source.gate_pace: %s' % ('FAIL (%d)' % len(bad) if bad else 'PASS'), flush=True)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
