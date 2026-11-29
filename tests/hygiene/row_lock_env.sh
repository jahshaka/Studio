#!/bin/bash
# tooling.row_lock_env - A ROW AND A HOLD's COMMAND CARRY NO CALL's IDENTITY OF THE LOCK (CARD-QUEUE-1 M1, the second engineer's
# review: the lead's spec.sh test once put its call's place, JAH_GPU_PLACE, into every row's environment and the lock's own rows
# went RED - their toys' holds took the call's place). The JAH_GPU_* variables a hold's command and a row may see are the ones
# scripts/gpu-exclusive.sh's header names on its line "A HOLD's COMMAND SEES:" (the one list); any other - the call's place
# JAH_GPU_PLACE, the caller JAH_GPU_CALLER, a toy's allowance - is a leak:
#   (1) this row's own environment (run by ctest under whatever tool runs it: a lead tool's gate, rig.sh run, a hand ctest);
#   (2) the command of a hold on a PRIVATE lock started with JAH_GPU_PLACE and JAH_GPU_CALLER set: it sees neither (the lock
#       reads them for its own hold and drops them before its command).
# usage: row_lock_env.sh <the tree's scripts/gpu-exclusive.sh>
set -u
LOCKSH=${1:?gpu-exclusive.sh}
fails=0
want() { if [ "$1" = 1 ]; then echo "  ok   $2"; else echo "  FAIL $2"; fails=$((fails + 1)); fi; }
allowed=$(sed -n "s/^# A HOLD's COMMAND SEES: //p" "$LOCKSH" | tr -d ',;.')
leaks() {   # the JAH_GPU_* names of an `env` listing on stdin that the list does not name
    local v l=""
    for v in $(sed -n 's/^\(JAH_GPU_[A-Z_]*\)=.*/\1/p'); do case " $allowed " in *" $v "*) ;; *) l="$l $v" ;; esac; done
    echo "${l# }"
}
want "$([ -n "$allowed" ] && echo 1)" "the lock names what a hold's command sees: '$allowed'"
own=$(env | leaks)
want "$([ -z "$own" ] && echo 1)" "(1) this row's environment carries no other JAH_GPU_* variable (${own:-none})"
T=$(mktemp -d "${TMPDIR:-/tmp}/row-lock-env.XXXXXX"); trap 'rm -rf "$T"' EXIT
sleep 300 & SP=$!   # (a live process for the toy's place key: a dead one's place is removed at once)
st=$(sed 's/.*) //' "/proc/$SP/stat" | cut -d' ' -f20)
cmd=$(env -u JAH_GPU_LOCK_HELD -u DISPLAY JAH_GPU_LOCK="$T/lock" JAH_GPU_PLACE="place:$SP-$st" JAH_GPU_CALLER=$$ "$LOCKSH" --label E env | leaks)
kill "$SP" 2> /dev/null
want "$([ -z "$cmd" ] && echo 1)" "(2) a hold started with the call's place and caller: its command sees neither (${cmd:-none})"
# (3) THE TWO DOORS GIVE ONE ENVIRONMENT (COLD-BOOT-1's feature end, 2026-11-22: under spec.sh test every row ran with NO shared
# driver cache - the rows run under util.CardLock's hold, JAH_GPU_LOCK_HELD=1, and the lock returned on its nested paths before it
# exported __GL_SHADER_DISK_CACHE_PATH; shadercache.seed_boot.twin REFUSED "no warm driver cache"): a hold's command sees the same
# driver cache path and size, and the same VR default, through the lock's own door (rig.sh run), under a holder (the CardLock
# door: the scope's path) and nested inside a hold (JAH_GPU_HOLD set: the exec path)
seen() { env -u __GL_SHADER_DISK_CACHE_PATH -u __GL_SHADER_DISK_CACHE_SIZE -u JAHSHAKA_VR -u DISPLAY "$@" "$LOCKSH" --label E \
             sh -c 'echo "${__GL_SHADER_DISK_CACHE_PATH:-unset} ${__GL_SHADER_DISK_CACHE_SIZE:-unset} ${JAHSHAKA_VR:-unset}"'; }
own=$(seen -u JAH_GPU_LOCK_HELD JAH_GPU_LOCK="$T/lock" JAH_GPU_NO_SCOPE=1)
held=$(seen JAH_GPU_LOCK="$T/lock" JAH_GPU_LOCK_HELD=1 JAH_GPU_NO_SCOPE=1)
nest=$(seen JAH_GPU_LOCK="$T/lock" JAH_GPU_LOCK_HELD=1 JAH_GPU_HOLD=jahgpu-toy)
want "$(case "$own" in *unset*) ;; *) [ "$own" = "$held" ] && [ "$own" = "$nest" ] && echo 1 ;; esac)" \
     "(3) the two doors give a hold's command one environment: its own door '$own', under a holder '$held', nested '$nest'"
# (4) NO HOLD's COMMAND REACHES A DEBUGINFOD SERVER (RIG-DEBUGINFOD-1, URGENT #233: the box's login shells set DEBUGINFOD_URLS and
# nsys under a card hold fetched 41 symbol files through it): started with the variable set, a hold's command sees it UNSET through
# all three doors (rig.sh run's own `env -u` needs a live display this row has not; it passes through this same lock)
dbg() { env "$@" DEBUGINFOD_URLS=https://debuginfod.invalid "$LOCKSH" --label E sh -c 'echo "${DEBUGINFOD_URLS-unset}"'; }
d_own=$(dbg -u JAH_GPU_LOCK_HELD -u DISPLAY JAH_GPU_LOCK="$T/lock" JAH_GPU_NO_SCOPE=1)
d_held=$(dbg -u DISPLAY JAH_GPU_LOCK="$T/lock" JAH_GPU_LOCK_HELD=1 JAH_GPU_NO_SCOPE=1)
d_nest=$(dbg -u DISPLAY JAH_GPU_LOCK="$T/lock" JAH_GPU_LOCK_HELD=1 JAH_GPU_HOLD=jahgpu-toy)
want "$([ "$d_own $d_held $d_nest" = "unset unset unset" ] && echo 1)" \
     "(4) a hold started with DEBUGINFOD_URLS set: its command sees it unset through each door ('$d_own' '$d_held' '$d_nest')"
# (5) NO HOLD's COMMAND REACHES THE USER's XR RUNTIME (URGENT #236: a test woke the user-level Monado, socket-activated at
# $XDG_RUNTIME_DIR/monado_comp_ipc, and its compositor opened a window on the owner's display). Started with a FAKE user runtime
# dir ($T/user) as its XDG_RUNTIME_DIR, through each door a hold's command: (a) carries that path in NO variable; (b) meets at
# its own $XDG_RUNTIME_DIR/monado_comp_ipc the hold's runtime - this toy's fake monado-service, socket-activated, which answers
# its pid, the XDG_RUNTIME_DIR and HOME it was started with and its compositor - and that pid is the one the hold recorded
# (JAH_XR_RUNTIME_PID); XR_RUNTIME_JSON is the manifest named; (c) after the hold the runtime's pid is gone and its dir removed.
# THE CONTROL: the probe run bare (no lock) reads the fake user path in its environment - the detector reads non-zero.
mkdir -p "$T/bin" "$T/user" && chmod 700 "$T/user"
cat > "$T/bin/monado-service" << 'PY'
#!/usr/bin/env python3
import os, signal, socket
c, _ = socket.socket(fileno=3).accept()   # LISTEN_FDS=1: the activator's listening socket
e = os.environ.get
c.sendall(("%d %s %s %s\n" % (os.getpid(), e("XDG_RUNTIME_DIR", "unset"), e("HOME", "unset"), e("XRT_COMPOSITOR_NULL", "unset"))).encode())
c.close()
signal.pause()
PY
chmod +x "$T/bin/monado-service"
cat > "$T/probe.py" << 'PY'
import os, socket, sys
user, x = sys.argv[1], os.environ.get("XDG_RUNTIME_DIR", "")
leak = ",".join(sorted(k for k, v in os.environ.items() if user in v)) or "none"
ans = ["-"] * 4
p = os.path.join(x, "monado_comp_ipc")
if x != user and os.path.exists(p):
    s = socket.socket(socket.AF_UNIX)
    s.connect(p)
    ans = (s.makefile().readline().split() + ["-"] * 4)[:4]
mode = oct(os.stat(x).st_mode & 0o777) if x and os.path.isdir(x) else "-"
print("leak=%s xdg=%s mode=%s rec=%s pid=%s svc_xdg=%s svc_home=%s null=%s json=%s" % (leak, x, mode,
      os.environ.get("JAH_XR_RUNTIME_PID", "-") or "-", ans[0], ans[1], ans[2], ans[3], os.environ.get("XR_RUNTIME_JSON", "-")),
      flush=True)
PY
echo '{}' > "$T/monado.json"
xrp() { env -u JAH_XR_DIR -u XR_RUNTIME_JSON XDG_RUNTIME_DIR="$T/user" PATH="$T/bin:$PATH" JAH_MONADO_MANIFEST="$T/monado.json" "$@"; }
bare=$(xrp python3 -I "$T/probe.py" "$T/user")
want "$(case "$bare" in "leak=XDG_RUNTIME_DIR "*) echo 1 ;; esac)" "(5) the control: the probe run bare reads the user path ($bare)"
command -v systemd-socket-activate > /dev/null 2>&1 \
    || want 0 "(5) systemd-socket-activate is on PATH (the hold's runtime is socket-activated by it)"
door() {   # <door name> <env args...>: the probe through that door, then (c)
    local name=$1 out kv leak="" xdg="" mode="" rec="" pid="" sx="" sh="" null="" json=""; shift
    out=$(xrp env -u DISPLAY "$@" JAH_GPU_LOCK="$T/lock" "$LOCKSH" --label E python3 -I "$T/probe.py" "$T/user")
    for kv in $out; do
        case "$kv" in leak=*) leak=${kv#*=} ;; xdg=*) xdg=${kv#*=} ;; mode=*) mode=${kv#*=} ;; rec=*) rec=${kv#*=} ;;
            pid=*) pid=${kv#*=} ;; svc_xdg=*) sx=${kv#*=} ;; svc_home=*) sh=${kv#*=} ;; null=*) null=${kv#*=} ;; json=*) json=${kv#*=} ;; esac
    done
    want "$([ "$leak" = none ] && [ "$mode" = 0o700 ] && case "$xdg" in /tmp/jahxr.*) echo 1 ;; esac)" \
         "(5a) $name: the command carries the user path in no variable, its XDG_RUNTIME_DIR private ($out)"
    want "$([ -n "$pid" ] && [ "$pid" != - ] && [ "$pid" = "$rec" ] && [ "$sx" = "$xdg" ] && [ "$sh" = "$xdg" ] && [ "$null" = 1 ] \
              && [ "$json" = "$T/monado.json" ] && echo 1)" \
         "(5b) $name: the runtime met is the hold's (pid $pid = recorded $rec, its XDG and HOME the private dir, null compositor, manifest)"
    want "$([ -n "$xdg" ] && [ ! -e "$xdg" ] && { [ -z "$pid" ] || [ "$pid" = - ] || [ ! -d "/proc/$pid" ]; } && echo 1)" \
         "(5c) $name: after the hold the runtime pid $pid is gone and $xdg removed"
}
door own -u JAH_GPU_LOCK_HELD -u JAH_GPU_HOLD JAH_GPU_NO_SCOPE=1
door held -u JAH_GPU_HOLD JAH_GPU_LOCK_HELD=1 JAH_GPU_NO_SCOPE=1
door nested JAH_GPU_LOCK_HELD=1 JAH_GPU_HOLD=jahgpu-toy
echo "tooling.row_lock_env: $([ $fails = 0 ] && echo PASS || echo "FAIL ($fails)")"
exit $((fails > 0))
