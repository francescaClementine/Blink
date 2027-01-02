#!/usr/bin/env bash
# Headless UI screenshot capture for CI (issue #39).
#
# Usage: headless-screenshots.sh [path-to-blink] [output-dir]
#
# Run under a virtual X server with a session bus, for example:
#   xvfb-run -a -s "-screen 0 1280x800x24" \
#     dbus-run-session -- bash .github/scripts/headless-screenshots.sh build/blink screenshots
#
# Captures four PNGs: the pre-break warning toast, the break overlay, the
# Settings window and the Stats window. No sound hardware or physical
# monitor is needed: the config is a fresh temporary one (sound is off by
# default) and CANBERRA_DRIVER=null keeps libcanberra silent regardless.
# Every window that cannot be captured is reported by name and makes the
# script exit non-zero, while the PNGs that did succeed stay in the output
# directory so CI can still upload them as a partial artifact.
set -u

BLINK_BIN="${1:-build/blink}"
OUT_DIR="${2:-screenshots}"
mkdir -p "$OUT_DIR"
OUT_DIR="$(cd "$OUT_DIR" && pwd)"
LOG_FILE="$OUT_DIR/blink.log"
: >"$LOG_FILE"

failures=()
app_pid=""

note() { echo "[screenshots] $*"; }
fail() { failures+=("$1"); echo "[screenshots] ERROR: $1" >&2; }

for tool in xdotool import identify; do
    command -v "$tool" >/dev/null 2>&1 || fail "required tool not found: $tool"
done
[ -x "$BLINK_BIN" ] || fail "blink binary is not executable: $BLINK_BIN"
[ -n "${DISPLAY:-}" ] || fail "DISPLAY is not set; run under xvfb-run"
if [ "${#failures[@]}" -gt 0 ]; then
    printf '[screenshots] failed checks:\n' >&2
    printf '  - %s\n' "${failures[@]}" >&2
    exit 1
fi
BLINK_BIN="$(cd "$(dirname "$BLINK_BIN")" && pwd)/$(basename "$BLINK_BIN")"

# Isolated profile: fresh config/stats, no interference with a real desktop
# session, and the single-instance bus name stays private to this run.
WORK_DIR="$(mktemp -d)"
export HOME="$WORK_DIR/home"
export XDG_CONFIG_HOME="$WORK_DIR/config"
export XDG_DATA_HOME="$WORK_DIR/data"
export XDG_RUNTIME_DIR="$WORK_DIR/runtime"
mkdir -p "$HOME" "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" "$XDG_RUNTIME_DIR"
chmod 700 "$XDG_RUNTIME_DIR"
export GDK_BACKEND=x11
export GTK_A11Y=none
export NO_AT_BRIDGE=1
export CANBERRA_DRIVER=null

stop_app() {
    if [ -n "$app_pid" ] && kill -0 "$app_pid" 2>/dev/null; then
        kill -TERM "$app_pid" 2>/dev/null || true
        for _ in $(seq 1 50); do
            kill -0 "$app_pid" 2>/dev/null || break
            sleep 0.2
        done
        kill -KILL "$app_pid" 2>/dev/null || true
        wait "$app_pid" 2>/dev/null || true
    fi
    app_pid=""
}
cleanup() {
    stop_app
    rm -rf "$WORK_DIR"
}
trap cleanup EXIT

app_alive() {
    [ -n "$app_pid" ] && kill -0 "$app_pid" 2>/dev/null &&
        [ "$(awk '{print $3}' "/proc/$app_pid/stat" 2>/dev/null)" != "Z" ]
}

start_app() {
    # Polling with --status races the real instance for the single-instance
    # bus name: if the poll registers first, the real instance fails to
    # register ("Failed to register: ... No such interface
    # org.gtk.Actions") and exits, while the poll exits reporting no
    # running instance. Give the real instance a head start, and retry
    # the whole launch if it loses that race.
    local attempt
    for attempt in 1 2 3 4 5; do
        note "starting blink (attempt $attempt): $*"
        "$BLINK_BIN" "$@" >>"$LOG_FILE" 2>&1 &
        app_pid=$!
        sleep 0.5
        # Wait until the primary instance answers remote commands.
        for _ in $(seq 1 50); do
            if "$BLINK_BIN" --status >/dev/null 2>&1; then
                note "blink is up: $("$BLINK_BIN" --status 2>/dev/null)"
                return 0
            fi
            app_alive || break
            sleep 0.2
        done
        if app_alive; then
            note "blink is running but not answering --status; restarting"
            stop_app
        else
            wait "$app_pid" 2>/dev/null || true
            app_pid=""
            note "blink exited during startup; retrying"
        fi
        sleep 0.5
    done
    fail "blink did not start (see blink.log)"
    echo "[screenshots] blink.log:" >&2
    cat "$LOG_FILE" >&2
    return 1
}

# Poll for a window whose title matches $1 exactly; print its X window id.
wait_window() {
    local title="$1" timeout_s="$2" id=""
    local deadline=$((SECONDS + timeout_s))
    while [ "$SECONDS" -lt "$deadline" ]; do
        # --onlyvisible matters: Blink pre-creates its overlay window at
        # startup, so a plain title search matches it while it is still
        # unmapped and ImageMagick then fails to read it.
        id="$(xdotool search --onlyvisible --name "^${title}\$" 2>/dev/null | head -n 1)"
        if [ -n "$id" ]; then
            echo "$id"
            return 0
        fi
        sleep 0.25
    done
    return 1
}

# capture <window-title> <output-name> <timeout-seconds>
capture() {
    local title="$1" name="$2" timeout_s="$3" id=""
    if ! id="$(wait_window "$title" "$timeout_s")"; then
        fail "window '$title' did not appear within ${timeout_s}s; $name not captured"
        return 1
    fi
    # Let fade-in / first layout settle before grabbing pixels.
    sleep 1
    local grabbed=0 try
    for try in 1 2 3 4 5; do
        if import -window "$id" "$OUT_DIR/$name" 2>>"$LOG_FILE"; then
            grabbed=1
            break
        fi
        sleep 0.5
    done
    if [ "$grabbed" -ne 1 ]; then
        fail "ImageMagick import failed for '$title' ($name)"
        return 1
    fi
    local info=""
    info="$(identify -format '%m %wx%h %b' "$OUT_DIR/$name" 2>/dev/null)"
    case "$info" in
        PNG\ *) note "captured $name ($info)" ;;
        *)
            fail "$name is not a valid PNG (identify: '${info:-no output}')"
            return 1
            ;;
    esac
    local size
    size="$(stat -c %s "$OUT_DIR/$name" 2>/dev/null || echo 0)"
    if [ "$size" -lt 1024 ]; then
        fail "$name is suspiciously small (${size} bytes); window may be blank"
        return 1
    fi
    return 0
}

close_window() {
    local title="$1" id=""
    id="$(xdotool search --name "^${title}\$" 2>/dev/null | head -n 1)"
    if [ -n "$id" ]; then
        xdotool windowclose "$id" 2>/dev/null || true
        sleep 0.5
    fi
}

# Phase 1: short intervals so the warning toast (shown in the final 10 s of
# work) and then the break overlay appear on their own. Idle thresholds are
# far away so Xvfb's ever-growing idle time cannot pause the timer.
if start_app --work-seconds 16 --break-seconds 30 --snooze-seconds 60 \
        --idle-pause-seconds 3600 --idle-reset-seconds 3600; then
    capture "Blink Warning" "pre-break-warning.png" 30 || true
    capture "Blink" "break-overlay.png" 30 || true
fi
stop_app

# Phase 2: a long work interval keeps the overlay away while Settings and
# Stats are opened through the remote commands (the same windows the tray
# menu opens, without needing a tray host).
if start_app --work-seconds 3600 --break-seconds 20 --snooze-seconds 300 \
        --idle-pause-seconds 3600 --idle-reset-seconds 3600; then
    if "$BLINK_BIN" --show-settings >>"$LOG_FILE" 2>&1; then
        capture "Blink Settings" "settings.png" 15 || true
    else
        fail "blink --show-settings failed (see blink.log)"
    fi
    close_window "Blink Settings"
    if "$BLINK_BIN" --show-stats >>"$LOG_FILE" 2>&1; then
        capture "Blink Stats" "stats.png" 15 || true
    else
        fail "blink --show-stats failed (see blink.log)"
    fi
    close_window "Blink Stats"
fi
stop_app

note "output directory contents:"
ls -l "$OUT_DIR" || true

if [ "${#failures[@]}" -gt 0 ]; then
    printf '[screenshots] %d capture(s) failed:\n' "${#failures[@]}" >&2
    printf '  - %s\n' "${failures[@]}" >&2
    exit 1
fi
note "all four screenshots captured"
