#!/bin/sh
set -eu

PROJECT_DIR="$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)"
SAMPLER="${PROJECT_DIR}/server/scripts/rtsp_frame_sampler.sh"
TMP_DIR="$(mktemp -d /tmp/svss-stream-sampler-probe.XXXXXX)"
trap 'rm -rf "$TMP_DIR"' 0 1 2 15
mkdir -p "$TMP_DIR/bin" "$TMP_DIR/work"

cat >"$TMP_DIR/bin/fake-ffmpeg" <<'EOF'
#!/bin/sh
for OUTPUT do :; done
printf '\377\330\377\331' >"$OUTPUT"
EOF
cat >"$TMP_DIR/bin/fake-curl" <<'EOF'
#!/bin/sh
OUTPUT=""
PREVIOUS=""
for ARG do
    if [ "$PREVIOUS" = --output ]; then OUTPUT="$ARG"; fi
    case "$ARG" in
        request_id=*) echo "$ARG" >>"$PROBE_LOG" ;;
        device_id=*) echo "$ARG" >>"$PROBE_LOG" ;;
        camera_id=*) echo "$ARG" >>"$PROBE_LOG" ;;
        image=@*) echo "$ARG" >>"$PROBE_LOG" ;;
        Authorization:*) echo "$ARG" >>"$PROBE_LOG" ;;
    esac
    PREVIOUS="$ARG"
done
[ -z "$OUTPUT" ] || printf '{"version":"1.0","code":"OK","data":{"job_id":1}}' >"$OUTPUT"
printf 202
EOF
chmod +x "$TMP_DIR/bin/fake-ffmpeg" "$TMP_DIR/bin/fake-curl"

export PROBE_LOG="$TMP_DIR/request.log"
export SVSS_DEVICE_TOKEN=probe-token
export SVSS_STREAM_RTSP_URL=rtsp://127.0.0.1:8554/live
export SVSS_STREAM_ANALYSIS_ENDPOINT=http://127.0.0.1:8080/api/v1/analysis/jobs
export SVSS_STREAM_DEVICE_ID=probe-camera
export SVSS_STREAM_CAMERA_ID=7
export SVSS_STREAM_SAMPLE_INTERVAL_SECONDS=5
export SVSS_STREAM_SAMPLER_WORK_DIR="$TMP_DIR/work"
export SVSS_STREAM_FFMPEG_BIN="$TMP_DIR/bin/fake-ffmpeg"
export SVSS_STREAM_CURL_BIN="$TMP_DIR/bin/fake-curl"

sh "$SAMPLER" --once >/dev/null
grep -q '^device_id=probe-camera$' "$PROBE_LOG"
grep -q '^camera_id=7$' "$PROBE_LOG"
grep -q '^request_id=probe-camera-stream-' "$PROBE_LOG"
grep -q '^image=@.*;type=image/jpeg$' "$PROBE_LOG"
grep -q 'Authorization: Bearer probe-token' "$PROBE_LOG"

DRY_OUTPUT="$(sh "$SAMPLER" --dry-run)"
case "$DRY_OUTPUT" in
    *"rtsp_url=rtsp://127.0.0.1:8554/live"*"interval_seconds=5"*) ;;
    *) echo "unexpected dry-run output" >&2; exit 1 ;;
esac

echo "RTSP frame sampler probe passed: decode, multipart metadata, single-cycle exit"
