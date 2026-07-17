#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ENV_FILE="${EDGE_UPLOAD_ENV_FILE:-${BASE_DIR}/config/edge-upload.env}"
UPLOADER_BIN="${BASE_DIR}/bin/edge_image_uploader"

if [ ! -r "$ENV_FILE" ]; then
    echo "Upload environment file is missing: $ENV_FILE" >&2
    exit 2
fi
# The environment file is root-owned deployment configuration.
. "$ENV_FILE"

: "${EDGE_UPLOAD_ENDPOINT:?EDGE_UPLOAD_ENDPOINT is required}"
: "${EDGE_DEVICE_TOKEN:?EDGE_DEVICE_TOKEN is required}"
if [ "$EDGE_DEVICE_TOKEN" = "replace-with-a-local-secret" ]; then
    echo "Refusing placeholder EDGE_DEVICE_TOKEN" >&2
    exit 2
fi
if [ ! -x "$UPLOADER_BIN" ]; then
    echo "Image uploader is missing: $UPLOADER_BIN" >&2
    exit 1
fi

mkdir -p "${BASE_DIR}/logs"
exec >>"${BASE_DIR}/logs/edge-uploader.log" 2>&1
echo "$(date '+%Y-%m-%d %H:%M:%S') uploader starting: endpoint=${EDGE_UPLOAD_ENDPOINT}"

export EDGE_DEVICE_TOKEN
exec "$UPLOADER_BIN" run \
    --endpoint "$EDGE_UPLOAD_ENDPOINT" \
    --queue-dir "${EDGE_UPLOAD_QUEUE_DIR:-/var/lib/smart_video/upload_queue}" \
    --max-jobs "${EDGE_UPLOAD_MAX_JOBS:-100}" \
    --max-bytes "${EDGE_UPLOAD_MAX_BYTES:-268435456}" \
    --base-delay "${EDGE_UPLOAD_BASE_DELAY_SECONDS:-2}" \
    --max-delay "${EDGE_UPLOAD_MAX_DELAY_SECONDS:-300}" \
    --connect-timeout "${EDGE_UPLOAD_CONNECT_TIMEOUT_SECONDS:-5}" \
    --io-timeout "${EDGE_UPLOAD_IO_TIMEOUT_SECONDS:-15}" \
    --poll-seconds "${EDGE_UPLOAD_POLL_SECONDS:-2}"
