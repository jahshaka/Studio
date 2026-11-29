#!/bin/bash
# xr-private.sh <command...> - THE HOLD's OWN XR RUNTIME (URGENT #236, 2026-11-29: a test of ours woke the USER-level Monado -
# socket-activated by `systemd --user` at $XDG_RUNTIME_DIR/monado_comp_ipc, its compositor on DISPLAY=:0 - which opened a window
# on the OWNER's display and stayed up after its client left). Monado's client finds its service ONLY at
# $XDG_RUNTIME_DIR/monado_comp_ipc (libopenxr_monado.so 25.0 reads no other IPC path: XDG_RUNTIME_DIR is the one lever), so every
# command the card's lock runs (scripts/gpu-exclusive.sh, each of its doors) runs through here:
#   - THE COMMAND's XDG_RUNTIME_DIR IS PRIVATE: `mktemp -d /tmp/jahxr.XXXXXX` (0700; short, for the 108-byte sun_path). Nothing
#     under the card reaches a socket of the user's session there - Monado's, wayland-0, PipeWire's, Pulse's (a row has no audio
#     device); the session bus is DBUS_SESSION_BUS_ADDRESS's, untouched.
#   - THE HOLD's RUNTIME listens at <dir>/monado_comp_ipc: `systemd-socket-activate` holds the socket and starts monado-service
#     only when a client connects (a hold that never asks OpenXR pays one listening socket, never a Vulkan device): the NULL
#     compositor (no window on any display), the simulated headset, no stdin, the hold's DISPLAY (a rig's - the lock unsets any
#     other) and no WAYLAND_DISPLAY, HOME the private dir (never the user's Monado config). Its pid - the activator's, which
#     execs into the service - and start time are recorded in <dir>/xr.pid and given to the command as JAH_XR_RUNTIME_PID, the
#     dir as JAH_XR_DIR; XR_RUNTIME_JSON, when the caller set none, names Monado's manifest (JAH_MONADO_MANIFEST, else
#     /usr/share/openxr/1/openxr_monado.json) if it exists.
#   - At the command's end the runtime is stopped by its RECORDED pid and start time (TERM, KILL after 5 s; never by name) and
#     the dir removed; the hold's sweep catches whatever a kill of this script left.
# A command already inside such a runtime (JAH_XR_DIR is XDG_RUNTIME_DIR and alive: a nested hold) runs as is. A box with no
# monado-service or no systemd-socket-activate: the private dir alone (a client finds no runtime - never the user's). The VR
# rows' runners (tests/vr/run_vr_app.sh) still start their own private runtime inside this one.
# exit: the command's own; 2 the private dir or the runtime's socket could not be made; 64 usage.
set -u
[ "$#" -gt 0 ] || { echo "usage: xr-private.sh <command...>" >&2; exit 64; }
if [ -n "${JAH_XR_DIR:-}" ] && [ "${XDG_RUNTIME_DIR:-}" = "$JAH_XR_DIR" ] && [ -d "$JAH_XR_DIR" ]; then exec "$@"; fi
d=$(mktemp -d /tmp/jahxr.XXXXXX) || { echo "xr-private.sh: no private runtime dir under /tmp" >&2; exit 2; }
chmod 700 "$d"
pid="" st=""
starttime() { sed 's/.*) //' "/proc/$1/stat" 2> /dev/null | cut -d' ' -f20; }
alive() {   # the recorded runtime still runs (its start time, not a zombie of this script's)
    local s; s=$(sed 's/.*) //' "/proc/$pid/stat" 2> /dev/null)
    [ -n "$s" ] && [ "${s%% *}" != Z ] && [ "$(echo "$s" | cut -d' ' -f20)" = "$st" ]
}
stop() {
    local i
    if [ -n "$pid" ] && [ -n "$st" ] && alive; then
        kill "$pid" 2> /dev/null
        for i in $(seq 50); do alive || break; sleep 0.1; done
        alive && kill -KILL "$pid" 2> /dev/null
        wait "$pid" 2> /dev/null
    fi
    rm -rf "${d:?}"
}
trap stop EXIT
trap 'exit 143' TERM
trap 'exit 130' INT
mon=$(command -v monado-service) act=$(command -v systemd-socket-activate)
xr=()
if [ -n "$mon" ] && [ -n "$act" ]; then
    # (the activator passes its children NO environment but LISTEN_* and its -E list)
    envs=(-E XDG_RUNTIME_DIR="$d" -E HOME="$d" -E XRT_COMPOSITOR_NULL=1 -E SIMULATED_ENABLE=1 -E XRT_NO_STDIN=1 -E PATH)
    . "$(dirname "$0")/display-guard.sh"   # (the runtime gets a rig display or none - never :0)
    [ -n "${DISPLAY:-}" ] && jah_rig_display "$DISPLAY" && envs+=(-E DISPLAY)
    [ -n "${__GL_SHADER_DISK_CACHE_PATH:-}" ] && envs+=(-E __GL_SHADER_DISK_CACHE_PATH)
    [ -n "${JAH_GPU_HOLD:-}" ] && envs+=(-E JAH_GPU_HOLD)   # (a marked hold's sweep finds the runtime by it)
    "$act" "${envs[@]}" -l "$d/monado_comp_ipc" "$mon" < /dev/null > "$d/monado.log" 2>&1 &
    pid=$!
    st=$(starttime "$pid")
    for i in $(seq 100); do   # the activator's socket, or its death (<= 10 s)
        [ -S "$d/monado_comp_ipc" ] && break
        alive || break
        sleep 0.1
    done
    if [ ! -S "$d/monado_comp_ipc" ]; then
        echo "xr-private.sh: the hold's XR runtime opened no socket at $d/monado_comp_ipc:" >&2
        tail -5 "$d/monado.log" >&2
        exit 2
    fi
    echo "$pid $st" > "$d/xr.pid"
    m=${JAH_MONADO_MANIFEST:-/usr/share/openxr/1/openxr_monado.json}
    [ -z "${XR_RUNTIME_JSON:-}" ] && [ -r "$m" ] && xr=(XR_RUNTIME_JSON="$m")
fi
env -u WAYLAND_DISPLAY XDG_RUNTIME_DIR="$d" JAH_XR_DIR="$d" JAH_XR_RUNTIME_PID="$pid" "${xr[@]}" "$@"
rc=$?
exit $rc
