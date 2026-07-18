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
SAMPLER_ENABLED="${SVSS_STREAM_SAMPLER_ENABLED_OVERRIDE:-${SVSS_STREAM_SAMPLER_ENABLED:-1}}"
SAMPLER_BIN="${SVSS_STREAM_SAMPLER_BIN:-${BASE_DIR}/bin/rtsp_frame_sampler}"
SAMPLER_PID_FILE="${SVSS_STREAM_SAMPLER_PID_FILE:-${BASE_DIR}/logs/rtsp-frame-sampler.pid}"
SAMPLER_LOG_FILE="${SVSS_STREAM_SAMPLER_LOG_FILE:-${BASE_DIR}/logs/rtsp-frame-sampler.log}"
STREAM_RTSP_URL="${SVSS_STREAM_RTSP_URL:-rtsp://127.0.0.1:8554/live}"
STREAM_ENDPOINT="${SVSS_STREAM_ANALYSIS_ENDPOINT:-http://127.0.0.1:${PORT}/api/v1/analysis/jobs}"

[ -x "$BIN" ] || { echo "Server binary is missing: $BIN" >&2; exit 2; }
[ -n "$TOKEN" ] || { echo "SVSS_DEVICE_TOKEN must be configured" >&2; exit 2; }
case "$SAMPLER_ENABLED" in 0|1) ;; *) echo "SVSS_STREAM_SAMPLER_ENABLED must be 0 or 1" >&2; exit 2 ;; esac
mkdir -p "$(dirname -- "$DATABASE")" "$IMAGES" "$(dirname -- "$PID_FILE")" \
    "$(dirname -- "$SAMPLER_PID_FILE")"

SERVER_STARTED=0
if [ -r "$PID_FILE" ]; then
    OLD_PID="$(cat "$PID_FILE" 2>/dev/null || true)"
    if [ -n "$OLD_PID" ] && kill -0 "$OLD_PID" 2>/dev/null; then
        echo "Behavior server is already running (pid=${OLD_PID})."
    else
        rm -f "$PID_FILE"
        OLD_PID=""
    fi
else
    OLD_PID=""
fi

if [ -z "$OLD_PID" ]; then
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
    SERVER_STARTED=1
    echo "Behavior server started: pid=${PID} http=${HOST}:${PORT} websocket=${WEBSOCKET_PORT}"
fi

if [ "$SAMPLER_ENABLED" -eq 0 ]; then
    echo "RTSP frame sampler is disabled."
    exit 0
fi
[ -x "$SAMPLER_BIN" ] || {
    echo "RTSP frame sampler is missing: $SAMPLER_BIN" >&2
    [ "$SERVER_STARTED" -eq 0 ] || kill "$PID" 2>/dev/null || true
    exit 2
}
if [ -r "$SAMPLER_PID_FILE" ]; then
    SAMPLER_PID="$(cat "$SAMPLER_PID_FILE" 2>/dev/null || true)"
    if [ -n "$SAMPLER_PID" ] && kill -0 "$SAMPLER_PID" 2>/dev/null; then
        echo "RTSP frame sampler is already running (pid=${SAMPLER_PID})."
        exit 0
    fi
    rm -f "$SAMPLER_PID_FILE"
fi

export SVSS_DEVICE_TOKEN="$TOKEN"
export SVSS_STREAM_RTSP_URL="$STREAM_RTSP_URL"
export SVSS_STREAM_ANALYSIS_ENDPOINT="$STREAM_ENDPOINT"
nohup "$SAMPLER_BIN" >>"$SAMPLER_LOG_FILE" 2>&1 &
SAMPLER_PID="$!"
echo "$SAMPLER_PID" >"$SAMPLER_PID_FILE"
sleep 1
if ! kill -0 "$SAMPLER_PID" 2>/dev/null; then
    rm -f "$SAMPLER_PID_FILE"
    echo "RTSP frame sampler failed to start; inspect $SAMPLER_LOG_FILE" >&2
    if [ "$SERVER_STARTED" -eq 1 ]; then
        kill "$PID" 2>/dev/null || true
        rm -f "$PID_FILE"
    fi
    exit 1
fi
echo "RTSP frame sampler started: pid=${SAMPLER_PID} source=${STREAM_RTSP_URL} interval=${SVSS_STREAM_SAMPLE_INTERVAL_SECONDS:-5}s"
