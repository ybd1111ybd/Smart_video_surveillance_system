#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
PID_FILE="${SVSS_SERVER_PID_FILE:-${BASE_DIR}/logs/image-job-server.pid}"
if [ ! -r "$PID_FILE" ]; then
    echo "Behavior server is not running."
    exit 0
fi
PID="$(cat "$PID_FILE" 2>/dev/null || true)"
case "$PID" in ''|*[!0-9]*) rm -f "$PID_FILE"; echo "Removed invalid PID file."; exit 0 ;; esac
if ! kill -0 "$PID" 2>/dev/null; then
    rm -f "$PID_FILE"
    echo "Removed stale PID file."
    exit 0
fi
kill "$PID"
ATTEMPTS=0
while kill -0 "$PID" 2>/dev/null && [ "$ATTEMPTS" -lt 15 ]; do
    sleep 1
    ATTEMPTS=$((ATTEMPTS + 1))
done
if kill -0 "$PID" 2>/dev/null; then
    kill -KILL "$PID"
fi
rm -f "$PID_FILE"
echo "Behavior server stopped."
