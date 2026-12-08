#!/bin/bash
# shadercache.app (TEST-COST-1 B2; tests/support/session.sh) — THE APP's SHADER CACHE AFTER ITS FIRST LAUNCH, ONE SESSION ON
# .cold's HOME, A VERDICT PER LAUNCH by the names its split rows had (call 8): shadercache.app.cold (run 1 on a wiped data
# root) stays its OWN row (call 10: it is COLD - the warm-up's cold-on primes it) and this session REQUIRES its fixture;
# test_shader_cache_app.cpp says each mode's laws:
#   cold_gate_gap   `--gap cold`: the gate draws what the editor draws, from run 1's kept numbers (no launch);
#   warm            `--warm`: run 2 on .cold's home (the steady state's compiled == 0) - its home left WARM;
#   warm_gate_gap   `--gap warm`: the same law from run 2's kept numbers (no launch) - NOT RUN behind warm;
#   warm_saved      `--warm-saved`: run 2b on the home run 2 saved - NOT RUN behind warm;
#   cleared         `--cleared`: --clear-shader-cache on that warm home, cold again - NOT RUN behind warm_saved.
# usage: app_session.sh <test_shader_cache_app>   (its working directory the rows' build dir: the run files live there)
set -u
BIN=${1:?test_shader_cache_app}
. "$(dirname "$0")/../support/session.sh" shadercache.app
verdict_run cold_gate_gap "$BIN" --gap cold
verdict_run warm "$BIN" --warm
verdict_needs warm_gate_gap warm && verdict_run warm_gate_gap "$BIN" --gap no-such-run   # RED-ONCE ARM
verdict_needs warm_saved warm && verdict_run warm_saved "$BIN" --warm-saved
verdict_needs cleared warm_saved && verdict_run cleared "$BIN" --cleared
session_end
