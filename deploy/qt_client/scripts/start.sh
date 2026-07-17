#!/bin/sh
set -eu

BASE_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)"
echo "Qt client deploy root: ${BASE_DIR}"
echo "Expected config: ${BASE_DIR}/config/client.yaml"

mode="${1:-websocket}"

case "$mode" in
    websocket|ws)
        if [ -x "${BASE_DIR}/bin/qt_client_ws_probe" ]; then
            exec "${BASE_DIR}/bin/qt_client_ws_probe" "${2:-ws://127.0.0.1:9000}" "${3:-5}"
        fi
        echo "qt_client_ws_probe is not built yet."
        ;;
    rtsp)
        if [ -x "${BASE_DIR}/bin/qt_client_rtsp_probe" ]; then
            exec "${BASE_DIR}/bin/qt_client_rtsp_probe" "${2:-rtsp://127.0.0.1:8554/live}" "${3:-30}"
        fi
        echo "qt_client_rtsp_probe is not built yet."
        ;;
    overlay)
        if [ -x "${BASE_DIR}/bin/qt_client_overlay_probe" ]; then
            exec "${BASE_DIR}/bin/qt_client_overlay_probe"
        fi
        echo "qt_client_overlay_probe is not built yet."
        ;;
    alignment|frame-alignment)
        if [ -x "${BASE_DIR}/bin/qt_client_frame_alignment_probe" ]; then
            exec "${BASE_DIR}/bin/qt_client_frame_alignment_probe"
        fi
        echo "qt_client_frame_alignment_probe is not built yet."
        ;;
    ui)
        if [ -x "${BASE_DIR}/bin/qt_client_ui_probe" ]; then
            shift
            exec "${BASE_DIR}/bin/qt_client_ui_probe" "$@"
        fi
        echo "qt_client_ui_probe is not built yet."
        ;;
    *)
        echo "Usage: $0 [websocket|rtsp|overlay|alignment|ui] [url] [message_or_frame_limit]" >&2
        exit 2
        ;;
esac

echo "Build with: cmake -S . -B build/client -DBUILD_CLIENT=ON && cmake --build build/client"
