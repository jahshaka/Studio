#!/usr/bin/env python3
"""source.engine_version - STUDIO IS BUILT FOR THE ENGINE IT HOLDS (WORKSPACE-CLEANUP 4B.3; the law's home:
irisgl/engine/include/jahshaka/engine/Version.h).

The engine's version is spelled three times, and the three agree:
  (1) Version.h's macros JAHSHAKA_ENGINE_VERSION_MAJOR / _MINOR / _PATCH;
  (2) Version.h's jahshaka::engine::version(), whose literal is "MAJOR.MINOR.PATCH";
  (3) Studio's root CMakeLists.txt `set(JAHSHAKA_ENGINE_REQUIRED "MAJOR.MINOR")`, its ONE line (the configure stops on a
      mismatch; this row says so before a configure does).
THE CONTROL (above zero): each of the five values is found exactly once, or the row read nothing and is red.

Run: engine_version.py <source-root>
Its last line is its verdict: `source.engine_version: PASSED` or `... FAILED (<n>)`.
"""
import os
import re
import sys

HEADER = 'irisgl/engine/include/jahshaka/engine/Version.h'
MACRO = re.compile(r'^#define JAHSHAKA_ENGINE_VERSION_(MAJOR|MINOR|PATCH) ([0-9]+)$', re.M)
LITERAL = re.compile(r'\bversion\(\)\s*\{\s*return\s+"([^"]*)"\s*;', re.M)
REQUIRED = re.compile(r'^set\(JAHSHAKA_ENGINE_REQUIRED "([^"]*)"\)$', re.M)


def main(root):
    fails = []
    with open(os.path.join(root, HEADER), encoding='utf-8') as fh:
        header = fh.read()
    with open(os.path.join(root, 'CMakeLists.txt'), encoding='utf-8') as fh:
        cmake = fh.read()
    macros = MACRO.findall(header)
    found = {k: [v for kk, v in macros if kk == k] for k in ('MAJOR', 'MINOR', 'PATCH')}
    literal, required = LITERAL.findall(header), REQUIRED.findall(cmake)
    print('source.engine_version: Version.h %s, version() %s; CMakeLists.txt JAHSHAKA_ENGINE_REQUIRED %s (the control: each once)'
          % (' '.join('%s=%s' % (k, ','.join(v) or '-') for k, v in found.items()), ','.join(literal) or '-',
             ','.join(required) or '-'), flush=True)
    for name, got in list(found.items()) + [('version()', literal), ('JAHSHAKA_ENGINE_REQUIRED', required)]:
        if len(got) != 1:
            fails.append('%s found %d times, not once' % (name, len(got)))
    if not fails:
        full = '%s.%s.%s' % (found['MAJOR'][0], found['MINOR'][0], found['PATCH'][0])
        if literal[0] != full:
            fails.append('version() returns "%s", the macros say %s' % (literal[0], full))
        if required[0] != '%s.%s' % (found['MAJOR'][0], found['MINOR'][0]):
            fails.append('Studio is built for %s (JAHSHAKA_ENGINE_REQUIRED), the engine is %s (Version.h)' % (required[0], full))
    for f in fails:
        print('FAIL: %s' % f, flush=True)
    print('source.engine_version: %s' % ('PASSED' if not fails else 'FAILED (%d)' % len(fails)), flush=True)
    return 1 if fails else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else '.'))
