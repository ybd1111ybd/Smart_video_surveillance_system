#!/bin/sh
set -u

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
BASE_DIR="${EDGE_INSTALL_DIR:-$(CDPATH= cd -- "${SCRIPT_DIR}/.." && pwd)}"
DAEMON="${EDGE_UPLOAD_DAEMON:-${BASE_DIR}/bin/edge_upload_daemon}"
LOG_FILE="${EDGE_UPLOAD_SUPERVISOR_LOG_FILE:-${BASE_DIR}/logs/edge-upload-supervisor.log}"
RESTART_SECONDS="${EDGE_UPLOAD_SUPERVISOR_RESTART_SECONDS:-3}"
MAX_RESTARTS="${EDGE_UPLOAD_SUPERVISOR_MAX_RESTARTS:-0}"
ACTIVE_PID=""
STOPPING=0

case "$RESTART_SECONDS:$MAX_RESTARTS" in
    *[!0-9:]*|:*)
        echo "Uploader supervisor restart settings must be non-negative integers" >&2
        exit 2
        ;;
esac
if [ ! -x "$DAEMON" ]; then
    echo "Uploader daemon is missing: $DAEMON" >&2
    exit 2
fi

mkdir -p "$(dirname -- "$LOG_FILE")"
exec >>"$LOG_FILE" 2>&1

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
log "Uploader supervisor started"
while :; do
    "$DAEMON" &
    ACTIVE_PID="$!"
    set +e
    wait "$ACTIVE_PID"
    STATUS="$?"
    set -e
    ACTIVE_PID=""

    if [ "$STOPPING" -eq 1 ]; then
        log "Uploader supervisor stopped"
        exit 0
    fi
    if [ "$STATUS" -eq 2 ]; then
        log "Uploader configuration error; not restarting"
        exit 2
    fi
    RESTARTS=$((RESTARTS + 1))
    if [ "$MAX_RESTARTS" -gt 0 ] && [ "$RESTARTS" -gt "$MAX_RESTARTS" ]; then
        log "Uploader restart limit reached: status=$STATUS attempts=$RESTARTS"
        exit "$STATUS"
    fi
    log "Uploader exited: status=$STATUS; restarting in ${RESTART_SECONDS}s"
    sleep "$RESTART_SECONDS" &
    ACTIVE_PID="$!"
    wait "$ACTIVE_PID" || true
    ACTIVE_PID=""
done
