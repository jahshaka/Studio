#!/bin/bash
# job.sh submit <tree> build|test|six [--fixes <red>] [args...] | land [--fixes <seq>] | card [--fixes <red>] [--short <s>] [--targets a,b] -- <cmd>
# | full | build-run <tree> [--build <dir>] -- <cmd> | wait <id> | result <id> | retry <id> | status | report [--since <ISO>] [--json]
# | report --landings [--since <day>] | revert <seq> <member> | cancel <id> | install | --help - THE
# BUILD SERVER's CLIENT (BUILD-SERVER-1; lib/jobd.py the spool and the service `jah-build`, lib/jobs.py its pure decisions;
# buildserver/README.md the one page an agent reads; `job.sh --help` the whole usage). ONE command, ONE answer file of at most 30
# lines (line 1 PASS | RED | NO VERDICT: <why> | REFUSED: <why>; the last the job's log):
#   id=$(job.sh submit <tree> test --code)       then   job.sh wait <id>     (in the harness's background: it ends on the result)
#   id=$(job.sh submit <tree> land)              a finished lane lands itself on the trunk (rebase, --code --whole, the check, land)
#   id=$(job.sh submit <tree> card -- ctest --test-dir build-linux -R '^a\.row$')   a command on the tree's rig, the card's turn
#   id=$(job.sh submit <tree> build [--targets a,b | --fork])   the tree's build (or those targets; or the fork's install alone,
#                                                build-ogre.sh) on the build worker
#   job.sh build-run <tree> [--build <dir>] -- cmake --build <dir>   a script's OWN build, NO job: one ninja a build dir, the width
# exit (wait, result): 0 PASS, 1 RED, 2 REFUSED, 3 NO VERDICT (the service not running: 3, nothing submitted); 64 usage.
# The lead repo it still calls: JAH_LEAD_ROOT, else the user's own ~/Developer (lib/jobd.py's header).
unset DEBUGINFOD_URLS   # (no outside call from a tool or any child it runs: the lead's ruling 2026-11-23)
D="$(cd "$(dirname "$(readlink -f "${BASH_SOURCE[0]}")")" && pwd)"
exec python3 -I -B "$D/lib/jobd.py" "$@"
