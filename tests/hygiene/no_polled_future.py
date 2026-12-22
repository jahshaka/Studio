#!/usr/bin/env python3
# source.no_polled_future (PORTAL-LAG-1) - NO SERVICE THREAD's ANSWER IS TAKEN ON WHATEVER FRAME IT HAPPENS TO FINISH.
#
# WHY: the sky portal scan's answer was adopted by `portalJob.wait_for(0) == std::future_status::ready` - on the frame its
# ~7 ms of work beat the render thread's poll - so two runs of one scene took the portal table one frame apart, the cards
# gathered two skies and held two states for good (REFLECT-ESTIMATOR-1 S6 round 9: 17 of 17 sessions, the landing frame
# decides the store). A wall-clock race in an engine with no wall clock (CODING_RULES § 2). Its fix adopts the scan on a
# FIXED frame after its launch and JOINS it there (OgreRayQuery.cpp kPortalScanCellsPerFrame); a join is never a poll.
#
# THE LAW (a ratchet: the count was 1 at the fix's base and ONLY FALLS; at 0 it is a ban), over irisgl/engine/src,
# irisgl/mirror and irisgl/import with comments stripped: no `future_status` token - any test of a std::future's state
# (wait_for / wait_until with a zero, a short or any timeout, its answer compared) is a decision taken by the wall clock.
# A future is joined (get(), wait()) on a frame the frames decide. NOT COUNTED: a condition variable's wait_for (its answer
# is cv_status or the predicate's, never a future's: the render thread's pacing, the shader cache's write-done wait) and
# the ray pipeline builders' polled `done` atomic (OgreRayQuery.cpp harvestAhead: the async compile, the one wall-clock
# work the rules name - rows wait on its published state).
# A NEGATIVE CONTROL runs first: a synthetic tree with the old poll (red), one with a poll stored and compared later (red),
# the lawful shape - a join, a condition variable's wait_for, the token in a comment (green).
# usage: no_polled_future.py <source dir>
import os, re, sys, tempfile

TREES = [os.path.join('irisgl', 'engine', 'src'), os.path.join('irisgl', 'mirror'), os.path.join('irisgl', 'import')]


def strip_comments(text):
    text = re.sub(r'/\*.*?\*/', ' ', text, flags=re.S)
    return re.sub(r'//[^\n]*', ' ', text)


def polls(root, read=None):
    """['<file>:<line>'] of every future_status outside a comment (`read`, given: {tree: the files it read})"""
    out = []
    for tree in TREES:
        for d, _, files in os.walk(os.path.join(root, tree)):
            for f in sorted(files):
                if not f.endswith(('.cpp', '.h', '.hpp', '.cc', '.inl')):
                    continue
                if read is not None:
                    read[tree] = read.get(tree, 0) + 1
                path = os.path.join(d, f)
                code = strip_comments(open(path, errors='replace').read())
                for m in re.finditer(r'\bfuture_status\b', code):
                    out.append('%s:%d' % (os.path.relpath(path, root), code.count('\n', 0, m.start()) + 1))
    return out


def self_test():
    lawful = {
        'OgreRayQuery.cpp': 'void f() {\n if (job.valid() && int32_t(frameNow() - adopt) >= 0) { auto r = job.get(); }\n}\n'
                            '// was: job.wait_for(std::chrono::seconds(0)) == std::future_status::ready\n',
        'RenderThread.cpp': 'void g() { cv.wait_for(l, std::chrono::duration<double>(period), [&] { return stop; }); }\n',
    }
    cases = [
        ('the lawful shape', {}, True),
        ('the old poll', {'OgreRayQuery.cpp': 'void f() {\n if (job.valid() && job.wait_for(std::chrono::seconds(0)) == '
                                              'std::future_status::ready) { auto r = job.get(); }\n}\n'}, False),
        ('a poll stored, compared later', {'Other.cpp': 'void h() { const auto s = job.wait_for(1ms);\n'
                                                        ' if (s != std::future_status::timeout) use(job.get()); }\n'}, False),
    ]
    ok = True
    for name, override, green in cases:
        with tempfile.TemporaryDirectory() as t:
            os.makedirs(os.path.join(t, TREES[0]))
            for f, text in {**lawful, **override}.items():
                open(os.path.join(t, TREES[0], f), 'w').write(text)
            got = not polls(t)
            print('self-test: %s -> %s (%s)' % (name, 'green' if got else 'red', 'ok' if got == green else 'WRONG'), flush=True)
            ok = ok and got == green
    return ok


def main():
    if len(sys.argv) != 2:
        print('usage: no_polled_future.py <source dir>')
        return 64
    if not self_test():
        print('source.no_polled_future: FAILED (1)')
        return 1
    read = {}
    found = polls(sys.argv[1], read)
    for p in found:
        print('FAIL: %s tests a std::future\'s state (future_status): join it on a frame the frames decide' % p)
    print('polled futures: %d (the ceiling 0: it only falls)' % len(found))
    # THE WALK's CONTROL (WORKSPACE-CLEANUP 4B.4, the lead's ruling): each tree read at least one file - a ban over a
    # moved or empty tree passes on nothing
    print('files read: %s' % ', '.join('%s %d' % (t, read.get(t, 0)) for t in TREES))
    empty = ['the walk of %s read 0 files' % t for t in TREES if not read.get(t)]
    for e in empty:
        print('FAIL: ' + e)
    found += empty
    print('source.no_polled_future: %s' % ('FAILED (%d)' % len(found) if found else 'PASSED'), flush=True)
    return 1 if found else 0


if __name__ == '__main__':
    sys.exit(main())
