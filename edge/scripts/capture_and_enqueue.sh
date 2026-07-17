#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ENV_FILE="${EDGE_UPLOAD_ENV_FILE:-${BASE_DIR}/config/edge-upload.env}"
if [ -r "$ENV_FILE" ]; then
    # The environment file is root-owned deployment configuration.
    . "$ENV_FILE"
fi
CAPTURE_BIN="${BASE_DIR}/bin/edge_capture_snapshot"
UPLOADER_BIN="${BASE_DIR}/bin/edge_image_uploader"
QUEUE_DIR="${EDGE_UPLOAD_QUEUE_DIR:-/var/lib/smart_video/upload_queue}"
DEVICE_ID="${EDGE_DEVICE_ID:-}"
CAMERA_ID="${EDGE_CAMERA_ID:-1}"
PROFILE="${EDGE_PRODUCT_PROFILE:-behavior_guard}"
TRIGGER="${EDGE_CAPTURE_TRIGGER:-periodic}"

if [ ! -x "$CAPTURE_BIN" ] || [ ! -x "$UPLOADER_BIN" ]; then
    echo "Capture or uploader executable is missing below ${BASE_DIR}/bin" >&2
    exit 1
fi
case "$DEVICE_ID" in
    ''|*[!A-Za-z0-9._:-]*)
        echo "EDGE_DEVICE_ID must be a non-empty safe identifier" >&2
        exit 2
        ;;
esac

if [ -r /proc/sys/kernel/random/uuid ]; then
    UNIQUE_ID="$(cat /proc/sys/kernel/random/uuid | tr -d '\r\n')"
else
    UNIQUE_ID="$(date +%Y%m%d%H%M%S)-$$"
fi
REQUEST_ID="${DEVICE_ID}-${UNIQUE_ID}"
CAPTURED_AT="$(date '+%Y-%m-%d %H:%M:%S.000')"
STAGING_DIR="${EDGE_UPLOAD_STAGING_DIR:-${BASE_DIR}/snapshots/upload_staging}"
IMAGE_PATH="${STAGING_DIR}/${REQUEST_ID}.jpg"
mkdir -p "$STAGING_DIR"

cleanup() {
    rm -f "$IMAGE_PATH"
}
trap cleanup 0
trap 'exit 129' 1
trap 'exit 130' 2
trap 'exit 143' 15

"$CAPTURE_BIN" --output "$IMAGE_PATH" "$@"
"$UPLOADER_BIN" enqueue \
    --image "$IMAGE_PATH" \
    --request-id "$REQUEST_ID" \
    --device-id "$DEVICE_ID" \
    --camera-id "$CAMERA_ID" \
    --profile "$PROFILE" \
    --captured-at "$CAPTURED_AT" \
    --trigger "$TRIGGER" \
    --queue-dir "$QUEUE_DIR" \
    --max-jobs "${EDGE_UPLOAD_MAX_JOBS:-100}" \
    --max-bytes "${EDGE_UPLOAD_MAX_BYTES:-268435456}"

echo "Capture queued for upload: request_id=${REQUEST_ID}"
