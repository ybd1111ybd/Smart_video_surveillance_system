#!/bin/sh

EDGE_CAMERA_LOCK_DIR="${EDGE_CAMERA_LOCK_DIR:-/tmp/smart_video_edge_camera.lock}"
EDGE_CAMERA_LOCK_HELD=0

edge_camera_lock_owner_pid() {
    if [ -r "${EDGE_CAMERA_LOCK_DIR}/pid" ]; then
        cat "${EDGE_CAMERA_LOCK_DIR}/pid" 2>/dev/null || true
    fi
}

edge_camera_lock_owner_mode() {
    if [ -r "${EDGE_CAMERA_LOCK_DIR}/mode" ]; then
        cat "${EDGE_CAMERA_LOCK_DIR}/mode" 2>/dev/null || true
    fi
}

edge_camera_lock_acquire() {
    MODE="$1"

    if ! mkdir "$EDGE_CAMERA_LOCK_DIR" 2>/dev/null; then
        OWNER_PID="$(edge_camera_lock_owner_pid)"
        OWNER_MODE="$(edge_camera_lock_owner_mode)"

        case "$OWNER_PID" in
            ''|*[!0-9]*)
                OWNER_PID=""
                ;;
        esac

        if [ -n "$OWNER_PID" ] && kill -0 "$OWNER_PID" 2>/dev/null; then
            echo "Camera is busy: mode=${OWNER_MODE:-unknown}, pid=${OWNER_PID}" >&2
            return 1
        fi

        rm -f "${EDGE_CAMERA_LOCK_DIR}/pid" "${EDGE_CAMERA_LOCK_DIR}/mode"
        if ! rmdir "$EDGE_CAMERA_LOCK_DIR" 2>/dev/null || ! mkdir "$EDGE_CAMERA_LOCK_DIR" 2>/dev/null; then
            echo "Unable to recover camera lock: $EDGE_CAMERA_LOCK_DIR" >&2
            return 1
        fi
    fi

    printf '%s\n' "$$" > "${EDGE_CAMERA_LOCK_DIR}/pid"
    printf '%s\n' "$MODE" > "${EDGE_CAMERA_LOCK_DIR}/mode"
    EDGE_CAMERA_LOCK_HELD=1
}

edge_camera_lock_release() {
    if [ "$EDGE_CAMERA_LOCK_HELD" -ne 1 ]; then
        return 0
    fi

    OWNER_PID="$(edge_camera_lock_owner_pid)"
    if [ "$OWNER_PID" = "$$" ]; then
        rm -f "${EDGE_CAMERA_LOCK_DIR}/pid" "${EDGE_CAMERA_LOCK_DIR}/mode"
        rmdir "$EDGE_CAMERA_LOCK_DIR" 2>/dev/null || true
    fi
    EDGE_CAMERA_LOCK_HELD=0
}
