#!/usr/bin/env python3
"""cold_setups.py <ctest dir> <rows-file> - THE FIXTURE SETUPS A COLD ROW NEEDS, BY CTEST's OWN INVENTORY (REDS-C5; lane A's find,
spikes/shader-reds-2/triage-corrupt_layer.ceiling.txt): the cold-on runner (warm_cold_rows.sh) runs a row's command ALONE, so a
row that REQUIRES a fixture met no setup - shadercache.corrupt_layer.ceiling copied a cache its .cold had not made and exited 1;
app.window_answers and samples.cold_open.import ran on homes their .fresh_home had not made. For every row of <rows-file> (one
cold row a line, its name the first tab field) whose FIXTURES_REQUIRED is not empty, ONE line: <row> TAB <setup>|<setup>... -
the tests whose FIXTURES_SETUP names one of its fixtures (`ctest --show-only=json-v1`: ctest's own subdirs() chain, never a
walk of the build tree). ctest runs a setup's own required setups itself. Nothing printed for a row that requires none, and
nothing at all where ctest lists no test (a toy's build). FAIL CLOSED (the lead's ruling on REDS-C5's re-read): ctest that
fails, times out or prints no inventory is exit 3 with the reason on stderr - the runner then FAILS its call, never primes a
row without its setups. Exit 0; 2 on a usage error; 3 when ctest's inventory cannot be read."""
import json
import subprocess
import sys


def main():
    if len(sys.argv) != 3:
        print(__doc__.splitlines()[0], file=sys.stderr)
        return 2
    try:
        r = subprocess.run(["ctest", "--test-dir", sys.argv[1], "--show-only=json-v1"], capture_output=True, text=True,
                           timeout=60)
        if r.returncode != 0:
            raise ValueError("ctest exit %d: %s" % (r.returncode, (r.stderr or r.stdout).strip().splitlines()[-1:]))
        tests = json.loads(r.stdout)["tests"]
    except (OSError, ValueError, KeyError, TypeError, subprocess.TimeoutExpired) as e:
        print("cold_setups: ctest's inventory of %s cannot be read (%s)" % (sys.argv[1], e), file=sys.stderr, flush=True)
        return 3
    props = {t["name"]: {p["name"]: p["value"] for p in t.get("properties", [])} for t in tests}
    setups = {}
    for name, p in props.items():
        for fx in p.get("FIXTURES_SETUP", []):
            setups.setdefault(fx, []).append(name)
    with open(sys.argv[2], errors="replace") as f:
        rows = [l.split("\t", 1)[0] for l in f if l.strip()]
    for row in rows:
        need = sorted({s for fx in props.get(row, {}).get("FIXTURES_REQUIRED", []) for s in setups.get(fx, [])})
        if need:
            print("%s\t%s" % (row, "|".join(need)), flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
