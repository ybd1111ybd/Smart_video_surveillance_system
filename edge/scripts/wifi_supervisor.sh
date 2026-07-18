#!/bin/sh
set -u

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
DEFAULT_BASE_DIR="$(CDPATH= cd -- "${SCRIPT_DIR}/.." && pwd)"
BASE_DIR="${EDGE_INSTALL_DIR:-$DEFAULT_BASE_DIR}"
ENV_FILE="${EDGE_WIFI_ENV_FILE:-${BASE_DIR}/config/edge-wifi.env}"
MANAGER="${EDGE_WIFI_MANAGER_BIN:-${BASE_DIR}/bin/edge_wifi_manager}"
LOG_FILE="${EDGE_WIFI_SUPERVISOR_LOG_FILE:-${BASE_DIR}/logs/edge-wifi-supervisor.log}"
CHECK_SECONDS="${EDGE_WIFI_SUPERVISOR_CHECK_SECONDS:-10}"
RETRY_SECONDS="${EDGE_WIFI_SUPERVISOR_RETRY_SECONDS:-5}"
ACTIVE_PID=""
STOPPING=0
LAST_STATE=""

[ ! -r "$ENV_FILE" ] || . "$ENV_FILE"
CHECK_SECONDS="${EDGE_WIFI_SUPERVISOR_CHECK_SECONDS:-$CHECK_SECONDS}"
RETRY_SECONDS="${EDGE_WIFI_SUPERVISOR_RETRY_SECONDS:-$RETRY_SECONDS}"

validate_uint() {
    case "$2" in
        ''|*[!0-9]*) echo "$1 must be a non-negative integer: $2" >&2; exit 2 ;;
    esac
}

validate_uint EDGE_WIFI_SUPERVISOR_CHECK_SECONDS "$CHECK_SECONDS"
validate_uint EDGE_WIFI_SUPERVISOR_RETRY_SECONDS "$RETRY_SECONDS"
[ -x "$MANAGER" ] || { echo "WiFi manager is unavailable: $MANAGER" >&2; exit 2; }

mkdir -p "$(dirname -- "$LOG_FILE")"
exec >>"$LOG_FILE" 2>&1

log() {
    printf '%s %s\n' "$(date '+%Y-%m-%d %H:%M:%S')" "$*"
}

transition() {
    STATE="$1"
    shift
    if [ "$STATE" != "$LAST_STATE" ]; then
        log "$*"
        LAST_STATE="$STATE"
    fi
}

request_stop() {
    STOPPING=1
    if [ -n "$ACTIVE_PID" ] && kill -0 "$ACTIVE_PID" 2>/dev/null; then
        kill "$ACTIVE_PID" 2>/dev/null || true
    fi
}

sleep_interruptible() {
    sleep "$1" &
    ACTIVE_PID="$!"
    wait "$ACTIVE_PID" 2>/dev/null || true
    ACTIVE_PID=""
}

trap request_stop 1 2 15
log "WiFi supervisor started"

while [ "$STOPPING" -eq 0 ]; do
    "$MANAGER" status >/dev/null 2>&1
    STATUS="$?"

    case "$STATUS" in
        0)
            transition connected "WiFi link and server check are healthy"
            sleep_interruptible "$CHECK_SECONDS"
            ;;
        4)
            transition server-unreachable "WiFi link is up but the configured server check failed; keeping the interface"
            sleep_interruptible "$CHECK_SECONDS"
            ;;
        3)
            transition disconnected "WiFi is disconnected; starting recovery"
            "$MANAGER" start &
            ACTIVE_PID="$!"
            wait "$ACTIVE_PID" 2>/dev/null
            STATUS="$?"
            ACTIVE_PID=""

            if [ "$STOPPING" -eq 1 ]; then
                break
            fi
            if [ "$STATUS" -eq 0 ]; then
                transition recovered "WiFi recovery completed"
                continue
            fi
            if [ "$STATUS" -eq 2 ]; then
                log "WiFi configuration error; supervisor is stopping"
                exit 2
            fi
            transition recovery-failed "WiFi recovery failed: status=$STATUS; retrying in ${RETRY_SECONDS}s"
            sleep_interruptible "$RETRY_SECONDS"
            ;;
        2)
            log "WiFi manager configuration error; supervisor is stopping"
            exit 2
            ;;
        *)
            transition check-failed "WiFi status check failed: status=$STATUS; retrying in ${RETRY_SECONDS}s"
            sleep_interruptible "$RETRY_SECONDS"
            ;;
    esac
done

log "WiFi supervisor stopped"
exit 0
