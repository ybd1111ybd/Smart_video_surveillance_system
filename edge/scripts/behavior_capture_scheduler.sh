#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ENV_FILE="${EDGE_UPLOAD_ENV_FILE:-${BASE_DIR}/config/edge-upload.env}"
if [ -r "$ENV_FILE" ]; then
    set -a
    . "$ENV_FILE"
    set +a
fi
REALTIME_ENV_FILE="${EDGE_REALTIME_ENV_FILE:-${BASE_DIR}/config/edge-realtime.env}"
if [ -r "$REALTIME_ENV_FILE" ]; then
    set -a
    . "$REALTIME_ENV_FILE"
    set +a
fi

CAPTURE_COMMAND="${EDGE_CAPTURE_COMMAND:-${BASE_DIR}/bin/edge_capture_and_enqueue}"
INTERVAL="${EDGE_CAPTURE_INTERVAL_SECONDS:-5}"
PAUSE_REALTIME="${EDGE_CAPTURE_PAUSE_REALTIME:-1}"
REALTIME_SERVICE="${EDGE_REALTIME_INIT_SCRIPT:-/etc/init.d/smart-video-edge-realtime}"
REALTIME_PID_FILE="${EDGE_REALTIME_PID_FILE:-${BASE_DIR}/logs/edge_realtime.pid}"
REALTIME_STOP_COMMAND="${EDGE_REALTIME_STOP_COMMAND:-${BASE_DIR}/scripts/stop.sh}"
REALTIME_START_COMMAND="${EDGE_REALTIME_START_COMMAND:-${BASE_DIR}/scripts/start.sh}"
REALTIME_LOG_FILE="${EDGE_CAPTURE_REALTIME_LOG_FILE:-${BASE_DIR}/logs/edge-realtime-timeslice.log}"
CAMERA_LOCK_DIR="${EDGE_CAMERA_LOCK_DIR:-${BASE_DIR}/logs/camera.lock}"
LOCK_WAIT_SECONDS="${EDGE_CAPTURE_LOCK_WAIT_SECONDS:-20}"
RESUME_WAIT_SECONDS="${EDGE_CAPTURE_RESUME_WAIT_SECONDS:-10}"
ONCE=0
DRY_RUN=0
PAUSED_MODE=""
STOPPING=0

while [ "$#" -gt 0 ]; do
    case "$1" in
        --once) ONCE=1 ;;
        --dry-run) DRY_RUN=1 ;;
        --interval)
            shift
            [ "$#" -gt 0 ] || { echo "--interval requires seconds" >&2; exit 2; }
            INTERVAL="$1"
            ;;
        *) echo "Unknown option: $1" >&2; exit 2 ;;
    esac
    shift
done

case "$INTERVAL" in
    ''|*[!0-9]*) echo "capture interval must be a positive integer" >&2; exit 2 ;;
esac
[ "$INTERVAL" -gt 0 ] || { echo "capture interval must be greater than zero" >&2; exit 2; }

case "$PAUSE_REALTIME" in
    0|1) ;;
    *) echo "EDGE_CAPTURE_PAUSE_REALTIME must be 0 or 1" >&2; exit 2 ;;
esac

for VALUE_NAME in LOCK_WAIT_SECONDS RESUME_WAIT_SECONDS; do
    eval "VALUE=\${$VALUE_NAME}"
    case "$VALUE" in
        ''|*[!0-9]*) echo "${VALUE_NAME} must be a non-negative integer" >&2; exit 2 ;;
    esac
done

realtime_pid_is_running() {
    [ -r "$REALTIME_PID_FILE" ] || return 1
    PID="$(cat "$REALTIME_PID_FILE" 2>/dev/null || true)"
    case "$PID" in
        ''|*[!0-9]*) return 1 ;;
    esac
    kill -0 "$PID" 2>/dev/null
}

realtime_service_is_running() {
    [ -x "$REALTIME_SERVICE" ] || return 1
    "$REALTIME_SERVICE" status >/dev/null 2>&1
}

camera_owner_is_running() {
    [ -r "${CAMERA_LOCK_DIR}/pid" ] || return 1
    OWNER_PID="$(cat "${CAMERA_LOCK_DIR}/pid" 2>/dev/null || true)"
    case "$OWNER_PID" in
        ''|*[!0-9]*) return 1 ;;
    esac
    kill -0 "$OWNER_PID" 2>/dev/null
}

wait_for_camera_release() {
    WAITED=0
    while [ -d "$CAMERA_LOCK_DIR" ] && camera_owner_is_running; do
        if [ "$WAITED" -ge "$LOCK_WAIT_SECONDS" ]; then
            echo "Timed out waiting for camera lock release: ${CAMERA_LOCK_DIR}" >&2
            return 1
        fi
        sleep 1
        WAITED=$((WAITED + 1))
    done
}

wait_for_realtime_pid() {
    WAITED=0
    while ! realtime_pid_is_running; do
        if [ "$WAITED" -ge "$RESUME_WAIT_SECONDS" ]; then
            echo "Realtime process did not resume within ${RESUME_WAIT_SECONDS}s" >&2
            return 1
        fi
        sleep 1
        WAITED=$((WAITED + 1))
    done
}

pause_realtime() {
    PAUSED_MODE=""
    [ "$PAUSE_REALTIME" -eq 1 ] || return 0

    if realtime_service_is_running; then
        echo "Pausing realtime service for high-resolution capture"
        PAUSED_MODE="service"
        "$REALTIME_SERVICE" stop
        wait_for_camera_release
        return
    fi

    if realtime_pid_is_running; then
        [ -x "$REALTIME_STOP_COMMAND" ] || {
            echo "Realtime is running but stop command is unavailable: ${REALTIME_STOP_COMMAND}" >&2
            return 1
        }
        echo "Pausing directly started realtime process for high-resolution capture"
        PAUSED_MODE="direct"
        "$REALTIME_STOP_COMMAND"
        wait_for_camera_release
    fi
}

resume_realtime() {
    MODE="$PAUSED_MODE"
    PAUSED_MODE=""
    case "$MODE" in
        service)
            echo "Resuming realtime service"
            "$REALTIME_SERVICE" start
            ;;
        direct)
            case "${EDGE_RTSP_URL:-}" in
                rtsp://*) ;;
                *)
                    echo "Cannot resume direct realtime process: EDGE_RTSP_URL is missing" >&2
                    return 1
                    ;;
            esac
            [ -x "$REALTIME_START_COMMAND" ] || {
                echo "Realtime start command is unavailable: ${REALTIME_START_COMMAND}" >&2
                return 1
            }
            mkdir -p "$(dirname -- "$REALTIME_LOG_FILE")"
            echo "Resuming directly started realtime process"
            nohup "$REALTIME_START_COMMAND" realtime \
                >>"$REALTIME_LOG_FILE" 2>&1 </dev/null &
            wait_for_realtime_pid
            ;;
        '') ;;
    esac
}

cleanup() {
    STATUS="$?"
    trap - 0 1 2 15
    if [ -n "$PAUSED_MODE" ]; then
        resume_realtime || STATUS=1
    fi
    exit "$STATUS"
}

request_stop() {
    STOPPING=1
    exit 143
}

trap cleanup 0
trap 'exit 129' 1
trap 'exit 130' 2
trap request_stop 15

if [ "$DRY_RUN" -eq 1 ]; then
    echo "profile=behavior_guard interval_seconds=${INTERVAL} command=${CAPTURE_COMMAND} pause_realtime=${PAUSE_REALTIME} realtime_service=${REALTIME_SERVICE}"
    exit 0
fi
[ -x "$CAPTURE_COMMAND" ] || { echo "capture command is not executable: ${CAPTURE_COMMAND}" >&2; exit 1; }

while :; do
    CYCLE_STARTED="$(date +%s)"
    CAPTURE_STATUS=0
    RESUME_STATUS=0

    if pause_realtime; then
        EDGE_PRODUCT_PROFILE=behavior_guard EDGE_CAPTURE_TRIGGER=periodic \
            "$CAPTURE_COMMAND" || CAPTURE_STATUS="$?"
    else
        CAPTURE_STATUS="$?"
    fi

    resume_realtime || RESUME_STATUS="$?"
    CYCLE_FINISHED="$(date +%s)"
    echo "Capture cycle finished: capture_status=${CAPTURE_STATUS} resume_status=${RESUME_STATUS} elapsed_seconds=$((CYCLE_FINISHED - CYCLE_STARTED))"

    if [ "$CAPTURE_STATUS" -ne 0 ]; then
        echo "Periodic capture failed; upload queue remains available for later retries" >&2
    fi
    if [ "$RESUME_STATUS" -ne 0 ]; then
        echo "Realtime resume failed; operator action is required" >&2
    fi

    if [ "$ONCE" -eq 1 ]; then
        if [ "$CAPTURE_STATUS" -eq 0 ] && [ "$RESUME_STATUS" -eq 0 ]; then
            exit 0
        fi
        exit 1
    fi
    [ "$STOPPING" -eq 0 ] || exit 0
    sleep "$INTERVAL"
done
