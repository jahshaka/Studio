#!/usr/bin/env python3
"""source.reference_tool_only - THE REFERENCE IS NEVER A PRODUCT PATH (PHOTON-REBUILD S0 a5; the lead repo's
SPECS/team/architect/DESIGN-photon-S0.md section 1 WHERE).

Scene::reference blocks on every batch and every download (a tool and a test, never a frame's), so its CALLERS are only:
  irisgl/engine/src/script/commands_reference.cpp  (engine.reference.trace, the scripts' door)
  irisgl/lab/                                          (the lab's `reference` verb)
  src/app/cli/selftestrunner.cpp                    (the five against the reference, S0 b2)
  tests/                                            (the rows)
A CALL is `->reference(` or `.reference(` in the code with its comments and string literals stripped, in every C++ source
of src/, irisgl/ (its vendored thirdparty/ excluded) and tests/. A call anywhere else is RED, named by file:line.
THE CONTROL (above zero): the calls found in the allowed places - at least one, or the scan read nothing.

Run: reference_tool_only.py <source-root>
Its last line is its verdict: `source.reference_tool_only: PASSED` or `... FAILED (<n>)`.
"""
import os
import re
import sys

ALLOWED = ('irisgl/engine/src/script/commands_reference.cpp', 'irisgl/lab/', 'src/app/cli/selftestrunner.cpp', 'tests/', 'irisgl/tests/')
ROOTS = ('src', 'irisgl', 'tests')
EXTS = ('.cpp', '.cc', '.cxx', '.h', '.hpp', '.inc')
CALL = re.compile(r'(?:->|\.)\s*reference\s*\(')


def strip(text):
    """The code alone: string and character literals emptied, comments removed (line numbers kept)."""
    text = re.sub(r'"(?:\\.|[^"\\\n])*"', '""', text)
    text = re.sub(r"'(?:\\.|[^'\\\n])'", "''", text)
    text = re.sub(r'/\*.*?\*/', lambda m: '\n' * m.group(0).count('\n'), text, flags=re.S)
    return re.sub(r'//[^\n]*', '', text)


def main(root):
    allowed, misplaced = [], []
    for top in ROOTS:
        for d, dirs, files in os.walk(os.path.join(root, top)):
            rel_d = os.path.relpath(d, root).replace(os.sep, '/')
            if rel_d.startswith('irisgl/thirdparty') or '/build' in '/' + rel_d:
                dirs[:] = []
                continue
            dirs.sort()
            for f in sorted(files):
                if not f.endswith(EXTS):
                    continue
                rel = rel_d + '/' + f
                with open(os.path.join(d, f), encoding='utf-8', errors='replace') as fh:
                    code = strip(fh.read())
                for n, line in enumerate(code.split('\n'), 1):
                    if CALL.search(line):
                        (allowed if rel.startswith(ALLOWED) else misplaced).append('%s:%d' % (rel, n))
    print('source.reference_tool_only: %d call(s) of Scene::reference in the allowed places (the control: above 0)'
          % len(allowed), flush=True)
    for m in misplaced:
        print('FAIL: %s calls reference() outside the tools and tests (a product path may never block on the reference)'
              % m, flush=True)
    fails = len(misplaced) + (0 if allowed else 1)
    if not allowed:
        print('FAIL: no call found in the allowed places: the scan read nothing', flush=True)
    print('source.reference_tool_only: %s' % ('PASSED' if not fails else 'FAILED (%d)' % fails), flush=True)
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else '.'))
