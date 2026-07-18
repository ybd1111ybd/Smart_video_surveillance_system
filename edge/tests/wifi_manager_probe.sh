#!/bin/sh
set -eu

PROJECT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
MANAGER="${PROJECT_DIR}/edge/scripts/wifi_manager.sh"
TMP_DIR="$(mktemp -d /tmp/svss-wifi-probe.XXXXXX)"
trap 'rm -rf "$TMP_DIR"' 0 1 2 15
mkdir -p "$TMP_DIR/bin" "$TMP_DIR/net/wlan0" "$TMP_DIR/config" "$TMP_DIR/connman"

cat >"$TMP_DIR/bin/ip" <<'EOF'
#!/bin/sh
case "$*" in
  *"-4 addr show"*) echo '3: wlan0: <UP> mtu 1500'; echo '    inet 192.168.1.50/24 brd 192.168.1.255 scope global wlan0' ;;
  *"link show"*) echo '3: wlan0: <UP>' ;;
  *"link set wlan0 up"*) echo "ip $*" >>"$PROBE_LOG" ;;
esac
EOF
cat >"$TMP_DIR/bin/connmanctl" <<'EOF'
#!/bin/sh
echo "$*" >>"$PROBE_LOG"
if [ "$*" = "services" ]; then
    COUNT_FILE="$PROBE_STATE/services.count"
    COUNT=0
    [ ! -f "$COUNT_FILE" ] || COUNT="$(cat "$COUNT_FILE")"
    COUNT=$((COUNT + 1))
    echo "$COUNT" >"$COUNT_FILE"
    if [ "$COUNT" -ge 2 ]; then
        echo 'Factory Test WiFi wifi_aabbccddeeff_466163746f727920546573742057694669_managed_psk'
    fi
fi
exit 0
EOF
cat >"$TMP_DIR/bin/ping" <<'EOF'
#!/bin/sh
echo "$*" >>"$PROBE_LOG"
exit 0
EOF
cat >"$TMP_DIR/connman-init" <<'EOF'
#!/bin/sh
echo "connman $*" >>"$PROBE_LOG"
exit 0
EOF
chmod +x "$TMP_DIR/bin/ip" "$TMP_DIR/bin/connmanctl" "$TMP_DIR/bin/ping" "$TMP_DIR/connman-init"

ENV_FILE="$TMP_DIR/config/edge-wifi.env"
cat >"$ENV_FILE" <<EOF
EDGE_WIFI_INTERFACE=wlan0
EDGE_WIFI_SSID='Factory Test WiFi'
EDGE_WIFI_SECURITY=psk
EDGE_WIFI_PASSPHRASE=test-password-123
EDGE_WIFI_HIDDEN=false
EDGE_WIFI_COUNTRY=CN
EDGE_WIFI_DISCOVERY_SECONDS=2
EDGE_WIFI_WAIT_SECONDS=1
EDGE_WIFI_CHECK_HOST=192.168.1.10
EDGE_WIFI_PROVISION_FILE=$TMP_DIR/connman/svss-wifi.config
EDGE_WIFI_CONNMAN_INIT_SCRIPT=$TMP_DIR/connman-init
EDGE_WIFI_RESTART_CONNMAN=1
EDGE_WIFI_DISABLE_ON_STOP=0
EOF
chmod 600 "$ENV_FILE"

export PROBE_LOG="$TMP_DIR/actions.log"
export PROBE_STATE="$TMP_DIR"
export EDGE_WIFI_ENV_FILE="$ENV_FILE"
export EDGE_CONNMANCTL_BIN="$TMP_DIR/bin/connmanctl"
export EDGE_IP_BIN="$TMP_DIR/bin/ip"
export EDGE_PING_BIN="$TMP_DIR/bin/ping"
export EDGE_RFKILL_BIN="$TMP_DIR/bin/missing-rfkill"
export EDGE_IW_BIN="$TMP_DIR/bin/missing-iw"

# The source interface check falls back to the fake ip command on the host.
sh "$MANAGER" start >"$TMP_DIR/start.out"
grep -q '^Type=wifi$' "$TMP_DIR/connman/svss-wifi.config"
grep -q '^Name=Factory Test WiFi$' "$TMP_DIR/connman/svss-wifi.config"
grep -q '^Passphrase=test-password-123$' "$TMP_DIR/connman/svss-wifi.config"
grep -q '^AutoConnect=true$' "$TMP_DIR/connman/svss-wifi.config"
grep -q '^IPv4=dhcp$' "$TMP_DIR/connman/svss-wifi.config"
grep -q '^ip link set wlan0 up$' "$PROBE_LOG"
grep -q '^connman restart$' "$PROBE_LOG"
grep -q '^enable wifi$' "$PROBE_LOG"
grep -q '^scan wifi$' "$PROBE_LOG"
grep -q '^connect wifi_aabbccddeeff_466163746f727920546573742057694669_managed_psk$' "$PROBE_LOG"
UP_LINE="$(grep -n '^ip link set wlan0 up$' "$PROBE_LOG" | head -n 1 | cut -d: -f1)"
RESTART_LINE="$(grep -n '^connman restart$' "$PROBE_LOG" | head -n 1 | cut -d: -f1)"
[ "$UP_LINE" -lt "$RESTART_LINE" ] || {
    echo "WiFi interface was not raised before ConnMan restart" >&2
    exit 1
}
grep -q 'WiFi connected: interface=wlan0 ipv4=192.168.1.50' "$TMP_DIR/start.out"
grep -q 'WiFi connection requested: ssid=Factory Test WiFi' "$TMP_DIR/start.out"

DRY_OUTPUT="$(sh "$MANAGER" dry-run)"
case "$DRY_OUTPUT" in
    *"ssid=Factory Test WiFi"*"passphrase_configured=yes"*"discovery_seconds=2"*) ;;
    *) echo "unexpected WiFi dry-run output" >&2; exit 1 ;;
esac
case "$DRY_OUTPUT" in *"test-password-123"*) echo "dry-run leaked passphrase" >&2; exit 1 ;; esac

sh "$MANAGER" status | grep -q 'WiFi server check passed'
sh "$MANAGER" stop | grep -q 'left enabled'

echo "WiFi manager probe passed: protected provisioning, DHCP status, server check"
