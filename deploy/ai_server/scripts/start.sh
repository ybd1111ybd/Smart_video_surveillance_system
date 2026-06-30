#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
echo "AI server deploy root: ${BASE_DIR}"
echo "Expected config: ${BASE_DIR}/config/server.yaml"
echo "AI server binaries are not built yet."

