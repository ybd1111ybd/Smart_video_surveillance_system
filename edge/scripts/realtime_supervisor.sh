#!/bin/sh
set -u

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
DEFAULT_BASE_DIR="$(CDPATH= cd -- "${SCRIPT_DIR}/.." && pwd)"
BASE_DIR="${EDGE_INSTALL_DIR:-$DEFAULT_BASE_DIR}"
CONFIG_FILE="${EDGE_REALTIME_ENV_FILE:-${BASE_DIR}/config/edge-realtime.env}"
START_SCRIPT="${EDGE_REALTIME_START_SCRIPT:-${BASE_DIR}/scripts/start.sh}"
LOG_FILE="${EDGE_SUPERVISOR_LOG_FILE:-${BASE_DIR}/logs/edge-supervisor.log}"
RESTART_SECONDS="${EDGE_SUPERVISOR_RESTART_SECONDS:-3}"
MAX_RESTARTS="${EDGE_SUPERVISOR_MAX_RESTARTS:-0}"
ACTIVE_PID=""
STOPPING=0

case "$RESTART_SECONDS" in
    ''|*[!0-9]*)
        echo "EDGE_SUPERVISOR_RESTART_SECONDS must be a non-negative integer" >&2
        exit 2
        ;;
esac

case "$MAX_RESTARTS" in
    ''|*[!0-9]*)
        echo "EDGE_SUPERVISOR_MAX_RESTARTS must be a non-negative integer" >&2
        exit 2
        ;;
esac

if [ ! -r "$CONFIG_FILE" ]; then
    echo "Realtime environment file not found: $CONFIG_FILE" >&2
    exit 2
fi

set -a
. "$CONFIG_FILE"
set +a

case "${EDGE_RTSP_URL:-}" in
    rtsp://*)
        ;;
    *)
        echo "EDGE_RTSP_URL must be set to an rtsp:// URL in $CONFIG_FILE" >&2
        exit 2
        ;;
esac

if [ ! -x "$START_SCRIPT" ]; then
    echo "Realtime start script is not executable: $START_SCRIPT" >&2
    exit 2
fi

LOG_DIR="$(dirname -- "$LOG_FILE")"
mkdir -p "$LOG_DIR"
exec >> "$LOG_FILE" 2>&1

log() {
    printf '%s %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$*"
}

request_stop() {
    STOPPING=1
    if [ -n "$ACTIVE_PID" ] && kill -0 "$ACTIVE_PID" 2>/dev/null; then
        kill "$ACTIVE_PID" 2>/dev/null || true
    fi
}

trap request_stop 1 2 15

RESTARTS=0
log "Realtime supervisor started: rtsp_url=$EDGE_RTSP_URL"

while :; do
    "$START_SCRIPT" realtime &
    ACTIVE_PID="$!"

    set +e
    wait "$ACTIVE_PID"
    STATUS="$?"
    set -e
    ACTIVE_PID=""

    if [ "$STOPPING" -eq 1 ]; then
        log "Realtime supervisor stopped"
        exit 0
    fi

    if [ "$STATUS" -eq 2 ]; then
        log "Realtime wrapper configuration error; not restarting"
        exit 2
    fi

    RESTARTS=$((RESTARTS + 1))
    if [ "$MAX_RESTARTS" -gt 0 ] && [ "$RESTARTS" -gt "$MAX_RESTARTS" ]; then
        log "Realtime wrapper restart limit reached: status=$STATUS attempts=$RESTARTS"
        exit "$STATUS"
    fi

    log "Realtime wrapper exited: status=$STATUS; restarting in ${RESTART_SECONDS}s"
    sleep "$RESTART_SECONDS" &
    ACTIVE_PID="$!"

    set +e
    wait "$ACTIVE_PID"
    set -e
    ACTIVE_PID=""

    if [ "$STOPPING" -eq 1 ]; then
        log "Realtime supervisor stopped"
        exit 0
    fi
done
