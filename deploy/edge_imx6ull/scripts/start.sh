#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
echo "Edge deploy root: ${BASE_DIR}"
echo "Expected config: ${BASE_DIR}/config/edge.yaml"
echo "Edge binaries are not built yet."

