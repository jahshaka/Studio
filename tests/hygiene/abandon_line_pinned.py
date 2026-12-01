#!/usr/bin/env python3
"""source.abandon_line_pinned - THE ENGINE's ABANDON LINE AND ITS READERS SAY ONE TEXT (REDS-C3; URGENT #255's class).

A cold prime that ends with a ray build in flight stores nothing for it: the engine's join-free exit prints ONE line on
its stdout (irisgl/engine/src/OgreRayQuery.cpp RayQueryTier::abandonAhead, `rayquery: the process end ABANDONED %u ...`)
and the cold-on runner (tests/support/warm_cold_rows.sh, its `gone=` grep) stamps no such run PRIMED. The two agree by
TEXT only, and so do the four cold rows that wrap the engine and keep its stdout, each passing the line through to its
own (lab.cold_first_frame, lab.warm_second_boot, mcp.engine_session, engine.creation_feedback): a rewording of any one
silently returns the false PRIMED. THE LAWS:
  (1) abandonAhead prints exactly one stdout format with a `%u` count; its text before the count is THE PREFIX;
  (2) the runner's `gone=` grep, read as the regular expression it is, finds that line (the format with its count 6)
      anchored at the line's start, and the count it extracts is 6;
  (3) each of the four wrappers names THE PREFIX on a line of code (a comment does not pass a line through).
The control: fed the engine's word reworded, the runner's grep reworded and a wrapper without the prefix, the check reds
on each before it reads the tree.

Run: abandon_line_pinned.py <source-dir>
"""
import os
import re
import sys

ROW = "source.abandon_line_pinned"
ENGINE = "irisgl/engine/src/OgreRayQuery.cpp"
RUNNER = "tests/support/warm_cold_rows.sh"
WRAPPERS = ["tests/lab/cold_first_frame.sh", "tests/lab/warm_second_boot.sh", "tests/engine/mcp_engine_session.py",
            "tests/engine/creation_feedback.py"]
FPRINTF = re.compile(r'fprintf\(\s*stdout\s*,\s*"((?:[^"\\]|\\.)*)"')
GONE = re.compile(r"gone=\$\(grep -m1 -oE '([^']*)'")


def check(texts):
    """the laws over {path: text}; returns the failures"""
    fails = []
    engine = texts[ENGINE]
    at = engine.find("bool RayQueryTier::abandonAhead()")
    end = engine.find("\n}\n", at)
    formats = FPRINTF.findall(engine[at:end]) if at >= 0 and end > at else []
    if len(formats) != 1 or "%u" not in formats[0]:
        return fails + ["(1) %s abandonAhead: %d stdout formats (%s) - one with a %%u count owed" % (ENGINE, len(formats),
                                                                                                  formats)]
    fmt = formats[0]
    prefix = fmt[:fmt.index("%")].rstrip(" ")
    line = fmt.replace("%u", "6").replace("\\n", "")
    if not prefix:
        return fails + ["(1) %s abandonAhead: the format %r has no text before its count" % (ENGINE, fmt)]
    greps = GONE.findall(texts[RUNNER])
    if len(greps) != 1:
        fails.append("(2) %s: %d `gone=` greps - one owed" % (RUNNER, len(greps)))
    else:
        pat = greps[0]
        try:
            m = re.match(pat, line) if pat.startswith("^") else None
        except re.error as e:
            m = None
            fails.append("(2) %s: the grep %r is no expression: %s" % (RUNNER, pat, e))
        count = re.search(r"[0-9]+$", m.group(0)) if m else None
        if not count or count.group(0) != "6":
            fails.append("(2) %s: the grep %r does not find the engine's line %r with its count 6" % (RUNNER, pat, line))
    for w in WRAPPERS:
        code = [l for l in texts[w].splitlines() if not l.lstrip().startswith("#") and prefix in l]
        if not code:
            fails.append("(3) %s names no %r on a line of code - the engine's line is not passed through" % (w, prefix))
    return fails


def main():
    if len(sys.argv) != 2:
        print(__doc__.strip().splitlines()[-1], flush=True)
        print(ROW + ": FAILED (1)", flush=True)
        return 1
    src = sys.argv[1]
    texts = {}
    for p in [ENGINE, RUNNER] + WRAPPERS:
        with open(os.path.join(src, p), errors="replace") as f:
            texts[p] = f.read()
    failures = 0
    for what, fed in [("the engine's word reworded", {ENGINE: texts[ENGINE].replace("end ABANDONED", "end LEFT")}),
                      ("the runner's grep reworded", {RUNNER: texts[RUNNER].replace("end ABANDONED", "end LEFT")}),
                      ("a wrapper without the prefix", {WRAPPERS[0]: texts[WRAPPERS[0]].replace("end ABANDONED", "")})]:
        reds = check({**texts, **fed})
        print(("ok:   " if reds else "FAIL: ") + "CONTROL: %s reds (%d)" % (what, len(reds)), flush=True)
        failures += 0 if reds else 1
    for f in check(texts):
        print("FAIL: " + f, flush=True)
        failures += 1
    if not failures:
        print("ok:   the engine's line, the runner's grep and the four wrappers say one prefix", flush=True)
    print(ROW + ": " + ("FAILED (%d)" % failures if failures else "PASSED"), flush=True)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
