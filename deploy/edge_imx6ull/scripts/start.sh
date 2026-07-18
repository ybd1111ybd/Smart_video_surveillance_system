#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
MODE="${1:-snapshot}"
EDGE_CAMERA_LOCK_DIR="${EDGE_CAMERA_LOCK_DIR:-${BASE_DIR}/logs/camera.lock}"
EDGE_REALTIME_PID_FILE="${EDGE_REALTIME_PID_FILE:-${BASE_DIR}/logs/edge_realtime.pid}"
export EDGE_CAMERA_LOCK_DIR EDGE_REALTIME_PID_FILE

usage() {
    cat <<'EOF'
Usage: start.sh <wifi|snapshot|snapshot-enqueue|capture-scheduler|realtime|upload-enqueue|upload-drain|upload-run> [mode options]

Modes:
  wifi        Provision and connect wlan0 through ConnMan
  snapshot    Capture one high-resolution JPEG (default)
  snapshot-enqueue  Capture one JPEG and atomically add it to the upload queue
  capture-scheduler Periodically pause realtime, capture a JPEG, and resume realtime
  realtime    Publish low-resolution H.264 to an upstream RTSP server
  upload-enqueue  Atomically add an existing JPEG to the offline upload queue
  upload-drain    Attempt each due upload once
  upload-run      Continuously retry queued uploads
EOF
}

case "$MODE" in
    wifi)
        shift || true
        WIFI_BIN="${BASE_DIR}/bin/edge_wifi_manager"
        if [ ! -x "$WIFI_BIN" ]; then
            echo "Missing WiFi manager: $WIFI_BIN" >&2
            exit 1
        fi
        exec "$WIFI_BIN" start "$@"
        ;;
    snapshot)
        shift || true
        SNAPSHOT_BIN="${BASE_DIR}/bin/edge_capture_snapshot"
        if [ ! -x "$SNAPSHOT_BIN" ]; then
            echo "Missing edge snapshot tool: $SNAPSHOT_BIN" >&2
            echo "Build it with: cmake -S . -B build/edge -DBUILD_EDGE=ON && cmake --build build/edge" >&2
            exit 1
        fi
        EDGE_SNAPSHOT_DIR="${EDGE_SNAPSHOT_DIR:-${BASE_DIR}/snapshots}"
        export EDGE_SNAPSHOT_DIR
        exec "$SNAPSHOT_BIN" "$@"
        ;;
    realtime)
        shift || true
        REALTIME_BIN="${BASE_DIR}/bin/edge_stream_realtime"
        if [ ! -x "$REALTIME_BIN" ]; then
            echo "Missing edge realtime tool: $REALTIME_BIN" >&2
            echo "Build it with: cmake -S . -B build/edge -DBUILD_EDGE=ON && cmake --build build/edge" >&2
            exit 1
        fi
        exec "$REALTIME_BIN" "$@"
        ;;
    snapshot-enqueue)
        shift || true
        CAPTURE_QUEUE_BIN="${BASE_DIR}/bin/edge_capture_and_enqueue"
        if [ ! -x "$CAPTURE_QUEUE_BIN" ]; then
            echo "Missing capture-and-enqueue tool: $CAPTURE_QUEUE_BIN" >&2
            exit 1
        fi
        exec "$CAPTURE_QUEUE_BIN" "$@"
        ;;
    capture-scheduler)
        shift || true
        SCHEDULER_BIN="${BASE_DIR}/bin/edge_behavior_capture_scheduler"
        if [ ! -x "$SCHEDULER_BIN" ]; then
            echo "Missing capture scheduler: $SCHEDULER_BIN" >&2
            exit 1
        fi
        exec "$SCHEDULER_BIN" "$@"
        ;;
    upload-enqueue|upload-drain|upload-run)
        UPLOAD_COMMAND="${MODE#upload-}"
        shift || true
        UPLOADER_BIN="${BASE_DIR}/bin/edge_image_uploader"
        if [ ! -x "$UPLOADER_BIN" ]; then
            echo "Missing edge image uploader: $UPLOADER_BIN" >&2
            exit 1
        fi
        exec "$UPLOADER_BIN" "$UPLOAD_COMMAND" "$@"
        ;;
    -h|--help|help)
        usage
        ;;
    *)
        echo "Unknown edge mode: $MODE" >&2
        usage >&2
        exit 2
        ;;
esac
