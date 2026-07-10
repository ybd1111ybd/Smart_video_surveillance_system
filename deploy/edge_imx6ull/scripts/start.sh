#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
MODE="${1:-snapshot}"

usage() {
    cat <<'EOF'
Usage: start.sh [snapshot] [snapshot options]

Modes:
  snapshot    Capture one high-resolution JPEG (default)
EOF
}

case "$MODE" in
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
    -h|--help|help)
        usage
        ;;
    *)
        echo "Unknown edge mode: $MODE" >&2
        usage >&2
        exit 2
        ;;
esac
