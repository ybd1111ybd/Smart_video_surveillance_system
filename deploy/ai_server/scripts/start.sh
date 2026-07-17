#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ENV_FILE="${SVSS_SERVER_ENV_FILE:-${BASE_DIR}/config/behavior-server.env}"
[ ! -r "$ENV_FILE" ] || . "$ENV_FILE"

BIN="${SVSS_SERVER_BIN:-${BASE_DIR}/bin/image_job_server}"
HOST="${SVSS_HTTP_HOST:-0.0.0.0}"
PORT="${SVSS_HTTP_PORT:-8080}"
WEBSOCKET_PORT="${SVSS_WEBSOCKET_PORT:-9000}"
DATABASE="${SVSS_DATABASE_PATH:-${BASE_DIR}/data/svss.db}"
IMAGES="${SVSS_IMAGE_DIRECTORY:-${BASE_DIR}/data/images}"
WEB_ROOT="${SVSS_WEB_ROOT:-${BASE_DIR}/web}"
PID_FILE="${SVSS_SERVER_PID_FILE:-${BASE_DIR}/logs/image-job-server.pid}"
LOG_FILE="${SVSS_SERVER_LOG_FILE:-${BASE_DIR}/logs/image-job-server.log}"
TOKEN="${SVSS_DEVICE_TOKEN:-}"

[ -x "$BIN" ] || { echo "Server binary is missing: $BIN" >&2; exit 2; }
[ -n "$TOKEN" ] || { echo "SVSS_DEVICE_TOKEN must be configured" >&2; exit 2; }
mkdir -p "$(dirname -- "$DATABASE")" "$IMAGES" "$(dirname -- "$PID_FILE")"

if [ -r "$PID_FILE" ]; then
    OLD_PID="$(cat "$PID_FILE" 2>/dev/null || true)"
    if [ -n "$OLD_PID" ] && kill -0 "$OLD_PID" 2>/dev/null; then
        echo "Behavior server is already running (pid=${OLD_PID})."
        exit 0
    fi
    rm -f "$PID_FILE"
fi

SVSS_WEBSOCKET_PORT="$WEBSOCKET_PORT" nohup "$BIN" "$HOST" "$PORT" \
    "$DATABASE" "$IMAGES" "$TOKEN" "$WEB_ROOT" >>"$LOG_FILE" 2>&1 &
PID="$!"
echo "$PID" >"$PID_FILE"
sleep 1
if ! kill -0 "$PID" 2>/dev/null; then
    rm -f "$PID_FILE"
    echo "Behavior server failed to start; inspect $LOG_FILE" >&2
    exit 1
fi
echo "Behavior server started: pid=${PID} http=${HOST}:${PORT} websocket=${WEBSOCKET_PORT}"
