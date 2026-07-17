#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
PID_FILE="${EDGE_REALTIME_PID_FILE:-${BASE_DIR}/logs/edge_realtime.pid}"

if [ ! -r "$PID_FILE" ]; then
    echo "Realtime edge process is not running."
    exit 0
fi

PID="$(cat "$PID_FILE" 2>/dev/null || true)"
case "$PID" in
    ''|*[!0-9]*)
        echo "Invalid realtime PID file: $PID_FILE" >&2
        exit 1
        ;;
esac

if ! kill -0 "$PID" 2>/dev/null; then
    rm -f "$PID_FILE"
    echo "Removed stale realtime PID file: $PID_FILE"
    exit 0
fi

echo "Stopping realtime edge process: pid=$PID"
kill "$PID"

WAITED=0
while kill -0 "$PID" 2>/dev/null && [ "$WAITED" -lt 10 ]; do
    sleep 1
    WAITED=$((WAITED + 1))
done

if kill -0 "$PID" 2>/dev/null; then
    echo "Realtime edge process did not stop within 10 seconds: pid=$PID" >&2
    exit 1
fi

rm -f "$PID_FILE"
echo "Realtime edge process stopped."
