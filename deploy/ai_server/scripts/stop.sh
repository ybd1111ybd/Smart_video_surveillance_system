#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ENV_FILE="${SVSS_SERVER_ENV_FILE:-${BASE_DIR}/config/behavior-server.env}"
[ ! -r "$ENV_FILE" ] || . "$ENV_FILE"
PID_FILE="${SVSS_SERVER_PID_FILE:-${BASE_DIR}/logs/image-job-server.pid}"
SAMPLER_PID_FILE="${SVSS_STREAM_SAMPLER_PID_FILE:-${BASE_DIR}/logs/rtsp-frame-sampler.pid}"

stop_process() {
    NAME="$1"
    FILE="$2"
    if [ ! -r "$FILE" ]; then
        echo "$NAME is not running."
        return 0
    fi
    PROCESS_PID="$(cat "$FILE" 2>/dev/null || true)"
    case "$PROCESS_PID" in
        ''|*[!0-9]*) rm -f "$FILE"; echo "Removed invalid $NAME PID file."; return 0 ;;
    esac
    if ! kill -0 "$PROCESS_PID" 2>/dev/null; then
        rm -f "$FILE"
        echo "Removed stale $NAME PID file."
        return 0
    fi
    kill "$PROCESS_PID"
    ATTEMPTS=0
    while kill -0 "$PROCESS_PID" 2>/dev/null && [ "$ATTEMPTS" -lt 15 ]; do
        sleep 1
        ATTEMPTS=$((ATTEMPTS + 1))
    done
    if kill -0 "$PROCESS_PID" 2>/dev/null; then
        kill -KILL "$PROCESS_PID"
    fi
    rm -f "$FILE"
    echo "$NAME stopped."
}

stop_process "RTSP frame sampler" "$SAMPLER_PID_FILE"
stop_process "Behavior server" "$PID_FILE"
