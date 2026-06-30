#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
echo "Qt client deploy root: ${BASE_DIR}"
echo "Expected config: ${BASE_DIR}/config/client.yaml"
echo "Qt client binaries are not built yet."

