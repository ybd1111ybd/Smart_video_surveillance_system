#!/bin/sh
set -eu

PROJECT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
SCHEDULER="${PROJECT_DIR}/edge/scripts/behavior_capture_scheduler.sh"
TMP_DIR="$(mktemp -d /tmp/svss-capture-scheduler-probe.XXXXXX)"
STATE_FILE="${TMP_DIR}/realtime.state"
EVENT_FILE="${TMP_DIR}/events.log"
SERVICE="${TMP_DIR}/realtime-service"
CAPTURE="${TMP_DIR}/capture"
DIRECT_STOP="${TMP_DIR}/direct-stop"
DIRECT_START="${TMP_DIR}/direct-start"
DIRECT_PID_FILE="${TMP_DIR}/direct.pid"

cleanup() {
    if [ -r "$DIRECT_PID_FILE" ]; then
        PID="$(cat "$DIRECT_PID_FILE" 2>/dev/null || true)"
        case "$PID" in
            ''|*[!0-9]*) ;;
            *) kill "$PID" 2>/dev/null || true ;;
        esac
    fi
    rm -rf "$TMP_DIR"
}
trap cleanup 0 1 2 15

printf '%s\n' running > "$STATE_FILE"

printf '%s\n' \
    '#!/bin/sh' \
    'set -eu' \
    'case "${1:-}" in' \
    '  status) [ "$(cat "$PROBE_STATE_FILE")" = running ] ;;' \
    '  stop) printf "%s\n" stop >> "$PROBE_EVENT_FILE"; printf "%s\n" stopped > "$PROBE_STATE_FILE" ;;' \
    '  start) printf "%s\n" start >> "$PROBE_EVENT_FILE"; printf "%s\n" running > "$PROBE_STATE_FILE" ;;' \
    '  *) exit 2 ;;' \
    'esac' > "$SERVICE"

printf '%s\n' \
    '#!/bin/sh' \
    'set -eu' \
    '[ "$(cat "$PROBE_STATE_FILE")" = stopped ] || { echo "capture ran while realtime was active" >&2; exit 9; }' \
    'printf "%s\n" capture >> "$PROBE_EVENT_FILE"' \
    'exit "${PROBE_CAPTURE_STATUS:-0}"' > "$CAPTURE"

chmod +x "$SERVICE" "$CAPTURE"
export PROBE_STATE_FILE="$STATE_FILE" PROBE_EVENT_FILE="$EVENT_FILE"
export EDGE_CAPTURE_COMMAND="$CAPTURE"
export EDGE_REALTIME_INIT_SCRIPT="$SERVICE"
export EDGE_CAMERA_LOCK_DIR="${TMP_DIR}/camera.lock"
export EDGE_UPLOAD_ENV_FILE="${TMP_DIR}/missing-upload.env"
export EDGE_REALTIME_ENV_FILE="${TMP_DIR}/missing-realtime.env"

sh "$SCHEDULER" --once --interval 1 >/dev/null
[ "$(tr '\n' ' ' < "$EVENT_FILE")" = "stop capture start " ] || {
    echo "unexpected success order: $(cat "$EVENT_FILE")" >&2
    exit 1
}
[ "$(cat "$STATE_FILE")" = running ]

: > "$EVENT_FILE"
export PROBE_CAPTURE_STATUS=7
if sh "$SCHEDULER" --once --interval 1 >/dev/null 2>&1; then
    echo "scheduler unexpectedly accepted a failed capture" >&2
    exit 1
fi
[ "$(tr '\n' ' ' < "$EVENT_FILE")" = "stop capture start " ] || {
    echo "unexpected failure order: $(cat "$EVENT_FILE")" >&2
    exit 1
}
[ "$(cat "$STATE_FILE")" = running ]

printf '%s\n' stopped > "$STATE_FILE"
: > "$EVENT_FILE"
unset PROBE_CAPTURE_STATUS
sh "$SCHEDULER" --once --interval 1 >/dev/null
[ "$(tr '\n' ' ' < "$EVENT_FILE")" = "capture " ] || {
    echo "stopped realtime should not be started by the scheduler" >&2
    exit 1
}
[ "$(cat "$STATE_FILE")" = stopped ]

printf '%s\n' \
    '#!/bin/sh' \
    'set -eu' \
    'PID="$(cat "$PROBE_DIRECT_PID_FILE")"' \
    'kill "$PID" 2>/dev/null || true' \
    'rm -f "$PROBE_DIRECT_PID_FILE"' \
    'printf "%s\n" stopped > "$PROBE_STATE_FILE"' \
    'printf "%s\n" stop >> "$PROBE_EVENT_FILE"' > "$DIRECT_STOP"

printf '%s\n' \
    '#!/bin/sh' \
    'set -eu' \
    '[ "${1:-}" = realtime ]' \
    'sleep 30 &' \
    'printf "%s\n" "$!" > "$PROBE_DIRECT_PID_FILE"' \
    'printf "%s\n" running > "$PROBE_STATE_FILE"' \
    'printf "%s\n" start >> "$PROBE_EVENT_FILE"' > "$DIRECT_START"

chmod +x "$DIRECT_STOP" "$DIRECT_START"
sleep 30 &
printf '%s\n' "$!" > "$DIRECT_PID_FILE"
printf '%s\n' running > "$STATE_FILE"
: > "$EVENT_FILE"
export PROBE_DIRECT_PID_FILE="$DIRECT_PID_FILE"
export EDGE_REALTIME_INIT_SCRIPT="${TMP_DIR}/missing-service"
export EDGE_REALTIME_PID_FILE="$DIRECT_PID_FILE"
export EDGE_REALTIME_STOP_COMMAND="$DIRECT_STOP"
export EDGE_REALTIME_START_COMMAND="$DIRECT_START"
export EDGE_CAPTURE_REALTIME_LOG_FILE="${TMP_DIR}/direct.log"
export EDGE_RTSP_URL=rtsp://127.0.0.1:8554/live
sh "$SCHEDULER" --once --interval 1 >/dev/null
[ "$(tr '\n' ' ' < "$EVENT_FILE")" = "stop capture start " ] || {
    echo "unexpected direct-mode order: $(cat "$EVENT_FILE")" >&2
    exit 1
}
[ "$(cat "$STATE_FILE")" = running ]
kill "$(cat "$DIRECT_PID_FILE")" 2>/dev/null || true
rm -f "$DIRECT_PID_FILE"

DRY_OUTPUT="$(sh "$SCHEDULER" --dry-run --interval 9)"
case "$DRY_OUTPUT" in
    *"interval_seconds=9"*"pause_realtime=1"*) ;;
    *) echo "unexpected dry-run output: $DRY_OUTPUT" >&2; exit 1 ;;
esac

echo "Behavior capture scheduler probe passed: pause, capture, resume, failure recovery"
