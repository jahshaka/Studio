"""jobd.py - THE BUILD SERVER (BUILD-SERVER-1, the lead repo's SPECS/archive/2026-12/BUILD_SERVER_1_SPEC.md; its home since stage 2b: the Studio
repo's buildserver/, run from the trunk's integration tree - buildserver/README.md is the page an agent reads): the spool, the
client verbs job.sh calls and the service `jah-build` runs. Its decisions are lib/jobs.py's (pure); this file reads, writes,
spawns and waits.
WHAT IT STILL CALLS IN THE LEAD REPO (until stage 4 removes the span), reached through ONE variable - JAH_LEAD_ROOT, else the
user's own ~/Developer (the passwd home's, never $HOME: a rig call's HOME is its data root): `spec.sh test|stop`, `queue.sh
land-step|full-step`, lib/queue.py (`report --landings`, `revert`), `where.sh <tree> index`, and the libraries local (the box-local
root: the spool, the specs' records, the owner's pid file, the call records), util (the build, the canonical spelling, the
integration tree), buildslot (the width), builddigest (a failed build's line), gate and reds (lead main's committed declared reds and
the land gate's judgement of one: a test or six job is never RED for one it passes - declared_judged) - imported from <JAH_LEAD_ROOT>/scripts/lead/lib, never copied.

THE SPOOL <local>/jobs/: pending/ running/ done/ <id>.json, done/<id>.result, logs/<id>.log, tmp/ (a file is written there and
RENAMED in: never half a file), jobd.pid (`<pid> <start>` of the live service), status.json (why each job waits, and the land jobs' waits for the owner's instance). The
service holds no state outside it: a crash leaves a job in running/, the next start puts it back in pending/ (after the process
it had spawned, recorded with its start time, has ended - an event, its pidfd).

  jobd.py submit <tree> build|test|six [--fixes <red>] [args...] | land [--fixes <seq>] | card [--fixes <red>] [--short <s>]
                           [--targets a,b] -- <cmd...> | full     writes pending/<id>.json, wakes the service, prints the id (exit 3: the
                           service is not running - nothing written); `--fixes`: A RED's FIXER, first in its worker's queue
  jobd.py wait <id>        until done/<id>.result exists (inotify; a restart of the service never ends it), prints it
  jobd.py result <id>      prints the result file           jobd.py status    the spool and the service
  jobd.py retry <id>       a done job again: a NEW job of its kind, tree and args at the tree's tips now (prints the new id)
  jobd.py report [--since <ISO day or time>] [--json]   the done jobs by kind and verdict, the waits and runs, the NO VERDICTs
  jobd.py report --landings [--since <YYYY-MM-DD>]      THE LANDINGS' RECORDS (the lead repo's lib/queue.py report; BUILD-SERVER-1 S5: was
                           `queue.sh report`)
  jobd.py revert <seq> <member>   THE UNDO of a landing, the lead's (the lead repo's lib/queue.py revert; S5: was `queue.sh revert`)
                           by cause, the land jobs landed vs back - from the spool's done/ records only
  jobd.py cancel <id>      a PENDING job, or a running one BETWEEN ITS PHASES (jobs.between_phases: asked of the service through
                           running/<id>.cancel, its answer waited for); exit 2 for a phase that runs: never cut
  jobd.py install          the user unit (buildserver/systemd/jah-build.service) FROM THE TRUNK's INTEGRATION TREE (util.integration_tree:
                           its buildserver/, whichever tree the call came from) enabled and RESTARTED (a running service ends
                           its running jobs at their row boundaries first)
  jobd.py serve            the service (the unit's ExecStart)
  jobd.py build-run <tree> [--build <dir>] -- <cmd...>   A SCRIPT's OWN BUILD (RULINGS 20; no job, no service): waits while
                           another ninja builds that build dir, then runs <cmd> with the box's width appended (exit: the cmd's)
  jobd.py build-child <tree> <log> [--targets a,b]   a build phase's child: util.build of the tree (or those targets)
  jobd.py build-rows <tree> <log> <rows file>       a build phase's child: the rows' own targets (util.build_rows)
  jobd.py price-step <tree> <out.json>              a card job's PRICE STEP's child: the box's records folded into the
                           price table, the tree's budget law over its inventory (price_child; lib/prices.py)
Exit of wait / result: 0 PASS, 1 RED, 2 REFUSED, 3 NO VERDICT (jobs.EXIT); 64 usage.
UNATTENDED (RULINGS 19): we work logged in; the unit restarts on a failure (Restart=on-failure), nothing here waits on a
person and every state is the spool's - so `loginctl enable-linger` (the owner's switch, never thrown by a tool) is the ONE
change that keeps the service running after a logout.
THE WORKERS: one build worker, one card worker (jobs.pick), each held only for the PHASE that needs it (jobs.phases: SPLIT THE
HOLD). THE BUILD PHASE: util.build of the tree, then THE ROWS' OWN TARGETS when the card phase runs rows (the listing of what it
will run - `spec.sh test --list --names`, a ctest's `-N --show-only=json-v1` - and util.build_rows of those: an on-demand `*_asan`
twin is built HERE, never in the card phase; the land job's after its code-whole step), then - only when a card row follows -
`warm-app-cache.sh <build>` (every boot; a no-op when warm), then `where.sh <tree> index` (jobs.build_steps). `build` is that
phase (`--targets <t,...>`: those targets only - `spec.sh reprice`'s builds, util.server_build; `--fork`: THE FORK STEP alone,
build-ogre.sh - a hand's rebase, spec.rebase_fork_build); a tree with no build.ninja yet takes the fork step and the
configure (new-lane-worktree.sh --configure) first, whatever the job; `test` runs `spec.sh test <SPEC> <args>`
(the spec whose worktree is the tree) - a --code / --list test in the build worker, any other (the check, --subsystem, the
inventory) the build phase first, then the call on the card worker; `six` the same with `--six`. `card` runs `<cmd>` on the
tree's rig (`rig.sh up --env`, `rig.sh run job-<id> -- <cmd>`, its own `down` or `release`): a ctest's verdict from its junit
(jobs.card_verdict: a TIMEOUT is no verdict) - every card job builds the tree first in the BUILD phase (a ctest its rows' targets
too: rig.sh's own --build-first then finds its rows current; any other command never runs on a stale build: SERVER-UPG-3 (2));
a ctest on a tree whose history lacks Studio d4f053aac (the per-chunk junit) is NO VERDICT, nothing run; `--short <s>`: beside a running card user, or between two slices of a full job.
`full` (THE STAGE's CLOSE, the lead's: `job.sh submit <the queue tree> full`; RULINGS 18): `queue.sh full-step prep` (the queue tree at the trunk's tips), its build phase, the
inventory's names, then jobs.full_plan's SLICES on the card worker - each `spec.sh test <SPEC> <args>`, the card worker given to
every waiting card job between two - judged by jobs.full_verdict; `full-step end` writes the long record `sprint.sh push` reads.
`land` (S2, the LANE submits it): `queue.sh land-step <step>` in jobs.LAND_STEPS' order (the dry-run's objections REFUSED by
their class; rebase; --code --whole; the check; spec.sh land; the warm-up), each judged by jobs.land_turn, then
its `end` (the lane back at its tips at submit unless it landed; the landing record); THE LANDING held for the whole job, the
build worker for its --code --whole, the card worker for the check. A TERM (systemctl --user stop): no new job;
a running test asked `spec.sh stop` (its next row boundary, never mid-row) and re-queued (a landing not yet at `spec.sh land`: its
lane put back first); every running job waited for; then the service exits. It never kills anything."""
import ctypes
import datetime
import json
import os
import pwd
import select
import signal
import subprocess
import sys
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import jobs    # noqa: E402

LEAD = jobs.lead_root(os.environ, pwd.getpwuid(os.getuid()).pw_dir)
LEAD_LIB = os.path.join(LEAD, "scripts", "lead", "lib")
sys.path.append(LEAD_LIB)   # (after this lib: the server's own modules win over any of the same name)
import local   # noqa: E402

UNIT = "jah-build"
SUBS = ("pending", "running", "done", "logs", "tmp")
STOPPED = 76   # spec.sh test's boundary stop (spec.py STOPPED)


def spool():
    return os.environ.get("JAH_JOBS_ROOT") or local.path("jobs", lead=LEAD)


def ensure(S):
    for d in SUBS:
        os.makedirs(os.path.join(S, d), exist_ok=True)


def stamp(t):
    """the UTC stamp of a job id: `%Y%m%dT%H%M%S.%fZ` (sorts as the arrival order)"""
    return t.astimezone(datetime.timezone.utc).strftime("%Y%m%dT%H%M%S.%fZ")


def write_atomic(S, sub, name, text):
    """`text` into S/sub/name through S/tmp (one rename: a reader sees the whole file or none)."""
    tmp = os.path.join(S, "tmp", f"{name}.{os.getpid()}.{threading.get_ident()}")
    with open(tmp, "w") as f:
        f.write(text)
    os.rename(tmp, os.path.join(S, sub, name))


def read_job(S, sub, jid):
    try:
        with open(os.path.join(S, sub, jid + ".json")) as f:
            return json.load(f)
    except (OSError, ValueError):
        return None


def listed(S, sub):
    out = []
    for n in sorted(os.listdir(os.path.join(S, sub))):
        j = read_job(S, sub, n[:-5]) if n.endswith(".json") else None
        if j:
            out.append(j)
    return out


def where(S, jid):
    for sub in ("pending", "running", "done"):
        if os.path.exists(os.path.join(S, sub, jid + ".json")):
            return sub
    return None


def relocate(S, jid, src, event, job=None):
    """THE ONE STATE MOVE (jobs.move decides): the job file from src/ to its next state (rewritten when `job` is given)."""
    dst = jobs.move(src, event)
    if dst is None:
        os.remove(os.path.join(S, src, jid + ".json"))
        return None
    os.rename(os.path.join(S, src, jid + ".json"), os.path.join(S, dst, jid + ".json"))   # (the move first: a cancel's race loses whole)
    if job is not None:
        write_atomic(S, dst, jid + ".json", json.dumps(job, sort_keys=True))
    return dst


def finish(S, j, text):
    """THE END OF A JOB: its result written FIRST, then the job moved to done/ - a reader never sees done/<id>.json without its
    result (a crash between the two leaves the result beside a running/ job: the next start completes the move, Service.adopt)."""
    write_atomic(S, "done", j["id"] + ".result", text)
    relocate(S, j["id"], "running", "finish", j)


def start_of(pid):
    """/proc/<pid>/stat field 22 (the start time) as text, None when there is no such process"""
    try:
        s = open(f"/proc/{pid}/stat").read()
    except OSError:
        return None
    return s[s.rfind(")") + 2:].split()[19]


def alive(pid, start):
    return bool(pid) and start is not None and start_of(pid) == str(start)


def service(S):
    """(pid, start) of the live service from jobd.pid, else None"""
    try:
        w = open(os.path.join(S, "jobd.pid")).read().split()
    except OSError:
        return None
    return (int(w[0]), w[1]) if len(w) == 2 and w[0].isdigit() and alive(int(w[0]), w[1]) else None


def owner_running():
    """THE OWNER's INSTANCE: (why it lives, its pid, {the trees it runs from, canonical}), or None - lib/owner.py, the ONE reader."""
    import owner
    o = owner.owner_running(local.path("queue", "owner.pid", lead=LEAD))
    return o and (o[0], o[1], {canon(t) for t in o[2]})


def trunk_hold(S, pending):
    """THE TRUNK's HOLD {landing seq: why} (`queue.sh land-step held`: a RED the window homed at a landing, not yet fixed; PROCESS
    § 3 (8)), read only while a land job is pending; unreadable: every land job waits, the reason said (fail closed)."""
    if not any(j["kind"] == "land" for j in pending):
        return {}
    out = os.path.join(S, "tmp", f"held.{os.getpid()}.json")
    rc = subprocess.run([queue_sh(), "land-step", "held", "--json", out], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                        stderr=subprocess.DEVNULL).returncode
    try:
        with open(out) as f:
            h = {int(k): v for k, v in json.load(f).items() if k.isdigit()}
        os.remove(out)
    except (OSError, ValueError):
        h = None
    return h if rc == 0 and h is not None else {-1: f"the trunk's hold cannot be read (`queue.sh land-step held` exit {rc})"}


def git(repo, *a):
    p = subprocess.run(["git", "-C", repo, *a], capture_output=True, text=True)
    return p.stdout.strip() if p.returncode == 0 else None


def tips(tree):
    ti = os.path.join(tree, "irisgl")
    return {"studio": git(tree, "rev-parse", "HEAD"), "irisgl": git(ti, "rev-parse", "HEAD"),
            "fork": git(os.path.join(ti, "thirdparty", "ogre-next"), "rev-parse", "HEAD")}


def built_from(tree):
    """the text of the tree's BUILT_FROM stamp (cmake/BuiltFrom.cmake; its build dir: util.build_dir_of), None when there is none"""
    import util
    try:
        with open(os.path.join(util.build_dir_of(tree), "BUILT_FROM"), errors="replace") as f:
            return f.read()
    except OSError:
        return None


def canon(p):
    import util
    return util.canon(os.path.realpath(p))


def queue_sh():
    return os.path.join(LEAD, "scripts", "lead", "queue.sh")


def now_iso():
    return datetime.datetime.now().astimezone().isoformat(timespec="seconds")


# ---- the client verbs ---------------------------------------------------------------------------------------------------------

def submit(argv):
    if len(argv) < 2:
        return usage()
    S = spool()
    ensure(S)
    svc = service(S)
    if not svc:
        print(f"job.sh: NO VERDICT - the service is not running (no live pid in {S}/jobd.pid): `systemctl --user start {UNIT}` "
              "(first time: `job.sh install`); nothing submitted", file=sys.stderr)
        return 3
    tree = canon(argv[0])
    if not os.path.isdir(tree):
        print(f"job.sh: no tree {tree}", file=sys.stderr)
        return 64
    try:
        j = jobs.new_job(jobs.job_id(stamp(datetime.datetime.now(datetime.timezone.utc)), os.getpid()), argv[1], tree,
                         tips(tree), argv[2:], os.environ.get("USER", "?") + f" pid {os.getppid()}", now_iso())
    except ValueError as e:
        print(f"job.sh: {e}", file=sys.stderr)
        return 64
    write_atomic(S, "pending", j["id"] + ".json", json.dumps(j, sort_keys=True))
    os.kill(svc[0], signal.SIGUSR1)   # (the service's recorded pid, its start time checked: the wake, never a kill)
    print(j["id"])
    return 0


class Inotify:
    """the kernel's inotify through libc (the stdlib has none): wait() blocks until an event on the watched dirs or an fd"""
    def __init__(self, *dirs):
        self.libc = ctypes.CDLL(None, use_errno=True)
        self.fd = self.libc.inotify_init1(os.O_CLOEXEC)
        if self.fd < 0:
            raise OSError(ctypes.get_errno(), "inotify_init1")
        for d in dirs:
            if self.libc.inotify_add_watch(self.fd, d.encode(), 0x00000080 | 0x00000100 | 0x00000008 | 0x00000200) < 0:
                # (MOVED_TO|CREATE|CLOSE_WRITE|DELETE)
                raise OSError(ctypes.get_errno(), "inotify_add_watch")

    def wait(self, *fds):
        r, _, _ = select.select([self.fd, *fds], [], [])
        if self.fd in r:
            os.read(self.fd, 65536)
        return r


def wait(argv):
    """`job.sh wait <id>`: ends when the job's RESULT FILE exists - the one event (SERVER-UPG-3 (3), lane C's SERVER: line: a wait
    read the service's restart as its end and said NO VERDICT, though the job then ran). Every end of a job writes its result
    (finish, cancel); a restart re-queues what ran and the next start runs it - so the service's pid is never waited on; that it
    is not running is said once on stderr."""
    if len(argv) != 1:
        return usage()
    S, jid = spool(), argv[0]
    ensure(S)
    res = os.path.join(S, "done", jid + ".result")
    if not where(S, jid) and not os.path.exists(res):
        print(f"NO VERDICT: no job {jid} in {S}")
        return 3
    ino = Inotify(os.path.join(S, "done"))   # (watched BEFORE the existence test: no result can slip between the two)
    if not os.path.exists(res) and not service(S):
        print(f"job.sh wait: the service is not running - job {jid} ({where(S, jid)}) runs at the next start of {UNIT}; "
              "waiting for its result", file=sys.stderr)
    while not os.path.exists(res):
        ino.wait()   # a file written in done/
    return result([jid])


def result(argv):
    if len(argv) != 1:
        return usage()
    try:
        text = open(os.path.join(spool(), "done", argv[0] + ".result")).read()
    except OSError:
        print(f"NO VERDICT: no result for {argv[0]} yet (job.sh status)")
        return 3
    sys.stdout.write(text)
    return jobs.exit_of(text)


def status(argv):
    S = spool()
    ensure(S)
    svc = service(S)
    print(f"service: {'RUNNING pid %d' % svc[0] if svc else 'NOT RUNNING'} ({S})")
    try:
        st = json.load(open(os.path.join(S, "status.json")))
    except (OSError, ValueError):
        st = {}
    for sub in ("running", "pending"):
        for j in listed(S, sub):
            since = [a for a, b in st.get("owner_waits", {}).get(j["id"], []) if b is None]
            print(f"{sub}: {j['id']} {j['kind']} {' '.join(j['args'])} {j['tree']}"
                  + (f" - {st.get('waits', {}).get(j['id'])}" if st.get("waits", {}).get(j["id"]) else "")
                  + (f" (since {since[0]})" if since else ""))
    print(f"done: {len(listed(S, 'done'))}")
    return 0


def cancel(argv):
    if len(argv) != 1:
        return usage()
    S, jid = spool(), argv[0]
    w = where(S, jid)
    if w is None:
        print(f"job.sh cancel: no job {jid}", file=sys.stderr)
        return 64
    if w == "running":
        return cancel_between(S, jid)
    try:
        relocate(S, jid, w, "cancel")
    except (ValueError, OSError) as e:
        print(f"job.sh cancel: REFUSED - {e}", file=sys.stderr)
        return 2
    write_atomic(S, "done", jid + ".result", jobs.result_text("NO VERDICT: cancelled by job.sh cancel (pending, never run)", [],
                                                             os.path.join(S, "logs", jid + ".log")))
    print(f"cancelled {jid}")
    return 0


def cancel_between(S, jid):
    """A RUNNING JOB BETWEEN ITS PHASES (jobs.between_phases; SERVER-UPG-4 (2)) is cancelled BY THE SERVICE, whose thread waits for
    its worker: the request running/<id>.cancel written, the service woken, then the one event of its answer - the job's result
    (cancelled: Service.cancels marked it, its thread ended it) or the request removed with no result (refused: its phase had
    begun), or the service's own end. A phase that runs is never cut (exit 2)."""
    j = read_job(S, "running", jid)
    if not (j and jobs.between_phases(j)):
        print(f"job.sh cancel: REFUSED - {jid} runs a phase (never cut); a job waiting for its NEXT worker can be cancelled",
              file=sys.stderr)
        return 2
    svc = service(S)
    if not svc:
        print(f"job.sh cancel: REFUSED - the service is not running; its start puts {jid} back in pending/: cancel it then",
              file=sys.stderr)
        return 2
    req, res = os.path.join(S, "running", jid + ".cancel"), os.path.join(S, "done", jid + ".result")
    ino = Inotify(os.path.join(S, "running"), os.path.join(S, "done"))   # (watched BEFORE the request: no answer slips by)
    write_atomic(S, "running", jid + ".cancel", now_iso() + "\n")
    os.kill(svc[0], signal.SIGUSR1)   # (the wake, never a kill)
    pfd, ended = os.pidfd_open(svc[0]), False
    try:
        while os.path.exists(req) and not os.path.exists(res):
            if pfd in ino.wait(pfd):
                ended = True
                break
    finally:
        os.close(pfd)
    if os.path.exists(res):   # (the result is written BEFORE the request is removed: Service.run)
        with open(res) as f:
            head = f.readline().rstrip("\n")
        if head == jobs.CANCELLED_BETWEEN:
            print(f"cancelled {jid}")
            return 0
        print(f"job.sh cancel: REFUSED - {jid} ended first: {head}", file=sys.stderr)
        return 2
    if ended:
        try:
            os.remove(req)
        except OSError:
            pass
        print(f"job.sh cancel: REFUSED - the service ended before it answered; its start puts {jid} back in pending/: cancel "
              "it then", file=sys.stderr)
        return 2
    print(f"job.sh cancel: REFUSED - {jid}'s next phase began first (never cut)", file=sys.stderr)
    return 2


def retry(argv):
    """`job.sh retry <id>`: a done job again - a NEW job of its kind, tree and args at the tree's tips now (the lead fixed its
    PAPERWORK in place: WORKING RULES (1)); prints the new id. Exit 3: the service is not running."""
    if len(argv) != 1:
        return usage()
    S = spool()
    ensure(S)
    old, svc = read_job(S, "done", argv[0]), service(S)
    if not old:
        print(f"job.sh retry: no DONE job {argv[0]} in {S}", file=sys.stderr)
        return 64
    if not svc:
        print(f"job.sh: NO VERDICT - the service is not running: `systemctl --user start {UNIT}`; nothing submitted", file=sys.stderr)
        return 3
    j = jobs.retry_job(old, jobs.job_id(stamp(datetime.datetime.now(datetime.timezone.utc)), os.getpid()), tips(old["tree"]),
                       os.environ.get("USER", "?") + f" pid {os.getppid()}", now_iso())
    write_atomic(S, "pending", j["id"] + ".json", json.dumps(j, sort_keys=True))
    os.kill(svc[0], signal.SIGUSR1)
    print(j["id"])
    return 0


def queue_verb(verb, argv):
    """`job.sh report --landings` / `job.sh revert` (BUILD-SERVER-1 S5: queue.sh's report and revert under the server's client):
    the lead repo's lib/queue.py, its own verb in its own process (its module name is the stdlib's), in this one's place."""
    os.execv(sys.executable, [sys.executable, "-I", "-B", os.path.join(LEAD_LIB, "queue.py"), verb, *argv])


def report(argv):
    """`job.sh report [--since <ISO>] [--json]` (the owner's monitor): from the spool's done/ records only (each job file and its
    result's line 1), never a log line - jobs.report. `--landings`: the landings' records instead (queue_verb)."""
    if "--landings" in argv:
        return queue_verb("report", [a for a in argv if a != "--landings"])
    since = argv[argv.index("--since") + 1] if "--since" in argv and argv.index("--since") + 1 < len(argv) else None
    if [a for a in argv if a not in ("--json", "--since", since)]:
        return usage()
    S = spool()
    ensure(S)
    done = []
    for j in listed(S, "done"):
        try:
            with open(os.path.join(S, "done", j["id"] + ".result")) as f:
                j["head"] = f.readline().rstrip("\n")
        except OSError:
            pass
        done.append(j)
    try:
        r = jobs.report(done, since)
    except ValueError as e:
        print(f"job.sh report: --since {since!r}: {e}", file=sys.stderr)
        return 64
    print(json.dumps(r, sort_keys=True) if "--json" in argv else "\n".join(jobs.report_lines(r)))
    return 0


def install(argv):
    """the unit FROM THE TRUNK's INTEGRATION TREE (util.integration_tree, whichever tree this call came from: jobs.install_source),
    its buildserver/ written in its one spelling, into ~/.config/systemd/user/, enabled and RESTARTED (jobs.install_cmds), and
    waited for until the new server ANSWERS (answers); exit 2 when no integration tree is named or it holds no server yet (said),
    1 when the new server ended first"""
    import util
    server, why = jobs.install_source(util.integration_tree(LEAD), UNIT, os.path.isfile)
    if not server:
        print(f"job.sh install: REFUSED (exit 2): {why}", file=sys.stderr)
        return 2
    dst_dir = os.path.join(os.path.expanduser("~"), ".config", "systemd", "user")
    os.makedirs(dst_dir, exist_ok=True)
    link = os.path.join(os.path.expanduser("~"), "Developer")
    text = jobs.unit_text(open(os.path.join(server, "systemd", UNIT + ".service")).read(), os.path.abspath(server),
                          link, os.path.realpath(link))
    tmp = os.path.join(dst_dir, f".{UNIT}.service.{os.getpid()}")
    with open(tmp, "w") as f:
        f.write(text)
    os.rename(tmp, os.path.join(dst_dir, UNIT + ".service"))
    for cmd in jobs.install_cmds(UNIT):
        rc = subprocess.run(cmd).returncode
        if rc:
            print(f"job.sh install: {' '.join(cmd)} exit {rc}", file=sys.stderr)
            return rc
    main = subprocess.run(["systemctl", "--user", "show", "-p", "MainPID", "--value", UNIT], capture_output=True,
                          text=True).stdout.strip()
    if not answers(spool(), int(main or 0)):
        print(f"job.sh install: the server restarted from {server} (pid {main or '-'}) ended before it answered: `systemctl --user "
              f"status {UNIT}`", file=sys.stderr)
        return 1
    print(f"job.sh install: {UNIT} enabled and restarted from {server}, answering as pid {main}")
    return 0


def answers(S, pid):
    """True once the server `pid` serves the spool (its jobd.pid names it: service), False when it ended first - two events (a
    file moved into the spool, the process's end), no timer: `systemctl restart` returns before a Type=simple unit has begun"""
    ensure(S)
    ino = Inotify(S)   # (watched BEFORE the first look: no pid file can slip between the two)
    try:
        fd = os.pidfd_open(pid)
    except OSError:
        return False
    try:
        while (service(S) or (None,))[0] != pid:
            if fd in ino.wait(fd):
                return False
        return True
    finally:
        os.close(fd)


def tree_in_use(tree):
    """THE TREE IN USE (SERVER-UPG-2): the line naming the check whose mark <git dir>/jah-check.pid names a live process
    (calls.mark_live - the mark BuiltFrom.cmake refuses a build under, the same liveness), else None"""
    import calls
    gd = subprocess.run(["git", "-C", tree, "rev-parse", "--absolute-git-dir"], capture_output=True, text=True,
                        stdin=subprocess.DEVNULL).stdout.strip()
    m = calls.mark_live(os.path.join(gd, "jah-check.pid")) if gd else None
    return f"the tree is in use: a check runs in it (pid {m[0]}, since {m[2]}) - its build would void it" if m else None


def build_child(argv):
    """a build phase's child: util.build of <tree> into <log> (`--targets a,b`: those only - a `build` job's, or a `card` job's: ruling C1); exit 0 built, 1
    failed, 2 refused (a stale fork source), jobs.TREE_IN_USE when a check runs in the tree - before the build, or the cause
    of its failure (BuiltFrom refuses a build under a live check mark): never the tree's RED"""
    import util
    why = tree_in_use(argv[0])
    if why:
        print(why, flush=True)
        return jobs.TREE_IN_USE
    ok, tri = util.build(util.Paths(), argv[0], argv[1], targets=tuple(jobs.build_targets(argv[2:])))
    print(tri or "", flush=True)
    why = None if ok else tree_in_use(argv[0])
    if why:
        print(why, flush=True)
        return jobs.TREE_IN_USE
    return 0 if ok else (2 if util.stale_refused(tri) else 1)


def build_rows(argv):
    """a build phase's child: THE ROWS' OWN TARGETS (util.build_rows) of <tree>, the rows one a line in <rows file>, into <log>;
    exit 0 built (or nothing to build), 1 failed, 2 refused, jobs.TREE_IN_USE a check runs in the tree (build_child's)"""
    import util
    why = tree_in_use(argv[0])
    if why:
        print(why, flush=True)
        return jobs.TREE_IN_USE
    rows = [r.strip() for r in open(argv[2]) if r.strip()]
    ok, tri = util.build_rows(util.Paths(), argv[0], rows, argv[1])
    print(tri or "the rows' targets: nothing out of the default build", flush=True)
    why = None if ok else tree_in_use(argv[0])
    if why:
        print(why, flush=True)
        return jobs.TREE_IN_USE
    return 0 if ok else (2 if util.stale_refused(tri or "") else 1)


def price_table():
    """THE BOX's PRICE TABLE (TEST-COST-1 stage D: one a box): $JAH_ROW_PRICES, else the box-local root's prices.txt"""
    return os.environ.get("JAH_ROW_PRICES") or local.path("prices.txt", lead=LEAD)


def price_child(argv):
    """`jobd.py price-step <tree> [--ran <ran.json>] <out.json>` - THE PRICE STEP's child (a fresh process: the tree's own code is
    imported here, never into the service): the box's run records newer than the table's `through` (a runs file older than it
    is not opened) folded into the table (prices.fold), written temp + rename; then the tree's BUDGET LAW (its
    tests/hygiene/row_budget.py `over`, the law's one definition - TEST-COST-1 call 5) over its build's ctest inventory (its
    scripts/gate_graph.py ctest_inventory) at the prices THE JOB is judged at (prices.judged, SERVER-UPG-9): a row it RAN at its
    own run's seconds (`--ran`'s {"ran": [rows], "secs": {name: s} - a card job's junit - or null: the gate's records of the
    call at "tip" since "since", prices.own_prices}), or at the table's line only at the version of its own record; a land
    job's lane's own row it served ({"own": [rows], "spec"}) at THIS tree's own newest record of the row (tree_records,
    prices.tree_prices), else at the table's line only at that record's version; any other row it served ({"selected": [rows]})
    at that newest record too, else at the table's; every other row at the table's. Writes {"table", "folded", "over": [[row, price, budget]] | None,
    "unpriced": {name: "ran" | "served" | "compiled"} (a name the law judges that has no price at its version: named, never
    judged; "compiled": its own run compiled in its frames and is over its budget), "compiled": [names] (a ran name judged at
    its own run that compiled in its frames, within its budget: prices.compiled_seconds), "beside": {an over name: the row it
    ran beside and the table's price at that run's version, prices.beside},
    "verdicts": {row: [v]} (the sessions' declared verdicts of the same inventory), "why"}; exit 0."""
    import importlib.util
    import prices
    import util
    tree, out = argv[0], argv[-1]
    job = {}
    if len(argv) == 4 and argv[1] == "--ran":
        with open(argv[2]) as f:
            job = json.load(f)
    job_since = prices.ts_of({"ts": job.get("since")})
    path = price_table()
    try:
        with open(path) as f:
            table = prices.parse(f.read())
    except OSError:
        table = prices.parse("")
    runs = local.path("runs", lead=LEAD)
    since = table["through"].timestamp() - 1 if table["through"] else None
    if since is not None and job_since is not None and job.get("secs") is None:   # (the job's own records: from its start)
        since = min(since, job_since.timestamp() - 1)
    recs = []
    for name in sorted(os.listdir(runs)) if os.path.isdir(runs) else []:
        p = os.path.join(runs, name)
        if not name.endswith(".jsonl") or (since is not None and os.path.getmtime(p) < since):
            continue
        with open(p, errors="replace") as f:
            for ln in f:
                try:
                    r = json.loads(ln)
                except ValueError:
                    continue
                if isinstance(r, dict) and r.get("source") == "run":
                    recs.append(r)
    new = prices.fold(table, recs)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = f"{path}.{os.getpid()}.tmp"
    with open(tmp, "w") as f:
        f.write(prices.text(new))
    os.replace(tmp, path)
    res = {"table": path, "folded": len(recs), "over": None, "unpriced": {}, "compiled": [], "beside": {}, "verdicts": {}, "why": None}
    try:
        sys.path.insert(0, os.path.join(tree, "scripts"))
        import gate_graph
        sp = importlib.util.spec_from_file_location("row_budget", os.path.join(tree, "tests", "hygiene", "row_budget.py"))
        rb = importlib.util.module_from_spec(sp)
        sp.loader.exec_module(rb)
        tests = json.loads(gate_graph.ctest_inventory(util.build_dir_of(tree))[0] or "{}").get("tests", [])
        ran = job.get("ran")
        own, at, compiled = job.get("secs"), {}, {}
        if ran is not None and own is None:
            own = prices.own_prices(recs, job.get("tip"), job_since, ran)
            at = prices.newest_versions(prices.own_records(recs, job.get("tip"), job_since, ran))
            compiled = prices.compiled_seconds(recs, job.get("tip"), job_since, ran)
        served = sorted(set(job.get("own") or ()) - set(ran or ())) if ran is not None else []
        reached = set(job.get("selected") or ()) - set(ran or ()) - set(served) if ran is not None else set()
        facts = {}
        if served or reached:   # (the rows a land job SERVED: priced from THIS tree's own newest record of each - SERVER-UPG-10,
            # prices.tree_prices; an own row's name the tree never priced: the table's line only at that record's version)
            mine = tree_records(tree, job.get("spec"), reached | set(served))
            facts, comp = prices.tree_prices(mine)
            own, compiled = dict(own or {}), dict(compiled)
            for got, into in ((prices.newest_versions(mine), at), (facts, own), (comp, compiled)):
                into.update({n: x for n, x in got.items() if n.split("::", 1)[0] in served})
        held = None if ran is None else set(ran) | set(served)
        judge = prices.judged(new["rows"], held, own or {}, at)
        judge.update({n: s for n, s in facts.items() if n.split("::", 1)[0] in reached})   # (no fact of the tree: the table's)
        # A RAN or SERVED OWN name with no price but a run of its own that COMPILED IN ITS FRAMES (FINAL-READ-060415b57, the lead's
        # ruling): judged at its own seconds when the law passes them (a compile only adds time); over its budget - UNPRICED
        # "compiled", never judged
        cand = {n: compiled[n] for n in prices.law_names(tests, set(ran or ()) | set(served)) - set(judge) if n in compiled}
        slow = {x[0] for x in rb.over(tests, cand)}
        judge.update({n: s for n, s in cand.items() if n not in slow})
        res["compiled"] = sorted(set(cand) - slow)
        res["over"] = [list(x) for x in rb.over(tests, judge)]
        over = {n: n.split("::", 1)[0] for n, _, _ in res["over"]}
        made = prices.own_records(recs, job.get("tip"), job_since, ran)
        kept = tree_records(tree, job.get("spec"), {t["name"] for t in tests}) if (reached | set(served)) & set(over.values()) else []
        res["beside"] = {n: prices.beside(n, judge[n], made if r in set(ran or ()) else kept, new["rows"]) for n, r in over.items()}
        res["unpriced"] = {n: "compiled" if n in slow else "served" if n.split("::", 1)[0] in served else "ran"
                           for n in sorted(prices.law_names(tests, held or ()) - set(judge))}
        for t in tests:   # (a session's DECLARED verdicts, JAH_VERDICTS as the law reads them: a claimed `<row>.<v>` is one of these)
            vs = {x["name"]: x["value"] for x in t.get("properties", [])}.get("JAH_VERDICTS") or []
            if vs:
                res["verdicts"][t["name"]] = vs.split(";") if isinstance(vs, str) else list(vs)
    except Exception as e:   # (no law or no inventory in that tree: said, the table still written)
        res["why"] = f"{type(e).__name__}: {e}"
    with open(out, "w") as f:
        json.dump(res, f)
    return 0


def tree_records(tree, spec, rows):
    """THIS TREE's RECORDS of `rows` (the price step's served own rows, SERVER-UPG-9's fix round): the box's run records at the
    tips of the lane's own calls (`spec`'s calls file; a runs file is named by its tip) whose build is `tree`'s (its configured
    source dir), of the priced build type - never another tree's run of the row. [] without a spec."""
    import prices
    tips, out, seen = set(), [], {}
    try:
        with open(local.path("calls", str(spec).lower() + ".jsonl", lead=LEAD), errors="replace") as f:
            for ln in f:
                try:
                    tips.add(str(json.loads(ln).get("tip") or "")[:12])
                except (ValueError, AttributeError):
                    continue
    except (OSError, TypeError):
        return []
    tips.discard("")
    here, rows, runs = canon(tree), set(rows), local.path("runs", lead=LEAD)
    names = sorted(os.listdir(runs)) if os.path.isdir(runs) else []
    for tip in sorted(tips):
        for name in [n for n in names if n.endswith(f"-{tip[:9]}.jsonl")]:
            with open(os.path.join(runs, name), errors="replace") as f:
                for ln in f:
                    try:
                        r = json.loads(ln)
                    except ValueError:
                        continue
                    if not (isinstance(r, dict) and r.get("source") == "run" and r.get("suite") in rows
                            and prices.build_type_of(r) == prices.PRICED_BUILD_TYPE
                            and str((r.get("tip") or {}).get("studio") or "").startswith(tip)):
                        continue
                    d = str(((r.get("config") or {}).get("options") or {}).get("JAH_CONFIGURED_SOURCE_DIR") or "")
                    if d and d not in seen:
                        seen[d] = canon(d)
                    if d and seen[d] == here:
                        out.append(r)
    return out


def build_run(argv):
    """`job.sh build-run <tree> [--build <dir>] -- <cmd...>` (RULINGS 20): a Studio script's OWN build (build-ogre.sh, row_targets.py,
    sanitize.sh, scale-shells.sh) - NO job: wait while another ninja builds the same build dir (URGENT #66: the event of its end),
    then run <cmd> with the box's width appended (buildslot.jobs: the measured width; buildslot.limit: ninja's load throttle);
    exit: the command's, 2 no measured width, 64 usage."""
    import buildslot
    import util
    try:
        tree, build, cmd = jobs.build_run_args(argv)
    except ValueError as e:
        print(f"job.sh build-run: {e} - usage: job.sh build-run <tree> [--build <dir>] -- <cmd...>", file=sys.stderr)
        return 64
    P = util.Paths()
    err = lambda s: print(s, file=sys.stderr, flush=True)   # noqa: E731
    buildslot.wait_same(tree, say=err, build=build)
    n, why = buildslot.jobs(P, tree)
    L, lwhy = buildslot.limit(P)
    err("job.sh build-run: " + why)
    err("job.sh build-run: " + lwhy)
    rc = subprocess.run(jobs.width_cmd(cmd, buildslot.args(n, L)), stdin=subprocess.DEVNULL).returncode
    return rc if rc >= 0 else 128 - rc


# ---- the service --------------------------------------------------------------------------------------------------------------

class Service:
    def __init__(self, S):
        self.S = S
        self.lock = threading.Lock()
        self.cv = threading.Condition(self.lock)   # (a running job waiting for its next worker: Service.take)
        self.running = {}        # id -> job (the spool's running/ is the truth; this is the threads' view of it)
        self.stopping = False
        self.waits = {}
        try:                     # (jobs.owner_spans, on disk: a wait that crosses a restart keeps its start)
            with open(os.path.join(S, "status.json")) as f:
                self.owner_waits = json.load(f).get("owner_waits") or {}
        except (OSError, ValueError):
            self.owner_waits = {}
        self.uses = {}           # tree -> the phases granted on it (Service.used)
        self.owner_pid = None    # the owner's instance whose end is waited for (Service.watch_owner)
        self.r, self.w = os.pipe()
        os.set_blocking(self.w, False)

    def wake(self, *_):
        try:
            os.write(self.w, b"\0")
        except BlockingIOError:
            pass

    def term(self, *_):
        self.stopping = True
        self.wake()

    def serve(self):
        ensure(self.S)
        old = service(self.S)
        if old and old[0] != os.getpid():
            print(f"jobd: another service runs (pid {old[0]}): exit", flush=True)
            return 2
        signal.signal(signal.SIGUSR1, self.wake)   # (before the pid file: a submit's wake never meets the default action)
        signal.signal(signal.SIGTERM, self.term)
        signal.signal(signal.SIGINT, self.term)
        write_atomic(self.S, ".", "jobd.pid", f"{os.getpid()} {start_of(os.getpid())}\n")
        for j in listed(self.S, "running"):
            self.adopt(j)
        print(f"jobd: serving {self.S} (pid {os.getpid()})", flush=True)
        asked = False
        while True:
            with self.lock:
                if self.stopping and not self.running:
                    break
                now = list(self.running.values())
            if not self.stopping:
                self.schedule()
            elif not asked:   # (the stop: every running test asked to end at its next row boundary, then waited for)
                asked = True
                print(f"jobd: TERM - no new job; {len(now)} running job(s) end first (a test at its next row boundary)", flush=True)
                with self.cv:
                    self.cv.notify_all()   # (a job waiting for its next worker is re-queued: Service.take)
                for j in now:
                    self.ask_stop(j)
            try:
                os.read(self.r, 4096)
            except InterruptedError:
                pass
        os.remove(os.path.join(self.S, "jobd.pid"))
        print("jobd: stopped (nothing running)", flush=True)
        return 0

    def adopt(self, j):
        """A job left in running/ by a crash: back to pending once the process it spawned (pid + start, recorded) has ended."""
        with self.lock:
            self.running[j["id"]] = j

        def back():
            child = j.get("child") or {}
            if alive(child.get("pid"), child.get("start")):
                print(f"jobd: {j['id']}: its process {child['pid']} from before the restart still runs - waited for", flush=True)
                try:
                    fd = os.pidfd_open(child["pid"])
                    select.select([fd], [], [])
                    os.close(fd)
                except OSError:
                    pass
            j.pop("child", None)
            if os.path.exists(os.path.join(self.S, "done", j["id"] + ".result")):   # (its result was written: the move completed)
                relocate(self.S, j["id"], "running", "finish", j)
                print(f"jobd: {j['id']}: its result stood - moved to done", flush=True)
            elif j["kind"] == "land" and j.get("intent"):   # (cut between `spec.sh land` and its end: reconciled from the trunk)
                head, body = self.reconcile(j)
                j["ended"] = now_iso()
                finish(self.S, j, jobs.result_text(head, self.owner_waited(j) + body,
                                                   os.path.join(self.S, "logs", j["id"] + ".log")))
                print(f"jobd: {j['id']}: a landing cut by the restart, reconciled from the trunk: {head}", flush=True)
            else:
                if j["kind"] == "land" and j.get("seq") and j.get("spec"):   # (a landing cut by the crash: its lane put back first)
                    subprocess.run([queue_sh(), "land-step", "end", j["spec"], "--seq", str(j["seq"]), "--job", j["id"],
                                    "--state", "none", "--why",
                                    "the service restarted: re-queued", "--json", os.path.join(self.S, "logs", j["id"] + ".end.json")],
                                   stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
                for k in ("seq", "started"):
                    j.pop(k, None)
                for jid, _ in jobs.recover([j["id"]]):
                    relocate(self.S, jid, "running", "restart", j)
                print(f"jobd: {j['id']}: re-queued (pending)", flush=True)
            with self.lock:
                self.running.pop(j["id"], None)
            self.wake()
        threading.Thread(target=back, daemon=True).start()

    def reconcile(self, j):
        """A LAND JOB CUT BETWEEN `spec.sh land` AND ITS END (S2's read): its intent against the trunk's tip now (jobs.reconcile) -
        landed: its warm-up and `end --state landed` (the landing record), PASS; unmoved: `end` (the lane put back), NO VERDICT;
        else: nothing done, NO VERDICT said (the lead's). (head, body)."""
        it = j["intent"]
        what, head = jobs.reconcile(it, tips(it["ptree"])["studio"] if os.path.isdir(it.get("ptree") or "") else None)
        if what == "other":
            return head, [f"seq {it['seq']}"]

        def step(name, *more):
            out = os.path.join(self.S, "logs", f"{j['id']}.re-{name}.json")
            with open(os.path.join(self.S, "logs", j["id"] + ".log"), "a") as f:
                subprocess.run([queue_sh(), "land-step", name, j["spec"], "--json", out, "--job", j["id"], "--seq", str(it["seq"]),
                                *more], cwd=self.S, stdin=subprocess.DEVNULL, stdout=f, stderr=subprocess.STDOUT)
            try:
                with open(out) as f:
                    o = json.load(f)
            except (OSError, ValueError):
                o = {}
            j["landing"] = jobs.land_state(j, None, o)   # (the record the step returned, kept for the next: S4)
            write_atomic(self.S, "running", j["id"] + ".json", json.dumps(j, sort_keys=True))
            return o
        held = self.warm_held(it["ptree"]) if what == "landed" else None
        if what == "landed" and not held:
            step("warm")
        eo = step("end", "--state", "landed" if what == "landed" else "none", "--why", head + " (reconciled after a restart)")
        return head, ([f"landing {it['seq']}: {eo['record']}"] if eo.get("record") else [f"seq {it['seq']}"]) \
            + (["LANDED (reconciled after a restart: the trunk at the lane's tip)"] if what == "landed" else []) \
            + ([held] if held else []) \
            + ([eo["restored"]] if eo.get("restored") else [])

    def cancels(self):
        """THE CANCEL REQUESTS (job.sh cancel of a running job: running/<id>.cancel; SERVER-UPG-4 (2)), before the grants: a job
        still BETWEEN ITS PHASES is marked cancelled and its thread woken (take() answers False, card_phase ends it - its result
        written, then the request removed: Service.run); any other request is refused by its removal alone."""
        d = os.path.join(self.S, "running")
        for n in sorted(os.listdir(d)):
            if not n.endswith(".cancel"):
                continue
            with self.cv:
                j = self.running.get(n[:-7])
                if j and jobs.between_phases(j) and not j.get("cancelled"):
                    j["cancelled"] = True
                    j.pop("want", None)
                    self.cv.notify_all()
                    continue
                if j and j.get("cancelled"):
                    continue
            try:
                os.remove(os.path.join(d, n))
            except OSError:
                pass

    def schedule(self):
        self.cancels()
        with self.lock:
            running = [dict(j) for j in self.running.values()]
        why, pid, trees = owner_running() or (None, None, ())
        if pid:
            self.watch_owner(pid)
        pending = []
        for j in listed(self.S, "pending"):
            head = jobs.owner_refusal(j, why, trees)
            if head:
                self.refuse(j, head)
            else:
                pending.append(j)
        grants, waits = jobs.pick(pending, running, why, trunk_hold(self.S, pending), trees)
        prev = self.waits
        self.waits = waits
        lands = {j["id"] for j in pending + running if j["kind"] == "land"}
        with self.lock:
            spans = self.owner_waits = jobs.owner_spans(self.owner_waits, lands, waits, why, now_iso())
        write_atomic(self.S, ".", "status.json", json.dumps({"waits": waits, "owner_waits": spans}, sort_keys=True))
        starts = []
        with self.cv:
            for g in grants:
                rj = self.running.get(g["id"])
                if rj is None:
                    starts.append(g)
                elif rj.get("want"):   # (a running job's next phase: its worker granted, its thread woken)
                    # (ADDED to what it holds, never in place of it: a land job keeps THE LANDING from its dry-run to its end - REDS-C8's
                    # land job 20261208T024256.920469Z-132910 lost it at its first step's grant, and B1's land job landed under its
                    # 2.5-h check: "NOT A FAST-FORWARD" at its `spec.sh land`; SERVER-UPG-3's fix round)
                    rj["holds"] = sorted(set(rj.get("holds") or []) | set(g["holds"]))
                    rj.pop("want", None)
                    self.used(rj)
                    self.record(rj)
            self.cv.notify_all()
        for j in starts:
            if j["kind"] != "land" and "owner" in prev.get(j["id"], "") or "HELD" in prev.get(j["id"], ""):
                j["waited"] = prev[j["id"]]   # (the result says the job waited for the owner's instance or the trunk's hold; a
                #                           land job's waits for him: owner_waited)
            j["started"] = now_iso()          # (the report's wait: at -> started)
            try:
                relocate(self.S, j["id"], "pending", "start", j)
            except OSError:   # (cancelled between the read and the start: gone)
                continue
            with self.lock:
                self.running[j["id"]] = j
                self.used(j)
            threading.Thread(target=self.run, args=(j,), daemon=True).start()

    def owner_waited(self, j):
        """a land job's waits for the owner's instance as its result's lines (jobs.owner_wait_lines), taken off the record"""
        with self.lock:
            return jobs.owner_wait_lines(self.owner_waits.pop(j["id"], []), now_iso())

    def refuse(self, j, head):
        """A PENDING JOB REFUSED, never started: its result, then done/ (finish's order; cancelled since: gone)"""
        j["started"] = j["ended"] = now_iso()
        write_atomic(self.S, "done", j["id"] + ".result", jobs.result_text(head, [], os.path.join(self.S, "logs", j["id"] + ".log")))
        try:
            relocate(self.S, j["id"], "pending", "refuse", j)
        except OSError:
            pass

    def watch_owner(self, pid):
        """THE END OF THE OWNER's INSTANCE WAKES THE SCHEDULER (its pidfd: an event, never a signal): what waited for him goes on
        with no other job's event."""
        if pid == self.owner_pid:
            return
        self.owner_pid = pid

        def end():
            try:
                fd = os.pidfd_open(pid)
            except OSError:   # (gone already)
                return self.wake()
            select.select([fd], [], [])
            os.close(fd)
            self.wake()
        threading.Thread(target=end, daemon=True).start()

    def warm_held(self, ptree):
        """None, or why a landing's warm-up does not run now: the owner's instance runs from the trunk tree `ptree`, and the job
        cannot wait for him (the service stops, or reconciles a landing after its restart)"""
        o = owner_running()
        if not o or canon(ptree) not in o[2]:
            return None
        return f"the warm-up did not run: {o[0]} and runs from the trunk tree - the trunk's next card job warms it"

    def used(self, j):
        """THE TREE's USE (SERVER-UPG-4 (2), the lead's ruling on FINAL-READ-b3e653860): every phase GRANTED on a tree - a job's
        start, a running job's next phase - that CAN CHANGE it (jobs.changes_tree; SERVER-UPG-6 (5): never a card job's card
        phase, which builds nothing) counts one in self.uses (by the tree's path; the service's memory: a restart re-queues every
        job, so no count crosses one), and the job keeps the count at its grant (`tree_use`). Called under the lock."""
        t = os.path.normpath(j.get("tree") or "")
        if jobs.changes_tree(j):
            self.uses[t] = self.uses.get(t, 0) + 1
            if jobs.trunk_of(j):   # (a land job's TRUNK_STEPS step uses the trunk tree too: a job waiting there reads it - landing 107)
                self.uses[jobs.trunk_of(j)] = self.uses.get(jobs.trunk_of(j), 0) + 1
            if j["kind"] != "land" and "build" in jobs.holds(j):   # (a build phase: its stamp BEFORE, read at the grant - unused)
                j["stamp_before"] = built_from(t)
        j["tree_use"] = self.uses.get(t, 0)

    def unused(self, j):
        """A BUILD PHASE THAT CHANGED NOTHING IS NO USE (SERVER-UPG-6 (5)(B)): called when a build phase PASSED (never a fork build;
        a land job has none) - its grant's count is withdrawn when the tree's stamp now and the one read at its grant say the same
        binaries (jobs.build_changed_nothing), and no other grant counted on the tree since (the job held it; else it stands)."""
        t = os.path.normpath(j.get("tree") or "")
        after = built_from(t)
        with self.lock:
            if jobs.build_changed_nothing(jobs.stamp_of(j.pop("stamp_before", None)), jobs.stamp_of(after)) \
                    and j.get("tree_use") is not None and self.uses.get(t) == j["tree_use"]:
                self.uses[t] -= 1
                j["tree_use"] -= 1

    def take(self, j, w):
        """THE NEXT PHASE's WORKER (SPLIT THE HOLD): the build or card worker this job held is given up, `w` asked (jobs.pick grants
        it in its turn, the schedule's) and waited for; False when the service stops first (the job is re-queued)."""
        with self.cv:
            j["holds"] = [h for h in j.get("holds") or [] if h == "land"]
            j["want"] = w
            self.record(j)
        self.wake()
        with self.cv:
            while j.get("want") and not self.stopping and not j.get("cancelled"):
                self.cv.wait()
            if j.pop("want", None) or j.get("cancelled"):   # (the stop, or job.sh cancel while it waited: Service.cancels)
                return False
        return True

    def card_phase(self, j, tree):
        """THE CARD PHASE BEGINS (SERVER-UPG-4 (2)): its worker taken (take), then - the guard: the job kept its tree while it
        waited (SERVER-UPG-8 (2)), and a commit is the lane's own - the tree's tips and its USE checked again (jobs.moved; jobs.tree_used: no other job's phase that can change the
        tree started there between this job's build-phase grant and its card-phase grant, Service.used). None: it runs; else the job's (head, body,
        re-queue): cancelled while it waited (NO VERDICT, done), the stop (re-queued), the tree moved or used (NO VERDICT)."""
        seen = j.get("tree_use")
        if not self.take(j, "card"):
            return (jobs.CANCELLED_BETWEEN, [], False) if j.pop("cancelled", None) else (None, [], True)
        m = jobs.moved(j["tips"], tips(tree)) or jobs.tree_used(seen, j.get("tree_use"), int(jobs.changes_tree(j)))
        return (m, [], False) if m else None

    def release(self, j, w):
        with self.cv:
            j["holds"] = [h for h in j.get("holds") or [] if h != w]
            self.record(j)
        self.wake()

    def record(self, j):
        """THE RUNNING JOB's RECORD ON DISK FOLLOWS ITS WORKERS (SERVER-UPG-2, the coordinator's fault of 2026-12-08: a card job that
        had given the build worker up and waited for the card - `waits: a short card job runs` - still read `holds: ["build"]` in
        running/<id>.json beside the next build job's, "two builds at once" on the spool: take(), release() and a next phase's
        grant changed the holds in memory only, spawn() alone wrote the file): rewritten at every change of `holds` / `want`."""
        write_atomic(self.S, "running", j["id"] + ".json", json.dumps(j, sort_keys=True))

    def spawn(self, j, cmd, log, cwd, out=None):
        """the job's child, its pid and start recorded in its running/ file (the one process this service may ever wait on);
        `out`: its stdout to that file (a verb's RESULT), its stderr to the log"""
        with open(log, "a") as f:
            f.write(f"$ {' '.join(cmd)}\n")
            f.flush()
            since = datetime.datetime.now().astimezone().isoformat(timespec="seconds").replace(":", "")   # (a call's id stamp form)
            o = open(out, "w") if out else f
            try:
                p = subprocess.Popen(cmd, cwd=cwd, stdin=subprocess.DEVNULL, stdout=o, stderr=f if out else subprocess.STDOUT,
                                     start_new_session=True)
            finally:
                if out:
                    o.close()
        j["child"] = {"pid": p.pid, "start": start_of(p.pid), "since": since}
        write_atomic(self.S, "running", j["id"] + ".json", json.dumps(j, sort_keys=True))
        with self.lock:
            stop = self.stopping
        if stop:
            self.ask_stop(j)
        return p

    def ask_stop(self, j):
        if j["kind"] in ("test", "six", "land", "full") and j.get("spec"):
            subprocess.run([os.path.join(LEAD, "scripts", "lead", "spec.sh"), "stop", j["spec"]], stdin=subprocess.DEVNULL,
                           stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)

    def run(self, j):
        log = os.path.join(self.S, "logs", j["id"] + ".log")
        try:
            head, body, requeue = self.work(j, log)
        except Exception as e:   # (a fault of the service is NO VERDICT, never a red)
            head, body, requeue = f"NO VERDICT: the service failed ({type(e).__name__}: {e})", [], False
        try:
            if requeue:
                for k in ("child", "started", "holds", "want", "rec", "landing", "said", "tree_use", "stamp_before", "ptree",
                          "trunk_step", "junit_run"):
                    j.pop(k, None)
                relocate(self.S, j["id"], "running", "restart", j)
            else:
                j["ended"] = now_iso()   # (the report's run time: started -> ended)
                for k in ("holds", "want", "rec", "landing", "said", "tree_use", "stamp_before", "ptree", "trunk_step",
                          "junit_run"):
                    j.pop(k, None)
                finish(self.S, j, jobs.result_text(head, ([j["waited"]] if j.get("waited") else []) + self.owner_waited(j)
                                                     + body, log))
        finally:   # (a fault of the spool never leaves the worker taken)
            try:   # (a cancel request answered: AFTER the result - job.sh cancel reads its removal with no result as a refusal)
                os.remove(os.path.join(self.S, "running", j["id"] + ".cancel"))
            except OSError:
                pass
            with self.lock:
                self.running.pop(j["id"], None)
            self.wake()

    def work(self, j, log):
        """(head, body, re-queue) of one job"""
        tree = j["tree"]
        m = None if j["kind"] == "full" else jobs.moved(j["tips"], tips(tree))   # (the full job's tree is put at the trunk's tips)
        if m:
            return m, [], False
        if j["kind"] == "build":
            head, body = self.build_phase(j, log, tree, False)
            return head or "PASS", body, False
        if j["kind"] == "card":
            has = subprocess.run(["git", "-C", tree, "merge-base", "--is-ancestor", jobs.PER_CHUNK_JUNIT, "HEAD"],
                                 capture_output=True, stdin=subprocess.DEVNULL).returncode == 0 if jobs.is_ctest(j) else True
            why = jobs.chunk_refusal(j, has)
            if why:
                return why, [], False
            # THE TREE BUILT FIRST on the BUILD worker (any command; a ctest's rows' targets too), then the card alone
            head, pre = self.build_phase(j, log, tree, True)
            if head:
                return head, pre, False
            ended = self.card_phase(j, tree)
            if ended:
                return ended[0], pre + ended[1], ended[2]
            head, body, again, ran = self.card(j, log)
            run = j.get("junit_run")
            return head, pre + body + self.price_step(j, log, tree, mine=ran, ran=None if run is None else set(run),
                                                      secs={r: s for r, s in (run or {}).items() if s is not None}), again
        recs = [r for r in listed_specs() if r.get("worktree")]
        st, why = jobs.spec_of_tree([dict(r, worktree=canon(r["worktree"])) for r in recs], tree)
        if not st:
            return why, [], False
        j["spec"] = st["spec"]
        if j["kind"] == "land":
            return self.land(j, log, tree, st["spec"])
        if j["kind"] == "full":
            return self.full(j, log, tree, st["spec"])
        pre = []
        if jobs.phases(j) == ["build", "card"]:   # SPLIT THE HOLD: the build (and the warm-up, the index), then the card alone
            head, pre = self.build_phase(j, log, tree, True)
            if head:
                return head, pre, False
            ended = self.card_phase(j, tree)
            if ended:
                return ended[0], pre + ended[1], ended[2]
        head, body, rc = self.call(j, log, tree, st["spec"], j["args"] if j["kind"] == "test" else ["--six"], judge_declared=True)
        if rc == STOPPED and self.stopping:
            return None, [], True
        if "card" in jobs.phases(j):   # (THE PRICE STEP after every card job: the OVER rows of its call's own selection listed)
            rec = j.get("rec") or {}
            body = body + self.price_step(j, log, tree, mine=set(rec.get("selected") or []), ran=rec.get("ran_rows"),
                                          tip=rec.get("tip"))
        return head, pre + body, False

    def call(self, j, log, tree, spec, args, judge_declared=False):
        """ONE `spec.sh test <SPEC> <args>` of the job: (head, body, exit) - judged by its call RECORD (jobs.test_verdict); the
        record kept in j["rec"] for the caller. `judge_declared` (a test or six job): a red lead main's committed table declares is
        not the job's red when the land gate's own judgement passes it (declared_judged)."""
        p = self.spawn(j, jobs.test_cmd(LEAD, spec, args), log, tree)
        rc = p.wait()
        calls = local.path("calls", spec.lower() + ".jsonl", lead=LEAD)
        try:
            rec = jobs.record_of(open(calls).read().splitlines(), p.pid, j["child"]["since"])
        except OSError:
            rec = None
        logs = call_logs(tree, rec)
        dec = declared_judged(tree, rec) if judge_declared and rc == 1 and rec and rec.get("reds") else None
        head, words = jobs.test_verdict(rc, rec, declared=dec)   # (the RECORD decides; a digest only gives a failed build's line below)
        body = [f"call: {rec['id']} ({calls})"] if rec else []
        if judge_declared and rc == 1 and rec and rec.get("reds") and dec is None:
            body.append("declared reds: lead main's committed SPECS/OPEN_REDS.md could not be read - every red is judged the job's")
        if head == "RED" and rec.get("build_failed"):
            import builddigest
            blogs = [lg for lg in logs + [os.path.join(tree, "build.log")] if os.path.isfile(lg) and ".stamp" not in lg
                     and ".digest" not in lg and (os.path.basename(lg).startswith(("reach-build", "build")) or "card-" in lg)]
            blog = max(blogs, key=os.path.getmtime) if blogs else None
            body.append("build: " + (builddigest.first_error(blog) or "(no error line in the build's digest)" if blog
                                     else "(no build log found)"))
            if blog:
                body.append("build: " + builddigest.line(blog).strip().lstrip("|").strip())
        body += words
        j["rec"] = rec
        return head, body + (red_lines(tree, rec, {r for r, w in (dec or {}).items() if w is None}) if head == "RED" else []), rc

    def build_phase(self, j, log, tree, card_follows):
        """THE BUILD WORKER's PHASE (jobs.build_steps): util.build of the tree (a build job: its --targets; `--fork`: THE FORK
        STEP alone, build-ogre.sh; a tree with no build.ninja: that step and the configure first), the rows' own targets when the card phase runs rows (rows_step), the warm-up only when a card
        row follows, then the tree's code index - (the head of a failed phase or None, its lines)."""
        import util
        fork = j["kind"] == "build" and jobs.build_targets(j["args"]) is None
        new = not fork and not os.path.exists(os.path.join(util.build_dir_of(tree), "build.ninja"))
        flog = os.path.join(tree, "build-ogre.log")
        blog = flog if fork else os.path.join(self.S, "logs", j["id"] + ".build.log")
        rlog = os.path.join(self.S, "logs", j["id"] + ".rows-build.log")
        listing = jobs.rows_listing(j, LEAD, j.get("spec") or "", util.build_dir_of(tree))
        logs = {"fork": flog, "configure": os.path.join(tree, ".configure.log"), "rows": rlog}
        step, body = jobs.build_steps(card_follows, bool(listing), fork, new)[0], []
        while step:
            if step == "fork":
                rc = self.spawn(j, jobs.fork_cmd(util.Paths().scoped, tree), log, os.path.join(tree, "irisgl"), out=flog).wait()
            elif step == "configure":
                rc = self.spawn(j, jobs.configure_cmd(util.Paths().tree_cmd, tree), log, tree).wait()
            elif step == "build":
                # (a build job: its args; a card job with --targets: ONLY those - ruling C1, the engine gate; else the default)
                ct = jobs.card_split(j["args"]).targets if j["kind"] == "card" else []
                tg = j["args"] if j["kind"] == "build" else ["--targets", ",".join(ct)] if ct else []
                rc = self.spawn(j, [sys.executable, "-I", "-B", os.path.abspath(__file__), "build-child", tree, blog, *tg], log,
                                tree).wait()
            elif step == "rows":
                rc, said, rows = self.rows_step(j, log, tree, listing, rlog)
                body += said
                never = jobs.never_listing(j, LEAD, j.get("spec") or "")
                if never and not rc:   # (the full job: the never-selected slice's targets too, on this worker)
                    rc, said, _ = self.rows_step(j, log, tree, never, rlog, tag=".never")
                    body += said
                nv = jobs.rows_verdict(j, rows)   # (a ctest card job whose selection lists zero rows: nothing to run)
                if nv:
                    return nv, body + [f"rows: {os.path.join(self.S, 'logs', j['id'] + '.rows.out')}"]
            elif step == "warm":
                rc = self.spawn(j, jobs.warm_cmd(tree, util.build_dir_of(tree), local.warm_store() or "", j), log, tree).wait()
                body += [f"warm-up: exit {rc} (the call's own warm-up asks again)"] if rc else []
            else:
                rc = self.spawn(j, jobs.index_cmd(LEAD, tree), log, tree).wait()
                body += [f"index: `where.sh {tree} index` exit {rc}"] if rc else []
            nxt, head = jobs.build_turn(step, rc, card_follows, bool(listing), fork, new)
            if head:
                slog = logs.get(step, blog)
                if head == "RED" and step == "configure":
                    return head, ["build: the configure failed", f"build: {slog}"]
                if head == "RED":
                    import builddigest
                    return "RED", [f"build: {builddigest.first_error(slog) or builddigest.line(slog).strip().lstrip('|').strip()}",
                                   f"build: {slog}"]
                return head, [f"build: {slog}"]
            step = None if self.stopping else nxt   # (a stop: the build ended, the rest of the phase is the next run's)
        if not fork:
            self.unused(j)   # (the phase PASSED: a build that changed nothing is no use of the tree)
        return None, [f"build: {blog}"] + body

    def rows_step(self, j, log, tree, listing, blog, as_job=None, tag=""):
        """THE ROWS' OWN TARGETS ON THE BUILD WORKER (FINAL-READ-S3-r2's carry: an on-demand `*_asan` row's target compiled in the
        card phase, or read RED when nothing built it): the listing of what the card phase will run (jobs.rows_listing), then
        `build-rows` of those rows. (rc, [lines], the rows listed | None): a listing that answers nothing is said and the job goes on (the card phase's
        own build asks again); a failed build of the rows' targets is the phase's RED."""
        out = os.path.join(self.S, "logs", j["id"] + tag + ".rows.out")
        rc = self.spawn(j, listing, log, tree, out=out).wait()
        try:
            text = open(out, errors="replace").read()
        except OSError:
            text = ""
        rows = jobs.rows_listed(as_job or j, text, lambda f: open(f, errors="replace").read()) if rc == 0 else None
        if rows is None:
            return 0, [f"rows' targets: the listing answered none (exit {rc}): the card phase's own build asks again"], None
        if not rows:
            return 0, [], rows
        rf = os.path.join(self.S, "logs", j["id"] + tag + ".rows")
        with open(rf, "w") as f:
            f.write("\n".join(rows) + "\n")
        rc = self.spawn(j, [sys.executable, "-I", "-B", os.path.abspath(__file__), "build-rows", tree, blog, rf], log, tree).wait()
        return rc, ([f"rows' targets: {len(rows)} row(s), build exit {rc} ({blog})"] if rc else []), rows

    def price_step(self, j, log, tree, own=None, mine=None, ran=None, secs=None, tip=None, spec=None):
        """THE PRICE STEP after a card job (price_child): [lines] - prices.over_lines of its answer (`mine`: the rows the job
        ran or served, None the full job's every row; `own`: a land job's lane's own rows, the check's call record - then a price
        DECLARED in lead main's committed OPEN_REDS and not reached by the lane's diff is listed DECLARED; an own row over its
        budget is a `WARN price:` line, never a verdict: WORKSPACE-CLEANUP R2); a step that did not answer is said, never a verdict. `ran` (the rows
        THIS JOB RAN: SERVER-UPG-9) are judged on its own run - `secs` {row: seconds} (a card job's junit), else the gate's
        records of its call at `tip` (the call record's) since the job started; None: every row at the table's price. A land
        job's rows it served are judged on `spec`'s tree's own newest record of each (tree_records, prices.tree_prices). Each name with
        no price at its version is said on one UNPRICED line, a declared red (no PASS to price) apart, never judged; a land job reads them from j["price_answer"] (its WARN: Service.land)."""
        import prices
        out = os.path.join(self.S, "logs", j["id"] + ".prices.json")
        rf = os.path.join(self.S, "logs", j["id"] + ".ran.json")
        with open(rf, "w") as f:
            json.dump({"ran": None if ran is None else sorted(ran), "secs": secs, "tip": tip, "since": j.get("started"),
                       "own": None if own is None else sorted(own),
                       "selected": None if mine is None else sorted(mine), "spec": spec}, f)
        rc = self.spawn(j, [sys.executable, "-I", "-B", os.path.abspath(__file__), "price-step", tree, "--ran", rf, out], log,
                        tree).wait()
        try:
            with open(out) as f:
                o = json.load(f)
        except (OSError, ValueError):
            o = {}
        if rc or o.get("over") is None:
            return [f"prices: the price step answered no budget judgement (exit {rc}: {o.get('why') or 'no result'})"]
        unpriced = o.get("unpriced") or {}
        if own is not None:   # (a land job's: the answer kept for its claimed price reds - Service.land, prices.claimed_closes)
            j["price_answer"] = {"over": [tuple(x) for x in o["over"]], "verdicts": o.get("verdicts") or {},
                                 "unpriced": sorted(unpriced), "compiled": [n for n, h in unpriced.items() if h == "compiled"]}
        decl = committed_declared() if own is not None else None
        reds = prices.declared_names(decl) if decl is not None else None
        lines = prices.over_lines([tuple(x) for x in o["over"]], own, mine, reds, o.get("beside"))
        unpriced = {n: "red" if h == "ran" and prices.is_declared(n, reds or ()) else h for n, h in unpriced.items()}
        for how, why in (("red", "a declared red: no PASS to price"),
                         ("ran", "ran with no price fact of its own and no table line at its own record's version"),
                         ("compiled", "compiled in its frames, over its budget on that run - proves nothing"),
                         ("served", "the lane's own, served: no price of this tree's own nor in the table at this tree's version - "
                                    "it must run")):
            names = [n for n, h in sorted(unpriced.items()) if h == how]
            if names:
                lines.append(f"UNPRICED ({why}; never judged): {', '.join(names)}")
        if o.get("compiled"):
            lines.append("COMPILED IN ITS FRAMES (judged at its own run, within its budget - a compile only adds time): "
                         + ", ".join(o["compiled"]))
        if own is not None and decl is None:
            lines.append("declared reds: lead main's committed SPECS/OPEN_REDS.md could not be read - every OVER row of the lane "
                         "is judged its own")
        return lines

    def card(self, j, log):
        """THE CARD JOB: `<cmd>` on the tree's own rig (`rig.sh up --env`, `rig.sh run job-<id> -- <cmd>`, then its own `down` - or
        `release` of a rig it found up); a ctest's RESULT is its junit (the service adds `--output-junit`: Studio's rig_rows.py
        writes one per chunk and merges them), judged by jobs.card_verdict: (head, body, again, the rows its junit names - [] for
        a command that is no ctest)."""
        tree = j["tree"]
        rig = os.path.join(tree, "scripts", "rig.sh")
        env = dict(os.environ, JAH_RIG_USER=str(os.getpid()))
        up = subprocess.run([rig, "up", "--env"], cwd=tree, capture_output=True, text=True, env=env, stdin=subprocess.DEVNULL)
        if up.returncode:
            return f"NO VERDICT: rig.sh up exit {up.returncode}", (up.stderr or up.stdout).strip().splitlines()[-3:], False, set()
        started = "RIG_STARTED=1" in up.stdout
        import util
        cmd = jobs.card_cmd(tree, j, util.build_dir_of(tree))
        junit = jobs.junit_of(cmd, os.path.join(self.S, "logs", j["id"] + ".junit.xml"), tree)   # (a ctest's RESULT, its own file)
        if junit and "--output-junit" not in cmd:
            cmd += ["--output-junit", junit]
        try:
            if junit and os.path.exists(junit):
                os.remove(junit)
            rc = self.spawn(j, cmd, log, tree).wait()
        finally:
            subprocess.run([rig, "down" if started else "release"], cwd=tree, capture_output=True, env=env, stdin=subprocess.DEVNULL)
        cases = junit_cases(junit) if junit else None
        if cases is not None:
            j["junit_run"] = junit_run(cases)   # (the price step's: the rows this job ran, at its own seconds)
        head, body = jobs.card_verdict(rc, cases, bool(junit))
        return head, body, False, {c[0] for c in cases or []}

    def full(self, j, log, tree, spec):
        """THE FULL JOB (a stage's close, the lead's): `queue.sh full-step prep` (the queue tree at the trunk's tips), the build phase, the
        inventory's names (`spec.sh test <SPEC> --inventory --list --names`: the file its stdout names), then jobs.full_plan's
        slices on the card worker - given up between two, so every waiting card job goes first - judged by jobs.full_verdict;
        `full-step end` writes the long record of a complete check. A TERM: re-queued at a slice boundary (its records serve
        what ran)."""
        def step(name, *more):
            out = os.path.join(self.S, "logs", f"{j['id']}.{name}.json")
            rc = self.spawn(j, [queue_sh(), "full-step", name, spec, "--json", out, "--job", j["id"], *more], log, self.S).wait()
            try:
                with open(out) as f:
                    return rc, json.load(f)
            except (OSError, ValueError):
                return rc, {}
        rc, o = step("prep")
        if rc or not o.get("tips"):
            return f"NO VERDICT: the queue tree is not at the trunk's tips ({o.get('why') or 'full-step prep exit %d' % rc})", [], False
        trunk = [f"trunk: {o['tips']['studio'][:12]}"]
        head, pre = self.build_phase(j, log, tree, True)
        if head:
            return head, trunk + pre, False
        names = os.path.join(self.S, "logs", j["id"] + ".inventory.out")
        rc = self.spawn(j, jobs.test_cmd(LEAD, spec, ["--inventory", "--list", "--names"]), log, tree, out=names).wait()
        inv = None
        try:
            f = next((ln.split(" -> ", 1)[1].strip() for ln in open(names, errors="replace") if "--names: every row by name -> " in ln),
                     None)
            inv = jobs.inventory_of(open(f, errors="replace").read()) if f else None
        except OSError:
            pass
        if rc or inv is None:
            return f"NO VERDICT: the inventory's names (`spec.sh test {spec} --inventory --list --names` exit {rc})", trunk + pre, False
        results, ran, tip = [], set(), None
        for name, args in jobs.full_plan(inv):
            if not self.take(j, "card"):
                return None, [], True
            h, _, rc = self.call(j, log, tree, spec, args)
            self.release(j, "card")
            if rc == STOPPED and self.stopping:
                return None, [], True
            rec = j.get("rec") or {}
            results.append((name, h, list(rec.get("reds") or [])))
            ran, tip = ran | set(rec.get("ran_rows") or []), rec.get("tip") or tip
        head, body = jobs.full_verdict(results)
        body = body + self.price_step(j, log, tree, ran=ran, tip=tip)   # (every OVER row listed)
        reds = sorted({r for _, h, rr in results if h == "RED" for r in rr})
        _, eo = step("end", "--tip", o["tips"]["studio"], "--reds", ",".join(reds),
                     "--state", "incomplete" if head.startswith("NO VERDICT") else "complete")
        return head, trunk + ([f"record: {eo['record']}"] if eo.get("record") else []) + pre + body, False

    def land(self, j, log, tree, spec):
        """THE LAND JOB (S2): `queue.sh land-step <step>` in jobs.LAND_STEPS' order, each decided by jobs.land_turn, then `end` (the
        lane back at its tips at submit unless it landed; the landing record). A TERM before `land`: the running step ends at its
        row boundary, `end` puts the lane back, the job is re-queued; from `land` on the job runs to its end. A fault of the
        service: `end` first (the lane back, the door gone), then NO VERDICT (Service.run). Each step runs in the spool (a landing
        drops the lane's tree)."""
        seq = ptree = None

        def step(name, *more):
            out = os.path.join(self.S, "logs", f"{j['id']}.{name}.json")
            # THE STEP IN FLIGHT, IN THE JOB's OWN RECORD (S4: no cycle.json), on disk BEFORE the step's child starts (it reads it)
            j["landing"] = jobs.land_state(j, name, None, tips(tree)["studio"] if name == "land" else None)
            write_atomic(self.S, "running", j["id"] + ".json", json.dumps(j, sort_keys=True))
            rc = self.spawn(j, [queue_sh(), "land-step", name, spec, "--json", out, "--job", j["id"],
                                *(["--seq", str(seq)] if seq else []), *more], log, self.S).wait()
            try:
                with open(out) as f:
                    o = json.load(f)
            except (OSError, ValueError):
                o = {}
            # the door and the working record the step returned (no door file, no record.json), kept in the record
            j["landing"] = dict(jobs.land_state(j, None, o), seq=o.get("seq") or seq, spec=spec, tree=tree)
            write_atomic(self.S, "running", j["id"] + ".json", json.dumps(j, sort_keys=True))
            return rc, o

        def requeue():
            if seq:
                step("end", "--state", "none", "--why", "the service stopped: re-queued")
            j.pop("seq", None)
            return None, [], True

        def end(head, body, state, o):
            nonlocal seq
            eo = step("end", "--state", state or "none", "--why", head)[1] if seq else {}
            seq = None
            lines = [f"landing {j['seq']}: {eo['record']}"] if eo.get("record") else [f"seq {j['seq']}"] if j.get("seq") else []
            lines += body + j.pop("said", []) + ([eo["restored"]] if eo.get("restored") else [])
            return head, lines + (red_lines(tree, o.get("rec")) if head == "RED" else []), False
        fixes = jobs.fixes_of(j["args"])
        try:
            for name in jobs.LAND_STEPS:
                if self.stopping and jobs.LAND_STEPS.index(name) < jobs.LAND_STEPS.index("land"):
                    return requeue()
                if name == "land":   # THE INTENT before the branches move: a restart reconciles from the trunk (Service.reconcile)
                    j["intent"] = {"seq": seq, "ptree": ptree, "trunk_before": tips(ptree)["studio"], "lane_tip": tips(tree)["studio"]}
                    write_atomic(self.S, "running", j["id"] + ".json", json.dumps(j, sort_keys=True))
                w = jobs.LAND_WORKER.get(name)   # (SPLIT THE HOLD: the step's own worker, beside THE LANDING)
                if name in jobs.TRUNK_STEPS:   # (THE TRUNK TREE held for the step, granted only when no job runs there: jobs.pick)
                    j["trunk_step"] = name
                if w and not self.take(j, w):   # (from `land` on the job runs to its end: a stop at the warm-up's turn runs it
                    if name != "warm":          # without its worker - never under the owner's instance)
                        return requeue()
                    held = self.warm_held(ptree)
                    if held:
                        return end("PASS", [f"LANDED at {tips(ptree)['studio'][:12]}", held], "landed", {})
                held, ptip, tip = self.trunk_held(tree, j.get("ptree")) if name in jobs.TRUNK_GUARDED else (None, None, None)
                moved = jobs.trunk_guard(name, held, ptip, tip)
                if moved:   # (THE TRUNK UNMOVED before a long step, its worker just granted: given back, the lane put back)
                    self.release(j, w)
                    return end(moved, [], None, {})
                rc, o = step(name, *(["--fixes", str(fixes)] if name == "dry-run" and fixes is not None else []))
                if name == "code-whole" and rc == 0 and not self.stopping:
                    # THE CHECK's ROWS' OWN TARGETS ON THE BUILD WORKER, still held (S4: an on-demand `*_asan` row of the check
                    # built here, never in its card phase); a failure is the check's own build's to say again
                    as_check = dict(j, kind="test", args=[])
                    _, said, _ = self.rows_step(j, log, tree, jobs.rows_listing(as_check, LEAD, spec),
                                             os.path.join(self.S, "logs", j["id"] + ".rows-build.log"), as_check)
                    j.setdefault("said", []).extend(said)
                if w:
                    self.release(j, w)
                if j.pop("trunk_step", None):
                    self.record(j)
                if name == "dry-run" and o.get("seq"):
                    seq = j["seq"] = o["seq"]
                    ptree = o.get("ptree")
                    if ptree:
                        j["ptree"] = canon(ptree)
                if rc == STOPPED and self.stopping:
                    return requeue()
                head, body, state = jobs.land_turn(name, rc, o)
                if head is None and name == "check":
                    # THE PRICE STEP after the check (TEST-COST-1 call 5): a row the lane ADDED or whose own files it CHANGED
                    # (the check's call record `own`) over its budget, or with no price at its version, is a `WARN price:` line -
                    # THE PRICE IS A WARN, NEVER A LANDING's RED (WORKSPACE-CLEANUP R2: judged at a stage's close, the full job)
                    rec = o.get("rec") or {}
                    own, unknown = rec.get("own"), []
                    if own is None:   # (no `own`: lane_reach could not read the lane's rows - never quiet: SERVER-UPG-4's read)
                        own = rec.get("selected") or []
                        unknown = ["prices: the check's call record names no `own` (the lane's added and changed rows could not "
                                   "be read) - every row the check selected is judged the lane's own"]
                    said = self.price_step(j, log, tree, set(own), set(rec.get("selected") or []), ran=rec.get("ran_rows"),
                                                tip=rec.get("tip"), spec=spec)
                    said += unknown
                    # THE CLAIMED PRICE REDS (REDS-SYSTEM-1 stage 3 walk 5): the claims the check OWED to this step, judged on its
                    # answer, moved into the landing record's maps (the `end` step reads the record from this job's spool record)
                    import prices
                    W = (j.get("landing") or {}).get("record") or {}
                    owed = W.get("reds_claim_owed") or {}
                    A, ran = j.pop("price_answer", None) or {}, rec.get("ran_rows")   # (ran only, never served: the lead's record)
                    pc, pr = prices.claimed_closes(owed, A.get("over"), None if ran is None else set(ran), A.get("verdicts"),
                                                   A.get("unpriced"))
                    # AN OWN ROW WITH NO PRICE AT ITS VERSION (SERVER-UPG-9): said, never a verdict (R2)
                    slow = set(A.get("compiled") or ())
                    said += [f"WARN price: {n} unpriced" + (" (compiled in its frames, over its budget)" if n in slow else "")
                             for n in A.get("unpriced") or () if n.split("::", 1)[0] in set(own)]
                    if pc or pr:
                        W.setdefault("reds_closed", {}).update(pc)
                        W.setdefault("reds_claimed_red", {}).update(pr)
                        for c in list(pc) + list(pr):
                            owed.pop(c)
                        if not owed:
                            W.pop("reds_claim_owed")
                    if pr:
                        head, body, state = (f"{jobs.CLAIM_REFUSED} (REDS-SYSTEM-1 C2) - "
                                             + "; ".join(f"{c}: {w}" for c, w in sorted(pr.items()))
                                             + f" (fix it, or `spec.sh claim {spec} --drop <red>`)", said, "back")
                    else:
                        j.setdefault("said", []).extend(said)
                if head is None and name in jobs.EARLY:   # THE JUDGEMENT COPIED FORWARD, no worker held (SERVER-UPG-8 (1))
                    head, body, state = jobs.early_turn(name, *self.early(j, log, tree, spec, name))
                if head is None:
                    continue
                return end(head, body, state, o)
            return "NO VERDICT: the land steps ended with no verdict", [], False
        except Exception:
            if seq:   # (a landing cut by a fault of the service: its lane back, its door gone, before the NO VERDICT)
                step("end", "--state", "none", "--why", "the service failed")
            raise

    def early(self, j, log, tree, spec, name):
        """THE FACTS OF THE JUDGEMENT COPIED FORWARD after the land step `name` (jobs.EARLY; SERVER-UPG-8 (1)) - (exit, facts) for
        jobs.early_turn, each a verb's RESULT (its exit, its --json, its stdout), run in the spool with no worker held."""
        out = os.path.join(self.S, "logs", f"{j['id']}.early-{name}.out")
        spec_sh = os.path.join(LEAD, "scripts", "lead", "spec.sh")
        if name == "dry-run":   # (the rebase's own refusals, before the build worker it waits for: never a replay - land.py:1152)
            return self.spawn(j, [spec_sh, "rebase", spec, "--dry-run"], log, self.S, out=out).wait(), {"log": out}
        # (the rebase)
        if tips(tree) == j["tips"]:   # (the lane already held the trunk: the dry-run judged this very tip)
            return 0, {"moved": False}
        jf = os.path.join(self.S, "logs", f"{j['id']}.early-rebase.json")
        rc = self.spawn(j, [spec_sh, "land", spec, "--dry-run", "--json", jf], log, self.S, out=out).wait()
        try:
            with open(jf) as f:
                res = json.load(f)
        except (OSError, ValueError):
            res = None
        return rc, dict(res if isinstance(res, dict) else {}, moved=True, result=isinstance(res, dict), log=out)

    def trunk_held(self, tree, ptree):
        """(the trunk's tip is under the lane's tip - None: unknown, the trunk's tip, the lane's tip) - jobs.trunk_guard's facts"""
        if not ptree or not os.path.isdir(ptree):
            return None, None, None
        p, t = tips(ptree)["studio"], tips(tree)["studio"]
        if not p or not t:
            return None, p, t
        rc = subprocess.run(["git", "-C", tree, "merge-base", "--is-ancestor", p, t], capture_output=True,
                            stdin=subprocess.DEVNULL).returncode
        return {0: True, 1: False}.get(rc), p, t


def junit_cases(path):
    """[(row, status, message, seconds)] of a ctest --output-junit file (seconds: its `time`, None unread); None when it is
    missing or unreadable (no result)"""
    import xml.etree.ElementTree as ET
    try:
        root = ET.parse(path).getroot()
    except (OSError, ET.ParseError):
        return None
    out = []
    for tc in root.iter("testcase"):
        f = tc.find("failure")
        try:
            s = float(tc.get("time"))
        except (TypeError, ValueError):
            s = None
        out.append((tc.get("name"), tc.get("status") or "", f.get("message", "") if f is not None else "", s))
    return out


def junit_run(cases):
    """THE ROWS A CARD JOB RAN, its own run's seconds (SERVER-UPG-9): {row: seconds | None} of its junit `cases` (junit_cases) -
    each row ctest RAN (status `run`: passed, or `fail`), its seconds when it PASSED (a price is a PASS's - prices.fact_seconds),
    else None (ran, no price of its own: never judged at another run's)"""
    return {c[0]: (c[3] if c[1] == "run" and len(c) > 3 else None) for c in cases or [] if c[1] in ("run", "fail")}


def committed_declared():
    """lead main's COMMITTED SPECS/OPEN_REDS.md as reds.declared reads it (gate.committed: `git archive` of lead main, never the
    working copy), or None when it cannot be read - the one reader of the declared reds here (declared_judged, the price step)"""
    import gate
    import reds
    with gate.committed(LEAD) as r:
        return reds.declared(r) if r else None


def declared_judged(tree, rec):
    """{red: None | why} - each red of the call record `rec` DECLARED in lead main's COMMITTED SPECS/OPEN_REDS.md (the land gate's
    own reader: gate.committed - `git archive` of lead main, never the working copy; reds.declared - the one table by exact name),
    judged by THE LAND GATE's OWN judgement (gate.judge_declared: a banded row inside its band at the record it ran red in, the
    tree's tip or the one it was served red from): None passes, a why is the member's own red. None when lead main cannot be
    read (the lead's ruling on FINAL-READ-a601cd083 point 1: never a second, name-only copy). OWN-ROW BY LAW, NOT BY TOUCH
    (WORKSPACE-CLEANUP R4, the land gate's gate.judge_record): a red of a row the lane ADDED (the record's `own` less its
    `own_changed`; a batch's whole `own`, its own_changed empty) is never handed to the judgement - declared or not, it is the
    job's red (SPECS/REDS_SYSTEM_1_SPEC.md C4, the owner's: never a lane's own red carried through); a red of a row the lane
    only CHANGED (`own_changed`) is judged as any declared red (jobs.test_verdict says `WARN own-by-touch` for it, for the
    final read to rule whether the row's law changed). A DIRTY --code call writes no run record (#182): its
    record's `ran_reds` {row: {verdict, laws}} (the lead's spec.ran_reds: the rows it RAN red) is handed to gate.judge_declared
    as `ran`, the record it judges - only when the record carries it (inert before the lead's half)."""
    import gate
    import util
    decl = committed_declared()
    if decl is None:
        return None
    P, tip, out = util.Paths(), tips(tree)["studio"], {}
    added = set(rec.get("own") or ()) - set(rec.get("own_changed") or ())
    for red in rec.get("reds") or []:
        if red in decl and red not in added:
            ran = (rec.get("ran_reds") or {}).get(red)   # (a DIRTY --code call's own result of a row it ran: no run record)
            ok, line = gate.judge_declared(P, red, decl, tree, tip, (rec.get("sreds") or {}).get(red),
                                           **({"ran": ran} if ran is not None else {}))
            out[red] = None if ok else line.strip()
    return out


def red_lines(tree, rec, skip=()):
    """A RED call's rows: `<row>: <its first FAIL line>` (served red: said) and the log it is in - from the call's own logs; the
    rows of `skip` (declared: their line is the verdict's) left out."""
    out, logs = [], call_logs(tree, rec)
    for row in [r for r in (rec or {}).get("reds") or [] if r not in skip]:
        line, where_ = None, None
        for lg in logs:
            try:
                line = jobs.first_fail(open(lg, errors="replace").read().splitlines(), row)
            except OSError:
                line = None
            if line:
                where_ = lg
                break
        sr = (rec.get("sreds") or {}).get(row)
        out.append(f"{row}: {line or '(no FAIL line in the call logs)'}" + (f" (served red from {sr})" if sr else "")
                   + (f" - {where_}" if where_ else ""))
    return out


def listed_specs():
    d = local.path("specs", lead=LEAD)
    out = []
    for f in sorted(os.listdir(d)) if os.path.isdir(d) else []:
        if not f.endswith(".json"):
            continue
        try:
            r = json.load(open(os.path.join(d, f)))
        except (OSError, ValueError):
            continue
        if isinstance(r, dict) and r.get("spec") and not r.get("landed") and not r.get("dropped") \
                and r.get("state") not in ("merged", "landed", "parked"):
            out.append(r)
    return out


def call_logs(tree, rec):
    """the ctest and build logs of the call `rec` names: its spec-logs folders between its id's stamp and its record's `at`"""
    if not rec:
        return []
    root = os.path.join(tree, "build-linux", "spec-logs")
    t0 = str(rec["id"]).rsplit("-", 1)[0]
    t1 = str(rec.get("at") or "").replace(":", "")
    out = []
    names = [n for n in os.listdir(root) if os.path.isdir(os.path.join(root, n)) or n.endswith(".log")] if os.path.isdir(root) else []
    for d in jobs.call_dirs(names, t0, t1):
        p = os.path.join(root, d)
        out += sorted(os.path.join(p, f) for f in os.listdir(p) if f.endswith(".log")) if os.path.isdir(p) else [p]
    return out


def usage():
    print(__doc__.split("\n\n")[2] if __doc__.count("\n\n") > 2 else __doc__, file=sys.stderr)
    return 64


VERBS = {"submit": submit, "wait": wait, "result": result, "status": status, "cancel": cancel, "install": install,
         "build-run": build_run, "build-child": build_child, "build-rows": build_rows, "price-step": price_child, "retry": retry, "report": report,
         "revert": lambda argv: queue_verb("revert", argv)}


def main(argv):
    if argv[:1] == ["serve"]:
        return Service(spool()).serve()
    if argv[:1] in (["-h"], ["--help"]):   # (the agents' usage: job.sh --help)
        print(__doc__)
        return 0
    if not argv or argv[0] not in VERBS:
        return usage()
    return VERBS[argv[0]](argv[1:])


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
