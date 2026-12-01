#!/usr/bin/env python3
"""engine.creation_feedback - THE COMPILE REPORT TAKES A PIPELINE's MS FROM THE DRIVER (SHADER-SYSTEM-1 stage 8).

Every pipeline create chains VK_EXT_pipeline_creation_feedback (fork VulkanDevice::jahFeedbackBegin / jahFeedbackNote)
and the report (engine.shaders.compileReport) keeps the DRIVER's duration and its cache-hit bit; the fork's own bracket
around the same calls (RenderSystem::getJahCompileCosts, published as graphicsPsoMs + computePsoMs) is the second
instrument the first is held to. THE BOOTS (jahengine, script_creation_feedback.js: a Pbs floor under a sun, no GI, so
no ray gather: the Atom's cut gives the compute kind), each on a shader cache directory of the row's own
(JAHSHAKA_SHADER_CACHE_DIR) and a driver cache of its
own (__GL_SHADER_DISK_CACHE_PATH), both made EMPTY first:
  1. on the empty caches: everything compiles; the teardown saves;
  2. on what boot 1 saved.
THE LAWS:
  CONTROL: boot 1 had the extension (feedback true) and its graphics + compute pipelines read misses > 0 (the ray
           tier's pipelines, built at boot on a ray card whatever the scene, are outside the laws: their bracket is
           not JahCompileCosts');
  (1) THE DRIVER's MS: boot 1's misses' driver ms sum to the fork's bracket within 5 % (two instruments: a report that
      timed itself would equal it by construction);
  (2) THE LAYERS READ AT BOOT: boot 1's four layer entries read 0 bytes; boot 2's every layer has bytes > 0 and a read
      ms > 0;
  (3) THE HITS: boot 2's pipelines are hits (none a miss, none unknown, hits > 0).
RED ONCE (spikes/shader-system-1/w2b/red-once/engine.creation_feedback.txt): the feedback chain removed - every entry
"unknown": the CONTROL and (3) red.
Run: creation_feedback.py <jahengine> <script.js>
"""
import json
import os
import re
import shutil
import subprocess
import sys

ROW = "engine.creation_feedback"
LINE = re.compile(r"CREATION_FEEDBACK (\{.*\})")
ABANDONED = "rayquery: the process end ABANDONED"   # the engine's line (source.abandon_line_pinned holds the text)


def boot(args, what, env):
    run = subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, errors="replace", env=env)
    m = None
    for line in run.stdout.splitlines():
        m = LINE.search(line) or m
    ok = run.returncode == 0 and m is not None
    if not ok:
        sys.stdout.write(run.stdout)
    else:   # the engine's abandon line, passed through: a cold prime that printed it is NOT PRIMED (warm_cold_rows.sh)
        for line in run.stdout.splitlines():
            if line.startswith(ABANDONED):
                print(line, flush=True)
    print(("ok:   " if ok else "FAIL: ") + "%s: jahengine exited %d%s" % (
        what, run.returncode, "" if m else ", no CREATION_FEEDBACK line"), flush=True)
    if not ok:
        return None
    r = json.loads(m.group(1))
    print("info: %s: %s" % (what, json.dumps(r, sort_keys=True)), flush=True)
    return r


def main():
    if len(sys.argv) != 3:
        print(__doc__.strip().splitlines()[-1], flush=True)
        print(ROW + ": FAILED (1)", flush=True)
        return 1
    jahengine, script = sys.argv[1:]
    dirs = [os.path.abspath("creation-feedback-cache"), os.path.abspath("creation-feedback-driver")]
    for d in dirs:
        shutil.rmtree(d, ignore_errors=True)
        os.makedirs(d)
    env = dict(os.environ, JAHSHAKA_SHADER_CACHE_DIR=dirs[0], __GL_SHADER_DISK_CACHE_PATH=dirs[1])
    b1 = boot([jahengine, "--script", script, "--name", ROW + ".cold"], "boot 1, on empty caches", env)
    b2 = b1 and boot([jahengine, "--script", script, "--name", ROW + ".warm"], "boot 2, on boot 1's caches", env)
    for d in dirs:
        shutil.rmtree(d, ignore_errors=True)
    failures = 0
    if not b2:
        failures += 1
    else:
        drift = abs(b1["missMs"] - b1["costsMs"]) / b1["costsMs"] if b1["costsMs"] > 0 else 1.0
        checks = [
            (b1["feedback"] and b1["misses"] > 0,
             "CONTROL: boot 1 had the extension %s, %d of its %d graphics + compute pipelines misses (and %d ray "
             "pipelines, outside the law: the ray tier builds at boot on a ray card whatever the scene)"
             % ("on" if b1["feedback"] else "OFF", b1["misses"], b1["pipes"], b1["rays"])),
            (drift <= 0.05,
             "(1) THE DRIVER's MS: boot 1's misses %.3f ms by the driver, %.3f ms by the fork's bracket (%.2f %%, the bar 5 %%)"
             % (b1["missMs"], b1["costsMs"], 100.0 * drift)),
            (len(b1["layers"]) == 4 and all(l["bytes"] == 0 for l in b1["layers"]),
             "(2) boot 1's layer entries read 0 bytes: %s" % ", ".join("%s %d" % (l["layer"], l["bytes"]) for l in b1["layers"])),
            (len(b2["layers"]) == 4 and all(l["bytes"] > 0 and l["readMs"] > 0 for l in b2["layers"]),
             "(2) boot 2's every layer read bytes and ms: %s" % ", ".join(
                 "%s %d B %.3f ms" % (l["layer"], l["bytes"], l["readMs"]) for l in b2["layers"])),
            (b2["misses"] == 0 and b2["unknown"] == 0 and b2["hits"] > 0,
             "(3) THE HITS: boot 2's pipelines %d hits, %d misses, %d unknown" % (b2["hits"], b2["misses"], b2["unknown"])),
        ]
        for ok, what in checks:
            print(("ok:   " if ok else "FAIL: ") + what, flush=True)
            failures += 0 if ok else 1
    print(ROW + (": FAILED (%d)" % failures if failures else ": PASSED"), flush=True)
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
