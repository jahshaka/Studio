#!/usr/bin/env python3
"""engine.service_priority's two boots (SHADER-SYSTEM-1 7.5; batch 4's fix): THE ROW PREPARES ITS OWN REPLAY.
The replay it measures exists only when the cache it boots on holds the scene's compute records - batch 4's feature end
met the box's shared engine cache emptied by another row ("replay 0/0 resolved/requests": its CONTROL red), so the row no
longer relies on what ran before it (CODING_RULES § 6). Both boots run on the row's home cache (JAHSHAKA_SHADER_CACHE_DIR,
fresh_home.sh --warm --cache engine):
  1. THE SEED: `jahengine --script script_service_priority_seed.js` draws the measured scene's atmosphere sky until its
     compute jobs land; its teardown files their records into the home's cache;
  2. THE MEASURE: `jahengine --script script_service_priority.js --test-doors` (its head says the laws) boots on them.
The verdict is both boots' exits; each boot's own output is printed in full.
Run: service_priority.py <jahengine> <seed.js> <measure.js>
"""
import subprocess
import sys

ROW = "engine.service_priority"


def boot(args, what):
    run = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    sys.stdout.write(run.stdout)
    ok = run.returncode == 0
    print(("ok:   " if ok else "FAIL: ") + "%s: jahengine exited %d" % (what, run.returncode), flush=True)
    return ok


def main():
    if len(sys.argv) != 4:
        print(__doc__.strip().splitlines()[-1], flush=True)
        print(ROW + ": FAILED (1)", flush=True)
        return 1
    jahengine, seed, measure = sys.argv[1:]
    failures = 0
    if not boot([jahengine, "--script", seed, "--name", ROW + ".seed"], "the seed boot (the records filed)"):
        failures += 1
    elif not boot([jahengine, "--script", measure, "--test-doors", "--name", ROW + ".measure"], "the measured boot"):
        failures += 1
    print(ROW + (": FAILED (%d)" % failures if failures else ": PASSED"), flush=True)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
