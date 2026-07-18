#!/bin/sh
set -u

SCRIPT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)"
DEFAULT_BASE_DIR="$(CDPATH= cd -- "${SCRIPT_DIR}/.." && pwd)"
BASE_DIR="${EDGE_INSTALL_DIR:-$DEFAULT_BASE_DIR}"
ENV_FILE="${EDGE_WIFI_ENV_FILE:-${BASE_DIR}/config/edge-wifi.env}"
[ ! -r "$ENV_FILE" ] || . "$ENV_FILE"

INTERFACE="${EDGE_WIFI_INTERFACE:-wlan0}"
SSID="${EDGE_WIFI_SSID:-}"
SECURITY="${EDGE_WIFI_SECURITY:-psk}"
PASSPHRASE="${EDGE_WIFI_PASSPHRASE:-}"
HIDDEN="${EDGE_WIFI_HIDDEN:-false}"
COUNTRY="${EDGE_WIFI_COUNTRY:-CN}"
WAIT_SECONDS="${EDGE_WIFI_WAIT_SECONDS:-30}"
DISCOVERY_SECONDS="${EDGE_WIFI_DISCOVERY_SECONDS:-10}"
CHECK_HOST="${EDGE_WIFI_CHECK_HOST:-}"
PROVISION_FILE="${EDGE_WIFI_PROVISION_FILE:-/var/lib/connman/svss-wifi.config}"
CONNMAN_INIT="${EDGE_WIFI_CONNMAN_INIT_SCRIPT:-/etc/init.d/connman}"
RESTART_CONNMAN="${EDGE_WIFI_RESTART_CONNMAN:-1}"
DISABLE_ON_STOP="${EDGE_WIFI_DISABLE_ON_STOP:-0}"
CONNMANCTL="${EDGE_CONNMANCTL_BIN:-connmanctl}"
IP_BIN="${EDGE_IP_BIN:-ip}"
PING_BIN="${EDGE_PING_BIN:-ping}"
RFKILL_BIN="${EDGE_RFKILL_BIN:-rfkill}"
IW_BIN="${EDGE_IW_BIN:-iw}"

usage() {
    cat <<'EOF'
Usage: edge_wifi_manager <start|provision|status|stop|dry-run>

Provision and activate the board WiFi connection through ConnMan. Credentials
are read from config/edge-wifi.env and are never printed by this tool.
EOF
}

MODE="${1:-status}"
case "$MODE" in start|provision|status|stop|dry-run) ;; *) usage >&2; exit 2 ;; esac

validate_uint() {
    case "$2" in ''|*[!0-9]*) echo "$1 must be a non-negative integer: $2" >&2; exit 2 ;; esac
}

validate_common() {
    validate_uint EDGE_WIFI_WAIT_SECONDS "$WAIT_SECONDS"
    validate_uint EDGE_WIFI_DISCOVERY_SECONDS "$DISCOVERY_SECONDS"
    case "$RESTART_CONNMAN" in 0|1) ;; *) echo "EDGE_WIFI_RESTART_CONNMAN must be 0 or 1" >&2; exit 2 ;; esac
    case "$DISABLE_ON_STOP" in 0|1) ;; *) echo "EDGE_WIFI_DISABLE_ON_STOP must be 0 or 1" >&2; exit 2 ;; esac
    case "$HIDDEN" in true|false) ;; *) echo "EDGE_WIFI_HIDDEN must be true or false" >&2; exit 2 ;; esac
    case "$SECURITY" in psk|none) ;; *) echo "EDGE_WIFI_SECURITY must be psk or none" >&2; exit 2 ;; esac
}

validate_credentials() {
    [ -n "$SSID" ] || { echo "EDGE_WIFI_SSID must be configured in $ENV_FILE" >&2; exit 2; }
    case "$SSID" in replace-*|*'['*|*']'*) echo "EDGE_WIFI_SSID is a placeholder or unsupported value" >&2; exit 2 ;; esac
    if [ "$SECURITY" = psk ]; then
        case "$PASSPHRASE" in ''|replace-*) echo "EDGE_WIFI_PASSPHRASE must be configured" >&2; exit 2 ;; esac
        LENGTH="${#PASSPHRASE}"
        if [ "$LENGTH" -lt 8 ] || [ "$LENGTH" -gt 64 ]; then
            echo "EDGE_WIFI_PASSPHRASE must contain 8-64 characters" >&2
            exit 2
        fi
    fi
}

interface_exists() {
    [ -d "/sys/class/net/${INTERFACE}" ] || "$IP_BIN" link show "$INTERFACE" >/dev/null 2>&1
}

ipv4_address() {
    "$IP_BIN" -4 addr show "$INTERFACE" 2>/dev/null |
        awk '/inet / { value=$2; sub("/.*", "", value); print value; exit }'
}

write_provisioning() {
    validate_credentials
    DIRECTORY="$(dirname -- "$PROVISION_FILE")"
    mkdir -p "$DIRECTORY"
    TEMP_FILE="${PROVISION_FILE}.tmp.$$"
    {
        echo '[global]'
        echo 'Name=Smart Video Edge WiFi'
        echo 'Description=Managed behavior_guard wireless transport'
        echo
        echo '[service_svss_wifi]'
        echo 'Type=wifi'
        echo "Name=${SSID}"
        echo "Security=${SECURITY}"
        [ "$SECURITY" = none ] || echo "Passphrase=${PASSPHRASE}"
        echo "Hidden=${HIDDEN}"
        echo 'AutoConnect=true'
        echo 'IPv4=dhcp'
    } >"$TEMP_FILE"
    chmod 600 "$TEMP_FILE"
    mv "$TEMP_FILE" "$PROVISION_FILE"
    [ ! -e "$ENV_FILE" ] || chmod 600 "$ENV_FILE" 2>/dev/null || true
    echo "ConnMan WiFi provisioning installed: $PROVISION_FILE"
}

reload_connman() {
    # The board's vendor RTL8188EU driver is not exposed to ConnMan until the
    # network interface has been raised at least once.
    if ! "$IP_BIN" link set "$INTERFACE" up; then
        echo "Failed to bring WiFi interface up: $INTERFACE" >&2
        return 1
    fi
    if [ "$RESTART_CONNMAN" -eq 1 ] && [ -x "$CONNMAN_INIT" ]; then
        "$CONNMAN_INIT" restart
    fi
    command -v "$RFKILL_BIN" >/dev/null 2>&1 && "$RFKILL_BIN" unblock wifi >/dev/null 2>&1 || true
    if command -v "$IW_BIN" >/dev/null 2>&1 && [ -n "$COUNTRY" ]; then
        "$IW_BIN" reg set "$COUNTRY" >/dev/null 2>&1 || true
    fi
    "$CONNMANCTL" enable wifi >/dev/null 2>&1 || true
}

ssid_hex() {
    printf '%s' "$SSID" | od -An -tx1 | tr -d ' \n'
}

find_target_service() {
    SUFFIX="_$(ssid_hex)_managed_${SECURITY}"
    "$CONNMANCTL" services 2>/dev/null |
        awk -v suffix="$SUFFIX" '
            {
                service = $NF
                if (length(service) >= length(suffix) &&
                    substr(service, length(service) - length(suffix) + 1) == suffix) {
                    print service
                    exit
                }
            }
        '
}

request_connection() {
    ELAPSED=0
    while [ "$ELAPSED" -le "$DISCOVERY_SECONDS" ]; do
        "$CONNMANCTL" scan wifi >/dev/null 2>&1 || true
        SERVICE="$(find_target_service)"
        if [ -n "$SERVICE" ]; then
            if "$CONNMANCTL" connect "$SERVICE" >/dev/null 2>&1; then
                echo "WiFi connection requested: ssid=${SSID}"
            else
                echo "WiFi connect request did not complete immediately; waiting for DHCP: ssid=${SSID}" >&2
            fi
            return 0
        fi
        sleep 1
        ELAPSED=$((ELAPSED + 1))
    done
    echo "WiFi service was not visible after ${DISCOVERY_SECONDS}s; waiting for ConnMan auto-connect: ssid=${SSID}" >&2
}

wait_for_connection() {
    ELAPSED=0
    while [ "$ELAPSED" -le "$WAIT_SECONDS" ]; do
        ADDRESS="$(ipv4_address)"
        if [ -n "$ADDRESS" ]; then
            if [ -n "$CHECK_HOST" ] && command -v "$PING_BIN" >/dev/null 2>&1; then
                if ! "$PING_BIN" -c 1 "$CHECK_HOST" >/dev/null 2>&1; then
                    sleep 1
                    ELAPSED=$((ELAPSED + 1))
                    continue
                fi
            fi
            echo "WiFi connected: interface=${INTERFACE} ipv4=${ADDRESS}"
            return 0
        fi
        sleep 1
        ELAPSED=$((ELAPSED + 1))
    done
    echo "WiFi connection timed out after ${WAIT_SECONDS}s" >&2
    return 1
}

show_status() {
    if ! interface_exists; then
        echo "WiFi interface is unavailable: $INTERFACE" >&2
        return 3
    fi
    ADDRESS="$(ipv4_address)"
    if [ -z "$ADDRESS" ]; then
        echo "WiFi is not connected: interface=${INTERFACE}"
        return 3
    fi
    echo "WiFi is connected: interface=${INTERFACE} ipv4=${ADDRESS}"
    if [ -n "$CHECK_HOST" ]; then
        if "$PING_BIN" -c 1 "$CHECK_HOST" >/dev/null 2>&1; then
            echo "WiFi server check passed: host=${CHECK_HOST}"
        else
            echo "WiFi server check failed: host=${CHECK_HOST}" >&2
            return 4
        fi
    fi
}

validate_common

case "$MODE" in
    dry-run)
        validate_credentials
        echo "interface=$INTERFACE"
        echo "ssid=$SSID"
        echo "security=$SECURITY"
        echo "passphrase_configured=$([ -n "$PASSPHRASE" ] && echo yes || echo no)"
        echo "hidden=$HIDDEN"
        echo "country=$COUNTRY"
        echo "discovery_seconds=$DISCOVERY_SECONDS"
        echo "wait_seconds=$WAIT_SECONDS"
        echo "check_host=$CHECK_HOST"
        echo "provision_file=$PROVISION_FILE"
        ;;
    provision)
        write_provisioning
        reload_connman
        ;;
    start)
        interface_exists || { echo "WiFi interface is unavailable: $INTERFACE" >&2; exit 1; }
        write_provisioning
        reload_connman
        request_connection
        wait_for_connection
        ;;
    status)
        show_status
        ;;
    stop)
        if [ "$DISABLE_ON_STOP" -eq 1 ]; then
            "$CONNMANCTL" disable wifi >/dev/null 2>&1 || true
            echo "WiFi technology disabled."
        else
            echo "WiFi left enabled for ConnMan auto-reconnect."
        fi
        ;;
esac
