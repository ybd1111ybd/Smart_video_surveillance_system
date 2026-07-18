#!/bin/sh
set -eu

DEPLOY_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
ENV_FILE="${SVSS_SYSTEM_ENV_FILE:-${DEPLOY_DIR}/system.env}"
[ ! -r "$ENV_FILE" ] || . "$ENV_FILE"

AI_DIR="${SVSS_AI_DEPLOY_DIR:-${DEPLOY_DIR}/ai_server}"
MEDIAMTX_CONTAINER="${SVSS_MEDIAMTX_CONTAINER:-svss-mediamtx}"
MEDIAMTX_IMAGE="${SVSS_MEDIAMTX_IMAGE:-bluenviron/mediamtx:latest}"
BOARD_ENABLED="${SVSS_BOARD_ENABLED:-1}"
BOARD_HOST="${SVSS_BOARD_HOST:-169.254.219.210}"
BOARD_USER="${SVSS_BOARD_USER:-root}"
BOARD_ROOT="${SVSS_BOARD_ROOT:-/tmp/smart_video_edge}"
BOARD_TIMESLICE_ENABLED="${SVSS_BOARD_TIMESLICE_ENABLED:-0}"
HOST_EDGE_IP="${SVSS_HOST_EDGE_IP:-169.254.238.47}"
RTSP_URL="${SVSS_RTSP_PUBLISH_URL:-rtsp://${HOST_EDGE_IP}:8554/live}"
DASHBOARD_URL="${SVSS_DASHBOARD_URL:-http://127.0.0.1:8080/}"
DOCKER_HELPER_DIR="${SVSS_DOCKER_HELPER_DIR:-/mnt/c/Program Files/Docker/Docker/resources/bin}"

if [ -d "$DOCKER_HELPER_DIR" ]; then
    PATH="${PATH}:${DOCKER_HELPER_DIR}"
fi
export PATH

case "$BOARD_ENABLED" in
    0|1) ;;
    *) echo "SVSS_BOARD_ENABLED must be 0 or 1" >&2; exit 2 ;;
esac
case "$BOARD_TIMESLICE_ENABLED" in
    0|1) ;;
    *) echo "SVSS_BOARD_TIMESLICE_ENABLED must be 0 or 1" >&2; exit 2 ;;
esac

board_exec() {
    ssh -o BatchMode=yes -o ConnectTimeout=5 \
        -o HostKeyAlgorithms=+ssh-rsa \
        "${BOARD_USER}@${BOARD_HOST}" "$1"
}

start_server() {
    if [ "$BOARD_TIMESLICE_ENABLED" -eq 1 ]; then
        SVSS_STREAM_SAMPLER_ENABLED_OVERRIDE=0 "${AI_DIR}/scripts/start.sh"
    else
        SVSS_STREAM_SAMPLER_ENABLED_OVERRIDE=1 "${AI_DIR}/scripts/start.sh"
    fi
}

stop_server() {
    "${AI_DIR}/scripts/stop.sh"
}

start_mediamtx() {
    command -v docker >/dev/null 2>&1 || {
        echo "docker is required to start MediaMTX" >&2
        return 1
    }
    docker info >/dev/null
    docker rm -f "$MEDIAMTX_CONTAINER" >/dev/null 2>&1 || true
    docker run -d --name "$MEDIAMTX_CONTAINER" \
        -p 8554:8554 \
        -p 8889:8889 \
        -p 8189:8189/udp \
        -e MTX_WEBRTCADDITIONALHOSTS=127.0.0.1 \
        "$MEDIAMTX_IMAGE" >/dev/null

    ATTEMPTS=0
    while [ "$ATTEMPTS" -lt 10 ]; do
        if docker logs "$MEDIAMTX_CONTAINER" 2>&1 |
                grep -q "RTSP.*listener opened.*8554"; then
            echo "MediaMTX started: RTSP=8554 WebRTC=8889 ICE=8189/udp"
            return 0
        fi
        sleep 1
        ATTEMPTS=$((ATTEMPTS + 1))
    done
    echo "MediaMTX did not become ready; inspect: docker logs ${MEDIAMTX_CONTAINER}" >&2
    return 1
}

stop_mediamtx() {
    if command -v docker >/dev/null 2>&1 &&
            docker inspect "$MEDIAMTX_CONTAINER" >/dev/null 2>&1; then
        docker stop "$MEDIAMTX_CONTAINER" >/dev/null
        echo "MediaMTX stopped."
    else
        echo "MediaMTX is not present."
    fi
}

start_board() {
    [ "$BOARD_ENABLED" -eq 1 ] || {
        echo "Board start skipped (SVSS_BOARD_ENABLED=0)."
        return 0
    }
    board_exec "set -eu
        [ -x '${BOARD_ROOT}/scripts/start.sh' ]
        mkdir -p '${BOARD_ROOT}/logs'

        if [ -x /etc/init.d/smart-video-edge-wifi ]; then
            /etc/init.d/smart-video-edge-wifi start
        fi

        if [ -x /etc/init.d/smart-video-edge-realtime ] &&
           [ -x /etc/init.d/smart-video-edge-uploader ] &&
           [ -x /etc/init.d/smart-video-edge-capture ]; then
            /etc/init.d/smart-video-edge-realtime start
            /etc/init.d/smart-video-edge-uploader start
            if [ '${BOARD_TIMESLICE_ENABLED}' -eq 1 ]; then
                /etc/init.d/smart-video-edge-capture start
                echo 'Board edge stack started: realtime + uploader + time-sliced capture'
            else
                /etc/init.d/smart-video-edge-capture stop >/dev/null 2>&1 || true
                echo 'Board edge stack started: realtime + uploader; time-sliced capture disabled'
            fi
            exit 0
        fi

        if [ -x /etc/init.d/smart-video-edge-capture ]; then
            /etc/init.d/smart-video-edge-capture stop >/dev/null 2>&1 || true
        fi
        if [ -x /etc/init.d/smart-video-edge-realtime ]; then
            /etc/init.d/smart-video-edge-realtime stop >/dev/null 2>&1 || true
        fi
        echo 'Warning: complete SysV edge stack is not installed; starting temporary realtime only' >&2
        cd '${BOARD_ROOT}'
        scripts/stop.sh >/dev/null 2>&1 || true
        nohup scripts/start.sh realtime --rtsp-url '${RTSP_URL}' \
            >logs/system-realtime.log 2>&1 </dev/null &
        sleep 2
        test -s logs/edge_realtime.pid
        PID=\$(cat logs/edge_realtime.pid)
        kill -0 \"\$PID\"
        echo \"Board realtime started: pid=\$PID url=${RTSP_URL}\""
}

stop_board() {
    [ "$BOARD_ENABLED" -eq 1 ] || {
        echo "Board stop skipped (SVSS_BOARD_ENABLED=0)."
        return 0
    }
    if ! board_exec "
        if [ -x /etc/init.d/smart-video-edge-capture ]; then
            /etc/init.d/smart-video-edge-capture stop >/dev/null 2>&1 || true
        fi
        if [ -x /etc/init.d/smart-video-edge-uploader ]; then
            /etc/init.d/smart-video-edge-uploader stop >/dev/null 2>&1 || true
        fi
        if [ -x /etc/init.d/smart-video-edge-realtime ]; then
            /etc/init.d/smart-video-edge-realtime stop >/dev/null 2>&1 || true
        fi
        if [ -x '${BOARD_ROOT}/scripts/stop.sh' ]; then
            cd '${BOARD_ROOT}'
            scripts/stop.sh
        fi
        if [ -x /etc/init.d/smart-video-edge-wifi ]; then
            /etc/init.d/smart-video-edge-wifi stop >/dev/null 2>&1 || true
        fi"; then
        echo "Warning: board is unreachable or realtime stop failed." >&2
    fi
}

status_server() {
    PID_FILE="${AI_DIR}/logs/image-job-server.pid"
    if [ -r "$PID_FILE" ] && kill -0 "$(cat "$PID_FILE")" 2>/dev/null; then
        echo "Behavior server: running (pid=$(cat "$PID_FILE"))"
    else
        echo "Behavior server: stopped"
    fi
    SAMPLER_PID_FILE="${AI_DIR}/logs/rtsp-frame-sampler.pid"
    if [ -r "$SAMPLER_PID_FILE" ] && kill -0 "$(cat "$SAMPLER_PID_FILE")" 2>/dev/null; then
        echo "RTSP frame sampler: running (pid=$(cat "$SAMPLER_PID_FILE"))"
    else
        echo "RTSP frame sampler: stopped"
    fi
}

status_mediamtx() {
    if command -v docker >/dev/null 2>&1 &&
            [ "$(docker inspect -f '{{.State.Running}}' "$MEDIAMTX_CONTAINER" 2>/dev/null || true)" = "true" ]; then
        echo "MediaMTX: running"
    else
        echo "MediaMTX: stopped"
    fi
}

status_board() {
    [ "$BOARD_ENABLED" -eq 1 ] || {
        echo "Board realtime: disabled"
        return 0
    }
    if ! board_exec "
        if [ -x /etc/init.d/smart-video-edge-wifi ]; then
            /etc/init.d/smart-video-edge-wifi status || true
        fi
        if [ -x /etc/init.d/smart-video-edge-realtime ] &&
           [ -x /etc/init.d/smart-video-edge-uploader ] &&
           [ -x /etc/init.d/smart-video-edge-capture ]; then
            /etc/init.d/smart-video-edge-realtime status || true
            /etc/init.d/smart-video-edge-uploader status || true
            /etc/init.d/smart-video-edge-capture status || true
            exit 0
        fi
        PID_FILE='${BOARD_ROOT}/logs/edge_realtime.pid'
        if [ -r \"\$PID_FILE\" ] && kill -0 \"\$(cat \"\$PID_FILE\")\" 2>/dev/null; then
            echo \"Board realtime: running (pid=\$(cat \"\$PID_FILE\"))\"
        else
            echo 'Board realtime: stopped'
        fi"; then
        echo "Board realtime: unreachable"
    fi
}

start_all() {
    start_server
    if ! start_mediamtx; then
        stop_server || true
        return 1
    fi
    if ! start_board; then
        stop_mediamtx || true
        stop_server || true
        return 1
    fi
    echo "Smart video system started."
    echo "Dashboard: ${DASHBOARD_URL}"
}

stop_all() {
    stop_board
    stop_mediamtx
    stop_server
    echo "Smart video system stopped."
}

status_all() {
    status_server
    status_mediamtx
    status_board
    echo "Dashboard: ${DASHBOARD_URL}"
}

usage() {
    echo "Usage: $0 {start|stop|restart|status}" >&2
}

case "${1:-}" in
    start) start_all ;;
    stop) stop_all ;;
    restart) stop_all; start_all ;;
    status) status_all ;;
    *) usage; exit 2 ;;
esac
