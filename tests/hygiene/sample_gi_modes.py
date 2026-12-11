#!/usr/bin/env python3
"""source.sample_gi_modes - EVERY SHIPPED SAMPLE OPENS WITH THE GI IT WAS SAVED WITH (OLDWAYS-O5's fix round).

usage: sample_gi_modes.py <source dir>

THE LAW: every scene a shipped sample archive (scenes/**/*.zip) stores carries a "giMode" the project reader
KNOWS. The reader (src/io/scenereader.cpp) maps each spelling it knows to its mode and reads ANY OTHER spelling
as OFF without a word, so a technique name deleted from the reader (vct_pcc_hybrid, OLDWAYS-O5) silently switched
five samples' Photon GI off; no card row saw it, because every test runs under the test tier, which re-writes the
mode from the tier on open. This row reads the stored value, so it sees what the user opens.

THE KNOWN SET IS READ FROM THE CODE, never copied here: the writer's spellings (scenewriter.cpp `giModeNames[]`,
the only values a save produces), each of which the reader must map back - the first one (OFF, index 0) is the
reader's else-branch, every other one an explicit `giMode == "<name>"` branch of the reader. A writer spelling the
reader does not map is red too (a save that would not survive its own open).

THE CONTROLS (a zero pass reads nothing): the reader has at least one explicit spelling, at least one archive is
scanned, and every archive yields at least one stored giMode (an archive whose scene the scan cannot read is red,
never skipped).
"""
import os
import re
import sqlite3
import sys
import tempfile
import zipfile

GIMODE = re.compile(r'"giMode"\s*:\s*"([^"]*)"')


def fail(problems, msg):
    problems.append(msg)
    print("FAIL: " + msg)


def known_modes(src, problems):
    with open(os.path.join(src, "src/io/scenereader.cpp"), encoding="utf-8") as f:
        reader = f.read()
    with open(os.path.join(src, "src/io/scenewriter.cpp"), encoding="utf-8") as f:
        writer = f.read()
    explicit = set(re.findall(r'giMode\s*==\s*"([^"]+)"', reader))
    m = re.search(r'giModeNames\s*\[\s*\]\s*=\s*\{([^}]*)\}', writer)
    names = re.findall(r'"([^"]+)"', m.group(1)) if m else []
    print("reader: explicit spellings %s; writer: giModeNames %s" % (sorted(explicit), names))
    if not explicit:
        fail(problems, "control: no `giMode == \"...\"` branch found in src/io/scenereader.cpp")
    if not names:
        fail(problems, "control: no giModeNames[] found in src/io/scenewriter.cpp")
        return set()
    for n in names[1:]:
        if n not in explicit:
            fail(problems, "the writer saves giMode \"%s\" but the reader has no branch for it (it opens as OFF)" % n)
    return set([names[0]]) | (explicit & set(names[1:]))


def stored_modes(zpath):
    modes = []
    with tempfile.TemporaryDirectory() as tmp, zipfile.ZipFile(zpath) as z:
        for info in z.infolist():
            if info.is_dir():
                continue
            data = z.read(info)
            if data[:16] != b"SQLite format 3\x00":
                continue
            p = os.path.join(tmp, "scan.db")
            with open(p, "wb") as f:
                f.write(data)
            con = sqlite3.connect("file:" + p + "?mode=ro", uri=True)
            try:
                tables = [r[0] for r in con.execute("select name from sqlite_master where type='table'")]
                for t in tables:
                    for row in con.execute('select * from "%s"' % t.replace('"', '""')):
                        for cell in row:
                            if isinstance(cell, bytes):
                                cell = cell.decode("utf-8", "ignore")
                            if isinstance(cell, str) and "giMode" in cell:
                                modes += GIMODE.findall(cell)
            finally:
                con.close()
            os.remove(p)
    return modes


def main():
    src = sys.argv[1]
    problems = []
    known = known_modes(src, problems)
    print("known giMode values: %s" % sorted(known))
    zips = []
    for root, _dirs, files in os.walk(os.path.join(src, "scenes")):
        zips += [os.path.join(root, f) for f in files if f.endswith(".zip")]
    zips.sort()
    if not zips:
        fail(problems, "control: no sample archive under scenes/")
    for z in zips:
        rel = os.path.relpath(z, src)
        modes = stored_modes(z)
        print("%s: giMode %s" % (rel, ",".join(modes) or "(none)"))
        if not modes:
            fail(problems, "%s: no stored giMode read (the scan cannot see this sample's scene)" % rel)
        for v in modes:
            if v not in known:
                fail(problems, "%s: stores giMode \"%s\", which the reader does not know: it opens with GI OFF" % (rel, v))
    print("%d archive(s) scanned" % len(zips))
    if problems:
        print("source.sample_gi_modes: FAILED (%d)" % len(problems))
        sys.stdout.flush()
        return 1
    print("source.sample_gi_modes: PASSED")
    sys.stdout.flush()
    return 0


if __name__ == "__main__":
    sys.exit(main())
