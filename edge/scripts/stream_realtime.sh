#!/bin/sh
set -eu

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
LOCK_HELPER="${EDGE_CAMERA_LOCK_HELPER:-${SCRIPT_DIR}/camera_lock.sh}"

if [ ! -r "$LOCK_HELPER" ]; then
    echo "Camera lock helper not found: $LOCK_HELPER" >&2
    exit 1
fi
. "$LOCK_HELPER"

DEVICE="${EDGE_CAMERA_DEVICE:-/dev/video1}"
WIDTH="${EDGE_REALTIME_WIDTH:-320}"
HEIGHT="${EDGE_REALTIME_HEIGHT:-240}"
CAPTURE_FPS="${EDGE_REALTIME_CAPTURE_FPS:-15}"
FPS="${EDGE_REALTIME_FPS:-15}"
BITRATE_KBPS="${EDGE_REALTIME_BITRATE_KBPS:-400}"
GOP="${EDGE_REALTIME_GOP:-15}"
PRESET="${EDGE_REALTIME_PRESET:-ultrafast}"
TUNE="${EDGE_REALTIME_TUNE:-zerolatency}"
TRANSPORT="${EDGE_RTSP_TRANSPORT:-tcp}"
RTSP_URL="${EDGE_RTSP_URL:-}"
DURATION="${EDGE_REALTIME_DURATION:-0}"
RECONNECT_SECONDS="${EDGE_REALTIME_RECONNECT_SECONDS:-2}"
MAX_RETRIES="${EDGE_REALTIME_MAX_RETRIES:-0}"
PID_FILE="${EDGE_REALTIME_PID_FILE:-/tmp/smart_video_edge_realtime.pid}"
FFMPEG_PID_FILE="${EDGE_REALTIME_FFMPEG_PID_FILE:-${PID_FILE}.ffmpeg}"
FFMPEG_BIN="${EDGE_FFMPEG_BIN:-ffmpeg}"
DRY_RUN=0
FFMPEG_PID=""

usage() {
    cat <<'EOF'
Usage: edge_stream_realtime [options]

Capture OV5640 YUYV frames, encode low-latency H.264, and publish to RTSP.

Options:
  --device PATH          V4L2 capture device (default: /dev/video1)
  --width PIXELS         Capture width (default: 320)
  --height PIXELS        Capture height (default: 240)
  --capture-fps FPS      V4L2 capture frame rate (default: 15)
  --fps FPS              Encoded output frame rate (default: 15)
  --bitrate-kbps RATE    H.264 target bitrate in kb/s (default: 400)
  --gop FRAMES           H.264 keyframe interval (default: 15)
  --preset NAME          libx264 preset (default: ultrafast)
  --tune NAME            libx264 tune (default: zerolatency)
  --transport tcp|udp    RTSP transport (default: tcp)
  --rtsp-url URL         Upstream RTSP publish URL (required)
  --duration SECONDS     Stop after N seconds; 0 runs until stopped
  --reconnect-seconds N  Delay after a failed publish (default: 2)
  --max-retries COUNT    Failed-publish retries; 0 retries forever
  --pid-file PATH        Runtime PID file
  --dry-run              Print resolved settings without accessing hardware
  -h, --help             Show this help
EOF
}

require_value() {
    if [ "$#" -lt 2 ]; then
        echo "Missing value for $1" >&2
        exit 2
    fi
}

while [ "$#" -gt 0 ]; do
    case "$1" in
        --device)
            require_value "$@"
            DEVICE="$2"
            shift 2
            ;;
        --width)
            require_value "$@"
            WIDTH="$2"
            shift 2
            ;;
        --height)
            require_value "$@"
            HEIGHT="$2"
            shift 2
            ;;
        --fps)
            require_value "$@"
            FPS="$2"
            shift 2
            ;;
        --capture-fps)
            require_value "$@"
            CAPTURE_FPS="$2"
            shift 2
            ;;
        --bitrate-kbps)
            require_value "$@"
            BITRATE_KBPS="$2"
            shift 2
            ;;
        --gop)
            require_value "$@"
            GOP="$2"
            shift 2
            ;;
        --preset)
            require_value "$@"
            PRESET="$2"
            shift 2
            ;;
        --tune)
            require_value "$@"
            TUNE="$2"
            shift 2
            ;;
        --transport)
            require_value "$@"
            TRANSPORT="$2"
            shift 2
            ;;
        --rtsp-url)
            require_value "$@"
            RTSP_URL="$2"
            shift 2
            ;;
        --duration)
            require_value "$@"
            DURATION="$2"
            shift 2
            ;;
        --reconnect-seconds)
            require_value "$@"
            RECONNECT_SECONDS="$2"
            shift 2
            ;;
        --max-retries)
            require_value "$@"
            MAX_RETRIES="$2"
            shift 2
            ;;
        --pid-file)
            require_value "$@"
            PID_FILE="$2"
            shift 2
            ;;
        --dry-run)
            DRY_RUN=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

validate_uint() {
    NAME="$1"
    VALUE="$2"
    case "$VALUE" in
        ''|*[!0-9]*)
            echo "$NAME must be a non-negative integer: $VALUE" >&2
            exit 2
            ;;
    esac
}

validate_positive_uint() {
    validate_uint "$1" "$2"
    if [ "$2" -eq 0 ]; then
        echo "$1 must be greater than zero" >&2
        exit 2
    fi
}

validate_positive_uint width "$WIDTH"
validate_positive_uint height "$HEIGHT"
validate_positive_uint capture-fps "$CAPTURE_FPS"
validate_positive_uint fps "$FPS"
validate_positive_uint bitrate-kbps "$BITRATE_KBPS"
validate_positive_uint gop "$GOP"
validate_uint duration "$DURATION"
validate_uint reconnect-seconds "$RECONNECT_SECONDS"
validate_uint max-retries "$MAX_RETRIES"

case "$TRANSPORT" in
    tcp|udp)
        ;;
    *)
        echo "transport must be tcp or udp: $TRANSPORT" >&2
        exit 2
        ;;
esac

case "$RTSP_URL" in
    rtsp://*)
        ;;
    '')
        echo "RTSP publish URL is required; use --rtsp-url or EDGE_RTSP_URL" >&2
        exit 2
        ;;
    *)
        echo "RTSP publish URL must start with rtsp://: $RTSP_URL" >&2
        exit 2
        ;;
esac

if [ "$DRY_RUN" -eq 1 ]; then
    echo "device=$DEVICE"
    echo "size=${WIDTH}x${HEIGHT}"
    echo "capture_fps=$CAPTURE_FPS"
    echo "fps=$FPS"
    echo "bitrate_kbps=$BITRATE_KBPS"
    echo "gop=$GOP"
    echo "preset=$PRESET"
    echo "tune=$TUNE"
    echo "transport=$TRANSPORT"
    echo "rtsp_url=$RTSP_URL"
    echo "duration=$DURATION"
    echo "reconnect_seconds=$RECONNECT_SECONDS"
    echo "max_retries=$MAX_RETRIES"
    echo "pid_file=$PID_FILE"
    echo "ffmpeg_pid_file=$FFMPEG_PID_FILE"
    echo "ffmpeg_bin=$FFMPEG_BIN"
    exit 0
fi

for TOOL in cat dirname mkdir rm rmdir sleep; do
    if ! command -v "$TOOL" >/dev/null 2>&1; then
        echo "Required command not found: $TOOL" >&2
        exit 1
    fi
done

if ! command -v "$FFMPEG_BIN" >/dev/null 2>&1; then
    echo "Required FFmpeg command not found: $FFMPEG_BIN" >&2
    exit 1
fi

if [ ! -c "$DEVICE" ]; then
    echo "Capture device is not a character device: $DEVICE" >&2
    exit 1
fi

cleanup() {
    STATUS="$?"
    trap - 0 1 2 15

    if [ -n "$FFMPEG_PID" ] && kill -0 "$FFMPEG_PID" 2>/dev/null; then
        kill "$FFMPEG_PID" 2>/dev/null || true
        wait "$FFMPEG_PID" 2>/dev/null || true
    fi

    if [ -r "$FFMPEG_PID_FILE" ] && [ "$(cat "$FFMPEG_PID_FILE" 2>/dev/null || true)" = "$FFMPEG_PID" ]; then
        rm -f "$FFMPEG_PID_FILE"
    fi

    if [ -r "$PID_FILE" ] && [ "$(cat "$PID_FILE" 2>/dev/null || true)" = "$$" ]; then
        rm -f "$PID_FILE"
    fi
    edge_camera_lock_release
    return "$STATUS"
}

trap cleanup 0
trap 'exit 129' 1
trap 'exit 130' 2
trap 'exit 143' 15

PID_DIR="$(dirname -- "$PID_FILE")"
FFMPEG_PID_DIR="$(dirname -- "$FFMPEG_PID_FILE")"
mkdir -p "$PID_DIR" "$FFMPEG_PID_DIR"

if [ -r "$PID_FILE" ]; then
    OLD_PID="$(cat "$PID_FILE" 2>/dev/null || true)"
    case "$OLD_PID" in
        ''|*[!0-9]*)
            OLD_PID=""
            ;;
    esac
    if [ -n "$OLD_PID" ] && kill -0 "$OLD_PID" 2>/dev/null; then
        echo "Realtime stream is already running: pid=$OLD_PID" >&2
        exit 1
    fi
    rm -f "$PID_FILE"
fi

if [ -r "$FFMPEG_PID_FILE" ]; then
    OLD_FFMPEG_PID="$(cat "$FFMPEG_PID_FILE" 2>/dev/null || true)"
    case "$OLD_FFMPEG_PID" in
        ''|*[!0-9]*)
            OLD_FFMPEG_PID=""
            ;;
    esac

    if [ -n "$OLD_FFMPEG_PID" ] && kill -0 "$OLD_FFMPEG_PID" 2>/dev/null; then
        echo "Stopping stale FFmpeg process: pid=$OLD_FFMPEG_PID"
        kill "$OLD_FFMPEG_PID" 2>/dev/null || true

        WAITED=0
        while kill -0 "$OLD_FFMPEG_PID" 2>/dev/null && [ "$WAITED" -lt 5 ]; do
            sleep 1
            WAITED=$((WAITED + 1))
        done

        if kill -0 "$OLD_FFMPEG_PID" 2>/dev/null; then
            kill -KILL "$OLD_FFMPEG_PID" 2>/dev/null || true
        fi
    fi
    rm -f "$FFMPEG_PID_FILE"
fi

edge_camera_lock_acquire realtime
printf '%s\n' "$$" > "$PID_FILE"

set -- "$FFMPEG_BIN" \
    -hide_banner \
    -f v4l2 \
    -framerate "$CAPTURE_FPS" \
    -video_size "${WIDTH}x${HEIGHT}" \
    -input_format yuyv422 \
    -i "$DEVICE" \
    -an \
    -vsync 0 \
    -vf "fps=${FPS}" \
    -c:v libx264 \
    -preset "$PRESET" \
    -tune "$TUNE" \
    -pix_fmt yuv420p \
    -b:v "${BITRATE_KBPS}k" \
    -maxrate "${BITRATE_KBPS}k" \
    -bufsize "${BITRATE_KBPS}k" \
    -g "$GOP" \
    -bf 0

if [ "$DURATION" -gt 0 ]; then
    set -- "$@" -t "$DURATION"
fi

set -- "$@" \
    -rtsp_transport "$TRANSPORT" \
    -f rtsp \
    "$RTSP_URL"

FAILURES=0
while :; do
    echo "Publishing ${WIDTH}x${HEIGHT}@${FPS} H.264 to $RTSP_URL"
    "$@" &
    FFMPEG_PID="$!"
    printf '%s\n' "$FFMPEG_PID" > "$FFMPEG_PID_FILE"

    set +e
    wait "$FFMPEG_PID"
    STATUS="$?"
    set -e
    if [ "$(cat "$FFMPEG_PID_FILE" 2>/dev/null || true)" = "$FFMPEG_PID" ]; then
        rm -f "$FFMPEG_PID_FILE"
    fi
    FFMPEG_PID=""

    if [ "$STATUS" -eq 0 ]; then
        exit 0
    fi

    FAILURES=$((FAILURES + 1))
    if [ "$MAX_RETRIES" -gt 0 ] && [ "$FAILURES" -gt "$MAX_RETRIES" ]; then
        echo "RTSP publish failed after ${FAILURES} attempts: status=$STATUS" >&2
        exit "$STATUS"
    fi

    echo "RTSP publish failed: status=$STATUS; retrying in ${RECONNECT_SECONDS}s" >&2
    sleep "$RECONNECT_SECONDS"
done
