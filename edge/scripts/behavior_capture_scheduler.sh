#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
ENV_FILE="${EDGE_UPLOAD_ENV_FILE:-${BASE_DIR}/config/edge-upload.env}"
[ ! -r "$ENV_FILE" ] || . "$ENV_FILE"
CAPTURE_COMMAND="${BASE_DIR}/bin/edge_capture_and_enqueue"
INTERVAL="${EDGE_CAPTURE_INTERVAL_SECONDS:-5}"
ONCE=0
DRY_RUN=0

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

if [ "$DRY_RUN" -eq 1 ]; then
    echo "profile=behavior_guard interval_seconds=${INTERVAL} command=${CAPTURE_COMMAND}"
    exit 0
fi
[ -x "$CAPTURE_COMMAND" ] || { echo "capture command is not executable: ${CAPTURE_COMMAND}" >&2; exit 1; }

while :; do
    EDGE_PRODUCT_PROFILE=behavior_guard EDGE_CAPTURE_TRIGGER=periodic "$CAPTURE_COMMAND" ||
        echo "Periodic capture failed; upload queue remains available for later retries" >&2
    [ "$ONCE" -eq 1 ] && exit 0
    sleep "$INTERVAL"
done
