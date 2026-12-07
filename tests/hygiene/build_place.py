#!/usr/bin/env python3
# source.build_place (BUILD-PLACE-1; URGENT #66: two ninjas in one build dir lose its .ninja_deps - "ninja: error: failed
# recompaction", 21 of 150 rounds, spikes/urgent-66/race-1.txt; the owner's two-build limit, PROCESS § 3 box (5)) - EVERY BUILD
# A SCRIPT OF OURS STARTS RUNS UNDER THE BUILD SERVER's `build-run`: `buildserver/job.sh build-run <tree> [--build <dir>] --
# <the build>` (this repo's server, RULINGS 20: one ninja a build dir, the box's measured width appended). A build started bare
# runs beside another build of the same dir unasked, at no measured width.
#
# WHAT IT COUNTS, exactly (every *.sh and *.py under scripts/ and irisgl/scripts/):
#   a shell COMMAND (shlex with punctuation: split at ; && || | & ( ) and the keywords; leading VAR=value, env, nice -n N,
#   ionice -c N, exec, command, time skipped; heredoc bodies and comments not read) or a python call's LIST LITERAL of string
#   words (ast: the words skipped the same way) whose program is `cmake` with `--build`, or `ninja` - except ninja's read-only
#   forms (`-n`, `-t` deps/query/inputs/targets/commands/graph/browse/compdb/missingdeps/rules/msvc). A routed build's program
#   is buildserver/job.sh (or the script's own `slot` helper): its build command is an ARGUMENT, never counted.
# THE PLACE IS FOR A BUILD DIR ANOTHER PROCESS CAN SHARE (the lead's ruling 27 (c)): a tree's build-linux, a sanitizer's, the
# fork's - what two calls can both build. A toy's PRIVATE scratch build (a dir it made in its own temp, which nothing else
# knows) shares nothing and needs no place: not counted, so the census reads scripts/ and irisgl/scripts/ only. The 14 such
# under tests/hygiene (FINAL-READ-641a4a2b9.md R2), each its toy's own temp dir: built_from_heals.py:58,65,69,208,221,242,
# 265,272,274,277; gate_scope_rules.py:410,476; display_guard.sh:147; display_guard_linked.py:80.
# NOT CAUGHT (the residual): a build whose program word is a variable (`"$NINJA" -C ...`, a python list starting with a name),
# a build assembled as a string and passed to `sh -c` outside a slot, a build in a file of another type. 0 such at this commit.
# FIRST, THE NEGATIVE CONTROL: a fixture of every shape - bare builds (counted: the control reads ABOVE zero) beside the routed,
# documented and read-only forms (not counted) - must count exactly the bare ones.
#
# argv: <studio source root>
import ast
import os
import re
import shlex
import sys

WRAP = {"env", "nice", "ionice", "exec", "command", "time", "nohup"}
WRAP_ARG = {"-n", "-c"}   # (nice -n N, ionice -c N: the flag's value is the next word)
KEYWORDS = {"then", "do", "else", "elif", "if", "while", "until", "!", "{", "}", "in"}
READ_TOOLS = {"deps", "query", "inputs", "targets", "commands", "graph", "browse", "compdb", "missingdeps", "rules", "msvc"}
HEREDOC = re.compile(r"(?<!<)<<(?!<)-?\s*(['\"]?)([A-Za-z_]\w*)\1")   # (not <<<; an arithmetic shift: no `((` before it)
SEPS = {";", "&&", "||", "|", "&", "(", ")", ";;", "|&", "\n"}


def is_build(words):
    """a command's words (strings): True when its program, past the wrappers, starts a build"""
    i = 0
    while i < len(words):
        w = words[i]
        if "=" in w and not w.startswith("-") and w.split("=", 1)[0].isidentifier():
            i += 1
            continue
        if os.path.basename(w) in WRAP:
            i += 1
            while i < len(words) and words[i].startswith("-"):
                i += 2 if words[i] in WRAP_ARG else 1
            continue
        break
    if i >= len(words):
        return False
    prog, rest = os.path.basename(words[i]), words[i + 1:]
    if prog == "cmake":
        return "--build" in rest
    if prog == "ninja":
        if "-n" in rest:
            return False
        if "-t" in rest:
            k = rest.index("-t")
            return k + 1 >= len(rest) or rest[k + 1] not in READ_TOOLS
        return True
    return False


def shell_sites(text):
    """[(line, the command)] of the bare builds in a shell script"""
    lines, out, skip, buf, start = text.split("\n"), [], None, "", 0
    for n, line in enumerate(lines, 1):
        if skip is not None:   # (a heredoc's body is text, never a command)
            if line.strip() == skip:
                skip = None
            continue
        if not buf:
            start = n
        if line.rstrip().endswith("\\"):
            buf += line.rstrip()[:-1] + " "
            continue
        buf += line
        stmt, buf = buf, ""
        m = HEREDOC.search(stmt)
        if m and "((" not in stmt[:m.start()]:
            skip = m.group(2)
        try:
            lx = shlex.shlex(stmt, posix=True, punctuation_chars=True)
            lx.whitespace_split = True
            lx.commenters = "#"
            toks = list(lx)
        except ValueError:   # (an open quote across lines: a string, never a command we can read - the residual)
            continue
        cmd = []
        for t in toks + [";"]:
            if t in SEPS or set(t) <= set(";&|()<>"):
                if cmd and is_build(cmd):
                    out.append((start, " ".join(cmd)))
                cmd = []
            elif not cmd and t in KEYWORDS:
                continue
            else:
                cmd.append(t)
    return out


def python_sites(text):
    """[(line, the command)] of the bare builds in a python file: a call's first list or tuple literal of words"""
    out = []
    for node in ast.walk(ast.parse(text)):
        if not isinstance(node, ast.Call) or not node.args or not isinstance(node.args[0], (ast.List, ast.Tuple)):
            continue
        words = []
        for e in node.args[0].elts:
            if isinstance(e, ast.Constant) and isinstance(e.value, str):
                words.append(e.value)
            else:
                words.append("<expr>")
        if words and words[0] != "<expr>" and is_build(words):
            out.append((node.lineno, " ".join(words)))
    return out


def census(root):
    sites = []
    for sub in ("scripts", os.path.join("irisgl", "scripts")):
        for d, _, fs in os.walk(os.path.join(root, sub)):
            for f in sorted(fs):
                p = os.path.join(d, f)
                if f.endswith(".sh"):
                    found = shell_sites(open(p, errors="replace").read())
                elif f.endswith(".py"):
                    found = python_sites(open(p, errors="replace").read())
                else:
                    continue
                sites += [(os.path.relpath(p, root), n, c) for n, c in found]
    return sorted(sites)


CONTROL_SH = r'''#!/bin/bash
cmake --build "$B" -j4
nice -n 19 ionice -c 3 cmake --build "$B" --target x
X=1 ninja -C "$B" all && echo built
if true; then ninja -C "$B" -t cleandead > /dev/null; fi
# cmake --build "$B"   (a comment)
echo "run: cmake --build $B"
cat <<'EOF'
cmake --build build-linux
EOF
ninja -C "$B" -t deps
ninja -n -C "$B"
cmake -S . -B "$B"
bash "$JOB" build-run "$T" --build "$B" -- cmake --build "$B"
slot --build "$B" -- nice -n 19 cmake --build "$B" --target y
bash "$JOB" build-run "$T" --build "$B" -- bash -c 'cmake --build "$0" "$@" && ninja -C "$0" -t cleandead' "$B"
'''
CONTROL_PY = r'''
import subprocess
subprocess.run(["nice", "-n", "19", "ninja", "-C", bd, *tg])
subprocess.run(["cmake", "--build", bd])
subprocess.run(["ninja", "-C", bd, "-t", "deps"])
subprocess.run(["bash", slot(), "build-run", tree, "--build", bd, "--", "ninja", "-C", bd])
print("build it: cmake --build x")
'''


def main():
    root = sys.argv[1]
    want_sh = [2, 3, 4, 5]
    got_sh = [n for n, _ in shell_sites(CONTROL_SH)]
    want_py = [3, 4]
    got_py = [n for n, _ in python_sites(CONTROL_PY)]
    if got_sh != want_sh or got_py != want_py:
        print(f"FAIL: the negative control - shell lines {got_sh} (want {want_sh}), python lines {got_py} (want {want_py})")
        print("source.build_place: FAILED (1)")
        sys.stdout.flush()
        sys.exit(1)
    print(f"ok   the negative control: {len(got_sh) + len(got_py)} bare builds counted (shell lines {got_sh}, python lines "
          f"{got_py}); the routed, documented, commented, heredoc and read-only forms not")
    sites = census(root)
    for f, n, c in sites:
        print(f"  BARE BUILD {f}:{n}: {c[:160]}")
    print(f"the census: {len(sites)} build site(s) in scripts/ and irisgl/scripts/ not under the build server's build-run (the law: 0)")
    print("source.build_place: " + ("PASSED" if not sites else f"FAILED ({len(sites)})"))
    sys.stdout.flush()
    sys.exit(1 if sites else 0)


if __name__ == "__main__":
    main()
