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
WIDTH="${EDGE_SNAPSHOT_WIDTH:-2592}"
HEIGHT="${EDGE_SNAPSHOT_HEIGHT:-1944}"
FPS="${EDGE_SNAPSHOT_FPS:-15}"
SKIP_FRAMES="${EDGE_SNAPSHOT_SKIP_FRAMES:-15}"
MMAP_BUFFERS="${EDGE_SNAPSHOT_MMAP_BUFFERS:-3}"
JPEG_QUALITY="${EDGE_SNAPSHOT_JPEG_QUALITY:-3}"
OUTPUT=""
DRY_RUN=0

usage() {
    cat <<'EOF'
Usage: edge_capture_snapshot [options]

Capture one OV5640 YUYV frame and convert it to JPEG.

Options:
  --device PATH          V4L2 capture device (default: /dev/video1)
  --width PIXELS         Capture width (default: 2592)
  --height PIXELS        Capture height (default: 1944)
  --fps FPS              Requested sensor frame rate (default: 15)
  --skip-frames COUNT    Frames skipped before capture (default: 15)
  --mmap-buffers COUNT   V4L2 mmap buffer count (default: 3)
  --jpeg-quality VALUE   FFmpeg JPEG q:v value (default: 3)
  --output PATH          JPEG output path
  --dry-run              Print resolved settings without accessing hardware
  -h, --help             Show this help

If --output is omitted, the image is written below EDGE_SNAPSHOT_DIR or /tmp.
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
        --skip-frames)
            require_value "$@"
            SKIP_FRAMES="$2"
            shift 2
            ;;
        --mmap-buffers)
            require_value "$@"
            MMAP_BUFFERS="$2"
            shift 2
            ;;
        --jpeg-quality)
            require_value "$@"
            JPEG_QUALITY="$2"
            shift 2
            ;;
        --output)
            require_value "$@"
            OUTPUT="$2"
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
validate_positive_uint fps "$FPS"
validate_uint skip-frames "$SKIP_FRAMES"
validate_positive_uint mmap-buffers "$MMAP_BUFFERS"
validate_positive_uint jpeg-quality "$JPEG_QUALITY"

if [ -z "$OUTPUT" ]; then
    OUTPUT_DIR="${EDGE_SNAPSHOT_DIR:-/tmp}"
    OUTPUT="${OUTPUT_DIR}/snapshot_$(date +%Y%m%d_%H%M%S).jpg"
fi

EXPECTED_BYTES=$((WIDTH * HEIGHT * 2))

if [ "$DRY_RUN" -eq 1 ]; then
    echo "device=$DEVICE"
    echo "size=${WIDTH}x${HEIGHT}"
    echo "requested_fps=$FPS"
    echo "skip_frames=$SKIP_FRAMES"
    echo "mmap_buffers=$MMAP_BUFFERS"
    echo "jpeg_quality=$JPEG_QUALITY"
    echo "expected_raw_bytes=$EXPECTED_BYTES"
    echo "output=$OUTPUT"
    exit 0
fi

for TOOL in v4l2-ctl ffmpeg wc cat mkdir dirname mv rm rmdir tr; do
    if ! command -v "$TOOL" >/dev/null 2>&1; then
        echo "Required command not found: $TOOL" >&2
        exit 1
    fi
done

if [ ! -c "$DEVICE" ]; then
    echo "Capture device is not a character device: $DEVICE" >&2
    exit 1
fi

OUTPUT_DIR="$(dirname -- "$OUTPUT")"
mkdir -p "$OUTPUT_DIR"

RAW_FILE="${TMPDIR:-/tmp}/edge_snapshot_$$.yuyv"
JPEG_TMP="${OUTPUT}.tmp.$$.jpg"

cleanup() {
    rm -f "$RAW_FILE" "$JPEG_TMP"
    edge_camera_lock_release
}
trap cleanup 0
trap 'exit 129' 1
trap 'exit 130' 2
trap 'exit 143' 15

edge_camera_lock_acquire snapshot

echo "Capturing ${WIDTH}x${HEIGHT} YUYV from ${DEVICE}"
v4l2-ctl -d "$DEVICE" \
    --set-fmt-video="width=${WIDTH},height=${HEIGHT},pixelformat=YUYV" \
    --set-parm="$FPS" \
    --stream-mmap="$MMAP_BUFFERS" \
    --stream-skip="$SKIP_FRAMES" \
    --stream-count=1 \
    --stream-to="$RAW_FILE"

ACTUAL_BYTES="$(wc -c < "$RAW_FILE" | tr -d '[:space:]')"
if [ "$ACTUAL_BYTES" -ne "$EXPECTED_BYTES" ]; then
    echo "Unexpected raw frame size: expected $EXPECTED_BYTES, got $ACTUAL_BYTES" >&2
    exit 1
fi

echo "Converting raw frame to JPEG"
ffmpeg -hide_banner -loglevel error \
    -f rawvideo \
    -pix_fmt yuyv422 \
    -s "${WIDTH}x${HEIGHT}" \
    -i "$RAW_FILE" \
    -frames:v 1 \
    -q:v "$JPEG_QUALITY" \
    -y "$JPEG_TMP"

if [ ! -s "$JPEG_TMP" ]; then
    echo "JPEG conversion did not produce a non-empty file" >&2
    exit 1
fi

mv -f "$JPEG_TMP" "$OUTPUT"
JPEG_BYTES="$(wc -c < "$OUTPUT" | tr -d '[:space:]')"
echo "Snapshot written: $OUTPUT (${JPEG_BYTES} bytes)"
