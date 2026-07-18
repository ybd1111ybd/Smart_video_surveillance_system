#!/bin/sh
set -u

RTSP_URL="${SVSS_STREAM_RTSP_URL:-rtsp://127.0.0.1:8554/live}"
ENDPOINT="${SVSS_STREAM_ANALYSIS_ENDPOINT:-http://127.0.0.1:8080/api/v1/analysis/jobs}"
TOKEN="${SVSS_DEVICE_TOKEN:-}"
DEVICE_ID="${SVSS_STREAM_DEVICE_ID:-behavior-camera-01}"
CAMERA_ID="${SVSS_STREAM_CAMERA_ID:-1}"
INTERVAL="${SVSS_STREAM_SAMPLE_INTERVAL_SECONDS:-5}"
JPEG_QUALITY="${SVSS_STREAM_JPEG_QUALITY:-3}"
CONNECT_TIMEOUT="${SVSS_STREAM_CONNECT_TIMEOUT_SECONDS:-5}"
REQUEST_TIMEOUT="${SVSS_STREAM_REQUEST_TIMEOUT_SECONDS:-20}"
WORK_DIR="${SVSS_STREAM_SAMPLER_WORK_DIR:-${TMPDIR:-/tmp}/svss-stream-sampler}"
FFMPEG_BIN="${SVSS_STREAM_FFMPEG_BIN:-ffmpeg}"
CURL_BIN="${SVSS_STREAM_CURL_BIN:-curl}"
ONCE=0
DRY_RUN=0
SEQUENCE=0
ACTIVE_PID=""

usage() {
    cat <<'EOF'
Usage: rtsp_frame_sampler [--once] [--dry-run]

Read one JPEG from the continuous RTSP stream at each interval and submit it
to the behavior analysis job API. The sampler never opens the board camera.
EOF
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --once) ONCE=1 ;;
        --dry-run) DRY_RUN=1 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
    shift
done

validate_positive_uint() {
    case "$2" in
        ''|*[!0-9]*|0) echo "$1 must be a positive integer: $2" >&2; exit 2 ;;
    esac
}

validate_positive_uint camera-id "$CAMERA_ID"
validate_positive_uint interval "$INTERVAL"
validate_positive_uint jpeg-quality "$JPEG_QUALITY"
validate_positive_uint connect-timeout "$CONNECT_TIMEOUT"
validate_positive_uint request-timeout "$REQUEST_TIMEOUT"

case "$RTSP_URL" in rtsp://*) ;; *) echo "SVSS_STREAM_RTSP_URL must use rtsp://" >&2; exit 2 ;; esac
case "$ENDPOINT" in http://*|https://*) ;; *) echo "SVSS_STREAM_ANALYSIS_ENDPOINT must use HTTP(S)" >&2; exit 2 ;; esac
[ -n "$TOKEN" ] || { echo "SVSS_DEVICE_TOKEN must be configured" >&2; exit 2; }

if [ "$DRY_RUN" -eq 1 ]; then
    echo "rtsp_url=$RTSP_URL"
    echo "analysis_endpoint=$ENDPOINT"
    echo "device_id=$DEVICE_ID"
    echo "camera_id=$CAMERA_ID"
    echo "interval_seconds=$INTERVAL"
    echo "jpeg_quality=$JPEG_QUALITY"
    echo "work_dir=$WORK_DIR"
    exit 0
fi

for TOOL in date dirname mkdir rm sleep; do
    command -v "$TOOL" >/dev/null 2>&1 || { echo "Required command not found: $TOOL" >&2; exit 1; }
done
command -v "$FFMPEG_BIN" >/dev/null 2>&1 || { echo "FFmpeg is missing: $FFMPEG_BIN" >&2; exit 1; }
command -v "$CURL_BIN" >/dev/null 2>&1 || { echo "curl is missing: $CURL_BIN" >&2; exit 1; }
mkdir -p "$WORK_DIR"

IMAGE_FILE="${WORK_DIR}/frame-$$.jpg"
RESPONSE_FILE="${WORK_DIR}/response-$$.json"
STATUS_FILE="${WORK_DIR}/status-$$.txt"
cleanup() {
    rm -f "$IMAGE_FILE" "$RESPONSE_FILE" "$STATUS_FILE"
}
request_stop() {
    trap - 1 2 15
    if [ -n "$ACTIVE_PID" ] && kill -0 "$ACTIVE_PID" 2>/dev/null; then
        kill "$ACTIVE_PID" 2>/dev/null || true
        wait "$ACTIVE_PID" 2>/dev/null || true
    fi
    exit 143
}
trap cleanup 0
trap request_stop 1 2 15

sample_once() {
    SEQUENCE=$((SEQUENCE + 1))
    STARTED_AT="$(date +%s)"
    CAPTURED_AT="$(date '+%Y-%m-%d %H:%M:%S.000')"
    REQUEST_STAMP="$(date '+%Y%m%dT%H%M%S')"
    REQUEST_ID="${DEVICE_ID}-stream-${REQUEST_STAMP}-$$-${SEQUENCE}"
    rm -f "$IMAGE_FILE" "$RESPONSE_FILE"

    "$FFMPEG_BIN" -hide_banner -loglevel error \
        -rtsp_transport tcp -i "$RTSP_URL" \
        -frames:v 1 -q:v "$JPEG_QUALITY" -y "$IMAGE_FILE" &
    ACTIVE_PID="$!"
    wait "$ACTIVE_PID"
    FFMPEG_STATUS="$?"
    ACTIVE_PID=""
    if [ "$FFMPEG_STATUS" -ne 0 ]; then
        echo "$(date '+%Y-%m-%d %H:%M:%S') RTSP frame extraction failed: $RTSP_URL" >&2
        return 1
    fi
    if [ ! -s "$IMAGE_FILE" ]; then
        echo "$(date '+%Y-%m-%d %H:%M:%S') RTSP frame extraction produced no JPEG" >&2
        return 1
    fi

    "$CURL_BIN" --silent --show-error \
        --output "$RESPONSE_FILE" --write-out '%{http_code}' \
        --connect-timeout "$CONNECT_TIMEOUT" --max-time "$REQUEST_TIMEOUT" \
        -X POST -H "Authorization: Bearer ${TOKEN}" \
        -F "image=@${IMAGE_FILE};type=image/jpeg" \
        -F "request_id=${REQUEST_ID}" \
        -F "device_id=${DEVICE_ID}" \
        -F "camera_id=${CAMERA_ID}" \
        -F "profile=behavior_guard" \
        -F "captured_at=${CAPTURED_AT}" \
        -F "trigger=periodic" \
        "$ENDPOINT" >"$STATUS_FILE" &
    ACTIVE_PID="$!"
    wait "$ACTIVE_PID"
    CURL_STATUS="$?"
    ACTIVE_PID=""
    if [ "$CURL_STATUS" -ne 0 ]; then
        echo "$(date '+%Y-%m-%d %H:%M:%S') Analysis job upload failed" >&2
        return 1
    fi
    HTTP_STATUS="$(cat "$STATUS_FILE")"
    case "$HTTP_STATUS" in
        200|202)
            echo "$(date '+%Y-%m-%d %H:%M:%S') Stream frame submitted: request_id=${REQUEST_ID} http_status=${HTTP_STATUS}"
            ;;
        *)
            echo "$(date '+%Y-%m-%d %H:%M:%S') Analysis job rejected: http_status=${HTTP_STATUS} response=$(cat "$RESPONSE_FILE" 2>/dev/null || true)" >&2
            return 1
            ;;
    esac
    FINISHED_AT="$(date +%s)"
    ELAPSED=$((FINISHED_AT - STARTED_AT))
    return 0
}

while :; do
    CYCLE_STARTED="$(date +%s)"
    STATUS=0
    sample_once || STATUS="$?"
    [ "$ONCE" -eq 0 ] || exit "$STATUS"
    CYCLE_FINISHED="$(date +%s)"
    ELAPSED=$((CYCLE_FINISHED - CYCLE_STARTED))
    if [ "$ELAPSED" -lt "$INTERVAL" ]; then
        sleep $((INTERVAL - ELAPSED))
    fi
done
