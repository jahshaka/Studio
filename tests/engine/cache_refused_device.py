#!/usr/bin/env python3
"""engine.cache_refused_device - A REFUSED DEVICE LEAVES THE SHADER CACHE AS IT WAS (SHADER-SYSTEM-1, batch 4's fix; the
lead's law 2026-11-29: A CACHE THAT WAS NEVER LOADED NEVER SAVES).

THE CASE MET: batch 4's feature end - engine.ray_refusal's refused engines tore down with a cache whose keys lacked the GPU
terms load() adds (prepareDevice refuses before ensureHlms's load); the teardown's save read every layer on disk as "its key
moved", unlinked them all and published a manifest of nothing ("saved 0 files"), and the green row's home REPLACED the box's
shared engine cache: the next engine rows booted with "pipeline=no microcode=0 hlms=0 compute=0" (engine.service_priority's
red). THE DRIVER: the row's home holds the shared warm engine cache (fresh_home.sh --warm --cache engine links it); every
file of it is read (name, length, sha256: the writer's lock aside), then `jahengine --script script_cache_refused_device.js`
runs under the device fault injection JAHSHAKA_RAY_DENY_STORAGE_FORMAT=R32G32_UINT (the device cannot store the reflection's
state texel: no ray query) - a scene before any view, refused - and exits, its engine torn down; the files are read again.
THE LAWS:
  CONTROL: the home's cache was warm - its manifest names >= 1 layer file and the files are on disk (a law over an empty
           directory would pass with nothing to lose);
  (1) the refusal: the script's own check (the scene refused, rayQuery not available) - jahengine exits 0;
  (2) THE CACHE AS IT WAS: the same files, byte for byte - none removed, none added, none changed.
RED ONCE (spikes/shader-system-1/w2/red-once/engine.cache_refused_device.txt): the law's guard removed (saveStep's
`!mKeyInputs.haveGpu`).
Run: cache_refused_device.py <jahengine> <script_cache_refused_device.js>
"""
import hashlib
import os
import subprocess
import sys

ROW = "engine.cache_refused_device"
failures = 0


def check(ok, what):
    global failures
    print(("ok:   " if ok else "FAIL: ") + what, flush=True)
    if not ok:
        failures += 1


def snapshot(d):
    out = {}
    for root, _dirs, files in os.walk(d):
        for f in files:
            if f == "cache.lock":
                continue
            p = os.path.join(root, f)
            with open(p, "rb") as fh:
                data = fh.read()
            out[os.path.relpath(p, d)] = (len(data), hashlib.sha256(data).hexdigest())
    return out


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip().splitlines()[-1], flush=True)
        print(ROW + ": FAILED (1)", flush=True)
        return 1
    jahengine, script = sys.argv[1], sys.argv[2]
    cache = os.environ.get("JAHSHAKA_SHADER_CACHE_DIR", "")
    before = snapshot(cache) if cache and os.path.isdir(cache) else {}
    named = 0
    try:
        with open(os.path.join(cache, "cache-manifest.txt")) as fh:
            named = sum(1 for line in fh if line.startswith("file ") and line.split()[1] in before)
    except OSError:
        pass
    check(named >= 1, "CONTROL: the home's cache was warm - %d file(s) on disk, %d layer file(s) its manifest names "
          "(>= 1; %s)" % (len(before), named, cache or "JAHSHAKA_SHADER_CACHE_DIR unset"))
    env = dict(os.environ, JAHSHAKA_RAY_DENY_STORAGE_FORMAT="R32G32_UINT")
    run = subprocess.run([jahengine, "--script", script, "--name", ROW + ".engine"], env=env,
                         stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace")
    sys.stdout.write(run.stdout)
    sys.stdout.flush()
    check(run.returncode == 0, "(1) the refusal: jahengine's script exited 0 (%d)" % run.returncode)
    after = snapshot(cache) if cache and os.path.isdir(cache) else {}
    removed = sorted(set(before) - set(after))
    added = sorted(set(after) - set(before))
    changed = sorted(k for k in set(before) & set(after) if before[k] != after[k])
    check(not removed and not added and not changed,
          "(2) THE CACHE AS IT WAS: %d file(s) before, %d after, %d byte(s) before, %d after; removed %s, added %s, "
          "changed %s" % (len(before), len(after), sum(v[0] for v in before.values()),
                          sum(v[0] for v in after.values()), removed, added, changed))
    print(ROW + (": FAILED (%d)" % failures if failures else ": PASSED"), flush=True)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
