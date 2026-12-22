# THE BUILD SERVER — the one page an agent reads to use it

Every build, test, check and landing of a Studio tree is a JOB of the build server. You submit it, you wait for it, you read ONE
result file. Nothing else: no build, check or landing by hand, no log, no polling. Every rule file and agent definition points
here; none restates it. (The server's design: the lead repo's `SPECS/archive/2026-12/BUILD_SERVER_1_SPEC.md`.)

## 1. What it is, where it runs
- The service `jah-build` (a systemd user unit) runs `buildserver/lib/jobd.py serve` FROM THE TRUNK's INTEGRATION TREE. ONE build
  worker (one build at a time on the box) and ONE card worker (one card user at a time). It never cuts a running row and never
  kills anything it did not start.
- Its state is the SPOOL alone: `$JAH_JOBS_ROOT`, else `jobs/` under the box-local root (`$JAH_LOCAL_ROOT`, else `local/` beside
  the lead repo's MAIN checkout - a worktree of it has none of its own): `pending/`, `running/`, `done/<id>.result`, `logs/`. A
  crash re-queues what ran; a restart loses nothing.
- What it still CALLS in the lead repo (until BUILD-SERVER-1 stage 4 removes it): `spec.sh test|stop`, `queue.sh
  land-step|full-step`, `lib/queue.py` (report --landings, revert), `where.sh <tree> index`, and the libraries `local`, `util`,
  `buildslot`, `builddigest`, `gate` and `reds` (lead main's committed declared reds, judged by `gate.judge_declared`) - all reached through ONE variable, `JAH_LEAD_ROOT`, else the user's own `~/Developer`.
- THE CLIENT IS THE TRUNK's: `<the integration tree>/buildserver/job.sh` (below: `job.sh`; the lead tools' own calls use it,
  util.Paths.job_cmd). A lane's tree holds a copy frozen at its base: after a change of the spool's format it would write the
  old record - never call it. `job.sh --help` prints every verb.

## 2. The verbs
| verb | who | what |
|---|---|---|
| `job.sh submit <tree> <kind> [args]` | the lane | queues a job, prints its id (exit 3: the service is down, nothing queued) |
| `job.sh wait <id>` | the lane | ends when the result exists (an event, not a timer; a restart of the service never ends it) and prints it; run it in the harness's BACKGROUND |
| `job.sh result <id>` | anyone | prints a finished job's result file |
| `job.sh status` | anyone | what runs and WHY each job waits - for a question, never in a loop |
| `job.sh cancel <id>` | the submitter | removes a PENDING job, or ends one WAITING FOR ITS NEXT WORKER between its phases (NO VERDICT: cancelled); a phase that runs is never cut (exit 2) |
| `job.sh retry <id>` | the lead | a done job again at the tree's tips now (after a PAPERWORK fix) |
| `job.sh report [--since <day>]`, `report --landings`, `revert <seq> <member>` | the lead | the spool's monitor; the landings' records; the undo of a landing |
| `job.sh install` | the lead | after a server change LANDS: installs and RESTARTS the service from the trunk's integration tree; ends when the new server answers (exit 1: it ended first) |
| `job.sh build-run <tree> [--build <dir>] -- <cmd>` | a Studio script | NOT a job: waits while another ninja builds that dir, then runs `<cmd>` with the box's width appended |

## 3. The kinds
| kind | args | workers |
|---|---|---|
| `build` | none (the tree's default build) · `--targets a,b` · `--fork` (the fork's install alone: build-ogre.sh). A tree with no `build-linux/build.ninja`, any kind: the fork's install and the configure (`new-lane-worktree.sh --configure <tree>`) first | build |
| `test` | `--code`, `--code --whole`, `--list` (build only) · `--subsystem <s>`, `--inventory`, `--repeat <n> --rows <row>[,<row>...]` (the named rows n times, never served: the intermittent law), none = the check | build, then card |
| `six` | none: the selftest's five hash lines (the flag keeps its old name) | build, then card |
| `card` | `[--short <s>] [--targets a,b] -- <cmd>` (`s` = the row's price x 2 + 10, at most 90): a command on the tree's rig; a `ctest` runs in the tree's build dir (the server adds `--test-dir`); `--targets` builds only those targets, then its rows' targets (never the whole default build) | build (the tree, any command - or only its `--targets`; a ctest's rows' targets too; the warm-up of ITS rows only: row_boots.py; a command that names no row: both boot pairs), then card |
| `land` | `[--fixes <seq>]`: dry-run, rebase, `--code --whole`, the check, `spec.sh land`, the warm-up (in the trunk tree, never under a job running there; an exit not 0 said in the PASS). No six: THE FIVE ARE NOT A LANDING CONDITION (a lane whose change moves the picture runs a `six` job and names the moved pose with its cause; the `full` job runs them). What it can know before a build is judged at once, no worker held: `spec.sh rebase --dry-run` after the dry-run, the land gate again at the rebased tip, the trunk unmoved before `--code --whole` and the check | build and card, the landing |
| `full` | none: every row once and the five, at a STAGE's CLOSE - THE LEAD's only (its last row slice: the rows no landing selects, `measure` and `long`) | build, then card in slices |
`--fixes <red>` on any kind: A RED's FIXER, first in its worker's queue. Then a short card job's CARD phase, then a landing's step (ahead of every build phase, a short job's too), then the rest. A job runs at the tips it was SUBMITTED at. ONE JOB A
TREE: a job whose tree another running job uses waits for it (status: `waits: its tree runs job <id>`), holding no worker; a job
holds its tree from its start to its end - its build-and-card pair is ONE unit, so a job waiting between its phases (its build
done, the card busy) still holds it, and the tree's next job (a second card job, the lane's build, a land step in the trunk
tree) waits behind the pair instead of voiding it (`job.sh cancel` of the waiting job frees the tree). Its card phase still
answers NO VERDICT if a commit came meanwhile (submit again), and the tree's use count stays the guard: a card phase never runs
on binaries its own build phase did not make or check. A landing holds its tree to its end; a build refused because a check
runs in the tree is NO VERDICT, never RED.
THE OWNER's INSTANCE (`lib/owner.py`: the pid recorded in `queue/owner.pid`, or a process named `Jahshaka` on `:0`; read, never signalled):
while it lives no job that needs the card starts and no card phase begins, and nothing is built in the tree it runs from: a
job that needs no card and would build there (`build`, `test --code`, `--list`) is `REFUSED` with the reason; a job already
running there waits when it next asks for a worker (a land job past its check: at its `land` and `warm` steps; a build phase already
granted runs to its end) and goes on when he closes it. A land job's result has one line for each such wait: its start, its end
and its seconds; `status` says what it waits for and since when.
LIMITS: a hand door (§ 8) that builds is not held; a `jahlab` on `:0` with no record is NOT SEEN (record its pid).

## 4. The result file (all you read)
Line 1 is exactly one of `PASS`, `RED`, `NO VERDICT: <why>`, `REFUSED: <why>`; at most 29 lines follow (a RED's rows, each with
its first FAIL line and its log; a failed build's first error; the rows a PASS deferred; the call's id); the LAST line is the job's
log path; after a card phase, `OVER <row> <price> > <budget>` lines for the rows THE JOB ran or served (the full job: every row; the price step: this box's prices, the tree's budget law; a row lead main's committed `SPECS/OPEN_REDS.md` declares: `- DECLARED`), each ending with the row that run overlapped the longest and the table's price at its version (`(beside <row> for <n> s; the table: <price> at this version)`; a price with no run record has neither). THE PRICE IS A WARN, NEVER A LANDING's RED: a land job's own row or verdict `<row>::<v>` over its budget is a `WARN price: <row> <price> > <budget>` line, one with no price at its version `WARN price: <row> unpriced` - the verdict does not move (the budgets are judged at a stage's close, the `full` job); a row the job ran is judged on its own run, else at the table only at the version of its own record (a row a land job served: on this tree's own newest record of it; without one, the lane's own row at the table only at its version, any other at the table) - a name with no price there is named on an `UNPRICED (...)` line, never judged. `job.sh wait` / `result` exit 0 PASS, 1 RED, 2 REFUSED, 3 NO VERDICT. A NO VERDICT is never a red. A job that
SELECTED rows and answered ZERO (a ctest that ran none or whose selection lists none; a call whose reach selected rows and
that ran and served none) is NO VERDICT, never PASS; a call whose diff REACHED NO ROW passes with the line `no row reached by
the diff`.

## 5. What to do with each answer
- `PASS`: go on (a `land` PASS = landed: hand back).
- `RED`: fix the named row of YOUR code; the fix's diff re-read; submit again. (A `test` or `six` job is never RED for a row
  declared in lead main's committed `SPECS/OPEN_REDS.md` that the land gate's own judgement passes - inside its Band: such a
  row is named `DECLARED` in a PASS. OWN-ROW BY LAW, NOT BY TOUCH: a declared red of a row your lane only CHANGED (the call
  record's `own_changed`) is judged as any declared red, with a `WARN own-by-touch: <row>` line the final read rules; a red of a
  row your lane ADDED is always yours. A SKIPPED row is not a run row: a selection whose every row skipped is NO VERDICT.)
- `NO VERDICT: the tree moved (...)`: you committed while it waited - submit again. Any other NO VERDICT (the
  service is down, a timeout cold) is NOT a red: carry on with what needs no job and write it in your `SERVER:` line.
- A `WARN price:` line in a `land` PASS: landed; name the row in your report (its budget is judged at the stage's close).
- `REFUSED: <the owner's instance> and runs from this tree`: not a red of yours - carry on with what needs no build of that tree;
  submit again when he has closed it. `REFUSED: CODE ...`: fix your code, `land` again. `REFUSED: the lane claimed a fix it did not make ...`: a red your spec
  CLAIMS (`spec.sh claim`) is still red, its row did not run, or (a `<row> (over its budget)`) its row is still OVER or the price
  step answered none - fix it or drop the claim, `land` again. (A check record with no `own`: every row the check selected is
  priced as yours at the price step.) `REFUSED: PAPERWORK ...`: hand back - the lead fixes it in place and
  `job.sh retry`s. `REFUSED: CONFLICT ...`: `spec.sh rebase`, resolve, `land` again.

## 6. Per role, the shortest life
- BUILDER / SHADER-BUILDER (parent the trunk): code + its code tests; before each commit `test --code` -> PASS -> commit (never
  commit while your job is unanswered). A card row while developing: `card --short <s> -- ctest -R '^<row>$'`. Stage end: `test
  --code --whole` (a picture stage: `six`). Close: the reader's FINAL verdict file at your tip, then ONE command, the lead repo's
  `scripts/lead/closelane.sh <SPEC> <your REPORT> --team <type> --out <file>` in the background (`spec.sh done` - the lane's report,
  never the read: `done` refuses a read - then the `land` job; last line `CLOSE <SPEC>: LANDED <seq>`); never a hand `done` then a
  hand `land` submit. A parent that is not the trunk: a `test` job, then `spec.sh land` by hand.
- READER: no jobs. FINAL mode reads the lane's jobs' RESULT FILES (their ids in the hand-back) and their call records, and the kept
  red-once file of every row the lane added (a `WARN red-once:` or `WARN own-by-touch:` line is the read's to rule).
- RUNNER: `scripts/rig.sh up|run|down` as before (interactive, not a job); a binary at another sha: a `build` job of that tree.
- TEST-ENGINEER: a Studio harness or server fix lands by its own `land` job; a server change is then reinstalled by the lead.
  The server's own unit tests: `python3 -I -B -m unittest discover -s buildserver/tests/unit` (the row `source.buildserver_unit`).
- MERGE-SURGEON: jobs of the scratch tree: `build`, its tests as `test` and `card` jobs, the five as one `six` job.
- THE LEAD: reads result files and `job.sh report`; PAPERWORK fixed in place and `job.sh retry`; the stage-close `full` job;
  `job.sh install` after a server landing. Never a build, check or landing by hand.

## 7. Never
Commit while your job runs; build, check or land by hand; poll `status`; read a log for a verdict; hold the card around a warm-up;
touch `:0`.

## 8. The hand doors left, and when
`scripts/rig.sh` (the runner, a triage reproduction, an interactive diagnosis); `spec.sh land` (a lane whose parent is not the
trunk); a Studio script's own build goes through `job.sh build-run` (build-ogre.sh, row_targets.py, sanitize.sh, scale-shells.sh).

## 9. Your hand-back's `SERVER:` line
One line: what you needed from the server and did not have, or `none`.

## 10. Running unattended
We work logged in. The unit restarts the service on a failure (`Restart=on-failure`), nothing waits on a person and all state is
the spool's - so `loginctl enable-linger` (the owner's switch, never thrown by a tool) is the ONE change that keeps it running
after a logout.
