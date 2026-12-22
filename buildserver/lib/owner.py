"""owner.py - THE OWNER's `:0` INSTANCE, the ONE reader (O1; the lead's ruling 2026-12-01): the build server (lib/jobd.py) asks
here. While it lives no card work starts (BUILD-SERVER-1 S1) and nothing is built in the tree it runs from (CLAUDE.md THE
PROTECTIONS; jobs.owner_refusal, jobs.pick). It is read, never signalled."""
import os

OWNER_NAME = "Jahshaka"
BUILD_DIR = "/build-linux/"   # (a tree's one build dir: a binary under it is that tree's, util.build_dir_of)


def owner_running(pid_file):
    """The owner's instance, or None: (why it is held to live, its pid, {the trees its processes run from}). It is the pid the lead
    recorded at its launch (`pid_file`, <local>/queue/owner.pid: `<pid> <its start time, /proc/<pid>/stat field 22>`, both - a
    bare pid is any later process's, no record), and every process NAMED Jahshaka whose environment holds DISPLAY=:0. A record
    whose process is gone is removed; one that has ended and is not reaped yet (state Z: its end already woke the scheduler) is gone. A tree is a process's own binary's (/proc/<pid>/exe under <tree>/build-linux; replaced
    since, the kernel still names its path); a process whose binary is in no build dir names none. /proc through JAH_PROC_ROOT
    (a toy's own: no toy reads the box)."""
    pr = os.environ.get("JAH_PROC_ROOT") or "/proc"
    found = []   # (why, pid)
    try:
        with open(pid_file) as f:
            w = f.read().split()
    except OSError:
        w = []
    if len(w) == 2 and w[0].isdigit():
        try:
            with open(os.path.join(pr, w[0], "stat")) as f:
                st = f.read().rsplit(") ", 1)[1].split()
            start = None if st[0] == "Z" else st[19]
        except (OSError, IndexError):
            start = None
        if start == w[1]:
            found.append((f"the owner's instance, pid {w[0]} (queue/owner.pid), is alive", w[0]))
        else:
            try:
                os.remove(pid_file)
            except OSError:   # (removed by hand since)
                pass
    for d in sorted(os.listdir(pr)) if os.path.isdir(pr) else []:
        try:
            if not d.isdigit():
                continue
            with open(os.path.join(pr, d, "comm")) as f:
                if f.read().strip() != OWNER_NAME:
                    continue
            with open(os.path.join(pr, d, "environ"), "rb") as f:
                env = f.read().split(b"\0")
        except OSError:
            continue
        if any(e == b"DISPLAY=:0" or e.startswith(b"DISPLAY=:0.") for e in env):
            found.append((f"a process named {OWNER_NAME} (pid {d}) runs on DISPLAY=:0", d))
    if not found:
        return None
    trees = set()
    for _, pid in found:
        try:
            exe = os.readlink(os.path.join(pr, pid, "exe"))
        except OSError:   # (it ended since)
            continue
        if BUILD_DIR in exe:
            trees.add(exe[:exe.rindex(BUILD_DIR)])
    return found[0][0], int(found[0][1]), trees
