#!/bin/sh
set -eu

usage() {
    cat <<'EOF'
Usage:
  prepare_mot17_clip.sh <mot17_root> [sequence] [seconds] [output_mp4]

Examples:
  deploy/ai_server/scripts/prepare_mot17_clip.sh /data/MOT17 MOT17-02-FRCNN 10
  deploy/ai_server/scripts/prepare_mot17_clip.sh /data/MOT17/train MOT17-04-FRCNN 8 /tmp/mot17.mp4

Notes:
  <mot17_root> can point either to the extracted MOT17 root or directly to its train directory.
  The script reads frames from <sequence>/img1/%06d.jpg and writes an H.264 MP4 clip.
EOF
}

if [ "${1:-}" = "-h" ] || [ "${1:-}" = "--help" ] || [ "$#" -lt 1 ]; then
    usage
    exit 0
fi

mot17_root=$1
sequence=${2:-MOT17-02-FRCNN}
seconds=${3:-10}
output=${4:-deploy/ai_server/test_videos/mot17_sample.mp4}

if ! command -v ffmpeg >/dev/null 2>&1; then
    echo "ffmpeg is required but was not found in PATH" >&2
    exit 1
fi

if [ -d "${mot17_root}/${sequence}/img1" ]; then
    sequence_dir="${mot17_root}/${sequence}"
elif [ -d "${mot17_root}/train/${sequence}/img1" ]; then
    sequence_dir="${mot17_root}/train/${sequence}"
else
    echo "Cannot find ${sequence}/img1 under ${mot17_root} or ${mot17_root}/train" >&2
    exit 1
fi

seqinfo="${sequence_dir}/seqinfo.ini"
fps=30
if [ -f "$seqinfo" ]; then
    parsed_fps=$(awk -F= '/^frameRate=/ {print $2; exit}' "$seqinfo" | tr -d '[:space:]')
    if [ -n "$parsed_fps" ]; then
        fps=$parsed_fps
    fi
fi

mkdir -p "$(dirname "$output")"

ffmpeg -y \
    -framerate "$fps" \
    -start_number 1 \
    -i "${sequence_dir}/img1/%06d.jpg" \
    -t "$seconds" \
    -vf "scale=1280:720,fps=25" \
    -c:v libx264 \
    -preset ultrafast \
    -tune zerolatency \
    -pix_fmt yuv420p \
    "$output"

echo "Wrote MOT17 test clip: $output"
