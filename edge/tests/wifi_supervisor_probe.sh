#!/bin/sh
set -eu

PROJECT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
SUPERVISOR="${PROJECT_DIR}/edge/scripts/wifi_supervisor.sh"
TMP_DIR="$(mktemp -d /tmp/svss-wifi-supervisor-probe.XXXXXX)"
SUPERVISOR_PID=""

cleanup() {
    [ -z "$SUPERVISOR_PID" ] || kill "$SUPERVISOR_PID" 2>/dev/null || true
    rm -rf "$TMP_DIR"
}
trap cleanup 0 1 2 15
mkdir -p "$TMP_DIR/bin" "$TMP_DIR/config" "$TMP_DIR/logs"

cat >"$TMP_DIR/bin/manager" <<'EOF'
#!/bin/sh
echo "$*" >>"$PROBE_ACTIONS"
case "$1" in
    status)
        COUNT=0
        [ ! -f "$PROBE_STATE/status.count" ] || COUNT="$(cat "$PROBE_STATE/status.count")"
        COUNT=$((COUNT + 1))
        echo "$COUNT" >"$PROBE_STATE/status.count"
        if [ -f "$PROBE_STATE/connected" ]; then exit 0; fi
        if [ "$COUNT" -eq 1 ]; then exit 4; fi
        exit 3
        ;;
    start)
        touch "$PROBE_STATE/connected"
        exit 0
        ;;
    *) exit 0 ;;
esac
EOF
chmod +x "$TMP_DIR/bin/manager"

cat >"$TMP_DIR/config/edge-wifi.env" <<EOF
EDGE_WIFI_SUPERVISOR_CHECK_SECONDS=1
EDGE_WIFI_SUPERVISOR_RETRY_SECONDS=1
EOF

export EDGE_INSTALL_DIR="$TMP_DIR"
export EDGE_WIFI_ENV_FILE="$TMP_DIR/config/edge-wifi.env"
export EDGE_WIFI_MANAGER_BIN="$TMP_DIR/bin/manager"
export EDGE_WIFI_SUPERVISOR_LOG_FILE="$TMP_DIR/logs/supervisor.log"
export PROBE_ACTIONS="$TMP_DIR/actions.log"
export PROBE_STATE="$TMP_DIR"

sh "$SUPERVISOR" &
SUPERVISOR_PID="$!"

ATTEMPTS=0
while [ ! -f "$TMP_DIR/connected" ] && [ "$ATTEMPTS" -lt 20 ]; do
    sleep 1
    ATTEMPTS=$((ATTEMPTS + 1))
done
[ -f "$TMP_DIR/connected" ] || { echo "WiFi supervisor did not recover" >&2; exit 1; }

kill "$SUPERVISOR_PID"
wait "$SUPERVISOR_PID"
SUPERVISOR_PID=""

grep -q '^status$' "$TMP_DIR/actions.log"
[ "$(grep -c '^start$' "$TMP_DIR/actions.log")" -eq 1 ]
grep -q 'server check failed; keeping the interface' "$TMP_DIR/logs/supervisor.log"
grep -q 'WiFi is disconnected; starting recovery' "$TMP_DIR/logs/supervisor.log"
grep -q 'WiFi recovery completed' "$TMP_DIR/logs/supervisor.log"
grep -q 'WiFi supervisor stopped' "$TMP_DIR/logs/supervisor.log"

echo "WiFi supervisor probe passed: server outage preserved link, disconnect recovered"
