"""jobs.py - THE BUILD SERVER's PURE DECISIONS (BUILD-SERVER-1 stage 1; the lead repo's SPECS/archive/2026-12/BUILD_SERVER_1_SPEC.md "THE DOMAIN's RULES"): no I/O,
no clock, no subprocess - every input is fed, so each decision is a unit test (buildserver/tests/unit/test_jobs.py). The service
(lib/jobd.py) reads the spool, the tips, the owner's pid and the call record, asks here, and acts.

  THE JOB      {id, kind, tree, tips{studio,irisgl,fork}, args[], by, at[, fixes, started, ended]}; kinds build | test | six |
               land | card | full; id = <UTC stamp>-<pid>
  THE STATES   pending -> running -> done; a crash's running job goes back to pending; cancel removes a PENDING job only
  THE RESULT   line 1 PASS | RED | NO VERDICT: <why> | REFUSED: <why>, at most 29 more, the last the job's log; exit 0/1/2/3
  THE HOLD     (S3: SPLIT) a job holds a WORKER only for the PHASE that needs it (phases()): a check or the six holds the BUILD
               worker for its build (then the warm-up, when a card row follows, and the tree's code index: BUILD_STEPS) and the
               CARD worker for its rows; a running job asks its next worker and waits for it like a new one (pick).
  THE ORDER    first come, first served per worker (ONE build worker, ONE card worker; a land job also holds THE LANDING, one
               at a time), A RED's FIXER FIRST (`--fixes`); no job that needs the card starts - and no card phase begins - while
               the owner's instance lives, and it holds no worker meanwhile; a land job waits the same way while THE TRUNK's HOLD
               stands, unless it is submitted `--fixes <a held landing>`. A SHORT `card` job (`--short <s>`, 1-90) goes beside a
               running card user that is not sliced (the lock passes it at the holder's next release), and at a SLICE boundary of
               the `full` job (never inside a slice); the `full` job's next slice goes after every other waiting card job.
  THE LANDING  (S2) the steps LAND_STEPS, each decided by land_turn; the dry-run's objections by KIND_CLASS (CODE | PAPERWORK),
               but a kind a later step makes (STEP_MADE: base, feature-end) - that step decides it.
  THE CLOSE    (S3) the `full` job (the lead submits it at a stage's close: RULINGS 18): the trunk's tip in the queue tree, its build phase, then its card SLICES (full_plan: one per
               subsystem of the inventory, the measure rows, the six), judged together (full_verdict)."""
import collections
import datetime
import json
import os

KINDS = ("build", "test", "six", "land", "card", "full")
SHORT_MAX = 90   # a short card job's declared seconds, 1-90 (DOCS/RIG_RULES.md)
STATES = ("pending", "running", "done")
MAX_LINES = 30
EXIT = {"PASS": 0, "RED": 1, "REFUSED": 2, "NO VERDICT": 3}


def lead_root(env, home):
    """THE LEAD REPO the server still calls (stage 2b; stage 4 removes the span), by ONE variable: JAH_LEAD_ROOT, else <the user's
    passwd home>/Developer - its canonical spelling, never $HOME (a rig call's HOME is its data root)."""
    return env.get("JAH_LEAD_ROOT") or os.path.join(home, "Developer")


def job_id(stamp, pid):
    """<UTC stamp>-<pid of the submitter>: the stamp `%Y%m%dT%H%M%S.%fZ` sorts as the arrival order (first come, first served)."""
    if not stamp or not str(pid).isdigit():
        raise ValueError(f"a job id needs a stamp and a pid (got {stamp!r}, {pid!r})")
    return f"{stamp}-{pid}"


def new_job(jid, kind, tree, tips, args, by, at):
    """A job record, refused (ValueError, by name) when its kind is unknown."""
    if kind not in KINDS:
        raise ValueError(f"unknown kind {kind!r} (one of {', '.join(KINDS)})")
    args, fixes = list(args), None
    if kind == "land":
        fixes_of(args)
    elif args[:1] == ["--fixes"]:   # A RED's FIXER (S3): `job.sh submit <tree> <kind> --fixes <the red> ...` - first in its queue
        if len(args) < 2 or not args[1].strip() or args[1].startswith("-"):
            raise ValueError("--fixes takes the red the job fixes (its row or its landing seq)")
        fixes, args = args[1], args[2:]
    if kind == "card" and not card_split(args).cmd:
        raise ValueError("a card job needs its command: job.sh submit <tree> card [--short <s>] [--targets <t>[,<t>...]] -- <cmd...>")
    if kind == "full" and args:
        raise ValueError("a full job takes no args: the trunk's tip, every row (job.sh submit <the queue tree> full)")
    if kind == "build":
        build_targets(args)
    j = {"id": jid, "kind": kind, "tree": tree, "tips": dict(tips), "args": args, "by": by, "at": at}
    return dict(j, fixes=fixes) if fixes is not None else j


def build_targets(args):
    """THE TARGETS OF A `build` JOB (BUILD-SERVER-1 S4: `spec.sh reprice`'s builds take the build worker): `[--targets <t>[,<t>...]]`
    -> [targets] ([]: the default build); `--fork` -> None: THE FORK STEP alone (S5: build-ogre.sh of a tree whose fork pin moved,
    by a hand's `spec.sh rebase` or `spec.sh merge`'s rebase - never beside the build worker); anything else refused (ValueError)."""
    a = list(args or [])
    if not a:
        return []
    if a == ["--fork"]:
        return None
    targets = [t for t in a[1].split(",") if t.strip()] if len(a) == 2 and a[0] == "--targets" and not a[1].startswith("-") else []
    if not targets:
        raise ValueError("a build job takes only --targets <target>[,<target>...] (none: the default build) or --fork (the fork's "
                         "install alone)")
    return targets


Card = collections.namedtuple("Card", "short cmd targets")


def card_split(args):
    """Card(short: the declared short seconds or None, cmd: the command, targets: [the build targets] - [] the tree's default
    build) of a card job's args `[--short <s>] [--targets <t>[,<t>...]] [--] <cmd...>`. `--targets` (STEP-4B-DESIGN-4B.2 ruling
    C1, THE ENGINE GATE): its build phase builds ONLY those targets (then its rows' own), never the whole default build; refused
    with an empty or `-` value, as a build job's `--targets` (build_targets)."""
    a, short, targets = list(args or []), None, []
    while a[:1] in (["--short"], ["--targets"]):   # (either order)
        if a[0] == "--short":
            if len(a) < 2 or not a[1].isdigit() or not 1 <= int(a[1]) <= SHORT_MAX:
                raise ValueError(f"--short takes 1-{SHORT_MAX} seconds")
            short = int(a[1])
        else:
            targets = [] if len(a) < 2 or a[1].startswith("-") else [t for t in a[1].split(",") if t.strip()]
            if not targets:
                raise ValueError("--targets takes <target>[,<target>...]")
        a = a[2:]
    if a[:1] == ["--"]:
        a = a[1:]
    return Card(short, a, targets)


def move(state, event):
    """THE STATE MACHINE: the next state, None for a job removed (cancel), ValueError for a move that is not allowed."""
    table = {("pending", "start"): "running", ("running", "finish"): "done", ("running", "restart"): "pending",
             ("pending", "cancel"): None, ("pending", "refuse"): "done"}   # (owner_refusal: it never ran)
    if (state, event) not in table:
        if event == "cancel":
            raise ValueError(f"cancel removes a PENDING job only: this one is {state} (a running job is never cut)")
        raise ValueError(f"no move {event!r} from {state!r}")
    return table[(state, event)]


def recover(running_ids):
    """At the service's start every job left in running/ (a crash, a stop) goes back to pending/, in its arrival order."""
    return [(jid, move("running", "restart")) for jid in sorted(running_ids)]


def moved(at_submit, now):
    """None when the tree's tips equal those the job was submitted at; else the NO VERDICT line (never a run of other code)."""
    for k in ("studio", "irisgl", "fork"):
        a, b = (at_submit or {}).get(k), (now or {}).get(k)
        if a != b:
            return f"NO VERDICT: the tree moved ({k} {(a or '-')[:12]} -> {(b or '-')[:12]})"
    return None


def phases(job):
    """THE WORKER OF EACH PHASE (S3, SPLIT THE HOLD): a build, a `--code` or a `--list` test: the build; a check, a `--subsystem` /
    `--inventory` test, the six, the full job: the build, THEN the card (the build worker is free while the rows run); a card job:
    the build, THEN the card - a ctest's rows' targets too (FINAL-READ-S3 point 8: rig.sh's --build-first built them on the card
    worker, a second build beside the build worker), and ANY other command on the tree built at its tips (SERVER-UPG-3 (2):
    TEST-COST-1-B1's void card job ...1708846, a python script, ran on a stale measuring-arm build); a land job: THE LANDING (one
    at a time), its steps taking the build or the card as LAND_WORKER says."""
    k = job["kind"]
    if k == "build" or (k == "test" and any(a in ("--code", "--list") for a in job.get("args") or [])):
        return ["build"]
    if k == "land":
        return ["land"]
    return ["build", "card"]


def is_ctest(job):
    """a card job whose command is a ctest (its rows' targets built first; its result its junit)"""
    cmd = card_split(job.get("args")).cmd
    return job["kind"] == "card" and bool(cmd) and os.path.basename(cmd[0]) == "ctest"


# THE PER-CHUNK JUNIT (Studio d4f053aac, BUILD-SERVER-1 S3: scripts/rig_rows.py writes one junit per chunk and merges them): a ctest
# card job on a tree whose history lacks it would run its rows as ONE PIECE (URGENT #262) - it answers NO VERDICT instead
PER_CHUNK_JUNIT = "d4f053aacb9872fbfdc3043136941c37411dfd3e"


def chunk_refusal(job, has_per_chunk):
    """None, or the NO VERDICT of a ctest card job on a tree whose history lacks PER_CHUNK_JUNIT (`has_per_chunk`: `git
    merge-base --is-ancestor <it> HEAD` exit 0)"""
    if not is_ctest(job) or has_per_chunk:
        return None
    return (f"NO VERDICT: the tree's history lacks Studio {PER_CHUNK_JUNIT[:9]} (rig_rows.py's per-chunk junit) - a ctest card "
            "job there would run ONE PIECE (URGENT #262); nothing run")


def needs_card(job):
    return job["kind"] == "land" or "card" in phases(job)


def is_short(job):
    return job["kind"] == "card" and card_split(job.get("args")).short is not None


def sliced(job):
    """the full job runs its card phase in SLICES (full_plan) and gives the card worker up between them"""
    return job["kind"] == "full"


def fixer(job):
    return job.get("fixes") is not None or (job["kind"] == "land" and fixes_of(job.get("args")) is not None)


def rank(job, w):
    """THE ORDER BEFORE THE ARRIVAL, of `job` asking the worker `w`: a RED's fixer first (PROCESS § 3 box (5)), then a short card
    job's CARD phase, then a land job's step, then the rest, the full job's slices last (it yields between slices to every waiting
    card job). A short card job's BUILD phase is an ordinary build, behind a landing's step (SERVER-UPG-6, the lead 2026-12-08:
    land job 20261208T113437.258548Z-3345987 read "waits: the build worker" from 11:34 past 14:37 while short card jobs' build
    phases - one of them a 36-row cold warm-up - took the build worker ahead of it, rank 1 before 2, one after another)."""
    if fixer(job):
        return 0
    if is_short(job):
        return 1 if w == "card" else 3
    return 2 if job["kind"] == "land" else 4 if sliced(job) else 3


def holds(job):
    """the workers a RUNNING job holds now (`holds`, set by its grant; a record with none: its first phase's)"""
    return set(job["holds"]) if "holds" in job else {phases(job)[0]}


def between_phases(job):
    """A RUNNING job WAITING FOR ITS NEXT PHASE's WORKER, holding none (SERVER-UPG-4 (2), B2's SERVER: line 2026-12-08: a card job
    whose build phase was done waited ~2 h for the card worker behind two landings, its tree held against the lane's build jobs
    and `job.sh cancel` refused it as running): it can be cancelled - which frees its tree. It still HOLDS its tree (SERVER-UPG-8
    (2): its build-and-card pair is one unit for the tree; jobs.pick). Never a land job (THE LANDING
    held from its dry-run to its end: its rebase moved the tree) nor the full job (one card phase in slices, the worker given up
    between two)."""
    return bool(job.get("want")) and not holds(job) and job["kind"] != "land" and not sliced(job)


def changes_tree(job):
    """THE GRANT CAN CHANGE THE TREE (SERVER-UPG-6 (5), the lead 2026-12-08: two runners' card jobs on the trunk tree each read NO
    VERDICT, 20261208T103942.593747Z-2375715 and 105117.504522Z-2391990, because the other's CARD phase was counted as a use):
    the grant `job` holds now (holds) is counted in Service.used only when it can change the tree - a build phase; a land job's
    step that takes a worker (rebase, code-whole, check, land: each moves or builds a tree; its start, the dry-run,
    takes none); the card phase of a test, six or full job (its `spec.sh test` call builds the tree first, util.build: a commit or
    an edit since its build phase is built there) - never a CARD job's card phase (its command on the rig: it builds nothing)."""
    h = holds(job)
    if job["kind"] == "land":   # (its warm-up boots the built tree into the box's store: it neither moves nor builds it)
        return bool(h - {"land"}) and job.get("trunk_step") != "warm"
    return "build" in h or job["kind"] != "card"


# THE STAMP's STATE (cmake/BuiltFrom.cmake:100-108): the binaries of a tree are what its build dir's BUILT_FROM says at this state
STAMP_STATE = ("studio", "irisgl", "dirty", "fork_dirty", "content")


def stamp_of(text):
    """the BUILT_FROM stamp's `key=value` lines as a dict, or None (no stamp: `text` None)"""
    if text is None:
        return None
    return {k: v for k, s, v in (ln.partition("=") for ln in text.splitlines()) if s}


def build_changed_nothing(before, after):
    """A PASSED BUILD PHASE THAT CHANGED NOTHING (SERVER-UPG-6 (5)(B), the Head of Build and Test's ruling 2026-12-08 12:17: X's
    waiting card job voided by Y's no-op build): True only when the stamp read at the phase's grant (`before`) and at its end
    (`after`, stamp_of each) are both PRESENT and KNOWN - every STAMP_STATE key a value (a sha `unknown` is none), `content` a
    real hash (`?`: built_from.py did not answer, BuiltFrom.cmake:91,96), `stale=0`, a non-empty `targets` - with studio,
    irisgl, dirty, fork_dirty and content EQUAL and the targets after holding every target before (an equal state not stale ADDS
    the pass's targets: BuiltFrom.cmake:100-108, "A then B = A + B"; a claim dropped means a target rebuilt). The caller asks only
    for a build phase that PASSED, never a fork build nor a land step (Service.unused). THE KNOWN LIMITS (inputs the state does not
    hold; no existing single call reads them, so they are not closed): a RECONFIGURE with a changed CMake option at equal bytes
    (binaries rebuilt, the state equal), and a fork re-installed by hand at an equal pin (fork_dirty is a flag, not a hash)."""
    for s in (before, after):
        if not s or s.get("stale") != "0" or s.get("content") in (None, "", "?") or not s.get("targets") \
                or any(s.get(k) in (None, "", "unknown") for k in STAMP_STATE):
            return False
    if any(before[k] != after[k] for k in STAMP_STATE):
        return False
    return set(before["targets"].split(",")) <= set(after["targets"].split(","))


def tree_used(seen, now, own=0):
    """None, or the NO VERDICT of a card phase whose tree ANOTHER job changed while this one waited between its phases (SERVER-UPG-4
    (2), the FINAL read of b3e653860 BACK, the lead's ruling: a build of an uncommitted edit - one that FAILS too, leaving part of
    the tree relinked and BUILT_FROM unwritten (cmake/BuiltFrom.cmake:6-9) - is never run as this job's). THE GUARD since
    SERVER-UPG-8 (2): the job keeps its tree between its phases (jobs.pick), so no other job's phase runs there - the count says so
    at every card grant, and a hole in that hold is a NO VERDICT, never a run on another's binaries. `seen` / `now`: the tree's use count (Service.used: one for each grant on the tree that can change
    it, changes_tree, by any job) at this job's build-phase grant and at its card-phase grant; `own`: 1 when that card-phase grant
    counted itself (a test, six or full job's), 0 when it builds nothing (a card job's); only its own between them: None. A count
    unknown (None): NO VERDICT, never a run."""
    if seen is not None and now == seen + own:
        return None
    others = f"{now - seen - own} phase(s) of other jobs" if seen is not None and now is not None else "its use unknown"
    return f"NO VERDICT: its tree was used by another job while it waited for its worker ({others}) - submit again"


# THE LAND STEPS THAT RUN IN THE TRUNK TREE (SERVER-UPG-4, landing 107: a land job's `land` step fast-forwarded and BUILT the
# trunk tree while the lead's card job 20261208T082603.342437Z-566354 ran in it - the run voided, the land NO VERDICT at
# BuiltFrom.cmake:52): `land` (`spec.sh land`: the move and its build) and
# `warm` (SERVER-UPG-6 (1): the warm-up of the landed tip boots the trunk's binaries - never under a job running there)
TRUNK_STEPS = ("land", "warm")


def trunk_of(job):
    """the TRUNK tree a land job asks for or holds in a TRUNK_STEPS step (its dry-run's `ptree`, `trunk_step` set), else None"""
    return os.path.normpath(job["ptree"]) if job.get("kind") == "land" and job.get("trunk_step") and job.get("ptree") else None


CANCELLED_BETWEEN = "NO VERDICT: cancelled by job.sh cancel (its build phase done, waiting for its next worker; never run further)"


def owner_refusal(job, owner, trees):
    """None, or the REFUSED head of a PENDING job that would build in a tree the owner's instance runs from (`owner`: why it lives,
    `trees`: owner.owner_running's, canonical): never rebuilt under him (CLAUDE.md THE PROTECTIONS). A job that needs the card
    is not refused: it waits for him whatever its tree (pick) and builds nothing before."""
    if not owner or needs_card(job) or os.path.normpath(job["tree"]) not in trees:
        return None
    return f"REFUSED: {owner} and runs from this tree - it is never rebuilt under him: submit again when he has closed it"


def owner_spans(spans, lands, waits, owner, at):
    """THE LAND JOBS' WAITS FOR THE OWNER's INSTANCE ON RECORD ({id: [[start, end | None], ...]}) after a schedule at `at`: `lands`
    the land jobs' ids, `waits` pick's reasons, `owner` why he lives (None: he does not). A wait opens, stays open or ends."""
    out = {}
    for i in lands:
        s = [list(x) for x in spans.get(i, [])]
        opened, now = bool(s) and s[-1][1] is None, bool(owner) and owner in waits.get(i, "")
        if now and not opened:
            s.append([at, None])
        elif opened and not now:
            s[-1][1] = at
        if s:
            out[i] = s
    return out


def owner_wait_lines(spans, at):
    """a land job's result lines, one a wait of owner_spans (one still open ends at `at`: the service stops)"""
    t = datetime.datetime.fromisoformat
    return [f"waited for the owner's instance: {a} to {b or at}, {(t(b or at) - t(a)).total_seconds():.0f} s" for a, b in spans]


def pick(pending, running, owner, hold=None, owner_trees=()):
    """THE SCHEDULER: (the grants - each a copy of its job with `holds`, the workers it takes now: a pending job's start, or a
    running job's next phase (its `want`) - and {id: why a job waits}). Each worker first come, first served in rank() order: a
    job waiting for a worker holds it for every later job. `owner`: why the owner's instance lives (None: it does not) - no job
    that needs the card STARTS while it does and no card phase begins, and such a job holds NO worker for the jobs behind it (a
    build or a `--code` test of another tree runs during his session; one of a tree he runs from is refused before it is picked:
    owner_refusal). `owner_trees`: the trees he runs from - a RUNNING job's step there waits for him too (a land job's `land` and
    `warm` in the trunk tree, or a step in its own). `hold`: THE TRUNK's HOLD {landing seq: why} - a land job
    waits while it stands, holding nothing, unless it is submitted `--fixes` one of those seqs (two land jobs: one after the
    other, each on the trunk as it stands when it starts). A SHORT card job (one at a time) starts beside a card user that is
    not sliced - the lock passes it at that holder's next release - and while a slice runs it waits for the slice's end. ONE JOB A
    TREE: a job whose tree a running job uses waits, holding no worker - a running job holds its tree from its start to its end,
    BETWEEN its phases too (SERVER-UPG-8 (2): its build-and-card pair is one unit, the tree's second job queued behind it)."""
    busy = set()
    for j in running:
        busy |= holds(j)
    # ONE JOB A TREE (SERVER-UPG-2, TEST-COST-1-B1's false REDs of 2026-12-08: four card jobs of one tree submitted at once - the
    # build phase of one BUILT the tree while another's card phase ran its rows there, and BuiltFrom refused the build: RED): a
    # job whose tree a running (or just granted) job uses waits for it, holding NO worker - another tree's job takes the worker.
    # A JOB BETWEEN ITS PHASES KEEPS ITS TREE (SERVER-UPG-8 (2): the 18 "its tree was used by another job" NO VERDICTs of 12-08,
    # 253 min, were each a card job voided by a SIBLING of its tree whose phase ran between its two; Service.used's count stays
    # the guard - a card phase never runs on binaries its own build phase did not make or check)
    in_use = {os.path.normpath(j["tree"]): j["id"] for j in running if j.get("tree")}
    # THE TRUNK TREE IS A TREE (landing 107): a land job in a TRUNK_STEPS step holds the trunk tree too (trunk_of), once granted
    in_use.update({trunk_of(j): j["id"] for j in running if trunk_of(j) and not j.get("want")})
    mid_slice = any(sliced(j) and "card" in holds(j) for j in running)
    cands = sorted([(j, True) for j in pending] + [(j, False) for j in running if j.get("want")],
                   key=lambda c: (rank(c[0], phases(c[0])[0] if c[1] else c[0]["want"]), c[0]["id"]))
    grants, waits, held = [], {}, set()
    for j, new in cands:
        w = phases(j)[0] if new else j["want"]
        if owner and (w == "card" or (new and needs_card(j))):
            waits[j["id"]] = f"waits: {owner}"
            continue
        if new and j["kind"] == "land" and hold and fixes_of(j.get("args")) not in hold:
            waits[j["id"]] = "waits: " + "; ".join(hold[s] for s in sorted(hold))
            continue
        tree = os.path.normpath(j["tree"]) if j.get("tree") else None
        if tree in in_use and in_use[tree] != j["id"]:
            waits[j["id"]] = f"waits: its tree runs job {in_use[tree]} (one job a tree)"
            continue
        trunk = None if new else trunk_of(j)   # (a land job's step in the trunk tree waits for the job running there)
        if owner and not new and {tree, trunk} & set(owner_trees):
            waits[j["id"]] = f"waits: {owner} and runs from the tree this step works in"
            continue
        if trunk in in_use and in_use[trunk] != j["id"]:
            waits[j["id"]] = f"waits: its trunk tree runs job {in_use[trunk]} (one job a tree)"
            continue
        need = {w}
        if is_short(j) and w == "card":   # (a short job's CARD phase - a ctest's build phase comes first, on the build worker)
            if "short" in busy | held:
                waits[j["id"]] = "waits: a short card job runs"
                continue
            if "card" in busy and not mid_slice:
                need = {"short"}   # (beside the card user: the lock grants it at that holder's next release)
            elif "card" in busy | held:
                waits[j["id"]] = "waits: the card worker (" + ("a slice of the full job: its end" if mid_slice else "queued") + ")"
                continue
            else:
                need = {"card", "short"}
        if need & (busy | held):
            waits[j["id"]] = "waits: the " + " and ".join(sorted(need & (busy | held))) + " worker"
            held |= need
            continue
        grants.append(dict(j, holds=sorted(need)))
        busy |= need
        if tree:
            in_use[tree] = j["id"]
        if trunk:
            in_use[trunk] = j["id"]
    return grants, waits


def spec_of_tree(records, tree):
    """(the open spec record whose worktree is `tree` (both spelled canonically by the caller), None) or (None, the NO VERDICT
    line naming the cause: a test, six or land job runs a spec's verbs - never a silent no-op, RULINGS 17)."""
    want = os.path.normpath(tree)
    hits = [r for r in records if r.get("worktree") and os.path.normpath(r["worktree"]) == want]
    if hits:
        return hits[-1], None
    return None, (f"NO VERDICT: no open spec record has the tree {tree} - a test, six or land job runs `spec.sh` verbs of the "
                  "tree's spec (`spec.sh new` opens one); a build job needs none")


def test_cmd(lead, spec, args):
    return [os.path.join(lead, "scripts", "lead", "spec.sh"), "test", spec, *args]


# ---- THE BUILD WORKER's STEPS (S3): build, then the warm-up ONLY when a card row follows (the harness audit's Q3: a warm-up that
# no row used is a server fault), then the tree's code index (where.sh <tree> index) - after EVERY build ---------------------------
def build_steps(card_follows, rows=False, fork=False, new=False):
    """the build phase's steps: the build; THE ROWS' OWN TARGETS (`rows`: what the card phase will run needs targets out of the
    default build - the on-demand `*_asan` twins, FINAL-READ-S3-r2's carry) built HERE, on the build worker; the warm-up when a
    card row follows; the index. A `build --fork` job: THE FORK STEP alone (build-ogre.sh; the Studio build is its caller's next).
    `new`: a tree with no build dir yet (no build.ninja): the fork's install and the configure come first"""
    if fork:
        return ["fork"]
    return (["fork", "configure"] if new else []) + ["build"] + (["rows"] if rows else []) + (["warm"] if card_follows else []) + ["index"]


TREE_IN_USE = 3   # a build child's exit: a check runs in the tree (its live mark) - the build refused, NO VERDICT, never RED


def build_turn(step, rc, card_follows, rows=False, fork=False, new=False):
    """After `step` of the build phase ended with `rc`: (the next step or None: the phase is done, the head of a FAILED phase or
    None). A failed build ends the job (RED: its first error; another exit NO VERDICT) and runs neither the warm-up nor the
    index; a failed warm-up or index is said in the result and the job goes on (the call's own warm-up asks again)."""
    if step in ("build", "rows") and rc == TREE_IN_USE:   # (SERVER-UPG-2: TEST-COST-1-B1's three false REDs)
        return None, "NO VERDICT: the tree is in use - a check runs in it, so its build was refused (never a RED): submit again"
    if step in ("fork", "configure", "build", "rows") and rc:
        return None, ("RED" if rc == 1 else f"NO VERDICT: the {dict(fork='fork build', rows='rows targets build').get(step, step)} "
                                            f"exit {rc}")
    steps = build_steps(card_follows, rows, fork, new)
    i = steps.index(step) + 1
    return (steps[i] if i < len(steps) else None), None


def in_test_dir(cmd, build_dir):
    """A CARD JOB's ctest RUNS IN THE TREE's BUILD DIR (SERVER-UPG-1, the false PASS of card job 20261207T232824.662952Z-3282842:
    rig.sh ran `ctest -R ...` with the TREE as its cwd - "No tests were found!!!", exit 0, read PASS): `--test-dir <build_dir>`
    after `ctest` unless the command names its own; any other command as given."""
    if not cmd or os.path.basename(cmd[0]) != "ctest" or any(a == "--test-dir" or a.startswith("--test-dir=") for a in cmd):
        return list(cmd)
    return [cmd[0], "--test-dir", build_dir, *cmd[1:]]


def test_dir_of(cmd, tree):
    """the directory a ctest command runs its rows in: its `--test-dir` (relative: the tree's, the job's cwd), else the tree"""
    for i, a in enumerate(cmd):
        d = cmd[i + 1] if a == "--test-dir" and i + 1 < len(cmd) else a.split("=", 1)[1] if a.startswith("--test-dir=") else None
        if d:
            return d if os.path.isabs(d) else os.path.join(tree, d)
    return tree


def rows_listing(job, lead, spec, build_dir=None):
    """THE LISTING OF THE ROWS a job's CARD PHASE will run, asked on the build worker (None: the job runs no rows): a check, a
    --subsystem or an --inventory test, the full job - `spec.sh test <SPEC> [--inventory] --list --names` (it never builds; its RESULT is the
    file it names); a ctest card job - its own ctest IN `build_dir` (in_test_dir) with `-N --show-only=json-v1` (ctest's listing
    of exactly its selection)."""
    if job["kind"] == "full" or (job["kind"] == "test" and "card" in phases(job)):
        inv = job["kind"] == "full" or "--inventory" in (job.get("args") or [])
        return test_cmd(lead, spec, (["--inventory"] if inv else []) + ["--list", "--names"])
    if is_ctest(job):
        return in_test_dir(card_split(job.get("args")).cmd, build_dir) + ["-N", "--show-only=json-v1"]
    return None


def never_listing(job, lead, spec):
    """THE FULL JOB's SECOND LISTING (FINAL-READ-8cb56e9d9 (4)(ii)): the never-selected slice's rows (`--inventory --measure
    --list --names`: the `measure` rows and the `long` sanitizer twins, whose on-demand `*_asan` targets no default build makes)
    - their targets built on the BUILD worker beside the other slices', never in the card phase; None for any other job"""
    return test_cmd(lead, spec, ["--inventory", "--measure", "--list", "--names"]) if job["kind"] == "full" else None


def rows_verdict(job, rows):
    """None, or the NO VERDICT of a ctest card job whose selection LISTS ZERO ROWS (rows_listed: []) - nothing to run is no proof
    (CODING_RULES section 6: a zero pass carries an arm that must read above zero); a test's listing of zero rows TO RUN is its
    served rows' answer, judged by its call record (test_verdict)."""
    if is_ctest(job) and rows == []:
        return "NO VERDICT: the ctest's selection lists ZERO rows - nothing run (a zero pass is no proof)"
    return None


def rows_listed(job, out, read):
    """[rows] from the listing's stdout `out` (rows_listing): a test's `--names: every row by name -> <file>` (read(<file>): its
    text; the rows TO RUN - a served row runs nothing), a ctest's json-v1 (every test it selects); None when it names none."""
    if job["kind"] in ("test", "full"):
        f = next((ln.split(" -> ", 1)[1].strip() for ln in out.splitlines() if "--names: every row by name -> " in ln), None)
        if not f:
            return None
        return [r for v in inventory_of(read(f)).values() for r in v["run"]]
    try:
        doc = json.loads(out)
    except ValueError:
        return None
    return [t["name"] for t in doc.get("tests") or [] if t.get("name")]


def warm_cmd(tree, build_dir, store, job=None):
    """THE WARM-UP of a built tree (queue.py rekey_warm's command: run DIRECTLY - it takes the card per boot itself; the box's
    store named, the display set aside); a no-op of ~60 ms when the store holds the tree's key. A test, six or full job: the four
    shared boots, NO cold-on (TEST-COST-1 E1, PRIME ONLY WHAT RUNS: landing 125's warm-up primed 37 cold rows, 294 s, for 0 cold
    rows following; the job's own call - spec.py's warmed, narrowed by --cold-of to the cold rows ITS rows reach - primes those
    and nothing else, and a row left cold stays cold for the call that selects it). A CARD job
    (SERVER-UPG-7 (b), the lead 2026-12-08: job 20261208T123216.523701Z-3945749, ONE row, booted all 36 cold rows' caches on the
    build worker, "uncapped ... 1093 s"): only the boots ITS rows need - the tree's scripts/row_boots.py --warm-only, the one law
    rig.sh run asks (cold-on narrowed by --cold-of to the cold rows the command reaches; a command that is no ctest: none)."""
    env = ["env", "-u", "DISPLAY", f"JAH_SHADER_CACHE_ROOT={store}", "nice", "-n", "10"]
    if job and job.get("kind") == "card":
        return env + ["python3", "-I", os.path.join(tree, "scripts", "row_boots.py"), "--warm-only", "--",
                      *in_test_dir(card_split(job.get("args")).cmd, build_dir)]
    return env + [os.path.join(tree, "scripts", "warm-app-cache.sh"), build_dir, "--only", "app-off,app-on,engine-off,engine-on"]


def fork_cmd(scoped, tree):
    """THE FORK's BUILD of a tree (its install at its pin): irisgl's build-ogre.sh in its own memory scope at nice 19 / ionice 3 -
    run in <tree>/irisgl, its log <tree>/build-ogre.log (spec.build_fork inside a job that holds the build worker; the build job's
    FORK step otherwise)"""
    return [scoped, "40G", "--", "nice", "-n", "19", "ionice", "-c", "3", os.path.join(tree, "irisgl", "scripts", "build-ogre.sh")]


def configure_cmd(maker, tree):
    """A NEW TREE's CONFIGURE: the tree maker's own door (the lead's new-lane-worktree.sh, the one home of the lane's cmake flags):
    it configures <tree>/build-linux and nothing else, its log <tree>/.configure.log"""
    return ["nice", "-n", "19", "ionice", "-c", "3", *maker, "--configure", tree]


def index_cmd(lead, tree):
    return ["nice", "-n", "19", "ionice", "-c", "3", os.path.join(lead, "scripts", "lead", "where.sh"), tree, "index"]


# ---- A SCRIPT's OWN BUILD (RULINGS 20): `job.sh build-run <tree> [--build <dir>] -- <cmd...>` - NO job (a build job's own
# util.build may run build-ogre.sh, which calls it: a job there would wait for itself); the width appended, one ninja a build dir --
def build_run_args(argv):
    """(tree, build dir or None, cmd) of `build-run <tree> [--build <dir>] -- <cmd...>`; ValueError naming the fault."""
    if "--" not in argv:
        raise ValueError("build-run needs `-- <the build's command>`")
    i = argv.index("--")
    head, cmd = argv[:i], argv[i + 1:]
    build = None
    if head[1:2] == ["--build"]:
        if len(head) < 3:
            raise ValueError("--build needs the build dir")
        build, head = head[2], head[:1] + head[3:]
    if len(head) != 1 or head[0].startswith("-"):
        raise ValueError(f"build-run takes ONE tree, then [--build <dir>] (got {' '.join(head) or 'none'})")
    if not cmd:
        raise ValueError("build-run needs the build's command after `--`")
    return head[0], build, cmd


def width_cmd(cmd, width):
    """The build's command with its width appended (buildslot.args: `-j<N> -- -l<CAP>` after `cmake --build`); a command that runs
    ninja ITSELF takes `-l` as its own flag (`-j<N> -l<CAP>`)."""
    base = [os.path.basename(w) for w in cmd]
    if "ninja" in base and "cmake" not in base:
        width = [x for x in width if x != "--"]
    return list(cmd) + list(width)


# ---- THE CARD JOB (S3; parked in S1: spikes/build-server-1/parked-card-kind/) ------------------------------------------------------
def card_cmd(tree, job, build_dir, label=None):
    """The card job's command: `<cmd>` on the tree's own rig, through the tree's lock (scripts/rig.sh run -> gpu-exclusive.sh,
    first come first served: no class is passed - a short job's turn is the SERVER's, pick); a ctest IN `build_dir` (in_test_dir)."""
    return [os.path.join(tree, "scripts", "rig.sh"), "run", label or f"job-{job['id']}", "--",
            *in_test_dir(card_split(job.get("args")).cmd, build_dir)]


def junit_of(cmd, default, tree):
    """A card job's ctest RESULT file: the path its own `--output-junit` names (relative: ctest writes it in its test dir -
    test_dir_of; measured, ctest 4.2.3), else `default` (the service adds it: Studio's rig_rows.py writes one junit PER CHUNK and
    merges them there); None for a command that is not a ctest (its exit is its only result)."""
    user = cmd[cmd.index("--") + 1:] if "--" in cmd else cmd
    if not user or os.path.basename(user[0]) != "ctest":
        return None
    if "--output-junit" in user[:-1]:
        given = user[user.index("--output-junit") + 1]
        return given if os.path.isabs(given) else os.path.join(test_dir_of(user, tree), given)
    return default


def card_verdict(rc, cases, ctest):
    """(head, body) of a card job: a ctest's verdict from its junit RESULT `cases` [(row, status, message)] - no result, or a
    result of ZERO rows (ctest's "No tests were found", exit 0: card job 20261207T232824.662952Z-3282842's false PASS), is NO
    VERDICT, never PASS (CODING_RULES section 6: a zero pass is no proof); a FAILED row RED; a row that only TIMED OUT or was
    not run is NO VERDICT, never RED (CODING_RULES section 5); exit 0 with rows PASS. 2 / 64 / 75 NO VERDICT (rig.sh or the
    lock did not run or hold it). Any other command: exit 0 PASS, any other exit RED."""
    if rc in (2, 64, 75):
        return f"NO VERDICT: the card command was not run or not held (exit {rc}: rig.sh / gpu-exclusive.sh)", []
    if not ctest:
        return ("PASS", []) if rc == 0 else ("RED", [f"the command exit {rc}"])
    if cases is None:
        return f"NO VERDICT: ctest exit {rc} and no junit result", []
    if not cases:
        return f"NO VERDICT: ctest exit {rc} and its junit result holds ZERO rows - nothing ran (a zero pass is no proof)", []
    # A SKIPPED ROW RAN NOTHING (the FINAL read of a601cd083: a row exiting its SKIP_RETURN_CODE - a VR row with no XR runtime -
    # is `notrun` in the junit and ctest exits 0): every selected row skipped or not run is NO VERDICT; some ran: each skipped
    # row named, never a green (spec.py print_skipped's law)
    skipped = [c for c in cases if c[1] in ("notrun", "disabled")]
    said = [f"{c[0]}: SKIPPED / not run - not a red, not a green (what it guards is NOT proved here)" for c in skipped]
    if len(skipped) == len(cases):
        return f"NO VERDICT: ctest exit {rc} and every selected row ({len(cases)}) was skipped or not run - none ran", said
    if rc == 0:
        return "PASS", said
    failed = [c for c in cases if c[1] == "fail" and c[2] != "Timeout"]
    timed = [c for c in cases if c[1] == "fail" and c[2] == "Timeout"]
    notrun = [c for c in cases if c[1] in ("notrun", "disabled")]
    quiet = [f"{c[0]}: no verdict - TIMEOUT" for c in timed] + [f"{c[0]}: no verdict - not run" for c in notrun]
    if failed:
        return "RED", [f"{c[0]}: FAILED{(' - ' + c[2]) if c[2] else ''}" for c in failed] + quiet
    if quiet:
        return "NO VERDICT: " + ("a TIMEOUT is no verdict (CODING_RULES section 5)" if timed else "a row was not run"), quiet
    return f"NO VERDICT: ctest exit {rc} and no failed row in its result", []


# ---- THE FULL JOB (S3: the full check at a stage's close, the lead's - RULINGS 18; it replaces queue.sh window) --------------------
def inventory_of(text):
    """{subsystem: {"run": [rows], "served": [rows]}} in the inventory's order, from `spec.sh test <SPEC> --inventory --list
    --names`'s file (its RESULT: `## <sub>: <n> row(s)`, then `<row>  served|to run` lines; the whole-build section is not a
    subsystem)."""
    inv, cur = {}, None
    for ln in text.splitlines():
        if ln.startswith("## "):
            head = ln[3:]
            cur = None if head.startswith("the code rows that need the WHOLE build") else head.split(":", 1)[0].strip()
            if cur:
                inv.setdefault(cur, {"run": [], "served": []})
            continue
        w = ln.split()
        if cur and w:
            inv[cur]["served" if ln.rstrip().endswith("  served") else "run"].append(w[0])
    return inv


NEVER_SLICE = "never selected (measure, long)"   # (the full job's slice of the rows no landing selects)


def full_plan(inv):
    """THE FULL JOB's SLICES (each one `spec.sh test <SPEC> <args>` holding the card worker; between two of them every waiting
    card job goes first): one per subsystem with a row to run, in the inventory's order (a subsystem whose rows are all served
    by a record at an equal input is no slice: its rows answered), then THE NEVER-SELECTED ROWS - always (`--inventory
    --measure`: the inventory's rows whose labels meet the tree's gate-scope NEVER_SELECTED - the `measure` rows and, from
    TEST-COST-1 stage C, the `long` sanitizer twins: the stage's close is the one place they run; the lead's spec.py
    --measure), then the six. [(name, args)]."""
    out = [(f"rows {s}", ["--inventory", "--no-solo", "--subsystem", s]) for s, v in inv.items() if v["run"]]
    return out + [(NEVER_SLICE, ["--inventory", "--measure", "--no-solo"]), ("six", ["--six"])]


def full_verdict(results):
    """(head, body) of the full job from its slices' [(name, head, reds)]: RED when a slice is red (each red row named - a
    declared red too: the stage's close runs them all), else NO VERDICT when a slice has none (named), else PASS."""
    reds = [f"{r}: red (slice {n})" for n, h, rr in results if h == "RED" for r in rr]
    nv = [f"slice {n}: {h}" for n, h, _ in results if h.startswith("NO VERDICT")]
    if any(h == "RED" for _, h, _ in results):
        return "RED", reds + nv
    if nv:
        return f"NO VERDICT: {len(nv)} slice(s) of {len(results)} had no verdict", nv
    return "PASS", [f"{len(results)} slice(s) green"]


def install_cmds(unit):
    """`job.sh install`'s systemctl calls: the unit RESTARTED, never only enabled (S3's AND: `enable --now` left a RUNNING service
    on its old code until a hand restart; a stopped one, restart starts)."""
    return [["systemctl", "--user", "daemon-reload"], ["systemctl", "--user", "enable", unit],
            ["systemctl", "--user", "restart", unit]]


def record_of(lines, pid, since):
    """The call record of THIS call, by its pid AND its start (as the marks match a process): `spec.sh test` exec's its python, so
    the record's id is `<the call's start stamp>-<its pid>`; the stamp must be at or after `since` (the job's spawn, the same
    `now()` form without ':') - a recycled pid never matches an older call's record. The last such line, or None."""
    import json
    rec = None
    for ln in lines:
        try:
            r = json.loads(ln)
        except ValueError:
            continue
        stamp, _, p = str((r.get("id") if isinstance(r, dict) else "") or "").rpartition("-")
        if p == str(pid) and stamp >= since:
            rec = r
    return rec


def zero_rows(rec):
    """A CALL THAT ANSWERED ZERO ROWS (SERVER-UPG-1, the coordinator's rulings after card job 20261207T232824.662952Z-3282842's
    false PASS): its record names none ran and none served. None: not so (a `--list` call runs no row by design; a `--repeat`
    call's `repeat` result names its rows; a record that counts neither counted nothing). "unreached": the diff REACHED NO ROW -
    the call's reach (`selected`, spec.py's record) is empty: a PASS that says so. "unrun": rows were SELECTED (or the record
    names no reach) and none answered - a SKIPPED row (the record's `skipped`) answered nothing - NO VERDICT, never PASS (CODING_RULES section 6: a zero pass is no proof)."""
    if "list" in str(rec.get("mode") or "").split() or rec.get("repeat") or "ran" not in rec or "served" not in rec:
        return None
    if rec["ran"] or rec["served"]:   # (`ran` counts no SKIPPED row - spec.py's record, the read of a601cd083)
        return None
    return "unreached" if rec.get("selected") == [] else "unrun"


def test_verdict(rc, rec, proof=False, declared=None):
    """(head, why lines) of a `test`/`six` job from `spec.sh test`'s exit code and the call's RECORD alone (walk step 2):
    exit 0 PASS; exit 1 with `reds` or `build_failed` (the record's failed build) RED; exit 1 with neither NO VERDICT (a no-verdict
    or not-run row, a bad batch); exit 2 / 3 / 75 / any other, `void` or no record: NO VERDICT with the record's own words.
    `proof` (a LAND job's --code --whole and check, judged as the land gate judges a feature end, gate.judge_record): a stopped
    call, or one with a row of no verdict or not run (but behind a red), is no proof either - NO VERDICT, never a red (S2's read).
    `declared` (a TEST or SIX job: {red: None | why} - each red of the record that lead main's COMMITTED SPECS/OPEN_REDS.md
    declares, judged by THE LAND GATE's OWN judgement (gate.judge_declared, jobd.declared_judged): None passes as declared, a why
    (outside its band, its law unpublished, its Band unparsed) is the member's own red; None = not judged so - a land step, a
    full slice): a red that passes as declared is NOT the job's red - named as declared; the job is RED only for an undeclared
    red, a declared red the judgement refuses, or a failed build (SERVER-UPG-1 (1): job 20261207T220346.296117Z-2778501 was RED
    on three declared atom rows alone); every red passed and a row with no verdict left: NO VERDICT, as an exit 1 with no red is.
    Never a log line: a build digest only supplies a RED's lines (jobd)."""
    if rec is None:
        return f"NO VERDICT: spec.sh test exit {rc} and no call record", []
    words = []
    for k in ("void", "stop", "slot", "stopped", "refused_members"):
        if rec.get(k):
            words.append(f"{k}: {rec[k]}")
    for row, why in sorted((rec.get("no_verdict") or {}).items()):
        words.append(f"{row}: no verdict - {why}")
    if rec.get("void"):
        return f"NO VERDICT: the check is VOID ({rec['void']})", words
    if proof:
        reds = set(rec.get("reds") or [])
        open_ = sorted(set(rec.get("no_verdict") or {}) | {r for r, b in (rec.get("not_run") or {}).items() if not set(b or []) & reds})
        if rec.get("stopped"):
            return f"NO VERDICT: the call was STOPPED ({rec['stopped']}) - not a proof", words
        if open_:
            return f"NO VERDICT: {len(open_)} row(s) with no verdict ({', '.join(open_[:8])}) - not a proof", words
    d = rec.get("deferred") or []   # (a by-reach --code's rows that need the whole build: NAMED, never dropped - RULINGS 17)
    d = [f"deferred: {len(d)} row(s) need the whole build (`--code --whole`): " + ", ".join(d)] if d else []
    d += [f"{r}: SKIPPED ({w}) - not a red, not a green (what it guards is NOT proved here)"
          for r, w in sorted((rec.get("skipped") or {}).items())]
    never = sorted(r for r, v in (rec.get("repeat") or {}).items() if not (v or {}).get("runs")) if rc == 0 else []
    if never:   # (lane C's find, 2026-12-08: a --repeat named row that never ran read "0 fails" - a run is a row that RAN)
        return (f"NO VERDICT: --repeat: {len(never)} named row(s) never ran ({', '.join(never[:8])}) - a zero pass is no proof",
                words + d)
    # (exit 3: `spec.sh test`'s NOTHING_ANSWERED - a call that selected rows and answered none, the empty check of TEST-COST-1-D's
    # land job 20261208T034248.378812Z-795743 that had exited 0: the same zero-rows words)
    z = zero_rows(rec) if rc in (0, 3) else None
    if z == "unrun":
        n = len(rec.get("selected") or [])
        return (f"NO VERDICT: the call answered ZERO rows of {n or 'its'} selected (none ran, none served) - a zero pass is no "
                "proof (CODING_RULES section 6)"), words + d
    if z == "unreached":
        return "PASS", ["no row reached by the diff (the whole build still decides a landing)"] + d
    if rc == 0:
        return "PASS", d
    if rc == 1 and rec.get("reds") and declared is not None and not rec.get("build_failed"):
        reds = list(rec["reds"])
        passed = [r for r in reds if r in declared and declared[r] is None]
        said = ([f"{r}: red, DECLARED in lead main's committed SPECS/OPEN_REDS.md - not this job's red" for r in passed]
                + [f"{r}: red, declared but its judgement refuses it: {declared[r]}" for r in reds if declared.get(r)]
                + [f"WARN own-by-touch: {r} - red, and the lane changed its own files (never added it): judged as any row; the "
                   "final read rules whether its law changed" for r in reds if r in set(rec.get("own_changed") or ())])
        if len(passed) < len(reds):
            return "RED", words + said + d
        open_ = sorted(set(rec.get("no_verdict") or {}) | {r for r, b in (rec.get("not_run") or {}).items() if not set(b or []) & set(reds)})
        if open_:
            return (f"NO VERDICT: exit 1, every red declared, and {len(open_)} row(s) with no verdict ({', '.join(open_[:8])})",
                    words + said + d)
        return "PASS", words + said + d
    if rc == 1 and (rec.get("reds") or rec.get("build_failed")):
        return "RED", words + d
    if rc == 1:
        return "NO VERDICT: exit 1 and the call record names no red row and no failed build", words
    return f"NO VERDICT: spec.sh test exit {rc}" + (f" ({words[0]})" if words else ""), words[1:]


def call_dirs(names, t0, t1):
    """The call's log folders and files under spec-logs: `[<kind>-...]<stamp>[...]` whose stamp lies within [t0, t1] (both
    `now()` without ':'), sorted - the window between the call's id and its record's `at`."""
    out = []
    for n in names:
        s = n
        while s[:1].isalpha() and "-" in s:
            s = s.split("-", 1)[1]
        if t0 <= s[:len(t0)] <= t1:
            out.append(n)
    return sorted(out)


def first_fail(log_lines, row):
    """The first FAIL line of `row` in a ctest log: the line after its status line (`Test #n: <row> ...`) that holds FAIL, else
    its status line; None when the log does not hold the row."""
    st = None
    for i, ln in enumerate(log_lines):
        if st is None:
            if f": {row} " in ln and "Test" in ln and "#" in ln:
                st = i
            continue
        if "Test #" in ln and ": " in ln and " sec" in ln:
            break
        if "FAIL" in ln:
            return ln.strip()
    return log_lines[st].strip() if st is not None else None


def result_text(head, body, log):
    """THE RESULT FILE: line 1 `head`, then at most 29 lines - the body cut so that the last line is always the job's log."""
    if not head.split(":")[0] in EXIT:
        raise ValueError(f"a result's first line is PASS, RED, NO VERDICT: <why> or REFUSED: <why> (got {head!r})")
    body = list(body)
    room = MAX_LINES - 2
    if len(body) > room:
        body = body[:room - 1] + [f"... and {len(body) - (room - 1)} more line(s): the job's log"]
    return "\n".join([head, *body, f"log: {log}"]) + "\n"


def exit_of(text):
    """job.sh's exit code from a result file's first line: 0 PASS, 1 RED, 2 REFUSED, 3 NO VERDICT."""
    return EXIT.get(text.split("\n", 1)[0].split(":")[0], 3)


def install_source(tree, unit, exists):
    """`job.sh install`'s SOURCE (stage 2b: the service runs from THE TRUNK's INTEGRATION TREE, whichever tree the call came from):
    (<tree>/buildserver, None), or (None, why) when no integration tree is named or it holds no server yet (`exists`: a fed
    os.path.isfile)."""
    if not tree:
        return None, ("no integration tree is named (the lead tools' <local>/INTEGRATION_TREE, or JAH_STUDIO_TREE) - the service "
                      "runs from the trunk's; nothing installed")
    server = os.path.join(tree, "buildserver")
    for rel in ("lib/jobd.py", f"systemd/{unit}.service"):
        if not exists(os.path.join(server, rel)):
            return None, f"the trunk's integration tree {tree} holds no buildserver/{rel} (the server lands first); nothing installed"
    return server, None


def unit_text(template, server, link, target):
    """THE UNIT's TEXT (`job.sh install`): @SERVER@ replaced by the server's buildserver/ in its ONE spelling (CODING_RULES § 4,
    util.canon's rule fed): a `server` under the link's real `target` (/mnt/work/Developer) is spelled under the `link`
    (~/Developer), whatever the caller's path was."""
    if target != link and (server == target or server.startswith(target + os.sep)):
        server = link + server[len(target):]
    return template.replace("@SERVER@", server)


def retry_job(old, jid, tips, by, at):
    """`job.sh retry <id>`: a NEW job of the done job's kind, tree and args at the tree's tips NOW (the lead fixed PAPERWORK in place,
    WORKING RULES (1)); `retry_of` names the old one."""
    args = (["--fixes", old["fixes"]] if old.get("fixes") is not None else []) + list(old.get("args") or [])
    return dict(new_job(jid, old["kind"], old["tree"], tips, args, by, at), retry_of=old["id"])


# ---- THE LAND JOB (S2: the single-lane landing as a job; its impure steps are the lead repo's `queue.sh land-step <step>`, lib/queue.py) ---------
# THE FIVE ARE NOT A LANDING CONDITION (WORKSPACE-CLEANUP R3, decision 6 (a)): no trunk-six step - the `six` job and the `full`
# job run the six; the check runs none (the lead's spec.master_check)
LAND_STEPS = ("dry-run", "rebase", "code-whole", "check", "land", "warm")
LAND_WORKER = {"rebase": "build", "code-whole": "build", "check": "card", "land": "build",
               "warm": "build"}   # (the worker
#   each step holds beside THE LANDING: the rebase builds the fork when its pin moved, build-ogre.sh; `spec.sh land` builds the
#   parent tree at the landed tip, land.py step 4 - S4: one build at a time, truly; the warm-up the build worker as in a build
#   phase (build_steps), its GRANT the one that waits for the trunk tree: jobs.pick, TRUNK_STEPS - it takes the card per boot)
# THE OBJECTION TABLE (the lead's ruling, 2026-12-07, on WORKING RULES (1): a lane comes back ONLY for a REAL red of its own code):
# each kind the land gate objects with (gate.refuse / gate.warn in land.py, gate.py, spec.py) and its class. CODE: the lane fixes
# its code; PAPERWORK: the lead reads it, fixes it in place (`job.sh retry <id>`) or rules it back. A kind not here is PAPERWORK.
# A kind of STEP_MADE is never a refusal at the dry-run, in any form.
KIND_CLASS = {
    "build": "CODE",          # the whole build failed
    "rows": "CODE",           # the tree's rows cannot be read (its build)
    "verdict": "PAPERWORK",   # the final read's file
    "record": "PAPERWORK",    # a record's WARN
    "done": "PAPERWORK",      # `spec.sh done`
    "trailers": "PAPERWORK",  # a trailer or an author
    "ceiling": "PAPERWORK",   # a CEILING-RISE line
    "checkout": "PAPERWORK",  # the parent's checkout
    "decision": "PAPERWORK",  # a DECISION line's class
    "parent": "PAPERWORK",    # the parent's record
    "pins": "PAPERWORK",      # an unreachable pin
    "queue": "PAPERWORK",     # the queue's door
    "red-once": "PAPERWORK",  # a kept red-once file
    "team": "PAPERWORK",      # the builders recorded
    "tree": "PAPERWORK",      # the lane's tree dirty or gone
    "box": "PAPERWORK",       # the active box
    "plan": "PAPERWORK",      # the plan's fault
    "price": "PAPERWORK",     # a row's price
    "look": "PAPERWORK",      # the trunk owes a look, the lane's read names moves (`refs.sh look build`; SERVER-UPG-3 (1))
}
# WHAT A LATER STEP OF THE SAME JOB MAKES (the first real use, 2026-12-07: job 20261207T215115.474212Z-2537538's dry-run refused a
# lane for the two records its own steps make): the kind -> the step that makes it and decides it (RED from its record, NO VERDICT
# otherwise: land_turn). The rebase makes the fast-forward; code-whole the --code --whole at the (rebased) tip - the feature end's
# and `done`'s MISSING whole-build record (`whole`; SERVER-UPG-1 (2): a whole build that FAILED at the tip is `build`, the lane's
# CODE, still refused here). No step makes a six (R3): a `six` objection is judged at the dry-run as it stands.
STEP_MADE = {"base": "rebase", "feature-end": "code-whole", "whole": "code-whole"}


def kind_class(kind):
    return KIND_CLASS.get(kind, "PAPERWORK")


def refusals(objections, on_trunk, parent, trunk, ran=()):
    """Step 1's REFUSED lines from a fed `spec.sh land --dry-run --json` RESULT: every REFUSE / NOT CHECKED but a kind a later
    step makes (STEP_MADE, its step not in `ran`: the steps already run - the land gate again at the rebased tip judges `base`),
    each its CLASS first, then the objection's own line (gate.line_of's form); and a parent that is not THE TRUNK (the job moves
    only the trunk). [] passes."""
    out = []
    for o in objections or []:
        c, k, t = (list(o) + ["", "", ""])[:3]
        if c == "WARN" or (k in STEP_MADE and STEP_MADE[k] not in ran):
            continue
        out.append(f"{kind_class(k)} " + (f"NOT CHECKED: {k} (needs {t})" if c == "NOT CHECKED" else f"{c} {k}: {t}"))
    if not on_trunk:
        out.append(f"PAPERWORK REFUSE parent: the parent {parent} is not the trunk ({trunk or 'none on this box'}): a land job "
                   "moves only the trunk")
    return out


# THE LAND JOB FAILS EARLY (SERVER-UPG-8 (1), the agents' audit: 356 min of land-job run in two days ended on what was knowable
# before the check). After each step that passed, the judgement a LATER step or `spec.sh land` makes is copied to the first point
# it can be known, with no worker held (Service.early gathers the facts): after the dry-run, `spec.sh rebase --dry-run` (a merge the
# replay cannot drop, the tree dirty, a live check: its refusal at the rebase step came after the build worker's wait; a CONFLICT
# stays the rebase step's own - the scratch replay, land.py:1163, the lead's ruling 2026-12-09); after a rebase that MOVED the lane,
# the land gate again at the rebased tip (`spec.sh land --dry-run --json`: a final read that does not carry by patch identity,
# done's product, `base` - what `spec.sh land` refused with exit 2 after a 90-min and a 104-min check, landings 98 and 99).
# And before each long step (TRUNK_GUARDED) THE TRUNK UNMOVED: its tip still under the lane's (land.py:568's fast-forward test).
EARLY = {"dry-run": "`spec.sh rebase --dry-run`", "rebase": "the land gate at the rebased tip"}
TRUNK_GUARDED = ("code-whole", "check")


def early_turn(step, rc, out):
    """THE JUDGEMENT COPIED FORWARD after `step` (a key of EARLY) passed land_turn, from its exit `rc` and facts `out`: (None, [],
    None) - the next step; or (head, body, None) - the job's end (nothing landed or sent back: the lane put back by `end`).
    dry-run: `spec.sh rebase --dry-run`'s exit (0 goes on, 2 REFUSED - the rebase would refuse, nothing moved). rebase: `moved`
    False (the lane already held the trunk) goes on; else the gate's RESULT (`result`, `objections`) judged as the dry-run's with
    `base` no longer excused (refusals, ran=("rebase",)). Any other exit: NO VERDICT (never a red)."""
    out = out or {}
    log = [f"its output: {out['log']}"] if out.get("log") else []
    if step not in EARLY:
        return None, [], None
    if step == "rebase" and not out.get("moved"):
        return None, [], None
    if (step == "dry-run" and rc not in (0, 2)) or (step == "rebase" and not out.get("result")):
        return f"NO VERDICT: {EARLY[step]} exit {rc}" + (" and no result" if step == "rebase" else ""), log, None
    if step == "dry-run":
        return ("REFUSED: `spec.sh rebase --dry-run` exit 2 - the rebase would refuse (its words below), nothing moved", log, None) \
            if rc == 2 else (None, [], None)
    # (the rebase: the gate's exit 2 is its refusal - the objections decide, as at the dry-run)
    lines = refusals(out.get("objections"), True, None, None, ran=("rebase",))
    return ("REFUSED: " + lines[0] + " - at the rebased tip, before any build", lines[1:] + log, None) if lines else (None, [], None)


def trunk_guard(step, held, ptip, tip):
    """THE TRUNK UNMOVED before a long step (TRUNK_GUARDED; SERVER-UPG-8 (1)): `held` - the trunk's tip `ptip` is an ancestor of the
    lane's `tip` (git merge-base --is-ancestor; None: unknown, the land step's own test decides as before). None: go on; else the
    job's NO VERDICT line - `spec.sh land` would refuse NOT A FAST-FORWARD after the build and the check."""
    if step not in TRUNK_GUARDED or held is not False:
        return None
    return (f"NO VERDICT: the trunk moved under the landing - its tip {(ptip or '-')[:12]} is not under the lane's {(tip or '-')[:12]} "
            f"before {step}: `spec.sh land` would refuse NOT A FAST-FORWARD; nothing more built or run - `job.sh retry` (rebased "
            "onto the trunk as it stands)")


CLAIM_REFUSED = "REFUSED: the lane claimed a fix it did not make"   # (a claim the landing did not close: queue.claims, jobd)


def land_turn(step, rc, out):
    """THE LAND JOB's ONE DECISION after `step` (one of LAND_STEPS) ended with exit `rc` and its facts `out` (the step's --json):
    (None, [], None) - the next step; or (head, body, state) - the job's end, `state` the landing record's (landed | back |
    stopped; None: no record, nothing was landed or sent back). A red at --code --whole or at the check is RED (the lane's own:
    a declared or parent-served red passed, queue.judge; a claimed red not closed at the check REFUSED and back: queue.claims,
    the price step's CLAIM_REFUSED); the dry-run's objections, a conflict, a refused rebase or land REFUSED;
    a starved or stopped call, the tool's stop, a look owed NO VERDICT (never read as red)."""
    out = out or {}
    log = [f"its output: {out['log']}"] if out.get("log") else []
    if step == "dry-run":
        if not out.get("result"):
            return f"NO VERDICT: `spec.sh land --dry-run` exit {rc} and no result", log, None
        lines = refusals(out.get("objections"), out.get("on_trunk"), out.get("parent"), out.get("trunk"))
        return ("REFUSED: " + lines[0], lines[1:] + log, None) if lines else (None, [], None)
    if step == "rebase" and rc:
        return ("REFUSED: CONFLICT: `spec.sh rebase` stopped on a conflict, nothing moved" if rc == 1 else
                f"REFUSED: `spec.sh rebase` exit {rc}"), log, "back"
    if step in ("code-whole", "check"):
        what = "`spec.sh test --code --whole`" if step == "code-whole" else "the check"
        if rc == 75:
            return f"NO VERDICT: {what} STARVED (exit 75) - `job.sh retry` (its records serve)", log, None
        if rc == 76:
            return f"NO VERDICT: {what} was stopped at a row boundary (spec.sh stop)", log, None
        if out.get("stop"):
            return "NO VERDICT: THE TOOL's STOP, not the lane's (the lead's)", list(out["stop"]) + log, None
        if (out.get("red") or "").startswith("REFUSED"):   # (a claimed red not closed: the lane's, back - REDS-SYSTEM-1 C2)
            return out["red"], log, "back" if out["red"].startswith(CLAIM_REFUSED) else None
        # THE RECORD DECIDES (S2's read: a VOID, incomplete, refused or unrecorded call is NO VERDICT, never the lane's RED): RED only
        # for the record's `build_failed` or its reds the gate did not pass (`red`: queue.judge's why; a declared red passes)
        head, words = test_verdict(rc, out.get("rec"), proof=True)
        if head.startswith("NO VERDICT"):
            return f"NO VERDICT: {what}: " + head.split(": ", 1)[1], words + log, None
        if head == "RED" and (out.get("red") or (out.get("rec") or {}).get("build_failed")):
            return "RED", [out.get("red") or f"{what}: the build failed (the call record's build_failed)"] + log, "back"
        if out.get("look"):
            return f"NO VERDICT: {out['look']} - then `job.sh retry`", log, None
    if step == "land" and rc:
        if rc == 3:
            return "NO VERDICT: `spec.sh land` had no build place (exit 3), nothing moved", log, None
        if rc == 2:
            return "REFUSED: `spec.sh land` exit 2, nothing moved", log, "back"
        return f"NO VERDICT: STOPPED: `spec.sh land` exit {rc} - the branches may have moved (land's own text)", log, "stopped"
    if step == "warm":   # (a warm-up that did not end 0 is SAID - the landing stands: SERVER-UPG-6 (1), 12 of 14 exited 127 unsaid)
        w = ((out.get("landing") or {}).get("record") or {}).get("warm") or {}
        said = [f"warm-up: exit {w.get('exit')} - the box's store may not hold the trunk's key (its log: {w.get('log')})"] \
            if w and w.get("exit") != 0 else []
        return "PASS", [f"LANDED on {out.get('parent')} at {(out.get('tip') or '-')[:12]}"] + said, "landed"
    return None, [], None


def land_door(running, alive, spec, step, tree=None, seq=None, tip=None):
    """THE LAND JOB's DOORS (S4: the door file, record.json and cycle.json are the job's own spool record): None when a RUNNING
    land job's `landing` (`running`: the spool's running/ records) names `spec` at its step `step` ("check" | "land") - its tree,
    its seq and the member's tip when given - and the service is alive (`alive`: jobd.pid at its start time); else why not.
    spec.py's `--by-queue <seq>` check and land.py's landing open only through it (never the lane's own call)."""
    if not alive:
        return "the build server is not running (no live jobd.pid): no land job is in flight"
    js = [j for j in running if j.get("kind") == "land" and (j.get("landing") or {}).get("spec") == spec]
    if not js:
        return f"no land job of {spec} is running (the spool's running/ names none)"
    j, d = js[0], js[0]["landing"]
    if d.get("step") != step:
        return f"the land job {j['id']} of {spec} is at its step {d.get('step') or '-'}, not {step}"
    if seq is not None and str(d.get("seq")) != str(seq):
        return f"the land job {j['id']} of {spec} is landing {d.get('seq')}, not {seq}"
    if tree is not None and os.path.realpath(d.get("tree") or "/") != os.path.realpath(tree):
        return f"the land job {j['id']} of {spec} lands the tree {d.get('tree')}, not {tree}"
    if tip is not None and d.get("tip") != tip:
        return f"the land job {j['id']} of {spec} names the tip {(d.get('tip') or '-')[:9]}, not {tip[:9]}"
    return None


def land_state(j, name, out, tree_tip=None):
    """THE LAND JOB's STATE between its steps, in its own record (S4): `landing` = the step's returned door and working record
    (`out["landing"]`, a step's RESULT) with the seq, the spec, the tree, and the step now in flight (`name`; the land step's
    member tip `tree_tip`)."""
    d = dict(j.get("landing") or {})
    d.update((out or {}).get("landing") or {})
    d["step"] = name
    if tree_tip is not None:
        d["tip"] = tree_tip
    else:
        d.pop("tip", None)
    return d


def reconcile(intent, trunk_now):
    """A LAND JOB CUT BETWEEN `spec.sh land` AND ITS END (a crash; S2's read): its INTENT, written before `spec.sh land` ({seq,
    ptree, trunk_before, lane_tip}), against the trunk's tip now - (what, head): `landed` the trunk moved to the lane's tip (the
    landing happened: its warm-up and its record are owed); `unmoved` the trunk still at its tip before (nothing moved: the lane
    goes back, NO VERDICT); `other` the trunk at neither, or unreadable (the lead's: nothing done, NO VERDICT said)."""
    if trunk_now and trunk_now == intent.get("lane_tip"):
        return "landed", "PASS"
    if trunk_now and trunk_now == intent.get("trunk_before"):
        return "unmoved", ("NO VERDICT: the service restarted before `spec.sh land` moved the trunk - the lane put back, "
                           "`job.sh retry`")
    return "other", (f"NO VERDICT: the service restarted during `spec.sh land` and the trunk is at {(trunk_now or 'an unreadable tip')[:12]}, "
                     f"neither its tip before {(intent.get('trunk_before') or '-')[:12]} nor the lane's {(intent.get('lane_tip') or '-')[:12]} "
                     "- the lead's (nothing done)")


def fixes_of(args):
    """The landing seq a land job's `--fixes <seq>` names (it passes THE HOLD of that landing), else None; ValueError: bad args."""
    args = list(args or [])
    if not args:
        return None
    if len(args) == 2 and args[0] == "--fixes" and args[1].isdigit():
        return int(args[1])
    raise ValueError(f"a land job's args are [--fixes <seq>] (got {' '.join(args)!r})")


# ---- THE REPORT (`job.sh report`: the owner's monitor, 2026-12-07) - from the spool's done/ records only ----------------------------
def verdict_of(head):
    return head.split(":", 1)[0] if head.split(":", 1)[0] in EXIT else "NO VERDICT"


def cause_of(head):
    """A NO VERDICT's cause, counted: its reason cut at its first detail (` (`, ` - `, `: `)."""
    why = head.split(":", 1)[1].strip() if ":" in head else head
    for sep in (" (", " - ", ": "):
        why = why.split(sep, 1)[0]
    return why[:80] or "-"


def report(done, since=None):
    """THE SPOOL's REPORT: `done` the done jobs, each with `head` (its result's line 1) and its stamps `at` (submitted), `started`,
    `ended` (ISO); `since` an ISO day or time (the submit's). {jobs, kinds {kind: {verdict: n}}, verdicts, no_verdict {cause: n},
    wait_s / run_s {n, median, max} (submit to start, start to end), land {landed, back_red (a lane's own row), back_other
    {cause: n}, no_verdict}}."""
    import statistics

    def t(s):
        return datetime.datetime.fromisoformat(s)

    def after(at):
        if not since:
            return True
        s, a = t(since), t(at)
        return (a.replace(tzinfo=None) if s.tzinfo is None else a) >= s

    rows = [j for j in done if j.get("at") and after(j["at"])]
    r = {"since": since, "jobs": len(rows), "kinds": {}, "verdicts": {}, "no_verdict": {}, "wait_s": None, "run_s": None,
         "land": {"landed": 0, "back_red": 0, "back_other": {}, "no_verdict": 0}}
    waits, runs = [], []
    for j in rows:
        head = j.get("head") or "NO VERDICT: no result"
        v = verdict_of(head)
        k = r["kinds"].setdefault(j["kind"], {})
        k[v] = k.get(v, 0) + 1
        r["verdicts"][v] = r["verdicts"].get(v, 0) + 1
        if v == "NO VERDICT":
            c = cause_of(head)
            r["no_verdict"][c] = r["no_verdict"].get(c, 0) + 1
        if j.get("started"):
            waits.append((t(j["started"]) - t(j["at"])).total_seconds())
            if j.get("ended"):
                runs.append((t(j["ended"]) - t(j["started"])).total_seconds())
        if j["kind"] == "land":
            L = r["land"]
            if v == "PASS":
                L["landed"] += 1
            elif v == "RED":
                L["back_red"] += 1
            elif v == "REFUSED":
                c = head.split(":", 1)[1].split()[0].rstrip(":") if head.split(":", 1)[1].split() else "-"
                L["back_other"][c] = L["back_other"].get(c, 0) + 1
            else:
                L["no_verdict"] += 1
    for key, xs in (("wait_s", waits), ("run_s", runs)):
        if xs:
            r[key] = {"n": len(xs), "median": round(statistics.median(xs), 1), "max": round(max(xs), 1)}
    return r


def report_lines(r):
    """The report in a few plain lines."""
    def counts(d):
        return ", ".join(f"{k} {n}" for k, n in sorted(d.items())) or "none"

    def spread(s):
        return f"median {s['median']} s, max {s['max']} s ({s['n']} jobs)" if s else "no stamps"
    L = r["land"]
    back = L["back_red"] + sum(L["back_other"].values())
    out = [f"jobs{' since ' + r['since'] if r['since'] else ''}: {r['jobs']} - {counts(r['verdicts'])}"]
    out += [f"  {k}: {sum(v.values())} - {counts(v)}" for k, v in sorted(r["kinds"].items())]
    out += [f"wait (submit to start): {spread(r['wait_s'])}; run: {spread(r['run_s'])}",
            f"NO VERDICT by cause: {counts(r['no_verdict'])}",
            f"land: {L['landed']} landed, {back} back ({L['back_red']} a lane's own row RED; {sum(L['back_other'].values())} "
            f"not: {counts(L['back_other'])}), {L['no_verdict']} no verdict"]
    return out
