"""owner.py - THE OWNER's `:0` INSTANCE, the ONE reader (O1; the lead's ruling 2026-12-01): the build server (lib/jobd.py) asks
here - no card work starts while it lives (BUILD-SERVER-1 S1; its one reader since the window left the lead's queue.py)."""
import os

OWNER_NAME = "Jahshaka"


def owner_running(pid_file):
    """Why the owner's instance runs, or None: the pid the lead recorded at its launch (`pid_file`, <local>/queue/owner.pid:
    `<pid> [<its start time, /proc/<pid>/stat field 22>]`) alive, OR any process NAMED Jahshaka whose environment holds
    DISPLAY=:0 (a read by name, never a kill). /proc through JAH_PROC_ROOT (a toy's own: no toy reads the box)."""
    pr = os.environ.get("JAH_PROC_ROOT") or "/proc"
    try:
        w = open(pid_file).read().split()
    except OSError:
        w = []
    if w and w[0].isdigit() and os.path.isdir(os.path.join(pr, w[0])):
        try:
            start = open(os.path.join(pr, w[0], "stat")).read().rsplit(") ", 1)[1].split()[19]
        except (OSError, IndexError):
            start = None
        if len(w) < 2 or start == w[1]:
            return f"the owner's instance, pid {w[0]} (queue/owner.pid), is alive"
    for d in sorted(os.listdir(pr)) if os.path.isdir(pr) else []:
        try:
            if not d.isdigit() or open(os.path.join(pr, d, "comm")).read().strip() != OWNER_NAME:
                continue
            env = open(os.path.join(pr, d, "environ"), "rb").read().split(b"\0")
        except OSError:
            continue
        if any(e == b"DISPLAY=:0" or e.startswith(b"DISPLAY=:0.") for e in env):
            return f"a process named {OWNER_NAME} (pid {d}) runs on DISPLAY=:0"
    return None
