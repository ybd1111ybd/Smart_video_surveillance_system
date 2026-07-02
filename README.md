# Smart Video Surveillance System

An edge-to-server intelligent video surveillance system based on i.MX6ULL, FFmpeg, YOLOv8, TensorRT, and Qt.

## Overview

The system uses a split architecture:

```text
Camera
  -> i.MX6ULL Edge Device
  -> RTSP/H.264 Video Stream
  -> AI Server FFmpeg Decode + TensorRT Inference
  -> WebSocket Detection/Alarm Result
  -> Qt Monitor Client
```

The i.MX6ULL board is not currently available, so development is proceeding server-first with an RTSP simulation source. Edge capture and streaming will be resumed when the board is available.

## Architecture

- Edge device: i.MX6ULL, V4L2 capture, H.264 encoding, RTSP/RTP streaming, watchdog, reconnect logic.
- AI server: RTSP ingest, FFmpeg demux/decode, BGR24 frame conversion, bounded frame queue, TensorRT YOLOv8 inference, ByteTrack tracking, alarm engine, WebSocket result push.
- Qt client: RTSP playback, detection overlay, alarm UI, and local SQLite history.

Video and metadata are transported separately:

```text
Video:   RTSP/H.264
Result:  WebSocket/JSON
```

WebSocket must not be used to transmit real-time video frames.

## Repository Layout

```text
edge/                 i.MX6ULL edge-side source modules
server/               AI server source modules
client/               Qt client source modules
deploy/               runtime deployment packages split by target
deploy/edge_imx6ull/  edge-device runtime package
deploy/ai_server/     AI server runtime package, models, logs, snapshots
deploy/qt_client/     Qt client runtime package and local database
configs/              configuration templates
database/             SQLite schema
harness/              AI harness, task docs, contracts, context, decisions
docker/               project Docker images and compose files
cmake/                CMake toolchain templates
ARCHITECTURE.md       full architecture document
agent.md              AI progressive-disclosure entry rule
PROJECT_STATE.md      long-term project state
ROADMAP.md            phased roadmap
```

## Current Status

Current phase:

```text
Phase 3: TensorRT inference
```

Completed:

- CMake scaffold for edge, server, and client targets.
- Deployment directory layout and configuration templates.
- SQLite initial schema.
- WebSocket protocol v1.0 contract.
- Project-owned AI server Docker image based on `nvcr.io/nvidia/tensorrt:23.06-py3`.
- FFmpeg dependency probing through CMake.
- RTSP open-stream implementation.
- AVPacket read and AVFrame decode.
- AVFrame conversion to BGR24 `VideoFrame::data` through `libswscale`.
- Local MediaMTX + FFmpeg RTSP simulation validation.
- 30-frame decode validation for H.264/yuv420p/1280x720/25fps input.
- BGR24 output validation: `1280x720` frames produce `2764800` bytes.
- `StreamWorker` decode thread.
- Bounded `BlockingQueue<VideoFrame>` producer/consumer flow.
- 30-frame validation for `StreamWorker -> BlockingQueue -> Consumer`.
- YOLOv8n preprocessing from BGR24 frames to `1x3x640x640` RGB/CHW normalized tensors.
- Model deployment layout under `deploy/ai_server/models/{pytorch,onnx,engine}/`.
- YOLOv8n PyTorch, ONNX, and TensorRT FP16 engine artifacts prepared locally.
- TensorRT detector C++ interface wired into the AI server main flow.
- TensorRT 8.6.1 Docker build validation with `ENABLE_TENSORRT=ON`.
- Runtime validation in Docker: engine load, RTSP single-frame consume, preprocessing, and detector interface call.

Next:

```text
Implement TensorRT GPU input/output buffers, enqueue execution, YOLOv8 output postprocessing, and NMS.
```

## Model And Inference Plan

Initial model selection:

```text
YOLOv8n
Input size: 640x640
Precision: FP16
Runtime: TensorRT 8.6.1
Engine: yolov8n_fp16.engine
```

Planned deployment flow:

```text
yolov8n.pt
  -> ONNX
  -> TensorRT FP16 engine
  -> C++ TensorRT runtime inference
```

Planned export/build commands:

```bash
yolo export model=yolov8n.pt format=onnx opset=12 simplify=True

trtexec \
  --onnx=yolov8n.onnx \
  --saveEngine=yolov8n_fp16.engine \
  --fp16
```

## Build

Host CMake configure check:

```bash
cmake -S . -B build/host
```

AI server build:

```bash
cmake -S . -B build/server -DBUILD_SERVER=ON
cmake --build build/server
```

i.MX6ULL cross-compile skeleton:

```bash
cmake -S . -B build/edge \
  -DBUILD_EDGE=ON \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/imx6ull-linux-gnueabihf.cmake
```

## Docker

Build the project AI server development image:

```bash
docker build -t svss-ai-server-dev:latest -f docker/ai_server/Dockerfile .
```

Build the AI server inside the project image:

```bash
docker run --rm --user $(id -u):$(id -g) \
  -v "$PWD:/workspace" \
  -w /workspace \
  svss-ai-server-dev:latest \
  bash -lc 'cmake -S . -B build/docker-ai-server -DBUILD_SERVER=ON && cmake --build build/docker-ai-server'
```

## RTSP Simulation Test

Start MediaMTX:

```bash
docker rm -f svss-mediamtx
docker run -d --name svss-mediamtx -p 8554:8554 bluenviron/mediamtx:latest
```

Start a synthetic RTSP stream:

```bash
docker run --rm --name svss-ffmpeg-push \
  --network host \
  svss-ai-server-dev:latest \
  ffmpeg -re -f lavfi -i testsrc=size=1280x720:rate=25 \
  -c:v libx264 -preset ultrafast -tune zerolatency \
  -x264-params repeat-headers=1:keyint=25:min-keyint=25:scenecut=0 \
  -pix_fmt yuv420p \
  -rtsp_transport tcp \
  -f rtsp rtsp://127.0.0.1:8554/live
```

Run the AI server consumer test:

```bash
./deploy/ai_server/bin/ai_server \
  deploy/ai_server/config/server.yaml \
  rtsp://127.0.0.1:8554/live \
  30
```

Expected output:

```text
Consumed frame 30: camera=1, size=1280x720, format=bgr24, bytes=2764800, pts_ms=..., queue_size=...
StreamWorker stopped: camera=1
```

## AI Harness

AI work in this repository must start from:

```text
agent.md
PROJECT_STATE.md
ROADMAP.md
```

Then read only the relevant task or contract file under `harness/`.

Before any project work, the agent must state:

```text
Harness loaded. Current phase: <phase>. Task domain: <edge/server/client/deploy/integration>.
```
