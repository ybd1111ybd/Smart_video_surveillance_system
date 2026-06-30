# Smart Video Surveillance System

基于 i.MX6ULL 与 TensorRT 的智能视频监控系统。

## Overview

本项目采用“端侧采集、服务器智能分析、客户端展示”的架构：

```text
Camera
  -> i.MX6ULL Edge Device
  -> RTSP/H.264 Video Stream
  -> AI Server FFmpeg Decode + TensorRT Inference
  -> WebSocket Detection/Alarm Result
  -> Qt Monitor Client
```

当前 i.MX6ULL 板卡暂不在手，项目路线已调整为先做服务端 RTSP 仿真接入与解码，后续再回到端侧真实采集和推流。

## Architecture

- Edge side: i.MX6ULL, V4L2 capture, H.264 encode, RTSP/RTP stream.
- AI server: FFmpeg decode, TensorRT YOLOv8 inference, ByteTrack tracking, alarm engine, WebSocket server.
- Qt client: RTSP playback, detection overlay, alarm management, SQLite history.

Video and result transport are separated:

```text
Video:   RTSP/H.264
Result:  WebSocket/JSON
```

WebSocket never carries real-time video frames.

## Repository Layout

```text
edge/                 i.MX6ULL source modules
server/               AI server source modules
client/               Qt client source modules
deploy/               runtime deploy packages
configs/              config templates
database/             SQLite schema
models/               ONNX and TensorRT engine placeholders
harness/              AI harness, task docs, contracts, context, decisions
ARCHITECTURE.md       full architecture document
agent.md              AI progressive-disclosure entry rule
PROJECT_STATE.md      project long-term state
ROADMAP.md            phase roadmap
```

## Current Phase

```text
Phase 1: Build system and configuration templates
```

Completed:

- CMake scaffold.
- Edge/server/client directory layout.
- Deploy package layout.
- Configuration templates.
- SQLite schema.
- WebSocket protocol v1.0.

Next:

```text
Phase 2: AI server RTSP simulation ingest and decode
```

## Build Skeleton

Host CMake configure check:

```bash
cmake -S . -B build/host
```

AI server skeleton configure:

```bash
cmake -S . -B build/server -DBUILD_SERVER=ON
```

i.MX6ULL cross-compile skeleton:

```bash
cmake -S . -B build/edge \
  -DBUILD_EDGE=ON \
  -DCMAKE_TOOLCHAIN_FILE=cmake/toolchains/imx6ull-linux-gnueabihf.cmake
```

## AI Harness

AI work in this repository should start from:

```text
agent.md
PROJECT_STATE.md
ROADMAP.md
```

Then read only the relevant file under `harness/tasks/` or `harness/contracts/`.

